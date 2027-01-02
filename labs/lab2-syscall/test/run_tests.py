#!/usr/bin/env python3
"""Lab 2 自动测试：编译内核，在 QEMU 中运行，检查任务的输出和系统调用记录。

用法：run_tests.py <内核目录> [步骤号]
"""
import os
import re
import select
import subprocess
import sys
import time

TIMEOUT = 15            # 最多等多少秒。正常情况下，等到需要的记录就提前结束
QUIET_SECONDS = 3       # 没有记录可等时，固定运行多少秒
MAX_OUTPUT = 64 * 1024  # 正常输出只有几 KB，超过这个字节数就判定失败
QEMU = ["qemu-system-riscv32", "-nographic", "-smp", "1",
        "-machine", "virt", "-bios", "none", "-kernel"]

CALL_LINE = re.compile(r"\[syscall\] (\w+): (gethid|getpid|write|unknown)(.*) = (-?\d+)$")
RUN_LINE = re.compile(r"\[tick (\d+)\] (?:start +|switch .* -> )(\w+)\(\S+\)$")

NOSYS, FAULT = -1, -2


def writes(task):
    return rf"\[syscall\] {task}: write\("


class Log:
    """lines: 完整的输出行；calls: (任务, 调用名, 参数, 返回值)；runs: {tick: 任务}"""

    def __init__(self, text):
        self.text = text
        # 最后一行可能只输出了一半，丢弃
        self.lines = [line.strip() for line in text.split("\n")[:-1]]
        self.calls, self.runs = [], {}
        for line in self.lines:
            if m := CALL_LINE.match(line):
                self.calls.append((m[1], m[2], m[3].strip(), int(m[4])))
            elif m := RUN_LINE.match(line):
                self.runs[int(m[1])] = m[2]

    def results(self, task, name):
        return [ret for t, n, _, ret in self.calls if (t, n) == (task, name)]

    def expect_line(self, line, reason):
        check(line in self.lines, f"没有看到“{line}”：{reason}")


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def run_qemu(elf, wait):
    """运行内核并返回输出。出现以下任一情况就结束：
    wait 中的每种记录都够数了、内核 panic、输出过多、超时。
    """
    qemu = subprocess.Popen(QEMU + [elf], stdin=subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    out = b""
    deadline = time.monotonic() + (TIMEOUT if wait else QUIET_SECONDS)
    try:
        while (left := deadline - time.monotonic()) > 0:
            if not select.select([qemu.stdout], [], [], left)[0]:
                break
            data = os.read(qemu.stdout.fileno(), 4096)
            if not data:
                break
            out += data
            check(len(out) <= MAX_OUTPUT,
                  f"输出超过 {MAX_OUTPUT // 1024} KB，已停止。"
                  "可能是 write() 放过了太大的长度，或者同一个系统调用在不停重复")
            if re.search(rb"panic: .*\n", out):
                break
            if wait and all(len(re.findall(pattern.encode() + rb".*\n", out)) >= count
                            for pattern, count in wait.items()):
                break
    finally:
        qemu.kill()
        qemu.wait()
        qemu.stdout.close()
    return out.decode(errors="replace")


def boot(directory, case="demo", trace="y", wait=None):
    """wait：{记录的正则表达式: 次数}，都出现后结束运行；不写则固定运行一小段时间"""
    options = [f"CASE={case}", f"TRACE={trace}"]
    build = subprocess.run(["make", "-s", "-C", directory, "all", *options],
                           capture_output=True, text=True)
    check(build.returncode == 0, "编译失败：\n" + build.stderr)
    text = run_qemu(f"{directory}/out/{case}-trace-{trace}/os.elf", wait)
    check("Hello, RVOS!" in text, "内核没有启动：\n" + text[-600:])
    check("panic" not in text, f"内核 panic（CASE={case}）：\n" + text[-600:])
    return Log(text)


def test_dispatch(d):
    log = boot(d, wait={writes("C"): 2})
    for task, pid in (("A", 1), ("B", 2)):
        check(log.results(task, "getpid") == [pid],
              f"{task} 调用 getpid() 应返回 {pid}，实际为 {log.results(task, 'getpid')}")
        line = f"{task}: my pid is {pid}"
        log.expect_line(line, "write() 没有输出，或者 getpid() 的返回值没有交给任务")
        check(log.results(task, "write") == [len(line) + 1],
              f"{task} 调用 write() 应返回输出的字节数 {len(line) + 1}，"
              f"实际为 {log.results(task, 'write')}")
    check(log.results("C", "gethid") == [0],
          f"C 调用 gethid() 应返回 0，实际为 {log.results('C', 'gethid')}")
    log.expect_line("C: I am on hart 0", "gethid() 没有写入正确的 hart 编号")


def test_bad_number(d):
    log = boot(d, case="badnum", wait={writes("A"): 2, writes("B"): 1})
    log.expect_line("A: try some bad numbers", "请先完成第 1 步")
    calls = [(args, ret) for t, n, args, ret in log.calls if (t, n) == ("A", "unknown")]
    expected = [(str(num), NOSYS) for num in (99, -1, -2, 0, 4)]
    check(calls == expected, f"错误编号的记录应为 {expected}，实际为 {calls}")
    log.expect_line("A: I am still alive", "A 用错编号后应能继续运行")
    log.expect_line("B: hello", "A 用错编号不应影响 B")


def test_steal(d):
    log = boot(d, case="steal", wait={writes("A"): 2, writes("B"): 2})
    log.expect_line("B: hello", "请先完成第 1 步")
    check(log.results("A", "gethid") == [FAULT],
          f"A 让内核改写 B 的登记表，应返回 {FAULT}，实际为 {log.results('A', 'gethid')}")
    log.expect_line("A: done", "A 被拒绝后应能继续运行")
    log.expect_line("B: I am still alive", "B 的状态被 A 改掉了")


def test_bad_pointer(d):
    log = boot(d, case="badptr", wait={writes("A"): 10})
    log.expect_line("A: from rodata", "应允许输出只读数据区的字符串")
    log.expect_line("A: from my stack", "应允许输出自己栈上的字符串")
    hid = list(zip(["栈上的变量", "栈的最后 4 字节", "NULL", "只读数据", "全局变量", "B 的登记表",
                    "B 的栈", "自己的 sp 以下", "一半超出栈顶"],
                   [0, 0] + [FAULT] * 7))
    buf = list(zip(["只读数据", "自己的栈", "长度为 0", "NULL", "全局变量", "B 的登记表",
                    "一半超出栈顶", "长度太大", "地址加长度溢出", "最后的只读数据"],
                   [15, 17, 0] + [FAULT] * 6 + [20]))
    for name, expected in (("gethid", hid), ("write", buf)):
        results = log.results("A", name)
        for (what, want), got in zip(expected, results):
            check(got == want, f"{name}()，指针为【{what}】：应返回 {want}，实际为 {got}")
        check(len(results) == len(expected),
              f"{name}() 应有 {len(expected)} 条记录，实际有 {len(results)} 条")


def test_schedule(d):
    log = boot(d, trace="all", wait={r"\[tick 10\]": 1})
    names = [log.runs.get(tick) for tick in range(10)]
    check(names == ["A", "B"] * 5, f"tick 0~9 应为 A、B 交替，实际为 {names}")


def test_trace_off(d):
    text = boot(d, trace="n").text
    check("[syscall]" not in text and "[tick" not in text, "TRACE=n 时仍有记录")


TESTS = [
    (1, "系统调用返回正确结果", test_dispatch),
    (2, "错误的编号被拒绝", test_bad_number),
    (3, "不能借内核修改别的任务", test_steal),
    (3, "各种错误的指针被拒绝", test_bad_pointer),
    (0, "任务仍然轮流运行", test_schedule),
    (0, "TRACE=n 可以关闭记录", test_trace_off),
]


def main():
    if len(sys.argv) not in (2, 3) or sys.argv[2:] not in ([], ["1"], ["2"], ["3"]):
        sys.exit("用法：make test 或 make test STEP=1（可选 1、2、3）")
    directory = sys.argv[1]
    selected = [t for t in TESTS if not sys.argv[2:] or t[0] == int(sys.argv[2])]
    passed = 0
    for step, name, test in selected:
        label = f"第 {step} 步" if step else "框架"
        try:
            test(directory)
        except AssertionError as e:
            print(f"FAIL  [{label}] {name}\n      {e}")
        else:
            passed += 1
            print(f"PASS  [{label}] {name}")
    print(f"\n通过 {passed}/{len(selected)}")
    sys.exit(passed != len(selected))


if __name__ == "__main__":
    main()
