.DEFAULT_GOAL := build
CC = gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
CPPFLAGS ?=
LDFLAGS ?=
LDLIBS ?=
PREFIX ?= $(HOME)/.local
COMPILER = src/bin/sempilador
MODULES = source token lexer parser parser/generated symbol type semantic codegen
SOURCES = src/main.c $(foreach module,$(MODULES),$(wildcard src/$(module)/*.c))
HEADERS = $(foreach module,$(MODULES),$(wildcard src/$(module)/*.h))

.PHONY: build install clean
build: $(COMPILER)

$(COMPILER): $(SOURCES) $(HEADERS) | src/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(LDFLAGS) $(LDLIBS) -lm -o "$@"

src/bin:
	mkdir -p "$@"

install: build
	install -d "$(DESTDIR)$(PREFIX)/bin" "$(DESTDIR)$(PREFIX)/libexec/dor"
	install -m 755 dor "$(DESTDIR)$(PREFIX)/bin/dor"
	install -m 755 "$(COMPILER)" "$(DESTDIR)$(PREFIX)/libexec/dor/sempilador"

clean:
	rm -rf src/bin
