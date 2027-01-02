#include "os.h"

extern void trap_vector(void);
extern void uart_isr(void);
extern void timer_handler(void);

void trap_init()
{
	/*
	 * set the trap-vector base-address for machine-mode
	 */
	w_mtvec((reg_t)trap_vector);
}

void external_interrupt_handler()
{
	int irq = plic_claim();

	if (irq == UART0_IRQ){
      		uart_isr();
	} else if (irq) {
		printf("unexpected interrupt irq = %d\n", irq);
	}
	
	if (irq) {
		plic_complete(irq);
	}
}

reg_t trap_handler(reg_t epc, reg_t cause, struct context *cxt)
{
	reg_t return_pc = epc;
	reg_t cause_code = cause & MCAUSE_MASK_ECODE;
	
	if (cause & MCAUSE_MASK_INTERRUPT) {
		/* Asynchronous trap - interrupt */
		switch (cause_code) {
		case 7:
			timer_handler();
			break;
		case 11:
			external_interrupt_handler();
			break;
		default:
			printf("Unknown async exception! Code = %ld\n", cause_code);
			break;
		}
	} else {
		/* Synchronous trap - exception */
		switch (cause_code) {
		case 8:
			/* U 态执行了 ecall：处理完后回到它的下一条指令 */
			do_syscall(cxt);
			return_pc += 4;
			break;
		default:
			printf("Sync exceptions! Code = %ld, epc = %p\n", cause_code, epc);
			panic("OOPS! What can I do!");
		}
	}

	return return_pc;
}
