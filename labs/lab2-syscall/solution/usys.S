#include "syscall.h"

# 用户一侧的系统调用入口。
# 参数已经按函数调用的约定放在 a0、a1 中，这里只需把编号放进 a7。
# ecall 返回时，a0 中就是内核给出的返回值，正好也是函数的返回值。

.text

.global gethid
gethid:
	li	a7, SYS_gethid
	ecall
	ret

.global getpid
getpid:
	li	a7, SYS_getpid
	ecall
	ret

.global write
write:
	li	a7, SYS_write
	ecall
	ret

# int syscall(int num);
.global syscall
syscall:
	mv	a7, a0
	ecall
	ret
