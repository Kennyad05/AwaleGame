#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "storage.h"

#define LINE_MAX_LEN 4096   /* a game line holds up to MAX_MOVES moves */

int storage_init(void)
{
    if (mkdir(DATA_DIR, 0755) < 0 && errno != EEXIST) {
        perror("mkdir " DATA_DIR);
        return -1;
    }
    return 0;
}

/* Remove the trailing "\n" (and "\r" if the file was edited on Windows) */
static void chomp(char *s)
{
    s[strcspn(s, "\r\n")] = '\0';
}

/* ---------- profiles ---------- */

/*
 * Format, one block per user:
 *   PROFILE alice
 *   PRIVATE 1
 *   BIO Hi, I'm Alice!
 *   FRIEND carl
 *   END
 */
int storage_load_profiles(ProfileTable *t)
{
    FILE *f = fopen(PROFILES_FILE, "r");
    if (f == NULL)
        return 0;   /* first run: nothing saved yet */

    char line[LINE_MAX_LEN];
    Profile *cur = NULL;
    int count = 0;

    while (fgets(line, sizeof line, f) != NULL) {
        chomp(line);
        if (strncmp(line, "PROFILE ", 8) == 0) {
            cur = profile_get_or_create(t, line + 8);
            if (cur != NULL)
                count++;
        } else if (cur == NULL) {
            continue;   /* line outside a PROFILE block: ignore */
        } else if (strncmp(line, "PRIVATE ", 8) == 0) {
            cur->private_mode = atoi(line + 8) ? 1 : 0;
        } else if (strncmp(line, "BIO ", 4) == 0) {
            profile_add_bio_line(cur, line + 4);
        } else if (strncmp(line, "FRIEND ", 7) == 0) {
            profile_add_friend(cur, line + 7);
        } else if (strcmp(line, "END") == 0) {
            cur = NULL;
        }
        /* any other line: unknown field from a newer version, ignore it */
    }
    fclose(f);
    return count;
}

int storage_save_profiles(const ProfileTable *t)
{
    const char *tmp = PROFILES_FILE ".tmp";
    FILE *f = fopen(tmp, "w");
    if (f == NULL) {
        perror("fopen " PROFILES_FILE ".tmp");
        return -1;
    }

    for (int i = 0; i < t->count; i++) {
        const Profile *p = &t->items[i];
        fprintf(f, "PROFILE %s\n", p->name);
        fprintf(f, "PRIVATE %d\n", p->private_mode);
        for (int j = 0; j < p->bio_lines; j++)
            fprintf(f, "BIO %s\n", p->bio[j]);
        for (int j = 0; j < p->n_friends; j++)
            fprintf(f, "FRIEND %s\n", p->friends[j]);
        fprintf(f, "END\n");
    }

    if (fclose(f) != 0 || rename(tmp, PROFILES_FILE) != 0) {
        perror("saving " PROFILES_FILE);
        return -1;
    }
    return 0;
}

/* ---------- games ---------- */

/*
 * Format, one line per game:
 *   GAME <id> <p0> <p1> <first> <winner|draw> <score0> <score1> <reason> <time> <n> <move1> ... <moveN>
 * Moves are pits 0-5.
 */
int storage_append_game(const GameRecord *g)
{
    FILE *f = fopen(GAMES_FILE, "a");
    if (f == NULL) {
        perror("fopen " GAMES_FILE);
        return -1;
    }
    fprintf(f, "GAME %d %s %s %d %s %d %d %s %ld %d",
            g->id, g->players[0], g->players[1], g->first, g->winner,
            g->score[0], g->score[1], g->reason, g->when, g->n_moves);
    for (int i = 0; i < g->n_moves; i++)
        fprintf(f, " %d", g->moves[i]);
    fprintf(f, "\n");
    return fclose(f) == 0 ? 0 : -1;
}

/* Parse one line of games.txt. Returns 1 if valid. */
static int parse_game(const char *line, GameRecord *g)
{
    int pos = 0;
    memset(g, 0, sizeof *g);
    int n = sscanf(line, "GAME %d %16s %16s %d %16s %d %d %15s %ld %d%n",
                   &g->id, g->players[0], g->players[1], &g->first, g->winner,
                   &g->score[0], &g->score[1], g->reason, &g->when, &g->n_moves, &pos);
    if (n != 10 || g->id <= 0 || g->n_moves < 0 || g->n_moves > MAX_MOVES
        || (g->first != 0 && g->first != 1))
        return 0;

    const char *p = line + pos;
    for (int i = 0; i < g->n_moves; i++) {
        char *end;
        long m = strtol(p, &end, 10);
        if (end == p || m < 0 || m >= PITS_PER_SIDE)
            return 0;   /* damaged line */
        g->moves[i] = (int)m;
        p = end;
    }
    return 1;
}

void storage_for_each_game(GameVisitor fn, void *ctx)
{
    FILE *f = fopen(GAMES_FILE, "r");
    if (f == NULL)
        return;
    char line[LINE_MAX_LEN];
    GameRecord g;
    while (fgets(line, sizeof line, f) != NULL) {
        chomp(line);
        if (parse_game(line, &g))
            fn(&g, ctx);
    }
    fclose(f);
}

typedef struct {
    int id;
    GameRecord *out;
    int found;
} FindCtx;

static void find_visitor(const GameRecord *g, void *ctx)
{
    FindCtx *fc = ctx;
    if (g->id == fc->id) {
        *fc->out = *g;
        fc->found = 1;
    }
}

int storage_find_game(int id, GameRecord *out)
{
    FindCtx fc = { id, out, 0 };
    storage_for_each_game(find_visitor, &fc);
    return fc.found;
}

static void max_visitor(const GameRecord *g, void *ctx)
{
    int *max = ctx;
    if (g->id > *max)
        *max = g->id;
}

int storage_max_game_id(void)
{
    int max = 0;
    storage_for_each_game(max_visitor, &max);
    return max;
}
