#include "os.h"
#include "syscall.h"

/* defined in mem.S */
extern ptr_t RODATA_START;
extern ptr_t RODATA_END;

/*
 * 从 addr 开始的 len 个字节，是否完全落在 [start, end) 之内。
 * 是则返回 1，否则返回 0。
 * addr 和 len 都由用户给出，可以是任何值，addr + len 可能溢出。
 */
static int in_range(reg_t addr, uint32_t len, reg_t start, reg_t end)
{
	return addr >= start && addr <= end && len <= end - addr;
}

/*
 * 内核能否替当前任务【读】这段内存：只读数据区，或者它自己的栈。
 * 栈只算 sp 以上的部分，sp 以下正被内核处理 trap 时借用。
 */
static int user_can_read(reg_t addr, uint32_t len)
{
	struct task *t = task_current();

	return in_range(addr, len, RODATA_START, RODATA_END) ||
	       in_range(addr, len, t->ctx.sp, t->stack_top);
}

/* 内核能否替当前任务【写】这段内存：只有它自己的栈 */
static int user_can_write(reg_t addr, uint32_t len)
{
	struct task *t = task_current();

	return in_range(addr, len, t->ctx.sp, t->stack_top);
}

/*
 * 以下是各个系统调用的处理函数。
 * 参数从 ctx 中取：第一个在 a0，第二个在 a1。返回值由 do_syscall() 写回。
 */
int sys_gethid(struct context *ctx)
{
	uint32_t *hid = (uint32_t *)ctx->a0;

	if (!user_can_write((reg_t)hid, sizeof(*hid))) {
		return ERR_FAULT;
	}
	*hid = r_mhartid();
	return 0;
}

int sys_getpid(struct context *ctx)
{
	return task_current()->pid;
}

int sys_write(struct context *ctx)
{
	const char *buf = (const char *)ctx->a0;
	uint32_t len = ctx->a1;

	if (!user_can_read((reg_t)buf, len)) {
		return ERR_FAULT;
	}
	for (uint32_t i = 0; i < len; i++) {
		uart_putc(buf[i]);
	}
	return len;
}

/* 处理函数的类型：接收 ctx，返回 int。上面三个 sys_ 函数都符合 */
typedef int (*syscall_fn)(struct context *ctx);

/* 函数表：下标是系统调用编号，内容是处理函数的地址。没写到的格子是 NULL */

const syscall_fn syscall_table[] = {
	[SYS_gethid] = sys_gethid,
	[SYS_getpid] = sys_getpid,
	[SYS_write]  = sys_write,
};

#define SYSCALL_TABLE_SIZE (sizeof(syscall_table) / sizeof(syscall_table[0]))

/* 编号 num 是否有对应的处理函数，有则返回 1，否则返回 0 */
static int syscall_exists(uint32_t num)
{
	return num < SYSCALL_TABLE_SIZE && syscall_table[num] != NULL;
}

/*
 * 系统调用的总入口，由 trap_handler() 调用。
 * ctx 是当前任务的上下文，其中是它执行 ecall 那一刻的寄存器。
 */
void do_syscall(struct context *ctx)
{
	uint32_t num = ctx->a7;
	reg_t arg0 = ctx->a0;	/* a0 稍后会换成返回值，先留一份给记录用 */

	if (!syscall_exists(num)) {
		ctx->a0 = ERR_NOSYS;
	} else {
		syscall_fn handler = syscall_table[num];
		ctx->a0 = handler(ctx);
	}

	trace_syscall(num, arg0, ctx->a1, ctx->a0);
}
