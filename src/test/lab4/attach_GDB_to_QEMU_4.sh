#!/bin/bash
# Lab 4 GDB 自动化启动脚本

# 获取脚本所在的目录，并切换到项目根目录
SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
PROJECT_ROOT="$SCRIPT_DIR/../.."
cd "$PROJECT_ROOT" || exit

gdb-multiarch vmlinux -x test/lab4/acp_1.gdb


