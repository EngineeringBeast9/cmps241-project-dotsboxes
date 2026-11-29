#ifndef DAB_GAME_H
#define DAB_GAME_H
#include <stdbool.h>
void game_local(bool use_bot);
int game_self_play(int count);
int game_network(bool host, const char *address, int port);
#endif
