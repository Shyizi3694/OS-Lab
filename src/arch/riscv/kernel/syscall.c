#include "printk.h"
#include "proc.h"
#include "defs.h"
#include "stdint.h"

extern struct task_struct *current;

long sys_write(unsigned int fd, const char* buf, size_t count) {
    if (fd ==1) {
        for (int i = 0; i < count; ++i) {
            printk("%c", buf[i]);
        }
        return count;
    }
    return -1;
}

long sys_getpid() {
    return current->pid;
}
