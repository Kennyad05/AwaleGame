#ifndef AWALE_H
#define AWALE_H

#include <stddef.h>

/*
 * Board layout (indices into board[]):
 *
 *        11  10   9   8   7   6      <- player 1's pits
 *         0   1   2   3   4   5      <- player 0's pits
 *
 * Seeds are sown counter-clockwise: 0 -> 1 -> ... -> 11 -> 0.
 * Player p owns indices p*6 .. p*6+5.
 * From a player's point of view, pits are numbered 0..5 ("relative pit").
 */

#define PITS            12
#define PITS_PER_SIDE   6
#define SEEDS_PER_PIT   4
#define WIN_SCORE       25
#define MAX_MOVES       400   /* safety limit against endless loops */

typedef enum {
    GAME_ONGOING,
    GAME_OVER
} GameStatus;

typedef enum {
    MOVE_OK = 0,
    MOVE_GAME_OVER,
    MOVE_OUT_OF_RANGE,
    MOVE_EMPTY_PIT,
    MOVE_MUST_FEED
} MoveResult;

typedef struct {
    int board[PITS];
    int score[2];
    int current;              /* whose turn it is: 0 or 1 */
    GameStatus status;
    int winner;               /* 0, 1, or -1 for a draw (valid when GAME_OVER) */
    int last_capture;         /* seeds captured by the last move */
    int n_moves;
    int history[MAX_MOVES];   /* relative pit played at each move (for replays) */
} AwaleGame;

/* Start a fresh game. first_player is 0 or 1 (the server picks it at random). */
void awale_init(AwaleGame *g, int first_player);

/* Check a move for the current player without playing it. pit is 0..5. */
MoveResult awale_check_move(const AwaleGame *g, int pit);

/* Play a move for the current player. Returns MOVE_OK or the reason it was refused. */
MoveResult awale_play(AwaleGame *g, int pit);

/* 1 if the current player has at least one legal move. */
int awale_has_legal_move(const AwaleGame *g);

/* Human-readable explanation of a MoveResult. */
const char *awale_move_error(MoveResult r);

/*
 * Write an ASCII picture of the board into buf (not to stdout), so the
 * server can send the same text over the network to players and spectators.
 * names may be NULL (then "Player 0" / "Player 1" are used).
 */
void awale_render(const AwaleGame *g, const char *names[2], char *buf, size_t size);

#endif
