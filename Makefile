CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -D_POSIX_C_SOURCE=200809L -g

# macOS: also enable the Mac's own extensions, which its network headers need
ifeq ($(shell uname -s),Darwin)
CFLAGS += -D_DARWIN_C_SOURCE
endif

SERVER_OBJS = server.o commands.o match.o profile.o storage.o net.o awale.o
CLIENT_OBJS = client.o net.o

all: server client test_local test_rules

server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

test_local: test_local.o awale.o
	$(CC) $(CFLAGS) -o $@ $^

test_rules: test_rules.o awale.o
	$(CC) $(CFLAGS) -o $@ $^

# Rebuild a .o when its .c or any header changes
%.o: %.c *.h
	$(CC) $(CFLAGS) -c $<

test: test_rules
	./test_rules

clean:
	rm -f *.o server client test_local test_rules

# Delete all saved profiles and games (start from an empty server)
reset:
	rm -rf data

.PHONY: all test clean reset
