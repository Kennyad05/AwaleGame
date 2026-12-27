/*
 * Awale server: main loop.
 * Same structure as the course example server2.c: one process, no threads,
 * select() tells us which socket (or the keyboard) has something to read.
 * What each command does is in commands.c.
 */
#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <time.h>
#include "server.h"
#include "commands.h"
#include "match.h"
#include "storage.h"

/* ---------- helpers used by commands.c ---------- */

int client_logged_in(const Client *c)
{
    return c->name[0] != '\0';
}

void server_send(Client *c, const char *fmt, ...)
{
    if (c->sock == INVALID_SOCKET)
        return;
    char buf[BUF_SIZE];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    /* If sending fails the client is gone: select() will report it
     * and we clean up there, not in the middle of a command. */
    net_send_line(c->sock, buf);
}

void server_send_lines(Client *c, const char *text)
{
    const char *p = text;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        server_send(c, "%.*s", (int)len, p);
        p += len + (nl ? 1 : 0);
    }
}

void server_send_block(Client *c, const char *header, const char *text)
{
    server_send(c, "%s", header);
    server_send_lines(c, text);
    server_send(c, "END");
}

void server_save_profiles(Server *s)
{
    if (storage_save_profiles(&s->profiles) != 0)
        printf("[!] could not save profiles to %s\n", PROFILES_FILE);
}

Client *server_find_by_name(Server *s, const char *name)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Client *c = &s->clients[i];
        if (c->sock != INVALID_SOCKET && client_logged_in(c)
            && strcasecmp(c->name, name) == 0)
            return c;
    }
    return NULL;
}

void server_disconnect(Server *s, Client *c)
{
    if (c->sock == INVALID_SOCKET)
        return;
    printf("[-] %s disconnected\n", client_logged_in(c) ? c->name : "(not logged in)");

    if (client_logged_in(c)) {
        /* Cancel challenges other players sent to this client */
        for (int i = 0; i < MAX_CLIENTS; i++) {
            Client *o = &s->clients[i];
            if (o != c && o->sock != INVALID_SOCKET
                && strcasecmp(o->challenge_to, c->name) == 0) {
                o->challenge_to[0] = '\0';
                server_send(o, "INFO %s left, your challenge was cancelled", c->name);
            }
        }
        /* Leaving in the middle of a game = losing it */
        if (c->match != NULL)
            match_forfeit(s, c, "disconnected");
        /* A spectator who leaves just stops watching */
        match_remove_spectator(c);
    }

    close(c->sock);
    c->sock = INVALID_SOCKET;
    c->name[0] = '\0';
    c->in.len = 0;
}

/* ---------- network events ---------- */

static void accept_client(Server *s)
{
    struct sockaddr_in addr;
    socklen_t len = sizeof addr;
    SOCKET cs = accept(s->listen_sock, (struct sockaddr *)&addr, &len);
    if (cs == INVALID_SOCKET) {
        perror("accept()");
        return;
    }

    Client *slot = NULL;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (s->clients[i].sock == INVALID_SOCKET) {
            slot = &s->clients[i];
            break;
        }
    }
    if (slot == NULL) {
        net_send_line(cs, "ERR server full");
        close(cs);
        return;
    }

    memset(slot, 0, sizeof *slot);
    slot->sock = cs;
    printf("[+] new connection from %s\n", inet_ntoa(addr.sin_addr));
    server_send(slot, "INFO welcome to the Awale server - please LOGIN <name> (HELP for commands)");
}

static void read_from_client(Server *s, Client *c)
{
    if (linebuf_fill(c->sock, &c->in) <= 0) {
        server_disconnect(s, c);
        return;
    }

    /* Process every complete line we received (there may be several) */
    char line[BUF_SIZE];
    while (c->sock != INVALID_SOCKET && linebuf_next(&c->in, line, sizeof line)) {
        printf("[%s] %s\n", client_logged_in(c) ? c->name : "?", line);
        command_handle(s, c, line);
    }
}

static void run(Server *s)
{
    char line[BUF_SIZE];

    while (s->running) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(STDIN_FILENO, &fds);
        FD_SET(s->listen_sock, &fds);
        int max = s->listen_sock;

        for (int i = 0; i < MAX_CLIENTS; i++) {
            SOCKET cs = s->clients[i].sock;
            if (cs != INVALID_SOCKET) {
                FD_SET(cs, &fds);
                if (cs > max)
                    max = cs;
            }
        }

        if (select(max + 1, &fds, NULL, NULL, NULL) < 0) {
            if (errno == EINTR)
                continue;
            perror("select()");
            break;
        }

        /* Keyboard on the server: "quit" stops it */
        if (FD_ISSET(STDIN_FILENO, &fds)) {
            if (fgets(line, sizeof line, stdin) == NULL || strncmp(line, "quit", 4) == 0)
                s->running = 0;
            else
                printf("Type 'quit' to stop the server.\n");
        }

        if (FD_ISSET(s->listen_sock, &fds))
            accept_client(s);

        for (int i = 0; i < MAX_CLIENTS; i++) {
            Client *c = &s->clients[i];
            if (c->sock != INVALID_SOCKET && FD_ISSET(c->sock, &fds))
                read_from_client(s, c);
        }
    }
}

int main(int argc, char **argv)
{
    int port = (argc > 1) ? atoi(argv[1]) : PORT;
    static Server s;   /* static: too big to put on the stack comfortably */

    signal(SIGPIPE, SIG_IGN);   /* a client vanishing must not kill the server */
    srand((unsigned)time(NULL)); /* for the random choice of the first player */

    for (int i = 0; i < MAX_CLIENTS; i++)
        s.clients[i].sock = INVALID_SOCKET;

    /* Load what was saved by previous runs */
    if (storage_init() != 0)
        return EXIT_FAILURE;
    int n_profiles = storage_load_profiles(&s.profiles);
    s.next_match_id = storage_max_game_id();   /* new games continue the numbering */
    printf("Loaded %d profile(s) and %d saved game(s) from %s/\n",
           n_profiles, s.next_match_id, DATA_DIR);

    s.listen_sock = net_listen(port);
    if (s.listen_sock == INVALID_SOCKET)
        return EXIT_FAILURE;
    s.running = 1;

    printf("Awale server listening on port %d (type 'quit' to stop)\n", port);
    run(&s);

    for (int i = 0; i < MAX_CLIENTS; i++)
        if (s.clients[i].sock != INVALID_SOCKET)
            close(s.clients[i].sock);
    close(s.listen_sock);
    server_save_profiles(&s);
    printf("Server stopped.\n");
    return EXIT_SUCCESS;
}
