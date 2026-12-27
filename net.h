#ifndef NET_H
#define NET_H

/*
 * Network helpers shared by the server and the client.
 * Based on the socket code of the course example (server2.c / client2.c).
 */

#include <stddef.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include "common.h"

typedef int SOCKET;
#define INVALID_SOCKET (-1)

/*
 * TCP is a stream: one recv() can return half a message, or two messages
 * glued together. So each connection keeps a buffer, and we only process
 * complete lines (ending with '\n').
 */
typedef struct {
    char data[BUF_SIZE];
    size_t len;
} LineBuffer;

/* Create the server's listening socket. Returns INVALID_SOCKET on error. */
SOCKET net_listen(int port);

/* Connect to a server (host name or IP). Returns INVALID_SOCKET on error. */
SOCKET net_connect(const char *host, int port);

/* Send one line (a '\n' is added). Returns 0 on success, -1 on error. */
int net_send_line(SOCKET s, const char *line);

/* Read whatever is available into the buffer.
 * Returns > 0 if data was read, 0 if the peer disconnected, -1 on error. */
int linebuf_fill(SOCKET s, LineBuffer *lb);

/* Take the next complete line out of the buffer (without '\n' or '\r').
 * Returns 1 if a line was copied into out, 0 if no complete line yet. */
int linebuf_next(LineBuffer *lb, char *out, size_t size);

#endif
