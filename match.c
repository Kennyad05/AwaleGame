#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "match.h"
#include "storage.h"

static const char *player_name(const Match *m, int side)
{
    return m->players[side] ? m->players[side]->name : "?";
}

void match_broadcast(Match *m, const char *fmt, ...)
{
    char buf[BUF_SIZE];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);

    for (int side = 0; side < 2; side++)
        if (m->players[side])
            server_send(m->players[side], "%s", buf);
    for (int i = 0; i < MAX_SPECTATORS; i++)
        if (m->spectators[i])
            server_send(m->spectators[i], "%s", buf);
}

/* Send the board as: BOARD <id> / one line per board line / END */
static void send_board_to(Match *m, Client *c, const char *view)
{
    char header[32];
    snprintf(header, sizeof header, "BOARD %d", m->id);
    server_send_block(c, header, view);
}

void match_send_board(Match *m, Client *to)
{
    const char *names[2] = { player_name(m, 0), player_name(m, 1) };
    char view[1024];
    awale_render(&m->game, names, view, sizeof view);

    for (int side = 0; side < 2; side++) {
        Client *c = m->players[side];
        if (c == NULL || (to != NULL && to != c))
            continue;
        send_board_to(m, c, view);
        if (m->game.status == GAME_ONGOING && m->game.current == side)
            server_send(c, "INFO your turn: MOVE <1-6>");
    }
    for (int i = 0; i < MAX_SPECTATORS; i++) {
        Client *c = m->spectators[i];
        if (c != NULL && (to == NULL || to == c))
            send_board_to(m, c, view);
    }
}

Match *match_find(Server *s, int id)
{
    if (id <= 0)
        return NULL;
    for (int i = 0; i < MAX_MATCHES; i++)
        if (s->matches[i].id == id)
            return &s->matches[i];
    return NULL;
}

int match_can_watch(const Match *m, const Client *c)
{
    for (int side = 0; side < 2; side++) {
        const Profile *p = m->players[side]->profile;
        if (p->private_mode && !profile_is_friend(p, c->name))
            return 0;
    }
    return 1;
}

int match_is_private(const Match *m)
{
    return m->players[0]->profile->private_mode || m->players[1]->profile->private_mode;
}

void match_enforce_privacy(Match *m)
{
    for (int i = 0; i < MAX_SPECTATORS; i++) {
        Client *c = m->spectators[i];
        if (c != NULL && !match_can_watch(m, c)) {
            server_send(c, "INFO game %d is now private, you can no longer watch it", m->id);
            match_remove_spectator(c);
        }
    }
}

int match_spectator_count(const Match *m)
{
    int n = 0;
    for (int i = 0; i < MAX_SPECTATORS; i++)
        if (m->spectators[i])
            n++;
    return n;
}

int match_add_spectator(Match *m, Client *c)
{
    int free_place = -1;
    for (int i = 0; i < MAX_SPECTATORS; i++) {
        if (m->spectators[i] == NULL) {
            free_place = i;
            break;
        }
    }
    if (free_place < 0)
        return -1;

    match_remove_spectator(c);   /* a client watches one game at a time */
    m->spectators[free_place] = c;
    c->watching = m;

    match_broadcast(m, "INFO %s is now watching game %d", c->name, m->id);
    server_send(c, "EVENT WATCH %d %s %s", m->id, player_name(m, 0), player_name(m, 1));
    match_send_board(m, c);
    return 0;
}

void match_remove_spectator(Client *c)
{
    Match *m = c->watching;
    if (m == NULL)
        return;
    for (int i = 0; i < MAX_SPECTATORS; i++)
        if (m->spectators[i] == c)
            m->spectators[i] = NULL;
    c->watching = NULL;
    match_broadcast(m, "INFO %s stopped watching game %d", c->name, m->id);
}

/* Write the finished game to data/games.txt so it can be replayed later */
static void match_save(Match *m, const char *reason)
{
    const AwaleGame *g = &m->game;
    GameRecord r;
    memset(&r, 0, sizeof r);
    r.id = m->id;
    for (int side = 0; side < 2; side++) {
        strcpy(r.players[side], player_name(m, side));
        r.score[side] = g->score[side];
    }
    r.first = m->first;
    strcpy(r.winner, (g->winner < 0) ? "draw" : player_name(m, g->winner));
    strncpy(r.reason, reason, sizeof r.reason - 1);
    r.when = (long)time(NULL);
    r.n_moves = g->n_moves;
    memcpy(r.moves, g->history, sizeof(int) * (size_t)g->n_moves);

    if (storage_append_game(&r) == 0)
        match_broadcast(m, "INFO game %d saved - REPLAY %d to review it", m->id, m->id);
    else
        printf("[!] could not save game %d to %s\n", m->id, GAMES_FILE);
}

/* The game is over: tell everyone, save it, free the players and the slot.
 * reason: "normal", "forfeit" or "disconnect". */
static void match_end(Server *s, Match *m, const char *reason)
{
    (void)s;   /* will be used to update rankings */
    const AwaleGame *g = &m->game;
    const char *winner = (g->winner < 0) ? "draw" : player_name(m, g->winner);

    match_broadcast(m, "EVENT END %d %s %d %d", m->id, winner, g->score[0], g->score[1]);
    printf("[G] match %d ended: %s %d - %d %s (winner: %s)\n", m->id,
           player_name(m, 0), g->score[0], g->score[1], player_name(m, 1), winner);
    match_save(m, reason);

    for (int side = 0; side < 2; side++)
        if (m->players[side])
            m->players[side]->match = NULL;
    for (int i = 0; i < MAX_SPECTATORS; i++) {
        if (m->spectators[i]) {
            m->spectators[i]->watching = NULL;
            m->spectators[i] = NULL;
        }
    }
    m->id = 0;   /* slot is free again */
}

Match *match_start(Server *s, Client *a, Client *b)
{
    Match *m = NULL;
    for (int i = 0; i < MAX_MATCHES; i++) {
        if (s->matches[i].id == 0) {
            m = &s->matches[i];
            break;
        }
    }
    if (m == NULL)
        return NULL;

    /* A player can't watch another game while playing */
    match_remove_spectator(a);
    match_remove_spectator(b);

    memset(m, 0, sizeof *m);
    m->id = ++s->next_match_id;
    m->players[0] = a;
    m->players[1] = b;
    a->match = m;  a->side = 0;
    b->match = m;  b->side = 1;
    m->first = rand() % 2;              /* the server picks who starts */
    awale_init(&m->game, m->first);

    printf("[G] match %d started: %s vs %s, %s starts\n", m->id,
           a->name, b->name, player_name(m, m->game.current));
    match_broadcast(m, "EVENT START %d %s %s %s", m->id, a->name, b->name,
                    player_name(m, m->game.current));
    server_send(a, "INFO you play the BOTTOM row, your pits are numbered 1-6 left to right");
    server_send(b, "INFO you play the TOP row, your pits are numbered 1-6 right to left");
    match_send_board(m, NULL);
    return m;
}

void match_play(Server *s, Client *c, int pit)
{
    Match *m = c->match;
    if (m == NULL) {
        server_send(c, "ERR you are not in a game");
        return;
    }
    if (m->game.current != c->side) {
        server_send(c, "ERR not your turn");
        return;
    }

    /* The server checks the move with the Step 0 rules engine */
    MoveResult r = awale_play(&m->game, pit - 1);
    if (r != MOVE_OK) {
        server_send(c, "ERR %s", awale_move_error(r));
        return;
    }

    server_send(c, "OK move played");
    match_broadcast(m, "EVENT MOVE %d %s %d", m->id, c->name, pit);
    if (m->game.last_capture > 0)
        match_broadcast(m, "INFO %s captured %d seed(s)", c->name, m->game.last_capture);
    match_send_board(m, NULL);

    if (m->game.status == GAME_OVER)
        match_end(s, m, "normal");
}

void match_forfeit(Server *s, Client *c, const char *reason)
{
    Match *m = c->match;
    if (m == NULL)
        return;
    m->game.status = GAME_OVER;
    m->game.winner = 1 - c->side;
    match_broadcast(m, "INFO %s %s - %s wins by forfeit",
                    c->name, reason, player_name(m, 1 - c->side));
    match_end(s, m, strcmp(reason, "disconnected") == 0 ? "disconnect" : "forfeit");
}
