# log.py : save the bench's CSV telemetry to data/, optionally starting a sweep.
# usage:  python tools/log.py COM5 --sweep          (Windows port name; Linux/Mac: /dev/ttyACM0)
#         python tools/log.py COM5 --seconds 60     (just log for 60 s)
import argparse
import os
import sys
import time

import serial  # pip install pyserial

ap = argparse.ArgumentParser()
ap.add_argument("port")
ap.add_argument("--sweep", action="store_true", help="send 'w' and log until the sweep ends")
ap.add_argument("--seconds", type=float, default=0, help="stop after this many seconds (0 = until Ctrl+C)")
args = ap.parse_args()

os.makedirs("data", exist_ok=True)
path = time.strftime("data/run_%Y%m%d_%H%M%S.csv")

with serial.Serial(args.port, 115200, timeout=1) as s, open(path, "w", newline="") as f:
    time.sleep(0.5)
    s.reset_input_buffer()
    f.write("t_ms,step_rate,rpm,current_ma\n")      # same header the board prints at boot
    if args.sweep:
        s.write(b"z\r\n")                           # zero the current first (motor stopped)
        time.sleep(0.3)
        s.write(b"w\r\n")
    t0 = time.time()
    rows = 0
    try:
        while True:
            line = s.readline().decode(errors="ignore").strip()
            if not line:
                continue
            if line.startswith("#") or line.startswith("t_ms") or line.startswith("noise"):
                print(line)                         # status messages: show, don't log
                if args.sweep and "stopped" in line:
                    break                           # sweep finished
                continue
            if line.count(",") != 3:
                continue                            # half a line or noise: skip
            f.write(line + "\n")
            rows += 1
            if rows % 50 == 0:
                print(f"{rows} rows  last: {line}")
            if args.seconds and time.time() - t0 > args.seconds:
                break
    except KeyboardInterrupt:
        pass

print(f"saved {rows} rows to {path}")
