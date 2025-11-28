//
// Created by shyizi on 2025/10/15.
//
#include "stdint.h"
#include "printk.h"
#include "clock.h"
#include "proc.h"

struct pt_regs {
    uint64_t x[32]; // 0-255 bytes
    uint64_t sepc; // 256-263 bytes
    uint64_t sstatus; // 264-271 bytes
    uint64_t scause; // 272-279 bytes
    uint64_t stval; // 280-287 bytes
};

void trap_handler(uint64_t scause, uint64_t sepc) {
    // 通过 `scause` 判断 trap 类型
    // 如果是 interrupt 判断是否是 timer interrupt
    // 如果是 timer interrupt 则打印输出相关信息，并通过 `clock_set_next_event()` 设置下一次时钟中断
    // `clock_set_next_event()` 见 4.3.4 节
    // 其他 interrupt / exception 可以直接忽略，推荐打印出来供以后调试

    // #error Unimplemented
    uint64_t interrupt = scause >> 63;
    uint64_t exception_code = scause & 0x7fffffff;
    if (interrupt == 1) // interrupt
    {
        if (exception_code == 5)// timer interrupt
        {
            //printk("[S] Supervisor Mode Timer Interrupt\n");
            clock_set_next_event();
            do_timer();
        }
        else // other interrupt
        {
            printk("Unhandled interrupt type: %d\n", exception_code);
        }
    }
    else // exception
    {
        printk("Unhandled exception type: %d\n", exception_code);
    }
}