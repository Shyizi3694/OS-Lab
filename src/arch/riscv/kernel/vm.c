#include "defs.h"
#include "string.h"
#include "stdint.h"
#include "mm.h"
#include "printk.h"
#include "vm.h"
#include "virtio.h"

/* early_pgtbl: 用于 setup_vm 进行 1GiB 的映射 */
uint64_t early_pgtbl[512] __attribute__((__aligned__(0x1000)));

void setup_vm() {

    uint64_t pa = 0x80000000;

    // Equal Mapping
    uint64_t eq_va = pa;
    uint64_t eq_vpn_2 = (eq_va >> 30) & 0x1FF;
    uint64_t eq_ppn = pa >> 12;
    uint64_t eq_entry = (eq_ppn << 10) | 0xF;
    early_pgtbl[eq_vpn_2] = eq_entry;

    // Linear Mapping
    uint64_t ln_va = pa + PA2VA_OFFSET;
    uint64_t ln_vpn_2 = (ln_va >> 30) & 0x1FF;
    uint64_t ln_ppn = pa >> 12;
    uint64_t ln_entry = (ln_ppn << 10) | 0xF;
    early_pgtbl[ln_vpn_2] = ln_entry;
}


/* swapper_pg_dir: kernel pagetable 根目录，在 setup_vm_final 进行映射 */
uint64_t swapper_pg_dir[512] __attribute__((__aligned__(0x1000)));

extern char _stext[];
extern char _etext[];
extern char _srodata[];
extern char _erodata[];
extern char _sdata[];
extern char _edata[];
extern char _sbss[];
extern char _ebss[];

void check_mapping(uint64_t *pgtbl, uint64_t va, uint64_t pa, uint64_t perm);

void setup_vm_final() {
    memset(swapper_pg_dir, 0x0, PGSIZE);

    // No OpenSBI mapping required

    // mapping kernel text X|-|R|V
    create_mapping(swapper_pg_dir, (uint64_t)_stext, (uint64_t)_stext-PA2VA_OFFSET,
                   (uint64_t)_etext - (uint64_t)_stext, 0b1011);

    // mapping kernel rodata -|-|R|V
    create_mapping(swapper_pg_dir, (uint64_t)_srodata, (uint64_t)_srodata-PA2VA_OFFSET,
                   (uint64_t)_erodata - (uint64_t)_srodata, 0b0011);

    // mapping other memory -|W|R|V
    create_mapping(swapper_pg_dir, (uint64_t)_erodata, (uint64_t)_erodata - PA2VA_OFFSET,
                   (uint64_t)PHY_END - (uint64_t)_erodata + (uint64_t)PA2VA_OFFSET, 0b0111);

    // set satp with swapper_pg_dir
	uint64_t pgtbl_pa = (uint64_t)swapper_pg_dir - PA2VA_OFFSET;
	asm volatile( "csrw satp, %0" : : "r" ((8L << 60) | (pgtbl_pa >> 12)) );

    // YOUR CODE HERE
    create_mapping(swapper_pg_dir, io_to_virt(VIRTIO_START), VIRTIO_START, VIRTIO_SIZE * VIRTIO_COUNT, 0x0111);
    // flush TLB
    asm volatile("sfence.vma zero, zero");

    // check mapping
    // printk("checking mapping for .text section...\n");
    // check_mapping(swapper_pg_dir, (uint64_t)_stext, (uint64_t)_stext - PA2VA_OFFSET, 0b1011);
    // printk("checking mapping for .rodata section...\n");
    // check_mapping(swapper_pg_dir, (uint64_t)_srodata, (uint64_t)_srodata - PA2VA_OFFSET, 0b0011);

    return;
}


/* 创建多级页表映射关系 */
/* 不要修改该接口的参数和返回值 */
void create_mapping(uint64_t *pgtbl, uint64_t va, uint64_t pa, uint64_t sz, uint64_t perm) {
    /*
     * pgtbl 为根页表的基地址
     * va, pa 为需要映射的虚拟地址、物理地址
     * sz 为映射的大小，单位为字节
     * perm 为映射的权限（即页表项的低 8 位）
     *
     * 创建多级页表的时候可以使用 kalloc() 来获取一页作为页表目录
     * 可以使用 V bit 来判断页表项是否存在
    **/
    uint64_t va_end = va + sz;
    uint64_t va_current = va & ~(PGSIZE - 1);
    uint64_t pa_current = pa & ~(PGSIZE - 1);

    for (; va_current < va_end; va_current += PGSIZE, pa_current += PGSIZE) {
        uint64_t vpn[] = {
            (va_current >> 12) & 0x1FF,
            (va_current >> 21) & 0x1FF,
            (va_current >> 30) & 0x1FF
        };

        uint64_t *current_pgtbl = pgtbl;
        for (int level = 2; level > 0; level--) {
            uint64_t *pte = &current_pgtbl[vpn[level]];
            if (!(*pte & 0x1)) { // V bit is 0, invalid PTE
                uint64_t *new_page = kalloc();
                if (new_page == NULL) return;
                memset(new_page, 0, PGSIZE);
                *pte = ((((uint64_t)new_page - PA2VA_OFFSET) >> 12) << 10) | 0x1; // Set V bit
            }
            current_pgtbl = (uint64_t*)(((*pte >> 10) << 12) + PA2VA_OFFSET);
        }

        uint64_t *leaf_pte = &current_pgtbl[vpn[0]];
        *leaf_pte = ((pa_current >> 12) << 10) | perm;
    }

}


void check_mapping(uint64_t *pgtbl, uint64_t va, uint64_t pa, uint64_t perm) {
    uint64_t vpn[] = {
        (va >> 12) & 0x1FF,
        (va >> 21) & 0x1FF,
        (va >> 30) & 0x1FF
    };
    uint64_t *current_pgtbl = pgtbl;
    printk("  va: 0x%lx, pa: 0x%lx, perm: 0x%x\n", va, pa, perm);
    printk("  L2[0x%lx] -> ", vpn[2]);

    uint64_t *pte2 = &current_pgtbl[vpn[2]];
    if (!(*pte2 & 0x1)) {
        printk("L2 PTE invalid!\n");
        return;
    }
    current_pgtbl = (uint64_t*)(((*pte2 >> 10) << 12) + PA2VA_OFFSET);
    printk("L1 PGTBL @ 0x%lx\n", (uint64_t)current_pgtbl - PA2VA_OFFSET);
    printk("  L1[0x%lx] -> ", vpn[1]);

    uint64_t *pte1 = &current_pgtbl[vpn[1]];
    if (!(*pte1 & 0x1)) {
        printk("L1 PTE invalid!\n");
        return;
    }
    current_pgtbl = (uint64_t*)(((*pte1 >> 10) << 12) + PA2VA_OFFSET);
    printk("L0 PGTBL @ 0x%lx\n", (uint64_t)current_pgtbl - PA2VA_OFFSET);
    printk("  L0[0x%lx] -> ", vpn[0]);

    uint64_t *leaf_pte = &current_pgtbl[vpn[0]];
    uint64_t pte_val = *leaf_pte;
    printk("Leaf PTE: 0x%lx\n", pte_val);

    if (!(pte_val & 0x1)) {
        printk("  [FAIL] V bit is 0.\n");
        return;
    }

    uint64_t pte_pa = (pte_val >> 10) << 12;
    uint64_t pte_perm = pte_val & 0xFF;

    if (pte_pa == (pa & ~(PGSIZE - 1))) {
        printk("  [OK] PA match: 0x%lx\n", pte_pa);
    } else {
        printk("  [FAIL] PA mismatch: expected 0x%lx, got 0x%lx\n", pa & ~(PGSIZE - 1), pte_pa);
    }

    if ((pte_perm & perm) == perm) {
        printk("  [OK] Permission match: 0x%x\n", pte_perm);
    } else {
        printk("  [FAIL] Permission mismatch: expected 0x%lx, got 0x%lx\n", perm, pte_perm);
    }
}

/* ================================================================= */
/* Lab 5: VMA Management                                             */
/* ================================================================= */

/* 查找包含特定地址的 VMA */
struct vm_area_struct *find_vma(struct mm_struct *mm, uint64_t addr) {
    if (!mm) return NULL;

    struct vm_area_struct *vma = mm->mmap;
    while (vma) {
        // 检查地址是否落在当前 VMA 区间内 [vm_start, vm_end)
        if (addr >= vma->vm_start && addr < vma->vm_end) {
            return vma;
        }
        vma = vma->vm_next;
    }
    return NULL;
}

/* 创建新的 VMA 并加入链表 */
uint64_t do_mmap(struct mm_struct *mm, uint64_t addr, uint64_t len,
                 uint64_t vm_pgoff, uint64_t vm_filesz, uint64_t flags) {

    // 1. 分配一个新的 vm_area_struct 结构体
    // 由于只有 kalloc (按页分配)，我们这里分配一整页来存一个结构体
    struct vm_area_struct *vma = (struct vm_area_struct *)kalloc();
    if (!vma) return 0; // 分配失败

    memset(vma, 0, PGSIZE); // 清空内存是个好习惯

    // 2. 填充 VMA 信息
    vma->vm_mm = mm;
    vma->vm_start = addr;
    vma->vm_end = addr + len;
    vma->vm_pgoff = vm_pgoff;
    vma->vm_filesz = vm_filesz;
    vma->vm_flags = flags;
    vma->vm_prev = NULL;
    vma->vm_next = NULL;

    // 3. 将 VMA 插入链表 (使用头插法)
    if (mm->mmap == NULL) {
        mm->mmap = vma;
    } else {
        vma->vm_next = mm->mmap;
        mm->mmap->vm_prev = vma;
        mm->mmap = vma;
    }

    // 可选：打印日志方便调试
    // Log("do_mmap: [%lx, %lx), flags=%lx, pgoff=%lx, filesz=%lx",
    //     vma->vm_start, vma->vm_end, vma->vm_flags, vma->vm_pgoff, vma->vm_filesz);

    return addr;
}

// 简单的页表查询函数，返回物理地址，如果无效返回 0
uint64_t get_pa(uint64_t *pgtbl, uint64_t va) {
    // 提取 VPN
    uint64_t vpn2 = (va >> 30) & 0x1ff;
    uint64_t vpn1 = (va >> 21) & 0x1ff;
    uint64_t vpn0 = (va >> 12) & 0x1ff;

    // 第一级
    uint64_t pte2 = pgtbl[vpn2];
    if (!(pte2 & 0x1)) return 0; // Invalid
    uint64_t *pgtbl1 = (uint64_t *)((pte2 >> 10) << 12);
    // 注意：Lab 这里的页表存的是 PA 还是 PTE？
    // 通常 PTE 存的是 (PPN << 10) | Flags
    // 我们需要把 PPN 转成 PA ( + PA2VA_OFFSET 如果是在内核直接访问)

    // 修正：内核访问页表项指向的下一级页表，需要用 PA2VA
    pgtbl1 = (uint64_t *)((uint64_t)pgtbl1 + PA2VA_OFFSET);

    // 第二级
    uint64_t pte1 = pgtbl1[vpn1];
    if (!(pte1 & 0x1)) return 0;
    uint64_t *pgtbl0 = (uint64_t *)((pte1 >> 10) << 12);
    pgtbl0 = (uint64_t *)((uint64_t)pgtbl0 + PA2VA_OFFSET);

    // 第三级
    uint64_t pte0 = pgtbl0[vpn0];
    if (!(pte0 & 0x1)) return 0;

    // 返回物理地址 PPN << 12
    return (pte0 >> 10) << 12;
}

uint64_t get_pte_perm(uint64_t vm_flags) {
    uint64_t perm = 0x1; // PTE_V
    perm |= (1 << 4);    // PTE_U (用户态必须置位)

    if (vm_flags & VM_READ)  perm |= (1 << 1); // R
    if (vm_flags & VM_WRITE) perm |= (1 << 2); // W
    if (vm_flags & VM_EXEC)  perm |= (1 << 3); // X
    return perm;
}