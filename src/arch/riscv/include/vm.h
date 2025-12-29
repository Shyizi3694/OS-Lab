#ifndef _VM_H
#define _VM_H

#include "stdint.h"

void setup_vm(void);
void setup_vm_final(void);
void create_mapping(uint64_t *pgtbl, uint64_t va, uint64_t pa, uint64_t sz, uint64_t perm);
void check_mapping(uint64_t *pgtbl, uint64_t va, uint64_t pa, uint64_t perm);

extern uint64_t swapper_pg_dir[];

// 在 src/arch/riscv/include/vm.h 末尾添加
struct vm_area_struct *find_vma(struct mm_struct *mm, uint64_t addr);
uint64_t do_mmap(struct mm_struct *mm, uint64_t addr, uint64_t len,
                 uint64_t vm_pgoff, uint64_t vm_filesz, uint64_t flags);

uint64_t get_pa(uint64_t *pgtbl, uint64_t va);
uint64_t get_pte_perm(uint64_t vm_flags);

#endif // _VM_H

