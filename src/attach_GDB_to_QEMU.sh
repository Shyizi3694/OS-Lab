#!/bin/bash
# Lab 1 GDB 自动化启动脚本

gdb-multiarch vmlinux \
    -ex "target remote :1234" \
    -ex "b start_kernel" \
    -ex "c"
