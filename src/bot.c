#include "bot.h"
#include <stdbool.h>

#define BOX_ROWS (ROWS - 1)
#define BOX_COLS (COLS - 1)
#define MAX_MOVES (ROWS * (COLS - 1) + (ROWS - 1) * COLS)

static int count_box_sides(const Board *b, int br, int bc) {
    int sides = 0;
    if (b->h[br][bc])     sides++;
    if (b->h[br + 1][bc]) sides++;
    if (b->v[br][bc])     sides++;
    if (b->v[br][bc + 1]) sides++;
    return sides;
}

static bool is_move_available(const Board *b, Move m) {
    if (m.r1 == m.r2) {
        int r = m.r1;
        int c = (m.c1 < m.c2) ? m.c1 : m.c2;
        if (r < 0 || r >= ROWS || c < 0 || c >= COLS - 1) return false;
        return b->h[r][c] == 0;
    } else if (m.c1 == m.c2) {
        int r = (m.r1 < m.r2) ? m.r1 : m.r2;
        int c = m.c1;
        if (r < 0 || r >= ROWS - 1 || c < 0 || c >= COLS) return false;
        return b->v[r][c] == 0;
    }
    return false;
}

static int generate_moves(const Board *b, Move moves[MAX_MOVES]) {
    int count = 0;
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS - 1; c++) {
            if (b->h[r][c] == 0) {
                moves[count++] = (Move){r, c, r, c + 1};
            }
        }
    }
    for (int r = 0; r < ROWS - 1; r++) {
        for (int c = 0; c < COLS; c++) {
            if (b->v[r][c] == 0) {
                moves[count++] = (Move){r, c, r + 1, c};
            }
        }
    }
    return count;
}

static void evaluate_move_impact(const Board *b, Move m, int *boxes_completed, int *gives_third_side) {
    *boxes_completed = 0;
    *gives_third_side = 0;

    int adj_r[2], adj_c[2], adj_count = 0;

    if (m.r1 == m.r2) {
        int r = m.r1;
        int c = (m.c1 < m.c2) ? m.c1 : m.c2;
        if (r > 0)        { adj_r[adj_count] = r - 1; adj_c[adj_count] = c; adj_count++; }
        if (r < BOX_ROWS) { adj_r[adj_count] = r;     adj_c[adj_count] = c; adj_count++; }
    } else {
        int r = (m.r1 < m.r2) ? m.r1 : m.r2;
        int c = m.c1;
        if (c > 0)        { adj_r[adj_count] = r; adj_c[adj_count] = c - 1; adj_count++; }
        if (c < BOX_COLS) { adj_r[adj_count] = r; adj_c[adj_count] = c;     adj_count++; }
    }

    for (int i = 0; i < adj_count; i++) {
        int sides = count_box_sides(b, adj_r[i], adj_c[i]);
        if (sides == 3) {
            (*boxes_completed)++;
        } else if (sides == 2) {
            (*gives_third_side)++;
        }
    }
}

static Move get_missing_edge(const Board *b, int br, int bc) {
    if (b->h[br][bc] == 0)     return (Move){br, bc, br, bc + 1};
    if (b->h[br + 1][bc] == 0) return (Move){br + 1, bc, br + 1, bc + 1};
    if (b->v[br][bc] == 0)     return (Move){br, bc, br + 1, bc};
    return (Move){br, bc + 1, br + 1, bc + 1};
}

static bool connected_open(const Board *b, int r1, int c1, int r2, int c2) {
    if (r1 == r2) {
        int shared_col = (c1 < c2) ? c2 : c1;
        return b->v[r1][shared_col] == 0;
    } else {
        int shared_row = (r1 < r2) ? r2 : r1;
        return b->h[shared_row][c1] == 0;
    }
}

typedef struct {
    int length;
    Move entry_move;
    bool is_loop;
} Chain;

static void dfs_chain(const Board *b, int r, int c, bool visited[BOX_ROWS][BOX_COLS],
                      int *len, Move *sample_move, int *degree_two_nodes) {
    visited[r][c] = true;
    (*len)++;

    int open_neighbors = 0;
    const int dr[4] = {-1, 1, 0, 0};
    const int dc[4] = {0, 0, -1, 1};

    for (int d = 0; d < 4; d++) {
        int nr = r + dr[d];
        int nc = c + dc[d];
        if (nr >= 0 && nr < BOX_ROWS && nc >= 0 && nc < BOX_COLS) {
            if (connected_open(b, r, c, nr, nc)) {
                open_neighbors++;
                if (sample_move->r1 == -1) {
                    if (r == nr) {
                        int sc = (c < nc) ? nc : c;
                        *sample_move = (Move){r, sc, r + 1, sc};
                    } else {
                        int sr = (r < nr) ? nr : r;
                        *sample_move = (Move){sr, c, sr, c + 1};
                    }
                }
                if (!visited[nr][nc] && count_box_sides(b, nr, nc) >= 2) {
                    dfs_chain(b, nr, nc, visited, len, sample_move, degree_two_nodes);
                }
            }
        }
    }

    if (open_neighbors == 2) {
        (*degree_two_nodes)++;
    }

    if (sample_move->r1 == -1) {
        if (b->h[r][c] == 0)          *sample_move = (Move){r, c, r, c + 1};
        else if (b->h[r + 1][c] == 0) *sample_move = (Move){r + 1, c, r + 1, c + 1};
        else if (b->v[r][c] == 0)     *sample_move = (Move){r, c, r + 1, c};
        else if (b->v[r][c + 1] == 0) *sample_move = (Move){r, c + 1, r + 1, c + 1};
    }
}

static bool try_capture_with_double_cross(const Board *b, const Move moves[MAX_MOVES],
                                          int num_moves, bool has_safe_moves, Move *out) {
    for (int i = 0; i < num_moves; i++) {
        int completed = 0, third = 0;
        evaluate_move_impact(b, moves[i], &completed, &third);
        if (completed == 2) {
            *out = moves[i];
            return true;
        }
    }

    int capturable_boxes = 0;
    int cap_r = -1, cap_c = -1;
    for (int r = 0; r < BOX_ROWS; r++) {
        for (int c = 0; c < BOX_COLS; c++) {
            if (count_box_sides(b, r, c) == 3) {
                capturable_boxes++;
                cap_r = r;
                cap_c = c;
            }
        }
    }

    if (capturable_boxes == 0) return false;

    if (!has_safe_moves && capturable_boxes == 2) {
        int remaining_two_sided = 0;
        for (int r = 0; r < BOX_ROWS; r++) {
            for (int c = 0; c < BOX_COLS; c++) {
                if (count_box_sides(b, r, c) == 2) remaining_two_sided++;
            }
        }

        if (remaining_two_sided >= 2) {
            const int dr[4] = {-1, 1, 0, 0};
            const int dc[4] = {0, 0, -1, 1};
            for (int d = 0; d < 4; d++) {
                int nr = cap_r + dr[d];
                int nc = cap_c + dc[d];
                if (nr >= 0 && nr < BOX_ROWS && nc >= 0 && nc < BOX_COLS) {
                    if (count_box_sides(b, nr, nc) == 3 && connected_open(b, cap_r, cap_c, nr, nc)) {
                        Move shared;
                        if (cap_r == nr) {
                            int sc = (cap_c < nc) ? nc : cap_c;
                            shared = (Move){cap_r, sc, cap_r + 1, sc};
                        } else {
                            int sr = (cap_r < nr) ? nr : cap_r;
                            shared = (Move){sr, cap_c, sr, cap_c + 1};
                        }
                        if (is_move_available(b, shared)) {
                            *out = shared;
                            return true;
                        }
                    }
                }
            }
        }
    }

    *out = get_missing_edge(b, cap_r, cap_c);
    return true;
}

static bool try_safe_move(const Board *b, const Move moves[MAX_MOVES], int num_moves, Move *out) {
    for (int i = 0; i < num_moves; i++) {
        int completed = 0, third = 0;
        evaluate_move_impact(b, moves[i], &completed, &third);
        if (completed == 0 && third == 0) {
            *out = moves[i];
            return true;
        }
    }
    return false;
}

static Move choose_smallest_chain_move(const Board *b, const Move moves[MAX_MOVES], int num_moves) {
    bool visited[BOX_ROWS][BOX_COLS] = {{false}};
    Chain best_chain = {999, {-1, -1, -1, -1}, false};

    for (int r = 0; r < BOX_ROWS; r++) {
        for (int c = 0; c < BOX_COLS; c++) {
            if (!visited[r][c] && count_box_sides(b, r, c) == 2) {
                int len = 0;
                int deg2 = 0;
                Move sample = {-1, -1, -1, -1};
                dfs_chain(b, r, c, visited, &len, &sample, &deg2);

                bool is_loop = (len >= 4 && deg2 == len);
                int effective_cost = is_loop ? (len + 2) : len;

                if (sample.r1 != -1 && effective_cost < best_chain.length) {
                    best_chain.length = effective_cost;
                    best_chain.entry_move = sample;
                    best_chain.is_loop = is_loop;
                }
            }
        }
    }

    if (best_chain.entry_move.r1 != -1 && is_move_available(b, best_chain.entry_move)) {
        return best_chain.entry_move;
    }

    return moves[0];
}

Move bot_choose(const Board *b) {
    Move moves[MAX_MOVES];
    int num_moves = generate_moves(b, moves);

    if (num_moves == 0) {
        return (Move){0, 0, 0, 1};
    }

    Move safe_move;
    bool has_safe = try_safe_move(b, moves, num_moves, &safe_move);

    Move capture_move;
    if (try_capture_with_double_cross(b, moves, num_moves, has_safe, &capture_move)) {
        return capture_move;
    }

    if (has_safe) {
        return safe_move;
    }

    return choose_smallest_chain_move(b, moves, num_moves);
}
