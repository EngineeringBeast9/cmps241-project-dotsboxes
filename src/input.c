#include "input.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

InputResult input_line(FILE *stream, char *buffer, size_t size)
{
    int ch;
    if (size < 2 || size > INT_MAX)
        return INPUT_INVALID;
    if (fgets(buffer, (int)size, stream) == NULL)
        return INPUT_EOF;
    if (strchr(buffer, '\n') != NULL || feof(stream))
        return INPUT_OK;
    ch = fgetc(stream);
    if (ch == EOF)
        return INPUT_OK;
    while (ch != '\n' && ch != EOF)
        ch = fgetc(stream);
    return INPUT_INVALID;
}

static const char *skip_space(const char *text)
{
    while (isspace((unsigned char)*text))
        ++text;
    return text;
}

InputResult input_parse_move(const char *text, Move *move)
{
    int values[4];
    text = skip_space(text);
    if ((*text == 'q' || *text == 'Q') && *skip_space(text + 1) == '\0')
        return INPUT_QUIT;
    for (int i = 0; i < 4; ++i) {
        char *end;
        long value;
        text = skip_space(text);
        errno = 0;
        value = strtol(text, &end, 10);
        if (end == text || errno == ERANGE || value < INT_MIN || value > INT_MAX ||
            (*end != '\0' && !isspace((unsigned char)*end)))
            return INPUT_INVALID;
        values[i] = (int)value;
        text = end;
    }
    if (*skip_space(text) != '\0')
        return INPUT_INVALID;
    *move = (Move){values[0], values[1], values[2], values[3]};
    return INPUT_OK;
}

bool input_integer(const char *text, int minimum, int maximum, int *value)
{
    char *end;
    long result;
    text = skip_space(text);
    errno = 0;
    result = strtol(text, &end, 10);
    if (text == end || errno == ERANGE || result < minimum || result > maximum ||
        *skip_space(end) != '\0')
        return false;
    *value = (int)result;
    return true;
}
