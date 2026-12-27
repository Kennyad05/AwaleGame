#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include "net.h"

/* MSG_NOSIGNAL exists on Linux but not on macOS. That's fine: server.c and
 * client.c already ignore SIGPIPE with signal(), which gives the same safety. */
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

SOCKET net_listen(int port)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) {
        perror("socket()");
        return INVALID_SOCKET;
    }

    /* Lets us restart the server right away without "Address already in use" */
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof opt);

    struct sockaddr_in sin;
    memset(&sin, 0, sizeof sin);
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = htonl(INADDR_ANY);
    sin.sin_port = htons(port);

    if (bind(s, (struct sockaddr *)&sin, sizeof sin) < 0) {
        perror("bind()");
        close(s);
        return INVALID_SOCKET;
    }
    if (listen(s, 16) < 0) {
        perror("listen()");
        close(s);
        return INVALID_SOCKET;
    }
    return s;
}

SOCKET net_connect(const char *host, int port)
{
    struct addrinfo hints, *res, *p;
    char port_str[16];
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    snprintf(port_str, sizeof port_str, "%d", port);

    int err = getaddrinfo(host, port_str, &hints, &res);
    if (err != 0) {
        fprintf(stderr, "Unknown host %s: %s\n", host, gai_strerror(err));
        return INVALID_SOCKET;
    }

    SOCKET s = INVALID_SOCKET;
    for (p = res; p != NULL; p = p->ai_next) {
        s = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (s == INVALID_SOCKET)
            continue;
        if (connect(s, p->ai_addr, p->ai_addrlen) == 0)
            break;
        close(s);
        s = INVALID_SOCKET;
    }
    freeaddrinfo(res);

    if (s == INVALID_SOCKET)
        perror("connect()");
    return s;
}

int net_send_line(SOCKET s, const char *line)
{
    char buf[BUF_SIZE + 1];
    int n = snprintf(buf, sizeof buf, "%s\n", line);
    if (n < 0)
        return -1;
    if ((size_t)n >= sizeof buf) {          /* too long: cut it, keep the '\n' */
        n = sizeof buf - 1;
        buf[n - 1] = '\n';
    }

    /* send() may write only part of the data: loop until everything is sent.
     * MSG_NOSIGNAL: if the other side is gone, return an error instead of
     * killing our whole program with SIGPIPE. */
    size_t sent = 0;
    while (sent < (size_t)n) {
        ssize_t w = send(s, buf + sent, (size_t)n - sent, MSG_NOSIGNAL);
        if (w < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        sent += (size_t)w;
    }
    return 0;
}

int linebuf_fill(SOCKET s, LineBuffer *lb)
{
    size_t room = sizeof lb->data - 1 - lb->len;
    if (room == 0)
        return 1;   /* buffer full: linebuf_next() will empty it */

    ssize_t n = recv(s, lb->data + lb->len, room, 0);
    if (n < 0)
        return (errno == EINTR) ? 1 : -1;
    if (n == 0)
        return 0;   /* peer closed the connection */
    lb->len += (size_t)n;
    return (int)n;
}

int linebuf_next(LineBuffer *lb, char *out, size_t size)
{
    char *nl = memchr(lb->data, '\n', lb->len);
    size_t line_len, consumed;

    if (nl != NULL) {
        line_len = (size_t)(nl - lb->data);
        consumed = line_len + 1;
    } else if (lb->len >= sizeof lb->data - 1) {
        line_len = consumed = lb->len;      /* line too long: cut it here */
    } else {
        return 0;                           /* wait for more data */
    }

    if (line_len > 0 && lb->data[line_len - 1] == '\r')
        line_len--;                         /* accept Windows-style "\r\n" too */

    size_t copy = line_len < size - 1 ? line_len : size - 1;
    memcpy(out, lb->data, copy);
    out[copy] = '\0';

    memmove(lb->data, lb->data + consumed, lb->len - consumed);
    lb->len -= consumed;
    return 1;
}
