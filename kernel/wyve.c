// The memory that the kernel in wyve/ works with: Wyve has no variables of its own that last, so C has them and says where they are. The
// types are xv6's, and what wyve/ has written down of them is compared here.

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

void *memmove(void *, const void *, uint);

static struct proc proc[NPROC];
struct cpu cpus[NCPU];

// wyve/Pages.wyv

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

// wyve/Tables.wyv
extern char etext[];      // the end of the kernel's code, from kernel.ld
extern char trampoline[]; // trampoline.S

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

// wyve/Locks.wyv, which has the places in these two structs written down
_Static_assert(__builtin_offsetof(struct spinlock, name) == 8 && __builtin_offsetof(struct spinlock, cpu) == 16, "struct spinlock");
_Static_assert(__builtin_offsetof(struct cpu, noff) == 120 && __builtin_offsetof(struct cpu, intena) == 124, "struct cpu");

uint64
this_processor(void)
{
  return (uint64)&cpus[r_tp()];
}

// wyve/Processes.wyv
#define AT(member, place) (__builtin_offsetof(struct proc, member) == place)
_Static_assert(AT(state, 24) && AT(chan, 32) && AT(killed, 40) && AT(xstate, 44) && AT(pid, 48) && AT(sz, 72) && AT(pagetable, 80) &&
                   sizeof(struct proc) == 360 && NPROC == 64 && SLEEPING == 2 && RUNNABLE == 3 && RUNNING == 4 &&
                   __builtin_offsetof(struct cpu, proc) == 0 && __builtin_offsetof(struct cpu, context) == 8,
               "struct proc");

uint64
process_first(void)
{
  return (uint64)proc;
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

void Traps_begin(void);

uint64
family_place(void)
{
  return (uint64)&family;
}

uint64
family_begin(void)
{
  return (uint64)Traps_begin;
}

// wyve/SleepLocks.wyv
_Static_assert(__builtin_offsetof(struct sleeplock, lk) == 8 && __builtin_offsetof(struct sleeplock, name) == 32 &&
                   __builtin_offsetof(struct sleeplock, pid) == 40, "struct sleeplock");

// wyve/Blocks.wyv
_Static_assert(__builtin_offsetof(struct buf, dev) == 8 && __builtin_offsetof(struct buf, blockno) == 12 &&
                   __builtin_offsetof(struct buf, lock) == 16 && __builtin_offsetof(struct buf, refcnt) == 64 &&
                   __builtin_offsetof(struct buf, prev) == 72 && __builtin_offsetof(struct buf, next) == 80 &&
                   __builtin_offsetof(struct buf, data) == 88 && BSIZE == 1024, "struct buf");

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

// wyve/Space.wyv
static struct superblock sb;
_Static_assert(sizeof(sb) == 32 && __builtin_offsetof(struct superblock, bmapstart) == 28 && FSMAGIC == 0x10203040, "struct superblock");

uint64
disk_words(void)
{
  return (uint64)&sb;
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

uint64
inode_table(void)
{
  return (uint64)&itable;
}

// wyve/Folders.wyv. A `Name` is a place and a length.
_Static_assert(sizeof(struct dirent) == 16 && DIRSIZ == 14 && T_DIR == 1 && ROOTDEV == 1 && ROOTINO == 1, "struct dirent");
_Static_assert(AT(cwd, 336), "struct proc");

// wyve/Files.wyv
static struct {
  struct spinlock lock;
  uint64 file[NFILE * 5];
} ftable;
_Static_assert(__builtin_offsetof(typeof(ftable), file) == 24 && NFILE == 100 && AT(ofile, 208) && NOFILE == 16 && AT(name, 344), "ftable");

uint64
file_table(void)
{
  return (uint64)&ftable;
}

// wyve/Calls.wyv
_Static_assert(T_FILE == 2 && T_DEVICE == 3 && NDEV == 10 && NLINK_MAX == 32767 && MAXPATH == 128 && MAXARG == 32 && sizeof(struct stat) == 24 &&
                   O_WRONLY == 1 && O_RDWR == 2 && O_CREATE == 0x200 && O_TRUNC == 0x400,
               "what the calls get and give");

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

uint64
clock_place(void)
{
  return (uint64)&time;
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

// wyve/Traps.wyv
_Static_assert(__builtin_offsetof(struct trapframe, kernel_satp) == 0 && __builtin_offsetof(struct trapframe, kernel_sp) == 8 &&
                   __builtin_offsetof(struct trapframe, kernel_trap) == 16 && __builtin_offsetof(struct trapframe, kernel_hartid) == 32 &&
                   SSTATUS_SPP == 1 << 8 && SSTATUS_SPIE == 1 << 5,
               "struct trapframe and sstatus");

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

// wyve/Interrupts.wyv
_Static_assert(PLIC == 0x0c000000L && PLIC_SENABLE(1) == PLIC + 0x2180 && PLIC_SPRIORITY(1) == PLIC + 0x203000 &&
                   PLIC_SCLAIM(1) == PLIC + 0x203004 && UART0_IRQ == 10 && VIRTIO0_IRQ == 1,
               "the interrupts of devices");

// wyve/Serial.wyv
static struct {
  struct spinlock lock;
  uint busy;
} serial;
_Static_assert(__builtin_offsetof(typeof(serial), busy) == 24 && UART0 == 0x10000000L, "serial");

uint64
serial_place(void)
{
  return (uint64)&serial;
}

// wyve/Console.wyv
static struct {
  struct spinlock lock;
  uint64 count[3];
  char typed[128];
} console;
_Static_assert(__builtin_offsetof(typeof(console), count) == 24 && __builtin_offsetof(typeof(console), typed) == 48 && CONSOLE == 1, "console");

uint64
console_place(void)
{
  return (uint64)&console;
}

// wyve/Drive.wyv
static _Alignas(16) char drive[1024];
_Static_assert(VIRTIO0 == 0x10001000 && BSIZE % 512 == 0, "the disk");

uint64
drive_place(void)
{
  return (uint64)drive;
}

// wyve/Stop.wyv
static uint stop[2];

uint64
stop_place(void)
{
  return (uint64)stop;
}

// wyve/Printer.wyv
static struct spinlock printer;

uint64
printer_place(void)
{
  return (uint64)&printer;
}

// wyve/Start.wyv
static uint64 begin[2];

uint64
start_place(void)
{
  return (uint64)begin;
}
