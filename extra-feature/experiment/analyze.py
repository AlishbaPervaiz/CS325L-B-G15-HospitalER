import glob, os, re, csv, statistics
here = os.path.dirname(os.path.abspath(__file__))
repo = os.path.abspath(os.path.join(here, '..', '..'))
rows = []
for log in sorted(glob.glob(os.path.join(here, 'log_*.txt'))):
    _, mode, n, t = os.path.basename(log)[:-4].split('_')
    arr = os.path.join(here, f'arr_{mode}_{n}_{t}.txt')
    if not os.path.exists(arr):
        continue
    prio, t0 = {}, None
    for line in open(arr):
        i, p, ts = line.split()
        prio[int(i)] = int(p); t0 = float(ts)
    assign, rej = {}, set()
    for line in open(log):
        ts, _, rest = line.partition(' ')
        m = re.search(r'Patient (\d+): doctor', rest)
        if m: assign[int(m.group(1))] = float(ts)
        m = re.search(r'No suitable room for patient (\d+)', rest)
        if m: rej.add(int(m.group(1)))
    crit = [assign[i] - t0 for i in assign if prio.get(i) == 1]
    allw = [assign[i] - t0 for i in assign]
    rows.append(dict(mode=mode, n=int(n), trial=int(t),
                     crit=statistics.mean(crit) if crit else float('nan'),
                     all=statistics.mean(allw) if allw else float('nan'),
                     assigned=len(assign), rejected=len(rej)))

with open(os.path.join(here, 'mci_experiment.csv'), 'w', newline='') as f:
    w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
    w.writeheader(); w.writerows(rows)

summary = {}
for r in rows:
    summary.setdefault((r['mode'], r['n']), []).append(r)
print("mode,patients,critical_avg_wait_s,all_avg_wait_s,assigned,rejected")
table = {}
for (mode, n), rs in sorted(summary.items(), key=lambda x: (x[0][1], x[0][0])):
    c = statistics.mean(r['crit'] for r in rs); a = statistics.mean(r['all'] for r in rs)
    table[(mode, n)] = c
    print(f"{mode},{n},{c:.1f},{a:.1f},{sum(r['assigned'] for r in rs)},{sum(r['rejected'] for r in rs)}")

try:
    import matplotlib; matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    ns = sorted({n for _, n in table})
    plt.figure(figsize=(7, 4.5))
    for mode, style in [('OFF', 'o-'), ('ON', 's--')]:
        plt.plot(ns, [table[(mode, n)] for n in ns], style, label=f'Mass Casualty {mode}')
    plt.xlabel('Number of patients (every 3rd is critical)')
    plt.ylabel('Average waiting time of critical patients (s)')
    plt.title('Mass Casualty OFF vs ON: critical patients')
    plt.grid(True, alpha=0.3); plt.legend(); plt.tight_layout()
    out = os.path.join(repo, 'graphs', 'extra_mci_waiting.png')
    plt.savefig(out, dpi=120)
    print("Graph saved:", out)
except ImportError:
    print("matplotlib nahi hai: sudo apt install python3-matplotlib, phir python3 analyze.py")
