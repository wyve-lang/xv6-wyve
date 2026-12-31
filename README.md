# xv6 in Wyve

[xv6](https://github.com/mit-pdos/xv6-riscv) is the small Unix that MIT teaches operating systems with. Here its kernel goes from C to
[Wyve](https://github.com/wyve-lang/wyve), one file at a time. After each file it still has to pass xv6's own tests, `usertests`, and
the programs that run on it stay in C as they are.

What is still C: the first instructions, before the kernel may use its own table of pages (`kernel/start.c`), the memory that the kernel works with
(`kernel/wyve.c`), and four functions that compilers call by themselves (`kernel/string.c`).

| In Wyve | In place of |
|---|---|
| [`wyve/Pages.wyv`](wyve/Pages.wyv): hands out pages of memory | `kernel/kalloc.c` |
| [`wyve/Tables.wyv`](wyve/Tables.wyv): page tables, and what is copied from and to a process | `kernel/vm.c` |
| [`wyve/Locks.wyv`](wyve/Locks.wyv): locks between processors, but for a few instructions in `kernel/lock.S` | `kernel/spinlock.c` |
| [`wyve/SleepLocks.wyv`](wyve/SleepLocks.wyv): locks that a process sleeps for | `kernel/sleeplock.c` |
| [`wyve/Pipes.wyv`](wyve/Pipes.wyv): pipes | `kernel/pipe.c` |
| [`wyve/Blocks.wyv`](wyve/Blocks.wyv): the blocks of the disk that are in memory | `kernel/bio.c` |
| [`wyve/Logs.wyv`](wyve/Logs.wyv): the log, so that a write is on the disk as a whole or not at all | `kernel/log.c` |
| [`wyve/Processes.wyv`](wyve/Processes.wyv): how a process waits, is woken, gives others a turn and is asked to end | a part of `kernel/proc.c` |
| [`wyve/Families.wyv`](wyve/Families.wyv): how a process makes another, ends, and waits for one to end | another part of it |
| [`wyve/Turns.wyv`](wyve/Turns.wyv): which process runs next, on every processor | the scheduler in it |
| [`wyve/Space.wyv`](wyve/Space.wyv): which blocks of the disk are free | a part of `kernel/fs.c` |
| [`wyve/Inodes.wyv`](wyve/Inodes.wyv): files without their names, and what is in them | another part of it |
| [`wyve/Folders.wyv`](wyve/Folders.wyv): folders and paths | the rest of it |
| [`wyve/Files.wyv`](wyve/Files.wyv): open files | `kernel/file.c` |
| [`wyve/Calls.wyv`](wyve/Calls.wyv): the system calls | `kernel/syscall.c`, `kernel/sysfile.c`, `kernel/sysproc.c` |
| [`wyve/Programs.wyv`](wyve/Programs.wyv): how a program from the disk begins | `kernel/exec.c` |
| [`wyve/Clock.wyv`](wyve/Clock.wyv): the time, and waiting for it to pass | a part of `kernel/trap.c` |
| [`wyve/Start.wyv`](wyve/Start.wyv): the order in which all begins | `kernel/main.c` |
| [`wyve/Printer.wyv`](wyve/Printer.wyv) and [`wyve/Stop.wyv`](wyve/Stop.wyv): what the kernel prints, and how it stops | `kernel/printk.c` |
| [`wyve/Traps.wyv`](wyve/Traps.wyv): the way into the kernel for system calls and interrupts, and back | the rest of it |
| [`wyve/Drive.wyv`](wyve/Drive.wyv): the disk, by virtio | `kernel/virtio_disk.c` |
| [`wyve/Interrupts.wyv`](wyve/Interrupts.wyv): which device interrupts | `kernel/plic.c` |
| [`wyve/Serial.wyv`](wyve/Serial.wyv): the serial port | `kernel/uart.c` |
| [`wyve/Console.wyv`](wyve/Console.wyv): what is typed, line by line, and what programs print | `kernel/console.c` |

**Kinds of addresses do not mix.** In C most of them are a `uint64`. Here a page of memory, an address of a process, a table, bytes of the kernel
and a lock are each a struct with one number, which costs nothing, and passing one for another does not compile. A lock is held around the work,
so nobody can forget to give it back.

Wyve has no variables that belong to the whole program and can be changed, so `kernel/wyve.c` has them and says where they are. It also compares
xv6's `struct`s with what the files in `wyve/` have written down of them, so that a difference does not compile.

## Build it and test it

It needs `wyvec` 0.7.0 or later, clang, and what xv6 needs: QEMU for RISC-V and the GNU tools for it.

```console
$ make qemu
$ ./test-xv6.py -q usertests
$ wyvec run tests/disk.wyv -- fs.img
```

The last one looks at the disk from outside, with the machine off: whether the blocks that are marked as used are those that files have, and each
file is in as many folders as it says. `usertests` do not see all of that. It is written in Wyve, too.

All of xv6's tests pass, as they do with the kernel in C: `usertests`, `crash` and `log`, in QEMU with three processors. They are run by hand:
there is no CI yet, as the one that xv6 has knows nothing of `wyvec`. It has not been run on a real board.

## What it is for

Wyve has no pointers that a program can work with. A kernel has to write to memory that it only knows the address of, and how far it gets with
that is what this is to find out.

xv6 is by Frans Kaashoek, Robert Morris, Russ Cox and others at MIT: see [`README`](README) and [`LICENSE`](LICENSE), which also holds for
what is changed here. The first commit is xv6 as it was.
