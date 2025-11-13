#include "defs.h"
#include "string.h"
#include "stdint.h"
#include "mm.h"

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
    create_mapping(swapper_pg_dir, (uint64_t)_sdata, (uint64_t)_sdata-PA2VA_OFFSET,
                   (uint64_t)_edata - (uint64_t)_sdata, 0b0111);
	create_mapping(swapper_pg_dir, (uint64_t)_sbss, (uint64_t)_sbss-PA2VA_OFFSET,
                   (uint64_t)_ebss - (uint64_t)_sbss, 0b0111);

    // set satp with swapper_pg_dir
	uint64_t pgtbl_pa = (uint64_t)swapper_pg_dir - PA2VA_OFFSET;
	asm volatile( "csrw satp, %0" : : "r" ((8L << 60) | (pgtbl_pa >> 12)) );

    // YOUR CODE HERE

    // flush TLB
    asm volatile("sfence.vma zero, zero");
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
                memset(new_page, 0, PGSIZE);
                *pte = ((((uint64_t)new_page - PA2VA_OFFSET) >> 12) << 10) | 0x1; // Set V bit
            }
            current_pgtbl = (uint64_t*)(((*pte >> 10) << 12) + PA2VA_OFFSET);
        }

        uint64_t *leaf_pte = &current_pgtbl[vpn[0]];
        *leaf_pte = ((pa_current >> 12) << 10) | perm;
    }

}