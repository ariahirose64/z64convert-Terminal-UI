CC = gcc
CFLAGS = -O2 -Wextra
LDFLAGS = -lncursesw
TARGET = z64convert-tui.exe
SRC = z64convert_tui.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

clean:
	rm $(TARGET) 