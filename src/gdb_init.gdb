target remote :1234
b __dummy
c
si
si
si # 停在 sret

# 1. 定义偏移量 (用于在 GDB 中访问物理内存)
set $offset = 0xffffffdf80000000

# 2. 获取根页表物理地址 (基于您提供的 satp)
set $root_pa = 0x802d1000
# 查看根页表的第 0 项 (索引为 0)
x/gx $root_pa + $offset

set $l2_pte = 0x00000000200b381f

# 提取 L1 PPN 并计算物理地址
set $l1_ppn = ($l2_pte >> 10) & 0xfffffffffff
set $l1_pa = $l1_ppn << 12

p/x $l1_ppn
p/x $l1_pa

x/gx $l1_pa + $offset

set $l1_pte = 0xfe0101130380006f

set $l0_ppn = ($l1_pte >> 10) & 0xfffffffffff
set $l0_pa = $l0_ppn << 12

p/x $l0_ppn
p/x $l0_pa