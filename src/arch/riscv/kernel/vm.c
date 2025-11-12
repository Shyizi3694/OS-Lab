#include "defs.h"
#include "stdint.h"

/* early_pgtbl: 用于 setup_vm 进行 1GiB 的映射 */
uint64_t early_pgtbl[512] __attribute__((__aligned__(0x1000)));

void setup_vm() {
    /*
     * 1. 由于是进行 1GiB 的映射，这里不需要使用多级页表
     * 2. 将 va 的 64bit 作为如下划分： | high bit | 9 bit | 30 bit |
     *     high bit 可以忽略
     *     中间 9 bit 作为 early_pgtbl 的 index
     *     低 30 bit 作为页内偏移，这里注意到 30 = 9 + 9 + 12，即我们只使用根页表，根页表的每个 entry 都对应 1GiB 的区域
     * 3. Page Table Entry 的权限 V | R | W | X 位设置为 1
    **/
    uint64_t pa = 0x80000000;

    // Equal Mapping
    uint64_t eq_va = pa;
    uint64_t eq_vpn_2 = eq_va >> 30;
    uint64_t eq_ppn = eq_va >> 12;
    uint64_t eq_entry = (eq_ppn << 10) | 0xF;
    early_pgtbl[eq_vpn_2] = eq_entry;

    // Linear Mapping
    uint64_t ln_va = pa + PA2VA_OFFSET;
    uint64_t ln_vpn_2 = ln_va >> 30;
    uint64_t ln_ppn = ln_va >> 12;
    uint64_t ln_entry = (ln_ppn << 10) | 0xF;
    early_pgtbl[ln_vpn_2] = ln_entry;
}