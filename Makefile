CC = gcc
CPPFLAGS += -Iinclude -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE
CFLAGS = -std=c11 -Wall -Wextra -Werror -O2
LDLIBS = -lncursesw
CORE = src/metrics.c src/proc_reader.c src/process_mgr.c
HEADERS = $(wildcard include/*.h)

.PHONY: all demo test clean install-hint
all: task_manager demo
task_manager: src/main.c src/ui.c $(CORE) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) $(LDLIBS) -o $@
demo: demo_worker
demo_worker: demo/demo_worker.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) -o $@
tests/test_parser: tests/test_parser.c $(CORE) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@
test: tests/test_parser
	./tests/test_parser
clean:
	rm -f task_manager demo_worker tests/test_parser
install-hint:
	@echo sudo dnf install gcc make ncurses-devel
