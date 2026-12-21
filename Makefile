CC=cc
TARGET=atsuko
SRC=main.c
CFLAGS=-Wall -Wextra

$(TARGET):
	$(CC) $(SRC) -o $(TARGET) $(CFLAGS)

clean:
	rm atsuko

run: $(TARGET)
	./$(TARGET) main.atsk
