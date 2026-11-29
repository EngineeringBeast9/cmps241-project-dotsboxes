#include "bot.h"
#include <limits.h>
#include <string.h>

/* Exact endgames memoize the remaining-edge subset. Player names and past
 * scores do not affect the value of future play, so one value per subset
 * suffices. Value is future boxes for the mover minus future boxes for rival. */
typedef struct {
    Move moves[BOT_EXACT_LIMIT];
    signed char cache[1U << BOT_EXACT_LIMIT];
    unsigned long nodes;
} Exact;

static int exact_value(Exact *ctx, const Board *board, unsigned mask)
{
    int best = -BOX_COUNT - 1;
    if (mask == 0)
        return 0;
    if (ctx->cache[mask] != SCHAR_MIN)
        return ctx->cache[mask];
    ++ctx->nodes;
    for (int i = 0; i < BOT_EXACT_LIMIT; ++i) {
        if ((mask & (1U << i)) != 0) {
            Board child = *board;
            int gain = board_apply(&child, ctx->moves[i]);
            int next = exact_value(ctx, &child, mask & ~(1U << i));
            int value = gain > 0 ? gain + next : -next;
            if (value > best)
                best = value;
        }
    }
    ctx->cache[mask] = (signed char)best;
    return best;
}

typedef struct { Move move; int priority; } Candidate;
typedef struct { unsigned long nodes; bool exhausted; } Search;

static int exposed(const Board *board)
{
    int count = 0;
    for (int r = 0; r < BOX_ROWS; ++r)
        for (int c = 0; c < BOX_COLS; ++c)
            count += board_box_sides(board, r, c) == 3;
    return count;
}

/* Estimate the forced capture run after opening a chain; unlike just counting
 * three-sided boxes, this follows newly exposed boxes until the run ends. */
static int capture_run(Board board)
{
    int total = 0;
    bool found;
    do {
        found = false;
        for (int edge = 0; edge < EDGE_COUNT; ++edge) {
            if (!board_has_edge(&board, edge)) {
                Board child = board;
                int gain = board_apply(&child, edge_to_move(edge));
                if (gain > 0) {
                    total += gain;
                    board = child;
                    found = true;
                    break;
                }
            }
        }
    } while (found);
    return total;
}

static int candidates(const Board *board, Candidate choices[EDGE_COUNT], bool chains)
{
    Move moves[EDGE_COUNT];
    int count = board_moves(board, moves);
    for (int i = 0; i < count; ++i) {
        Board child = *board;
        int gain = board_apply(&child, moves[i]);
        int danger = exposed(&child);
        int priority = gain * 10000 - danger * 100;
        if (chains && gain == 0 && danger > 0)
            priority -= 200 * capture_run(child);
        /* Stable insertion ordering: captures, safe moves, small sacrifices. */
        int j = i;
        while (j > 0 && choices[j - 1].priority < priority) {
            choices[j] = choices[j - 1];
            --j;
        }
        choices[j] = (Candidate){moves[i], priority};
    }
    return count;
}

static int evaluate(const Board *board)
{
    /* Current mover can immediately take all forced captures; this is only a
     * horizon heuristic, not a claim of optimal chain control. */
    return capture_run(*board) * 100;
}

static int search(Search *ctx, const Board *board, int depth, int alpha, int beta)
{
    Candidate choices[EDGE_COUNT];
    int count, best = -100000;
    if (++ctx->nodes > BOT_NODE_BUDGET) {
        ctx->exhausted = true;
        return 0;
    }
    if (board_finished(board))
        return 0;
    if (depth == 0)
        return evaluate(board);
    count = candidates(board, choices, false);
    for (int i = 0; i < count; ++i) {
        Board child = *board;
        int gain = board_apply(&child, choices[i].move) * 100;
        int value;
        if (gain > 0)
            value = gain + search(ctx, &child, depth - 1, alpha - gain, beta - gain);
        else
            value = -search(ctx, &child, depth - 1, -beta, -alpha);
        if (ctx->exhausted)
            return 0;
        if (value > best)
            best = value;
        if (value > alpha)
            alpha = value;
        if (alpha >= beta)
            break;
    }
    return best;
}

bool bot_choose(const Board *board, Move *move, BotStats *stats)
{
    BotStats result = {0, 0, false, 0};
    if (board_finished(board))
        return false;
    if (board->lines_left <= BOT_EXACT_LIMIT) {
        Exact ctx;
        Move all_moves[EDGE_COUNT];
        int count = board_moves(board, all_moves);
        unsigned mask = (1U << count) - 1U;
        int best = -BOX_COUNT - 1;
        memset(ctx.cache, (unsigned char)SCHAR_MIN, sizeof(ctx.cache));
        memcpy(ctx.moves, all_moves, (size_t)count * sizeof(Move));
        ctx.nodes = 0;
        for (int i = 0; i < count; ++i) {
            Board child = *board;
            int gain = board_apply(&child, ctx.moves[i]);
            int next = exact_value(&ctx, &child, mask & ~(1U << i));
            int value = gain > 0 ? gain + next : -next;
            if (value > best) {
                best = value;
                *move = ctx.moves[i];
            }
        }
        result = (BotStats){ctx.nodes, count, true, best};
    } else {
        Candidate choices[EDGE_COUNT];
        Search ctx = {0, false};
        int count = candidates(board, choices, true);
        *move = choices[0].move;
        for (int depth = 1; depth <= 5; ++depth) {
            int best = -100000;
            Move iteration = *move;
            for (int i = 0; i < count; ++i) {
                Board child = *board;
                int gain = board_apply(&child, choices[i].move) * 100;
                int value = gain > 0
                    ? gain + search(&ctx, &child, depth - 1, best - gain, 100000)
                    : -search(&ctx, &child, depth - 1, -100000, -best);
                if (ctx.exhausted)
                    break;
                if (value > best) {
                    best = value;
                    iteration = choices[i].move;
                }
            }
            if (ctx.exhausted)
                break; /* discard partially searched iteration */
            *move = iteration;
            result.depth = depth;
            result.value = best / 100;
        }
        result.nodes = ctx.nodes;
    }
    if (stats != NULL)
        *stats = result;
    return board_valid_move(board, *move);
}
