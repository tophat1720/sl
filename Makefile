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
