CC=cc
TARGET=momoi
SRC=main.c
SRC_ZIG=src/main.zig
CFLAGS=-Wall -Wextra -std=c23

.PHONY: main zig clean run
main: $(SRC)
	$(CC) $(SRC) -o $(TARGET) $(CFLAGS)

zig: $(SRC_ZIG)
	zig build-exe $(SRC_ZIG) -femit-bin=momoi-zig

clean:
	rm -f $(TARGET)
