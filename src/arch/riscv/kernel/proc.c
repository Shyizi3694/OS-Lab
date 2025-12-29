#include "mm.h"
#include "defs.h"
#include "proc.h"
#include "stdlib.h"
#include "printk.h"
#include "string.h"
#include "vm.h"
#include "elf.h"

extern void __dummy();
extern void __switch_to(struct task_struct *prev, struct task_struct *next);
extern char _sramdisk[];
extern char _eramdisk[];

struct task_struct *idle;
struct task_struct *current;
struct task_struct *task[NR_TASKS];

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

    // 1. 参考 idle 的设置，为 task[1] ~ task[NR_TASKS - 1] 进行初始化
    // 2. 其中每个线程的 state 为 TASK_RUNNING, 此外，counter 和 priority 进行如下赋值：
    //     - counter  = 0;
    //     - priority = rand() 产生的随机数（控制范围在 [PRIORITY_MIN, PRIORITY_MAX] 之间）
    // 3. 为 task[1] ~ task[NR_TASKS - 1] 设置 thread_struct 中的 ra 和 sp
    //     - ra 设置为 __dummy（见 4.2.2）的地址
    //     - sp 设置为该线程申请的物理页的高地址

    /* YOUR CODE HERE */
    for (int i = 1; i < NR_TASKS; ++i) {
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
    }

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
    // YOUR CODE HERE
    int max_counter = -1;
	int next_task_index = 0;
    for (int i = 1; i < NR_TASKS; ++i) {
        int counter_value = task[i]->counter;
        if (counter_value > max_counter) {
            max_counter = counter_value;
			next_task_index = i;
        }
    }
    if (max_counter == 0) {
		printk("\n");
        for (int i = 1; i < NR_TASKS; ++i) {
            task[i]->counter = task[i]->priority;
            printk("SET [PID = %d PRIORITY = %d COUNTER = %d]\n", task[i]->pid, task[i]->priority, task[i]->counter);
        }
		schedule();
    } else {
        printk("\nswitch to [PID = %d PRIORITY = %d COUNTER = %d]\n", task[next_task_index]->pid, task[next_task_index]->priority, task[next_task_index]->counter);
		switch_to(task[next_task_index]);
	}

}

#include "vm.h" // 确保引用了 get_pa (如果写在 vm.c) 和 get_pte_perm

// 在 proc.c 中实现
uint64_t do_fork(struct pt_regs *regs) {
    // 1. 分配新的 task_struct
    struct task_struct *child = (struct task_struct *)kalloc();
    if (!child) return -1;

    // 2. 复制父进程的 task_struct (包括内核栈)
    // 注意：当前 task_struct 就在内核栈的底部，而 regs 在顶部
    // 这一步 memcpy 把整个页都拷过去了，包括了栈上的临时数据和寄存器上下文
    memcpy(child, current, PGSIZE);

    // 3. 修正子进程信息
    child->pid = ++nr_tasks; // 需要您在 proc.c 维护一个全局 nr_tasks 或者遍历找空位
    // 简单起见，假设 task[] 数组足够大，这里只是演示逻辑
    // 实际上您的 task_init 用的是 task[i]，建议这里找一个空闲的 task[i]

    // 寻找空闲 task 插槽
    int new_pid = -1;
    for (int i = 1; i < NR_TASKS; i++) {
        if (task[i] == NULL) { // 或者根据 state 判断
            task[i] = child;
            new_pid = i;
            break;
        }
    }
    if (new_pid == -1) {
        // 没位置了
        // free(child); // Lab 里可能没 free
        return -1;
    }
    child->pid = new_pid;
    child->thread.ra = (uint64_t)__ret_from_fork;

    // 4. 计算子进程的内核栈指针 (sp)
    // 父进程的 regs 地址: regs
    // 父进程的 task_struct 地址: current
    // 偏移量: (uint64_t)regs - (uint64_t)current
    // 子进程的 regs 地址: (uint64_t)child + offset
    uint64_t offset = (uint64_t)regs - (uint64_t)current;
    struct pt_regs *child_regs = (struct pt_regs *)((uint64_t)child + offset);

    child->thread.sp = (uint64_t)child_regs; // switch_to 恢复 sp 后，sp 就指向这里

    // 修正返回值
    child_regs->x[10] = 0; // a0 = 0
    child_regs->sepc += 4; // 跳过 ecall

    // 5. 内存深拷贝 (Deep Copy)
    // (1) 创建新页表
    child->pgd = (uint64_t *)alloc_page();
    memcpy(child->pgd, swapper_pg_dir, PGSIZE); // 拷贝内核映射

    // (2) 复制 VMA 并拷贝物理页
    child->mm.mmap = NULL; // 清空 VMA 链表头，重新建立

    struct vm_area_struct *parent_vma = current->mm.mmap;
    while (parent_vma) {
        // 复制 VMA 结构体
        // 注意：do_mmap 会分配结构体并挂载，我们可以利用它
        do_mmap(&(child->mm), parent_vma->vm_start,
                parent_vma->vm_end - parent_vma->vm_start,
                parent_vma->vm_pgoff, parent_vma->vm_filesz,
                parent_vma->vm_flags);

        // 拷贝物理内存
        uint64_t start = parent_vma->vm_start;
        uint64_t end = parent_vma->vm_end;

        for (uint64_t va = start; va < end; va += PGSIZE) {
            // 查询父进程是否有物理页
            uint64_t pa = get_pa(current->pgd, va);
            if (pa != 0) {
                // 父进程有页 -> 子进程也分配一页
                void *child_page = alloc_page();
                // 拷贝数据
                memcpy(child_page, (void *)(pa + PA2VA_OFFSET), PGSIZE);
                // 建立映射
                uint64_t perm = get_pte_perm(parent_vma->vm_flags);
                create_mapping(child->pgd, va, (uint64_t)child_page - PA2VA_OFFSET, PGSIZE, perm);
            }
        }
        parent_vma = parent_vma->vm_next;
    }

    return new_pid;
}