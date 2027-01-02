#ifndef __USER_API_H__
#define __USER_API_H__

#include "syscall.h"
#include "types.h"

/* 用户任务使用的系统调用，实现在 usys.S。失败时返回负数。 */

/* 把当前 hart 的编号写到 *hid，成功返回 0 */
extern int gethid(uint32_t *hid);

/* 返回自己的 pid */
extern int getpid(void);

/* 输出从 buf 开始的 len 个字节，成功返回 len */
extern int write(const char *buf, uint32_t len);

/* 直接指定编号发起系统调用，用来试验内核怎样处理错误的编号 */
extern int syscall(int num);

#endif /* __USER_API_H__ */
