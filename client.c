/*
 * Awale client. Like the course example client2.c, it uses select() to watch
 * the keyboard and the server at the same time, so messages from the server
 * (a challenge, a chat...) appear even while you are not typing.
 *
 * The client is deliberately "dumb": it sends what you type and prints what
 * the server says. All the rules are checked by the server.
 *
 * Usage: ./client [host] [name] [port]
 */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include "net.h"

int main(int argc, char **argv)
{
    const char *host = (argc > 1) ? argv[1] : "localhost";
    const char *name = (argc > 2) ? argv[2] : NULL;
    int port = (argc > 3) ? atoi(argv[3]) : PORT;

    signal(SIGPIPE, SIG_IGN);

    SOCKET s = net_connect(host, port);
    if (s == INVALID_SOCKET)
        return EXIT_FAILURE;
    printf("Connected to %s:%d. Type HELP for the list of commands.\n", host, port);

    /* If a name was given on the command line, log in straight away */
    if (name != NULL) {
        char cmd[BUF_SIZE];
        snprintf(cmd, sizeof cmd, "LOGIN %s", name);
        net_send_line(s, cmd);
    }

    LineBuffer in = { .len = 0 };
    char line[BUF_SIZE];

    for (;;) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(STDIN_FILENO, &fds);
        FD_SET(s, &fds);

        if (select(s + 1, &fds, NULL, NULL, NULL) < 0) {
            if (errno == EINTR)
                continue;
            perror("select()");
            break;
        }

        /* Something typed on the keyboard: send it to the server */
        if (FD_ISSET(STDIN_FILENO, &fds)) {
            if (fgets(line, sizeof line, stdin) == NULL) {   /* Ctrl+D */
                net_send_line(s, "QUIT");
                break;
            }
            line[strcspn(line, "\r\n")] = '\0';
            if (net_send_line(s, line) < 0) {
                printf("Connection lost.\n");
                break;
            }
        }

        /* Something from the server: print each complete line */
        if (FD_ISSET(s, &fds)) {
            if (linebuf_fill(s, &in) <= 0) {
                printf("Disconnected from server.\n");
                break;
            }
            while (linebuf_next(&in, line, sizeof line))
                puts(line);
        }
    }

    close(s);
    return EXIT_SUCCESS;
}
