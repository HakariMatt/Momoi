TARGET=momoi
SRC=src/main.zig

.PHONY: main clean
main: $(SRC)
	zig build-exe $(SRC) -femit-bin=momoi

clean:
	rm -f $(TARGET)
