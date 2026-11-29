#ifndef DAB_BOT_H
#define DAB_BOT_H
#include "board.h"
#define BOT_EXACT_LIMIT 14
#define BOT_NODE_BUDGET 25000UL
typedef struct { unsigned long nodes; int depth; bool exact; int value; } BotStats;
bool bot_choose(const Board *board, Move *move, BotStats *stats);
#endif
