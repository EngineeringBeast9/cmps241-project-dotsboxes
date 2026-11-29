#include "display.h"
#include <stdio.h>

void display_board(const Board *board)
{
    puts("\n    0   1   2   3   4   5");
    for (int r = 0; r < DOT_ROWS; ++r) {
        printf("%d   ", r);
        for (int c = 0; c < DOT_COLS; ++c) {
            putchar('.');
            if (c < BOX_COLS)
                fputs(board_has_edge(board, r * BOX_COLS + c) ? "---" : "   ", stdout);
        }
        putchar('\n');
        if (r < BOX_ROWS) {
            fputs("    ", stdout);
            for (int c = 0; c < DOT_COLS; ++c) {
                putchar(board_has_edge(board, DOT_ROWS * BOX_COLS + r * DOT_COLS + c) ? '|' : ' ');
                if (c < BOX_COLS)
                    printf(" %c ", board->owner[r][c]);
            }
            putchar('\n');
        }
    }
    printf("Player A score: %d | Player B score: %d | Lines left: %d\n",
           board->score[0], board->score[1], board->lines_left);
}

void display_result(const Board *board)
{
    int winner = board_winner(board);
    if (winner < 0)
        printf("Game over: tie! A %d - B %d\n", board->score[0], board->score[1]);
    else
        printf("Game over: Player %c wins! A %d - B %d\n", 'A' + winner,
               board->score[0], board->score[1]);
}

void display_move(char player, Move move, int captures)
{
    printf("Player %c: %d %d %d %d", player, move.r1, move.c1, move.r2, move.c2);
    if (captures > 0)
        printf(" -- captured %d box%s; play again", captures, captures == 1 ? "" : "es");
    putchar('\n');
}
