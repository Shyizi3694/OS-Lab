#include "printk.h"
#include "proc.h"
#include "defs.h"
#include "stdint.h"
#include "fs.h"

extern struct task_struct *current;

long sys_write(unsigned int fd, const char* buf, size_t count) {
    // 1. 检查 fd 是否合法
    if (fd >= MAX_FILE_NUMBER) return -1;

    // 2. 获取当前进程的文件描述符
    struct file *f = &(current->files->fd_array[fd]);

    // 3. 检查文件是否打开
    if (f->opened == 0) {
        printk("sys_write: file not opened\n");
        return ERROR_FILE_NOT_OPEN;
    }

    // 4. 检查是否有写权限
    if (!(f->perms & FILE_WRITABLE)) {
        printk("sys_write: permission denied\n");
        return -1;
    }

    // 5. 调用文件对应的写函数 (stdout_write, stderr_write 或 fat32_write)
    if (f->write) {
        return f->write(f, buf, count);
    }

    return -1;
}

// 新增 sys_read
long sys_read(unsigned int fd, char* buf, size_t count) {
    if (fd >= MAX_FILE_NUMBER) return -1;

    struct file *f = &(current->files->fd_array[fd]);

    if (f->opened == 0) {
        printk("sys_read: file not opened\n");
        return ERROR_FILE_NOT_OPEN;
    }
    if (!(f->perms & FILE_READABLE)) {
        printk("sys_read: permission denied\n");
        return -1;
    }

    if (f->read) {
        return f->read(f, buf, count);
    }
    return -1;
}

long sys_getpid() {
    return current->pid;
}
