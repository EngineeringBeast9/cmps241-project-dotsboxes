#include <stdio.h>
#include "board.h"
#include "display.h"
#include "input.h"
#include "bot.h"

static void run_game(int vs_bot) {
    Board board;
    board_init(&board);

    int r1, c1, r2, c2;

    while (!board_finished(&board)) {
        print_board(&board);

        if (vs_bot && board.current == 1) {
            Move m = bot_choose(&board);
            printf("Bot (Player B) plays: %d %d %d %d\n", m.r1, m.c1, m.r2, m.c2);
            board_apply(&board, m);
        } else {
            if (!get_valid_move(&board, (char)('A' + board.current), &r1, &c1, &r2, &c2))
                return;
            board_apply(&board, (Move){r1, c1, r2, c2});
        }

        print_scores(&board);
    }

    print_board(&board);
    print_winner(&board);
}

int main(void) {
    while (1) {
        show_menu();
        fflush(stdout);
        int choice = get_menu_choice();

        if (choice == 1) {
            run_game(0);
        } else if (choice == 2) {
            run_game(1);
        } else if (choice == 3) {
            printf("\nRules: Connect two adjacent dots by entering their row and column coordinates.\n");
            printf("Completing the 4th side of a box claims it with your initial and grants an extra turn!\n\n");
        } else if (choice == 4 || choice == 0) {
            printf("Exiting Dots and Boxes. Goodbye!\n");
            break;
        }
    }
    return 0;
}
