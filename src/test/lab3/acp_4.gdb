target remote :1234
b dummy


c

printf "SP: 0x%lx\n", $sp

set $page_base = ((unsigned long long)$sp) & 0xFFFFFFFFFFFFF000
printf "当前页基址 (栈底): 0x%lx\n", $page_base

p * (struct task_struct *) $page_base

c

printf "SP: 0x%lx\n", $sp

set $page_base = ((unsigned long long)$sp) & 0xFFFFFFFFFFFFF000


p * (struct task_struct *) $page_base
