#ifndef _VM_H
#define _VM_H

#include "stdint.h"

void setup_vm(void);
void setup_vm_final(void);
void create_mapping(uint64_t *pgtbl, uint64_t va, uint64_t pa, uint64_t sz, uint64_t perm);
void check_mapping(uint64_t *pgtbl, uint64_t va, uint64_t pa, uint64_t perm);

extern uint64_t swapper_pg_dir[];

#endif // _VM_H

