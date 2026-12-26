# plot.py : RPM and current vs step rate from a sweep CSV, with the stall point marked.
# usage:  python tools/plot.py data/run_1.csv
# Prints the resume numbers and saves docs/img/stm_2.png.
import os
import sys

import matplotlib.pyplot as plt
import pandas as pd  # pip install pandas matplotlib

STEPS_PER_REV = 4096      # 28BYJ-48 output shaft, half-stepping
STALL_RATIO = 0.95        # stall = measured below 95% of commanded

df = pd.read_csv(sys.argv[1])
df = df[df.step_rate > 0]

# Use only the last 4 s of each 15 s dwell, once a full turn at the new rate has been measured.
rows = []
for rate, g in df.groupby("step_rate"):
    g = g[g.t_ms >= g.t_ms.min() + 11000]
    rows.append({
        "rate": rate,
        "cmd_rpm": 60 * rate / STEPS_PER_REV,
        "rpm": g.rpm.mean(),
        "ma": g.current_ma.mean(),
    })
s = pd.DataFrame(rows).sort_values("rate")
s["ratio"] = s.rpm / s.cmd_rpm

stalled = s[s.ratio < STALL_RATIO]
if len(stalled):
    stall_rate = stalled.rate.iloc[0]
    good = s[s.rate < stall_rate]
    last_good = good.iloc[-1]
    print(f"stall at {stall_rate} steps/s; last good {last_good.rate:.0f} steps/s = {last_good.cmd_rpm:.2f} RPM")
else:
    stall_rate = None
    good = s
    print("no stall in this sweep: raise SWEEP_END")
err = ((good.rpm - good.cmd_rpm).abs() / good.cmd_rpm * 100).mean()
print(f"mean RPM tracking error below stall: {err:.2f} %")
print(f"current range: {s.ma.min():.0f} to {s.ma.max():.0f} mA")

fig, ax = plt.subplots(figsize=(8, 4.5), dpi=150)
ax.plot(s.rate, s.cmd_rpm, "--", color="gray", label="commanded RPM")
ax.plot(s.rate, s.rpm, "o-", color="#1f6feb", label="measured RPM")
ax.set_xlabel("step rate (half-steps/s)")
ax.set_ylabel("output shaft RPM")
ax2 = ax.twinx()
ax2.plot(s.rate, s.ma, "s-", color="#d1242f", label="current (mA)")
ax2.set_ylabel("motor current (mA)")
if stall_rate is not None:
    ax.axvline(stall_rate, color="black", lw=1)
    ax.text(stall_rate, ax.get_ylim()[1] * 0.95, " stall", va="top")
lines = ax.get_legend_handles_labels()[0] + ax2.get_legend_handles_labels()[0]
labels = ax.get_legend_handles_labels()[1] + ax2.get_legend_handles_labels()[1]
ax.legend(lines, labels, loc="upper left", frameon=False)
ax.set_title("28BYJ-48: measured speed and current vs step rate")
fig.tight_layout()
os.makedirs("docs/img", exist_ok=True)
fig.savefig("docs/img/stm_2.png")
print("saved docs/img/stm_2.png")
