"""Passively sample one installed Prune process for up to eight awake hours.

No input hooks, screen capture, activity history, restarts or persistent tasks.
Uses Windows unbiased interrupt time so suspend/hibernate do not count.
"""
import argparse
import ctypes as C
from datetime import datetime
from pathlib import Path
import json
import time
import psutil

ROOT = Path(__file__).resolve().parents[1]
APP = (ROOT / "dist" / "Prune.exe").resolve()
clock = C.WinDLL("kernel32").QueryUnbiasedInterruptTime
clock.argtypes = [C.POINTER(C.c_ulonglong)]
clock.restype = C.c_int
objects = C.WinDLL("user32").GetGuiResources
objects.argtypes, objects.restype = [C.c_void_p, C.c_ulong], C.c_ulong
kernel = C.WinDLL("kernel32", use_last_error=True)
kernel.OpenProcess.argtypes = [C.c_ulong, C.c_int, C.c_ulong]
kernel.OpenProcess.restype = C.c_void_p
kernel.CloseHandle.argtypes = [C.c_void_p]


def seconds():
    t = C.c_ulonglong()
    if not clock(C.byref(t)):
        raise C.WinError()
    return t.value/1e7


def observe(pid, duration, period, out):
    proc = psutil.Process(pid)
    if Path(proc.exe()).resolve() != APP or '--verify' in proc.cmdline():
        raise ValueError("Expected the installed Prune process")
    handle = kernel.OpenProcess(0x400, False, pid)
    if not handle:
        raise C.WinError(C.get_last_error())
    start = seconds()
    previous = None
    rows = []
    status = '观察中'
    workers = psutil.cpu_count()
    out.parent.mkdir(exist_ok=True, parents=True)

    def write():
        doc = dict(status=status, started=stamp, requestedSeconds=duration,
                   awakeSeconds=round(seconds()-start, 2), processors=workers,
                   sampleSeconds=period, samples=rows)
        tmp = out.with_suffix('.part')
        tmp.write_text(json.dumps(doc, ensure_ascii=False, indent=1), encoding='utf-8')
        tmp.replace(out)

    stamp = datetime.now().astimezone().isoformat(timespec='seconds')
    try:
        while True:
            if not proc.is_running():
                status = '进程已退出，观察提前结束'
                break
            t = seconds()
            mem, cpu = proc.memory_info(), proc.cpu_times()
            total = cpu.user+cpu.system
            usage = 100*(total-previous[1])/max(.001, t-previous[0])/workers if previous else None
            rows.append(dict(seconds=round(t-start, 2), hostCpuPct=round(usage, 4) if usage is not None else None,
                             workingSetMiB=round(mem.rss/1048576, 3), privateMiB=round(mem.private/1048576, 3),
                             handles=proc.num_handles(), gdi=objects(handle, 0), user=objects(handle, 1)))
            previous = (t,total)
            if t-start >= duration:
                status = '已完成'
                break
            write()
            try:
                proc.wait(timeout=min(period, duration-t+start))
            except psutil.TimeoutExpired:
                continue
            status = '进程已退出，观察提前结束'
            break
    except psutil.Error:
        status = '进程已退出或无法取样'
    finally:
        kernel.CloseHandle(handle)
        write()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('pid', type=int)
    parser.add_argument('--seconds', type=int, default=28800)
    parser.add_argument('--period', type=int, default=60)
    parser.add_argument('--report', type=Path, default=ROOT/'verification'/'life'/'live'/'soak.json')
    args = parser.parse_args()
    if args.seconds < 1 or args.period < 1:
        parser.error("Specify positive durations")
    observe(args.pid, args.seconds, args.period, args.report)

