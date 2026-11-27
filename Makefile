CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -O2
OBJS    = main.o bits.o parity.o crc.o scheme.o channel.o experiment.o
TARGET  = errsim

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $<

$(OBJS): bits.h parity.h crc.h scheme.h channel.h experiment.h

test: $(TARGET)
	bash tests/run_tests.sh

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all test clean
