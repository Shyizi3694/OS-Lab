target remote: 1234

b start_kernel
c

echo "Offset: 0xe8\n"
echo "VAddr: 0x100e8\n"

x/4wx _sramdisk + 0xe8
x/4i  _sramdisk + 0xe8

b * 0x100e8
c

x/4wx 0x100e8
x/4i  0x100e8

# To get the address of .text(0x100e8): `readelf -S user/uapp`