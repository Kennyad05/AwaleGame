#ifndef SERVER_H
#define SERVER_H

#include "common.h"
#include "net.h"
#include "awale.h"
#include "profile.h"

#define MAX_CLIENTS 100
#define MAX_MATCHES 50
#define MAX_SPECTATORS 10   /* per match */

struct Match;

/* One connected client. A slot with sock == INVALID_SOCKET is free. */
typedef struct {
    SOCKET sock;
    char name[MAX_NAME + 1];          /* empty string until LOGIN */
    LineBuffer in;                    /* bytes received but not yet processed */
    char challenge_to[MAX_NAME + 1];  /* pending challenge sent by this client ("" = none) */
    struct Match *match;              /* current match, or NULL */
    int side;                         /* 0 or 1: which side of the board in that match */
    struct Match *watching;           /* match this client spectates, or NULL */
    Profile *profile;                 /* bio, friends, private mode (set at LOGIN) */
} Client;

/* A match between two clients. A slot with id == 0 is free. */
typedef struct Match {
    int id;
    Client *players[2];                   /* players[0] = bottom row, players[1] = top row */
    Client *spectators[MAX_SPECTATORS];   /* NULL = empty place */
    AwaleGame game;                       /* the rules engine from Step 0 */
    int first;                            /* side that played first (needed for replays) */
} Match;

/* Everything the server knows. */
typedef struct {
    SOCKET listen_sock;
    Client clients[MAX_CLIENTS];
    Match matches[MAX_MATCHES];
    ProfileTable profiles;            /* one per username ever logged in */
    int next_match_id;
    int running;
} Server;

/* Send one line to a client, printf-style (the '\n' is added for you). */
void server_send(Client *c, const char *fmt, ...);

/* Send a multi-line text, one protocol line per text line. */
void server_send_lines(Client *c, const char *text);

/* Same, framed as: header line, the text, then END. */
void server_send_block(Client *c, const char *header, const char *text);

/* Save all profiles to disk (call after any change to a profile). */
void server_save_profiles(Server *s);

/* Find a logged-in client by username (case-insensitive), or NULL. */
Client *server_find_by_name(Server *s, const char *name);

/* 1 if the client has done LOGIN. */
int client_logged_in(const Client *c);

/* Close a client's connection, clean up its challenges/match, free its slot. */
void server_disconnect(Server *s, Client *c);

#endif
