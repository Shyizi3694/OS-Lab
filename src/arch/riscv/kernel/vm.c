#include "defs.h"
#include "string.h"
#include "stdint.h"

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
