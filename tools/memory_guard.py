"""受控运行：逐个执行命令，实时监控自己启动的进程树内存和系统剩余内存，越线立即停掉自己的进程（不碰别人的进程）"""

import os
import signal
import subprocess
import time

logPrefix = "[内存护栏]"
TREE_GB, FREE_PCT = 20.0, 35  # 单个任务进程树上限（GB）；系统可用内存低于该百分比时停


def free_pct():
    return int(subprocess.run(["sysctl", "-n", "kern.memorystatus_level"], capture_output=True, text=True).stdout or 0)


def tree_gb(pid):  # 进程组内全部进程的常驻内存
    r = subprocess.run(["ps", "-axo", "pgid=,rss="], capture_output=True, text=True).stdout
    return sum(int(b) for a, b in (l.split() for l in r.splitlines()) if int(a) == pid) / 2**20


def run(cmd, name="", **kw):  # 返回 (返回码, 峰值 GB, 秒)
    while free_pct() < FREE_PCT + 10:
        print(logPrefix, name, f"系统可用内存 {free_pct()}%，先等一等", flush=True)
        time.sleep(5)
    t0 = time.time()
    p = subprocess.Popen(["nice", "-n", "10", *cmd], start_new_session=True, **kw)
    peak = 0
    while p.poll() is None:
        g = tree_gb(p.pid)
        peak = max(peak, g)
        if g > TREE_GB or free_pct() < FREE_PCT:
            os.killpg(p.pid, signal.SIGTERM)
            p.wait()
            raise SystemExit(f"{logPrefix} {name} 越线停止：任务 {g:.1f} GB，系统可用 {free_pct()}%")
        time.sleep(0.5)
    return p.returncode, peak, time.time() - t0
