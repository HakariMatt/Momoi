CC=cc
TARGET=atsuko
SRC=main.c
CFLAGS=-Wall -Wextra -std=c23

$(TARGET): $(SRC)
	$(CC) $(SRC) -o $(TARGET) $(CFLAGS)

clean:
	rm -f $(TARGET)

run: $(TARGET)
	./$(TARGET) main.atsk
