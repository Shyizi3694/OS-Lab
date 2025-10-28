    .extern trap_handler
    .extern dummy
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
    .endm

    .globl _traps
    .globl __dummy

_traps:

    # save registers and sepc
    addi sp, sp, -34*8
    REGS_SAVE
    csrr t0, sepc
    sd t0, 32*8(sp)
    addi t1, sp, 34*8
    sd t1, 2*8(sp)

    # read params for trap_handler
    mv a1, t0          # a1 = sepc
    csrr a0, scause

    # call trap_handler
    call trap_handler

    # restore registers
    ld t0, 32*8(sp)
    csrw sepc, t0
    REGS_LOAD
    ld sp, 2*8(sp)

    sret

__dummy:
    la t0, dummy
    csrw sepc, t0
    sret