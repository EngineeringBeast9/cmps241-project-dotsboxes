#ifndef DAB_INPUT_H
#define DAB_INPUT_H
#include <stddef.h>
#include <stdio.h>
#include "board.h"
typedef enum { INPUT_OK, INPUT_INVALID, INPUT_QUIT, INPUT_EOF } InputResult;
InputResult input_line(FILE *stream, char *buffer, size_t size);
InputResult input_parse_move(const char *text, Move *move);
bool input_integer(const char *text, int minimum, int maximum, int *value);
#endif
