#ifndef __SYSCALL_H__
#define __SYSCALL_H__


#include "stdint.h"

#define SYSCALL_WRITE 64
#define SYSCALL_GETPID 172

long sys_write(unsigned int fd, const char* buf, size_t count);

long sys_getpid();


#endif //__SYSCALL_H__