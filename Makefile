CC := gcc

CFLAGS := -std=c11 -Wall -Wextra -O2
CPPFLAGS := -Iinclude -D_POSIX_C_SOURCE=200809L

TARGET := objhakr

SOURCES := src/main.c src/elf.c src/rebuild.c src/text.c
OBJECTS := $(SOURCES:.c=.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(OBJECTS) -o $@

src/%.o: src/%.c include/objhakr.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET)