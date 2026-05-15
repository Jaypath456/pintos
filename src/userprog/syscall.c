#include "userprog/syscall.h"
#include <stdio.h>
#include <syscall-nr.h>
#include "threads/interrupt.h"
#include "threads/thread.h"
#include "threads/vaddr.h"
#include "userprog/pagedir.h"
#include "userprog/process.h"
#include "devices/shutdown.h"

static void syscall_handler (struct intr_frame *);

void
syscall_init (void)
{
  intr_register_int (0x30, 3, INTR_ON, syscall_handler, "syscall");
}

static bool
is_valid (const void *ptr)
{
  return ptr != NULL && is_user_vaddr (ptr) &&
         pagedir_get_page (thread_current ()->pagedir, ptr) != NULL;
}

static bool
check_buf (const void *ptr, unsigned size)
{
  unsigned i;
  for (i = 0; i < size; i++)
    if (!is_valid ((const char *) ptr + i))
      return false;
  return true;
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
  const void *addr = (uint32_t *) esp + n;
  if (!check_buf (addr, 4))
    bad_exit ();
  return *((uint32_t *) esp + n);
}

static void
syscall_handler (struct intr_frame *f)
{

  if (!check_buf (f->esp, 4))
    bad_exit ();

  int syscall_num = *(int *) f->esp;

  switch (syscall_num)
    {
    case SYS_HALT:
      shutdown_power_off ();
      break;

    case SYS_EXIT:
      thread_current ()->exit_status = (int) get_arg (f->esp, 1);
      thread_exit ();
      break;

    case SYS_WRITE:
      {
        int fd = (int) get_arg (f->esp, 1);
        const void *buf = (const void *) get_arg (f->esp, 2);
        unsigned size = get_arg (f->esp, 3);
        if (!check_buf (buf, size))
          bad_exit ();
        /* For now only support writing to stdout (fd 1). */
        if (fd == 1)
          {
            putbuf (buf, size);
            f->eax = size;
          }
        else
          {
            f->eax = -1;
          }
        break;
      }

    default:

      bad_exit ();
    }
}