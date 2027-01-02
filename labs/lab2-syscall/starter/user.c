#include "os.h"
#include "user_api.h"

/*
 * 任务运行在 U 态，要输出只能通过 write() 请求内核。
 * 不要在任务中直接调用 printf()：它使用全局缓冲区，
 * 执行到一半可能被时钟中断打断，换成别的任务。
 */

/* 输出一个字符串：先数出长度，再交给 write() */
static void say(const char *s)
{
	uint32_t len = 0;

	while (s[len]) {
		len++;
	}
	write(s, len);
}

static void compute_forever(void)
{
	volatile uint32_t count = 0;

	while (1) {
		count++;
	}
}

#if defined(CASE_BADNUM)

/* make run CASE=badnum：A 乱填编号，B 正常工作 */
static void task_a(void)
{
	say("A: try some bad numbers\n");
	syscall(99);
	syscall(-1);
	syscall(-2);
	syscall(0);
	syscall(SYS_write + 1);
	say("A: I am still alive\n");
	compute_forever();
}

static void task_b(void)
{
	say("B: hello\n");
	compute_forever();
}

void os_main(void)
{
	task_create("A", task_a, 0);
	task_create("B", task_b, 0);
}

#elif defined(CASE_STEAL)

/*
 * make run CASE=steal：A 把 B 的 state 的地址交给 gethid()，
 * 想借内核的手改掉它。两个标志用来保证先后顺序：B 先说话，A 再动手。
 */
static volatile int b_ready, a_done;
static uint32_t *state_of_b;

static void task_a(void)
{
	while (!b_ready) {}
	say("A: let me change B's state\n");
	gethid(state_of_b);
	a_done = 1;
	say("A: done\n");
	compute_forever();
}

static void task_b(void)
{
	say("B: hello\n");
	b_ready = 1;
	while (!a_done) {}
	say("B: I am still alive\n");
	compute_forever();
}

void os_main(void)
{
	task_create("A", task_a, 0);
	int b = task_create("B", task_b, 0);
	state_of_b = (uint32_t *)&task_by_pid(b)->state;
}

#elif defined(CASE_BADPTR)

/* make run CASE=badptr：A 依次试验各种指针，前 5 个应该成功，其余应该被拒绝 */
static char global_buf[] = "global\n";
static struct task *me, *other;

static void task_a(void)
{
	uint32_t hid;
	char line[] = "A: from my stack\n";
	reg_t sp;
	asm volatile("mv %0, sp" : "=r" (sp));

	/* 正常的指针 */
	write("A: from rodata\n", 15);
	write(line, sizeof(line) - 1);
	write(line, 0);
	gethid(&hid);
	gethid((uint32_t *)(me->stack_top - 4));	/* 栈的最后 4 字节，刚好放得下 */

	/* 内核要写的地方不对 */
	gethid(NULL);
	gethid((uint32_t *)"rodata");			/* 只读数据 */
	gethid((uint32_t *)global_buf);			/* 全局变量 */
	gethid((uint32_t *)other);			/* B 的登记表 */
	gethid((uint32_t *)(other->stack_top - 64));	/* B 的栈 */
	gethid((uint32_t *)(sp - 16));			/* 自己的栈，但在 sp 以下 */
	gethid((uint32_t *)(me->stack_top - 2));	/* 后一半超出了栈 */

	/* 内核要读的地方不对 */
	write(NULL, 4);
	write(global_buf, 7);
	write((char *)other, 4);
	write((char *)me->stack_top - 4, 8);		/* 后一半超出了栈 */
	write(line, 0x7fffffff);			/* 长度太大 */
	write(line, 0xffffffff);			/* 地址加长度会溢出 */

	say("A: I am still alive\n");
	compute_forever();
}

static void task_b(void)
{
	compute_forever();
}

void os_main(void)
{
	me = task_by_pid(task_create("A", task_a, 0));
	other = task_by_pid(task_create("B", task_b, 0));
}

#else

/* make run：A、B 立即开始，C 延迟启动 */
static void task_a(void)
{
	char line[] = "A: my pid is ?\n";

	line[13] = '0' + getpid();
	write(line, sizeof(line) - 1);
	compute_forever();
}

static void task_b(void)
{
	char line[] = "B: my pid is ?\n";

	line[13] = '0' + getpid();
	write(line, sizeof(line) - 1);
	compute_forever();
}

static void task_c(void)
{
	char line[] = "C: I am on hart ?\n";
	uint32_t hid = 9;	/* 故意放一个不对的数，看内核会不会改它 */

	gethid(&hid);
	line[16] = '0' + hid;
	write(line, sizeof(line) - 1);
	say("C: sorry, I am late\n");
	compute_forever();
}

/* NOTICE: DON'T LOOP INFINITELY IN os_main() */
void os_main(void)
{
	task_create("A", task_a, 0);
	task_create("B", task_b, 0);
	task_create("C", task_c, 10);
}

#endif
