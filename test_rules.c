/* Automatic checks of the tricky rules. Run with: make test */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "awale.h"

/* Empty board, given player to move */
static void blank(AwaleGame *g, int player)
{
    awale_init(g, player);
    memset(g->board, 0, sizeof g->board);
}

int main(void)
{
    AwaleGame g;

    /* 1. Simple capture: last seed makes 2 on opponent's side */
    blank(&g, 0);
    g.board[5] = 1; g.board[6] = 1; g.board[11] = 1;
    assert(awale_play(&g, 5) == MOVE_OK);
    assert(g.score[0] == 2 && g.board[6] == 0);

    /* 2. Chain capture: 3 then 2, walking backwards */
    blank(&g, 0);
    g.board[4] = 3; g.board[6] = 1; g.board[7] = 2; g.board[10] = 4;
    assert(awale_play(&g, 4) == MOVE_OK);
    assert(g.score[0] == 5 && g.board[6] == 0 && g.board[7] == 0);

    /* 3. Grand slam: same move, but it would take everything -> no capture */
    blank(&g, 0);
    g.board[4] = 3; g.board[6] = 1; g.board[7] = 2;
    assert(awale_play(&g, 4) == MOVE_OK);
    assert(g.score[0] == 0 && g.board[6] == 2 && g.board[7] == 3);

    /* 4. Feeding rule: opponent empty, must choose a move that reaches them */
    blank(&g, 0);
    g.board[0] = 1; g.board[5] = 1;
    assert(awale_check_move(&g, 0) == MOVE_MUST_FEED);
    assert(awale_play(&g, 5) == MOVE_OK);

    /* 5. Cannot feed -> game ends, remaining seeds go to their owner */
    blank(&g, 1);
    g.board[11] = 1; g.board[0] = 3;
    assert(awale_play(&g, 5) == MOVE_OK);      /* player 1 empties own side */
    assert(g.status == GAME_OVER);             /* player 0 (4 seeds in pit 0) can't feed */
    assert(g.score[0] == 4 && g.winner == 0);

    /* 6. 12+ seeds: the origin pit is skipped */
    blank(&g, 0);
    g.board[0] = 12;
    assert(awale_play(&g, 0) == MOVE_OK);
    assert(g.board[0] == 0 && g.board[1] == 2 && g.board[11] == 1);

    /* 7. Illegal moves */
    awale_init(&g, 0);
    assert(awale_check_move(&g, 6) == MOVE_OUT_OF_RANGE);
    assert(awale_check_move(&g, -1) == MOVE_OUT_OF_RANGE);
    g.board[2] = 0;
    assert(awale_check_move(&g, 2) == MOVE_EMPTY_PIT);

    printf("All rule tests passed.\n");
    return 0;
}
