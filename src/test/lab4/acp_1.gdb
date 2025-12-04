target remote: 1234

b start_kernel
c

printf "_sramdisk: 0x%lx\n", &_sramdisk
printf "_eramdisk: 0x%lx\n", &_eramdisk
printf "size: %d bytes\n", &_eramdisk - &_sramdisk

x/16bx _sramdisk

p *(Elf64_Ehdr *)_sramdisk