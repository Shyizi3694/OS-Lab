target remote: 1234

b * 0x80200090

c


x/i $pc
x/i $pc + 0xffffffdf80000000

x/1wx $pc
x/1wx $pc + 0xffffffdf80000000