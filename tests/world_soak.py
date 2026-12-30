"""Observe one installed Prune 2.0 build for 24 awake hours on Windows.

Use only process resource counters. This observer never starts, restarts or
controls the app, installs hooks, reads its save, or creates a persistent task.
"""
import argparse
import ctypes as C
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import os
import shutil

import psutil

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "dist" / "Prune.exe"
REPORT = ROOT / "verification" / "life" / "live" / "soak-2.0.json"
DURATION, PERIOD = 24 * 60 * 60, 60

kernel = C.WinDLL("kernel32", use_last_error=True)
kernel.QueryUnbiasedInterruptTime.argtypes = [C.POINTER(C.c_ulonglong)]
kernel.QueryUnbiasedInterruptTime.restype = C.c_int
kernel.OpenProcess.argtypes = [C.c_ulong, C.c_int, C.c_ulong]
kernel.OpenProcess.restype = C.c_void_p
kernel.CloseHandle.argtypes = [C.c_void_p]
resources = C.WinDLL("user32", use_last_error=True).GetGuiResources
resources.argtypes = [C.c_void_p, C.c_ulong]
resources.restype = C.c_ulong


def awake():
    """Sleep and hibernation are excluded by the system clock."""
    ticks = C.c_ulonglong()
    if not kernel.QueryUnbiasedInterruptTime(C.byref(ticks)):
        raise C.WinError(C.get_last_error())
    return ticks.value / 10_000_000


def stamp():
    return datetime.now().astimezone().isoformat(timespec="seconds")


def observe(pid, expected):
    proc = psutil.Process(pid)
    if Path(proc.exe()).resolve() != APP.resolve(strict=True) or proc.cmdline()[1:] not in ([], ["--startup"]):
        raise ValueError("Only dist/Prune.exe in normal or startup mode can be monitored")
    actual = hashlib.sha256(APP.read_bytes()).hexdigest()
    if actual != expected.lower() or not proc.is_running():
        raise ValueError("PID or build hash does not match the installed running application")

    REPORT.parent.mkdir(exist_ok=True, parents=True)
    if REPORT.exists():
        old = json.loads(REPORT.read_text(encoding="utf-8"))
        observer = old.get("observer")
        if observer and psutil.pid_exists(observer):
            other = psutil.Process(observer)
            if other.create_time() == old.get("observerStarted"):
                raise RuntimeError("A previous observer is still running")
        # Preserve the prior report before publishing samples for another run.
        archive = REPORT.with_name(f"soak-2.0-{datetime.now():%Y%m%d-%H%M%S}-{os.getpid()}.json")
        with REPORT.open("rb") as source, archive.open("xb") as dest:
            shutil.copyfileobj(source, dest)

    handle = kernel.OpenProcess(0x400, False, pid)  # PROCESS_QUERY_INFORMATION only
    if not handle:
        raise C.WinError(C.get_last_error())
    own = psutil.Process()
    samples = []
    status = "观察中"
    start, started = awake(), stamp()
    cpu_count = psutil.cpu_count() or 1
    tmp = REPORT.with_suffix(f".{own.pid}.part")

    def publish():
        elapsed = samples[-1]["seconds"] if samples else 0
        record = dict(status=status, pid=pid, sha256=actual, started=started, updated=stamp(),
                      observer=own.pid, observerStarted=own.create_time(), requestedSeconds=DURATION,
                      awakeSeconds=elapsed, processors=cpu_count, sampleSeconds=PERIOD, samples=samples)
        if samples:
            record["delta"] = {k: round(samples[-1][k] - samples[0][k], 3) for k in
                               ("privateMiB", "workingSetMiB", "handles", "user", "gdi", "threads")}
        tmp.write_text(json.dumps(record, ensure_ascii=False, indent=1), encoding="utf-8")
        tmp.replace(REPORT)

    previous = None
    try:
        while True:
            if not proc.is_running():
                status = "目标进程结束，未完成 24 小时"
                break
            t = awake()
            mem, cpu = proc.memory_info(), proc.cpu_times()
            total = cpu.user + cpu.system
            load = None if previous is None else 100 * (total - previous[1]) / max(.001, t - previous[0]) / cpu_count
            samples.append(dict(seconds=round(t - start, 3),
                                hostCpuPct=None if load is None else round(load, 4),
                                workingSetMiB=round(mem.rss / 1048576, 3),
                                privateMiB=round(mem.private / 1048576, 3),
                                handles=proc.num_handles(), threads=proc.num_threads(),
                                gdi=resources(handle, 0), user=resources(handle, 1)))
            previous = t, total
            if t - start >= DURATION:
                status = "已完成 24 小时实机资源观察"
                break
            publish()
            try:
                proc.wait(timeout=min(PERIOD, DURATION - (t - start)))
            except psutil.TimeoutExpired:
                continue
            status = "目标进程结束，未完成 24 小时"
            break
    except (psutil.Error, OSError):
        status = "采样中断，未完成 24 小时"
    finally:
        kernel.CloseHandle(handle)
        publish()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pid", type=int)
    parser.add_argument("--sha256", required=True, help="expected SHA-256 of installed dist/Prune.exe")
    args = parser.parse_args()
    if args.pid < 1 or not re.fullmatch("[0-9A-Fa-f]{64}", args.sha256):
        parser.error("Specify a positive PID and a 64-digit hexadecimal build hash")
    observe(args.pid, args.sha256)

