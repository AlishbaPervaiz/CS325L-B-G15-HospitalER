CFLAGS = -Wall -Wextra -pthread

all: test_lab admission triage_worker test_reader

admission: admission.c results.c results.h mci.c mci.h ../app/mci_queues.h to_rooms.c patient.h to_rooms.h ../app/messages.h
	gcc $(CFLAGS) admission.c to_rooms.c mci.c results.c -o admission -lrt

triage_worker: triage_worker.c patient.h
	gcc $(CFLAGS) triage_worker.c -o triage_worker

test_reader: test_reader.c ../app/messages.h
	gcc $(CFLAGS) test_reader.c -o test_reader

clean:
	rm -f admission triage_worker test_reader

test_lab: test_lab.c ../app/messages.h
	gcc $(CFLAGS) test_lab.c -o test_lab
