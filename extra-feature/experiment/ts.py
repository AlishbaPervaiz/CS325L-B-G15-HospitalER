import sys, time
f = open(sys.argv[1], 'w', buffering=1)
for line in sys.stdin:
    f.write(f"{time.time():.6f} {line}")
