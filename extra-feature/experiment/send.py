import struct, sys, time
n = int(sys.argv[1]); arr = sys.argv[2]
recs = [(i, 1 if i % 3 == 1 else 3) for i in range(1, n + 1)]
t0 = time.time()
with open(arr, 'w') as f:
    for i, p in recs:
        f.write(f"{i} {p} {t0:.6f}\n")
with open('/tmp/er_m1_m2', 'wb') as f:
    f.write(b''.join(struct.pack('ii', i, p) for i, p in recs))
