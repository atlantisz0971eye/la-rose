#!/usr/bin/env python3
"""Battery discharge test: measures how long the board stays on WiFi on battery.

The script only pings the board, so it does not ask the board to do anything.
  - Start: the moment the board's USB serial port disappears from this Mac.
  - End:   the first ping failure of a silence that lasts OFFLINE_AFTER seconds.

Usage: python3 tools/discharge_test.py <board-ip> <serial-port> <log.csv>
The Mac must stay awake and on the same WiFi (run it under `caffeinate -i`).
"""
import os
import subprocess
import sys
import time
from datetime import datetime

INTERVAL = 10          # seconds between checks
OFFLINE_AFTER = 180    # seconds of silence before the board counts as offline
PING_TRIES = 2
PING_WAIT_MS = 3000    # the board sleeps its radio between beacons, replies can be slow


def alive(ip):
    for _ in range(PING_TRIES):
        done = subprocess.run(
            ["ping", "-c", "1", "-W", str(PING_WAIT_MS), ip],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if done.returncode == 0:
            return True
    return False


def stamp(t):
    return datetime.fromtimestamp(t).strftime("%Y-%m-%d %H:%M:%S")


def hours(seconds):
    return f"{int(seconds // 3600)}h {int(seconds % 3600 // 60)}m"


def main():
    ip, port, log_path = sys.argv[1], sys.argv[2], sys.argv[3]
    summary_path = os.path.splitext(log_path)[0] + ".summary.txt"
    os.makedirs(os.path.dirname(os.path.abspath(log_path)), exist_ok=True)

    started = None       # when USB was unplugged
    last_seen = None     # last successful ping
    silent_since = None  # first failed ping of the current silence
    dropouts = 0         # silences that ended before OFFLINE_AFTER

    def summarize(state, end=None):
        lines = [f"state: {state}", f"updated: {stamp(time.time())}"]
        if started:
            lines.append(f"usb unplugged: {stamp(started)}")
            lines.append(f"on battery so far: {hours((end or time.time()) - started)}")
        if end:
            lines.append(f"went offline: {stamp(end)}")
            lines.append(f"runtime on battery: {hours(end - started)} ({(end - started) / 3600:.2f} h)")
        lines.append(f"short dropouts that recovered: {dropouts}")
        with open(summary_path, "w") as f:
            f.write("\n".join(lines) + "\n")

    with open(log_path, "a", buffering=1) as log:
        if log.tell() == 0:
            log.write("time,epoch,usb_connected,ping_ok\n")
        while True:
            now = time.time()
            usb = os.path.exists(port)
            ok = alive(ip)
            log.write(f"{stamp(now)},{int(now)},{int(usb)},{int(ok)}\n")

            if started is None:
                if not usb:
                    started = now
                summarize("waiting for USB to be unplugged" if usb else "running on battery")
            else:
                if usb:
                    # Plugged back in: the test no longer measures the battery alone
                    summarize("aborted: USB was plugged in again")
                    return
                if ok:
                    if silent_since is not None:
                        dropouts += 1
                    silent_since = None
                    last_seen = now
                    summarize("running on battery")
                else:
                    if silent_since is None:
                        silent_since = now
                    if now - silent_since >= OFFLINE_AFTER:
                        summarize("finished", end=last_seen or silent_since)
                        return
            time.sleep(max(0, INTERVAL - (time.time() - now)))


if __name__ == "__main__":
    main()
