CC = cc
CFLAGS = -O2
WARN = -std=c11 -Wall -Wextra -Werror -pedantic

.PHONY: all check clean
all: bitmap-check

bitmap-check: bitmap.c bitmap.h check.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) $(LDFLAGS) bitmap.c check.c $(LDLIBS) -o $@

check: bitmap-check
	./bitmap-check

clean:
	$(RM) bitmap-check
