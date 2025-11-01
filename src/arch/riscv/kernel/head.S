.extern start_kernel
    .extern mm_init
    .extern task_init
    .section .text.init # added following lab1 instruction
    .globl _start
_start:

    # ------------------
    # - your code here -
    # ------------------

    la sp, boot_stack_top

    call mm_init
    call task_init

    # set stvec
    la t0, _traps
    csrw stvec, t0

    # set sie
    li t0, (1<<5)
    csrs sie, t0

    # first time interrupt
    rdtime t0
    li t1, 1000000
    add t0, t0, t1
    mv a0, t0
    li a6, 0x0
    li a7, 0x54494d45
    ecall

    # set sstatus
    li t0, (1<<1)
    csrs sstatus, t0



    j start_kernel

    .section .bss.stack
    .globl boot_stack
boot_stack:
    .space 4096 # <-- change to your stack size

    .globl boot_stack_top
boot_stack_top: