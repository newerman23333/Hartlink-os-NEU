# Common part for the Makefile.
# This file will be included by the Makefile of each project.

# Custom Macro Definition (Common part)

# CONFIG_SYSCALL 是 RVOS 原有的开关，在 start.S 中让任务运行在 U 态
DEFS += -DCONFIG_SYSCALL

# TRACE=y   只输出系统调用记录（默认）
# TRACE=all 再加上任务切换记录
# TRACE=n   都不输出，此时 trace.c 完全不参与编译
TRACE ?= y
ifeq (${TRACE}, y)
DEFS += -DCONFIG_TRACE_SYSCALL
SRCS_C += trace.c
else ifeq (${TRACE}, all)
DEFS += -DCONFIG_TRACE_SYSCALL -DCONFIG_TRACE_SWITCH
SRCS_C += trace.c
else ifneq (${TRACE}, n)
$(error TRACE 只能是 y、all 或 n)
endif

# CASE 选择 user.c 中的任务组合：demo、badnum、steal 或 badptr
CASE ?= demo
ifeq (${CASE}, badnum)
DEFS += -DCASE_BADNUM
else ifeq (${CASE}, steal)
DEFS += -DCASE_STEAL
else ifeq (${CASE}, badptr)
DEFS += -DCASE_BADPTR
else ifneq (${CASE}, demo)
$(error CASE 只能是 demo、badnum、steal 或 badptr)
endif

CROSS_COMPILE = riscv64-unknown-elf-
CFLAGS += -nostdlib -fno-builtin -g -Wall
CFLAGS += -march=rv32g -mabi=ilp32

QEMU = qemu-system-riscv32
QFLAGS = -nographic -smp 1 -machine virt -bios none

GDB = gdb-multiarch
CC = ${CROSS_COMPILE}gcc
OBJCOPY = ${CROSS_COMPILE}objcopy
OBJDUMP = ${CROSS_COMPILE}objdump
MKDIR = mkdir -p
RM = rm -rf

# 不同选项分开存放，切换选项时不会混用旧的 .o 文件
OUTPUT_PATH = out/${CASE}-trace-${TRACE}

# SRCS_ASM & SRCS_C are defined in the Makefile of each project.
OBJS_ASM := $(addprefix ${OUTPUT_PATH}/, $(patsubst %.S, %.o, ${SRCS_ASM}))
OBJS_C   := $(addprefix $(OUTPUT_PATH)/, $(patsubst %.c, %.o, ${SRCS_C}))
OBJS = ${OBJS_ASM} ${OBJS_C}

ELF = ${OUTPUT_PATH}/os.elf
BIN = ${OUTPUT_PATH}/os.bin

USE_LINKER_SCRIPT ?= true
ifeq (${USE_LINKER_SCRIPT}, true)
LDFLAGS = -T ${OUTPUT_PATH}/os.ld.generated
else
LDFLAGS = -Ttext=0x80000000
endif

.DEFAULT_GOAL := all
all: ${OUTPUT_PATH} ${ELF}

${OUTPUT_PATH}:
	@${MKDIR} $@

# start.o must be the first in dependency!
#
# For USE_LINKER_SCRIPT == true, before do link, run preprocessor manually for
# linker script.
# -E specifies GCC to only run preprocessor
# -P prevents preprocessor from generating linemarkers (#line directives)
# -x c tells GCC to treat your linker script as C source file
${ELF}: ${OBJS}
ifeq (${USE_LINKER_SCRIPT}, true)
	${CC} -E -P -x c ${DEFS} ${CFLAGS} os.ld > ${OUTPUT_PATH}/os.ld.generated
endif
	${CC} ${CFLAGS} ${LDFLAGS} -o ${ELF} $^
	${OBJCOPY} -O binary ${ELF} ${BIN}

${OUTPUT_PATH}/%.o : %.c
	${CC} ${DEFS} ${CFLAGS} -MMD -c -o $@ $<

${OUTPUT_PATH}/%.o : %.S
	${CC} ${DEFS} ${CFLAGS} -MMD -c -o $@ $<

# 修改头文件后自动重新编译相关文件
-include ${OBJS:.o=.d}

.PHONY : run
run: all
	@${QEMU} -M ? | grep virt >/dev/null || exit
	@echo "Press Ctrl-A and then X to exit QEMU"
	@echo "------------------------------------"
	@${QEMU} ${QFLAGS} -kernel ${ELF}

.PHONY : debug
debug: all
	@echo "To exit: press Ctrl-C if it is running, then input 'kill', 'y' and 'quit'"
	@echo "-------------------------------------------------------"
	@${QEMU} ${QFLAGS} -kernel ${ELF} -s -S &
	@${GDB} ${ELF} -q -x ../gdbinit

# STEP=1/2/3 只测试某一步，不写则全部测试
.PHONY : test
test:
	@python3 ../test/run_tests.py . ${STEP}

.PHONY : code
code: all
	@${OBJDUMP} -S ${ELF} | less

.PHONY : clean
clean:
	@${RM} out
