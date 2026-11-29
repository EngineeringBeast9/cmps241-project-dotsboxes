# Dots and Boxes in C

Console Dots and Boxes for the AUB Fall 2026/27 course project. The board has **4 rows × 5 columns of boxes**, represented by **5 × 6 dots**. Two people can play locally, or a human can play against a hard-level computer opponent.

## Quick start

```sh
make
./dots
```

The program uses a numeric move: `row1 col1 row2 col2`. For example, `0 4 0 3` joins two adjacent dots in row 0. Indices start at zero; rows range from `0` to `4` and columns from `0` to `5`.

Rules:

- A legal move connects two neighboring dots horizontally or vertically and cannot repeat an existing line.
- Completing a square awards it to the moving player. A single line may complete two squares.
- Capturing one or more squares earns another turn.
- Play ends when all 20 squares belong to a player. The larger score wins; equal scores mean a tie.

The display uses `-` for horizontal lines, `|` for vertical lines, and player letters inside claimed boxes.

Main menu:

1. Player vs Player
2. Player A vs Hard Bot B
3. Host network game (optional bonus)
4. Join network game (optional bonus)
0. Quit

Additional command-line options:

```sh
./dots --help
./dots --self-play 50           # 50 complete bot-vs-bot stress games
./dots --host 5555              # host on a trusted LAN
./dots --join 192.168.1.10 5555 # replace with host's actual IP
```

The network protocol is intended for controlled laboratory networks. It does not provide authentication or TLS encryption; do not expose its port to the public internet.

## Files

| Location | Purpose |
|---|---|
| `include/`, `src/` | Modular C headers and implementations |
| `Makefile` | Compile, test, and debug-friendly build options |
| `tests/` | Automated game-logic and bot tests |
| `vm/` | Alpine Linux installation and console autostart |
| `docs/` | Report, presentation, and debugging/complexity guidance |

## Build and quality checks

Run on Linux with `gcc` and `make` installed:

```sh
make clean
make
make test
make sanitize
```

Run the game under Valgrind on a Linux machine with `valgrind` installed:

```sh
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./dots
```

Debug with GDB:

```sh
gdb --args ./dots
# (gdb) break main
# (gdb) run
# (gdb) next
# (gdb) backtrace
```

The included report and any debugging claims must reflect **real output from the submitted revision**. Do not submit placeholder logs or claim you ran the Alpine VM if you have not done so.

## Alpine VM deployment

The course requires a small Linux distribution without a desktop and a game that launches at boot without requesting login credentials. Read [`vm/README.md`](vm/README.md) for installation, rebuild, autostart, and verification steps. Build the executable **inside Alpine** to ensure a compatible musl-linked binary.

## Team workflow

1. Both teammates read the implementation and tests.
2. Commit working increments with meaningful messages to the GitHub repository. Use separate branches and review each other's changes.
3. Demonstrate the actual GDB/Valgrind workflow and the boot-to-game Alpine VM.
4. Submit the final report and presentation with Sprint 2 (November 29). The optional networking/multithreading sprint is due December 3, subject to the instructor's submission instructions.
5. Package the source and support files as `group-name.DotsAndBoxes.zip` (replace `group-name` with your team name) and upload to Moodle in addition to GitHub.

## Scope and integrity

The core application and tests can be compiled and checked here. Successful boot/autostart on a real Alpine VM, GitHub commits by each team member, GDB/Valgrind logs generated on the target, and the oral demo need to be performed in your own environment. The author names, actual test evidence, and VM screenshots should be added before formal submission.

## Team

- Malek
- Ali
