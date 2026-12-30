"""Observer tests. No user input or desktop recording. --engine uses --life-lab.
--live reads an existing --verify window. --capture writes an engine-only still.
"""
import argparse
from contextlib import closing
import ctypes as C
from ctypes import wintypes as W
import json
from pathlib import Path
import struct
import sys
import tempfile
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tools"))
import life_panel as lp


class Stub:
    """Test only, never used to generate any delivery screenshot."""
    def request(self, command):
        lp.validate(command)
        if command.startswith("reset"):
            self.t = 0
            self.seed = int(command.split()[1])
            self.a = [dict(name=x, needs=[.85, .76, .53, .71, .63, .37], traits=[.32, .81, .42, .63, .54],
                           action="歪头观察", goal="停下来听听同伴的请求", stage="准备",
                           reason="刚刚见过，仍想多待一会儿", intent="安静陪伴",
                           scores=[["散步", .522], ["安慰同伴", .795], ["借用绿球", .724], ["邀请", .364]],
                           memory=[[1.1, "安慰同伴", "zy → Prune", .2, "收到回应", .88]]) for x in lp.NAMES]
        if command.startswith("tick"):
            self.t += float(command.split()[1])
        if command.startswith("set"):
            _, actor, i, v = command.split()
            self.a[int(actor)]["needs"][int(i)] = float(v)
        return dict(actors=self.a, time=self.t, seed=self.seed, focus=False, hour=12,
                    message="谢谢你", bond=[.71, .83, .56, .04], item="风筝", owner="zy", lock="两只",
                    interrupt="无", trace=["0.2    Prune    舒展", "2.4    zy    传递道具"])

    def close(self):
        pass


def checks():
    for command in ("tick 1", "reset 42", "set 1 0 0.72", "tick 60", "event unFocus 0"):
        lp.validate(command)
    for command in ("live", "tick 120", "tick inf", "set 1 8 100", "set 0 1 NaN",
                    "event launch 0", "reset 0", "tick 1\n", "tick 0x1", "set 2 0 1"):
        try:
            lp.validate(command)
        except ValueError:
            continue
        raise AssertionError(command)

    # Only an even, stable generation is readable. Reject stale or oversized states.
    frame = Stub().request("reset 1")
    page = C.create_string_buffer(65536)
    payload = json.dumps(frame, ensure_ascii=False).encode("utf-8")
    addr = C.addressof(page)
    page[8:8+len(payload)] = payload
    for gen in [0, 1, 2, 3]:
        page[:8] = struct.pack("<II", gen, len(payload))
        assert lp.snapshot(addr, 0) == ((2, frame) if gen == 2 else (0, None))
        assert lp.snapshot(addr, gen) == (gen, None)
    page[:8] = struct.pack("<II", 8, 65535)
    try:
        lp.snapshot(addr, 4)
    except ValueError:
        pass
    else:
        raise AssertionError("Invalid shared-page size accepted")
    hist = lp.History()
    for items in (["a", "b"], ["a", "b"], ["b", "c"], ["c", "c", "d"]):
        hist.update(items)
    assert list(hist.rows) == list("abccd")
    # Exercise the same UTF-8 pipe, framing and clean EOF as the headless binary.
    child = ("import sys; data=" + repr(payload) +
             "\nfor command in sys.stdin.buffer:\n sys.stdout.buffer.write(data+b'\\n'); sys.stdout.buffer.flush()")
    with closing(lp.Lab([sys.executable, "-B", "-c", child])) as pipe:
        assert pipe.request("reset 1") == frame
        assert pipe.request("tick 0.25") == frame
    assert pipe.proc.returncode == 0
    print("PASS observer command validation, stable shared-page reads, trace overlap, UTF-8 IPC and EOF")


def replay(factory):
    with closing(factory()) as proc, tempfile.TemporaryDirectory() as tmp:
        run = lp.Session(proc)
        run.perform("reset 354")
        for i in range(2):
            for j in range(6):
                value = .12+.06*i+.09*j
                state = run.perform(f"set {i} {j} {value:.2f}")
                assert abs(state["actors"][i]["needs"][j]-value)<.001
        for i, command in enumerate(lp.EVENTS):
            run.perform(f"event {command} {i%2}")
            run.perform("tick 1.5")
        run.perform("tick 60")
        path = Path(tmp)/"session.json"
        run.save(path)
        expected_commands = list(run.commands)
        hist = list(run.history.rows)
        run.perform("reset 17")
        run.load(path)
        assert len(run.commands) == 1
        run.advance(1)
        assert len(run.commands) == 2
        while run.replay:
            run.advance(7)
        assert run.verified and expected_commands == run.commands and list(run.history.rows) == hist
        run.load(path)
        run.advance(9)
        run.stop_replay()
        run.perform("event startle 0")
        assert len(run.commands) == 11
        prev = list(run.commands)
        doc = json.loads(path.read_text(encoding="utf-8"))
        doc["commands"].append("event invalid 1")
        path.write_text(json.dumps(doc), encoding="utf-8")
        try:
            run.load(path)
        except ValueError:
            pass
        else:
            raise AssertionError("Malformed experiment unexpectedly loaded")
        assert prev == run.commands
        print(f"PASS reset, 12 needs, {len(lp.EVENTS)} events, replay from seed, state equality, branching and invalid import")


def frame_image(canvas):
    # Read only the Tk canvas surface of this process's cloaked window.
    import menu_test as ui
    w, h = canvas.winfo_width(), canvas.winfo_height()
    handle = canvas.winfo_id()
    pid = W.DWORD()
    assert lp.owner(handle, C.byref(pid)) and pid.value == lp.os.getpid()
    header = ui.BitmapInfoHeader(C.sizeof(ui.BitmapInfoHeader), w, -h, 1, 32)
    dc, data = ui.create_dc(None), C.c_void_p()
    bitmap = ui.create_dib(dc, C.byref(header), 0, C.byref(data), None, 0)
    assert bitmap and data.value
    old = ui.select(dc, bitmap)
    try:
        get_dc = lp.native(lp.user, "GetDC", W.HDC, W.HWND)
        release = lp.native(lp.user, "ReleaseDC", C.c_int, W.HWND, W.HDC)
        blit = ui.gdi("BitBlt", W.BOOL, W.HDC, C.c_int, C.c_int, C.c_int, C.c_int, W.HDC,
                      C.c_int, C.c_int, W.DWORD)
        source = get_dc(handle)
        assert source
        try:
            assert blit(dc, 0, 0, w, h, source, 0, 0, 0x00CC0020) and ui.flush()
            image = ui.Image.frombytes("RGB", (w, h), C.string_at(data, w*h*4), "raw", "BGRX")
        finally:
            release(handle, source)
    finally:
        ui.select(dc, old)
        ui.delete_object(bitmap)
        ui.delete_dc(dc)
    return image


def gui(factory, capture=False):
    lp.user.SetProcessDpiAwarenessContext(C.c_void_p(-4))
    root = lp.tk.Tk()
    root.withdraw()
    panel = lp.Panel(root, seed=42, lab_factory=factory)
    try:
        assert panel.frame and panel.running, panel.d.old.get("notice")
        panel.pause()
        panel.actor.current(1)
        panel.need.current(2)
        panel.apply()
        assert abs(panel.frame["actors"][1]["needs"][2]-.75)<.001
        panel.step()
        assert 0 < panel.frame["time"] < 1 and not panel.running
        panel.rate.current(2)
        for _ in range(8):
            panel.tick()
        panel.rate.current(0)
        panel.emit()
        for _ in range(6):
            panel.step()
        for tab in (1, 2, 3, 0):
            panel.select(tab)
            assert panel.log_cache
        print("PASS Tk seed, role, parameter change, step, speed, event, trace and both memory panes")
        if capture:
            assert factory is lp.Lab
            # Wait for both to have made decisions. Let the simulation
            # produce the exchange instead of supplying action IDs.
            panel.rate.current(2)
            for _ in range(60):
                panel.tick()
                if all(a["scores"] for a in panel.frame["actors"]) and any(
                        s in panel.frame["lock"] for s in ("婉拒", "一起做", "修复", "回应")):
                    break
            panel.rate.current(0)
            # Hide only this test window from desktop composition.
            root.update_idletasks()
            parent = lp.native(lp.user, "GetParent", W.HWND, W.HWND)(root.winfo_id())
            cloak = lp.native(C.WinDLL("dwmapi"), "DwmSetWindowAttribute", C.c_long, W.HWND, W.DWORD,
                              C.c_void_p, W.DWORD)
            yes = W.BOOL(True)
            assert cloak(parent, 13, C.byref(yes), C.sizeof(yes)) == 0
            root.deiconify()
            root.update()
            image = frame_image(panel.d)
            assert image.getpixel((5, 5)) == (49, 38, 56)
            out = lp.HOME / "verification" / "life" / "panel.png"
            out.parent.mkdir(exist_ok=True, parents=True)
            image.save(out)
            print("PASS panel screenshot from live --life-lab process", image.size)
    finally:
        panel.close()


def attach():
    with closing(lp.Live()) as live:
        records = []
        end = time.monotonic()+4
        while time.monotonic()<end and len(records)<2:
            frame = live.read()
            if frame:
                records.append(frame)
            time.sleep(.04)
        assert len(records) == 2 and records[1]["time"] >= records[0]["time"]
        print("PASS verified read-only shared memory and two distinct frames")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--engine", action="store_true", help="Use real --life-lab subprocess")
    parser.add_argument("--live", action="store_true", help="Check an already-running --verify process")
    parser.add_argument("--capture", action="store_true", help="Save a panel screenshot, implies --engine")
    args = parser.parse_args()
    checks()
    factory = lp.Lab if args.engine or args.capture else Stub
    replay(factory)
    gui(factory, args.capture)
    if args.live:
        attach()


if __name__ == "__main__":
    main()

