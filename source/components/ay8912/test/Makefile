# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Tests the sound chip.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

test: build/aytest
	build/aytest

build/aytest: aytest.c $(wildcard ../src/*.c ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../../../shared/systems/common/include -o $@ aytest.c ../src/ay8912.c -lm

clean:
	rm -rf build

.PHONY: test clean
