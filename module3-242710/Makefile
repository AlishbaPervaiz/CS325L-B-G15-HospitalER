CFLAGS = -Wall -Wextra

all: lab_manager test_worker

lab_manager: lab_manager.c
	gcc $(CFLAGS) lab_manager.c -o lab_manager

test_worker: test_worker.c
	gcc $(CFLAGS) test_worker.c -o test_worker

clean:
	rm -f lab_manager test_worker
