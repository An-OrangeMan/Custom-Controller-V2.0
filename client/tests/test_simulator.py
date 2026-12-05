"""Run: .venv/Scripts/python.exe -m unittest discover -s tests -p test_simulator.py -v"""

import json
import math
from pathlib import Path
import queue
import socket
import subprocess
import sys
import tempfile
import threading
import time
import unittest

import paho.mqtt.client as mqtt

from sim.protocol import (
    CustomByteBlock, CustomControl, ECHO_MAGIC, PAYLOAD_STRUCT, ProtocolError,
    SessionGate, WATCHDOG_NS, decode_control, decode_payload, encode_echo,
)


def payload(session=1, sequence=0, flags=4, **changes):
    fields = dict(version=1, mode=1, flags=flags, session=session, sequence=sequence,
                  tick=123, joints=(0.0, 0.5, -0.5, 1.0, -1.0, 3.0), buttons=0,
                  mask=0x3F, fault=0, config=1)
    fields.update(changes)
    return PAYLOAD_STRUCT.pack(fields["version"], fields["mode"], fields["flags"],
                               fields["session"], fields["sequence"], fields["tick"],
                               *fields["joints"], fields["buttons"], fields["mask"],
                               fields["fault"], fields["config"])


class ProtocolTests(unittest.TestCase):
    def test_golden_48_bytes(self):
        expected = bytes.fromhex(
            "0101040001000000000000007b000000"
            "000000000000003f000000bf0000803f000080bf00004040"
            "00003f0001000000")
        self.assertEqual(len(expected), 48)
        self.assertEqual(payload(), expected)
        self.assertEqual(decode_payload(expected).joints, (0, .5, -.5, 1, -1, 3))

    def test_protobuf_wire_and_optional(self):
        raw = payload()
        wire = CustomControl(data=raw).SerializeToString()
        self.assertEqual(wire, b"\x0a\x30" + raw)
        frame, decoded = decode_control(wire)
        self.assertEqual(decoded, raw)
        self.assertEqual(frame.config_id, 1)
        self.assertTrue(CustomControl(data=b"").HasField("data"))
        echo = CustomByteBlock.FromString(encode_echo(raw))
        self.assertEqual(echo.data, ECHO_MAGIC + raw)
        self.assertEqual(encode_echo(raw), b"\x0a\x34RME1" + raw)

    def test_bad_protobuf_and_missing(self):
        for wire, reason in ((b"\x0a\xff", "protobuf"), (b"", "data_missing"),
                             (b"\x0a\x00", "payload_length")):
            with self.subTest(wire=wire), self.assertRaisesRegex(ProtocolError, reason):
                decode_control(wire)

    def test_invalid_fields(self):
        cases = [({"version": 2}, "version"), ({"mode": 0}, "mode"),
                 ({"flags": 8}, "reserved_flags"), ({"session": 0}, "session_zero"),
                 ({"flags": 0}, "calibration_invalid"), ({"flags": 1}, "calibration_invalid"),
                 ({"mask": 0}, "valid_mask"), ({"mask": 0xFF}, "valid_mask"),
                 ({"fault": 1}, "fault_code"), ({"config": 0}, "config_zero")]
        for fields, reason in cases:
            with self.subTest(fields=fields), self.assertRaisesRegex(ProtocolError, reason):
                decode_payload(payload(**fields))

    def test_bad_lengths(self):
        for raw in (b"", payload()[:-1], payload() + b"\0"):
            with self.subTest(length=len(raw)), self.assertRaisesRegex(ProtocolError, "payload_length"):
                decode_payload(raw)

    def test_nonfinite_and_experimental_range(self):
        for angle in (math.nan, math.inf, -math.inf, 3.2, -3.2):
            reason = "joint_nonfinite" if not math.isfinite(angle) else "joint_range"
            with self.subTest(angle=angle), self.assertRaisesRegex(ProtocolError, reason):
                decode_payload(payload(joints=(angle, 0, 0, 0, 0, 0)))


class GateTests(unittest.TestCase):
    def setUp(self):
        self.gate = SessionGate()

    def accept(self, now=0, **kwargs):
        self.gate.accept(decode_payload(payload(**kwargs)), now)

    def test_new_session_requires_disabled(self):
        with self.assertRaisesRegex(ProtocolError, "session_requires_disabled"):
            self.accept(flags=5)
        self.assertIsNone(self.gate.session)
        self.accept()
        self.accept(sequence=1, flags=5, now=1)

    def test_duplicate_reverse_half_range_rejected(self):
        self.accept(sequence=10)
        for sequence in (10, 9, 0x8000000A):
            with self.subTest(sequence=sequence), self.assertRaisesRegex(ProtocolError, "sequence_not_forward"):
                self.accept(sequence=sequence, now=100)
        self.assertEqual(self.gate.last_accepted_ns, 0)

    def test_wraparound(self):
        self.accept(sequence=0xFFFFFFFE)
        self.accept(sequence=0xFFFFFFFF, now=1)
        self.accept(sequence=0, now=2)
        self.accept(sequence=1, now=3)
        with self.assertRaisesRegex(ProtocolError, "sequence_not_forward"):
            self.accept(sequence=0xFFFFFFFF, now=4)

    def test_retired_sessions_cannot_return(self):
        self.accept(session=7)
        self.accept(session=8, now=1)
        with self.assertRaisesRegex(ProtocolError, "retired_session"):
            self.accept(session=7, sequence=50, now=2)
        self.assertEqual(self.gate.session, 8)

    def test_capacity_never_evicts_old_sessions(self):
        self.gate = SessionGate(retired_limit=1)
        self.accept(session=1)
        self.accept(session=2, now=1)
        with self.assertRaisesRegex(ProtocolError, "retired_capacity"):
            self.accept(session=3, now=2)
        self.assertEqual(self.gate.retired, {1})
        self.assertEqual(self.gate.session, 2)

    def test_watchdog_exact_boundary_and_new_session_recovery(self):
        self.accept()
        self.assertFalse(self.gate.expire(WATCHDOG_NS - 1))
        self.assertTrue(self.gate.expire(WATCHDOG_NS))
        self.assertFalse(self.gate.expire(WATCHDOG_NS + 1))
        with self.assertRaisesRegex(ProtocolError, "watchdog_requires_new_session"):
            self.accept(sequence=1, flags=5, now=WATCHDOG_NS)
        self.accept(sequence=1, flags=4, now=WATCHDOG_NS + 1)
        with self.assertRaisesRegex(ProtocolError, "watchdog_requires_new_session"):
            self.accept(sequence=2, flags=5, now=WATCHDOG_NS + 2)
        self.accept(session=2, now=WATCHDOG_NS + 3)
        self.accept(session=2, sequence=1, flags=5, now=WATCHDOG_NS + 4)
        self.assertFalse(self.gate.timed_out)

    def test_accept_also_checks_timeout_without_poll(self):
        self.accept()
        with self.assertRaisesRegex(ProtocolError, "watchdog_requires_new_session"):
            self.accept(sequence=1, flags=5, now=WATCHDOG_NS)
        self.assertEqual(self.gate.last_accepted_ns, 0)


class TcpSmokeTests(unittest.TestCase):
    def test_retained_will_never_broadcast_or_store(self):
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            ready, log = root / "ready.json", root / "events.jsonl"
            process = subprocess.Popen([
                sys.executable, "-m", "sim.simulator", "--port", str(port),
                "--log", str(log), "--ready-file", str(ready), "--duration", "3",
            ], cwd=Path(__file__).resolve().parents[1], stdout=subprocess.PIPE,
               stderr=subprocess.STDOUT, text=True)
            observers = []
            will_client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="retained-will")
            received = queue.Queue()

            def observer(client_id):
                client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=client_id)
                subscribed = threading.Event()
                client.on_connect = lambda c, u, f, r, p: c.subscribe(
                    [("CustomControl", 0), ("CustomByteBlock", 0)])
                client.on_subscribe = lambda c, u, mid, reasons, p: subscribed.set()
                client.on_message = lambda c, u, message: received.put(message)
                client.connect("127.0.0.1", port, 10)
                client.loop_start()
                observers.append(client)
                self.assertTrue(subscribed.wait(2))

            try:
                deadline = time.monotonic() + 8
                while not ready.exists() and process.poll() is None and time.monotonic() < deadline:
                    time.sleep(.02)
                self.assertTrue(ready.exists(), "simulator failed to become ready")
                observer("will-live-observer")
                connected = threading.Event()
                will_client.on_connect = lambda c, u, f, r, p: connected.set()
                will_client.will_set("CustomControl", CustomControl(
                    data=payload(session=55)).SerializeToString(), qos=0, retain=True)
                will_client.connect("127.0.0.1", port, 10)
                deadline = time.monotonic() + 2
                while not connected.is_set() and time.monotonic() < deadline:
                    will_client.loop(timeout=.05)
                self.assertTrue(connected.is_set())
                # Drop TCP without sending MQTT DISCONNECT, triggering Last Will.
                will_client.socket().shutdown(socket.SHUT_RDWR)
                will_client.socket().close()
                deadline = time.monotonic() + 1
                rejected = False
                while time.monotonic() < deadline:
                    records = [json.loads(line) for line in log.read_text(encoding="utf-8").splitlines()]
                    rejected = any(event["event"] == "reject" and event.get("reason") == "retained"
                                   and event.get("source") == "will" for event in records)
                    if rejected:
                        break
                    time.sleep(.01)
                self.assertTrue(rejected, "retained Last Will was not rejected")
                observer("will-late-observer")  # Must not receive stored retained Will either.
                with self.assertRaises(queue.Empty):
                    received.get(timeout=.2)
                output, _ = process.communicate(timeout=8)
                self.assertEqual(process.returncode, 0, output)
                records = [json.loads(line) for line in log.read_text(encoding="utf-8").splitlines()]
                self.assertFalse(any(event["event"] == "accepted" for event in records))
            finally:
                for client in observers:
                    client.disconnect()
                    client.loop_stop()
                will_client.disconnect()
                if process.poll() is None:
                    process.kill()
                process.communicate(timeout=5)

    def test_real_broker_peer_and_retained_rejection(self):
        # Prefer the documented smoke port; use a free port if already occupied.
        with socket.socket() as probe:
            try:
                probe.bind(("127.0.0.1", 13333))
            except OSError:
                probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            ready, log = root / "ready.json", root / "events.jsonl"
            process = subprocess.Popen([
                sys.executable, "sim/simulator.py", "--port", str(port),
                "--log", str(log), "--ready-file", str(ready), "--duration", "3",
            ], cwd=Path(__file__).resolve().parents[1], stdout=subprocess.PIPE,
               stderr=subprocess.STDOUT, text=True)
            client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="sim-test")
            echoes = queue.Queue()
            subscribed = threading.Event()
            client.on_connect = lambda c, u, f, r, p: c.subscribe("CustomByteBlock", qos=0)
            client.on_subscribe = lambda c, u, mid, reasons, p: subscribed.set()
            client.on_message = lambda c, u, message: echoes.put(message)
            loop_started = False
            try:
                deadline = time.monotonic() + 8
                while not ready.exists() and process.poll() is None and time.monotonic() < deadline:
                    time.sleep(.02)
                self.assertTrue(ready.exists(), "simulator failed to become ready")
                client.connect("127.0.0.1", port, 10)
                client.loop_start()
                loop_started = True
                self.assertTrue(subscribed.wait(2))
                def publish(raw, retain=False):
                    client.publish("CustomControl", CustomControl(data=raw).SerializeToString(),
                                   qos=0, retain=retain).wait_for_publish(2)
                raw = payload(session=101)
                publish(raw)
                message = echoes.get(timeout=2)
                self.assertFalse(message.retain)
                self.assertEqual(message.qos, 0)
                self.assertEqual(CustomByteBlock.FromString(message.payload).data, b"RME1" + raw)
                publish(payload(session=101, sequence=1, flags=5))
                echoes.get(timeout=2)
                publish(payload(session=101, sequence=1, flags=5))  # duplicate
                publish(payload(session=999), retain=True)
                publish(b"bad")
                time.sleep(.22)
                publish(payload(session=101, sequence=2, flags=5))  # timeout latch
                publish(payload(session=202))
                self.assertEqual(CustomByteBlock.FromString(echoes.get(timeout=2).payload).data,
                                 b"RME1" + payload(session=202))
                publish(payload(session=101, sequence=3))  # retired
                with self.assertRaises(queue.Empty):
                    echoes.get(timeout=.15)
                output, _ = process.communicate(timeout=8)
                self.assertEqual(process.returncode, 0, output)
                records = [json.loads(line) for line in log.read_text(encoding="utf-8").splitlines()]
                accepted = [event for event in records if event["event"] == "accepted"]
                self.assertEqual([(event["session"], event["sequence"]) for event in accepted],
                                 [(101, 0), (101, 1), (202, 0)])
                reasons = {event["reason"] for event in records if event["event"] == "reject"}
                self.assertTrue({"retained", "payload_length", "sequence_not_forward",
                                 "watchdog_requires_new_session", "retired_session"} <= reasons)
                self.assertTrue(any(event["event"] == "watchdog" for event in records))
                self.assertEqual(records[0]["event"], "ready")
                self.assertEqual(records[-1]["event"], "stopped")
                self.assertFalse(ready.exists())
            finally:
                if loop_started:
                    client.disconnect()
                    client.loop_stop()
                if process.poll() is None:
                    process.kill()
                process.communicate(timeout=5)


if __name__ == "__main__":
    unittest.main()
