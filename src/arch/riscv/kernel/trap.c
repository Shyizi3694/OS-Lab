//
// Created by shyizi on 2025/10/15.
//
#include "stdint.h"
#include "printk.h"
#include "clock.h"
#include "proc.h"
#include "syscall.h"
#include "vm.h"
#include "mm.h"
#include "string.h"
#include "defs.h"

extern struct task_struct *current;
extern char _sramdisk[]; // [Lab 5] ELF 镜像在内存中的起始位置
extern uint64_t do_fork(struct pt_regs *regs);

void trap_handler(uint64_t scause, uint64_t sepc, struct pt_regs *regs) {
    // 通过 `scause` 判断 trap 类型
    // 如果是 interrupt 判断是否是 timer interrupt
    // 如果是 timer interrupt 则打印输出相关信息，并通过 `clock_set_next_event()` 设置下一次时钟中断
    // `clock_set_next_event()` 见 4.3.4 节
    // 其他 interrupt / exception 可以直接忽略，推荐打印出来供以后调试

    // #error Unimplemented
    uint64_t interrupt = scause >> 63;
    uint64_t exception_code = scause & 0x7fffffff;
    if (interrupt == 1) // interrupt
    {
        if (exception_code == 5)// timer interrupt
        {
            //printk("[S] Supervisor Mode Timer Interrupt\n");
            clock_set_next_event();
            do_timer();
        }
        else // other interrupt
        {
            printk("Unhandled interrupt type: %d\n", exception_code);
        }
    }
    else // exception
    {
        if (exception_code == 8) { // ecall from U-mode
            uint64_t syscall_num = regs->x[17]; // a7
            uint64_t return_value;

            if (syscall_num == SYSCALL_WRITE) {
                unsigned int fd = regs->x[10]; // a0
                const char* buf = (const char*)regs->x[11]; // a1
                size_t count = regs->x[12]; // a2
                return_value = sys_write(fd, buf, count);
            } else if (syscall_num == SYSCALL_GETPID) {
                return_value = sys_getpid();
            } else if (syscall_num == SYS_CLONE) {  // [Lab 5] 新增
                return_value = do_fork(regs);
            } else if (syscall_num == SYS_READ) {  // [Lab 6] 新增
                unsigned int fd = regs->x[10]; // a0
                const char* buf = (const char*)regs->x[11]; // a1
                size_t count = regs->x[12]; // a2
                return_value = sys_read(fd, buf, count);
            } else if (syscall_num == SYS_OPENAT) { // SYS_OPENAT
                int dirfd = regs->x[10];
                const char *path = (const char *)regs->x[11];
                int flags = regs->x[12];
                return_value = sys_openat(dirfd, path, flags);
            } else if (syscall_num == SYS_CLOSE) { // SYS_CLOSE
                int fd = regs->x[10];
                return_value = sys_close(fd);
            } else if (syscall_num == SYS_LSEEK) { // SYS_LSEEK
                int fd = regs->x[10];
                int64_t offset = regs->x[11];
                int whence = regs->x[12];
                return_value = sys_lseek(fd, offset, whence);
            } else {
                printk("Unhandled syscall number: %d\n", syscall_num);
                return_value = -1; // or some error code
            }

            regs->x[10] = return_value; // a0
            regs->sepc += 4;
        } else if (exception_code == 12 || exception_code == 13 || exception_code == 15) {
            // 缺页异常，这里可以打印详细信息方便调试

            Log(DEEPGREEN "Page Fault! scause: %ld, sepc: 0x%lx, stval: 0x%lx" CLEAR,
            exception_code, sepc, regs->stval);
            // while(1);

            do_page_fault(regs);
        } else {
            Err("Unhandled Exception: scause=%ld, sepc=0x%lx, stval=0x%lx",
                exception_code, regs->sepc, regs->stval);
            while(1);
        }
    }
}


void do_page_fault(struct pt_regs *regs) {
    uint64_t stval = regs->stval;
    uint64_t scause = regs->scause;
    uint64_t va_start = PGROUNDDOWN(stval);

    // 1. 查找 VMA
    struct vm_area_struct *vma = find_vma(&(current->mm), stval);
    if (!vma) {
        Err("PID %d: Segmentation Fault at 0x%lx (No VMA found)", current->pid, stval);
    }

    // 2. 权限检查与 COW 判断
    if (scause == 12 && !(vma->vm_flags & VM_EXEC)) {
        Err("PID %d: Permission Denied (Exec) at 0x%lx", current->pid, stval);
    }
    if (scause == 13 && !(vma->vm_flags & VM_READ)) {
        Err("PID %d: Permission Denied (Read) at 0x%lx", current->pid, stval);
    }

    // Exception 15: Store Page Fault (COW 逻辑)
    if (scause == 15) {
        if (!(vma->vm_flags & VM_WRITE)) {
            Err("PID %d: Permission Denied (Write) at 0x%lx", current->pid, stval);
        }

        uint64_t pa = get_pa(current->pgd, va_start);
        if (pa != 0) {
            // === COW Copy ===
            void *old_page_va = (void *)(pa + PA2VA_OFFSET);

            uint64_t ref_cnt = get_page_refcnt(old_page_va);

            if (ref_cnt == 1) {
                // Reuse: 只有我自己在用，直接恢复写权限
                uint64_t perm = get_pte_perm(vma->vm_flags);
                create_mapping(current->pgd, va_start, pa, PGSIZE, perm);

                printk("\033[34m[COW] PID %d: Reuse Page at VA 0x%lx (PA 0x%lx)\033[0m\n", current->pid, va_start, pa);
            } else {
                // Split: 多人共享，需要拷贝
                void *new_page = alloc_page();
                memcpy(new_page, old_page_va, PGSIZE);

                uint64_t perm = get_pte_perm(vma->vm_flags);
                uint64_t new_pa = (uint64_t)new_page - PA2VA_OFFSET;
                create_mapping(current->pgd, va_start, new_pa, PGSIZE, perm);

                put_page(old_page_va);

                // 现在 ref_cnt 变量是存在的，打印不会报错
                printk("\033[35m[COW] PID %d: Copy Page at VA 0x%lx (PA 0x%lx -> 0x%lx, Ref: %d->%d)\033[0m\n",
                                    current->pid, va_start, pa, new_pa, ref_cnt, ref_cnt-1);
            }

            asm volatile("sfence.vma");
            asm volatile(".word 0x0000100f");
            return;
        }
    }

    // 3. 普通缺页处理 (Demand Paging)
    // 只有当页表中没有映射 (pa == 0) 时才会走到这里
    void *new_page = alloc_page();
    if (!new_page) {
        Err("PID %d: OOM when handling page fault", current->pid);
    }

    // 先全页清零，防止 padding 区域有垃圾数据
    memset(new_page, 0, PGSIZE);

    if (!(vma->vm_flags & VM_ANON)) {
        // [修复] 正确计算拷贝区间，处理 va_start < vma->vm_start 的情况

        uint64_t copy_start = (va_start < vma->vm_start) ? vma->vm_start : va_start;
        uint64_t vma_filesz_end = vma->vm_start + vma->vm_filesz;
        uint64_t va_end = va_start + PGSIZE;
        uint64_t copy_end = (va_end < vma_filesz_end) ? va_end : vma_filesz_end;

        if (copy_end > copy_start) {
            uint64_t copy_len = copy_end - copy_start;
            uint64_t page_offset = copy_start - va_start;
            uint64_t file_offset = vma->vm_pgoff + (copy_start - vma->vm_start);

            memcpy((void *)((uint64_t)new_page + page_offset),
                   (void *)(_sramdisk + file_offset),
                   copy_len);
        }
    }

    uint64_t pa = (uint64_t)new_page - PA2VA_OFFSET;
    uint64_t perm = get_pte_perm(vma->vm_flags);
    create_mapping(current->pgd, va_start, pa, PGSIZE, perm);

    asm volatile("sfence.vma");
    asm volatile(".word 0x0000100f");
}