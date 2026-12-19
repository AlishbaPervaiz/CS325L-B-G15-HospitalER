# Reads sjf_rr.csv (made by schedule_sim) and draws the graph into ../graphs/.
import csv, os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

here = os.path.dirname(os.path.abspath(__file__))
rows = list(csv.DictReader(open(os.path.join(here, "sjf_rr.csv"))))
x = [int(r["requests"]) for r in rows]
sjf = [float(r["sjf_avg"]) for r in rows]
rr = [float(r["rr_avg"]) for r in rows]

plt.figure(figsize=(7, 4.5))
plt.plot(x, sjf, marker="o", label="SJF (shortest job first)")
plt.plot(x, rr, marker="s", label="Round Robin (quantum 1)")
plt.xlabel("X: number of lab requests")
plt.ylabel("Y: average completion time (units)")
plt.title("Lab tests: SJF vs Round Robin")
plt.grid(True, alpha=0.3)
plt.legend()
out = os.path.join(here, "..", "graphs", "module3_sjf_rr.png")
plt.tight_layout()
plt.savefig(out, dpi=120)
print("Graph saved:", os.path.normpath(out))
