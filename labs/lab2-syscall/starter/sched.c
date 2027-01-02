#include "os.h"

/* defined in entry.S */
extern void switch_to(struct context *next);

#define MAX_TASKS 10
/*
 * trap 处理时使用当前任务的栈，1 KB 不够宽裕，这里给 4 KB。
 * In the standard RISC-V calling convention, the stack pointer sp
 * is always 16-byte aligned.
 */
#define STACK_SIZE 4096

static uint8_t __attribute__((aligned(16))) task_stack[MAX_TASKS][STACK_SIZE];
static uint8_t __attribute__((aligned(16))) idle_stack[STACK_SIZE];

static struct task tasks[MAX_TASKS];
static struct task idle;		/* 不在 tasks[] 中，因此不参与轮转 */

static struct task *current = NULL;	/* 正在运行的任务 */
static int last = MAX_TASKS - 1;	/* 上一个被选中的任务在 tasks[] 中的下标 */

/* 任务运行在 U 态，不能依赖 wfi，所以用空循环 */
static void idle_entry(void)
{
	while (1) {}
}

static void task_setup(struct task *t, const char *name, void (*entry)(void),
		       uint8_t *stack)
{
	t->name = name;
	t->stack_top = (reg_t)(stack + STACK_SIZE);
	t->ctx.sp = t->stack_top;
	t->ctx.pc = (reg_t)entry;
	t->state = READY;
}

void sched_init()
{
	w_mscratch(0);

	task_setup(&idle, "idle", idle_entry, idle_stack);
}

/*
 * DESCRIPTION
 * 	创建一个任务。
 * 	- name: 任务名，显示在切换记录中
 * 	- entry: 任务入口函数，不能返回
 * 	- delay: 0 表示立即就绪；大于 0 表示先睡眠 delay 个 tick
 * RETURN VALUE
 * 	新任务的 pid，没有空位时返回 -1
 */
int task_create(const char *name, void (*entry)(void), uint32_t delay)
{
	for (int i = 0; i < MAX_TASKS; i++) {
		struct task *t = &tasks[i];
		if (t->state != UNUSED) {
			continue;
		}

		task_setup(t, name, entry, task_stack[i]);
		t->pid = i + 1;
		if (delay > 0) {
			t->state = SLEEPING;
			t->wakeup_tick = timer_now() + delay;
		}
		trace_create(t);
		return t->pid;
	}
	return -1;
}

/* 正在运行的任务 */
struct task *task_current(void)
{
	return current;
}

/* 按 pid 查找任务，没有时返回 NULL */
struct task *task_by_pid(int pid)
{
	for (int i = 0; i < MAX_TASKS; i++) {
		if (tasks[i].state != UNUSED && tasks[i].pid == pid) {
			return &tasks[i];
		}
	}
	return NULL;
}

/* 给正在运行的任务记一个 tick */
void task_account(void)
{
	current->run_ticks++;
}

/*
 * 从下标 last 的下一个位置开始，绕 tasks[] 查找一圈，
 * 返回第一个 READY 任务；一个都没有时返回 NULL。
 * 这一圈的最后要检查 last 自己：可能只有它能运行。
 */
static struct task *pick_next(int last)
{
	for (int i = 1; i <= MAX_TASKS; i++) {
		struct task *t = &tasks[(last + i) % MAX_TASKS];
		if (t->state == READY) {
			return t;
		}
	}
	return NULL;
}

/*
 * 决定接下来运行谁，然后切换过去。
 * switch_to() 最终执行 mret 进入任务，所以本函数不会返回。
 */
void schedule()
{
	struct task *prev = current;

	if (prev != NULL && prev->state == RUNNING) {
		prev->state = READY;
	}

	struct task *next = pick_next(last);
	if (next == NULL) {
		next = &idle;
	} else {
		last = next - tasks;
	}

	next->state = RUNNING;
	current = next;
	trace_schedule(prev, next);
	switch_to(&next->ctx);
}

/*
 * 每个 tick 调用一次：把已经到时的 SLEEPING 任务改为 READY。
 * 每唤醒一个任务，调用一次 trace_wake(t)。
 */
void wake_sleepers(uint32_t now)
{
	for (int i = 0; i < MAX_TASKS; i++) {
		struct task *t = &tasks[i];
		if (t->state == SLEEPING && now >= t->wakeup_tick) {
			t->state = READY;
			trace_wake(t);
		}
	}
}
