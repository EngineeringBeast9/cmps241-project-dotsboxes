#ifndef BOT_H
#define BOT_H

#include "board.h"

typedef struct {
    int r1, c1;
    int r2, c2;
} Move;

Move bot_choose(const Board *b);

#endif 
