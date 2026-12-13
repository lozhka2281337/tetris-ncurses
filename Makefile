CC = gcc
CFLAGS = -Wall -Wextra
LIBFLAGS = -lncurses
TARGET = tetris
OBJ = tetris.o

$(TARGET): $(OBJ)
	$(CC) $(OBJ) $(LIBFLAGS) -o $(TARGET)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)
