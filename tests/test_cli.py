#!/usr/bin/env python3
"""Black-box CLI and real TCP integration tests; Python stdlib only."""
import socket
import subprocess
import sys
import threading

PROGRAM = sys.argv[1] if len(sys.argv) > 1 else "./dots"


def run(args, text="", timeout=120):
    return subprocess.run([PROGRAM, *args], input=text, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          timeout=timeout, check=False)


def assert_ok(condition, message):
    if not condition:
        raise AssertionError(message)


def opening_scripts():
    """Independent game model partitions a complete deterministic game by player."""
    edges = [(r, c, r, c + 1) for r in range(5) for c in range(5)]
    edges += [(r, c, r + 1, c) for r in range(4) for c in range(6)]
    drawn, owned = set(), set()
    scores, scripts, current = [0, 0], [[], []], 0
    for move in edges:
        scripts[current].append(" ".join(map(str, move)))
        drawn.add(move)
        gain = 0
        for r in range(4):
            for c in range(5):
                sides = {(r, c, r, c+1), (r+1, c, r+1, c+1),
                         (r, c, r+1, c), (r, c+1, r+1, c+1)}
                if (r, c) not in owned and sides <= drawn:
                    owned.add((r, c))
                    gain += 1
        scores[current] += gain
        if gain == 0:
            current = 1-current
    return edges, scripts, scores


def start_host():
    # Release a kernel-assigned loopback port immediately before binding it.
    # Retry is unnecessary in this isolated test environment; startup is checked.
    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        port = reservation.getsockname()[1]
    host = subprocess.Popen([PROGRAM, "--host", str(port)], text=True,
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT)
    first = host.stdout.readline()
    assert_ok("Hosting on TCP port" in first, first)
    return host, port


def exchange_peer(payload, expected):
    host, port = start_host()
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=5) as peer:
            peer.sendall(b"DAB1 4 5\n")
            handshake = b""
            while not handshake.endswith(b"\n"):
                handshake += peer.recv(1)
            assert_ok(handshake == b"DAB1 4 5\n", repr(handshake))
            host.stdin.write("0 0 0 1\n")
            host.stdin.flush()
            own_move = b""
            while not own_move.endswith(b"\n"):
                own_move += peer.recv(1)
            assert_ok(own_move.startswith(b"MOVE 1 "), repr(own_move))
            peer.sendall(payload)
            peer.shutdown(socket.SHUT_WR)
            output = host.communicate(timeout=10)[0]
            assert_ok(expected in output, output)
    finally:
        if host.poll() is None:
            host.kill()
            host.communicate()


def test_handshake_and_idle_disconnect():
    host, port = start_host()
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=5) as peer:
            peer.sendall(b"DAB9 4 5\n")
            output = host.communicate(timeout=10)[0]
            assert_ok(host.returncode != 0 and "handshake failed" in output, output)
    finally:
        if host.poll() is None:
            host.kill()
            host.communicate()
    host, port = start_host()
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=5) as peer:
            # Fragmented transport must not be mistaken for a complete frame.
            for part in (b"D", b"AB1 ", b"4", b" 5\n"):
                peer.sendall(part)
            handshake = b""
            while not handshake.endswith(b"\n"):
                handshake += peer.recv(1)
            assert_ok(handshake == b"DAB1 4 5\n", repr(handshake))
        # Keep stdin open and empty: disconnect must wake the idle human prompt.
        host.wait(timeout=5)
        output = host.communicate(timeout=5)[0]
        assert_ok(host.returncode != 0 and "disconnected" in output, output)
    finally:
        if host.poll() is None:
            host.kill()
            host.communicate()


def main():
    result = run(["--help"])
    assert_ok(result.returncode == 0 and "--host" in result.stdout, result.stdout)
    for args in (["--invalid"], ["--host", "0"], ["--self-play", "0"],
                 ["--self-play", "2x"], ["--join", "localhost", "65536"]):
        assert_ok(run(args).returncode != 0, repr(args))
    result = run([], "bogus\n9\n1\nabc\n0 0 1 1\n0 0 0 1\n0 1 0 0\nq\n0\n")
    for message in ("Choose a number", "Invalid input", "Invalid move",
                    "already drawn", "Match ended", "Goodbye"):
        assert_ok(message in result.stdout, result.stdout)
    result = run([], "x" * 1000 + "\n0\n")
    assert_ok("Goodbye" in result.stdout, result.stdout)
    result = run([], "1\n")
    assert_ok(result.returncode == 0 and "without a result" in result.stdout, result.stdout)
    edges, scripts, scores = opening_scripts()
    moves = "\n".join(" ".join(map(str, edge)) for edge in edges)
    result = run([], "1\n" + moves + "\n0\n")
    scoreline = f"A {scores[0]} - B {scores[1]}"
    assert_ok("Game over:" in result.stdout and scoreline in result.stdout, result.stdout)
    assert_ok(result.stdout.count("Lines left:") == 50, "Expected redraw after all 49 moves")
    result = run([], "2\n0 0 0 1\nq\n0\n")
    assert_ok("Bot:" in result.stdout and result.returncode == 0, result.stdout)
    print("PASS CLI arguments, menu, invalid input, EOF, 49-move PvP, bot turn")

    host, port = start_host()
    client = subprocess.Popen([PROGRAM, "--join", "127.0.0.1", str(port)], text=True,
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT)
    outputs = {}
    errors = []

    def finish(name, process, text):
        try:
            outputs[name] = process.communicate(text, timeout=30)[0]
        except Exception as error:
            errors.append(error)

    workers = [threading.Thread(target=finish, args=("host", host, "\n".join(scripts[0])+"\n")),
               threading.Thread(target=finish, args=("client", client, "\n".join(scripts[1])+"\n"))]
    try:
        for worker in workers:
            worker.start()
        for worker in workers:
            worker.join(timeout=35)
        assert_ok(not errors, repr(errors))
        for name, process in (("host", host), ("client", client)):
            assert_ok(process.returncode == 0, outputs.get(name, name))
            assert_ok("Game over:" in outputs[name] and scoreline in outputs[name], outputs[name])
            assert_ok(outputs[name].count("Lines left:") == 50, outputs[name])
    finally:
        for process in (host, client):
            if process.poll() is None:
                process.kill()
                process.wait()
    print("PASS complete two-process TCP game: synchronized score and all 49 moves")
    exchange_peer(b"MOVE 9 0 1 0 2\n", "Protocol error")
    exchange_peer(b"MOVE 2 0 0 0 1\n", "Protocol error")
    exchange_peer(b"MOVE 2 0 0 1 1\n", "Protocol error")
    exchange_peer(b"nonsense\n", "Invalid network message")
    exchange_peer(b"x" * 200, "oversized frame")
    exchange_peer(b"", "disconnected")
    test_handshake_and_idle_disconnect()
    print("PASS TCP sequencing, duplicate/illegal moves, malformed/oversized frames, disconnect")
    print("PASS protocol version rejection, fragmented handshake, idle-prompt disconnect")
    print("ALL INTEGRATION TESTS PASSED")


if __name__ == "__main__":
    main()
