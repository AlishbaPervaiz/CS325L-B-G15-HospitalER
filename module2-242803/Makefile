CFLAGS = -Wall -Wextra -pthread

all: dispatcher doctor_worker room_worker

dispatcher: dispatcher.c assignment.h ../app/messages.h
	gcc $(CFLAGS) dispatcher.c -o dispatcher -lrt

doctor_worker: doctor_worker.c
	gcc $(CFLAGS) doctor_worker.c -o doctor_worker

room_worker: room_worker.c assignment.h
	gcc $(CFLAGS) room_worker.c -o room_worker

clean:
	rm -f dispatcher doctor_worker room_worker
