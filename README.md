# Hospital Emergency Room Manager (OS Lab, group B1 G15)

Members:
- Ayesha Siddique (242743): Module 1, Admission and Triage (`module1-242743/`)
- Alishba Pervaiz (242803): Module 2, Doctors and Rooms (`module2-242803/`)
- Andleeb Fatima (242710): Module 3, Lab Tests (`module3-242710/`)

The project simulates an emergency room. A patient is admitted and triaged, gets a doctor and a room, and may need a lab test. Each stage is a separate program. They talk through POSIX FIFOs, unnamed pipes and POSIX message queues. Mass Casualty Mode (extra feature) lets an emergency controller switch all modules to urgent-first.

## Requirements

Ubuntu (or WSL Ubuntu) with:

```
sudo apt install build-essential qtbase5-dev qt5-qmake python3 python3-matplotlib
```

xv6 also needs QEMU, which is in the xv6 Makefile setup.

## Build

From the repo root, one command builds everything (modules, shared app and xv6):

```
make
```

Clean build files:

```
make clean
```

Build only xv6:

```
make xv6
```

## Run

Start the programs in this order. Each one stays running in its own terminal.

1. Rooms (Module 2):
   ```
   cd module2-242803 && ./dispatcher
   ```
2. Lab (Module 3):
   ```
   cd module3-242710 && ./lab_manager
   ```
3. Admission (Module 1):
   ```
   cd module1-242743 && ./admission
   ```
4. Mass Casualty controller (optional, extra feature):
   ```
   cd extra-feature && ./controller
   ```
   Commands: `on`, `off`, `status`, `quit`.

Stop each program with Ctrl+C. Stop the dispatcher and lab manager before the controller, because `quit` removes the message queues.

Or use the shared window with tabs for Admission, Rooms, Lab and Mass Casualty:

```
cd app/gui && ./hospital_gui
```

Start the modules from the tabs in this order: Rooms, Lab, Admission. Do not run the shared window and the separate module programs at the same time, because both use the same FIFOs.

## Test

Lab request by hand (lab_manager must be running, in a second terminal):

```
python3 -c "import struct; open('/tmp/er_m2_m3','wb').write(struct.pack('ii20s',4,1,b'cbc'))"
```

xv6 tests (QEMU):

```
cd xv6 && make qemu-nox
```

At the `$` prompt, run `triagetest`, `roomtest` and `labtest`. Exit QEMU with Ctrl+A, then X. Expected: each test prints PASS lines and no FAIL.

Experiment programs:
- First Fit vs Best Fit: `module2-242803/room_sim` (output in CSV, plot with `plot.py`)
- SJF vs Round Robin: `module3-242710/schedule_sim` (output `sjf_rr.csv`, plot with `plot_sjf_rr.py`)

## Layout

```
app/                shared messages (messages.h, mci_queues.h) and shared Qt window (app/gui)
module1-242743/     admission, triage, Qt admission window
module2-242803/     dispatcher, doctor_worker, room_worker, room_sim
module3-242710/     lab_manager, test_worker, result_handler, schedule_sim, Qt lab panel
extra-feature/      Mass Casualty controller
xv6/                kernel changes: settriage (22), setroom (23), setlabdeadline (24)
patches/            xv6 patches for each member (member1, member2, member3)
graphs/             experiment graphs
report/             project report
```

## Troubleshooting

- **Patients do not reach the dispatcher:** start order matters. Start the dispatcher before admission. If admission was started before the dispatcher, restart admission.
- **`mq_send: Resource temporarily unavailable`:** the status queue is full because nobody runs `status` on the controller. This is harmless for the test.
- **`Lab module not running, test not sent`:** the lab manager is not running. The dispatcher still works.
- **Mass Casualty OFF after restarting a module:** a module starts in OFF mode. Send `on` from the controller again.

## Notes

- xv6 patches are applied to a clean xv6 source with `git apply -p2`, in this order: member1, member2, member3.
- Build files (binaries, `.o`, `Makefile` from qmake) are in `.gitignore`.
