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

// [Lab6 新增] 处理 openat 系统调用 (系统调用号 56)
long sys_openat(int dirfd, const char *path, int flags) {
    // 1. 寻找一个空闲的文件描述符
    int fd = -1;
    for (int i = 0; i < MAX_FILE_NUMBER; i++) {
        if (current->files->fd_array[i].opened == 0) {
            fd = i;
            break;
        }
    }

    // 如果没有空闲的 fd，返回错误 (-1)
    if (fd == -1) {
        printk("sys_openat: no free fd\n");
        return -1;
    }

    // 2. 调用 VFS 的 file_open 初始化该文件结构体
    struct file *f = &(current->files->fd_array[fd]);
    int32_t ret = file_open(f, path, flags);

    // 如果打开失败（例如文件不存在），返回错误
    // 注意：你需要检查 file_open 的返回值，或者检查 f->fat32_file.cluster 是否有效
    // 在这里我们假设 file_open 返回 0 表示成功，-1 表示失败
    if (ret != 0) {
        return -1;
    }

    // 3. 成功则返回文件描述符
    return fd;
}

// [Lab6 新增] 处理 close 系统调用 (系统调用号 57)
long sys_close(int fd) {
    if (fd >= MAX_FILE_NUMBER) return -1;

    // 简单地将 opened 标记置为 0
    if (current->files->fd_array[fd].opened) {
        current->files->fd_array[fd].opened = 0;
        return 0;
    }
    return -1;
}

// [Lab6 新增] 处理 lseek 系统调用 (系统调用号 62)
long sys_lseek(int fd, int64_t offset, int whence) {
    if (fd >= MAX_FILE_NUMBER) return -1;

    struct file *f = &(current->files->fd_array[fd]);

    if (f->opened == 0) {
        return -1;
    }

    // 调用文件系统特定的 lseek 实现
    if (f->lseek) {
        return f->lseek(f, offset, whence);
    }

    return -1;
}
