CC=cc
TARGET=momoi
SRC=main.c
CFLAGS=-Wall -Wextra -std=c23

.PHONY: all clean run
all: $(SRC)
	$(CC) $(SRC) -o $(TARGET) $(CFLAGS)

clean:
	rm -f $(TARGET)

run: $(TARGET)
	./$(TARGET) main.mmi
