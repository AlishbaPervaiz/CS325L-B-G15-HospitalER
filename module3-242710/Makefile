CFLAGS = -Wall -Wextra

all: lab_manager test_worker result_handler

lab_manager: lab_manager.c
	gcc $(CFLAGS) lab_manager.c -o lab_manager

test_worker: test_worker.c ../app/messages.h
	gcc $(CFLAGS) test_worker.c -o test_worker

result_handler: result_handler.c ../app/messages.h
	gcc $(CFLAGS) result_handler.c -o result_handler

clean:
	rm -f lab_manager test_worker result_handler
