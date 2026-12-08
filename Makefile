CC      = gcc
CFLAGS  = -Wall -Wextra -Werror -O2 -std=c11 -D_GNU_SOURCE -Iinclude
TARGET  = lock_demo
SRCS    = src/main.c src/core_lock.c src/rw_deadlock.c src/logger.c src/stats.c
OBJS    = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c include/lock_demo.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET) *.dat *.log *.csv

.PHONY: all clean