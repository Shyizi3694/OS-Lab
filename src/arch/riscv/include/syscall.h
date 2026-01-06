#ifndef __SYSCALL_H__
#define __SYSCALL_H__


#include "stdint.h"

#define SYSCALL_WRITE 64
#define SYSCALL_GETPID 172
#define SYS_CLONE 220
#define SYS_READ 63
#define SYS_OPENAT 56
#define SYS_CLOSE 57
#define SYS_LSEEK 62

long sys_write(unsigned int fd, const char* buf, size_t count);

long sys_getpid();


#endif //__SYSCALL_H__