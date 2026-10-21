#!/usr/bin/env python3
"""Send the original a command through its own remote control.

    tools/ac_command.py pit            # car 0 back to its PIT spot (0x4b)
    tools/ac_command.py restart        # restart the current session (0x44)
    tools/ac_command.py raw 0x4f 2     # any command byte, with an argument byte

`UDPCommandListener` (acs.exe 0x1401d0f30, docs/functions/acs.md) listens on UDP
9666 on every interface; under CrossOver the bottle's socket is a host socket,
so 127.0.0.1 reaches it. One datagram per command: byte 0 the command, byte 1
the argument where the command uses one.
"""
import socket
import sys

PORT = 9666  # htons(0x25c2), UDPCommandListener::UDPCommandListener
NAMED = {
    "pit": 0x4B,        # car 0 -> goToSpawnPosition("PIT")
    "pit-menu": 0x4C,   # the same, then the ESC menu's race control screen
    "restart": 0x44,    # RaceManager::restartCurrentSession
    "start": 0x45,      # Sim::startGame
    "skip": 0x51,       # RaceManager::skipCurrentSession
    "gentle-stop": 0x50,  # car 0 -> CarAvatar::setGentleStop(true)
}


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    if sys.argv[1] == "raw":
        command = int(sys.argv[2], 0)
        argument = int(sys.argv[3], 0) if len(sys.argv) > 3 else 0
    elif sys.argv[1] in NAMED:
        command = NAMED[sys.argv[1]]
        argument = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0
    else:
        print(f"unknown command {sys.argv[1]}; known: {', '.join(NAMED)}, raw")
        return 2
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.sendto(bytes([command, argument]), ("127.0.0.1", PORT))
    print(f"sent 0x{command:02x} {argument} to 127.0.0.1:{PORT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
