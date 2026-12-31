#include "os.h"

/*
 * 切换记录。只读取任务信息，不影响调度，用 make TRACE=n 可以整体去掉。
 * 括号里是任务此刻的真实状态，状态更新写错时可以直接从这里看出来。
 */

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

/* 每次调度输出一行：换了任务是 switch，继续运行原任务是 keep */
void trace_schedule(struct task *prev, struct task *next)
{
	if (prev == NULL) {
		printf("[tick %d] start  %s(%s)\n", timer_now(),
		       next->name, state_name(next->state));
	} else if (prev == next) {
		printf("[tick %d] keep   %s(%s)\n", timer_now(),
		       next->name, state_name(next->state));
	} else {
		printf("[tick %d] switch %s(%s) -> %s(%s)\n", timer_now(),
		       prev->name, state_name(prev->state),
		       next->name, state_name(next->state));
	}
}
