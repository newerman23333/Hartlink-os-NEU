#!/usr/bin/env python3
"""Lab 1 自动测试：编译内核，在 QEMU 中运行几秒，检查切换记录。

用法：run_tests.py <内核目录> [步骤号]
"""
import re
import subprocess
import sys

RUN_SECONDS = 4
QEMU = ["qemu-system-riscv32", "-nographic", "-smp", "1",
        "-machine", "virt", "-bios", "none", "-kernel"]

RUN_LINE = re.compile(r"\[tick (\d+)\] start +(\w+)\((\S+)\)$")
SWITCH_LINE = re.compile(r"\[tick (\d+)\] switch (\w+)\((\S+)\) -> (\w+)\((\S+)\)$")
WAKE_LINE = re.compile(r"\[tick (\d+)\] wake +(\w+)\((\S+)\)$")


class Log:
    """runs: (tick, 任务, 状态)；switches: (tick, 旧, 旧状态, 新, 新状态)"""

    def __init__(self, text):
        self.text = text
        self.runs, self.switches, self.wakes = [], [], []
        # 最后一行可能只输出了一半，丢弃
        for line in text.split("\n")[:-1]:
            line = line.strip()
            if m := RUN_LINE.match(line):
                self.runs.append((int(m[1]), m[2], m[3]))
            elif m := SWITCH_LINE.match(line):
                self.switches.append((int(m[1]), m[2], m[3], m[4], m[5]))
                self.runs.append((int(m[1]), m[4], m[5]))
            elif m := WAKE_LINE.match(line):
                self.wakes.append((int(m[1]), m[2], m[3]))

    def names(self, first, last):
        """每个 tick 运行的任务。没有切换记录的 tick 沿用上一个任务，到最后一次切换为止。"""
        at = {t: n for t, n, _ in self.runs}
        result, name = [], None
        for tick in range(max(at, default=-1) + 1):
            name = at.get(tick, name)
            if first <= tick <= last:
                result.append(name)
        return result


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def boot(directory, case="demo", trace="y"):
    options = [f"CASE={case}", f"TRACE={trace}"]
    build = subprocess.run(["make", "-s", "-C", directory, "all", *options],
                           capture_output=True, text=True)
    check(build.returncode == 0, "编译失败：\n" + build.stderr)
    elf = f"{directory}/out/{case}-trace-{trace}/os.elf"
    try:
        out = subprocess.run(QEMU + [elf], stdin=subprocess.DEVNULL,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             timeout=RUN_SECONDS).stdout
    except subprocess.TimeoutExpired as e:
        out = e.stdout or b""
    text = out.decode(errors="replace")
    check("Hello, RVOS!" in text, "内核没有启动：\n" + text)
    check("panic" not in text, "内核 panic：\n" + text)
    return Log(text)


def test_rotate(d):
    names = boot(d).names(0, 9)
    check(names == ["A", "B"] * 5, f"tick 0~9 应为 A、B 交替，到最后一次切换为止实际为 {names}")


def test_states(d):
    log = boot(d)
    check(any(n != "idle" for _, n, _ in log.runs), "没有任何任务运行过，请先完成第 1 步")
    for tick, name, state in log.runs:
        check(state == "RUNNING", f"tick {tick}：{name} 正在运行，状态却是 {state}")
    for tick, name, state, _, _ in log.switches:
        check(state == "READY", f"tick {tick}：{name} 已被换下，状态却是 {state}")


def test_delayed(d):
    log = boot(d)
    check(log.wakes == [(10, "C", "READY")],
          f"C 应在 tick 10 被唤醒一次且状态为 READY，实际唤醒记录为 {log.wakes}")
    check("C" not in log.names(0, 9), "C 在到时之前就运行了")
    names = log.names(10, 21)
    check(len(names) == 12, f"tick 10~21 的记录不完整：{names}")
    order = "".join(names)
    check(order in "ABC" * 6, f"C 加入后应按 A、B、C 轮流运行，实际为 {names}")


def test_idle(d):
    log = boot(d, case="idle")
    wakes = [(5, "A", "READY"), (10, "B", "READY"), (15, "C", "READY")]
    check(log.wakes == wakes, f"唤醒记录应为 {wakes}，实际为 {log.wakes}")
    check(log.names(0, 4) == ["idle"] * 5,
          f"tick 0~4 没有就绪任务，应运行 idle，实际为 {log.names(0, 4)}")
    check(log.names(5, 9) == ["A"] * 5,
          f"tick 5~9 只有 A 就绪，应一直运行 A，实际为 {log.names(5, 9)}")
    check("idle" not in log.names(5, 10**9), "有就绪任务时不应运行 idle")
    check(set(log.names(15, 24)) == {"A", "B", "C"}, "三个任务醒来后都应运行")


def test_trace_off(d):
    check("[tick" not in boot(d, trace="n").text, "TRACE=n 时仍有切换记录")


TESTS = [
    (1, "就绪任务轮流运行", test_rotate),
    (2, "任务状态与实际一致", test_states),
    (3, "延迟任务按时启动", test_delayed),
    (3, "没有就绪任务时运行 idle", test_idle),
    (0, "TRACE=n 可以关闭切换记录", test_trace_off),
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
