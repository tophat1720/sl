#==========================================
#    Makefile: makefile for sl 5.1
#	Copyright 1993, 1998, 2014
#                 Toyoda Masashi
#		  (mtoyoda@acm.org)
#	Last Modified: 2014/03/31
#==========================================

CC=gcc
CFLAGS=-O -Wall

LDLIBS ?= -lncurses

.PHONY: all clean distclean test
all: sl lll

sl: sl.c sl.h cab.c cab.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o sl sl.c cab.c $(LDLIBS)

lll: | sl
	ln -s sl lll

test: all
	python3 test_pty.py

clean:
	rm -f sl
	if test -L lll && test "$$(readlink lll)" = sl; then rm lll; fi

distclean: clean

# Optional user-local links. Keep both names pointed at this checkout's binary.
BINDIR ?= $(HOME)/.local/bin
.PHONY: link link-lll unlink
link: names = sl lll
link-lll: names = lll
link link-lll: sl
	@set -eu; dir="$(BINDIR)"; target="$(CURDIR)/sl"; \
	mkdir -p "$$dir"; \
	for name in $(names); do \
	    path="$$dir/$$name"; \
	    if test -e "$$path" || test -L "$$path"; then \
	        if test "$$(readlink "$$path" || true)" != "$$target"; then \
	            echo "Already exists: $$path. No links changed." >&2; exit 1; \
	        fi; \
	    fi; \
	done; \
	for name in $(names); do \
	    path="$$dir/$$name"; \
	    test -L "$$path" || ln -s "$$target" "$$path"; \
	    echo "$$path -> $$target"; \
	done

unlink:
	@set -eu; for name in sl lll; do \
	    path="$(BINDIR)/$$name"; \
	    if test "$$(readlink "$$path" || true)" = "$(CURDIR)/sl"; then \
	        rm "$$path"; \
	    fi; \
	done
