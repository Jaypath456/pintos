#include "userprog/syscall.h"
#include <stdio.h>
#include <syscall-nr.h>
#include "threads/interrupt.h"
#include "threads/thread.h"
#include "threads/vaddr.h"
#include "threads/synch.h"
#include "userprog/pagedir.h"
#include "userprog/process.h"
#include "filesys/filesys.h"
#include "filesys/file.h"
#include "devices/shutdown.h"
#include "devices/input.h"

static void syscall_handler (struct intr_frame *);
static struct lock fs_lock;

void
syscall_init (void)
{
  
  lock_init (&fs_lock);
  intr_register_int (0x30, 3, INTR_ON, syscall_handler, "syscall");
}

/* sanity check for user pointer */
static bool
is_valid (const void *ptr)
{
  return ptr != NULL
         && is_user_vaddr (ptr)
         && pagedir_get_page (thread_current ()->pagedir, ptr) != NULL;
}

static bool
check_buf (const void *ptr, unsigned size)
{
  unsigned i;

  if (ptr == NULL)
    return false;

  for (i = 0; i < size; i++)
    {
      if (!is_valid ((const char *) ptr + i))
        return false;
    }
  return true;
}

static bool
check_str (const char *str)
{
  if (!is_valid (str))
    return false;
  while (true)
    {
      if (!is_valid (str))
        return false;
      if (*str == '\0')
        return true;
      str++;
    }
}

static void
bad_exit (void)
{
  thread_current ()->exit_status = -1;
  thread_exit ();
}

static uint32_t
get_arg (const void *esp, int n)
{
  uint32_t *addr = (uint32_t *) esp + n;

  if (!check_buf (addr, 4))
    bad_exit ();

  return *(addr);
}

static int
fd_alloc (struct file *f)
{
  struct thread *t = thread_current ();
  int fd;

  if (t->next_fd >= MAX_OPEN_FILES)
    return -1;

  fd = t->next_fd;
  t->fd_table[fd] = f;
  t->next_fd++;
  while (t->next_fd < MAX_OPEN_FILES)
    {
      if (t->fd_table[t->next_fd] == NULL)
        break;
      t->next_fd++;
    }

  return fd;
}

static struct file *
fd_get (int fd)
{
  struct thread *t = thread_current ();
  if (fd < 2 || fd >= MAX_OPEN_FILES)
    return NULL;

  if (t->fd_table[fd] == NULL)
    return NULL;

  return t->fd_table[fd];
}

static void
syscall_handler (struct intr_frame *f)
{
  int syscall_num;

  /* quick stack check */
  if (!check_buf (f->esp, 4))
    bad_exit ();

  syscall_num = *(int *) f->esp;

  switch (syscall_num)
    {
    case SYS_HALT:
      shutdown_power_off ();
      break;

    case SYS_EXIT:
      thread_current ()->exit_status = (int) get_arg (f->esp, 1);
      thread_exit ();
      break;

    case SYS_EXEC:
      {
        const char *cmd = (const char *) get_arg (f->esp, 1);
        if (!check_str (cmd))
          bad_exit ();
        f->eax = process_execute (cmd);
        break;
      }

    case SYS_WAIT:
      f->eax = process_wait ((tid_t) get_arg (f->esp, 1));
      break;

    case SYS_CREATE:
      {
        const char *name = (const char *) get_arg (f->esp, 1);
        unsigned size = get_arg (f->esp, 2);
        if (!check_str (name))
          bad_exit ();
        lock_acquire (&fs_lock);
        f->eax = filesys_create (name, size);
        lock_release (&fs_lock);
        break;
      }

    case SYS_REMOVE:
      {
        const char *name = (const char *) get_arg (f->esp, 1);
        if (!check_str (name))
          bad_exit ();
        lock_acquire (&fs_lock);
        f->eax = filesys_remove (name);
        lock_release (&fs_lock);
        break;
      }

    case SYS_OPEN:
      {
        const char *name = (const char *) get_arg (f->esp, 1);
        if (!check_str (name))
          bad_exit ();
        lock_acquire (&fs_lock);
        struct file *file = filesys_open (name);
        lock_release (&fs_lock);

        if (file == NULL)
          {
            f->eax = -1;
            break;
          }
        int fd = fd_alloc (file);
        if (fd == -1)
          {
            file_close (file);
            f->eax = -1;
            break;
          }
        f->eax = fd;
        break;
      }

    case SYS_FILESIZE:
      {
        struct file *file;

        lock_acquire (&fs_lock);
        file = fd_get ((int) get_arg (f->esp, 1));

        if (file)
          f->eax = file_length (file);
        else
          f->eax = -1;

        lock_release (&fs_lock);
        break;
      }

    case SYS_READ:
      {
        int fd = (int) get_arg (f->esp, 1);
        void *buf = (void *) get_arg (f->esp, 2);
        unsigned size = get_arg (f->esp, 3);
        struct file *file;

        if (buf == NULL || !check_buf (buf, size))
          bad_exit ();
        if (fd == 0)
          {
            unsigned i;
            for (i = 0; i < size; i++)
              ((uint8_t *) buf)[i] = input_getc ();
            f->eax = size;
            break;
          }
        lock_acquire (&fs_lock);
        file = fd_get (fd);

        if (file)
          f->eax = file_read (file, buf, size);
        else
          f->eax = -1;

        lock_release (&fs_lock);
        break;
      }

    case SYS_WRITE:
      {
        int fd = (int) get_arg (f->esp, 1);
        const void *buf = (const void *) get_arg (f->esp, 2);
        unsigned size = get_arg (f->esp, 3);
        struct file *file;

        if (buf == NULL || !check_buf (buf, size))
          bad_exit ();
        if (fd == 1)
          {
            putbuf (buf, size);
            f->eax = size;
            break;
          }
        lock_acquire (&fs_lock);
        file = fd_get (fd);

        if (file)
          f->eax = file_write (file, buf, size);
        else
          f->eax = -1;

        lock_release (&fs_lock);
        break;
      }

    case SYS_SEEK:
      {
        struct file *file;

        lock_acquire (&fs_lock);
        file = fd_get ((int) get_arg (f->esp, 1));

        if (file)
          file_seek (file, get_arg (f->esp, 2));
        lock_release (&fs_lock);
        break;
      }

    case SYS_TELL:
      {
        struct file *file;

        lock_acquire (&fs_lock);
        file = fd_get ((int) get_arg (f->esp, 1));

        if (file)
          f->eax = file_tell (file);
        else
          f->eax = 0;

        lock_release (&fs_lock);
        break;
      }

    case SYS_CLOSE:
      {
        int fd = (int) get_arg (f->esp, 1);
        struct thread *t = thread_current ();

        if (fd < 2 || fd >= MAX_OPEN_FILES)
          break;

        if (t->fd_table[fd] == NULL)
          break;

        lock_acquire (&fs_lock);
    
        file_close (t->fd_table[fd]);
        t->fd_table[fd] = NULL;

        lock_release (&fs_lock);

        if (fd < t->next_fd)
          t->next_fd = fd;

        break;
      }

    default:
      bad_exit ();
    }
}
