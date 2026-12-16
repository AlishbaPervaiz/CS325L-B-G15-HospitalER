CFLAGS = -Wall -Wextra

all: admission triage_worker

admission: admission.c
	gcc $(CFLAGS) admission.c -o admission

triage_worker: triage_worker.c
	gcc $(CFLAGS) triage_worker.c -o triage_worker

clean:
	rm -f admission triage_worker
