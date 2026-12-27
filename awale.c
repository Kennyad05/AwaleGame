#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "awale.h"

/* ---------- small helpers ---------- */

static int owner(int idx) { return idx / PITS_PER_SIDE; }

static int side_seeds(const int board[PITS], int player)
{
    int s = 0;
    for (int i = 0; i < PITS_PER_SIDE; i++)
        s += board[player * PITS_PER_SIDE + i];
    return s;
}

/*
 * Apply a move on a copy of the board (in -> out) and return the number of
 * seeds captured. Used both to really play and to test the feeding rule.
 */
static int simulate(const int in[PITS], int player, int start, int out[PITS])
{
    memcpy(out, in, sizeof(int) * PITS);

    /* 1. Sowing: one seed per pit, counter-clockwise, skipping the start pit */
    int seeds = out[start];
    out[start] = 0;
    int idx = start;
    while (seeds > 0) {
        idx = (idx + 1) % PITS;
        if (idx == start)
            continue;               /* 12+ seeds: never refill the origin pit */
        out[idx]++;
        seeds--;
    }

    /* 2. Capture: walk backwards while on the opponent's side with 2 or 3 seeds */
    int opp = 1 - player;
    int before_capture[PITS];
    memcpy(before_capture, out, sizeof before_capture);

    int captured = 0;
    while (owner(idx) == opp && (out[idx] == 2 || out[idx] == 3)) {
        captured += out[idx];
        out[idx] = 0;
        idx = (idx + PITS - 1) % PITS;
    }

    /* 3. "Grand slam": a capture that would empty the opponent's side is cancelled */
    if (captured > 0 && side_seeds(out, opp) == 0) {
        memcpy(out, before_capture, sizeof before_capture);
        captured = 0;
    }
    return captured;
}

static void finish(AwaleGame *g)
{
    g->status = GAME_OVER;
    if (g->score[0] > g->score[1])      g->winner = 0;
    else if (g->score[1] > g->score[0]) g->winner = 1;
    else                                g->winner = -1;
}

/* Game ends without a 25-seed win: each player keeps the seeds on their side. */
static void end_and_collect(AwaleGame *g)
{
    for (int p = 0; p < 2; p++)
        g->score[p] += side_seeds(g->board, p);
    memset(g->board, 0, sizeof g->board);
    finish(g);
}

/* ---------- public API ---------- */

void awale_init(AwaleGame *g, int first_player)
{
    memset(g, 0, sizeof *g);
    for (int i = 0; i < PITS; i++)
        g->board[i] = SEEDS_PER_PIT;
    g->current = first_player ? 1 : 0;
    g->status = GAME_ONGOING;
    g->winner = -1;
}

MoveResult awale_check_move(const AwaleGame *g, int pit)
{
    if (g->status != GAME_ONGOING)
        return MOVE_GAME_OVER;
    if (pit < 0 || pit >= PITS_PER_SIDE)
        return MOVE_OUT_OF_RANGE;

    int start = g->current * PITS_PER_SIDE + pit;
    if (g->board[start] == 0)
        return MOVE_EMPTY_PIT;

    /* Feeding rule: if the opponent has no seeds, you must give them some */
    int opp = 1 - g->current;
    if (side_seeds(g->board, opp) == 0) {
        int after[PITS];
        simulate(g->board, g->current, start, after);
        if (side_seeds(after, opp) == 0)
            return MOVE_MUST_FEED;
    }
    return MOVE_OK;
}

int awale_has_legal_move(const AwaleGame *g)
{
    for (int p = 0; p < PITS_PER_SIDE; p++)
        if (awale_check_move(g, p) == MOVE_OK)
            return 1;
    return 0;
}

MoveResult awale_play(AwaleGame *g, int pit)
{
    MoveResult r = awale_check_move(g, pit);
    if (r != MOVE_OK)
        return r;

    int start = g->current * PITS_PER_SIDE + pit;
    int after[PITS];
    int captured = simulate(g->board, g->current, start, after);

    memcpy(g->board, after, sizeof after);
    g->score[g->current] += captured;
    g->last_capture = captured;
    g->history[g->n_moves++] = pit;
    g->current = 1 - g->current;

    if (g->score[0] >= WIN_SCORE || g->score[1] >= WIN_SCORE)
        finish(g);
    else if (!awale_has_legal_move(g) || g->n_moves >= MAX_MOVES)
        end_and_collect(g);   /* includes "cannot feed the opponent" */

    return MOVE_OK;
}

const char *awale_move_error(MoveResult r)
{
    switch (r) {
    case MOVE_OK:           return "OK";
    case MOVE_GAME_OVER:    return "The game is over";
    case MOVE_OUT_OF_RANGE: return "Pit must be between 1 and 6";
    case MOVE_EMPTY_PIT:    return "That pit is empty";
    case MOVE_MUST_FEED:    return "Your opponent has no seeds: you must play a move that gives them some";
    }
    return "Unknown error";
}

/* Append formatted text to buf without ever overflowing it */
static void append(char *buf, size_t size, size_t *len, const char *fmt, ...)
{
    if (*len >= size)
        return;
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(buf + *len, size - *len, fmt, ap);
    va_end(ap);
    if (w > 0)
        *len += (size_t)w;
}

void awale_render(const AwaleGame *g, const char *names[2], char *buf, size_t size)
{
    const char *n0 = (names && names[0]) ? names[0] : "Player 0";
    const char *n1 = (names && names[1]) ? names[1] : "Player 1";
    size_t len = 0;
    if (size == 0)
        return;
    buf[0] = '\0';

    /* Top row: player 1's pits, shown right-to-left so sowing looks counter-clockwise */
    append(buf, size, &len, "      ");
    for (int i = PITS_PER_SIDE; i >= 1; i--)
        append(buf, size, &len, "  %d  ", i);
    append(buf, size, &len, "   <- %s (score %d)\n", n1, g->score[1]);

    append(buf, size, &len, "      ");
    for (int i = PITS - 1; i >= PITS_PER_SIDE; i--)
        append(buf, size, &len, "[%3d]", g->board[i]);
    append(buf, size, &len, "\n      ");
    for (int i = 0; i < PITS_PER_SIDE; i++)
        append(buf, size, &len, "[%3d]", g->board[i]);
    append(buf, size, &len, "\n      ");

    for (int i = 1; i <= PITS_PER_SIDE; i++)
        append(buf, size, &len, "  %d  ", i);
    append(buf, size, &len, "   <- %s (score %d)\n", n0, g->score[0]);

    if (g->status == GAME_ONGOING) {
        append(buf, size, &len, "Turn: %s\n", g->current == 0 ? n0 : n1);
    } else if (g->winner == -1) {
        append(buf, size, &len, "Game over: draw %d - %d\n", g->score[0], g->score[1]);
    } else {
        append(buf, size, &len, "Game over: %s wins %d - %d\n",
               g->winner == 0 ? n0 : n1, g->score[0], g->score[1]);
    }
}
