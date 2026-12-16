import csv
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

rows = list(csv.DictReader(open('../graphs/module1_waiting.csv')))
x = [int(r['patients']) for r in rows]
fig, axes = plt.subplots(1, 2, figsize=(11, 4.5), sharey=True)
for ax, group, title in [(axes[0], 'all', 'All patients'),
                         (axes[1], 'critical', 'Critical patients (priority 1)')]:
    ax.plot(x, [float(r['fcfs_' + group]) for r in rows], 'o-', label='FCFS')
    ax.plot(x, [float(r['priority_' + group]) for r in rows], 's--', label='Priority')
    ax.set_title(title)
    ax.set_xlabel('Number of patients')
    ax.grid(True, alpha=0.3)
    ax.legend()
axes[0].set_ylabel('Average waiting time (minutes)')
fig.tight_layout()
fig.savefig('../graphs/module1_waiting.png', dpi=150)
print('Saved graphs/module1_waiting.png')
