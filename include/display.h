#ifndef DAB_DISPLAY_H
#define DAB_DISPLAY_H
#include "board.h"
void display_board(const Board *board);
void display_result(const Board *board);
void display_move(char player, Move move, int captures);
#endif
