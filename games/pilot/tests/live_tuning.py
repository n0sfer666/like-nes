"""Exercise the real Pilot process and watcher using a disposable tuning set."""

import argparse
from pathlib import Path
import queue
import shutil
import subprocess
import tempfile
import threading
import time


def run(pilot, cwd, *flags):
    return subprocess.run(
        [str(pilot), "--headless", "--bot", *flags],
        cwd=cwd, text=True, encoding="utf-8", errors="replace", capture_output=True, check=True, timeout=12,
    ).stdout


def replace(path, text):
    temp = path.with_suffix(".tmp")
    temp.write_text(text, encoding="utf-8")
    temp.replace(path)


def live(pilot, folder):
    args = [str(pilot), "--headless", "--bot", "--frames", "420", "--tuning-dir", str(folder)]
    with subprocess.Popen(
        args, cwd=folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        encoding="utf-8", errors="replace",
    ) as game:
        lines = queue.Queue()

        def read():
            for line in game.stdout:
                lines.put(line.strip())
            lines.put(None)

        reader = threading.Thread(target=read, daemon=True)
        reader.start()
        transcript = []

        def wait_for(expected, timeout=5):
            until = time.monotonic() + timeout
            while True:
                try:
                    line = lines.get(timeout=max(0, until - time.monotonic()))
                except queue.Empty as error:
                    raise AssertionError(f"missing {expected!r}\n" + "\n".join(transcript)) from error
                if line is None:
                    raise AssertionError(f"process ended before {expected!r}\n" + "\n".join(transcript))
                transcript.append(line)
                if expected in line:
                    return line

        def tick(line):
            return int(line.split("tick=", 1)[1].split()[0])

        try:
            wait_for("pilot mode=tuning network=off replay=off baked jump_vy_raw=557056")
            wait_for("pilot tune applied tick=0 jump_vy_raw=557056")
            enemy = folder / "enemies.tune"
            fighter = folder / "fighters.tune"
            enemy_default = enemy.read_text(encoding="utf-8")
            fighter_default = fighter.read_text(encoding="utf-8")
            replace(enemy, "bad setting\n")
            rejected = tick(wait_for("enemies.tune:1:"))
            replace(fighter, fighter_default.replace("jump_vy | 8.5", "jump_vy | 10.5", 1))
            # A valid fighter edit cannot publish while another theme is invalid.
            while tick(wait_for("enemies.tune:1:")) <= rejected:
                pass
            invalid_window = enemy_default.replace("attack_hit | 15", "attack_hit | 99", 1)
            assert invalid_window != enemy_default
            replace(enemy, invalid_window)
            typed_rejection = tick(wait_for("attack_hit must be earlier than attack_ticks"))
            assert rejected < typed_rejection
            replace(enemy, enemy_default)
            apply = tick(wait_for("jump_vy_raw=688128"))
            assert typed_rejection < apply < 260, (typed_rejection, apply, transcript)
            assert "jump_peak_raw=6881280" in wait_for("pilot ticks=420", timeout=10), transcript
            wait_for("pilot fight hash")
            assert game.wait(timeout=3) == 0
        finally:
            if game.poll() is None:
                game.kill()
            reader.join(timeout=3)
        for line in transcript:
            print(line)


def test(pilot, source):
    with tempfile.TemporaryDirectory(prefix="pilot tuning ") as temp:
        folder = Path(temp)
        for topic in source.glob("*.tune"):
            shutil.copyfile(topic, folder / topic.name)
        bundle = pilot.with_name("pilot.bundle")
        before = bundle.read_bytes()
        baseline = run(pilot, folder, "--frames", "420")
        assert "jump_peak_raw=4456448" in baseline, baseline
        missing = run(pilot, folder, "--frames", "2", "--tuning-dir", str(folder / "missing"))
        assert "mode=tuning network=off replay=off" in missing and "pilot tune rejected tick=0" in missing, missing
        live(pilot, folder)
        assert run(pilot, folder, "--frames", "420") == baseline
        assert bundle.read_bytes() == before
        print("Pilot live tuning: PASS")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--source", type=Path, required=True)
    args = parser.parse_args()
    test(args.game.resolve(), args.source.resolve())


if __name__ == "__main__":
    main()
