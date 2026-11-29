#include "game.h"
#include "input.h"
#include <stdio.h>
#include <string.h>

static void usage(const char *program)
{
    printf("Usage: %s [--self-play [N] | --host PORT | --join HOST PORT | --help]\n", program);
    puts("No arguments: interactive menu. Coordinates: r1 c1 r2 c2; q quits a match.");
    puts("TCP ports: 1024-65535. Network mode is for trusted LANs; no encryption/authentication.");
}

int main(int argc, char **argv)
{
    char line[256];
    int value;
    /* Unbuffered stdin makes poll + line reading reliable in network mode. */
    setvbuf(stdin, NULL, _IONBF, 0);
    if (argc > 1) {
        if (argc == 2 && strcmp(argv[1], "--help") == 0) {
            usage(argv[0]);
            return 0;
        }
        if ((argc == 2 || argc == 3) && strcmp(argv[1], "--self-play") == 0) {
            value = 1;
            if (argc == 3 && !input_integer(argv[2], 1, 10000, &value)) {
                fputs("Self-play count must be 1-10000.\n", stderr);
                return 1;
            }
            return game_self_play(value);
        }
        if (argc == 3 && strcmp(argv[1], "--host") == 0 &&
            input_integer(argv[2], 1024, 65535, &value))
            return game_network(true, NULL, value);
        if (argc == 4 && strcmp(argv[1], "--join") == 0 &&
            input_integer(argv[3], 1024, 65535, &value))
            return game_network(false, argv[2], value);
        usage(argv[0]);
        return 1;
    }
    for (;;) {
        puts("\n=== DOTS AND BOXES | 4 x 5 boxes ===");
        puts("1. Player vs Player\n2. Player vs Hard Bot\n3. Host network game\n4. Join network game\n0. Quit");
        fputs("Choice: ", stdout);
        fflush(stdout);
        InputResult result = input_line(stdin, line, sizeof(line));
        if (result == INPUT_EOF)
            break;
        if (result != INPUT_OK || !input_integer(line, 0, 4, &value)) {
            puts("Choose a number from 0 to 4.");
            continue;
        }
        if (value == 0)
            break;
        if (value <= 2)
            game_local(value == 2);
        else {
            char host[256];
            int port, mode = value;
            if (mode == 4) {
                fputs("Host IPv4 address or hostname: ", stdout);
                fflush(stdout);
                if (input_line(stdin, host, sizeof(host)) != INPUT_OK)
                    continue;
                host[strcspn(host, "\r\n")] = '\0';
                if (host[0] == '\0')
                    continue;
            }
            fputs("TCP port (1024-65535, e.g. 5555): ", stdout);
            fflush(stdout);
            if (input_line(stdin, line, sizeof(line)) != INPUT_OK ||
                !input_integer(line, 1024, 65535, &port)) {
                puts("Invalid port.");
                continue;
            }
            (void)game_network(mode == 3, mode == 4 ? host : NULL, port);
        }
    }
    puts("Goodbye.");
    return 0;
}
