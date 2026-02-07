CC = gcc
CFLAGS = -O2 -Wall -Wextra -pedantic

PKG_CFLAGS = $(shell pkg-config --cflags libcurl json-c)
PKG_LIBS   = $(shell pkg-config --libs libcurl json-c)

TARGET = dictionary
SRC = dictionary.c
PREFIX = /usr/local
BINDIR = $(PREFIX)/bin

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(PKG_CFLAGS) $(SRC) -o $(TARGET) $(PKG_LIBS)

install: $(TARGET)
	install -m 0755 $(TARGET) $(BINDIR)/$(TARGET)

uninstall:
	rm -f $(BINDIR)/$(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: install uninstall clean
