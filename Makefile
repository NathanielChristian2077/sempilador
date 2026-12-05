.DEFAULT_GOAL := build
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
CPPFLAGS ?=
LDFLAGS ?=
LDLIBS ?=

ifeq ($(OS),Windows_NT)
ifeq ($(origin CC),default)
CC := clang
endif
EXEEXT := .exe
ENTRY_LDFLAGS := -municode
PREFIX ?= $(subst \,/,$(USERPROFILE))/.local
SHELL := cmd.exe
else
ifeq ($(origin CC),default)
CC := gcc
endif
PREFIX ?= $(HOME)/.local
endif

ifneq ($(filter cmd.exe cmd CMD.EXE CMD,$(notdir $(subst \,/,$(SHELL)))),)
.SHELLFLAGS := /C
winpath = "$(subst /,\,$(1))"
mkdir = if not exist $(call winpath,$(1)) mkdir $(call winpath,$(1))
rmdir = if exist $(call winpath,$(1)) rmdir /S /Q $(call winpath,$(1))
install = copy /Y $(call winpath,$(1)) $(call winpath,$(2)) >NUL
else
mkdir = mkdir -p "$(1)"
rmdir = rm -rf -- "$(1)"
install = install -m 755 "$(1)" "$(2)"
endif

COMPILER = src/bin/sempilador$(EXEEXT)
BINDIR = $(DESTDIR)$(PREFIX)/bin
LIBEXECDIR = $(DESTDIR)$(PREFIX)/libexec/dor
MODULES = source token lexer parser parser/generated symbol type semantic codegen
SOURCES = src/main.c $(foreach module,$(MODULES),$(wildcard src/$(module)/*.c))
HEADERS = $(foreach module,$(MODULES),$(wildcard src/$(module)/*.h))

.PHONY: build install clean
build: $(COMPILER)

$(COMPILER): $(SOURCES) $(HEADERS) | src/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(ENTRY_LDFLAGS) $(LDFLAGS) $(LDLIBS) -lm -o "$@"

src/bin:
	$(call mkdir,$@)

install: build
	$(call mkdir,$(BINDIR))
	$(call mkdir,$(LIBEXECDIR))
	$(call install,$(COMPILER),$(LIBEXECDIR)/sempilador$(EXEEXT))
	$(call install,dor,$(BINDIR)/dor)
ifeq ($(OS),Windows_NT)
	$(call install,dor.cmd,$(BINDIR)/dor.cmd)
endif

clean:
	$(call rmdir,src/bin)
