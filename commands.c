/*
 * All protocol commands live here (see PROTOCOL.md).
 *
 * To add a feature: write a handler function, then add one line to the
 * COMMANDS table. Nothing else in the server needs to change.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "commands.h"
#include <time.h>
#include "match.h"
#include "storage.h"

typedef void (*Handler)(Server *s, Client *c, char *args);

typedef struct {
    const char *name;
    const char *usage;
    const char *help;
    int need_login;     /* 1 = only allowed after LOGIN */
    Handler fn;         /* NULL = extra HELP line for a sub-command (e.g. BIO ADD),
                           which is handled by the main command's function */
} Command;

static void cmd_login(Server *s, Client *c, char *args);
static void cmd_list(Server *s, Client *c, char *args);
static void cmd_msg(Server *s, Client *c, char *args);
static void cmd_all(Server *s, Client *c, char *args);
static void cmd_challenge(Server *s, Client *c, char *args);
static void cmd_accept(Server *s, Client *c, char *args);
static void cmd_refuse(Server *s, Client *c, char *args);
static void cmd_move(Server *s, Client *c, char *args);
static void cmd_forfeit(Server *s, Client *c, char *args);
static void cmd_board(Server *s, Client *c, char *args);
static void cmd_say(Server *s, Client *c, char *args);
static void cmd_games(Server *s, Client *c, char *args);
static void cmd_watch(Server *s, Client *c, char *args);
static void cmd_unwatch(Server *s, Client *c, char *args);
static void cmd_bio(Server *s, Client *c, char *args);
static void cmd_friend(Server *s, Client *c, char *args);
static void cmd_private(Server *s, Client *c, char *args);
static void cmd_history(Server *s, Client *c, char *args);
static void cmd_replay(Server *s, Client *c, char *args);
static void cmd_help(Server *s, Client *c, char *args);
static void cmd_quit(Server *s, Client *c, char *args);

static const Command COMMANDS[] = {
    { "LOGIN",     "LOGIN <name>",      "register with a username",     0, cmd_login     },
    { "LIST",      "LIST",              "list online users",            1, cmd_list      },
    { "MSG",       "MSG <name> <text>", "private message to a user",    1, cmd_msg       },
    { "ALL",       "ALL <text>",        "message to everyone online",   1, cmd_all       },
    { "SAY",       "SAY <text>",        "chat in the game you play or watch", 1, cmd_say   },
    { "CHALLENGE", "CHALLENGE <name>",  "challenge a player to a game", 1, cmd_challenge },
    { "ACCEPT",    "ACCEPT <name>",     "accept a challenge",           1, cmd_accept    },
    { "REFUSE",    "REFUSE <name>",     "refuse a challenge",           1, cmd_refuse    },
    { "MOVE",      "MOVE <1-6>",        "play a pit in your game",      1, cmd_move      },
    { "BOARD",     "BOARD",             "show the board again",         1, cmd_board     },
    { "FORFEIT",   "FORFEIT",           "give up your current game",    1, cmd_forfeit   },
    { "GAMES",     "GAMES",             "list games in progress",       1, cmd_games     },
    { "WATCH",     "WATCH <game_id>",   "watch a game as a spectator",  1, cmd_watch     },
    { "UNWATCH",   "UNWATCH",           "stop watching",                1, cmd_unwatch   },
    { "BIO",       "BIO [<name>]",      "show a bio (yours if no name)",              1, cmd_bio     },
    { "BIO ADD",   "BIO ADD <text>",    "add a line to your bio (max 10)",            1, NULL        },
    { "BIO CLEAR", "BIO CLEAR",         "erase your bio",                             1, NULL        },
    { "FRIEND",    "FRIEND [LIST]",     "show your friends",                          1, cmd_friend  },
    { "FRIEND ADD","FRIEND ADD <name>", "add a friend (may watch your private games)",1, NULL        },
    { "FRIEND DEL","FRIEND DEL <name>", "remove a friend",                            1, NULL        },
    { "PRIVATE",   "PRIVATE [ON|OFF]",  "only friends can watch your games",          1, cmd_private },
    { "HISTORY",   "HISTORY [<name>]",  "saved games of a player (yours if no name)", 1, cmd_history },
    { "REPLAY",    "REPLAY <id> [<n>]", "review a saved game (board after move n)",   1, cmd_replay  },
    { "HELP",      "HELP",              "show this list",               0, cmd_help      },
    { "QUIT",      "QUIT",              "disconnect",                   0, cmd_quit      },
};
#define N_COMMANDS (sizeof COMMANDS / sizeof COMMANDS[0])

/* ---------- parsing ---------- */

/*
 * Cut the next word out of *p and return it; *p then points to the rest
 * of the line (leading spaces skipped). Returns NULL if nothing is left.
 */
static char *next_word(char **p)
{
    char *s = *p;
    while (*s == ' ')
        s++;
    if (*s == '\0') {
        *p = s;
        return NULL;
    }
    char *start = s;
    while (*s != '\0' && *s != ' ')
        s++;
    if (*s != '\0')
        *s++ = '\0';
    while (*s == ' ')
        s++;
    *p = s;
    return start;
}

void command_handle(Server *s, Client *c, char *line)
{
    char *rest = line;
    char *word = next_word(&rest);
    if (word == NULL)
        return;   /* empty line: ignore */

    for (size_t i = 0; i < N_COMMANDS; i++) {
        if (COMMANDS[i].fn != NULL && strcasecmp(word, COMMANDS[i].name) == 0) {
            if (COMMANDS[i].need_login && !client_logged_in(c)) {
                server_send(c, "ERR please LOGIN <name> first");
                return;
            }
            COMMANDS[i].fn(s, c, rest);
            return;
        }
    }
    server_send(c, "ERR unknown command '%s' (type HELP)", word);
}

static int valid_name(const char *n)
{
    size_t len = strlen(n);
    if (len == 0 || len > MAX_NAME)
        return 0;
    for (; *n; n++)
        if (!isalnum((unsigned char)*n) && *n != '_')
            return 0;
    return 1;
}

/* ---------- commands ---------- */

static void cmd_login(Server *s, Client *c, char *args)
{
    if (client_logged_in(c)) {
        server_send(c, "ERR already logged in as %s", c->name);
        return;
    }
    char *name = next_word(&args);
    if (name == NULL || *args != '\0') {
        server_send(c, "ERR usage: LOGIN <name>");
        return;
    }
    if (!valid_name(name)) {
        server_send(c, "ERR invalid name (1-%d letters, digits or _)", MAX_NAME);
        return;
    }
    if (server_find_by_name(s, name) != NULL) {
        server_send(c, "ERR name '%s' is already taken", name);
        return;
    }
    int returning = profile_find(&s->profiles, name) != NULL;
    Profile *p = profile_get_or_create(&s->profiles, name);
    if (p == NULL) {
        server_send(c, "ERR too many users registered on this server");
        return;
    }
    strcpy(c->name, p->name);   /* keep the spelling used at first login */
    c->profile = p;
    if (!returning)
        server_save_profiles(s);   /* remember this new user across restarts */
    printf("[*] %s logged in\n", c->name);
    server_send(c, "OK welcome %s%s", returning ? "back " : "", c->name);
}

static void cmd_list(Server *s, Client *c, char *args)
{
    (void)args;
    server_send(c, "LIST online users:");
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Client *o = &s->clients[i];
        if (o->sock == INVALID_SOCKET || !client_logged_in(o))
            continue;
        if (o->match != NULL)
            server_send(c, "  %s%s - playing vs %s (game %d)", o->name, o == c ? " (you)" : "",
                        o->match->players[1 - o->side]->name, o->match->id);
        else if (o->watching != NULL)
            server_send(c, "  %s%s - watching game %d", o->name, o == c ? " (you)" : "",
                        o->watching->id);
        else
            server_send(c, "  %s%s - idle", o->name, o == c ? " (you)" : "");
    }
    server_send(c, "END");
}

static void cmd_msg(Server *s, Client *c, char *args)
{
    char *to = next_word(&args);
    if (to == NULL || *args == '\0') {
        server_send(c, "ERR usage: MSG <name> <text>");
        return;
    }
    Client *dest = server_find_by_name(s, to);
    if (dest == NULL) {
        server_send(c, "ERR no user '%s' online", to);
        return;
    }
    if (dest == c) {
        server_send(c, "ERR you can't message yourself");
        return;
    }
    server_send(dest, "PM %s %s", c->name, args);
    server_send(c, "OK message sent to %s", dest->name);
}

static void cmd_all(Server *s, Client *c, char *args)
{
    if (*args == '\0') {
        server_send(c, "ERR usage: ALL <text>");
        return;
    }
    int count = 0;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Client *o = &s->clients[i];
        if (o != c && o->sock != INVALID_SOCKET && client_logged_in(o)) {
            server_send(o, "BROADCAST %s %s", c->name, args);
            count++;
        }
    }
    server_send(c, "OK sent to %d user(s)", count);
}

/*
 * In-game chat: goes to both players and all spectators of the game you are
 * playing or watching. Spectators' messages are tagged so players know.
 */
static void cmd_say(Server *s, Client *c, char *args)
{
    (void)s;
    Match *m = c->match ? c->match : c->watching;
    if (m == NULL) {
        server_send(c, "ERR you are not in a game (use MSG or ALL outside a game)");
        return;
    }
    if (*args == '\0') {
        server_send(c, "ERR usage: SAY <text>");
        return;
    }
    if (c->match != NULL)
        match_broadcast(m, "CHAT %s %s", c->name, args);
    else
        match_broadcast(m, "CHAT %s(spectator) %s", c->name, args);
    printf("[G] chat in game %d: %s: %s\n", m->id, c->name, args);
}

/* ---------- games ---------- */

static void cmd_challenge(Server *s, Client *c, char *args)
{
    char *name = next_word(&args);
    if (name == NULL || *args != '\0') {
        server_send(c, "ERR usage: CHALLENGE <name>");
        return;
    }
    Client *t = server_find_by_name(s, name);
    if (t == NULL) {
        server_send(c, "ERR no user '%s' online", name);
        return;
    }
    if (t == c) {
        server_send(c, "ERR you can't challenge yourself");
        return;
    }
    if (c->match != NULL) {
        server_send(c, "ERR you are already in a game");
        return;
    }
    if (t->match != NULL) {
        server_send(c, "ERR %s is already in a game", t->name);
        return;
    }

    /* One pending challenge per player: a new one replaces the old one */
    strcpy(c->challenge_to, t->name);
    server_send(t, "EVENT CHALLENGE %s", c->name);
    server_send(t, "INFO %s challenges you! Type ACCEPT %s or REFUSE %s", c->name, c->name, c->name);
    server_send(c, "OK challenge sent to %s, waiting for an answer", t->name);
}

/* Find the client who challenged c, by name. Sends ERR and returns NULL if none. */
static Client *find_challenger(Server *s, Client *c, char *args)
{
    char *name = next_word(&args);
    if (name == NULL || *args != '\0') {
        server_send(c, "ERR usage: ACCEPT <name> / REFUSE <name>");
        return NULL;
    }
    Client *a = server_find_by_name(s, name);
    if (a == NULL || strcasecmp(a->challenge_to, c->name) != 0) {
        server_send(c, "ERR no pending challenge from '%s'", name);
        return NULL;
    }
    return a;
}

static void cmd_accept(Server *s, Client *c, char *args)
{
    Client *a = find_challenger(s, c, args);
    if (a == NULL)
        return;
    if (c->match != NULL) {
        server_send(c, "ERR you are already in a game");
        return;
    }
    if (a->match != NULL) {
        server_send(c, "ERR %s is already in a game", a->name);
        return;
    }

    a->challenge_to[0] = '\0';
    c->challenge_to[0] = '\0';
    server_send(c, "OK challenge accepted");
    if (match_start(s, a, c) == NULL) {
        server_send(c, "ERR too many games on the server, try again later");
        server_send(a, "ERR too many games on the server, try again later");
    }
}

static void cmd_refuse(Server *s, Client *c, char *args)
{
    Client *a = find_challenger(s, c, args);
    if (a == NULL)
        return;
    a->challenge_to[0] = '\0';
    server_send(a, "EVENT REFUSED %s", c->name);
    server_send(c, "OK challenge refused");
}

static void cmd_move(Server *s, Client *c, char *args)
{
    char *end;
    long pit = strtol(args, &end, 10);
    if (end == args || *end != '\0') {
        server_send(c, "ERR usage: MOVE <1-6>");
        return;
    }
    match_play(s, c, (int)pit);
}

static void cmd_board(Server *s, Client *c, char *args)
{
    (void)s;
    (void)args;
    Match *m = c->match ? c->match : c->watching;
    if (m == NULL) {
        server_send(c, "ERR you are not playing or watching a game");
        return;
    }
    match_send_board(m, c);
}

/* ---------- spectators ---------- */

static void cmd_games(Server *s, Client *c, char *args)
{
    (void)args;
    int count = 0;
    server_send(c, "GAMES in progress:");
    for (int i = 0; i < MAX_MATCHES; i++) {
        Match *m = &s->matches[i];
        if (m->id == 0)
            continue;
        const AwaleGame *g = &m->game;
        server_send(c, "  game %d: %s (%d) vs %s (%d) - %s to play - %d spectator(s)%s",
                    m->id, m->players[0]->name, g->score[0],
                    m->players[1]->name, g->score[1],
                    m->players[g->current]->name, match_spectator_count(m),
                    match_is_private(m) ? " - PRIVATE" : "");
        count++;
    }
    if (count == 0)
        server_send(c, "  (none)");
    server_send(c, "END");
}

static void cmd_watch(Server *s, Client *c, char *args)
{
    char *end;
    long id = strtol(args, &end, 10);
    if (end == args || *end != '\0') {
        server_send(c, "ERR usage: WATCH <game_id> (see GAMES)");
        return;
    }
    if (c->match != NULL) {
        server_send(c, "ERR you can't watch while playing");
        return;
    }
    Match *m = match_find(s, (int)id);
    if (m == NULL) {
        server_send(c, "ERR no game %ld in progress (see GAMES)", id);
        return;
    }
    if (m == c->watching) {
        server_send(c, "ERR you are already watching game %d", m->id);
        return;
    }
    if (!match_can_watch(m, c)) {
        server_send(c, "ERR game %d is private: only the players' friends can watch", m->id);
        return;
    }
    if (match_add_spectator(m, c) < 0) {
        server_send(c, "ERR game %d already has %d spectators", m->id, MAX_SPECTATORS);
        return;
    }
    server_send(c, "OK watching game %d (UNWATCH to stop)", m->id);
}

static void cmd_unwatch(Server *s, Client *c, char *args)
{
    (void)s;
    (void)args;
    if (c->watching == NULL) {
        server_send(c, "ERR you are not watching a game");
        return;
    }
    match_remove_spectator(c);
    server_send(c, "OK stopped watching");
}

static void cmd_forfeit(Server *s, Client *c, char *args)
{
    (void)args;
    if (c->match == NULL) {
        server_send(c, "ERR you are not in a game");
        return;
    }
    server_send(c, "OK you gave up");
    match_forfeit(s, c, "gave up");
}

/* ---------- profile: bio, friends, private mode ---------- */

static void show_bio(Server *s, Client *c, const char *name)
{
    Profile *p = profile_find(&s->profiles, name);
    if (p == NULL) {
        server_send(c, "ERR no user '%s' (never logged in)", name);
        return;
    }
    server_send(c, "BIO of %s (%s%s):", p->name,
                server_find_by_name(s, p->name) ? "online" : "offline",
                p->private_mode ? ", private mode" : "");
    if (p->bio_lines == 0)
        server_send(c, "  (empty bio)");
    for (int i = 0; i < p->bio_lines; i++)
        server_send(c, "  %s", p->bio[i]);
    server_send(c, "END");
}

/* BIO | BIO <name> | BIO ADD <text> | BIO CLEAR */
static void cmd_bio(Server *s, Client *c, char *args)
{
    char *sub = next_word(&args);
    if (sub == NULL) {
        show_bio(s, c, c->name);
    } else if (strcasecmp(sub, "ADD") == 0) {
        if (*args == '\0') {
            server_send(c, "ERR usage: BIO ADD <text>");
            return;
        }
        switch (profile_add_bio_line(c->profile, args)) {
        case 0:
            server_save_profiles(s);
            server_send(c, "OK bio line %d/%d added", c->profile->bio_lines, BIO_LINES);
            break;
        case -1:
            server_send(c, "ERR your bio is full (%d lines), use BIO CLEAR", BIO_LINES);
            break;
        case -2:
            server_send(c, "ERR line too long (max %d characters)", BIO_LINE_LEN);
            break;
        default:
            server_send(c, "ERR only plain ASCII characters are allowed");
        }
    } else if (strcasecmp(sub, "CLEAR") == 0 && *args == '\0') {
        profile_clear_bio(c->profile);
        server_save_profiles(s);
        server_send(c, "OK bio cleared");
    } else if (*args == '\0') {
        show_bio(s, c, sub);
    } else {
        server_send(c, "ERR usage: BIO [<name>] | BIO ADD <text> | BIO CLEAR");
    }
}

/* FRIEND | FRIEND LIST | FRIEND ADD <name> | FRIEND DEL <name> */
static void cmd_friend(Server *s, Client *c, char *args)
{
    Profile *me = c->profile;
    char *sub = next_word(&args);

    if (sub == NULL || (strcasecmp(sub, "LIST") == 0 && *args == '\0')) {
        server_send(c, "FRIENDS (%d/%d):", me->n_friends, MAX_FRIENDS);
        if (me->n_friends == 0)
            server_send(c, "  (none)");
        for (int i = 0; i < me->n_friends; i++)
            server_send(c, "  %s (%s)", me->friends[i],
                        server_find_by_name(s, me->friends[i]) ? "online" : "offline");
        server_send(c, "END");
        return;
    }

    char *name = next_word(&args);
    if (name == NULL || *args != '\0') {
        server_send(c, "ERR usage: FRIEND [LIST] | FRIEND ADD <name> | FRIEND DEL <name>");
        return;
    }

    if (strcasecmp(sub, "ADD") == 0) {
        Profile *f = profile_find(&s->profiles, name);
        if (f == NULL) {
            server_send(c, "ERR no user '%s' (never logged in)", name);
            return;
        }
        if (f == me) {
            server_send(c, "ERR you can't be your own friend");
            return;
        }
        int r = profile_add_friend(me, f->name);
        if (r == -1) {
            server_send(c, "ERR %s is already your friend", f->name);
        } else if (r == -2) {
            server_send(c, "ERR friend list full (%d)", MAX_FRIENDS);
        } else {
            server_save_profiles(s);
            server_send(c, "OK %s added to your friends", f->name);
            Client *fc = server_find_by_name(s, f->name);
            if (fc != NULL)
                server_send(fc, "INFO %s added you as a friend", c->name);
        }
    } else if (strcasecmp(sub, "DEL") == 0) {
        if (profile_remove_friend(me, name) < 0) {
            server_send(c, "ERR %s is not in your friends", name);
            return;
        }
        server_save_profiles(s);
        server_send(c, "OK %s removed from your friends", name);
        if (c->match != NULL)
            match_enforce_privacy(c->match);   /* they may have to stop watching */
    } else {
        server_send(c, "ERR usage: FRIEND [LIST] | FRIEND ADD <name> | FRIEND DEL <name>");
    }
}

/* PRIVATE | PRIVATE ON | PRIVATE OFF */
static void cmd_private(Server *s, Client *c, char *args)
{
    (void)s;
    char *sub = next_word(&args);
    if (sub == NULL) {
        server_send(c, "OK private mode is %s", c->profile->private_mode ? "ON" : "OFF");
    } else if (strcasecmp(sub, "ON") == 0 && *args == '\0') {
        c->profile->private_mode = 1;
        server_save_profiles(s);
        server_send(c, "OK private mode ON: only your friends can watch your games");
        if (c->match != NULL)
            match_enforce_privacy(c->match);   /* kick non-friend spectators now */
    } else if (strcasecmp(sub, "OFF") == 0 && *args == '\0') {
        c->profile->private_mode = 0;
        server_save_profiles(s);
        server_send(c, "OK private mode OFF: anyone can watch your games");
    } else {
        server_send(c, "ERR usage: PRIVATE [ON|OFF]");
    }
}

/* ---------- saved games: history and replay ---------- */

/*
 * Private mode also protects saved games: a player in private mode only lets
 * their friends (and their opponent) review their games.
 */
static int can_view_record(Server *s, const GameRecord *g, const Client *viewer)
{
    for (int side = 0; side < 2; side++)
        if (strcasecmp(g->players[side], viewer->name) == 0)
            return 1;   /* players can always see their own games */
    for (int side = 0; side < 2; side++) {
        Profile *p = profile_find(&s->profiles, g->players[side]);
        if (p != NULL && p->private_mode && !profile_is_friend(p, viewer->name))
            return 0;
    }
    return 1;
}

static void format_date(long when, char *buf, size_t size)
{
    time_t t = (time_t)when;
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(buf, size, "%Y-%m-%d %H:%M", &tm);
}

/* How the game ended, as a suffix: "", " by forfeit", " (opponent disconnected)" */
static const char *reason_text(const GameRecord *g)
{
    if (strcmp(g->reason, "forfeit") == 0)    return " by forfeit";
    if (strcmp(g->reason, "disconnect") == 0) return " (opponent disconnected)";
    return "";
}

#define HISTORY_MAX 20   /* show only the most recent games */

typedef struct {
    Server *s;
    Client *viewer;
    const char *name;                 /* whose games we list */
    char lines[HISTORY_MAX][160];     /* circular buffer of the last matches */
    int count;                        /* total matching games */
    int hidden;                       /* private games the viewer can't see */
} HistoryCtx;

static void history_visitor(const GameRecord *g, void *ctx)
{
    HistoryCtx *h = ctx;
    if (strcasecmp(g->players[0], h->name) != 0 && strcasecmp(g->players[1], h->name) != 0)
        return;
    if (!can_view_record(h->s, g, h->viewer)) {
        h->hidden++;
        return;
    }
    char date[32];
    format_date(g->when, date, sizeof date);
    const char *result = strcmp(g->winner, "draw") == 0 ? "draw" : g->winner;
    snprintf(h->lines[h->count % HISTORY_MAX], sizeof h->lines[0],
             "  game %d  %s  %s %d - %d %s  winner: %s%s, %d moves",
             g->id, date, g->players[0], g->score[0], g->score[1], g->players[1],
             result, reason_text(g), g->n_moves);
    h->count++;
}

/* HISTORY | HISTORY <name> */
static void cmd_history(Server *s, Client *c, char *args)
{
    char *name = next_word(&args);
    if (name != NULL && *args != '\0') {
        server_send(c, "ERR usage: HISTORY [<name>]");
        return;
    }
    if (name == NULL) {
        name = c->name;
    } else {
        Profile *p = profile_find(&s->profiles, name);
        if (p == NULL) {
            server_send(c, "ERR no user '%s' (never logged in)", name);
            return;
        }
        name = p->name;
    }

    static HistoryCtx h;   /* static: a bit big for the stack */
    memset(&h, 0, sizeof h);
    h.s = s;
    h.viewer = c;
    h.name = name;
    storage_for_each_game(history_visitor, &h);

    server_send(c, "HISTORY of %s: %d game(s)%s", name, h.count,
                h.count > HISTORY_MAX ? ", most recent first" : "");
    if (h.count == 0)
        server_send(c, "  (no saved games)");
    /* newest first: walk the circular buffer backwards */
    int shown = h.count < HISTORY_MAX ? h.count : HISTORY_MAX;
    for (int i = 0; i < shown; i++)
        server_send(c, "%s", h.lines[(h.count - 1 - i) % HISTORY_MAX]);
    if (h.hidden > 0)
        server_send(c, "  (%d private game(s) hidden)", h.hidden);
    server_send(c, "  REPLAY <id> to review a game");
    server_send(c, "END");
}

/* REPLAY <id>      summary, list of moves and final board
 * REPLAY <id> <n>  the board after move n (0 = starting position) */
static void cmd_replay(Server *s, Client *c, char *args)
{
    char *id_str = next_word(&args);
    char *n_str = next_word(&args);
    char *end;
    if (id_str == NULL || *args != '\0') {
        server_send(c, "ERR usage: REPLAY <game_id> [<move_number>]");
        return;
    }
    long id = strtol(id_str, &end, 10);
    if (*end != '\0') {
        server_send(c, "ERR usage: REPLAY <game_id> [<move_number>]");
        return;
    }

    static GameRecord g;   /* static: holds up to MAX_MOVES moves */
    if (!storage_find_game((int)id, &g)) {
        server_send(c, "ERR no saved game %ld (see HISTORY)", id);
        return;
    }
    if (!can_view_record(s, &g, c)) {
        server_send(c, "ERR game %d is private", g.id);
        return;
    }

    int upto = g.n_moves;
    if (n_str != NULL) {
        long n = strtol(n_str, &end, 10);
        if (*end != '\0' || n < 0 || n > g.n_moves) {
            server_send(c, "ERR move number must be between 0 and %d", g.n_moves);
            return;
        }
        upto = (int)n;
    }

    /* Rebuild the position by replaying the moves with the rules engine */
    AwaleGame game;
    awale_init(&game, g.first);
    for (int i = 0; i < upto; i++) {
        if (awale_play(&game, g.moves[i]) != MOVE_OK) {
            server_send(c, "ERR saved game %d is damaged (move %d)", g.id, i + 1);
            return;
        }
    }

    const char *names[2] = { g.players[0], g.players[1] };
    char date[32];
    format_date(g.when, date, sizeof date);
    server_send(c, "REPLAY game %d (%s): %s vs %s, %s started", g.id, date,
                g.players[0], g.players[1], g.players[g.first]);
    server_send(c, "  result: %s %d - %d %s, winner: %s%s", g.players[0], g.score[0],
                g.score[1], g.players[1], g.winner, reason_text(&g));

    if (n_str == NULL) {
        /* All the moves, 6 per line: "  1. alice 3   2. bob 5 ..." */
        char line[256];
        size_t len = 0;
        line[0] = '\0';
        for (int i = 0; i < g.n_moves; i++) {
            len += (size_t)snprintf(line + len, sizeof line - len, "%4d. %s %d ",
                                    i + 1, g.players[(g.first + i) % 2], g.moves[i] + 1);
            if ((i + 1) % 6 == 0 || i == g.n_moves - 1) {
                server_send(c, "%s", line);
                len = 0;
                line[0] = '\0';
            }
        }
        if (g.n_moves == 0)
            server_send(c, "  (no moves were played)");
        server_send(c, "  final position:");
    } else if (upto == 0) {
        server_send(c, "  starting position:");
    } else {
        server_send(c, "  position after move %d/%d (%s played pit %d):", upto, g.n_moves,
                    g.players[(g.first + upto - 1) % 2], g.moves[upto - 1] + 1);
    }

    char view[1024];
    awale_render(&game, names, view, sizeof view);
    server_send_lines(c, view);   /* inside the REPLAY ... END block */

    if (upto == g.n_moves && strcmp(g.reason, "normal") != 0)
        server_send(c, "  game ended%s: %s wins", reason_text(&g), g.winner);
    if (n_str == NULL && g.n_moves > 0)
        server_send(c, "  REPLAY %d <n> shows the board after move n", g.id);
    server_send(c, "END");
}

/* ---------- other ---------- */

static void cmd_help(Server *s, Client *c, char *args)
{
    (void)s;
    (void)args;
    server_send(c, "HELP commands:");
    for (size_t i = 0; i < N_COMMANDS; i++)
        server_send(c, "  %-20s %s", COMMANDS[i].usage, COMMANDS[i].help);
    server_send(c, "END");
}

static void cmd_quit(Server *s, Client *c, char *args)
{
    (void)args;
    server_send(c, "OK bye");
    server_disconnect(s, c);
}
