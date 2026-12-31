# Lab 1 任务管理：内核怎么知道谁能运行？

## 1. 先看现象

完成本实验后，运行内核会看到（省略了开头的内存信息）：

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
[tick 11] switch C(READY) -> A(RUNNING)
```

A、B 轮流运行。C 虽然一开始就创建好了，却到 tick 10 才加入。

**内核怎么知道 C 现在不能运行？又怎么知道 tick 10 时可以了？** 这就是本实验要回答的问题。

## 2. 实验内容

只需要修改一个文件：`starter/sched.c`。

| 步骤 | 你要完成的 | 完成后的变化 |
|---|---|---|
| 1 | `pick_next()`：选择下一个任务 | A、B 开始轮流运行 |
| 2 | `schedule()`：更新任务状态 | 记录中的 READY / RUNNING 变正确 |
| 3 | `wake_sleepers()`：唤醒到时的任务 | C 在 tick 10 加入 |

每完成一步都可以运行和测试，不必等三步都写完。

## 3. 原理

### 3.1 任务控制块（PCB）

RVOS 原来只为每个任务保存寄存器（`struct context`），所以只能按编号轮流运行，无法表达“这个任务现在不能运行”。

我们给每个任务加一张“登记表”，操作系统中称为**任务控制块（PCB）**，定义在 `os.h`：

```c
struct task {
	struct context ctx;     /* 寄存器，必须是第一个成员 */
	int pid;                /* 任务编号 */
	const char *name;       /* 任务名 */
	enum task_state state;  /* 任务状态 */
	uint32_t wakeup_tick;   /* 到这个 tick 时唤醒 */
	uint32_t run_ticks;     /* 累计运行时间，Lab 4 使用 */
};
```

### 3.2 任务状态

```
  创建 ──────────> READY <───────────> RUNNING
                     ^    被选中 / 时钟中断
                     │ 到时
  延迟创建 ──────> SLEEPING
```

| 状态 | 含义 |
|---|---|
| `UNUSED` | 这个位置没有任务 |
| `READY` | 可以运行，正在等 CPU |
| `RUNNING` | 正在使用 CPU。只有一个 CPU，所以同一时刻只有一个 |
| `SLEEPING` | 时间没到，不能运行 |

### 3.3 一次切换的过程

时钟每 100 毫秒产生一次中断，我们称为一个 tick：

```
任务 A 正在运行
   │ 时钟中断
   v
trap_vector      (entry.S)  保存 A 的寄存器
   v
trap_handler()   (trap.c)   判断是时钟中断
   v
timer_handler()  (timer.c)  tick 加 1
   ├─> wake_sleepers()      唤醒到时的任务        <- 第 3 步
   v
schedule()       (sched.c)  A 改为 READY          <- 第 2 步
   ├─> pick_next()          选出 B                <- 第 1 步
   │                        B 改为 RUNNING        <- 第 2 步
   v
switch_to()      (entry.S)  恢复 B 的寄存器，开始运行 B
```

如果没有任务可以运行，内核就运行**空闲任务** `idle`，它只是一个空循环。

## 4. 开始之前

### 4.1 建立自己的分支

分支相当于你自己的一份副本，随便改也不影响原来的代码。在仓库根目录执行：

```bash
git switch -c my-lab1
git status
```

`git status` 第一行应显示你在 `my-lab1` 分支上。

### 4.2 运行一次框架

```bash
cd labs/lab1-task/starter
make run
```

> **怎样退出？** 内核会一直运行，不会自己结束。
>
> 1. 按住 `Ctrl` 再按 `A`，然后**两个键都松开**。
> 2. 再单独按一下 `X`。
>
> 看到 `QEMU: Terminated` 就退出了。按 `Ctrl-C` 没有用，它会被传给内核。

现在输出停在这一行，**这不是卡死**：

```
[tick 0] start  idle(READY)
```

因为 `pick_next()` 还没有写，总是返回 `NULL`，内核只好一直运行 `idle`。只有换了任务才会输出新的一行，所以后面没有内容。

编译时的这两条警告可以忽略：

- `unused variable 'prev'`：完成第 2 步之前可能出现。
- `LOAD segment with RWX permissions`：来自 RVOS 原有的链接方式，不影响运行。

### 4.3 阅读代码

按这个顺序读，约 200 行：

1. `os.h` 中的 `struct task`
2. `user.c`：创建了哪些任务
3. `timer.c` 中的 `timer_handler()`
4. `sched.c`：全部

## 5. 分步实现

### 第 1 步：选择下一个任务

找到 `TODO 1`。从 `last` 的**下一个**位置开始，绕数组一圈，返回第一个 `READY` 的任务。

<details>
<summary>提示</summary>

- 下标走到末尾要回到开头，用取余：`(last + i) % MAX_TASKS`。
- `i` 从 1 开始，到 `MAX_TASKS` 为止（包含）。最后一次检查的正好是 `last` 自己。

</details>

测试这一步：

```bash
make test STEP=1
```

通过后运行 `make run`，会看到 A、B 轮流运行，但状态不对：

```
[tick 1] switch A(READY) -> B(READY)
```

B 明明在运行，却显示 READY。这正是下一步要解决的。

**保存这一步**。先看看改了什么，再提交：

```bash
git diff                       # 按 q 退出
git add sched.c
git commit -m "lab1: 选择下一个就绪任务"
```

### 第 2 步：更新任务状态

`TODO 2a`：换下旧任务时，把它从 `RUNNING` 改回 `READY`。
`TODO 2b`：选好新任务后，把它改为 `RUNNING`。

<details>
<summary>提示</summary>

- 第一次调度时还没有旧任务，`prev` 是 `NULL`，要先判断。
- 为什么 2a 必须在 `pick_next()` 之前？想一想只有一个任务时会怎样。

</details>

```bash
make test STEP=2
git diff
git add sched.c
git commit -m "lab1: 切换时更新任务状态"
```

### 第 3 步：唤醒到时的任务

找到 `TODO 3`。检查每个任务：如果它在睡眠，并且已经到时，就改为 `READY`，然后调用 `trace_wake(t)`。

<details>
<summary>提示</summary>

- 两个条件缺一不可：`state` 是 `SLEEPING`，并且 `now >= wakeup_tick`。
- 先改状态，再调用 `trace_wake(t)`，记录中才会显示 `READY`。

</details>

```bash
make test STEP=3
git diff
git add sched.c
git commit -m "lab1: 唤醒到时的任务"
```

## 6. 验证

### 6.1 全部测试

```bash
make test
```

```
PASS  [第 1 步] 就绪任务轮流运行
PASS  [第 2 步] 任务状态与实际一致
PASS  [第 3 步] 延迟任务按时启动
PASS  [第 3 步] 没有就绪任务时运行 idle
PASS  [框架] TRACE=n 可以关闭切换记录

通过 5/5
```

每项测试要让内核运行 4 秒，全部测完约需 20 秒。

### 6.2 观察空闲任务

```bash
make run CASE=idle
```

这次三个任务都延迟启动，所以开始时只有 `idle` 在运行：

```
[tick 0] start  idle(RUNNING)
[tick 5] wake   A(READY)
[tick 5] switch idle(READY) -> A(RUNNING)
[tick 10] wake   B(READY)
[tick 10] switch A(READY) -> B(RUNNING)
```

tick 1～4 和 6～9 没有输出，因为没有别的任务可换，继续运行原来的任务。

### 6.3 与参考实现对照

自己完成后，再看参考实现某一步改了什么：

```bash
git diff lab1-step1 lab1-step2 -- ../solution
```

| 标签 | 参考实现的状态 |
|---|---|
| `lab1-start` | 三处都没填 |
| `lab1-step1` | 完成第 1 步 |
| `lab1-step2` | 完成第 2 步 |
| `lab1-step3` | 完成第 3 步 |

## 7. 常见错误

第一条是试做时真实遇到的，其余现象是在参考实现上故意改错后实际运行得到的。

**终端里打不了字**

`make run` 还在运行，键盘输入都交给了 QEMU。按 4.2 节的方法退出。还是不行，就另开一个终端执行：

```bash
pkill -f qemu-system-riscv32
```

**A、B 各运行一次后，就只剩 idle**

```
[tick 1] switch A(RUNNING) -> B(RUNNING)
[tick 2] switch B(RUNNING) -> idle(RUNNING)
```

之后 A、B 再也不会运行。漏了 2a。旧任务一直是 `RUNNING`，`pick_next()` 只找 `READY`，就再也选不到它们。

**一直运行 A，从不切换**

```
[tick 0] start  A(RUNNING)
```

之后一直没有切换。查找从 `last` 自己开始了，每次最先找到的都是它。应从 `last` 的下一个开始。

**只有一个任务时，运行一次就变成 idle**（`CASE=idle` 时出现）

```
[tick 5] switch idle(READY) -> A(RUNNING)
[tick 6] switch A(READY) -> idle(RUNNING)
```

循环写成了 `i < MAX_TASKS`，少检查了 `last` 自己。

**创建任务后没有任何输出，连 `start` 都没有**

没有判断 `prev != NULL`。第一次调度时访问了空指针，而此时还没有任务可以保存现场，内核无法正常报错，看起来就像卡住了。

**`Sync exceptions! Code = 5`，然后 panic**

```
[tick 1] wake   A(READY)
[tick 1] wake   B(READY)
Sync exceptions! Code = 5, epc = 0x80002798
```

唤醒时没有检查 `SLEEPING`，把 `UNUSED` 的空位也当成了任务，打印它的名字时访问了空指针。

**改乱了，想重来**

```bash
git restore sched.c
```

文件会回到上一次提交的样子。**注意：没提交的修改会丢失，无法找回。**

## 8. 思考与挑战

思考题：

1. 为什么 `idle` 不放进 `tasks[]`？放进去会怎样？
2. 为什么 `struct context` 必须是 `struct task` 的第一个成员？（看 `entry.S` 中 `mscratch` 的用法）
3. C 在 tick 10 醒来，一定会在 tick 10 运行吗？如果有 5 个就绪任务呢？

挑战任务：

1. 在 `user.c` 中增加任务 D，延迟 20 个 tick 启动。先预测切换顺序，再运行验证。
2. 让每个任务连续运行 2 个 tick 再切换。（Lab 4 会用到）

## 附：文件说明

| 文件 | 作用 |
|---|---|
| `sched.c` | 任务创建、调度、唤醒，**本实验修改它** |
| `os.h` | `struct task` 和各模块接口 |
| `timer.c` | 时钟中断，每 100 毫秒一次 |
| `trace.c` | 输出切换记录，`make run TRACE=n` 可以整体去掉 |
| `user.c` | 演示任务 |
| `trap.c` `entry.S` | 中断入口，保存和恢复寄存器 |
| 其他 | 启动、串口、PLIC、页分配，沿用 RVOS |

演示任务只做计算、不打印。因为打印到一半可能被时钟中断打断，和切换记录混在一起。
