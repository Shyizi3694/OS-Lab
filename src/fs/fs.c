#include "fs.h"
#include "vfs.h"
#include "mm.h"
#include "string.h"
#include "printk.h"
#include "fat32.h"

struct files_struct *file_init() {
    // 1. 分配一个物理页作为 files_struct
    struct files_struct *ret = (struct files_struct *)alloc_page();

    // 2. 清空内存
    memset(ret, 0, sizeof(struct files_struct));

    // 3. 初始化 stdin (fd = 0)
    ret->fd_array[0].opened = 1;
    ret->fd_array[0].perms = FILE_READABLE;
    ret->fd_array[0].cfo = 0;
    ret->fd_array[0].read = stdin_read;  // 绑定读函数
    ret->fd_array[0].write = NULL;
    ret->fd_array[0].lseek = NULL;

    // 4. 初始化 stdout (fd = 1)
    ret->fd_array[1].opened = 1;
    ret->fd_array[1].perms = FILE_WRITABLE;
    ret->fd_array[1].cfo = 0;
    ret->fd_array[1].read = NULL;
    ret->fd_array[1].write = stdout_write; // 绑定写函数
    ret->fd_array[1].lseek = NULL;

    // 5. 初始化 stderr (fd = 2)
    ret->fd_array[2].opened = 1;
    ret->fd_array[2].perms = FILE_WRITABLE;
    ret->fd_array[2].cfo = 0;
    ret->fd_array[2].read = NULL;
    ret->fd_array[2].write = stderr_write; // 绑定写函数
    ret->fd_array[2].lseek = NULL;

    return ret;
}

uint32_t get_fs_type(const char *filename) {
    uint32_t ret;
    if (memcmp(filename, "/fat32/", 7) == 0) {
        ret = FS_TYPE_FAT32;
    } else if (memcmp(filename, "/ext2/", 6) == 0) {
        ret = FS_TYPE_EXT2;
    } else {
        ret = -1;
    }
    return ret;
}

int32_t file_open(struct file* file, const char* path, int flags) {
    file->opened = 1;
    file->perms = flags;
    file->cfo = 0;
    file->fs_type = get_fs_type(path);
    memcpy(file->path, path, strlen(path) + 1);

    if (file->fs_type == FS_TYPE_FAT32) {
        file->lseek = fat32_lseek;
        file->write = fat32_write;
        file->read = fat32_read;
        file->fat32_file = fat32_open_file(path);
        if (file->fat32_file.cluster == 0) {
            return -1; // 打开失败
        }
        return 0;  // 成功
    } else if (file->fs_type == FS_TYPE_EXT2) {
        printk(RED "Unsupport ext2\n" CLEAR);
        return -1;
    } else {
        printk(RED "Unknown fs type: %s\n" CLEAR, path);
        return -1;
    }
}