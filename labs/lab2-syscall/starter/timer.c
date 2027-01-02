#include "os.h"

/*
 * 每个 tick 约 100 毫秒。这个间隔便于肉眼观察切换记录，
 * 想让切换更频繁，只需要改这一个常量。
 */
#define TIMER_INTERVAL (CLINT_TIMEBASE_FREQ / 10)

static uint32_t _tick = 0;

/* load timer interval(in ticks) for next timer interrupt.*/
void timer_load(int interval)
{
	/* each CPU has a separate source of timer interrupts. */
	int id = r_mhartid();
	
	*(uint64_t*)CLINT_MTIMECMP(id) = *(uint64_t*)CLINT_MTIME + interval;
}

void timer_init()
{
	/*
	 * On reset, mtime is cleared to zero, but the mtimecmp registers 
	 * are not reset. So we have to init the mtimecmp manually.
	 */
	timer_load(TIMER_INTERVAL);

	/* enable machine-mode timer interrupts. */
	w_mie(r_mie() | MIE_MTIE);
}

uint32_t timer_now(void)
{
	return _tick;
}

/* 每次时钟中断执行一次。schedule() 不会返回，必须放在最后。 */
void timer_handler() 
{
	_tick++;

	task_account();
	wake_sleepers(_tick);
	timer_load(TIMER_INTERVAL);

	schedule();
}
