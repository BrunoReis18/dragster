#!/usr/bin/env python3
"""
Dragster 2026 — Parameter Tuning CLI

Interactive tool to tune parameters on the Pico 2 W over Wi-Fi.

Usage:
    python3 tune.py <pico_ip>                     # interactive mode
    python3 tune.py <pico_ip> list                # list all parameters
    python3 tune.py <pico_ip> get lambda_accel    # get one parameter
    python3 tune.py <pico_ip> set lambda_accel 0.12  # set one parameter
    python3 tune.py <pico_ip> save                # persist to flash
    python3 tune.py <pico_ip> load                # load from flash
    python3 tune.py <pico_ip> defaults            # reset to defaults

Example interactive session:
    $ python3 tune.py 192.168.1.42
    DRAGSTER TUNE v1 — GET/SET/LIST/SAVE/LOAD/DEFAULTS
    > list
    lambda_accel=0.080000         # Acceleration slip ratio target
    lambda_brake=-0.060000        # Braking slip ratio target (negative)
    ...
    > set lambda_accel 0.12
    OK lambda_accel=0.120000
    > save
    OK saved
"""

import socket
import sys
import readline  # enables arrow keys and history in interactive mode

TUNE_PORT = 4244
TIMEOUT = 5


def send_command(sock: socket.socket, cmd: str) -> str:
    """Send a command and read the response."""
    sock.sendall((cmd + "\n").encode())

    # Read until we get a complete response
    # For LIST, we read until "---\n"
    # For others, we read one line
    response = ""
    while True:
        try:
            chunk = sock.recv(4096).decode("utf-8", errors="replace")
        except socket.timeout:
            break
        if not chunk:
            break
        response += chunk

        # For single-line responses, one recv is enough
        if cmd.strip().upper() not in ("LIST",):
            break
        # For LIST, wait for the "---" terminator
        if "---\n" in response:
            break

    return response.strip()


def interactive_mode(host: str):
    """Run an interactive tuning session."""
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(TIMEOUT)

    try:
        sock.connect((host, TUNE_PORT))
    except (ConnectionRefusedError, TimeoutError, OSError) as e:
        print(f"Connection failed: {e}")
        print(f"Make sure the Pico is running and connected to Wi-Fi.")
        sys.exit(1)

    # Read welcome message
    welcome = sock.recv(4096).decode("utf-8", errors="replace").strip()
    print(welcome)

    try:
        while True:
            try:
                line = input("> ").strip()
            except (EOFError, KeyboardInterrupt):
                print("\nBye")
                break

            if not line:
                continue
            if line.lower() in ("quit", "exit", "q"):
                break

            response = send_command(sock, line)
            if response:
                print(response)

    finally:
        sock.close()


def one_shot(host: str, args: list):
    """Send a single command and print the response."""
    cmd = " ".join(args)

    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(TIMEOUT)

    try:
        sock.connect((host, TUNE_PORT))
    except (ConnectionRefusedError, TimeoutError, OSError) as e:
        print(f"Connection failed: {e}")
        sys.exit(1)

    # Discard welcome message
    sock.recv(4096)

    response = send_command(sock, cmd)
    if response:
        print(response)

    sock.close()


def main():
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} <pico_ip> [command] [args...]")
        print(f"       {sys.argv[0]} <pico_ip>                      # interactive")
        print(f"       {sys.argv[0]} <pico_ip> list                 # list params")
        print(f"       {sys.argv[0]} <pico_ip> get lambda_accel     # get param")
        print(f"       {sys.argv[0]} <pico_ip> set lambda_accel 0.12 # set param")
        print(f"       {sys.argv[0]} <pico_ip> save                 # save to flash")
        sys.exit(1)

    host = sys.argv[1]

    if len(sys.argv) == 2:
        interactive_mode(host)
    else:
        one_shot(host, sys.argv[2:])


if __name__ == "__main__":
    main()
