#!/usr/bin/env python3
"""Terminal client for calc_server.py. Protocol: README.md."""

import socket
import sys
from socket import AF_UNIX, SOCK_STREAM

SOCKET = "/tmp/calc.sock"

# Unknown operation names are shown as-is.
MENU = {"ADD": "Add", "SUB": "Subtract", "MUL": "Multiply", "DIV": "Divide"}


def connect(path):
    try:
        sock = socket.socket(AF_UNIX, SOCK_STREAM)
        sock.connect(path)
        file = sock.makefile("rw", encoding="ascii", newline="\n")
        return sock, file
    except (FileNotFoundError, ConnectionRefusedError):
        print(f"Cannot connect to {path}: is the server running?")
        sys.exit(1)


def send(file, line):
    file.write(line + "\n")
    file.flush()


def receive(file):
    line = file.readline()
    if not line:
        print("Server closed the connection.")
        sys.exit(1)
    return line.strip().split()


def read_announcement(file):
    fields = receive(file)
    if fields[0] == "ERR":
        print(" ".join(fields))
        sys.exit(1)
    elif fields[0] != "OPS":
        print(f"Unexpected announcement: {' '.join(fields)}")
        sys.exit(1)
    ops = []
    for field in fields[1:]:
        if ":" not in field:
            print(f"Invalid operation field: {field}")
            sys.exit(1)
        name, symbol = field.split(":", 1)
        ops.append((name, symbol))
    return ops


def read_int(prompt):
    while True:
        try:
            return int(input(prompt))
        except ValueError:
            print("Not a number, try again.")


def main():
    sock, file = connect(SOCKET)
    ops = read_announcement(file)
    choices = {str(i): name for i, (name, _) in enumerate(ops, 1)}
    exit_choice = str(len(ops) + 1)

    while True:
        for key, name in choices.items():
            print(f"({key}) {MENU.get(name, name)} 2 numbers")
        print(f"({exit_choice}) Exit")

        choice = input("Enter command: ").strip()
        if choice == exit_choice:
            break
        if choice not in choices:
            print("Invalid command.\n")
            continue

        a = read_int("Enter operand 1: ")
        b = read_int("Enter operand 2: ")
        print("Sending request...")
        send(file, f"CALC {choices[choice]} {a} {b}")

        reply = receive(file)
        if reply[0] == "ACK":
            print("Request OKAY...")
            print("Receiving response...")
            reply = receive(file)
        if reply[0] == "RESULT":
            print(f"Result is {reply[1]}!")
        else:
            print("Error: " + " ".join(reply[1:]))

        print()

    file.close()
    sock.close()


if __name__ == "__main__":
    try:
        main()
    except (KeyboardInterrupt, EOFError):
        print()
