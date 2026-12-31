# xv6 in Wyve

[xv6](https://github.com/mit-pdos/xv6-riscv) is the small Unix that MIT teaches operating systems with. Here its kernel goes from C to
[Wyve](https://github.com/wyve-lang/wyve), one file at a time. After each file it still has to pass xv6's own tests, `usertests`, and
the programs that run on it stay in C as they are.

**The kernel is still C, except for one file.**

| In Wyve | In place of |
|---|---|
| [`wyve/Pages.wyv`](wyve/Pages.wyv): hands out pages of memory | `kernel/kalloc.c` |

`kernel/wyve.c` has the names by which the two sides call each other. It gets smaller again as more of the kernel is in Wyve.

## Build it and test it

It needs `wyvec` from the branch `develop` of Wyve, clang, and what xv6 needs: QEMU for RISC-V and the GNU tools for it.

```console
$ make qemu
$ ./test-xv6.py -q usertests
```

There is no CI yet: the one that xv6 has knows nothing of `wyvec`. So far the quick tests have been run, `usertests -q`, in QEMU with three processors. It has not been run on a real board.

## What it is for

Wyve has no pointers that a program can work with. A kernel has to write to memory that it only knows the address of, and how far it gets with
that is what this is to find out.

xv6 is by Frans Kaashoek, Robert Morris, Russ Cox and others at MIT: see [`README`](README) and [`LICENSE`](LICENSE), which also holds for
what is changed here. The first commit is xv6 as it was.
