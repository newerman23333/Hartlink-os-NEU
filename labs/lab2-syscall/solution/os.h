#ifndef __OS_H__
#define __OS_H__

#include "types.h"
#include "riscv.h"
#include "platform.h"

#include <stddef.h>
#include <stdarg.h>

/* uart */
extern int uart_putc(char ch);
extern void uart_puts(char *s);
extern int uart_getc(void);

/* printf */
extern int  printf(const char* s, ...);
extern void panic(char *s);

/* memory management */
extern void *page_alloc(int npages);
extern void page_free(void *p);

/* task management */
struct context {
	/* ignore x0 */
	reg_t ra;
	reg_t sp;
	reg_t gp;
	reg_t tp;
	reg_t t0;
	reg_t t1;
	reg_t t2;
	reg_t s0;
	reg_t s1;
	reg_t a0;
	reg_t a1;
	reg_t a2;
	reg_t a3;
	reg_t a4;
	reg_t a5;
	reg_t a6;
	reg_t a7;
	reg_t s2;
	reg_t s3;
	reg_t s4;
	reg_t s5;
	reg_t s6;
	reg_t s7;
	reg_t s8;
	reg_t s9;
	reg_t s10;
	reg_t s11;
	reg_t t3;
	reg_t t4;
	reg_t t5;
	reg_t t6;
	// upon is trap frame

	// save the pc to run in next schedule cycle
	reg_t pc; // offset: 31 * sizeof(reg_t)
};

/*
 * 任务状态。转换关系：
 *
 *   创建 ---------> READY <--------> RUNNING
 *   延迟创建 -> SLEEPING -(到时)-> READY
 */
enum task_state { UNUSED, READY, RUNNING, SLEEPING };

/* 任务控制块（PCB）：内核记录一个任务所需的全部信息 */
struct task {
	struct context ctx;	/* 约定放在第一个：任务地址就是 ctx 地址 */
	int pid;
	const char *name;
	enum task_state state;
	uint32_t wakeup_tick;	/* SLEEPING 时有效：到这个 tick 时唤醒 */
	uint32_t run_ticks;	/* 累计运行的 tick 数，Lab 4 使用 */
	reg_t stack_top;	/* 栈的最上端（不含），检查用户指针时使用 */
};

extern int  task_create(const char *name, void (*entry)(void), uint32_t delay);
extern void schedule(void);
extern void wake_sleepers(uint32_t now);
extern void task_account(void);
extern struct task *task_current(void);
extern struct task *task_by_pid(int pid);

/* system call */
extern void do_syscall(struct context *ctx);

/* timer */
extern uint32_t timer_now(void);

/* 系统调用记录：默认打开，用 make TRACE=n 关闭 */
#ifdef CONFIG_TRACE_SYSCALL
extern void trace_syscall(uint32_t num, reg_t arg0, reg_t arg1, int ret);
#else
#define trace_syscall(num, arg0, arg1, ret) \
	((void)(num), (void)(arg0), (void)(arg1), (void)(ret))
#endif

/* 任务切换记录：默认关闭，用 make TRACE=all 打开 */
#ifdef CONFIG_TRACE_SWITCH
extern void trace_create(struct task *t);
extern void trace_wake(struct task *t);
extern void trace_schedule(struct task *prev, struct task *next);
#else
#define trace_create(t)			((void)(t))
#define trace_wake(t)			((void)(t))
#define trace_schedule(prev, next)	((void)(prev), (void)(next))
#endif

/* plic */
extern int plic_claim(void);
extern void plic_complete(int irq);

#endif /* __OS_H__ */
