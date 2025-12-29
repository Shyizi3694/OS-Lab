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

struct pt_regs {
    uint64_t x[32]; // 0-255 bytes
    uint64_t sepc; // 256-263 bytes
    uint64_t sstatus; // 264-271 bytes
    uint64_t scause; // 272-279 bytes
    uint64_t stval; // 280-287 bytes
};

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

uint64_t get_pte_perm(uint64_t vm_flags) {
    uint64_t perm = 0x1; // PTE_V
    perm |= (1 << 4);    // PTE_U (用户态必须置位)

    if (vm_flags & VM_READ)  perm |= (1 << 1); // R
    if (vm_flags & VM_WRITE) perm |= (1 << 2); // W
    if (vm_flags & VM_EXEC)  perm |= (1 << 3); // X
    return perm;
}

void do_page_fault(struct pt_regs *regs) {
    uint64_t stval = regs->stval;
    uint64_t scause = regs->scause;

    // 1. 查找 VMA
    struct vm_area_struct *vma = find_vma(&(current->mm), stval);
    if (!vma) {
        Err("PID %d: Segmentation Fault at 0x%lx (No VMA found)", current->pid, stval);
    }

    // 2. 权限检查
    // Exception 12: Instruction Page Fault
    if (scause == 12 && !(vma->vm_flags & VM_EXEC)) {
        Err("PID %d: Permission Denied (Exec) at 0x%lx", current->pid, stval);
    }
    // Exception 13: Load Page Fault
    if (scause == 13 && !(vma->vm_flags & VM_READ)) {
        Err("PID %d: Permission Denied (Read) at 0x%lx", current->pid, stval);
    }
    // Exception 15: Store Page Fault
    if (scause == 15 && !(vma->vm_flags & VM_WRITE)) {
        Err("PID %d: Permission Denied (Write) at 0x%lx", current->pid, stval);
    }

    // 3. 分配物理页
    void *new_page = alloc_page();
    if (!new_page) {
        Err("PID %d: OOM when handling page fault", current->pid);
    }

    // 计算对齐后的虚拟地址起始位置
    uint64_t va_start = PGROUNDDOWN(stval);

    // 4. 数据填充
    if (vma->vm_flags & VM_ANON) {
        // [匿名页] 直接清零 (例如用户栈)
        memset(new_page, 0, PGSIZE);
    } else {
        // [文件页] 从 ELF 镜像拷贝数据 (例如代码段/数据段)

        // 计算 va_start 相对于 VMA 起始位置的偏移
        uint64_t vma_offset = va_start - vma->vm_start;
        // 计算在 ELF 文件中的偏移
        uint64_t file_offset = vma->vm_pgoff + vma_offset;

        // 计算需要拷贝的字节数
        // 注意处理 BSS 段的情况 (filesz < memsz) 以及最后一页不足 PGSIZE 的情况
        uint64_t copy_len = 0;

        if (vma_offset < vma->vm_filesz) {
            copy_len = vma->vm_filesz - vma_offset;
            if (copy_len > PGSIZE) {
                copy_len = PGSIZE;
            }
            // 执行拷贝
            memcpy(new_page, (void *)(_sramdisk + file_offset), copy_len);
        }

        // 如果拷贝的数据少于一页 (BSS 或段末尾)，剩余部分清零
        if (copy_len < PGSIZE) {
            memset((void *)((uint64_t)new_page + copy_len), 0, PGSIZE - copy_len);
        }
    }

    // 5. 建立映射
    // create_mapping 需要物理地址 (PA)
    uint64_t pa = (uint64_t)new_page - PA2VA_OFFSET;
    uint64_t perm = get_pte_perm(vma->vm_flags);

    Log(YELLOW "[Debug] VMA info: vm_start=0x%lx, vm_pgoff=0x%lx, vm_filesz=0x%lx" CLEAR,
            vma->vm_start, vma->vm_pgoff, vma->vm_filesz);

    uint64_t vma_offset_debug = va_start - vma->vm_start;
    uint64_t file_offset_debug = vma->vm_pgoff + vma_offset_debug;
    Log(YELLOW "[Debug] Copy info: vma_offset=0x%lx, file_offset=0x%lx" CLEAR,
        vma_offset_debug, file_offset_debug);

    uint64_t *src_ptr = (uint64_t *)(_sramdisk + file_offset_debug);
    Log(YELLOW "[Debug] Source (_sramdisk+off) First 8 bytes: 0x%016lx" CLEAR, *src_ptr);

    uint64_t *dst_ptr = (uint64_t *)new_page;
    Log(YELLOW "[Debug] Dest (new_page) First 8 bytes:        0x%016lx" CLEAR, *dst_ptr);

    uint64_t offset_in_page = stval % PGSIZE;
    uint32_t *inst_check = (uint32_t *)((uint64_t)new_page + offset_in_page);
    Log(RED "[Debug] Instruction at fault addr (0x%lx): 0x%08x" CLEAR, stval, *inst_check);

    // Log("PID %d: Map VA 0x%lx -> PA 0x%lx (perm=%lx)", current->pid, va_start, pa, perm);
    create_mapping(current->pgd, va_start, pa, PGSIZE, perm);

    asm volatile("sfence.vma zero, zero");
    asm volatile(".word 0x0000100f");
}