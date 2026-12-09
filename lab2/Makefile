CC = gcc
CFLAGS = -Wall -Wextra -Werror -O2
ASAN_FLAGS = -Wall -Wextra -Werror -g -fsanitize=address,undefined

TARGET = download
ASAN_TARGET = download_asan
SRC = download.c
ZIP = lab2_download.zip

.PHONY: all asan clean zip

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

asan: $(SRC)
	$(CC) $(ASAN_FLAGS) -o $(ASAN_TARGET) $(SRC)

zip: $(SRC) Makefile README.md
	rm -f $(ZIP)
	zip -j $(ZIP) $(SRC) Makefile README.md

clean:
	rm -f $(TARGET) $(ASAN_TARGET) $(ZIP) *.o
