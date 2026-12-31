// What stands between the C of xv6 and the part of the kernel that is written in Wyve: the names that each knows the other by.

#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "riscv.h"
#include "proc.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "buf.h"
#include "stat.h"
#include "defs.h"

// wyve/Pages.wyv
void Pages_start(void);
void Pages_give_(uint64 page);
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

// wyve/Tables.wyv. What is a `Table`, a `Page` or an `Address` there is a number of 64 bits here. Only numbers of 64 bits and bools go from one side to the other: how one of 32 bits is passed on RISC-V is not
// something that wyvec knows yet.
uint64 Tables_slotIn_for_making_(uint64, uint64, _Bool);
uint64 Tables_pageIn_for_(uint64, uint64);
_Bool Tables_has_address_(uint64, uint64);
_Bool Tables_map_size_to_in_with_(uint64, uint64, uint64, uint64, uint64);
void Tables_unmap_pages_in_giving_(uint64, uint64, uint64, _Bool);
void Tables_close_in_(uint64, uint64);
uint64 Tables_empty(void);
uint64 Tables_grow_from_to_with_(uint64, uint64, uint64, uint64);
uint64 Tables_shrink_from_to_(uint64, uint64, uint64);
_Bool Tables_copy_to_size_(uint64, uint64, uint64);
void Tables_give_size_(uint64, uint64);
uint64 Tables_missing_in_size_(uint64, uint64, uint64);
_Bool Tables_to_in_size_from_count_(uint64, uint64, uint64, uint64, uint64);
_Bool Tables_from_in_size_to_count_(uint64, uint64, uint64, uint64, uint64);
_Bool Tables_textFrom_in_size_to_count_(uint64, uint64, uint64, uint64, uint64);
void Tables_mapKernel_to_size_in_with_(uint64, uint64, uint64, uint64, uint64);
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

void
kvmmap(pagetable_t t, uint64 va, uint64 pa, uint64 sz, int perm)
{
  Tables_mapKernel_to_size_in_with_(va, pa, sz, (uint64)t, perm);
}

pte_t *
walk(pagetable_t t, uint64 va, int alloc)
{
  return (pte_t *)Tables_slotIn_for_making_((uint64)t, va, alloc != 0);
}

uint64
walkaddr(pagetable_t t, uint64 va)
{
  return Tables_pageIn_for_((uint64)t, va);
}

int
mappages(pagetable_t t, uint64 va, uint64 size, uint64 pa, int perm)
{
  return Tables_map_size_to_in_with_(va, size, pa, (uint64)t, perm) ? 0 : -1;
}

pagetable_t
uvmcreate(void)
{
  return (pagetable_t)Tables_empty();
}

void
uvmunmap(pagetable_t t, uint64 va, uint64 npages, int do_free)
{
  Tables_unmap_pages_in_giving_(va, npages, (uint64)t, do_free != 0);
}

uint64
uvmalloc(pagetable_t t, uint64 oldsz, uint64 newsz, int xperm)
{
  return Tables_grow_from_to_with_((uint64)t, oldsz, newsz, xperm);
}

uint64
uvmdealloc(pagetable_t t, uint64 oldsz, uint64 newsz)
{
  return Tables_shrink_from_to_((uint64)t, oldsz, newsz);
}

int
uvmcopy(pagetable_t old, pagetable_t new, uint64 sz)
{
  return Tables_copy_to_size_((uint64)old, (uint64)new, sz) ? 0 : -1;
}

void
uvmfree(pagetable_t t, uint64 sz)
{
  Tables_give_size_((uint64)t, sz);
}

void
uvmclear(pagetable_t t, uint64 va)
{
  Tables_close_in_(va, (uint64)t);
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

int
copyinstr(pagetable_t t, uint64 psz, char *dst, uint64 srcva, uint64 max)
{
  return Tables_textFrom_in_size_to_count_(srcva, (uint64)t, psz, (uint64)dst, max) ? 0 : -1;
}

uint64
vmfault(pagetable_t t, uint64 psz, uint64 va, int read)
{
  return Tables_missing_in_size_(va, (uint64)t, psz);
}

int
ismapped(pagetable_t t, uint64 va)
{
  return Tables_has_address_((uint64)t, va);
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

void Processes_kill_(uint64);
_Bool Processes_isKilled_(uint64);
void Processes_prepareToWaitFor_(uint64);
void Processes_sleep(void);
void Processes_yield(void);
void Processes_wakeAllFor_(uint64);
_Bool Processes_killNumber_(uint64);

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

void Processes_letOthersRun(void);
void Turns_go(void);

void
sched(void)
{
  Processes_letOthersRun();
}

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
yield(void)
{
  Processes_yield();
}

void
wakeup(void *chan)
{
  Processes_wakeAllFor_((uint64)chan);
}

int
kkill(int pid)
{
  return Processes_killNumber_((uint)pid) ? 0 : -1;
}

void
setkilled(struct proc *p)
{
  Processes_kill_((uint64)p);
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
  uint64 next, first;
} family;
_Static_assert(__builtin_offsetof(typeof(family), numbers) == 24 && __builtin_offsetof(typeof(family), next) == 48, "family");

void Families_start(void);
void Families_mapStacksIn_(uint64);
uint64 Families_tableWith_(uint64);
void Families_giveTable_size_(uint64, uint64);
void Families_makeFirst(void);
_Bool Families_grow_(long);
uint64 Families_fork(void);
void Families_endWith_(uint64);
uint64 Families_waitWritingTo_(uint64);

void forkret(void);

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
  return (uint64)forkret;
}

void
family_root(uint64 p)
{
  ((struct proc *)p)->cwd = namei("/");
}

void
family_share(uint64 from, uint64 to)
{
  struct proc *p = (struct proc *)from, *np = (struct proc *)to;

  for (int i = 0; i < NOFILE; i++)
    if (p->ofile[i])
      np->ofile[i] = filedup(p->ofile[i]);
  np->cwd = idup(p->cwd);
  safestrcpy(np->name, p->name, sizeof(p->name));
}

void
family_leave(uint64 of)
{
  struct proc *p = (struct proc *)of;

  for (int fd = 0; fd < NOFILE; fd++) {
    if (p->ofile[fd]) {
      fileclose(p->ofile[fd]);
      p->ofile[fd] = 0;
    }
  }
  begin_op();
  iput(p->cwd);
  end_op();
  p->cwd = 0;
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

pagetable_t
proc_pagetable(struct proc *p)
{
  return (pagetable_t)Families_tableWith_((uint64)p->trapframe);
}

void
proc_freepagetable(pagetable_t t, uint64 sz)
{
  Families_giveTable_size_((uint64)t, sz);
}

void
userinit(void)
{
  Families_makeFirst();
}

int
growproc(int n)
{
  return Families_grow_(n) ? 0 : -1;
}

int
kfork(void)
{
  uint64 pid = Families_fork();
  return pid ? (int)pid : -1;
}

void
kexit(int status)
{
  Families_endWith_((uint)status);
  for (;;)
    ;
}

int
kwait(uint64 addr)
{
  uint64 pid = Families_waitWritingTo_(addr);
  return pid ? (int)pid : -1;
}

// wyve/SleepLocks.wyv
_Static_assert(__builtin_offsetof(struct sleeplock, lk) == 8 && __builtin_offsetof(struct sleeplock, name) == 32 &&
                   __builtin_offsetof(struct sleeplock, pid) == 40, "struct sleeplock");

void SleepLocks_start_named_(uint64, uint64);
void SleepLocks_take_(uint64);
void SleepLocks_give_(uint64);
_Bool SleepLocks_has_(uint64);

void
initsleeplock(struct sleeplock *lk, char *name)
{
  SleepLocks_start_named_((uint64)lk, (uint64)name);
}

void
acquiresleep(struct sleeplock *lk)
{
  SleepLocks_take_((uint64)lk);
}

void
releasesleep(struct sleeplock *lk)
{
  SleepLocks_give_((uint64)lk);
}

int
holdingsleep(struct sleeplock *lk)
{
  return SleepLocks_has_((uint64)lk);
}

// wyve/Pipes.wyv. A pipe has two files, which are still in C.
uint64 Pipes_startNamed_(uint64);
void Pipes_close_writing_(uint64, _Bool);
long Pipes_write_from_count_(uint64, uint64, long);
long Pipes_read_to_count_(uint64, uint64, long);

int
pipealloc(struct file **f0, struct file **f1)
{
  uint64 pipe;

  *f1 = 0;
  if ((*f0 = filealloc()) == 0 || (*f1 = filealloc()) == 0 || (pipe = Pipes_startNamed_((uint64)"pipe")) == 0) {
    if (*f0)
      fileclose(*f0);
    if (*f1)
      fileclose(*f1);
    return -1;
  }
  (*f0)->type = (*f1)->type = FD_PIPE;
  (*f0)->readable = (*f1)->writable = 1;
  (*f0)->writable = (*f1)->readable = 0;
  (*f0)->pipe = (*f1)->pipe = (struct pipe *)pipe;
  return 0;
}

void
pipeclose(struct pipe *pi, int writable)
{
  Pipes_close_writing_((uint64)pi, writable != 0);
}

int
pipewrite(struct pipe *pi, uint64 addr, int n)
{
  return Pipes_write_from_count_((uint64)pi, addr, n);
}

int
piperead(struct pipe *pi, uint64 addr, int n)
{
  return Pipes_read_to_count_((uint64)pi, addr, n);
}

// wyve/Blocks.wyv
_Static_assert(__builtin_offsetof(struct buf, dev) == 8 && __builtin_offsetof(struct buf, blockno) == 12 &&
                   __builtin_offsetof(struct buf, lock) == 16 && __builtin_offsetof(struct buf, refcnt) == 64 &&
                   __builtin_offsetof(struct buf, prev) == 72 && __builtin_offsetof(struct buf, next) == 80 &&
                   __builtin_offsetof(struct buf, data) == 88 && BSIZE == 1024, "struct buf");

void Blocks_start(void);
uint64 Blocks_take_of_(uint64, uint64);
void Blocks_write_(uint64);
void Blocks_give_(uint64);
void Blocks_keep_(uint64);
void Blocks_release_(uint64);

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
blocks_move(uint64 b, _Bool writing)
{
  virtio_disk_rw((struct buf *)b, writing);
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

struct buf *
bread(uint dev, uint blockno)
{
  return (struct buf *)Blocks_take_of_(blockno, dev);
}

void
bwrite(struct buf *b)
{
  Blocks_write_((uint64)b);
}

void
brelse(struct buf *b)
{
  Blocks_give_((uint64)b);
}

void
bpin(struct buf *b)
{
  Blocks_keep_((uint64)b);
}

void
bunpin(struct buf *b)
{
  Blocks_release_((uint64)b);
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

void Logs_startAt_of_(uint64, uint64);
void Logs_beginCall(void);
void Logs_endCall(void);
void Logs_write_(uint64);
void Logs_waitForDisk(void);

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

void
initlog(int dev, struct superblock *sb)
{
  Logs_startAt_of_(sb->logstart, dev);
}

void
begin_op(void)
{
  Logs_beginCall();
}

void
end_op(void)
{
  Logs_endCall();
}

void
log_write(struct buf *b)
{
  Logs_write_((uint64)b);
}

uint64
sys_sync(void)
{
  Logs_waitForDisk();
  return 0;
}

// wyve/Space.wyv
static struct superblock sb;
_Static_assert(sizeof(sb) == 32 && __builtin_offsetof(struct superblock, bmapstart) == 28 && FSMAGIC == 0x10203040, "struct superblock");

void Space_readFrom_(uint64);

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
void Inodes_reclaimOf_(uint64);
uint64 Inodes_makeKind_of_(uint64, uint64);
uint64 Inodes_find_of_(uint64, uint64);
uint64 Inodes_share_(uint64);
void Inodes_leave_(uint64);
void Inodes_take_(uint64);
void Inodes_give_(uint64);
void Inodes_writeRecord_(uint64);
void Inodes_empty_(uint64);
// a `Buffer` is a bool and a number
long Inodes_read_to_from_count_(uint64, _Bool, uint64, uint64, uint64);
long Inodes_write_from_at_count_(uint64, _Bool, uint64, uint64, uint64);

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

void
fsinit(int dev)
{
  Space_readFrom_(dev);
  initlog(dev, &sb);
  Inodes_reclaimOf_(dev);
}

struct inode *
ialloc(uint dev, short type)
{
  return (struct inode *)Inodes_makeKind_of_(type, dev);
}

struct inode *
iget(uint dev, uint inum)
{
  return (struct inode *)Inodes_find_of_(inum, dev);
}

struct inode *
idup(struct inode *ip)
{
  return (struct inode *)Inodes_share_((uint64)ip);
}

void
ilock(struct inode *ip)
{
  Inodes_take_((uint64)ip);
}

void
iunlock(struct inode *ip)
{
  Inodes_give_((uint64)ip);
}

void
iput(struct inode *ip)
{
  Inodes_leave_((uint64)ip);
}

void
iunlockput(struct inode *ip)
{
  Inodes_give_((uint64)ip);
  Inodes_leave_((uint64)ip);
}

void
iupdate(struct inode *ip)
{
  Inodes_writeRecord_((uint64)ip);
}

void
itrunc(struct inode *ip)
{
  Inodes_empty_((uint64)ip);
}

void
stati(struct inode *ip, struct stat *st)
{
  st->dev = ip->dev;
  st->ino = ip->inum;
  st->type = ip->type;
  st->nlink = ip->nlink;
  st->size = ip->size;
}

int
readi(struct inode *ip, int user_dst, uint64 dst, uint off, uint n)
{
  return Inodes_read_to_from_count_((uint64)ip, user_dst != 0, dst, off, n);
}

int
writei(struct inode *ip, int user_src, uint64 src, uint off, uint n)
{
  return Inodes_write_from_at_count_((uint64)ip, user_src != 0, src, off, n);
}

// wyve/Folders.wyv. A `Name` is a place and a length.
_Static_assert(sizeof(struct dirent) == 16 && DIRSIZ == 14 && T_DIR == 1 && ROOTDEV == 1 && ROOTINO == 1, "struct dirent");
_Static_assert(AT(cwd, 336), "struct proc");

uint64 Folders_find_in_(uint64, uint64, uint64);
_Bool Folders_add_as_to_(uint64, uint64, uint64, uint64);
uint64 Folders_at_(uint64);
uint64 Folders_parentOf_(uint64);
void Folders_copyLastNameOf_to_(uint64, uint64);

void
folder_panic(uint64 reason)
{
  static char *why[] = {"dirlookup not DIR", "dirlookup read"};
  panic(why[reason]);
}

static uint64
name_length(const char *name)
{
  int n = 0;
  while (n < DIRSIZ && name[n])
    n++;
  return n;
}

int
namecmp(const char *s, const char *t)
{
  return strncmp(s, t, DIRSIZ);
}

struct inode *
dirlookup(struct inode *dp, char *name, uint *poff)
{
  uint64 found = Folders_find_in_((uint64)name, name_length(name), (uint64)dp);
  if (found == 0)
    return 0;
  if (poff)
    *poff = found >> 16;
  return iget(dp->dev, found & 0xffff);
}

int
dirlink(struct inode *dp, char *name, uint inum)
{
  return Folders_add_as_to_(inum, (uint64)name, name_length(name), (uint64)dp) ? 0 : -1;
}

struct inode *
namei(char *path)
{
  return (struct inode *)Folders_at_((uint64)path);
}

struct inode *
nameiparent(char *path, char *name)
{
  Folders_copyLastNameOf_to_((uint64)path, (uint64)name);
  return (struct inode *)Folders_parentOf_((uint64)path);
}
