"""Windows launcher lifecycle regression tests against the packaged client."""
import os
from pathlib import Path
import socket
import subprocess
import time
import unittest

import psutil

ROOT = Path(__file__).resolve().parents[1]
EXE = os.path.normcase(str(ROOT / "dist/RMTerminal/RMTerminal.exe"))
SHELL = str(Path(os.environ.get("SystemRoot", r"C:\Windows")) /
            "System32/WindowsPowerShell/v1.0/powershell.exe")


def apps(port):
    found = []
    for process in psutil.process_iter(["name", "exe", "cmdline"]):
        try:
            if os.path.normcase(process.info["exe"] or "") != EXE:
                continue
            args = process.info["cmdline"] or []
            if "--port" in args and args[args.index("--port") + 1] == str(port):
                found.append(process)
        except (psutil.Error, IndexError):
            continue
    return found


def launch(port):
    return subprocess.Popen(
        [SHELL, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
         str(ROOT / "scripts/run-demo.ps1"), "-Port", str(port), "-NoDialog"],
        cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        creationflags=subprocess.CREATE_NO_WINDOW)


def wait_until(predicate, timeout=25):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(.1)
    raise AssertionError("Condition did not become true before timeout")


def is_listening(port):
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=.2):
            return True
    except OSError:
        return False


def close_apps(port):
    for process in apps(port):
        subprocess.run([SHELL, "-NoProfile", "-Command",
                        f"(Get-Process -Id {process.pid}).CloseMainWindow() | Out-Null"],
                       creationflags=subprocess.CREATE_NO_WINDOW, timeout=10, check=True)


@unittest.skipUnless(os.name == "nt", "Windows launcher only")
class LauncherTests(unittest.TestCase):
    def test_concurrent_and_repeated_launch_reuses_then_cleans_up(self):
        with socket.socket() as reservation:
            reservation.bind(("127.0.0.1", 0))
            port = reservation.getsockname()[1]
        processes = []
        try:
            processes.extend([launch(port), launch(port)])
            wait_until(lambda: len(apps(port)) == 1 and is_listening(port))
            client_pid = apps(port)[0].pid
            wait_until(lambda: sum(p.poll() is not None for p in processes) == 1)
            finished = next(p for p in processes if p.poll() is not None)
            self.assertEqual(finished.returncode, 0, finished.communicate())
            duplicate = launch(port)
            processes.append(duplicate)
            stdout, stderr = duplicate.communicate(timeout=15)
            self.assertEqual(duplicate.returncode, 0, (stdout, stderr))
            self.assertEqual([p.pid for p in apps(port)], [client_pid])
            self.assertTrue(is_listening(port))
            close_apps(port)
            for process in processes:
                stdout, stderr = process.communicate(timeout=15)
                self.assertEqual(process.returncode, 0, (stdout, stderr))
            wait_until(lambda: not apps(port) and not is_listening(port), timeout=10)
            # Mutex ownership and port must both be released for a subsequent launch.
            restarted = launch(port)
            processes.append(restarted)
            wait_until(lambda: len(apps(port)) == 1 and is_listening(port))
            close_apps(port)
            stdout, stderr = restarted.communicate(timeout=15)
            self.assertEqual(restarted.returncode, 0, (stdout, stderr))
            wait_until(lambda: not apps(port) and not is_listening(port), timeout=10)
        finally:
            close_apps(port)
            for process in processes:
                if process.poll() is None:
                    try:
                        process.wait(timeout=10)
                    except subprocess.TimeoutExpired:
                        process.terminate()
                        process.wait(timeout=5)
                process.communicate()

    def test_unrelated_listener_is_not_reused_or_terminated(self):
        with socket.socket() as server:
            server.bind(("127.0.0.1", 0))
            server.listen(10)
            port = server.getsockname()[1]
            process = launch(port)
            stdout, stderr = process.communicate(timeout=15)
            self.assertEqual(process.returncode, 1, (stdout, stderr))
            self.assertIn(b"no matching RM Terminal window", stderr)
            self.assertFalse(apps(port))
            self.assertTrue(is_listening(port))


if __name__ == "__main__":
    unittest.main()
