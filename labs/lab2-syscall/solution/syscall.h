#ifndef __SYSCALL_H__
#define __SYSCALL_H__

/*
 * 系统调用编号和错误码，内核与用户共用。
 * usys.S 是汇编，也要包含本文件，所以这里只能写 #define。
 */
#define SYS_gethid	1	/* 沿用 RVOS 的编号 */
#define SYS_getpid	2
#define SYS_write	3

#define ERR_NOSYS	(-1)	/* 没有这个编号的系统调用 */
#define ERR_FAULT	(-2)	/* 指针指向了不允许访问的内存 */

#endif /* __SYSCALL_H__ */
