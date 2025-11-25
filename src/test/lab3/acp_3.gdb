target remote:1234

b task_init
c

set $PA2VA_OFFSET = 0xffffffdf80000000

set $satp_val = $satp
printf "satp: 0x%lx\n", $satp_val

set $root_ppn = $satp_val & 0xfffffffffff
printf "root PPN: 0x%lx\n", $root_ppn


set $root_pa = $root_ppn << 12
printf "L2_PA: 0x%lx\n", $root_pa


set $root_va = $root_pa + $PA2VA_OFFSET
printf "L2_VA: 0x%lx\n", $root_va


set $l2_pte_addr = $root_va + (384 * 8)

set $l2_pte_val = *(unsigned long long *)$l2_pte_addr
printf "L2 PTE : 0x%lx\n", $l2_pte_val


if ($l2_pte_val & 1)
    printf "-> P bit (Valid) == 1.\n"
else
    printf "-> P bit == 0, invalid.\n"
end

set $l1_ppn = ($l2_pte_val >> 10) & 0xfffffffffff
printf "L1_PPN: 0x%lx\n", $l1_ppn


set $l1_pa = $l1_ppn << 12
printf "L1_PA: 0x%lx\n", $l1_pa

set $l1_va = $l1_pa + $PA2VA_OFFSET
printf "L1_VA: 0x%lx\n", $l1_va

x/4gx $l1_va

