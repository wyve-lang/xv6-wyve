# What wyve/Traps.wyv needs of the processor: its registers for traps, which only instructions of their own reach.

#include "riscv.h"
#include "memlayout.h"

.text

.macro reads name, register
.globl \name
\name:
        csrr a0, \register
        ret
.endm

.macro writes name, register
.globl \name
\name:
        csrw \register, a0
        ret
.endm

reads read_status, sstatus
writes write_status, sstatus
reads read_cause, scause
reads read_value, stval
reads read_next, sepc
writes write_next, sepc
reads read_table, satp
reads read_time, time

# stimecmp, by its number, as not every assembler knows the name
writes write_alarm, 0x14d

.globl read_processor
read_processor:
        mv a0, tp
        ret

# traps go to kernelvec.S from here on
.globl trap_in_kernel
trap_in_kernel:
        la a0, kernelvec
        csrw stvec, a0
        ret

# and to uservec, at the place where the page of trampoline.S is for a process
.globl trap_in_program
trap_in_program:
        la a0, uservec
        la a1, trampoline
        sub a0, a0, a1
        li a1, TRAMPOLINE
        add a0, a0, a1
        csrw stvec, a0
        ret

# where trampoline.S goes on in the kernel
.globl trap_entry
trap_entry:
        la a0, Traps_ofProgram
        ret

# goes to the program whose table is in a0, by userret there, and does not return
.globl trap_leave
trap_leave:
        la a1, userret
        la a2, trampoline
        sub a1, a1, a2
        li a2, TRAMPOLINE
        add a1, a1, a2
        jr a1

# what was written to memory and to devices before is there before what follows
.globl device_fence
device_fence:
        fence iorw, iorw
        ret

# what was written to the tables has to be there first, and what the processor remembers of old ones has to go
.globl use_table
use_table:
        sfence.vma zero, zero
        csrw satp, a0
        sfence.vma zero, zero
        ret
