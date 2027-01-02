# 来源与修改说明

## 上游项目

- RVOS：https://gitee.com/unicornx/riscv-operating-system-mooc
- 版权：Copyright (c) 2021, plctlab，BSD 2-Clause 许可证，全文见 [LICENSE](LICENSE)
- 起点：标签 `base-rvos`，保留了原有 git 历史

原课程的课件、手册、习题和其余代码已从当前目录移除，可以从 `base-rvos` 标签查看。

## Lab 1

以 RVOS 的 `code/os/11-syscall` 为起点。`starter/` 与 `solution/` 只有 `sched.c` 不同。

| 文件 | 情况 | 说明 |
|---|---|---|
| `start.S` `entry.S` `mem.S` `os.ld` | 原样沿用 | |
| `uart.c` `printf.c` `page.c` `plic.c` | 原样沿用 | |
| `platform.h` `riscv.h` `types.h` | 原样沿用 | |
| `gdbinit` | 原样沿用 | 来自 `code/os/` |
| `kernel.c` | 修改 | 去掉一行重复声明 |
| `os.h` | 修改 | 加入 `struct task` 和相关接口，去掉锁和软件定时器 |
| `sched.c` | 修改 | 加入任务状态、空闲任务和唤醒 |
| `timer.c` | 修改 | tick 改为 100 毫秒，去掉软件定时器 |
| `trap.c` | 修改 | 去掉系统调用、软件中断和每次中断的打印 |
| `user.c` | 修改 | 换成新的演示任务 |
| `Makefile` `common.mk` | 修改 | 加入测试、`TRACE`、`CASE` 选项 |
| `trace.c` | 新增 | 切换记录 |
| `test/run_tests.py` `README.md` | 新增 | 自动测试和指导书，指导书中含“AI提问点” |
| `CLAUDE.md` | 新增 | AI 答疑助教的规则和本实验的环境事实，只答疑、不评价 |
| `.claude/settings.json` | 新增 | 限制 AI 助教修改 `sched.c`、读取 `solution/` 和丢弃学生的修改 |

## Lab 2

以本仓库的 `labs/lab1-task/solution` 为起点。`starter/` 与 `solution/` 只有 `syscall.c` 不同。下表只列出与 Lab 1 不同的文件，其余原样复制。

| 文件 | 情况 | 说明 |
|---|---|---|
| `syscall.c` `syscall.h` | 重写 | 源自 RVOS `code/os/11-syscall`，沿用 `gethid` 和它的编号；改为函数表，增加 `getpid`、`write` 和参数检查 |
| `usys.S` `user_api.h` | 修改 | 源自 RVOS `code/os/11-syscall`，增加 `getpid`、`write`、`syscall` |
| `trap.c` | 修改 | 恢复 RVOS 对 U 态 `ecall` 的处理，去掉其中的打印 |
| `os.h` `sched.c` | 修改 | 增加 `stack_top`、`task_current()`、`task_by_pid()` |
| `trace.c` | 修改 | 增加系统调用记录 |
| `user.c` | 修改 | 换成四组演示任务 |
| `Makefile` `common.mk` | 修改 | 加入新文件，`TRACE`、`CASE` 换成本实验的选项 |
| `test/run_tests.py` | 修改 | 换成本实验的 6 项测试 |
| `README.md` | 新增 | 指导书，含“AI提问点” |
| `CLAUDE.md` `.claude/settings.json` | 新增 | AI 答疑助教的规则、环境事实和限制 |

## 查看修改

查看全部修改（第一个提交是原样复制）：

```bash
git log --oneline base-rvos..main
```

## 参考资料

- 指导书“给定应用、实验内容、实验指导、运行结果”的组织方式参考了华中科技大学 [pke-doc](https://gitee.com/hustos/pke-doc)，没有复制其文字和图片。
- 指导书的讲解方式遵循队员编写的教学要求（`skill.md`，未放入本仓库）。

## AI 辅助说明

Lab 1 的代码、测试和文档初稿由 AI 辅助编写，设计由队员确认。队员的审查、修改和试做情况：**待补充**。

Lab 2 的代码、测试和文档初稿由 AI 辅助编写，设计由队员确认。队员的审查、修改和试做情况：**待补充**。
