# Hartlink OS：面向新手的操作系统渐进式实验

基于 RVOS 的教学小内核，主题是**进程调度**和**系统调用**。

- 每个实验都是一个完整的小内核，可以单独使用。
- 每个实验分成几小步，每一步都能运行、能测试。
- 每一步对应一次 git 提交，可以查看这一步改了什么。

## 实验目录

| 实验 | 核心问题 | 状态 |
|---|---|---|
| [Lab 1 任务管理](labs/lab1-task/README.md) | 内核怎么知道谁能运行？ | 已完成 |
| [Lab 2 系统调用](labs/lab2-syscall/README.md) | 用户怎样安全地请求内核？ | 已完成 |
| Lab 3 阻塞与唤醒 | 系统调用怎样引起调度？ | 计划中 |
| Lab 4 调度算法 | 先运行谁才合理？ | 计划中 |

每个实验目录中：`starter/` 是学生框架，`solution/` 是参考实现，`test/` 是自动测试。

## 环境

在 Ubuntu 24.04 上验证：

```bash
sudo apt update
sudo apt install git make python3 gcc-riscv64-unknown-elf gdb-multiarch qemu-system-misc
```

## 快速开始

```bash
cd labs/lab1-task/starter
make run            # 运行，按 Ctrl-A 再按 X 退出
make test           # 测试
make debug          # 用 GDB 调试
make clean          # 清理编译结果
```

然后按 [Lab 1 指导书](labs/lab1-task/README.md) 一步步完成。Lab 2 的命令相同，目录换成 `labs/lab2-syscall/starter`。

## 来源与许可证

本项目基于 [RVOS](https://gitee.com/unicornx/riscv-operating-system-mooc)，采用 [BSD 2-Clause 许可证](LICENSE)。各文件的来源和修改情况见 [NOTICE.md](NOTICE.md)。
