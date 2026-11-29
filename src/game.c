#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include "board.h"
#include "bot.h"
#include "display.h"
#include "input.h"
#include "net.h"
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <unistd.h>

static InputResult human_move(const Board *board, Move *move, NetSession *network)
{
    char line[256];
    for (;;) {
        InputResult result;
        printf("Player %c, enter r1 c1 r2 c2 (q to quit): ", 'A' + board->current);
        fflush(stdout);
        if (network != NULL) {
            /* Poll allows disconnect detection while the local user is idle. */
            for (;;) {
                struct pollfd descriptor = {STDIN_FILENO, POLLIN, 0};
                int ready;
                if (net_is_closed(network))
                    return INPUT_EOF;
                ready = poll(&descriptor, 1, 200);
                if (ready > 0)
                    break;
                if (ready < 0 && errno != EINTR)
                    return INPUT_EOF;
            }
        }
        result = input_line(stdin, line, sizeof(line));
        if (result == INPUT_EOF)
            return result;
        if (result == INPUT_OK)
            result = input_parse_move(line, move);
        if (result == INPUT_QUIT)
            return result;
        if (result != INPUT_OK) {
            puts("Invalid input. Enter exactly four whole numbers, or q.");
            continue;
        }
        if (move_to_edge(*move) < 0) {
            puts("Invalid move. Dots must be adjacent: rows 0-4, columns 0-5.");
            continue;
        }
        if (!board_valid_move(board, *move)) {
            puts("That line is already drawn. Try again.");
            continue;
        }
        return INPUT_OK;
    }
}

void game_local(bool use_bot)
{
    Board board;
    board_init(&board);
    puts(use_bot ? "Human A versus hard bot B." : "Local two-player game: A versus B.");
    display_board(&board);
    while (!board_finished(&board)) {
        Move move;
        int player = board.current, captured;
        if (use_bot && player == 1) {
            BotStats stats;
            if (!bot_choose(&board, &move, &stats)) {
                fputs("Bot error: no legal move.\n", stderr);
                return;
            }
            printf("Bot: %s search, depth %d, %lu states/nodes.\n",
                   stats.exact ? "exact endgame" : "bounded alpha-beta", stats.depth, stats.nodes);
        } else if (human_move(&board, &move, NULL) != INPUT_OK) {
            puts("Match ended without a result.");
            return;
        }
        captured = board_apply(&board, move);
        display_move((char)('A' + player), move, captured);
        display_board(&board);
    }
    display_result(&board);
}

int game_self_play(int count)
{
    unsigned long nodes = 0;
    for (int game = 0; game < count; ++game) {
        Board board;
        board_init(&board);
        /* Distinct legal opening prefixes diversify the deterministic tests. */
        if (game > 0) {
            int opening = 1 + game % 8;
            for (int i = 0; i < opening; ++i) {
                Move available[EDGE_COUNT];
                int choices = board_moves(&board, available);
                (void)board_apply(&board, available[(game * 13 + i * 7) % choices]);
            }
        }
        while (!board_finished(&board)) {
            Move move;
            BotStats stats;
            if (!bot_choose(&board, &move, &stats) || board_apply(&board, move) < 0 ||
                !board_invariant(&board)) {
                fputs("Self-play failed: invalid bot move or state.\n", stderr);
                return 1;
            }
            nodes += stats.nodes;
        }
        if (board.score[0] + board.score[1] != BOX_COUNT)
            return 1;
        printf("Self-play %d: A=%d B=%d; 49 unique legal edges, 20 owned boxes.\n",
               game + 1, board.score[0], board.score[1]);
    }
    printf("Self-play passed: %d games, %lu search states/nodes.\n", count, nodes);
    return 0;
}

int game_network(bool host, const char *address, int port)
{
    NetSession session;
    Board board;
    int local = host ? 0 : 1;
    int status = 0;
    if (!(host ? net_host(&session, port) : net_join(&session, address, port)))
        return 1;
    board_init(&board);
    printf("Connected. You are Player %c. Host is A; A moves first.\n", 'A' + local);
    display_board(&board);
    while (!board_finished(&board)) {
        Move move;
        int player = board.current, sequence = EDGE_COUNT - board.lines_left + 1;
        if (player == local) {
            if (human_move(&board, &move, &session) != INPUT_OK) {
                puts("Network match ended without a result.");
                if (net_is_closed(&session))
                    status = 1;
                break;
            }
            if (!net_send_move(&session, sequence, move)) {
                status = 1;
                break;
            }
        } else {
            NetMessage message;
            printf("Waiting for Player %c...\n", 'A' + player);
            fflush(stdout);
            if (!net_receive_move(&session, &message)) {
                status = 1;
                break;
            }
            move = message.move;
            if (message.sequence != sequence || !board_valid_move(&board, move)) {
                fputs("Protocol error: out-of-order, repeated, or illegal move.\n", stderr);
                status = 1;
                break;
            }
        }
        display_move((char)('A' + player), move, board_apply(&board, move));
        display_board(&board);
    }
    if (board_finished(&board))
        display_result(&board);
    else if (net_is_closed(&session)) {
        char error[128];
        net_error(&session, error, sizeof(error));
        puts(error);
    }
    net_close(&session);
    return status;
}
