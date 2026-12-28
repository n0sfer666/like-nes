"""Edit .tune files under a running probe and check when each edit is taken."""

from pathlib import Path
import queue
import shutil
import subprocess
import tempfile
import threading
import time


TICKS = "420"
BAKED = "kick_raw=262144 width_raw=10485760"
EDITED_KICK = "kick_raw=458752"
EDITED = EDITED_KICK + " width_raw=10485760"
REPLACE_SECONDS = 2


def replace(path, text):
    temp = path.with_suffix(".tmp")
    temp.write_text(text, encoding="utf-8")
    until = time.monotonic() + REPLACE_SECONDS
    while True:
        try:
            temp.replace(path)
            return
        except PermissionError:
            if time.monotonic() >= until:
                raise
            time.sleep(0.01)


def edit(text, old, new):
    if text.count(old) != 1:
        raise RuntimeError(f"expected one {old!r} in\n{text}")
    return text.replace(old, new)


class Live:
    def __init__(self, probe, folder):
        self.process = subprocess.Popen(
            [str(probe), TICKS, str(folder)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, encoding="utf-8", errors="replace",
        )
        self.lines = queue.Queue()
        self.seen = []
        self.reader = threading.Thread(target=self.read, daemon=True)
        self.reader.start()

    def read(self):
        for line in self.process.stdout:
            self.lines.put(line.strip())
        self.lines.put(None)

    def wait_for(self, expected, timeout=10):
        until = time.monotonic() + timeout
        while True:
            try:
                line = self.lines.get(timeout=max(0, until - time.monotonic()))
            except queue.Empty:
                line = None
            if line is None:
                raise RuntimeError(f"missing {expected!r} after\n" + "\n".join(self.seen))
            self.seen.append(line)
            if expected in line:
                return line

    def rejected_after(self, tick, expected):
        while True:
            line = self.wait_for("probe tune ")
            applied = " applied " in line
            if BAKED not in line or (applied and tick >= 0):
                raise RuntimeError(f"a rejected set changed the run: {line}")
            now = int(line.split("tick=", 1)[1].split()[0])
            if not applied and expected in line and now > tick:
                return now

    def next_applied(self):
        while " applied " not in (line := self.wait_for("probe tune ")):
            if BAKED not in line:
                raise RuntimeError(f"a rejected set changed the run: {line}")
        return line

    def close(self):
        if self.process.poll() is None:
            self.process.kill()
        self.process.wait()
        self.reader.join(timeout=3)
        self.process.stdout.close()


def scenario(live, folder):
    motion, layout = folder / "motion.tune", folder / "layout.tune"
    motion_text, layout_text = (path.read_text(encoding="utf-8") for path in (motion, layout))
    live.wait_for("probe baked " + BAKED)
    live.wait_for("probe tune applied tick=0 " + BAKED)
    replace(layout, "bad setting\n")
    broken = live.rejected_after(-1, "layout.tune:1:")
    replace(motion, edit(motion_text, "kick | 4 ", "kick | 7 "))
    broken = live.rejected_after(broken, "layout.tune:1:")
    replace(layout, edit(layout_text, "width | 160 ", "width | 64 "))
    live.rejected_after(broken, "bodies do not fit the width")
    replace(layout, layout_text)
    accepted = live.next_applied()
    if EDITED not in accepted:
        raise RuntimeError(f"the first valid set is not the edited one: {accepted}")
    if "last_" + EDITED_KICK not in live.wait_for(f"probe ticks={TICKS}"):
        raise RuntimeError(f"the simulation did not use the edit: {live.seen[-1]}")
    live.wait_for("probe state hash")
    if live.process.wait(timeout=5) != 0:
        raise RuntimeError(f"probe exited with {live.process.returncode}")


def check(probe, source, capture):
    bundle = probe.with_name("probe.bundle")
    before = bundle.read_bytes()
    baseline = capture(probe, TICKS)
    with tempfile.TemporaryDirectory(prefix="probe tuning ") as temp:
        folder = Path(temp)
        for topic in source.glob("*.tune"):
            shutil.copyfile(topic, folder / topic.name)
        missing = capture(probe, TICKS, folder / "missing")
        if f"probe tune rejected tick=0 {BAKED}" not in missing or not missing.endswith(baseline):
            raise RuntimeError(f"a missing directory must keep the baked values\n{missing}")
        live = Live(probe, folder)
        try:
            scenario(live, folder)
        finally:
            live.close()
        print("\n".join(live.seen))
    if capture(probe, TICKS) != baseline or bundle.read_bytes() != before:
        raise RuntimeError("live edits changed the baked bundle")
    print("sdk-probe live tuning: PASS")
