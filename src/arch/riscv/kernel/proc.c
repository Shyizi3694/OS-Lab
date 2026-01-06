#include "mm.h"
#include "defs.h"
#include "proc.h"
#include "stdlib.h"
#include "printk.h"
#include "string.h"
#include "vm.h"
#include "elf.h"
#include "fs.h"

extern void __dummy();
extern void __switch_to(struct task_struct *prev, struct task_struct *next);
extern char _sramdisk[];
extern char _eramdisk[];
extern void __ret_from_fork();

struct task_struct *idle;
struct task_struct *current;
struct task_struct *task[NR_TASKS];
int nr_tasks = 0;

static void load_program(struct task_struct *task) {
    Elf64_Ehdr *ehdr = (Elf64_Ehdr *)_sramdisk;

    if (ehdr->e_ident[0] != 0x7f || ehdr->e_ident[1] != 'E' ||
        ehdr->e_ident[2] != 'L' || ehdr->e_ident[3] != 'F') {
        printk("Error: Not a valid ELF file!\n");
        return;
        }

    Elf64_Phdr *phdrs = (Elf64_Phdr *)(_sramdisk + ehdr->e_phoff);

    for (int i = 0; i < ehdr->e_phnum; ++i) {
        Elf64_Phdr *phdr = phdrs + i;

        if (phdr->p_type == PT_LOAD) {

            uint64_t pages_needed = (phdr->p_memsz + PGSIZE - 1) / PGSIZE;

            void *segment_base = alloc_pages(pages_needed);

            uint64_t alloc_size = pages_needed * PGSIZE;
            memset(segment_base, 0, alloc_size);

            uint64_t page_offset = phdr->p_vaddr & (PGSIZE - 1);
            void *dst = (void *)((uint64_t)segment_base + page_offset);

            memcpy(dst, (void *)(_sramdisk + phdr->p_offset), phdr->p_filesz);

            uint64_t perm = 0b10001;
            if (phdr->p_flags & PF_R) perm |= (1 << 1); // R
            if (phdr->p_flags & PF_W) perm |= (1 << 2); // W
            if (phdr->p_flags & PF_X) perm |= (1 << 3); // X

            create_mapping(task->pgd,
                           phdr->p_vaddr,
                           (uint64_t)segment_base - PA2VA_OFFSET,
                           phdr->p_memsz,
                           perm);
        }
    }

    task->thread.sepc = ehdr->e_entry;
}

void task_init() {
    srand(2024);

    // 1. 调用 kalloc() 为 idle 分配一个物理页
    // 2. 设置 state 为 TASK_RUNNING;
    // 3. 由于 idle 不参与调度，可以将其 counter / priority 设置为 0
    // 4. 设置 idle 的 pid 为 0
    // 5. 将 current 和 task[0] 指向 idle

    /* YOUR CODE HERE */
    idle = (struct task_struct *)kalloc();
    idle->state = TASK_RUNNING;
    idle->counter = 0;
    idle->priority = 0;
    idle->pid = 0;
    task[0] = idle;
    current = idle;

    nr_tasks = 1;

    // 1. 参考 idle 的设置，为 task[1] ~ task[NR_TASKS - 1] 进行初始化
    // 2. 其中每个线程的 state 为 TASK_RUNNING, 此外，counter 和 priority 进行如下赋值：
    //     - counter  = 0;
    //     - priority = rand() 产生的随机数（控制范围在 [PRIORITY_MIN, PRIORITY_MAX] 之间）
    // 3. 为 task[1] ~ task[NR_TASKS - 1] 设置 thread_struct 中的 ra 和 sp
    //     - ra 设置为 __dummy（见 4.2.2）的地址
    //     - sp 设置为该线程申请的物理页的高地址

    /* YOUR CODE HERE */
    // for (int i = 1; i < NR_TASKS; ++i) {
    int i = 1;
    task[i] = (struct task_struct *)kalloc();
    task[i]->state = TASK_RUNNING;
    task[i]->counter = 0;
    task[i]->priority = (rand() % (PRIORITY_MAX - PRIORITY_MIN + 1)) + PRIORITY_MIN;
    task[i]->pid = i;

    task[i]->thread.ra = (uint64_t)&__dummy;
    task[i]->thread.sp = (uint64_t)task[i] + PGSIZE;
    // task[i]->thread.sepc = USER_START;
    task[i]->thread.sstatus = 1 << 18;
    task[i]->thread.sscratch = USER_END;

    task[i]->files = file_init();
    if (task[i]->files == NULL) {
        printk("panic: file_init failed for task 1\n");
    }

    // setup page table for each task
    task[i]->pgd = (uint64_t *)alloc_page();
    memcpy(task[i]->pgd, swapper_pg_dir, PGSIZE);

    // map ramdisk
    // load_program(task[i]);

    // printk("Task %d: map uapp va 0x%lx to pa 0x%lx, size 0x%lx\n", i, USER_START, (uint64_t)task_i_uapp - PA2VA_OFFSET, uapp_size);
    // check_mapping(task[i]->pgd, USER_START, (uint64_t)task_i_uapp - PA2VA_OFFSET, 0b11111);

    // map user stack
    // uint64_t* task_i_ustack = (uint64_t *)alloc_page();
    // create_mapping(task[i]->pgd, USER_END - PGSIZE, (uint64_t)task_i_ustack - PA2VA_OFFSET, PGSIZE, 0b11111);

    // printk("Task %d: map ustack va 0x%lx to pa 0x%lx, size 0x%lx\n", i, USER_END - PGSIZE, (uint64_t)task_i_ustack - PA2VA_OFFSET, PGSIZE);
    // check_mapping(task[i]->pgd, USER_END - PGSIZE, (uint64_t)task_i_ustack - PA2VA_OFFSET, 0b11111);

    // [E] 解析 ELF 头并建立 VMA 映射 (Demand Paging)
    // [修正 2] 继续使用 _sramdisk
    Elf64_Ehdr *ehdr = (Elf64_Ehdr *)_sramdisk;

    if (ehdr->e_ident[EI_MAG0] != ELFMAG0 ||
        ehdr->e_ident[EI_MAG1] != ELFMAG1 ||
        ehdr->e_ident[EI_MAG2] != ELFMAG2 ||
        ehdr->e_ident[EI_MAG3] != ELFMAG3) {
        Err("Not a valid ELF file!");
        }

    // 设置程序入口点 sepc
    task[i]->thread.sepc = ehdr->e_entry;

    // 遍历 Program Headers，建立代码段/数据段的 VMA
    Elf64_Phdr *phdrs = (Elf64_Phdr *)(_sramdisk + ehdr->e_phoff);
    for (int j = 0; j < ehdr->e_phnum; j++) {
        if (phdrs[j].p_type == PT_LOAD) {
            uint64_t vma_flags = 0;
            // 转换权限标志 ELF -> VMA
            if (phdrs[j].p_flags & PF_R) vma_flags |= VM_READ;
            if (phdrs[j].p_flags & PF_W) vma_flags |= VM_WRITE;
            if (phdrs[j].p_flags & PF_X) vma_flags |= VM_EXEC;

            // 建立 VMA 记录
            // 注意：这里我们仅记录信息，不分配物理内存！
            // vm_pgoff = phdrs[j].p_offset，这是相对于 _sramdisk 的偏移量
            do_mmap(&(task[i]->mm),
                    phdrs[j].p_vaddr,
                    phdrs[j].p_memsz,
                    phdrs[j].p_offset,
                    phdrs[j].p_filesz,
                    vma_flags);
        }
    }

    // [F] 建立用户栈的 VMA (匿名映射)
    // 范围：[USER_END - PGSIZE, USER_END)
    // 权限：R + W，且标记为 VM_ANON
    do_mmap(&(task[i]->mm),
            USER_END - PGSIZE,
            PGSIZE,
            0,
            0,
            VM_READ | VM_WRITE | VM_ANON);
    nr_tasks++;
// }

    printk("...task_init done!\n");
}

#if TEST_SCHED
#define MAX_OUTPUT ((NR_TASKS - 1) * 10)
char tasks_output[MAX_OUTPUT];
int tasks_output_index = 0;
char expected_output[] = "2222222222111111133334222222222211111113";
#include "sbi.h"
#endif

void dummy() {
    uint64_t MOD = 1000000007;
    uint64_t auto_inc_local_var = 0;
    int last_counter = -1;
    while (1) {
        if ((last_counter == -1 || current->counter != last_counter) && current->counter > 0) {
            if (current->counter == 1) {
                --(current->counter);   // forced the counter to be zero if this thread is going to be scheduled
            }                           // in case that the new counter is also 1, leading the information not printed.
            last_counter = current->counter;
            auto_inc_local_var = (auto_inc_local_var + 1) % MOD;
            printk("[PID = %d] is running. auto_inc_local_var = %d\n", current->pid, auto_inc_local_var);
            #if TEST_SCHED
            tasks_output[tasks_output_index++] = current->pid + '0';
            if (tasks_output_index == MAX_OUTPUT) {
                for (int i = 0; i < MAX_OUTPUT; ++i) {
                    if (tasks_output[i] != expected_output[i]) {
                        printk("\033[31mTest failed!\033[0m\n");
                        printk("\033[31m    Expected: %s\033[0m\n", expected_output);
                        printk("\033[31m    Got:      %s\033[0m\n", tasks_output);
                        sbi_system_reset(SBI_SRST_RESET_TYPE_SHUTDOWN, SBI_SRST_RESET_REASON_NONE);
                    }
                }
                printk("\033[32mTest passed!\033[0m\n");
                printk("\033[32m    Output: %s\033[0m\n", expected_output);
                sbi_system_reset(SBI_SRST_RESET_TYPE_SHUTDOWN, SBI_SRST_RESET_REASON_NONE);
            }
            #endif
        }
    }
}

void switch_to(struct task_struct *next) {
    // YOUR CODE HERE
    if (current != next) {
        struct task_struct *prev = current;
        current = next;
        __switch_to(prev, next);
    }
}

void do_timer() {
    // 1. 如果当前线程是 idle 线程或当前线程时间片耗尽则直接进行调度
    // 2. 否则对当前线程的运行剩余时间减 1，若剩余时间仍然大于 0 则直接返回，否则进行调度

    // YOUR CODE HERE
    if (current == idle || current->counter == 0) {
        schedule();
    } else {
        current->counter--;
        if (current->counter == 0) {
            schedule();
        }
    }
}


void schedule() {
    int max_counter = -1;
    int next_task_index = 0;

    // [修改] 遍历上限改为 nr_tasks
    for (int i = 1; i < nr_tasks; ++i) {
        int counter_value = task[i]->counter;
        if (counter_value > max_counter) {
            max_counter = counter_value;
            next_task_index = i;
        }
    }

    if (max_counter == 0) {
        printk("\n");
        // [修改] 遍历上限改为 nr_tasks
        for (int i = 1; i < nr_tasks; ++i) {
            task[i]->counter = task[i]->priority;
            printk("SET [PID = %d PRIORITY = %d COUNTER = %d]\n", task[i]->pid, task[i]->priority, task[i]->counter);
        }
        schedule();
    } else {
        printk("\nswitch to [PID = %d PRIORITY = %d COUNTER = %d]\n", task[next_task_index]->pid, task[next_task_index]->priority, task[next_task_index]->counter);
        switch_to(task[next_task_index]);
    }
}

uint64_t do_fork(struct pt_regs *regs) {
    struct task_struct *child = (struct task_struct *)kalloc();
    if (!child) return -1;

    // 1. 深拷贝 task_struct
    memcpy(child, current, PGSIZE);

    // 2. 分配 PID
    if (nr_tasks >= NR_TASKS) return -1;
    child->pid = nr_tasks;
    task[nr_tasks] = child;
    nr_tasks++;

    // 3. 设置子进程上下文
    child->thread.ra = (uint64_t)__ret_from_fork;
    uint64_t offset = (uint64_t)regs - (uint64_t)current;
    struct pt_regs *child_regs = (struct pt_regs *)((uint64_t)child + offset);
    child->thread.sp = (uint64_t)child_regs;

    // 4. 设置返回值
    child_regs->x[10] = 0;
    child_regs->sepc += 4;

    // 5. 拷贝页表 (内核部分)
    child->pgd = (uint64_t *)alloc_page();
    memcpy(child->pgd, swapper_pg_dir, PGSIZE);

    // 6. 处理 VMA 和 COW 映射
    child->mm.mmap = NULL;
    struct vm_area_struct *parent_vma = current->mm.mmap;
    while (parent_vma) {
        // 复制 VMA 结构
        do_mmap(&(child->mm), parent_vma->vm_start,
                parent_vma->vm_end - parent_vma->vm_start,
                parent_vma->vm_pgoff, parent_vma->vm_filesz,
                parent_vma->vm_flags);

        // COW 核心逻辑
        uint64_t start = PGROUNDDOWN(parent_vma->vm_start);
        uint64_t end = parent_vma->vm_end;

        for (uint64_t va = start; va < end; va += PGSIZE) {
            uint64_t pa = get_pa(current->pgd, va);
            if (pa != 0) {
                // [COW] 1. 增加物理页引用计数
                // get_pa 返回的是物理地址，需要转为内核虚拟地址给 get_page 用
                void *page_va = (void *)(pa + PA2VA_OFFSET);
                get_page(page_va);

                // [COW] 2. 计算只读权限 (移除 Write 位)
                uint64_t perm = get_pte_perm(parent_vma->vm_flags);
                perm &= ~(1 << 2); // 清除 PTE_W (假设 PTE_W 是第2位)

                // [COW] 3. 映射给子进程 (只读)
                create_mapping(child->pgd, va, pa, PGSIZE, perm);

                // [COW] 4. 修改父进程映射 (只读) - 这一步至关重要，否则父进程写不会触发异常
                create_mapping(current->pgd, va, pa, PGSIZE, perm);
            }
        }
        parent_vma = parent_vma->vm_next;
    }

    // [COW] 刷新 TLB，确保父进程的只读映射立即生效
    asm volatile("sfence.vma");
    asm volatile(".word 0x0000100f"); // fence.i

    return child->pid;
}