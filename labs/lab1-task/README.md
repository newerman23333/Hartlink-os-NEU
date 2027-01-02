# 实验一 任务管理：内核怎么知道谁能运行？

你好，欢迎来到第一个实验！

这个实验要写的代码不多，三处加起来大约 15 行。真正要花时间的是**看懂它为什么要这样写**。不用着急，我们一次只弄明白一件事。中间有哪句话没看懂，多半是我们少讲了一步，不是你的问题，请记下来告诉老师。

先看一个现象。这是实验完成后，内核打印出来的内容：

```
[tick 0] create A(READY) pid=1 wakeup_tick=0
[tick 0] create B(READY) pid=2 wakeup_tick=0
[tick 0] create C(SLEEPING) pid=3 wakeup_tick=10
[tick 0] start  A(RUNNING)
[tick 1] switch A(READY) -> B(RUNNING)
[tick 2] switch B(READY) -> A(RUNNING)
...
[tick 9] switch A(READY) -> B(RUNNING)
[tick 10] wake   C(READY)
[tick 10] switch B(READY) -> C(RUNNING)
```

有 A、B、C 三个任务。A 和 B 轮流运行，C 明明一开始就创建好了，却一直等到 `tick 10` 才加入。

**内核怎么知道 C 现在还不能运行？又怎么知道到时候了？** 整个实验只回答这一个问题。

> **文中的「AI提问点」是什么？**
>
> 实验的核心是**调度**（选谁运行、状态怎么改、什么时候叫醒）。但要让代码跑起来，还离不开一些**与调度核心无关、工程实现却绕不开**的知识：内核启动汇编、RISC-V 寄存器与指令、链接脚本、内存段与地址、中断控制器、交叉编译、GDB 调试等。
>
> 这些知识不用都塞进脑子，也不用我们在这里全部铺开。文中在对应位置放了 **AI提问点**——引号里就是写好的问题，**卡住或好奇时，把引号里的内容原样复制给 AI 就行**，不用自己组织语言。不需要每条都问，先把主线做通最重要。
>
> **推荐用法（Claude Code）**：在终端进入本实验目录 `labs/lab1-task`（注意是这一层，不是 `starter`），运行 `claude`，然后粘贴问题：
>
> ```bash
> cd labs/lab1-task
> claude
> ```
>
> 它会自动加载本目录的 `CLAUDE.md`（设定 AI 只做答疑、耐心拆解概念、不给你打分评价），同时通过 `.claude/settings.json` **锁住 `starter/sched.c`**（AI 改不了它，也不会直接替你写出 TODO 的完整代码），并禁止 AI 偷看 `solution/` 参考答案或执行丢弃你修改的 git 命令。
>
> 不用 Claude Code 的同学，把引号里的问题连同它提到的源码文件一起发给其他 AI 也可以，记得补一句：“请以这些源码为准（本实验是 RV32、无 OpenSBI、M 态处理 trap、未开分页），不要套用 xv6/rCore 的 S 态实现。”

---

## 1.1 先让它跑起来

我们先不讲原理，先看到它动起来。

### 建一个自己的分支

**分支**就像把作业本复印一份：你在复印件上随便写，原件不会变。在仓库根目录执行：

```bash
git switch -c my-lab1
git status
```

第一行显示“位于分支 my-lab1”（或 `On branch my-lab1`），就成功了。

> **AI提问点：**“`git switch -c my-lab1` 做了什么？后面的 `git status`、`git diff`、`git add`、`git commit` 和 `git restore sched.c` 分别操作了哪里（工作区、暂存区还是提交历史）？为什么 `git restore sched.c` 会丢掉还没提交的修改，而已经 `git commit` 的内容不会丢？我在 `starter` 子目录里执行 `git add sched.c`，git 是怎么找到仓库根目录的？”

### 运行

```bash
cd labs/lab1-task/starter
make run
```

这一条命令背后做了两件事：

| 名字 | 大白话 | 这里做了什么 |
|---|---|---|
| `make` | 照着菜谱（`Makefile`）干活的厨师 | 把 C 代码编译成内核文件 `os.elf` |
| QEMU | 用软件假扮的一台电脑 | 模拟一台 RISC-V 电脑，运行我们的内核 |

所以我们的内核没有直接运行在你的电脑上，写错了也不会弄坏电脑，放心改。

> **怎样退出？请先看这里。** 内核会一直运行，不会自己结束。
>
> 1. 按住 `Ctrl` 再按 `A`，然后**两个键都松开**。
> 2. 再单独按一下 `X`。
>
> 看到 `QEMU: Terminated` 就退出了。按 `Ctrl-C` 没有用，它会被传给内核。

### 你会看到什么

前面几行是内存信息，这个实验用不到，可以跳过。最后几行是：

```
[tick 0] create A(READY) pid=1 wakeup_tick=0
[tick 0] create B(READY) pid=2 wakeup_tick=0
[tick 0] create C(SLEEPING) pid=3 wakeup_tick=10
[tick 0] start  idle(READY)
```

然后就不动了。**这不是卡死。** `idle` 是“空闲任务”，没事可做时就运行它。现在内核还不会挑选任务，只好一直运行 `idle`。而内核只在**换任务**时才打印，所以没有新内容。

教会它挑选任务，就是你接下来要做的事。

> 编译时如果看到 `LOAD segment with RWX permissions` 警告，可以忽略，它来自 RVOS 原有的链接方式，不影响运行。

刚才的 `make run` 和屏幕上的几行字，背后有一条完整的编译工具链和启动链。它们属于工程底座，不是调度本身，想弄明白就让 AI 带你拆：

> **AI提问点：**“请结合 `common.mk` 和 `starter/Makefile` 讲讲：`make` 是怎么把 `.c` 和 `.S` 文件编译链接成 `os.elf` 的？为什么编译器前缀是 `riscv64-unknown-elf-`（带 64），编译选项却是 `-march=rv32g -mabi=ilp32`（32 位），运行的模拟器又是 `qemu-system-riscv32`？`-nostdlib`、`-fno-builtin` 是干什么的？QEMU 参数 `-bios none`、`-nographic`、`-smp 1` 各是什么意思？为什么按 `Ctrl-C` 退不出 QEMU，而 `Ctrl-A` 再按 `X` 可以？”

> **AI提问点：**“我想知道整个内核是怎么启动的。请结合 `starter/os.ld`、`starter/start.S` 和 `starter/kernel.c`，按时间顺序给我讲清楚：QEMU 带着 `-bios none` 启动后，第一条指令在哪里执行，怎么跳到 `0x80000000` 的？`ENTRY(_start)` 和链接顺序是怎么保证 `start.S` 的 `_start` 放在最开头的？从 `_start` 跳到 `start_kernel()` 之后，`kernel.c` 里那一串 `uart_init`、`page_init`、`trap_init`、`plic_init`、`timer_init`、`sched_init`、`os_main` 分别做了什么？为什么走到最后的 `schedule()` 就不会再往下执行到 `Would not go here!` 了？”

> **AI提问点：**“`starter/start.S` 里 `_start` 前几段汇编我有点看不懂，请对照代码逐段讲：读 `mhartid` 然后 `bnez t0, park` 是在干什么，`park` 里的 `wfi` 是什么意思？为什么要把 `_bss_start` 到 `_bss_end` 清零，循环里 `1:`、`1b`、`2:`、`2f` 这种数字标签是什么语法？设置 `sp` 栈指针时 `slli t0, t0, 10` 和 `.balign 16` 是在保证什么？那段配置 `pmpaddr0` 和 `pmpcfg0` 的代码（注释里说的 QEMU 6.0 workaround）到底是为什么必须的？”

---

## 1.2 动手前要弄懂的五件事

### 第一件：为什么需要“任务”？

想象银行只有**一个柜台**，却来了三位客人。柜员先给 A 办一小会儿，再给 B 办一小会儿，来回换。换得够快，每个人都觉得自己一直在被服务。

在电脑里：

- 柜台是 **CPU**，也就是真正执行指令的硬件。我们的 QEMU 只模拟了一个。RISC-V 把一个能独立执行指令的单元叫作 **hart**，这里可以先当成“一个 CPU”。
- 客人是**任务**，也就是一段正在运行的程序。
- 决定下一个轮到谁，叫作**调度**。做决定的那段代码，叫作**调度器**。

任务的代码在 `user.c`，A 是这样的：

```c
static void task_a(void)
{
	while (1) {      // 永远循环
		count_a++;   // 每次把计数器加 1
	}
}
```

注意，它是个死循环，**从来不会主动说“我用完了，换别人吧”**。那 B 怎么会有机会？

### 第二件：谁来打断正在运行的任务？

答案是一个闹钟。

电脑里有个硬件**定时器**，我们让它每 100 毫秒响一次。每响一次，叫作一个 **tick**。闹钟一响，CPU 就放下手上的任务，跳到内核代码里去。这种“被打断，然后跳进内核”的过程叫作 **trap**（陷入），其中由定时器引起的叫**时钟中断**。

这里最容易混淆的是：哪些事是硬件自动做的，哪些是我们写代码做的？

| 顺序 | 发生的事 | 谁做的 |
|---|---|---|
| 1 | 定时器到点，发出中断 | 硬件 |
| 2 | 记下“刚才执行到哪里了”，存进 `mepc` | 硬件 |
| 3 | 记下“为什么被打断”，存进 `mcause` | 硬件 |
| 4 | 从用户态（U 态）切到机器态（M 态） | 硬件 |
| 5 | 跳到 `mtvec` 指定的地址，也就是 `trap_vector` | 硬件 |
| 6 | 保存其他寄存器 | 软件：`entry.S` |
| 7 | 判断原因，决定接下来运行谁 | 软件：`trap.c`、`timer.c`、`sched.c` |

表里的几个新名字：

- **寄存器**：CPU 手边的小格子，正在计算的数都放在里面，数量很少，速度很快。
- `mepc`、`mcause`、`mtvec`：三个有专门用途的寄存器，分别放“回到哪里”“什么原因”“出事了去哪里”。
- **U 态和 M 态**：CPU 的两种权限。U 态像普通客人，有些指令不能用；M 态像银行经理，什么都能做。任务运行在 U 态，我们的内核运行在 M 态。

> **AI提问点：**“请结合 `starter/timer.c`、`starter/trap.c` 和 `starter/riscv.h`，把时钟中断那一刻 `mepc`、`mcause`、`mtvec`、`mie`、`mstatus` 这几个寄存器各自装什么、是硬件改的还是软件改的讲清楚。`mcause` 最高位 `0x80000000` 起什么作用，代码 7 和代码 11 分别是什么中断？另外我注意到一个矛盾：任务跑在 U 态时，`mstatus.MIE` 好像没有被显式设成 1，`start.S` 注释还说不用设 `MPIE`，那 M 态的定时器中断为什么照样能打断 U 态的任务？”

> **AI提问点：**“任务本来要在 M 态启动，后来是怎么跑到 U 态去的？请看 `starter/start.S` 里 `li t0, 3 << 11` 加 `csrc mstatus, t0` 这两句，给我讲讲 `csrc` 这条 CSR 指令是怎么按位清零的，`MPP` 是哪两位、清成 0 代表什么，`mret` 执行时硬件根据 `mstatus` 做了什么？再对比一下：`start.S` 的 `park` 循环里用了 `wfi`，为什么 `starter/sched.c` 里 `idle_entry` 的注释却写‘任务运行在 U 态，不能依赖 wfi，所以用空循环’？U 态到底哪些指令不能用？”

### 第三件：换走以后，怎么接着做？

你写作业写到一半去吃饭，回来想接着写，得记住两件事：写到第几行了，草稿纸上算到哪了。

任务也一样。它被换走之前，要把寄存器全部抄下来，这份记录叫作**上下文**，对应 `struct context`。其中有两个特别重要：

- **PC**（程序计数器）：执行到哪条指令，也就是“写到第几行”。
- **sp**（栈指针）：任务的**栈**用到了哪里。栈是任务自己的草稿纸，放函数里的临时变量。

抄写的工作在 `entry.S` 里，用汇编完成。**这部分已经写好，你不用改**，只看最关键的三句：

```asm
trap_vector:
	csrrw	t6, mscratch, t6
	reg_save t6
```

| 代码 | 翻译成人话 |
|---|---|
| `trap_vector:` | 给这个位置起个名字，中断后 CPU 就跳到这里 |
| `csrrw t6, mscratch, t6` | 把 `t6` 和 `mscratch` 里的内容对调。`mscratch` 里事先放着“当前任务的记录本在哪里”，对调后 `t6` 就指向记录本 |
| `reg_save t6` | 把寄存器一个个抄到记录本里（`t6` 自己随后单独保存） |

恢复时用 `switch_to(下一个任务的上下文)`：把记录本里的内容抄回寄存器，最后执行一条 `mret` 指令。`mret` 的意思是“从 trap 返回”，由硬件回到 `mepc` 记录的位置，并切回 U 态。

> **一个反直觉的地方：`switch_to()` 不会返回。**
> 普通函数执行完会回到调用它的地方。但 `switch_to()` 一执行，CPU 就去运行下一个任务了，写在它后面的代码不会执行。所以 `schedule()` 把它放在最后一行。

> **AI提问点：**“请打开 `starter/entry.S`，把 `trap_vector` 和 `switch_to` 里的汇编给我完整翻译成人话：RISC-V 里 `csrr`、`csrw`、`csrrw` 三个有什么区别？`csrrw t6, mscratch, t6` 为什么要交换而不是普通赋值，交换之后原来的 `t6` 是怎么通过 `t5` 和 `mscratch` 倒一手存进 `30*SIZE_REG` 的？`.macro reg_save` 里面的 `STORE ra, 0*SIZE_REG(\base)` 这种写法是什么意思，为什么跳过 `gp` 和 `tp`（对应偏移 8 和 12 的槽位怎么办）？`31*SIZE_REG(t5)` 存的是哪个寄存器的值？`call trap_handler` 之前参数放在 `a0`、`a1`、`a2` 是什么约定，`trap_handler` 返回后为什么要 `csrw mepc, a0`？还有 `timer_handler` 调 `schedule` 再调 `switch_to` 最后直接 `mret` 切走，那 `trap_handler` 后面的代码和 `trap_vector` 末尾那段恢复代码还会执行吗？”

> **AI提问点：**“我汇编基础比较弱，请给我系统补一下看懂这个内核够用的 RISC-V 寄存器和汇编指令：32 个通用寄存器（`x0`~`x31`，以及 `zero`、`ra`、`sp`、`gp`、`tp`、`t0`~`t6`、`s0`~`s11`、`a0`~`a7` 这些别名）分别一般干什么用，`x0`/`zero` 为什么是特殊寄存器？`la`、`li`、`mv` 为什么叫‘伪指令’，它们背后实际会变成什么指令（比如 `auipc` 加 `addi` 是什么）？`lw`/`sw`、`add`/`addi`/`slli`/`srai`、`beq`/`bnez`/`bltu`/`bgeu`、`j`/`call`/`jalr`/`ret` 各做什么，带 `u` 的跳转（`bltu`/`bgeu`）和普通跳转有什么区别？函数调用时返回地址为什么放在 `ra`、参数放哪、为什么栈要保持 16 字节对齐？”

### 第四件：光记住“做到哪”还不够

RVOS 原来只有上面说的 `struct context`。它知道每个任务做到哪了，但不知道**这个任务现在能不能运行**，所以只会按顺序一个一个轮。

就像医院叫号：如果只有一叠病历，护士只能挨个叫，叫到出去做检查的人也不知道。她需要一张登记表，写明每个人是“在等候”“正在看病”还是“还没到时间”。

操作系统里的这张登记表，叫作**任务控制块**，英文缩写是 **PCB**。它在 `os.h` 里：

```c
struct task {
	struct context ctx;     // 上下文：做到哪了
	int pid;                // 编号
	const char *name;       // 名字，打印时用
	enum task_state state;  // 状态：现在能不能运行
	uint32_t wakeup_tick;   // 如果在睡觉，几点叫醒
	uint32_t run_ticks;     // 一共运行了多久，实验四才用
};
```

这里要分清**代码**和**数据**：`task_a()` 是代码，规定任务做什么；`struct task` 是数据，是内核为它记的账。调度器改的是账本，不会改任务的代码。

| | `struct context` | `struct task` |
|---|---|---|
| 像什么 | 书签和草稿 | 整张登记表 |
| 回答的问题 | 做到哪了？ | 它是谁？能运行吗？ |
| 关系 | 是右边的一部分 | 包含左边 |
| 谁在用 | 汇编 `entry.S` | 调度器 `sched.c` |

其中最关键的是 `state`，一共四种：

| 状态 | 意思 | 在医院里 |
|---|---|---|
| `UNUSED` | 这一格是空的，没有任务 | 空白的登记格 |
| `READY` | 可以运行，在等 CPU | 在候诊区等叫号 |
| `RUNNING` | 正在使用 CPU | 正在诊室里 |
| `SLEEPING` | 没到时间，不能运行 | 预约了稍后的号 |

状态之间这样变化：

```
创建 ─────────> READY ──── 被选中 ───> RUNNING
                 ^ ^                      │
                 │ └────── 时钟中断 ──────┘
                 │
                到时间
                 │
延迟创建 ───> SLEEPING
```

图里正好有三个动作：**被选中、改状态、到时间叫醒**。它们就是你要完成的三个小实验。

### 第五件：这些东西放在内存的哪里？

把**内存**想成一长排储物柜，每个柜子有一个号码，这个号码就是**地址**。地址通常写成 `0x8000f410` 这样：`0x` 表示后面是十六进制数，这里当成柜子号码来看就行。

我们的内核从 `0x80000000` 号柜子开始放。下图只画和本实验有关的部分，**上面的地址大，下面的地址小**：

```
0x88000000 ┌──────────────────────────┐ 内存到此为止
           │ 空闲内存                 │ 本实验不用
0x8000fa74 ├──────────────────────────┤
           │ _tick                    │ 现在是第几个 tick
0x8000fa70 ├──────────────────────────┤
           │ current                  │ 正在运行的任务，它的登记表在哪
0x8000fa6c ├──────────────────────────┤
           │ idle                     │ 空闲任务的登记表
0x8000f9d8 ├──────────────────────────┤
           │ tasks[0] ~ tasks[9]      │ 10 张登记表          ← 本实验的主角
0x8000f410 ├──────────────────────────┤
           │ idle_stack               │ 空闲任务的栈，4 KB
0x8000e410 ├──────────────────────────┤
           │ task_stack[0] ~ [9]      │ 10 个任务的栈，每个 4 KB
0x80004410 ├──────────────────────────┤
           │ count_a、count_b 等      │ 任务的计数器，还有打印用的缓冲区
0x80004010 ├──────────────────────────┤
           │ last                     │ 上次选中第几格
0x80004000 ├──────────────────────────┤
           │ 代码和只读数据           │ task_a()、schedule()、"A" 这些名字
0x80000000 └──────────────────────────┘ 内核从这里开始
```

代码在最下面，数据在上面。三个小实验**只改变上面数据的内容，不会移动它们的位置**。所以后面每一步，我们都看同一块内存里的数怎么变。

再把 `tasks[]` 放大。每张登记表占 148 个字节，一张挨着一张：

| 登记表 | 起始地址 | 任务 | 它的栈 |
|---|---|---|---|
| `tasks[0]` | `0x8000f410` | A | `0x80004410` ~ `0x80005410` |
| `tasks[1]` | `0x8000f4a4` | B | `0x80005410` ~ `0x80006410` |
| `tasks[2]` | `0x8000f538` | C | `0x80006410` ~ `0x80007410` |
| `tasks[3]` | `0x8000f5cc` | 空 | 暂时没人用 |

栈是**从大地址往小地址用**的，所以 A 刚创建时，`sp` 指向它那块栈的最上端 `0x80005410`。

最后放大一张登记表，以 A 的 `tasks[0]` 为例：

```
0x8000f410  ctx          128 字节   32 个寄存器位置，每个 4 字节
0x8000f490  pid            4 字节
0x8000f494  name           4 字节   只存名字的地址，"A" 本身在只读数据里
0x8000f498  state          4 字节   ← lab1_2 和 lab1_3 改的就是它
0x8000f49c  wakeup_tick    4 字节
0x8000f4a0  run_ticks      4 字节
```

> 这些地址是用本仓库的代码实际编译、运行得到的。你增加变量、大量修改代码或换了编译器后，地址可能不同，但查看的方法一样，见 1.5 节的“亲眼看一看”。

> **AI提问点：**“请结合 `starter/os.ld` 和 `starter/mem.S` 讲讲：`.text`、`.rodata`、`.data`、`.bss` 这几段分别放什么东西，`.data` 前面的 `. = ALIGN(4096)` 是在干什么？`os.ld` 里 `PROVIDE(_bss_start = .)` 这种 `_bss_start` 是 C 变量吗，它的‘值’存在内存里吗？既然这样，`page.c` 里为什么写的是 `extern ptr_t TEXT_START`（大写）而不是直接用 `_text_start`，`mem.S` 里 `TEXT_START: SIZE_PTR _text_start` 在中间起什么作用？还有 `common.mk` 里为什么要先用 `gcc -E -P -x c os.ld` 处理一遍链接脚本，编译时那个 `LOAD segment with RWX permissions` 警告又是链接器在提醒什么？”

> **AI提问点：**“上面写的 `tasks[0]` 在 `0x8000f410`、`last` 在 `0x80004000` 这些地址，我想知道怎么自己在我的电脑上查出来，而不是背下来。请教我：怎么用 `riscv64-unknown-elf-nm` 或 `objdump` 在 `os.elf` 里查 `tasks`、`idle`、`_tick`、`last` 的地址和它们所在的段？用 GDB 怎么打印这些变量的地址（`p &tasks[0]`），怎么用 `ptype /o struct task` 直接看到 `ctx`、`pid`、`name`、`state` 每个字段的字节偏移、验证 `struct task` 是不是 148 字节？再解释一下：栈为什么‘从大地址往小地址用’，`task_setup` 里 `ctx.sp = stack + STACK_SIZE` 指向的是栈的最上端，那调用函数压栈时 `sp` 是怎么变的？”

---

## 1.3 lab1_1 选出下一个任务

### 给定应用

`user.c` 中的 `os_main()` 创建了三个任务：

```c
task_create("A", task_a, 0);    // 0：马上就绪
task_create("B", task_b, 0);
task_create("C", task_c, 10);   // 10：先睡 10 个 tick
```

所有任务都放在 `sched.c` 的数组 `tasks[]` 里，一共 10 格：

```
下标      0      1       2        3     ...    9
任务      A      B       C       空            空
状态    READY  READY  SLEEPING  UNUSED        UNUSED
```

现在运行，只有 `idle`。我们希望 A、B 能轮流运行。

### 实验内容

打开 `sched.c`，找到 `TODO 1`，补全函数：

```c
static struct task *pick_next(int last)
{
	/* TODO 1：选择下一个任务 */
	return NULL;
}
```

- `last`：上一次选中的是第几格。
- 要返回：下一个状态为 `READY` 的任务。
- 一个都没有时返回 `NULL`，意思是“没找到”。内核会改为运行 `idle`。

### 实验指导

**为什么要从 `last` 的下一格开始找？**

如果每次都从第 0 格开始，最先看到的总是 A，B 就永远没有机会。从上次的**下一格**开始，大家才能轮流。这种方法叫**轮转调度**。

假设上次运行的是 A，`last` 是 0，查找的顺序是：

```
1(B) → 2(C) → 3 → 4 → ... → 9 → 0(A)
 ↑                                ↑
从下一格开始                   最后看自己
```

这里有两个小问题要解决。

**问题一：走到第 9 格以后，怎么回到第 0 格？** 用取余 `%`，也就是除法的余数。`10 % 10` 是 0，正好回到开头；`3 % 10` 还是 3，不受影响。

**问题二：为什么最后还要看自己？** 如果只有 A 能运行，转一圈没有别人，那就应该继续运行 A。漏看自己，内核会以为没人能运行，跑去执行 `idle`。

试着自己写。想不出来再打开提示，不丢人。

<details>
<summary>提示 1：循环怎么写</summary>

让 `i` 从 1 数到 `MAX_TASKS`（包含），每次看第 `(last + i) % MAX_TASKS` 格。

`i = 1` 时是下一格；`i = MAX_TASKS` 时，正好回到 `last` 自己。

</details>

<details>
<summary>提示 2：循环里面做什么</summary>

1. 取出这一格的地址：`struct task *t = &tasks[...];`。`&` 表示“取地址”，这样 `t` 就指向数组里的那一格，而不是复制一份。
2. 如果 `t->state == READY`，就 `return t;`。
3. 循环结束还没找到，执行原来的 `return NULL;`。

</details>

### 运行结果

```bash
make test STEP=1
```

看到 `PASS  [第 1 步] 就绪任务轮流运行` 就对了。再执行 `make run`：

```
[tick 0] start  A(READY)
[tick 1] switch A(READY) -> B(READY)
[tick 2] switch B(READY) -> A(READY)
```

A 和 B 轮流运行了，你写出了一个能工作的调度器！

不过仔细看：B 正在运行，状态却写着 `READY`。账本和事实对不上。下一步就来改正。

### 看看内存

`tick 1` 时，内核已经选好下一个任务，正要切换过去。这一刻的内存，填代码之前和之后对比：

| 内存里的数据 | 填之前 | 填之后 | 说明 |
|---|---|---|---|
| `last` | 9 | **1** | 9 是初始值，表示还没选中过；现在选中了第 1 格 |
| `current` | `0x8000f9d8`（idle） | **`0x8000f4a4`（B）** | 换成了 B 的登记表 |
| `tasks[0].state`（A） | `READY` | `READY` | |
| `tasks[1].state`（B） | `READY` | `READY` | 该是 `RUNNING`，lab1_2 来改 |
| `tasks[2].state`（C） | `SLEEPING` | `SLEEPING` | |

你的代码只决定了“选谁”，所以变的是 `last` 和 `current`，状态一个都没动。

A 的上下文也变了，因为它真的运行过，又被换下来：

| | `tick 0`，A 还没运行 | `tick 1`，A 刚被换下 |
|---|---|---|
| `tasks[0].ctx.sp` | `0x80005410`，栈的最上端 | `0x80005400`，用掉了 16 字节 |
| `tasks[0].ctx.pc` | `task_a()` 的开头 | `task_a()` 循环里的某一条指令 |

这就是“书签”：下次轮到 A，就从循环里接着执行，不会从头开始。

> **AI提问点：**“A 运行过再被换下，所以 `ctx` 里存的是真实的现场。可 `B` 和 `C` 在刚创建时一次都还没运行过！请看 `starter/sched.c` 的 `task_setup()`：它只填了 `ctx.sp` 和 `ctx.pc`，`ctx` 里其他字段（比如 `ra`、`s0`、`a0`）全是 0（因为 BSS 清零）。第一次 `switch_to(&next->ctx)` 把这一堆 0 恢复进通用寄存器时，CPU 为什么不会出错，反而能正好从 `task_a()` 的第一条指令开始执行？`ra` 也是 0，万一以后 `task_a` 返回了会发生什么？”

### 保存你的成果

`git commit` 像游戏存档，以后改坏了可以回到这里：

```bash
git diff                 # 看看自己改了什么，按 q 退出
git add sched.c          # 选中要存档的文件
git commit -m "lab1_1: 选择下一个就绪任务"
```

---

## 1.4 lab1_2 让账本和事实一致

### 给定应用

还是刚才的 A、B、C。现在的问题是，每个运行过的任务都显示 `READY`。

**为什么一定要改对？** 现在看起来也能轮流运行，但账本不准，内核就无法回答“谁正在使用 CPU”。后面的实验里，任务会主动睡觉、退出，到时都要靠状态来判断。

### 实验内容

在 `schedule()` 中完成 `TODO 2a` 和 `TODO 2b`：

- **2a**：旧任务如果是 `RUNNING`，改回 `READY`。
- **2b**：选出的新任务，改为 `RUNNING`。

### 实验指导

`schedule()` 做的事，像护士叫下一位：

```
① 请诊室里的人回到候诊区      TODO 2a：RUNNING → READY
        │
② 从候诊区选下一位            pick_next()，你刚写好的
        │
③ 请他进诊室                  TODO 2b：READY → RUNNING
        │
④ 开始看病                    switch_to()，不再返回
```

代码里有两个名字：`prev` 是刚才运行的任务，`next` 是接下来要运行的任务。

**为什么 ① 必须在 ② 之前？**

`pick_next()` 只找 `READY` 的任务。假设只有 A 能运行：

| | 先改 A，再挑选 | 先挑选，再改 A |
|---|---|---|
| 挑选时 A 的状态 | `READY` | `RUNNING` |
| 结果 | 选中 A，继续运行 | 找不到人，运行 `idle` |

**为什么 2a 要先判断 `prev` 是不是 `NULL`？**

内核刚启动、第一次调度时，还没有任何任务运行过，所以 `prev` 是 `NULL`，也就是“没有”。对一个不存在的任务改状态，内核会出错。

<details>
<summary>提示：2a 怎么写</summary>

用 `&&` 把两个条件连起来，它表示“并且”：

- `prev != NULL`：有旧任务
- `prev->state == RUNNING`：它确实在运行

顺序不能反。C 语言会先看左边，左边不成立就不再看右边，这样才不会去访问不存在的任务。

</details>

### 运行结果

```bash
make test STEP=2
make run
```

```
[tick 0] start  A(RUNNING)
[tick 1] switch A(READY) -> B(RUNNING)
[tick 2] switch B(READY) -> A(RUNNING)
```

现在每一行都说得通了：A 被换下，回去等候；B 上场，正在运行。

### 看看内存

看连续两次切换前的内存，变化的是加粗的部分：

| 内存里的数据 | `tick 0`，A 即将运行 | `tick 1`，B 即将运行 | 谁改的 |
|---|---|---|---|
| `last` | 0 | **1** | `schedule()` |
| `current` | `0x8000f410`（A） | **`0x8000f4a4`（B）** | `schedule()` |
| `tasks[0].state`（A） | `RUNNING` | **`READY`** | 你写的 2a |
| `tasks[1].state`（B） | `READY` | **`RUNNING`** | 你写的 2b |
| `tasks[2].state`（C） | `SLEEPING` | `SLEEPING` | 没人改 |

现在 `current` 指向谁，谁的状态就是 `RUNNING`，账本和事实一致了。

### 保存你的成果

```bash
git diff
git add sched.c
git commit -m "lab1_2: 切换时更新任务状态"
```

---

## 1.5 lab1_3 到时间了，叫醒它

### 给定应用

让上一步的内核多运行一会儿，C 始终没有出现。它创建时是 `SLEEPING`，而 `pick_next()` 只选 `READY`，**没有人把它叫醒**。

### 实验内容

完成 `TODO 3`：

```c
void wake_sleepers(uint32_t now)
{
	/* TODO 3：唤醒到时的任务 */
}
```

- `now`：现在是第几个 tick。
- 要做的事：把所有**到时间**的睡眠任务改为 `READY`，并对每个任务调用一次 `trace_wake(t)`，打印记录。

### 实验指导

**谁来叫醒 C？** C 自己不行，它没有在运行，执行不了任何代码。所以要由内核来叫。

内核什么时候有机会呢？每次时钟中断。看 `timer.c`：

```c
void timer_handler()
{
	_tick++;                      // 时间往前走一格

	task_account();               // 给刚才运行的任务记账
	wake_sleepers(_tick);         // 看看谁该醒了  ← 你要写的
	timer_load(TIMER_INTERVAL);   // 重新定好下一次闹钟

	schedule();                   // 选下一个任务，不再返回
}
```

顺序很有讲究：**先叫醒，再挑选**。这样 C 在 `tick 10` 醒来，当场就能参加挑选。

**叫醒不等于马上运行。** 叫醒只是从 `SLEEPING` 变成 `READY`，相当于走进候诊区。什么时候轮到它，仍由 `pick_next()` 决定。

> **AI提问点：**“关于这个‘闹钟’本身的硬件原理：`starter/timer.c` 里 `timer_load()` 是直接往 `CLINT_MTIMECMP(id)` 和 `CLINT_MTIME` 这些地址读写数，这属于内存映射 IO（MMIO）方式，它为什么完全不经过 PLIC 中断控制器？而 `starter/plic.c` 里串口中断却要走 PLIC 的 priority、threshold、`claim`、`complete` 一整套流程？CLINT 和 PLIC 分工是什么，`platform.h` 里它们的地址 `0x02000000`、`0x0C000000` 是怎么来的？另外 `timer_load` 在 32 位机器上用 `*(uint64_t*)` 一次写一个 64 位数，`objdump` 出来实际会发生什么？`timer_init` 注释说复位后 `mtimecmp` 不会被清零所以要手动初始化，这是什么意思？为什么每次 `timer_handler` 里都要重新调一次 `timer_load(TIMER_INTERVAL)`？”

<details>
<summary>提示：判断条件</summary>

从第 0 格到第 9 格都看一遍。一个任务要满足两个条件才能叫醒：

- `t->state == SLEEPING`：它确实在睡觉
- `now >= t->wakeup_tick`：时间到了

第一个条件不能省。空格子的 `wakeup_tick` 是 0，看起来也“到时间了”，但那里并没有任务。

先改状态，再调用 `trace_wake(t)`，打印出来的才是 `READY`。

</details>

### 运行结果

```bash
make test STEP=3
make run
```

```
[tick 9] switch A(READY) -> B(RUNNING)
[tick 10] wake   C(READY)
[tick 10] switch B(READY) -> C(RUNNING)
[tick 11] switch C(READY) -> A(RUNNING)
```

C 准时加入了！

### 看看内存

`tick 10` 这一次中断里，C 的状态变了两次：

| 内存里的数据 | ① 叫醒之前 | ② 叫醒之后 | ③ 切换之前 |
|---|---|---|---|
| `tasks[2].state`（C） | `SLEEPING` | **`READY`** | **`RUNNING`** |
| `tasks[2].wakeup_tick`（C） | 10 | 10 | 10 |
| `tasks[1].state`（B） | `RUNNING` | `RUNNING` | **`READY`** |
| `tasks[0].state`（A） | `READY` | `READY` | `READY` |
| `last` | 1 | 1 | **2** |
| `current` | `0x8000f4a4`（B） | `0x8000f4a4`（B） | **`0x8000f538`（C）** |

① 到 ② 是你刚写的 `wake_sleepers()`，这些数据里它只改了一个。② 到 ③ 是前两步写的 `schedule()`。

`wakeup_tick` 一直是 10，没有人清掉它。所以要靠 `state` 判断任务是不是在睡觉，不能只看时间。

### 换一种场景

让三个任务一开始都在睡觉：

```bash
make run CASE=idle
```

```
[tick 0] start  idle(RUNNING)
[tick 5] wake   A(READY)
[tick 5] switch idle(READY) -> A(RUNNING)
[tick 10] wake   B(READY)
[tick 10] switch A(READY) -> B(RUNNING)
```

`tick 1` 到 `tick 4` 没有输出，是因为一直在运行 `idle`，没有换任务。

### 保存你的成果

```bash
git diff
git add sched.c
git commit -m "lab1_3: 唤醒到时的任务"
```

### 亲眼看一看（选做）

上面表格里的数，可以用 **GDB** 自己查。GDB 是调试器，能让内核停在某一处，再查看内存：

```bash
make debug
```

出现 `(gdb)` 后，逐行输入：

```
break switch_to
continue
print last
print current->name
print tasks[0].state
print &tasks[1]
print/x tasks[0].ctx.sp
```

| 命令 | 意思 |
|---|---|
| `break switch_to` | 执行到 `switch_to` 时停下 |
| `continue` | 继续运行，直到停下 |
| `print 名字` | 显示它的内容；前面加 `&` 显示地址；`/x` 表示用十六进制 |

第一次停下是 `tick 0`，再输入一次 `continue` 就到 `tick 1`，可以和 lab1_2 的表格对照。

> **怎样退出？** 在 `(gdb)` 后先输入 `kill`，再输入 `y`，最后输入 `quit`。
>
> 不要直接 `quit`：那样只关掉了 GDB，QEMU 还会留在后台，不停地打印。

> **AI提问点：**“关于 GDB 调试本身的原理：`common.mk` 里 `make debug` 给 QEMU 加了 `-s -S` 两个参数，分别是什么意思？GDB 的 `target remote :1234` 是怎么连上 QEMU 的，为什么能在没有操作系统的裸机内核里断住用户态死循环？除了 `break`、`continue`、`print`，怎么在 GDB 里查看当前的 `mepc`、`mcause`、`mstatus` 这些 CSR（比如 `p $mepc` 或 `info registers`）、看调用栈回溯（`bt`）、查看某条汇编或 C 代码（`disassemble`、`list`）？`Makefile` 里 `make code` 用到的 `objdump -S` 又是怎么把 C 代码和汇编混在一起显示的？为什么 `make debug` 退出时必须先 `kill` 再 `quit`，直接 `quit` 会让 QEMU 留在后台？”

### 完整测试

最后完整测试一遍，大约需要 20 秒：

```bash
make test
```

看到 `通过 5/5`，恭喜，实验一完成！

---

## 1.6 从头到尾串一遍

现在可以回答开头的问题了。以 `tick 10` 为例，B 正在运行：

```
B 正在运行（U 态）
   │
   │  定时器到点
   │  硬件：记下位置和原因，切到 M 态，跳到 trap_vector
   v
trap_vector       entry.S   把 B 的寄存器抄到 B 的 ctx
   v
trap_handler()    trap.c    看原因：是时钟中断
   v
timer_handler()   timer.c   tick 变成 10
   ├─> wake_sleepers()      C 到时间了：SLEEPING → READY     【lab1_3】
   v
schedule()        sched.c   B：RUNNING → READY               【lab1_2】
   ├─> pick_next()          从 B 的下一格开始找，找到 C      【lab1_1】
   │                        C：READY → RUNNING               【lab1_2】
   v
switch_to()       entry.S   把 C 的 ctx 抄回寄存器
   │
   │  mret
   │  硬件：切回 U 态，跳到 C 该执行的位置
   v
C 正在运行（U 态）
```

所以，内核怎么知道 C 不能运行？**因为登记表上写着 `SLEEPING`。** 怎么知道时间到了？**每个 tick 都查一遍 `wakeup_tick`。**

试着不看图，把这个过程讲给同学听。能讲出来，就是真的懂了。

---

## 1.7 真实的操作系统也这样做吗？

思路相同，做法更复杂。以 Linux 为例：

| | 我们的小内核 | Linux |
|---|---|---|
| 登记表 | `struct task`，6 项 | `struct task_struct`，内容多得多 |
| 就绪和运行 | 分成 `READY`、`RUNNING` | 都叫 `TASK_RUNNING`，另外记录谁正在 CPU 上 |
| 挑选任务 | 轮流，逐个查数组 | 普通任务按公平原则选择，用专门的数据结构加快查找 |
| 叫醒任务 | 每个 tick 查一遍所有任务 | 用专门的定时器机制，不必逐个检查任务 |
| 空闲时 | 空循环，CPU 一直在忙 | 让 CPU 休息，省电 |
| 处理中断时用的栈 | 借用当前任务的栈 | 使用内核自己的栈，和用户栈分开 |
| 内存保护 | 没有，任务能改内核的数据 | 用页表隔开，任务碰不到内核 |

最后两行是我们为了好懂而做的简化，**真实系统不能这样**：任务一旦写坏自己的栈或内核数据，整个系统都会受影响。

---

## 1.8 遇到问题看这里

第一条是试做时真实遇到的。其余现象是在参考实现上故意改错后，实际运行得到的。

**终端里打不了字**

`make run` 还在运行，键盘输入都交给了 QEMU。按 1.1 节的方法退出。如果是 `make debug` 之后不停刷屏，或者还是退不出来，就另开一个终端执行：

```bash
pkill -f qemu-system-riscv32
```

**一直是 A，从不切换**

```
[tick 0] start  A(RUNNING)
```

后面没有 `switch`。检查 `pick_next()`：`i` 是不是从 0 开始了？那样每次最先看到的都是自己。

**只有一个任务时，运行一次就变成 idle**（`CASE=idle` 时出现）

```
[tick 5] switch idle(READY) -> A(RUNNING)
[tick 6] switch A(READY) -> idle(RUNNING)
```

循环条件写成了 `i < MAX_TASKS`，最后漏看了自己。应该是 `<=`。

**A、B 各运行一次，就再也不出现**

```
[tick 1] switch A(RUNNING) -> B(RUNNING)
[tick 2] switch B(RUNNING) -> idle(RUNNING)
```

漏了 2a。A、B 一直是 `RUNNING`，而 `pick_next()` 只找 `READY`。

**创建任务后就没有输出，连 `start` 都没有**

2a 没有判断 `prev != NULL`。这时还没有任务的记录本可以保存现场，内核连报错都做不到，看起来像卡住了。

**`Sync exceptions! Code = 5`，然后 `panic`**

```
[tick 1] wake   A(READY)
[tick 1] wake   B(READY)
Sync exceptions! Code = 5, epc = 0x80002798
panic: OOPS! What can I do!
```

`Code = 5` 表示读了不能读的地址，`panic` 是内核发现无法继续，主动停下。原因是唤醒时没有检查 `SLEEPING`，把空格子当成了任务，去读它不存在的名字。你看到的 `epc` 可能和这里不同。

> **AI提问点：**“`trap.c` 里打印的 `Sync exceptions! Code = 5, epc = ...` 是怎么来的？`mcause` 低位的异常码 `5` 在 RISC-V 规范里叫什么名字、意思是‘访问了什么地址出了什么错’？RISC-V 还有哪些常见同步异常码（比如指令地址不对齐、非法指令、ecall 等对应的编号）？同步异常发生时 `mepc`（也就是打印出来的 `epc`）指向的是出错的那条指令本身还是它的下一条（和时钟中断发生时有什么区别）？如果下次我遇到别的 `epc` 或 panic，怎么在 GDB 里用 `info line *地址`、`list *地址`、`disassemble` 精确定位到是哪一行 C 代码、哪一条汇编出的错？为什么空指针 `NULL`（地址 0）在这里一解引用就会异常？”

**改乱了，想重来**

```bash
git restore sched.c
```

文件会回到上一次提交的样子。**注意：还没提交的修改会丢失，找不回来。**

---

## 1.9 想一想，再试一试

**思考题**（先自己想，再打开答案）

1. C 在 `tick 10` 醒来，就一定在 `tick 10` 运行吗？

<details>
<summary>参考答案</summary>

不一定。醒来只是变成 `READY`，还要排队。这次能马上运行，是因为 `tick 9` 运行的是 B，而 C 正好在 B 的下一格。如果当时运行的是 A，就会先轮到 B。

</details>

2. 为什么 `idle` 不放进 `tasks[]`？

<details>
<summary>参考答案</summary>

放进去，它就会和 A、B 一起轮流，白白占用时间。它应该只在没有别人能运行时出场。

</details>

3. 为什么 `ctx` 必须是 `struct task` 的第一项？

<details>
<summary>参考答案</summary>

放在第一项时，任务的地址和它的 `ctx` 的地址相同。目前 `schedule()` 传给汇编的是 `&next->ctx`，所以换个位置暂时也能工作。但这样约定以后，拿到 `mscratch` 中的地址，就能直接找到整个任务，后面扩展时更方便、也不容易出错。

</details>

**挑战任务**

1. ★ 在 `user.c` 中增加任务 D，延迟 20 个 tick。先在纸上写出 `tick 20` 到 `tick 25` 的运行顺序，再运行验证。
2. ★★ 让每个任务连续运行 2 个 tick 再切换。这叫**时间片**，实验四会用到。改完后 `make test` 会有几项不通过，这是正常的，因为测试按每个 tick 切换一次来检查。

**对照参考实现**

自己完成以后，可以看参考实现的每一步改了什么：

```bash
git diff lab1-start lab1-step1 -- ../solution    # lab1_1
git diff lab1-step1 lab1-step2 -- ../solution    # lab1_2
git diff lab1-step2 lab1-step3 -- ../solution    # lab1_3
```

和你写的不一样也没关系。能通过测试，你又能讲清楚为什么这样写，就是好答案。

---

## 附：文件说明

| 文件 | 作用 | 要不要读 |
|---|---|---|
| `sched.c` | 创建任务、调度、唤醒 | **要改的文件** |
| `os.h` | `struct task` 的定义 | 要读 |
| `timer.c` | 时钟中断，每 100 毫秒一次 | 要读 |
| `user.c` | A、B、C 三个任务 | 要读 |
| `trace.c` | 打印切换记录，`make run TRACE=n` 可以关闭 | 选读 |
| `trap.c`、`entry.S` | 进入内核，保存和恢复寄存器 | 选读；汇编细节可用 1.2 的 AI提问点 |
| `start.S`、`os.ld`、`mem.S` | 启动汇编、链接脚本、段地址符号，沿用 RVOS | 不用改；可用 1.1、1.2 的 AI提问点问 AI |
| `uart.c`、`plic.c`、`page.c` 等 | 串口、中断控制器、物理内存分配，沿用 RVOS | 暂时不用；CLINT 与 PLIC 问题见 1.5 的 AI提问点 |

任务只计数、不打印，是因为打印到一半可能被时钟中断打断，和切换记录混在一起。
