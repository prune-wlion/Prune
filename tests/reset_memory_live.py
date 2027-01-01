r"""From the project root after .\build.ps1 -Tests -Output build/Prune.exe.

Run python -B tests/reset_memory_live.py. Uses only the isolated --verify
instance and generated world records.
"""
import os
from pathlib import Path
import secrets
import subprocess
import time

import windows_test as win


def run(reset):
    slot = str(100000 + secrets.randbelow(8000000))
    directory = Path(os.environ["LOCALAPPDATA"]) / "Prune" / ("verify-world-" + slot)
    directory.mkdir(exist_ok=False)
    os.environ["PRUNE_WORLD_TEST_SLOT"] = slot

    def probe(mode):
        output = subprocess.check_output(
            ["build/reset_memory_probe.exe", str(directory), mode], timeout=8
        ).decode().strip()
        print(mode, output, flush=True)
        return output

    print("reset=" + str(reset))
    try:
        assert "memories=2" in probe("create")
        pet = win.Pet()
        try:
            pet.ready()
            assert pet.m(160) == 1
            original = (directory / "world.bin").stat().st_mtime_ns
            if reset:
                pet.cmd(win.RESET)
            assert pet.m(181)
            time.sleep(.33)
        finally:
            pet.close(reset=False)
        assert (directory / "world.bin").stat().st_mtime_ns > original
        after = probe("after")
        assert "lamp=0.74" in after and "memories=2" in after
        bond = after.partition("bond=")[2].split()[0].split(",")
        assert len(bond) == 3
        assert all(abs(float(a) - b) < .01 for a, b in zip(bond, [.92, .87, .76]))
    finally:
        for name in ["world.bin", "world.prev"]:
            (directory / name).unlink(missing_ok=True)
        directory.rmdir()


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run without -O to enable test assertions.")
    os.environ.update(PRUNE_OFFSCREEN="1", PRUNE_TEST_BUILD="1")
    run(False)
    run(True)
    print("PASS reset retains shared experiences, bonds and lamp preference")
