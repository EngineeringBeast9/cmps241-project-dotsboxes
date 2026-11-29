# Dots and Boxes: Design, Implementation and Verification

**Course project, Fall 2026/27**  
**Team members:** [Insert both student names and IDs]  
**Submission date:** [Insert actual date]

## Abstract

This project implements the Dots and Boxes pencil-and-paper game as a modular C console application. Its fixed board contains 4 rows and 5 columns of boxes, enclosed by 5 rows and 6 columns of dots. It supports local play between players A and B and a hard-level computer opponent. Moves are validated before the board changes. A player who completes one or two boxes receives the points and plays again, and the game ends when all 20 boxes have owners. The application is designed to compile on a small Linux distribution, including Alpine Linux, and to run automatically on the VM's first console. Optional networking allows two machines to exchange moves and demonstrates synchronized multithreaded I/O.

## 1. Requirements and rules

The project specification divides work into local two-player play, a stronger bot, and an optional network/multithreading extension. A move joins horizontally or vertically adjacent dots. An already occupied edge cannot be selected again. Each completed box belongs to the player who placed its fourth side; the owner initial appears inside that square. The final score equals the number of owned boxes.

For the 4 x 5 board:

| Quantity | Value |
|---|---:|
| Dot rows and columns | 5 x 6 |
| Boxes | 4 x 5 = 20 |
| Horizontal edges | 5 x 5 = 25 |
| Vertical edges | 4 x 6 = 24 |
| Total unique moves | 49 |

The input order is `row1 column1 row2 column2`, following the sample console output in the specification. For example, `0 4 0 3` draws the horizontal line between dots (0,4) and (0,3).

## 2. Software design

The source is separated into headers under `include/` and implementations under `src/`, compiled by the `Makefile`. The design separates game rules and state from terminal interaction and AI choice. This makes it possible to exercise rule checks and the bot in automated tests without typing into the console.

The board model stores all 49 edge-occupancy bits inside one 64-bit unsigned integer, together with a `owner[4][5]` box array, both scores, whose turn it is, and the number of undrawn edges. Edge IDs 0 to 24 encode the horizontal lines, and IDs 25 to 48 encode the vertical lines. For a move, the program first confirms that both endpoints are in range, differ by exactly one row or column, and identify an unused edge. Only then does it update the board.

Each edge touches at most two boxes. After adding it, the program examines the neighboring boxes, checking their four enclosing edges. When all four exist and a box has no previous owner, the current player claims it and increments the score. The move returns the number of newly claimed boxes (0, 1, or 2). If the result is zero, the turn changes; otherwise the same player continues.

The terminal display writes the dot coordinates, drawn lines, claimed squares, and current score after moves. The loop terminates after all 20 boxes have been claimed and compares the two scores, including the possibility of a tie.

## 3. Validation and error handling

The input parser must reject non-numeric or incomplete input, coordinates outside the board, a diagonal or long edge, repeated edges, and illegal commands. Invalid input must not mutate the board or consume a turn. The program separates move validation from move application so tests can assert that an invalid operation leaves every game field unchanged.

Legal double-box captures are especially important: a shared edge can be the fourth side of both neighboring boxes. The implementation must claim both in one move and give the moving player an extra turn.

## 4. Hard-level bot strategy

The AI examines the current legal moves. It prioritizes immediate box captures and avoids giving its opponent easy captures when safe alternatives exist. Endgame situations require considering sequences of forced captures and the fact that claiming a box preserves the turn. A search-based policy can assess these consequences more accurately than choosing a uniformly random legal edge.

The implementation uses a bounded adversarial search for general midgame decisions and a more exact endgame search when relatively few edges remain. Search states include both edge occupancy and the player to move. The transition correctly preserves the player when a box is completed, an important detail because ordinary alternating-turn minimax would model this game incorrectly. The terminal utility is the difference between the bot's and the human's box totals.

To control computation on the 49-edge board, search depth is limited to five plies, with a budget of 25,000 search nodes and move ordering based on immediate captures and avoiding exposed boxes. Near the end, when at most 14 undrawn edges remain, a memoized subset search evaluates all remaining move combinations. This makes the bot substantially stronger than a random player without claiming that every earlier position is solved optimally.

## 5. Complexity analysis

Let `R` and `C` be the numbers of box rows and columns, `B = R*C` the number of boxes, and `E = R*(C+1) + (R+1)*C` the number of available edges. The project fixes R=4, C=5 and E=49, but variable-size notation makes the algorithm costs meaningful.

| Operation | Worst-case time | Explanation |
|---|---|---|
| Check an edge's legality | O(1) | Bounds, adjacency, and one edge occupancy check |
| Check whether a specific box is complete | O(1) | Inspect exactly four edges |
| Apply a move and award adjacent boxes | O(1) | At most two boxes border the selected edge |
| Print the complete board | O(RC) | Traverse all dots, edges, and boxes |
| List all legal moves | O(E) | Inspect each possible edge |
| Rank immediate captures and safe moves | O(E*B + E²) | Each candidate scans boxes; insertion ordering can shift E choices |
| Chain-exposure ordering at the root | O(B*E² + E²) | A candidate may trigger a forced-capture simulation with repeated edge scans |
| Depth-limited adversarial search | O(E^d * (E*B + E² + B*E)) upper bound | Up to E branches per ply, each with ordering/evaluation; pruning and a node budget reduce actual work |
| Memoized exact endgame over `k` edges | O(k 2^k) time, O(2^k) states | Each edge subset is solved once with up to k transitions |

The O(1) move-update bound excludes screen redrawing and search for the AI's move. The full interactive turn includes display time O(RC); a bot turn additionally includes the search cost.

## 6. Build, debugging and automated tests

The program is built with GCC using warning flags and debugging symbols. The repository provides build, test, and cleaning targets. On the final source revision, the team should save real logs of these commands:

```sh
make clean
make
make test
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./dots
gdb --args ./dots
```

In GDB, place breakpoints in the move-validation, move-application, and bot-choice functions, step through an invalid move, and inspect the board and scores. In Valgrind, play a complete game or use automated inputs so that both the game loop and the exit path run. Check for invalid memory reads/writes, uninitialized values, and leaked heap blocks. A successful compilation and test run are necessary but do not replace a full Valgrind session on the target system.

Required game test categories include: empty board, valid horizontal and vertical edges, each invalid input class, single-box capture, shared-edge double-box capture, retention of turn after capture, no mutation on an invalid move, a tie and a winner, and bot choice of only legal free edges. Repeated bot-vs-bot runs can stress the endgame and guarantee that play eventually stops when no edges remain.

On the development Linux environment, `make test` passed the complete unit and integration suite. Its unit checks exercised 1,000 complete randomized games (49,000 legal moves) and 20 exact endgames compared against an independently written minimax reference. Integration checks included a 49-move console session, a synchronized two-process TCP game, and malformed/duplicate/illegal network messages. The full core and CLI/TCP integration suites also passed under AddressSanitizer, UndefinedBehaviorSanitizer, and LeakSanitizer. A further 50 full hard-bot self-play games terminated correctly. See `docs/verification.txt` for the actual recorded summary and the limits of this verification.

**Verification evidence:** The development system does not have `gdb` or `valgrind` installed. Append actual GDB and Valgrind transcripts from Alpine to this report before submission. Do not substitute example text for observed outputs. Screenshots of the working Alpine VM must also be captured from that VM.

## 7. Alpine Linux console deployment

Alpine Linux is a small distribution with no desktop environment required for this game. Build the binary inside the VM to link against Alpine's own C runtime. Configure BusyBox `init` to launch `/usr/local/bin/dots` on tty1 instead of a login/getty prompt; retain another tty for recovery. Full steps, backup instructions, and a verification checklist are in `vm/README.md`.

The VM requirement is satisfied only after demonstrating a genuine reboot directly into the console game without typing a username or password. This result cannot be proved merely by compiling the source on another Linux host.

## 8. Optional network programming and synchronization

The optional extension connects two machines over TCP so that one player hosts and the other joins. The computers must agree on the same initial board and exchange legal moves in order. The receiver thread handles inbound network data while the main thread continues the game loop. Shared state between threads is protected by a mutex (and a condition variable if the thread needs to wake the waiting game loop), avoiding unsynchronized access.

For a complete bonus demonstration, run the host and client on separate networked machines or VMs. Show consistent boards and scores after each remote move, as well as behavior when the peer disconnects. Record the host command, client command, port, and synchronization mechanism used by the actual implementation.

## 9. Demo checklist and contributions

During the oral presentation, both students should be able to explain state representation, edge validation, capture detection, turn retention, bot search, complexity, Makefile targets, GDB/Valgrind workflows, and boot autostart. If claiming the optional bonus, demonstrate two-machine network play and the role of locks.

**Team contribution statement:** [Insert truthful responsibilities and GitHub commit links for both students.]  
**Alpine VM evidence:** [Insert real screenshot and version.]  
**Debugging evidence:** [Insert actual logs and describe bugs fixed.]

## Reference

AUB, *Fall 2026/27 Course Project: Dots and Boxes*, supplied project specification and sample console screenshots.
