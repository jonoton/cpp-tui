#!/usr/bin/env python3
"""PTY smoke test runner for cpp-tui example binaries (Linux/macOS).

Launches each example binary in a sized pseudo-terminal, verifies it renders
non-empty output without crashing, sends its exit key (Ctrl+C), and asserts a
clean exit code 0 within the timeout.
"""

from __future__ import annotations

import fcntl
import os
import pty
import select
import signal
import struct
import subprocess
import sys
import termios
import time

NON_INTERACTIVE = {"version_check", "nested_border_test"}


def run_non_interactive(binary: str, timeout: float = 5.0) -> tuple[bool, str]:
    try:
        res = subprocess.run(
            [binary],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=timeout,
            check=False,
        )
    except subprocess.TimeoutExpired:
        return False, f"timed out after {timeout:.1f}s"
    if res.returncode != 0:
        return False, f"exit code {res.returncode}: {res.stderr.decode(errors='replace').strip()}"
    if not res.stdout:
        return False, "produced no output"
    return True, f"exit 0 ({len(res.stdout)} bytes)"


def run_pty_example(
    binary: str,
    cols: int = 120,
    rows: int = 34,
    settle_secs: float = 0.4,
    exit_timeout: float = 3.0,
    cwd: str | None = None,
) -> tuple[bool, str]:
    pid, fd = pty.fork()
    if pid == 0:
        try:
            if cwd:
                os.chdir(cwd)
            fcntl.ioctl(
                sys.stdout.fileno(),
                termios.TIOCSWINSZ,
                struct.pack("HHHH", rows, cols, 0, 0),
            )
            os.environ.update(
                TERM="xterm-256color",
                COLORTERM="truecolor",
                LANG="C.UTF-8",
                LC_ALL="C.UTF-8",
            )
            os.execv(binary, [binary])
        finally:
            os._exit(127)

    buf = bytearray()
    exited_status = None
    eof = False

    def poll_child() -> bool:
        nonlocal exited_status
        if exited_status is not None:
            return True
        wpid, status = os.waitpid(pid, os.WNOHANG)
        if wpid == pid:
            exited_status = status
            return True
        return False

    def drain(duration: float) -> None:
        nonlocal eof
        deadline = time.monotonic() + duration
        while time.monotonic() < deadline:
            if poll_child():
                return
            remaining = max(0.0, deadline - time.monotonic())
            if not eof:
                r, _, _ = select.select([fd], [], [], min(0.05, remaining))
                if r:
                    try:
                        chunk = os.read(fd, 65536)
                        if not chunk:
                            eof = True
                        else:
                            buf.extend(chunk)
                    except OSError:
                        # On Linux, PTY master raises EIO when slave closes on exit.
                        eof = True
            else:
                time.sleep(min(0.02, remaining))
        poll_child()

    try:
        # Let the app start up and paint at least one frame
        drain(settle_secs)

        # Send Ctrl+C (universal exit in App::run when nothing is selected)
        if exited_status is None:
            try:
                os.write(fd, b"\x03")
            except OSError:
                pass
            drain(exit_timeout)

        if exited_status is None:
            try:
                os.kill(pid, signal.SIGKILL)
                _, exited_status = os.waitpid(pid, 0)
            except OSError:
                pass
            return False, f"did not exit within {exit_timeout:.1f}s after Ctrl+C ({len(buf)} bytes)"
    finally:
        try:
            os.close(fd)
        except OSError:
            pass

    if os.WIFSIGNALED(exited_status):
        sig = os.WTERMSIG(exited_status)
        return False, f"killed by signal {sig} ({len(buf)} bytes)"
    code = os.WEXITSTATUS(exited_status)
    if code != 0:
        return False, f"exit code {code} ({len(buf)} bytes)"
    if not buf:
        return False, "exited 0 but rendered 0 bytes"
    return True, f"exit 0 ({len(buf)} bytes)"


def main() -> int:
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} BINARY [BINARY ...]", file=sys.stderr)
        return 2

    binaries = sys.argv[1:]
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    examples_dir = os.path.join(repo_root, "examples")
    passed = 0
    failed = 0

    for binary in binaries:
        name = os.path.basename(binary)
        if name in NON_INTERACTIVE:
            ok, msg = run_non_interactive(binary)
        else:
            # Run editor inside examples/ so FileExplorer(".") doesn't scan build/vendor trees
            cwd = examples_dir if name == "editor" else None
            ok, msg = run_pty_example(binary, cwd=cwd)
        status = "PASS" if ok else "FAIL"
        print(f"  [{status}] {name}: {msg}")
        if ok:
            passed += 1
        else:
            failed += 1

    print(f"\nSmoke tests: {passed} passed, {failed} failed ({passed + failed} total)")
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
