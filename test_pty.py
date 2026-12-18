"""Smoke-test the local sl and lll binaries with a real Linux pseudoterminal."""

import fcntl
import os
import select
import signal
import struct
import subprocess
import termios
import time


def run(command, term, interrupt=False, tiny=False):
    master, slave = os.openpty()

    def resize(rows, cols):
        size = struct.pack("HHHH", rows, cols, 0, 0)
        fcntl.ioctl(slave, termios.TIOCSWINSZ, size)

    def drain(seconds, until=lambda: False):
        deadline = time.monotonic() + seconds
        while not until():
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                break
            if select.select([master], [], [], min(remaining, 0.02))[0]:
                output.extend(os.read(master, 65536))

    output = bytearray()
    process = None
    try:
        rows, cols = (4, 12) if tiny else (24, 80)
        resize(rows, cols)
        before = termios.tcgetattr(slave)
        env = dict(os.environ, TERM=term)
        for var in ("LINES", "COLUMNS"):
            env.pop(var, None)
        process = subprocess.Popen(command, stdin=slave, stdout=slave, stderr=slave,
                                   env=env, start_new_session=True)

        def ready():
            return bool(output) and not (termios.tcgetattr(slave)[3] & termios.ICANON)

        drain(2, lambda: process.poll() is not None or ready())
        assert process.poll() is None and ready(), output[-300:]
        if interrupt:
            process.send_signal(signal.SIGINT)
        else:
            if not tiny:
                # Use xterm's application cursor keys while curses keypad is on.
                for keys in (b" ", b"rcs", b"nw+-", b"\x1bOD\x1bOC", b"\x1bOA\x1bOB",
                             b"p", b"p", b"?", b"?", b"x"):
                    os.write(master, keys)
                    drain(0.07)
                for rows, cols in [(4, 12), (30, 100)]:
                    resize(rows, cols)
                    # The child has no controlling terminal, so signal it explicitly.
                    process.send_signal(signal.SIGWINCH)
                    drain(0.12)
            assert process.poll() is None, output[-300:]
            os.write(master, b"q")
        drain(2, lambda: process.poll() is not None)
        assert process.returncode in ((0, 130) if interrupt else (0,)), (
            process.returncode, output[-300:])
        assert termios.tcgetattr(slave) == before, "terminal settings not restored"
        print("PASS", *command, term, "SIGINT" if interrupt else "q")
    finally:
        if process is not None and process.poll() is None:
            process.kill()
            process.wait()
        os.close(master)
        os.close(slave)


if __name__ == "__main__":
    run(["./sl", "-i"], "xterm-256color")
    run(["./lll", "-i"], "vt100")
    run(["./lll"], "xterm-256color", tiny=True)
    run(["./sl", "-i"], "vt100", interrupt=True)
