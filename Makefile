CC=gcc
CFLAGS=-c -g -Wall 
LDFLAGS= -pthread
SOURCES=usbserial.c usbserial_linux.c rbuff.c
OBJECTS=$(SOURCES:.c=.o)
EXECUTABLE=usbserial

all: $(SOURCES) $(EXECUTABLE)
	
$(EXECUTABLE): $(OBJECTS) 
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

.c.o:
	$(CC) $(CFLAGS) $< -o $@

$(OBJECTS): usbserial.h
usbserial.o: usbserial_linux.h rbuff.h

test: all
	PYTHONDONTWRITEBYTECODE=1 python3 tests/controls.py

.PHONY: all clean install test
	
clean:
	rm -f $(OBJECTS) $(EXECUTABLE)
	
install:
	cp -p $(EXECUTABLE) ~/bin
