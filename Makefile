# Hospital Emergency Room Manager: build everything from the repo root.
#   make          build all modules, the shared app and xv6
#   make clean    remove build files
#   make xv6      build the xv6 kernel only
# Recipe lines start with a real TAB (this file is generated with one).

.PHONY: all module1 module2 module3 app xv6 clean

all: module1 module2 module3 app xv6

module1:
	@if [ -f module1-242743/Makefile ]; then $(MAKE) -C module1-242743; else echo "module1: Makefile nahi mila (Ayesha se confirm karein)"; fi

module2:
	$(MAKE) -C module2-242803

module3:
	cd module3-242710 && gcc -Wall -Wextra -pthread -o lab_manager lab_manager.c -lrt && gcc -Wall -Wextra -o test_worker test_worker.c && gcc -Wall -Wextra -o result_handler result_handler.c

app:
	cd app/gui && qmake && $(MAKE)

xv6:
	$(MAKE) -C xv6

clean:
	-$(MAKE) -C module2-242803 clean
	-cd module3-242710 && rm -f lab_manager test_worker result_handler
	-cd app/gui && $(MAKE) clean
