target remote: 1234

b vm.c:76
c

set $check_va = 0xffffffe000203000


set $vpn2 = ($check_va >> 30) & 0x1FF
set $vpn1 = ($check_va >> 21) & 0x1FF
set $vpn0 = ($check_va >> 12) & 0x1FF


set $l2_pte = swapper_pg_dir[$vpn2]


set $l1_pa = ($l2_pte >> 10) << 12
set $l1_va = (uint64_t*)($l1_pa + 0xffffffdf80000000)
set $l1_pte = $l1_va[$vpn1]


set $l0_pa = ($l1_pte >> 10) << 12
set $l0_va = (uint64_t*)($l0_pa + 0xffffffdf80000000)


set $l0_pte = $l0_va[$vpn0]
set $offset = $check_va & 0xfff
set $pa_base = ($l0_pte >> 10) << 12
set $final_pa = $pa_base + $offset

p/x $l0_pte
p/x $final_pa

printf "RSW: %d\n", ($l0_pte >> 8) & 0x3
printf "D:   %d\n", ($l0_pte >> 7) & 1
printf "A:   %d\n", ($l0_pte >> 6) & 1
printf "G:   %d\n", ($l0_pte >> 5) & 1
printf "U:   %d\n", ($l0_pte >> 4) & 1
printf "X:   %d\n", ($l0_pte >> 3) & 1
printf "W:   %d\n", ($l0_pte >> 2) & 1
printf "R:   %d\n", ($l0_pte >> 1) & 1
printf "V:   %d\n", ($l0_pte >> 0) & 1