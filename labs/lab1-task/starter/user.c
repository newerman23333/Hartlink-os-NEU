#include "os.h"

/*
 * 任务只做计算，不打印：打印到一半可能被时钟中断打断，
 * 与内核的切换记录混在一起。运行情况请看切换记录。
 */
volatile uint32_t count_a, count_b, count_c;

static void task_a(void)
{
	while (1) {
		count_a++;
	}
}

static void task_b(void)
{
	while (1) {
		count_b++;
	}
}

static void task_c(void)
{
	while (1) {
		count_c++;
	}
}

/* NOTICE: DON'T LOOP INFINITELY IN os_main() */
void os_main(void)
{
#ifdef CASE_IDLE
	/* make run CASE=idle：开始时所有任务都在睡眠 */
	task_create("A", task_a, 5);
	task_create("B", task_b, 10);
	task_create("C", task_c, 15);
#else
	/* make run：A、B 立即就绪，C 延迟启动 */
	task_create("A", task_a, 0);
	task_create("B", task_b, 0);
	task_create("C", task_c, 10);
#endif
}
