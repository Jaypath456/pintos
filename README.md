# Pintos Operating System: User Programs Layer

Implemented the user programs layer of Pintos, an x86 teaching operating
system, in C. The project focuses on process management, system calls,
file I/O, kernel synchronization and safe memory access.

**Tech:** C, x86, QEMU, GNU Make

**Course:** CSE 521 Operating Systems, University at Buffalo | May 2026

## Implementation

- **Process management:** Program execution, command-line argument
  passing, parent-child waiting and exit status handling.
- **System calls:** Implemented 13 system calls for process control,
  file operations and console I/O.
- **File descriptor management:** Maintained a 128-entry file descriptor
  table per process and released open files on process termination.
- **Synchronization:** Used semaphores for parent-child coordination
  and locks for file system operations.
- **Memory access validation:** Checked user-provided pointers, strings
  and buffers before accessing them in the kernel.

## System Calls

| Category | System calls |
|---|---|
| Process control | `halt`, `exit`, `exec`, `wait` |
| File operations | `create`, `remove`, `open`, `filesize`, `close` |
| File and console I/O | `read`, `write`, `seek`, `tell` |

## Testing

The implementation passed all 80 tests in the course test suite,
covering:

- 66 user program tests
- 1 out-of-memory test
- 13 file system tests

## Key Source Files

| File | Purpose |
|---|---|
| `src/userprog/process.c` | Process loading, argument passing, waiting and cleanup |
| `src/userprog/syscall.c` | System call handling and user memory validation |
| `src/threads/thread.h` | Process metadata and file descriptor table |
| `src/threads/thread.c` | Thread initialization and process state |
| `src/tests/` | Automated test suites |

## Build and Test

Requires a compatible Linux environment with GCC, 32-bit x86
build tools, GNU Make, Perl and QEMU.

From the repository root:

```bash
make -C src/utils
export PATH="$PWD/src/utils:$PATH"
make -C src/userprog
make -C src/userprog check
```

## Acknowledgments

Based on the original Pintos teaching operating system and the
University at Buffalo course starter code. The original license
is available in [src/LICENSE](src/LICENSE).