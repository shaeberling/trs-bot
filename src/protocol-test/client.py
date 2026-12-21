#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["pyserial>=3.5"]
# ///

"""Exercises the Pico firmware over USB serial. See PROTOCOL.md."""

import argparse
import readline  # noqa: F401 (gives input() line editing and history)
import statistics
import sys
import time

import serial
from serial.tools import list_ports

RASPBERRY_PI_VID = 0x2E8A


def find_port() -> str:
    """Find the Pico's serial port by its USB vendor ID."""
    ports = [p.device for p in list_ports.comports() if p.vid == RASPBERRY_PI_VID]
    if not ports:
        sys.exit("No Pico found. Is it plugged in and flashed?")
    if len(ports) > 1:
        sys.exit(f"Found several ports, pick one with --port: {', '.join(ports)}")
    return ports[0]


def send(pico: serial.Serial, command: str) -> str:
    """Send a command and return its reply, printing any comments."""
    pico.write(f"{command}\n".encode("ascii", errors="replace"))
    while True:
        line = pico.readline().decode("ascii", errors="replace")
        if not line.endswith("\n"):
            sys.exit(f"No reply to {command!r} (got {line!r})")
        line = line.strip()
        if not line.startswith("#"):
            return line
        print(line)


def held_ms(reply: str) -> int:
    """Parse the time out of the reply to an R command."""
    letter, ms = reply.split()
    assert letter == "R", reply
    return int(ms)


def test_latency(pico: serial.Serial, count: int = 200) -> None:
    times_ms = []
    for _ in range(count):
        start = time.perf_counter()
        send(pico, "V")
        times_ms.append((time.perf_counter() - start) * 1000)
    print(
        f"Round trip over {count} commands: "
        f"median {statistics.median(times_ms):.2f} ms, "
        f"min {min(times_ms):.2f} ms, max {max(times_ms):.2f} ms"
    )


def test_errors(pico: serial.Serial) -> None:
    for command in ["X", "P", "P abc 40", "P 16 40", "R 99", "S NOPE 1"]:
        reply = send(pico, command)
        assert reply.startswith("E "), f"{command!r} replied {reply!r}"
    print("Bad commands: all rejected")


def test_tap(pico: serial.Serial, pin: int) -> None:
    """A press must end by itself."""
    assert send(pico, f"P {pin} 40") == "P"
    time.sleep(0.2)
    assert held_ms(send(pico, f"R {pin}")) == -1, "tap didn't expire"
    print("Tap: released by itself")


def test_release(pico: serial.Serial, pin: int) -> None:
    """Release a press before it expires."""
    assert send(pico, f"P {pin} 250") == "P"
    time.sleep(0.1)
    ms = held_ms(send(pico, f"R {pin}"))
    assert 90 <= ms <= 200, f"held for {ms} ms"
    print(f"Early release: held for {ms} ms (expected about 100)")


def test_hold(pico: serial.Serial, pin: int) -> None:
    """Hold a key past the 250 ms limit by renewing the press."""
    for _ in range(20):
        assert send(pico, f"P {pin} 200") == "P"
        time.sleep(0.05)
    ms = held_ms(send(pico, f"R {pin}"))
    assert 1000 <= ms <= 1500, f"held for {ms} ms"
    print(f"Hold: held for {ms} ms (expected a bit over 1000)")


def interact(pico: serial.Serial) -> None:
    """Send the commands that the user types, until Ctrl-D or Ctrl-C."""
    print("Type a command, such as P 15 40. Ctrl-D to quit.")
    while True:
        try:
            command = input("> ").strip()
        except (EOFError, KeyboardInterrupt):
            print()
            return
        # The Pico doesn't reply to blank lines or comments.
        if command and not command.startswith("#"):
            print(send(pico, command))


def run_tests(pico: serial.Serial, pin: int) -> None:
    try:
        test_latency(pico)
        test_errors(pico)
        for test in [test_tap, test_release, test_hold]:
            test(pico, pin)
            time.sleep(0.5)
    finally:
        send(pico, "C")
    print("All passed")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "-i", "--interactive", action="store_true", help="type commands instead of running the tests"
    )
    parser.add_argument("--port", help="serial port (default: find the Pico)")
    parser.add_argument("--pin", type=int, default=15, help="GPIO pin to press (default: 15)")
    args = parser.parse_args()

    try:
        with serial.Serial(args.port or find_port(), timeout=1) as pico:
            print(f"Connected to {pico.port}, firmware {send(pico, 'V')}")
            if args.interactive:
                interact(pico)
            else:
                run_tests(pico, args.pin)
    except serial.SerialException as e:
        sys.exit(f"Serial port error: {e}")


if __name__ == "__main__":
    main()
