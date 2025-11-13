#include "defs.h"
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