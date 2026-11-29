CC      = gcc
CFLAGS  = -Wall -Wextra -Werror -std=c11 -g -Iinclude
TARGET  = nerddb
SRCS    = $(wildcard src/*.c)
OBJS    = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) src/*.o

.PHONY: all clean