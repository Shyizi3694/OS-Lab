#include "defs.h"
.extern start_kernel
    .extern mm_init
    .extern task_init
    .extern virtio_dev_init
    .extern mbr_init
    .section .text.init # added following lab1 instruction
    .globl _start
_start:

    # ------------------
    # - your code here -
    # ------------------

    la sp, boot_stack_top

    call setup_vm
    call relocate

    call mm_init
    call setup_vm_final
    call task_init

    call virtio_dev_init
    call mbr_init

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
    # li t0, (1<<1)
    # csrs sstatus, t0



    j start_kernel

relocate:
    # set ra = ra + PA2VA_OFFSET
    # set sp = sp + PA2VA_OFFSET (If you have set the sp before)

    ######################
    #   YOUR CODE HERE   #
    ######################

    li t0, PA2VA_OFFSET
    add ra, ra, t0
    add sp, sp, t0

    # need a fence to ensure the new translations are in use
    sfence.vma zero, zero

    # set satp with early_pgtbl

    ######################
    #   YOUR CODE HERE   #
    ######################

    la t0, early_pgtbl
    srli t0, t0, 12    # get PPN

    li t1, 8          # MODE = 8 (SV39)
    slli t1, t1, 60
    or t0, t0, t1

    csrw satp, t0

    ret

    .section .bss.stack
    .globl boot_stack
boot_stack:
    .space 4096 # <-- change to your stack size

    .globl boot_stack_top
boot_stack_top: