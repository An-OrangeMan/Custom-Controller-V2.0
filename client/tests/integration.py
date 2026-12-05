"""Real Windows EXE <-> TCP MQTT broker <-> independent Python decoder checks."""
import argparse
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]


def read_events(path):
    return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines() if line]


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def wait_ready(process, path):
    until = time.monotonic() + 12
    while time.monotonic() < until:
        if process.poll() is not None:
            raise AssertionError(f"simulator exited: {process.returncode}")
        if path.exists():
            return
        time.sleep(0.05)
    raise AssertionError("simulator ready timeout")


def scenario(name, exe, env, output, *, freeze=False, reconnect=False):
    folder = output / name
    folder.mkdir(parents=True)
    port = free_port()
    ready = folder / "ready.json"
    client_log, sim_log = folder / "client.jsonl", folder / "simulator.jsonl"
    stderr = (folder / "process-output.log").open("w", encoding="utf-8")
    simulator = None
    client = None

    def start_sim():
        ready.unlink(missing_ok=True)
        proc = subprocess.Popen(
            [sys.executable, "-m", "sim.simulator", "--port", str(port),
             "--log", str(sim_log), "--ready-file", str(ready)],
            cwd=ROOT, stdout=stderr, stderr=stderr,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        wait_ready(proc, ready)
        return proc

    try:
        simulator = start_sim()
        duration = 12 if reconnect else 8
        args = [str(exe), "--port", str(port), "--log", str(client_log),
                "--self-test", str(duration)]
        if freeze:
            args += ["--freeze-at-ms", "3000"]
        if name == "normal":
            args += ["--screenshot", str(ROOT / "docs" / "windows-p1.png")]
        client = subprocess.Popen(args, cwd=ROOT, env=env, stdout=stderr, stderr=stderr)
        if reconnect:
            time.sleep(4)
            simulator.terminate()
            simulator.wait(timeout=8)
            time.sleep(1.2)
            simulator = start_sim()
        assert client.wait(timeout=duration + 15) == 0, "client exited unsuccessfully"
        events = read_events(client_log)
        peers = read_events(sim_log)
        sent = [e for e in events if e["event"] == "sent"]
        echoes = [e for e in events if e["event"] == "echo"]
        accepted = [e for e in peers if e["event"] == "accepted"]
        assert len(sent) >= 150 and len(echoes) >= 100, (len(sent), len(echoes))
        by_id = {(e["session"], e["sequence"]): e for e in sent}
        peer_bytes = {e["raw"] for e in accepted}
        for echo in echoes:
            origin = by_id[(echo["session"], echo["sequence"])]
            assert echo["raw"] == origin["raw"] and echo["raw"] in peer_bytes
            assert len(bytes.fromhex(echo["raw"])) == 48
        assert any(e["flags"] & 1 for e in sent), "test never entered following"
        assert any(abs(e["joints"][0]) > .1 for e in echoes), "axes never changed"
        # Check every one-second sliding window, including recovery periods.
        left = 0
        max_hz = 0
        for right, e in enumerate(sent):
            while e["t_ms"] - sent[left]["t_ms"] >= 1000:
                left += 1
            max_hz = max(max_hz, right - left + 1)
        assert max_hz <= 75, max_hz
        sessions = []
        for e in sent:
            if e["session"] not in sessions:
                sessions.append(e["session"])
                assert not e["flags"] & 1, "new session began enabled"
        if name == "normal":
            assert len(sessions) == 1, "normal input spuriously rotated session"
            average_hz = (len(sent) - 1) * 1000 / (sent[-1]["t_ms"] - sent[0]["t_ms"])
            assert 45 <= average_hz <= 51, average_hz
            enabled_at = next(i for i, e in enumerate(sent) if e["flags"] & 1)
            assert all(e["flags"] & 1 for e in sent[enabled_at:]), "normal flow lost follow authorization"
        if freeze or reconnect:
            assert len(sessions) >= 2, "failure did not rotate session"
            assert all(not e["flags"] & 1 for e in sent if e["session"] != sessions[0]), "auto-rearm after fault"
            assert any(e["session"] == sessions[-1] for e in echoes), "no echo after recovery"
        if freeze:
            assert any("100 ms" in e.get("reason", "") for e in events)
            assert max(b["t_ms"] - a["t_ms"] for a, b in zip(sent, sent[1:])) >= 400
        if reconnect:
            assert sum(e["event"] == "connected" for e in events) >= 2
        return {"scenario": name, "sent": len(sent), "echoes": len(echoes),
                "sessions": len(sessions), "max_messages_per_second": max_hz,
                "mean_rtt_ms": round(sum(e["rtt_ms"] for e in echoes) / len(echoes), 2),
                "result": "PASS"}
    finally:
        for proc in (client, simulator):
            if proc is not None and proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=5)
        stderr.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=ROOT / "build" / "RMTerminal.exe")
    parser.add_argument("--toolchain", type=Path,
                        default=Path.home() / ".cache/rm-client-toolchain/msys64/ucrt64")
    parser.add_argument("--packaged", action="store_true", help="Do not add compiler DLL directories")
    parser.add_argument("--normal-only", action="store_true")
    args = parser.parse_args()
    env = os.environ.copy()
    if not args.packaged:
        env["PATH"] = str(args.toolchain / "bin") + os.pathsep + env["PATH"]
        env["QT_PLUGIN_PATH"] = str(args.toolchain / "share/qt6/plugins")
    else:
        env.pop("QT_PLUGIN_PATH", None)
        env.pop("QT_QPA_PLATFORM_PLUGIN_PATH", None)
        system_root = os.environ.get("SystemRoot", r"C:\Windows")
        env["PATH"] = os.pathsep.join([os.path.join(system_root, "System32"), system_root])
    output = ROOT / "logs" / ("integration-" + time.strftime("%Y%m%d-%H%M%S"))
    output.mkdir(parents=True)
    results = [scenario("normal", args.exe.resolve(), env, output)]
    if not args.normal_only:
        results.append(scenario("input-timeout", args.exe.resolve(), env, output, freeze=True))
        results.append(scenario("broker-restart", args.exe.resolve(), env, output, reconnect=True))
    report = {"platform": sys.platform, "python": sys.version.split()[0],
              "executable": str(args.exe.resolve()), "packaged": args.packaged,
              "log_directory": str(output), "results": results}
    path = ROOT / "docs" / ("packaged-test-results.json" if args.packaged else "integration-results.json")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
