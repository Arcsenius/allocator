CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -O2

allocator: main.c allocator.c list.c allocator.h list.h
	$(CC) $(CFLAGS) main.c allocator.c list.c -o $@

.PHONY: clean
clean:
	$(RM) allocator
