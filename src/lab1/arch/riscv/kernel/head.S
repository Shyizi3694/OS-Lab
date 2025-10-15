    .extern start_kernel
    .section .text.init # added following lab1 instruction
    .globl _start
_start:

    # ------------------
    # - your code here -
    # ------------------

    la sp, boot_stack_top

    # set stvec
    la t0, _traps
    csrw stvec, t0

    # set sie
    li t0, (1<<5)
    csrs sie, t0

    # first time interrupt
    #error Unimplemented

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