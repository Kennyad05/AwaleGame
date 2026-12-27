#ifndef MATCH_H
#define MATCH_H

/*
 * A match = two connected players + spectators + one AwaleGame.
 * awale.c knows the rules; this file knows who is in the match and who must
 * be told what. Everything sent to a match goes through match_broadcast() and
 * match_send_board(), so players and spectators always see the same thing.
 */

#include "server.h"

/* Create a match between a and b (random first player). NULL if the server is full. */
Match *match_start(Server *s, Client *a, Client *b);

/* Find an ongoing match by its id, or NULL. */
Match *match_find(Server *s, int id);

/* Play pit (1-6) for client c. Sends OK/ERR to c and updates everyone. */
void match_play(Server *s, Client *c, int pit);

/* c gives up (or disconnected): the opponent wins. reason is shown to everyone. */
void match_forfeit(Server *s, Client *c, const char *reason);

/* Send the board to one client, or to everyone in the match if to == NULL. */
void match_send_board(Match *m, Client *to);

/* Send a line to players and spectators, printf-style. */
void match_broadcast(Match *m, const char *fmt, ...);

/* Make c a spectator of m (leaves any other game c was watching).
 * Returns 0 on success, -1 if there is no room left. */
int match_add_spectator(Match *m, Client *c);

/* Stop c from watching whatever it is watching (does nothing if not watching). */
void match_remove_spectator(Client *c);

/* 1 if c may watch m: players in private mode only accept their friends. */
int match_can_watch(const Match *m, const Client *c);

/* 1 if at least one player of m is in private mode. */
int match_is_private(const Match *m);

/* Remove spectators who are no longer allowed (after PRIVATE ON / FRIEND DEL). */
void match_enforce_privacy(Match *m);

/* Number of spectators of m. */
int match_spectator_count(const Match *m);

#endif
