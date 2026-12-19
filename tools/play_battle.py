#!/usr/bin/env python3
"""Plays a few moves in a battle in progress, without intervention: looks for a swap that forms a row of 3 and makes
it with the pad (like `pcsx2_play.py`). It serves to take the game to victory/defeat to photograph the
end-of-battle screens.

Usage: py -3.11 tools/play_battle.py [MOVES]   (default 6)
[Read] Grid: 8 columns of 9 rows of 8 bytes, gem type in the first byte, row 0 off screen (`battle_screen.board`); the
marked cell (byte +4) is the cursor. A press of 8 frames moves the cursor by one cell ([Verified]).
"""
import sys
import time

import battle_screen as battle
import pcsx2_play as play
from pcsx2_watch_gold import DebugServer


def grid(server):
    cells = server.read(server.word(battle.gp_global(server, 0x1A87D0)), 8 * 9 * 8)
    return [[cells[c * 72 + r * 8] for c in range(8)] for r in range(1, 9)], cells


def cursor(cells):
    marked = [(c, r - 1) for c in range(8) for r in range(1, 9) if cells[c * 72 + r * 8 + 4]]
    return marked[-1] if marked else None


def has_match(board, kind=None):
    for r in range(8):
        for c in range(8):
            if board[r][c] == 0 or (kind and board[r][c] != kind):
                continue
            if c < 6 and board[r][c] == board[r][c + 1] == board[r][c + 2]:
                return True
            if r < 6 and board[r][c] == board[r + 1][c] == board[r + 2][c]:
                return True
    return False


PORT = 0  # pad port used (1 = second pad)
SKULL = 5  # [Verified] type of the skull in the grid


def find_swap(board):
    return find_swap_of(board, SKULL) or find_swap_of(board, None)


def find_swap_of(board, kind):
    for r in range(8):
        for c in range(8):
            for dc, dr, button in ((1, 0, "right"), (0, 1, "down")):
                c2, r2 = c + dc, r + dr
                if c2 > 7 or r2 > 7:
                    continue
                board[r][c], board[r2][c2] = board[r2][c2], board[r][c]
                good = has_match(board, kind)
                board[r][c], board[r2][c2] = board[r2][c2], board[r][c]
                if good:
                    return (c, r), button
    return None


def move_cursor(server, here, target):
    while here[0] != target[0] or here[1] != target[1]:
        if here[0] < target[0]:
            button, here = "right", (here[0] + 1, here[1])
        elif here[0] > target[0]:
            button, here = "left", (here[0] - 1, here[1])
        elif here[1] < target[1]:
            button, here = "down", (here[0], here[1] + 1)
        else:
            button, here = "up", (here[0], here[1] - 1)
        play.press(server, button, 8, PORT)
        time.sleep(0.4)


def main():
    server = DebugServer()
    for _ in range(int(sys.argv[1]) if len(sys.argv) > 1 else 6):
        board, cells = grid(server)
        here = cursor(cells)
        swap = find_swap(board)
        if here is None or swap is None:
            print("niente da fare (cursore o scambio non trovati)")
            time.sleep(3)
            continue
        target, button = swap
        move_cursor(server, here, target)
        play.press(server, "cross", 4, PORT)
        time.sleep(0.4)
        play.press(server, button, 8, PORT)
        print(f"scambio {target} verso {button}")
        time.sleep(6)


if __name__ == "__main__":
    main()
