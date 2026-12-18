import csv
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

rows = list(csv.DictReader(open('../graphs/module2_rooms.csv')))
x = [int(r['requests']) for r in rows]
fig, axes = plt.subplots(1, 2, figsize=(11, 4.5))
axes[0].plot(x, [float(r['first_us']) for r in rows], 'o-', label='First Fit')
axes[0].plot(x, [float(r['best_us']) for r in rows], 's--', label='Best Fit')
axes[0].set_ylabel('Total allocation time (microseconds)')
axes[0].set_title('Allocation time')
axes[1].plot(x, [float(r['first_rejected_pct']) for r in rows], 'o-', label='First Fit')
axes[1].plot(x, [float(r['best_rejected_pct']) for r in rows], 's--', label='Best Fit')
axes[1].set_ylabel('Requests with no room (%)')
axes[1].set_title('Requests rejected')
for ax in axes:
    ax.set_xlabel('Number of room requests')
    ax.grid(True, alpha=0.3)
    ax.legend()
fig.tight_layout()
fig.savefig('../graphs/module2_rooms.png', dpi=150)
print('Saved graphs/module2_rooms.png')
