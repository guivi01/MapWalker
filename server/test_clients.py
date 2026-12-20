"""Run against a separately started relay on 127.0.0.1:8787."""
import os
from pathlib import Path
import subprocess
import sys

game = str(Path(sys.argv[1]).resolve())
env = os.environ.copy()
env.pop("MAPWALKER_TEST_CODE", None)
subprocess.run([game, "--test-online"], check=True, env=env, timeout=40)
args = [game, "--smoke", "coop"]
with subprocess.Popen(args, stdout=subprocess.PIPE, text=True, env=env) as host:
    for line in host.stdout:
        if line.startswith("TEST ROOM "):
            env["MAPWALKER_TEST_CODE"] = line.split()[-1]
            break
    else:
        raise RuntimeError("Host did not open the room")
    guest = subprocess.run(args, env=env, timeout=35, stdout=subprocess.DEVNULL)
    host.communicate(timeout=35)
    if host.returncode or guest.returncode:
        raise RuntimeError(f"Client failure: host {host.returncode}, guest {guest.returncode}")
print("Two-client preview passed")
