# What wyve/Locks.wyv needs that is one instruction of the processor.

.text

.globl lock_swap
lock_swap:
        li a1, 1
        amoswap.w.aq a0, a1, (a0)
        ret

.globl lock_clear
lock_clear:
        fence rw, w
        sw zero, 0(a0)
        ret

# the second bit of sstatus lets interrupts in
.globl interrupts_wait
interrupts_wait:
        csrrci a0, sstatus, 2
        andi a0, a0, 2
        ret

.globl interrupts_come
interrupts_come:
        csrsi sstatus, 2
        ret

.globl interrupts_are_on
interrupts_are_on:
        csrr a0, sstatus
        andi a0, a0, 2
        ret
