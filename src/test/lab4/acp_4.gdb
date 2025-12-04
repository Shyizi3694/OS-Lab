# remove trap.c:60 first

target remote: 1234


b trap_handler
c
si
si

p/x regs->sepc
x/i regs->sepc
c
si
si

p/x regs->sepc
x/i regs->sepc