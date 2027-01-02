#include "os.h"
#include "syscall.h"

/*
 * 运行记录。只读取信息，不影响内核的行为。
 * 默认只有系统调用记录；TRACE=all 增加任务切换记录；TRACE=n 全部去掉。
 */

#ifdef CONFIG_TRACE_SYSCALL
/* 每次系统调用处理完后输出：谁、调用了什么、参数、返回值 */
void trace_syscall(uint32_t num, reg_t arg0, reg_t arg1, int ret)
{
	printf("[syscall] %s: ", task_current()->name);
	switch (num) {
	case SYS_gethid:
		printf("gethid(%p)", arg0);
		break;
	case SYS_getpid:
		printf("getpid()");
		break;
	case SYS_write:
		printf("write(%p, %d)", arg0, arg1);
		break;
	default:
		printf("unknown %d", num);
	}
	printf(" = %d\n", ret);
}
#endif

#ifdef CONFIG_TRACE_SWITCH
/* 括号里是任务此刻的真实状态 */
static const char *state_name(enum task_state state)
{
	switch (state) {
	case UNUSED:	return "UNUSED";
	case READY:	return "READY";
	case RUNNING:	return "RUNNING";
	case SLEEPING:	return "SLEEPING";
	default:	return "?";
	}
}

void trace_create(struct task *t)
{
	printf("[tick %d] create %s(%s) pid=%d wakeup_tick=%d\n", timer_now(),
	       t->name, state_name(t->state), t->pid, t->wakeup_tick);
}

void trace_wake(struct task *t)
{
	printf("[tick %d] wake   %s(%s)\n", timer_now(),
	       t->name, state_name(t->state));
}

/* 只在换了任务时输出；继续运行原任务时没有新信息，不输出 */
void trace_schedule(struct task *prev, struct task *next)
{
	if (prev == NULL) {
		printf("[tick %d] start  %s(%s)\n", timer_now(),
		       next->name, state_name(next->state));
	} else if (prev != next) {
		printf("[tick %d] switch %s(%s) -> %s(%s)\n", timer_now(),
		       prev->name, state_name(prev->state),
		       next->name, state_name(next->state));
	}
}
#endif
