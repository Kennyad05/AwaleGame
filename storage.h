#ifndef STORAGE_H
#define STORAGE_H

/*
 * Saving to disk, so data survives a server restart.
 *
 *   data/profiles.txt  bios, friends, private mode (rewritten on each change)
 *   data/games.txt     one line per finished game (only ever appended to)
 *
 * Both are plain text: you can open them in an editor to check what was saved.
 * Unknown lines are ignored when loading, so new fields can be added later
 * without breaking old files.
 */

#include "awale.h"
#include "profile.h"

#define DATA_DIR       "data"
#define PROFILES_FILE  DATA_DIR "/profiles.txt"
#define GAMES_FILE     DATA_DIR "/games.txt"

/* Everything needed to review a finished game: replaying the moves from the
 * initial position with awale_play() rebuilds every intermediate board. */
typedef struct {
    int id;
    char players[2][MAX_NAME + 1];   /* players[0] = bottom row */
    int first;                       /* side that played first: 0 or 1 */
    char winner[MAX_NAME + 1];       /* a player's name, or "draw" */
    int score[2];
    char reason[16];                 /* "normal", "forfeit" or "disconnect" */
    long when;                       /* end time (seconds since 1970) */
    int n_moves;
    int moves[MAX_MOVES];            /* pits 0-5, in order */
} GameRecord;

/* Create the data directory if needed. Returns 0 on success. */
int storage_init(void);

/* Load all profiles into t. Returns the number loaded (0 if no file yet). */
int storage_load_profiles(ProfileTable *t);

/* Write all profiles. Safe against crashes: writes a temporary file then
 * renames it, so profiles.txt is never left half-written. Returns 0 on success. */
int storage_save_profiles(const ProfileTable *t);

/* Add one finished game at the end of games.txt. Returns 0 on success. */
int storage_append_game(const GameRecord *g);

/* Read game number id into out. Returns 1 if found, 0 otherwise. */
int storage_find_game(int id, GameRecord *out);

/* Call fn(g, ctx) for every saved game, oldest first. */
typedef void (*GameVisitor)(const GameRecord *g, void *ctx);
void storage_for_each_game(GameVisitor fn, void *ctx);

/* Highest saved game id (0 if none), so new games get new numbers. */
int storage_max_game_id(void);

#endif
