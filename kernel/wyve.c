// What stands between the C of xv6 and the part of the kernel that is written in Wyve: the names that each knows the other by.

#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

// wyve/Pages.wyv
void Pages_start(void);
void Pages_give_(uint64 page);
uint64 Pages_take(void);

extern char end[]; // first address after kernel, from kernel.ld

static struct spinlock pages;

void
kmem_acquire(void)
{
  acquire(&pages);
}

void
kmem_release(void)
{
  release(&pages);
}

uint64
kernel_end(void)
{
  return (uint64)end;
}

void
kmem_bad(void)
{
  panic("kfree");
}

void
kinit(void)
{
  initlock(&pages, "kmem");
  Pages_start();
}

void
kfree(void *pa)
{
  Pages_give_((uint64)pa);
}

void *
kalloc(void)
{
  return (void *)Pages_take();
}
