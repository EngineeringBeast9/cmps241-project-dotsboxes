#include "board.h"
#include "bot.h"
#include "input.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static unsigned random_state = 241U;
static unsigned next_random(void)
{
    random_state = random_state * 1664525U + 1013904223U;
    return random_state;
}

static void test_coordinates(void)
{
    Board board;
    board_init(&board);
    assert(board_invariant(&board));
    assert(board.lines_left == 49 && BOX_COUNT == 20);
    for (int edge = 0; edge < EDGE_COUNT; ++edge) {
        Move move = edge_to_move(edge);
        Move reverse = {move.r2, move.c2, move.r1, move.c1};
        assert(move_to_edge(move) == edge);
        assert(move_to_edge(reverse) == edge);
        assert(board_valid_move(&board, move));
    }
    assert(move_to_edge((Move){-1, 0, 0, 0}) == -1);
    assert(move_to_edge((Move){0, 6, 1, 6}) == -1);
    assert(move_to_edge((Move){5, 0, 4, 0}) == -1);
    assert(move_to_edge((Move){0, 0, 1, 1}) == -1);
    assert(move_to_edge((Move){0, 0, 0, 2}) == -1);
    assert(move_to_edge((Move){0, 0, 0, 0}) == -1);
    assert(move_to_edge((Move){INT_MIN, 0, INT_MAX, 0}) == -1);
    assert(move_to_edge(edge_to_move(-1)) == -1);
    assert(move_to_edge(edge_to_move(49)) == -1);
    assert(!board_has_edge(&board, -1) && !board_has_edge(&board, 49));
    assert(board_box_sides(&board, -1, 0) == -1);
    Board before = board;
    assert(board_apply(&board, (Move){0, 0, 1, 1}) == -1);
    assert(memcmp(&board, &before, sizeof(board)) == 0);
    assert(board_apply(&board, (Move){0, 0, 0, 1}) == 0);
    assert(board.current == 1 && board.lines_left == 48);
    before = board;
    assert(board_apply(&board, (Move){0, 1, 0, 0}) == -1);
    assert(memcmp(&board, &before, sizeof(board)) == 0);
    puts("PASS coordinate mapping, bounds, reversed/duplicate moves, atomic rejection");
}

static void test_captures(void)
{
    Board board;
    const Move single[] = {{0,0,0,1}, {1,0,1,1}, {0,0,1,0}, {0,1,1,1}};
    board_init(&board);
    for (int i = 0; i < 3; ++i)
        assert(board_apply(&board, single[i]) == 0);
    assert(board.current == 1);
    assert(board_apply(&board, single[3]) == 1);
    assert(board.owner[0][0] == 'B' && board.score[1] == 1 && board.current == 1);
    assert(board_invariant(&board));
    board_init(&board);
    const Move double_box[] = {{0,0,0,1}, {1,0,1,1}, {0,0,1,0},
                              {0,1,0,2}, {1,1,1,2}, {0,2,1,2}};
    for (int i = 0; i < 6; ++i)
        assert(board_apply(&board, double_box[i]) == 0);
    assert(board.current == 0);
    assert(board_apply(&board, (Move){0,1,1,1}) == 2);
    assert(board.score[0] == 2 && board.current == 0);
    assert(board.owner[0][0] == 'A' && board.owner[0][1] == 'A');
    assert(board_invariant(&board));
    /* Horizontal shared edge completes two vertically adjacent boxes too. */
    board_init(&board);
    const Move stacked[] = {{0,0,0,1}, {2,0,2,1}, {0,0,1,0},
                            {1,0,2,0}, {0,1,1,1}, {1,1,2,1}};
    for (int i = 0; i < 6; ++i)
        assert(board_apply(&board, stacked[i]) == 0);
    assert(board_apply(&board, (Move){1,0,1,1}) == 2);
    assert(board.owner[0][0] == 'A' && board.owner[1][0] == 'A');
    assert(board_invariant(&board));
    puts("PASS single/double captures, both orientations, owner, score, extra turns");
}

static void test_input(void)
{
    Move move = {-1,-1,-1,-1};
    const char *bad[] = {"", "\n", "abc", "0 0 0", "0 0 0 1 2", "0 0 0 1x",
                         "0.0 0 0 1", "0+0 0 1", "999999999999999999999999 0 0 1",
                         "0 0 0 1 q", "quit"};
    assert(input_parse_move(" 0\t4 0 3 \n", &move) == INPUT_OK);
    assert(move.r1 == 0 && move.c1 == 4 && move.c2 == 3);
    assert(input_parse_move("q\n", &move) == INPUT_QUIT);
    assert(input_parse_move(" Q \t", &move) == INPUT_QUIT);
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
        assert(input_parse_move(bad[i], &move) == INPUT_INVALID);
    int value;
    assert(input_integer(" 5555\n", 1024, 65535, &value) && value == 5555);
    assert(!input_integer("5555x", 1024, 65535, &value));
    assert(!input_integer("65536", 1024, 65535, &value));
    assert(!input_integer("", 0, 4, &value));
    FILE *stream = tmpfile();
    assert(stream != NULL);
    fputs("12345678901234567890\n0 0 0 1\n", stream);
    rewind(stream);
    char line[12];
    assert(input_line(stream, line, sizeof(line)) == INPUT_INVALID);
    assert(input_line(stream, line, sizeof(line)) == INPUT_OK);
    assert(input_parse_move(line, &move) == INPUT_OK);
    assert(input_line(stream, line, sizeof(line)) == INPUT_EOF);
    fclose(stream);
    puts("PASS strict parsing, numeric overflow, quit/EOF, overlong-line recovery");
}

static void test_random_games(void)
{
    int outcomes[3] = {0,0,0};
    for (int game = 0; game < 1000; ++game) {
        Board board;
        board_init(&board);
        for (int step = 0; step < EDGE_COUNT; ++step) {
            Move moves[EDGE_COUNT];
            int count = board_moves(&board, moves);
            int current = board.current;
            int before = board.score[current];
            assert(count == EDGE_COUNT - step);
            int gain = board_apply(&board, moves[next_random() % (unsigned)count]);
            assert(gain >= 0 && gain <= 2);
            assert(board.score[current] == before + gain);
            assert(board.current == (gain > 0 ? current : 1-current));
            assert(board_invariant(&board));
        }
        assert(board_finished(&board));
        assert(board.score[0] + board.score[1] == BOX_COUNT);
        ++outcomes[board_winner(&board) + 1];
        Move move;
        assert(!bot_choose(&board, &move, NULL));
    }
    assert(outcomes[0] > 0 && outcomes[1] > 0 && outcomes[2] > 0);
    puts("PASS 1000 randomized complete games, 49000 moves, A/B wins and ties");
}

/* Independent full minimax on final small positions: absolute final scores,
 * ordinary max/min, no memoization and no future-score negamax recurrence. */
static int reference_value(const Board *board, int perspective)
{
    if (board_finished(board))
        return board->score[perspective] - board->score[1-perspective];
    int best = board->current == perspective ? -100 : 100;
    Move moves[EDGE_COUNT];
    int count = board_moves(board, moves);
    for (int i = 0; i < count; ++i) {
        Board child = *board;
        (void)board_apply(&child, moves[i]);
        int value = reference_value(&child, perspective);
        if ((board->current == perspective && value > best) ||
            (board->current != perspective && value < best))
            best = value;
    }
    return best;
}

static void test_bot(void)
{
    for (int trial = 0; trial < 20; ++trial) {
        Board board;
        board_init(&board);
        while (board.lines_left > 7) {
            Move moves[EDGE_COUNT];
            int count = board_moves(&board, moves);
            (void)board_apply(&board, moves[next_random() % (unsigned)count]);
        }
        int perspective = board.current;
        int expected = reference_value(&board, perspective);
        int past = board.score[perspective] - board.score[1-perspective];
        Board before = board;
        Move choice;
        BotStats stats;
        assert(bot_choose(&board, &choice, &stats));
        assert(memcmp(&board, &before, sizeof(board)) == 0);
        assert(stats.exact && stats.depth == 7);
        assert(stats.value + past == expected);
        assert(board_apply(&board, choice) >= 0);
        assert(reference_value(&board, perspective) == expected);
    }
    Board board;
    board_init(&board);
    Move move;
    BotStats stats;
    assert(bot_choose(&board, &move, &stats));
    assert(board_valid_move(&board, move));
    assert(!stats.exact && stats.depth >= 1 && stats.depth <= 5);
    assert(stats.nodes <= BOT_NODE_BUDGET + 1);
    /* All choices must stay valid through a hard-vs-random full game. */
    int steps = 0;
    while (!board_finished(&board)) {
        if (board.current == 0) {
            assert(bot_choose(&board, &move, &stats));
        } else {
            Move moves[EDGE_COUNT];
            int count = board_moves(&board, moves);
            move = moves[next_random() % (unsigned)count];
        }
        assert(board_apply(&board, move) >= 0);
        assert(board_invariant(&board));
        ++steps;
    }
    assert(steps == EDGE_COUNT);
    puts("PASS exact bot vs independent minimax (20 positions), bounded search, full game");
}

int main(void)
{
    test_coordinates();
    test_captures();
    test_input();
    test_random_games();
    test_bot();
    puts("ALL CORE TESTS PASSED");
    return 0;
}
