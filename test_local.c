/* Step 0: play Awale in one terminal (two players taking turns), no network yet. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "awale.h"

int main(void)
{
    const char *names[2] = { "Alice", "Bob" };
    char view[1024];
    AwaleGame g;

    srand((unsigned)time(NULL));
    awale_init(&g, rand() % 2);   /* random first player, as the server will do */

    while (g.status == GAME_ONGOING) {
        awale_render(&g, names, view, sizeof view);
        printf("\n%s%s, choose a pit (1-6): ", view, names[g.current]);

        int pit;
        if (scanf("%d", &pit) != 1) {
            int c;
            if (feof(stdin)) { printf("\nBye.\n"); return 0; }
            while ((c = getchar()) != '\n' && c != EOF) {}   /* skip bad input */
            printf("Please type a number.\n");
            continue;
        }

        MoveResult r = awale_play(&g, pit - 1);   /* user types 1..6, engine uses 0..5 */
        if (r != MOVE_OK)
            printf(">> Illegal move: %s\n", awale_move_error(r));
        else if (g.last_capture > 0)
            printf(">> Captured %d seeds!\n", g.last_capture);
    }

    awale_render(&g, names, view, sizeof view);
    printf("\n%s", view);
    return 0;
}
