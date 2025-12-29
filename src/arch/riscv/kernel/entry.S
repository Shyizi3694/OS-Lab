    #include "defs.h"
    .extern trap_handler
    .extern dummy
    .extern pt_regs
    .section .text.entry
    .align 2

    # define macros to save and recover registers (not include sp)
    .macro REGS_SAVE
        # sd x0, 0*8(sp)    # x0 is always zero, no need to save.
        sd ra, 1*8(sp)      # x1
        # x2 (sp) will be saved explicitly later.
        sd gp, 3*8(sp)      # x3
        sd tp, 4*8(sp)      # x4
        sd t0, 5*8(sp)      # x5
        sd t1, 6*8(sp)      # x6
        sd t2, 7*8(sp)      # x7
        sd s0, 8*8(sp)      # x8
        sd s1, 9*8(sp)      # x9
        sd a0, 10*8(sp)     # x10
        sd a1, 11*8(sp)     # x11
        sd a2, 12*8(sp)     # x12
        sd a3, 13*8(sp)     # x13
        sd a4, 14*8(sp)     # x14
        sd a5, 15*8(sp)     # x15
        sd a6, 16*8(sp)     # x16
        sd a7, 17*8(sp)     # x17
        sd s2, 18*8(sp)     # x18
        sd s3, 19*8(sp)     # x19
        sd s4, 20*8(sp)     # x20
        sd s5, 21*8(sp)     # x21
        sd s6, 22*8(sp)     # x22
        sd s7, 23*8(sp)     # x23
        sd s8, 24*8(sp)     # x24
        sd s9, 25*8(sp)     # x25
        sd s10, 26*8(sp)    # x26
        sd s11, 27*8(sp)    # x27
        sd t3, 28*8(sp)     # x28
        sd t4, 29*8(sp)     # x29
        sd t5, 30*8(sp)     # x30
        sd t6, 31*8(sp)     # x31
        csrr t0, sepc
        sd t0, 32*8(sp)     # save sepc
        csrr t0, sstatus
        sd t0, 33*8(sp)     # save sstatus
        csrr t0, scause
        sd t0, 34*8(sp)     # save scause
        csrr t0, stval
        sd t0, 35*8(sp)     # save stval
    .endm

    .macro REGS_LOAD
        # ld x0, 0*8(sp)    # x0 is always zero, no need to recover.
        ld ra, 1*8(sp)      # x1
        # x2 (sp) will be loaded explicitly later.
        ld gp, 3*8(sp)      # x3
        ld tp, 4*8(sp)      # x4
        ld t0, 5*8(sp)      # x5
        ld t1, 6*8(sp)      # x6
        ld t2, 7*8(sp)      # x7
        ld s0, 8*8(sp)      # x8
        ld s1, 9*8(sp)      # x9
        ld a0, 10*8(sp)     # x10
        ld a1, 11*8(sp)     # x11
        ld a2, 12*8(sp)     # x12
        ld a3, 13*8(sp)     # x13
        ld a4, 14*8(sp)     # x14
        ld a5, 15*8(sp)     # x15
        ld a6, 16*8(sp)     # x16
        ld a7, 17*8(sp)     # x17
        ld s2, 18*8(sp)     # x18
        ld s3, 19*8(sp)     # x19
        ld s4, 20*8(sp)     # x20
        ld s5, 21*8(sp)     # x21
        ld s6, 22*8(sp)     # x22
        ld s7, 23*8(sp)     # x23
        ld s8, 24*8(sp)     # x24
        ld s9, 25*8(sp)     # x25
        ld s10, 26*8(sp)    # x26
        ld s11, 27*8(sp)    # x27
        ld t3, 28*8(sp)     # x28
        ld t4, 29*8(sp)     # x29
        ld t5, 30*8(sp)     # x30
        ld t6, 31*8(sp)     # x31
        ld t0, 32*8(sp)
        csrw sepc, t0       # restore sepc
        ld t0, 33*8(sp)
        csrw sstatus, t0    # restore sstatus
        ld t0, 34*8(sp)
        csrw scause, t0     # restore scause
        ld t0, 35*8(sp)
        csrw stval, t0      # restore stval
    .endm

    .globl _traps
    .globl __dummy
    .globl __switch_to

_traps:
    csrrw sp, sscratch, sp
    bnez sp, _trap_from_user

_traps_from_kernel:
    csrrw sp, sscratch, sp
    add sp, sp, -36*8
    REGS_SAVE
    addi t0, sp, 36*8
    sd t0, 2*8(sp)

    csrr a0, scause
    csrr a1, sepc
    mv a2, sp          # a2 = pointer to pt_regs
    call trap_handler

    REGS_LOAD
    ld sp, 2*8(sp)

    sret

_trap_from_user:
    add sp, sp, -36*8
    REGS_SAVE
    csrr t0, sscratch
    sd t0, 2*8(sp)
    addi t0, sp, 36*8
    csrw sscratch, x0

    csrr a0, scause
    csrr a1, sepc
    mv a2, sp          # a2 = pointer to pt_regs
    call trap_handler
    .globl ret_from_exception
ret_from_exception:    # used by returning from forked process
    ld t0, 2*8(sp)
    csrw sscratch, t0
    REGS_LOAD
    addi sp, sp, 36*8
    csrrw sp, sscratch, sp # 交换回用户栈

    sret


__dummy:
    csrrw sp, sscratch, sp
    sret

__switch_to:

    sd ra, 32(a0)       # save ra to prev->thread.ra
    sd sp, 40(a0)       # save sp to prev->thread.sp
    sd s0, 48(a0)       # save s0 to prev->thread.s[0]
    sd s1, 56(a0)       # save s1 to prev->thread.s[1]
    sd s2, 64(a0)       # save s2 to prev->thread.s[2]
    sd s3, 72(a0)       # save s3 to prev->thread.s[3]
    sd s4, 80(a0)       # save s4 to prev->thread.s[4]
    sd s5, 88(a0)       # save s5 to prev->thread.s[5]
    sd s6, 96(a0)       # save s6 to prev->thread.s[6]
    sd s7, 104(a0)      # save s7 to prev->thread.s[7]
    sd s8, 112(a0)      # save s8 to prev->thread.s[8]
    sd s9, 120(a0)      # save s9 to prev->thread.s[9]
    sd s10, 128(a0)     # save s10 to prev->thread.s[10]
    sd s11, 136(a0)     # save s11 to prev->thread.s[11]
    csrr t0, sepc
    sd t0, 144(a0)    # save sepc to prev->thread.sepc
    csrr t0, sstatus
    sd t0, 152(a0) # save sstatus to prev->thread.sstatus
    csrr t0, sscratch
    sd t0, 160(a0) # save sscratch to prev->thread.sscratch

    ld ra, 32(a1)       # load ra to next->thread.ra
    ld sp, 40(a1)       # load sp to next->thread.sp
    ld s0, 48(a1)       # load s0 to next->thread.s[0]
    ld s1, 56(a1)       # load s1 to next->thread.s[1]
    ld s2, 64(a1)       # load s2 to next->thread.s[2]
    ld s3, 72(a1)       # load s3 to next->thread.s[3]
    ld s4, 80(a1)       # load s4 to next->thread.s[4]
    ld s5, 88(a1)       # load s5 to next->thread.s[5]
    ld s6, 96(a1)       # load s6 to next->thread.s[6]
    ld s7, 104(a1)      # load s7 to next->thread.s[7]
    ld s8, 112(a1)      # load s8 to next->thread.s[8]
    ld s9, 120(a1)      # load s9 to next->thread.s[9]
    ld s10, 128(a1)     # load s10 to next->thread.s[10]
    ld s11, 136(a1)     # load s11 to next->thread.s[11]
    ld t0, 144(a1)
    csrw sepc, t0    # load sepc to next->thread.sepc
    ld t0, 152(a1)
    csrw sstatus, t0 # load sstatus to next->thread.sstatus
    ld t0, 160(a1)
    csrw sscratch, t0 # load sscratch to next->thread.sscratch

    li t0, PA2VA_OFFSET
    ld t1, 168(a1)
    sub t0, t1, t0
    srli t0, t0, 12    # get PPN

    li t1, 8          # MODE = 8 (SV39)
    slli t1, t1, 60
    or t0, t0, t1

    csrw satp, t0

    sfence.vma zero, zero
    ret


    .globl __ret_from_fork
__ret_from_fork:
    # 子进程被调度时，__switch_to 会恢复 callee-saved 寄存器 (包括 sp)
    # 此时 sp 指向子进程的内核栈 (pt_regs 所在位置)
    # 我们直接跳转到上面的恢复逻辑，假装从 trap 返回
    j ret_from_exception
