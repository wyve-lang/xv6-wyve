// What stands between the C of xv6 and the part of the kernel that is written in Wyve: the names that each knows the other by.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "proc.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "buf.h"
#include "stat.h"
#include "fcntl.h"
#include "syscall.h"
#include "vm.h"
#include "elf.h"
#include "defs.h"

// wyve/Pages.wyv
void Pages_start(void);
uint64 Pages_take(void);

extern char end[]; // first address after kernel, from kernel.ld

static struct spinlock pages;

uint64
kernel_pages_lock(void)
{
  return (uint64)&pages;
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

void *
kalloc(void)
{
  return (void *)Pages_take();
}

// wyve/Tables.wyv. What is a `Table`, a `Page` or an `Address` there is a number of 64 bits here. Only numbers of 64 bits and bools go from one side to the other: how one of 32 bits is passed on RISC-V is not
// something that wyvec knows yet.
_Bool Tables_to_in_size_from_count_(uint64, uint64, uint64, uint64, uint64);
_Bool Tables_from_in_size_to_count_(uint64, uint64, uint64, uint64, uint64);
uint64 Tables_kernel(void);

extern char etext[];      // the end of the kernel's code, from kernel.ld
extern char trampoline[]; // trampoline.S

pagetable_t kernel_pagetable;

uint64
kernel_text_end(void)
{
  return (uint64)etext;
}

uint64
kernel_trampoline(void)
{
  return (uint64)trampoline;
}

void
kernel_move(uint64 to, uint64 from, uint64 n)
{
  memmove((void *)to, (void *)from, n);
}

void
tables_panic(uint64 reason)
{
  static char *why[] = {
      "walk",
      "mappages: va not aligned",
      "mappages: size not aligned",
      "mappages: size",
      "mappages: remap",
      "uvmunmap: not aligned",
      "freewalk: leaf",
      "uvmclear",
      "kvmmap",
  };
  panic(why[reason]);
}

void
kvminit(void)
{
  kernel_pagetable = (pagetable_t)Tables_kernel();
  proc_mapstacks(kernel_pagetable);
}

void
kvminithart(void)
{
  // what was written to the tables has to be there first, and what the processor remembers of old ones has to go
  sfence_vma();
  w_satp(MAKE_SATP(kernel_pagetable));
  sfence_vma();
}

int
copyout(pagetable_t t, uint64 psz, uint64 dstva, char *src, uint64 len)
{
  return Tables_to_in_size_from_count_(dstva, (uint64)t, psz, (uint64)src, len) ? 0 : -1;
}

int
copyin(pagetable_t t, uint64 psz, char *dst, uint64 srcva, uint64 len)
{
  return Tables_from_in_size_to_count_(srcva, (uint64)t, psz, (uint64)dst, len) ? 0 : -1;
}

// wyve/Locks.wyv, which has the places in these two structs written down
_Static_assert(__builtin_offsetof(struct spinlock, name) == 8 && __builtin_offsetof(struct spinlock, cpu) == 16, "struct spinlock");
_Static_assert(__builtin_offsetof(struct cpu, noff) == 120 && __builtin_offsetof(struct cpu, intena) == 124, "struct cpu");

void Locks_start_named_(uint64, uint64);
void Locks_take_(uint64);
void Locks_give_(uint64);
_Bool Locks_has_(uint64);
void Locks_holdInterrupts(void);
void Locks_releaseInterrupts(void);

uint64
this_processor(void)
{
  return (uint64)mycpu();
}

void
locks_panic(uint64 reason)
{
  static char *why[] = {"acquire", "release", "pop_off - interruptible", "pop_off"};
  panic(why[reason]);
}

void
initlock(struct spinlock *lk, char *name)
{
  Locks_start_named_((uint64)lk, (uint64)name);
}

void
acquire(struct spinlock *lk)
{
  Locks_take_((uint64)lk);
}

void
release(struct spinlock *lk)
{
  Locks_give_((uint64)lk);
}

int
holding(struct spinlock *lk)
{
  return Locks_has_((uint64)lk);
}

void
push_off(void)
{
  Locks_holdInterrupts();
}

void
pop_off(void)
{
  Locks_releaseInterrupts();
}

// wyve/Processes.wyv
#define AT(member, place) (__builtin_offsetof(struct proc, member) == place)
_Static_assert(AT(state, 24) && AT(chan, 32) && AT(killed, 40) && AT(xstate, 44) && AT(pid, 48) && AT(sz, 72) && AT(pagetable, 80) &&
                   sizeof(struct proc) == 360 && NPROC == 64 && SLEEPING == 2 && RUNNABLE == 3 && RUNNING == 4 &&
                   __builtin_offsetof(struct cpu, proc) == 0 && __builtin_offsetof(struct cpu, context) == 8,
               "struct proc");

_Bool Processes_isKilled_(uint64);
void Processes_prepareToWaitFor_(uint64);
void Processes_sleep(void);
void Processes_wakeAllFor_(uint64);

extern struct proc proc[NPROC];

uint64
process_first(void)
{
  return (uint64)proc;
}

void
process_panic(uint64 reason)
{
  static char *why[] = {"sleep_prepare: zero chan", "sched p->lock", "sched locks", "sched RUNNING", "sched interruptible"};
  panic(why[reason]);
}

void Turns_go(void);

void
scheduler(void)
{
  Turns_go();
  for (;;)
    ;
}

void
sleep_prepare(void *chan)
{
  Processes_prepareToWaitFor_((uint64)chan);
}

void
sleep(void)
{
  Processes_sleep();
}

void
wakeup(void *chan)
{
  Processes_wakeAllFor_((uint64)chan);
}

int
killed(struct proc *p)
{
  return Processes_isKilled_((uint64)p);
}

// wyve/Families.wyv
_Static_assert(AT(parent, 56) && AT(kstack, 64) && AT(trapframe, 88) && AT(context, 96) && sizeof(struct context) == 14 * 8 &&
                   UNUSED == 0 && USED == 1 && ZOMBIE == 5 && sizeof(struct trapframe) == 288 && __builtin_offsetof(struct trapframe, a0) == 112,
               "struct proc and struct trapframe");

static struct {
  struct spinlock families, numbers;
  uint64 next, first, started;
} family;
_Static_assert(__builtin_offsetof(typeof(family), numbers) == 24 && __builtin_offsetof(typeof(family), next) == 48, "family");

void Families_start(void);
void Families_mapStacksIn_(uint64);
void Families_makeFirst(void);

void Traps_begin(void);

uint64
family_place(void)
{
  return (uint64)&family;
}

uint64
family_name(void)
{
  return (uint64)"proc";
}

uint64
family_begin(void)
{
  return (uint64)Traps_begin;
}

void
family_panic(uint64 reason)
{
  static char *why[] = {"init exiting", "zombie exit", "kalloc"};
  panic(why[reason]);
}

void
procinit(void)
{
  Families_start();
}

void
proc_mapstacks(pagetable_t t)
{
  Families_mapStacksIn_((uint64)t);
}

void
userinit(void)
{
  Families_makeFirst();
}

// wyve/SleepLocks.wyv
_Static_assert(__builtin_offsetof(struct sleeplock, lk) == 8 && __builtin_offsetof(struct sleeplock, name) == 32 &&
                   __builtin_offsetof(struct sleeplock, pid) == 40, "struct sleeplock");

// wyve/Blocks.wyv
_Static_assert(__builtin_offsetof(struct buf, dev) == 8 && __builtin_offsetof(struct buf, blockno) == 12 &&
                   __builtin_offsetof(struct buf, lock) == 16 && __builtin_offsetof(struct buf, refcnt) == 64 &&
                   __builtin_offsetof(struct buf, prev) == 72 && __builtin_offsetof(struct buf, next) == 80 &&
                   __builtin_offsetof(struct buf, data) == 88 && BSIZE == 1024, "struct buf");

void Blocks_start(void);

static struct spinlock blocks;
static struct buf block[NBUF], block_ends;

uint64
blocks_lock(void)
{
  return (uint64)&blocks;
}

uint64
blocks_ends(void)
{
  return (uint64)&block_ends;
}

uint64
blocks_place(uint64 i)
{
  return (uint64)&block[i];
}

uint64
blocks_count(void)
{
  return NBUF;
}

uint64
blocks_name(void)
{
  return (uint64)"buffer";
}

void
blocks_panic(uint64 reason)
{
  static char *why[] = {"bget: no buffers", "bwrite", "brelse"};
  panic(why[reason]);
}

void
binit(void)
{
  Blocks_start();
}

// wyve/Logs.wyv
static struct {
  struct spinlock lock;
  uint64 start, disk, calls, writing, writes;
  uint count;
  uint number[LOGBLOCKS];
} disklog;
_Static_assert(__builtin_offsetof(typeof(disklog), start) == 24 && __builtin_offsetof(typeof(disklog), count) == 64, "disklog");
_Static_assert(LOGBLOCKS == 30 && MAXOPBLOCKS == 10, "LOG_ROOM and MOST_OF_A_CALL");

uint64
log_place(void)
{
  return (uint64)&disklog;
}

uint64
log_name(void)
{
  return (uint64)"log";
}

void
log_recovering(uint64 index, uint64 number)
{
  printk("recovering tail %d dst %d\n", (int)index, (int)number);
}

void
log_panic(uint64 reason)
{
  static char *why[] = {"log.committing", "too big a transaction", "log_write outside of trans", "the log on the disk is broken"};
  panic(why[reason]);
}

// wyve/Space.wyv
static struct superblock sb;
_Static_assert(sizeof(sb) == 32 && __builtin_offsetof(struct superblock, bmapstart) == 28 && FSMAGIC == 0x10203040, "struct superblock");

uint64
disk_words(void)
{
  return (uint64)&sb;
}

void
disk_full(uint64 what)
{
  printk(what ? "ialloc: no inodes\n" : "balloc: out of blocks\n");
}

void
disk_orphan(uint64 inum)
{
  printk("ireclaim: orphaned inode %d\n", (int)inum);
}

void
disk_panic(uint64 reason)
{
  static char *why[] = {
      "invalid file system", "freeing free block", "iget: no inodes", "ilock", "ilock: no type", "iunlock", "bmap: out of range",
  };
  panic(why[reason]);
}

// wyve/Inodes.wyv. A record on the disk and the end of a `struct inode` are the same.
#define IN(member, place) (__builtin_offsetof(struct inode, member) == place)
#define ON(member, place) (__builtin_offsetof(struct dinode, member) == place)
_Static_assert(IN(dev, 0) && IN(inum, 4) && IN(ref, 8) && IN(lock, 16) && IN(valid, 64) && IN(type, 68) && IN(major, 70) && IN(minor, 72) &&
                   IN(nlink, 74) && IN(size, 76) && IN(addrs, 80) && sizeof(struct inode) == 136 && NINODE == 50,
               "struct inode");
_Static_assert(ON(type, 0) && ON(major, 2) && ON(minor, 4) && ON(nlink, 6) && ON(size, 8) && ON(addrs, 12) && sizeof(struct dinode) == 64 &&
                   NDIRECT == 12,
               "struct dinode");

static struct {
  struct spinlock lock;
  struct inode inode[NINODE];
} itable;
_Static_assert(__builtin_offsetof(typeof(itable), inode) == 24, "itable");

void Inodes_start(void);
// a `Buffer` is a bool and a number

uint64
inode_table(void)
{
  return (uint64)&itable;
}

uint64
inode_name(void)
{
  return (uint64)"inode";
}

void
iinit(void)
{
  Inodes_start();
}

// wyve/Folders.wyv. A `Name` is a place and a length.
_Static_assert(sizeof(struct dirent) == 16 && DIRSIZ == 14 && T_DIR == 1 && ROOTDEV == 1 && ROOTINO == 1, "struct dirent");
_Static_assert(AT(cwd, 336), "struct proc");

void
folder_panic(uint64 reason)
{
  static char *why[] = {"dirlookup not DIR", "dirlookup read"};
  panic(why[reason]);
}

// wyve/Files.wyv
static struct {
  struct spinlock lock;
  uint64 file[NFILE * 5];
} ftable;
_Static_assert(__builtin_offsetof(typeof(ftable), file) == 24 && NFILE == 100 && AT(ofile, 208) && NOFILE == 16 && AT(name, 344), "ftable");

void Files_start(void);

uint64
file_table(void)
{
  return (uint64)&ftable;
}

uint64
file_name(void)
{
  return (uint64)"ftable";
}

void
file_panic(uint64 reason)
{
  static char *why[] = {"filedup", "fileclose", "fileread or filewrite"};
  panic(why[reason]);
}

void
fileinit(void)
{
  Files_start();
}

// wyve/Calls.wyv
_Static_assert(T_FILE == 2 && T_DEVICE == 3 && NDEV == 10 && NLINK_MAX == 32767 && MAXPATH == 128 && MAXARG == 32 && sizeof(struct stat) == 24 &&
                   O_WRONLY == 1 && O_RDWR == 2 && O_CREATE == 0x200 && O_TRUNC == 0x400,
               "what the calls get and give");

uint64
call_pipe_name(void)
{
  return (uint64)"pipe";
}

void
call_panic(void)
{
  panic("unlink: nlink < 1");
}

void
call_unknown(uint64 number, uint64 of)
{
  struct proc *p = (struct proc *)of;
  printk("%d %s: unknown sys call %d\n", p->pid, p->name, (int)number);
}

_Static_assert(SYS_fork == 1 && SYS_exit == 2 && SYS_wait == 3 && SYS_pipe == 4 && SYS_read == 5 && SYS_kill == 6 && SYS_exec == 7 &&
                   SYS_fstat == 8 && SYS_chdir == 9 && SYS_dup == 10 && SYS_getpid == 11 && SYS_sbrk == 12 && SYS_pause == 13 &&
                   SYS_uptime == 14 && SYS_open == 15 && SYS_write == 16 && SYS_mknod == 17 && SYS_unlink == 18 && SYS_link == 19 &&
                   SYS_mkdir == 20 && SYS_close == 21 && SYS_sync == 22 && SBRK_EAGER == 1,
               "the numbers of the calls");

// wyve/Clock.wyv
static struct {
  struct spinlock lock;
  uint64 ticks;
} time;
_Static_assert(__builtin_offsetof(typeof(time), ticks) == 24, "time");

void Clock_start(void);

uint64
clock_place(void)
{
  return (uint64)&time;
}

uint64
clock_name(void)
{
  return (uint64)"time";
}

// wyve/Programs.wyv
_Static_assert(sizeof(struct elfhdr) == 64 && sizeof(struct proghdr) == 56 && ELF_MAGIC == 0x464C457FU && USERSTACK == 1 &&
                   __builtin_offsetof(struct elfhdr, entry) == 24 && __builtin_offsetof(struct elfhdr, phoff) == 32 &&
                   __builtin_offsetof(struct elfhdr, phnum) == 56 && __builtin_offsetof(struct proghdr, off) == 8 &&
                   __builtin_offsetof(struct proghdr, vaddr) == 16 && __builtin_offsetof(struct proghdr, filesz) == 32 &&
                   __builtin_offsetof(struct proghdr, memsz) == 40,
               "struct elfhdr and struct proghdr");
_Static_assert(__builtin_offsetof(struct trapframe, epc) == 24 && __builtin_offsetof(struct trapframe, sp) == 48 &&
                   __builtin_offsetof(struct trapframe, a1) == 120 && __builtin_offsetof(struct trapframe, a7) == 168,
               "struct trapframe");

void
program_panic(void)
{
  panic("loadseg: address should exist");
}

// wyve/Traps.wyv
_Static_assert(__builtin_offsetof(struct trapframe, kernel_satp) == 0 && __builtin_offsetof(struct trapframe, kernel_sp) == 8 &&
                   __builtin_offsetof(struct trapframe, kernel_trap) == 16 && __builtin_offsetof(struct trapframe, kernel_hartid) == 32 &&
                   SSTATUS_SPP == 1 << 8 && SSTATUS_SPIE == 1 << 5,
               "struct trapframe and sstatus");

void Traps_start(void);

void
trap_unknown(uint64 irq)
{
  printk("unexpected interrupt irq=%d\n", (int)irq);
}

void
trap_unexpected(uint64 cause, uint64 epc, uint64 value, uint64 of)
{
  struct proc *p = (struct proc *)of;

  if (p) {
    printk("usertrap(): unexpected scause 0x%lx pid=%d\n", cause, p->pid);
    printk("            sepc=0x%lx stval=0x%lx\n", epc, value);
  } else {
    printk("scause=0x%lx sepc=0x%lx stval=0x%lx\n", cause, epc, value);
  }
}

static char *first_list[] = {"/init", 0};

uint64
trap_first_path(void)
{
  return (uint64)first_list[0];
}

uint64
trap_first_list(void)
{
  return (uint64)first_list;
}

void
trap_panic(uint64 reason)
{
  static char *why[] = {
      "usertrap: not from user mode", "kerneltrap: not from supervisor mode", "kerneltrap: interrupts enabled", "kerneltrap", "exec", "forkret",
  };
  panic(why[reason]);
}

void
trapinit(void)
{
  Clock_start();
}

void
trapinithart(void)
{
  Traps_start();
}

// wyve/Interrupts.wyv
_Static_assert(PLIC == 0x0c000000L && PLIC_SENABLE(1) == PLIC + 0x2180 && PLIC_SPRIORITY(1) == PLIC + 0x203000 &&
                   PLIC_SCLAIM(1) == PLIC + 0x203004 && UART0_IRQ == 10 && VIRTIO0_IRQ == 1,
               "the interrupts of devices");

void Interrupts_start(void);
void Interrupts_startOn_(uint64);

void
plicinit(void)
{
  Interrupts_start();
}

void
plicinithart(void)
{
  Interrupts_startOn_(cpuid());
}

// wyve/Serial.wyv
static struct {
  struct spinlock lock;
  uint busy;
} serial;
_Static_assert(__builtin_offsetof(typeof(serial), busy) == 24 && UART0 == 0x10000000L, "serial");

extern volatile int panicking; // from printk.c
extern volatile int panicked;  // from printk.c

void Serial_sendNow_(uint64);

uint64
serial_place(void)
{
  return (uint64)&serial;
}

uint64
serial_name(void)
{
  return (uint64)"uart";
}

uint64
serial_stopping(void)
{
  return panicking;
}

uint64
serial_stopped(void)
{
  return panicked;
}

void
consputc(int c)
{
  Serial_sendNow_(c & 0xff);
}

// wyve/Console.wyv
static struct {
  struct spinlock lock;
  uint64 count[3];
  char typed[128];
} console;
_Static_assert(__builtin_offsetof(typeof(console), count) == 24 && __builtin_offsetof(typeof(console), typed) == 48 && CONSOLE == 1, "console");

void Console_start(void);

uint64
console_place(void)
{
  return (uint64)&console;
}

uint64
console_name(void)
{
  return (uint64)"cons";
}

void
consoleinit(void)
{
  Console_start();
}

// wyve/Drive.wyv
static _Alignas(16) char drive[1024];
_Static_assert(VIRTIO0 == 0x10001000 && BSIZE % 512 == 0, "the disk");

void Drive_start(void);

uint64
drive_place(void)
{
  return (uint64)drive;
}

uint64
drive_name(void)
{
  return (uint64)"virtio_disk";
}

void
drive_panic(uint64 reason)
{
  static char *why[] = {
      "could not find virtio disk", "virtio disk FEATURES_OK unset", "virtio disk should not be ready", "virtio disk max queue too short",
      "virtio_disk_intr status", "virtio_disk_intr",
  };
  panic(why[reason]);
}

void
virtio_disk_init(void)
{
  Drive_start();
}
