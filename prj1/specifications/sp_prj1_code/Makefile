CC = gcc
CFLAGS = -g -Wall
TARGET = testlib
OBJECTS = list.o bitmap.o hash.o debug.o hex_dump.o main.o

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJECTS)

%.o: %.c
	$(CC) $(CFLAGS) -c $<

.PHONY: clean
clean:
	rm -f $(TARGET) *.o