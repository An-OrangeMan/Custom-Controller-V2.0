"""Run with python -m sim.simulator or python sim/simulator.py.

Only 127.0.0.1 is bound. This simulator validates experimental joint commands
and echoes accepted bytes; it never drives hardware. Requires amqtt 0.11.3,
paho-mqtt 2.1.0 and protobuf 6.x. Logs are JSONL and flushed for every event.
"""

import argparse
import asyncio
import json
import logging
from pathlib import Path
import sys
import threading
import time

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from amqtt.broker import Broker
from amqtt.mqtt.disconnect import DisconnectPacket
import paho.mqtt.client as mqtt

from sim.protocol import (
    CONTROL_TOPIC, ECHO_TOPIC, ProtocolError, SessionGate, decode_control, encode_echo,
)


class EventLog:
    def __init__(self, path: Path):
        path.parent.mkdir(parents=True, exist_ok=True)
        self.file = path.open("a", encoding="utf-8")
        self.lock = threading.Lock()

    def write(self, event: str, **fields):
        record = {"event": event, "t_monotonic_ns": time.monotonic_ns(), **fields}
        with self.lock:
            self.file.write(json.dumps(record, allow_nan=False, separators=(",", ":")) + "\n")
            self.file.flush()

    def close(self):
        with self.lock:
            self.file.close()


class SafeBroker(Broker):
    """Reject retain at ingress, before MQTT 3 forwarding clears its flag.

    These narrow amqtt 0.11.3 hooks are needed because subscribers cannot detect
    RETAIN on live publications in MQTT 3.1.1. Retained controls are neither
    broadcast nor stored, including Last Will on abnormal disconnection.
    All normal delivery still uses the broker TCP path.
    """

    def __init__(self, config, event_log):
        super().__init__(config)
        self.event_log = event_log

    async def _handle_message_delivery(self, client_session, handler, wait_deliver):
        message = wait_deliver.result()
        if (message is not None and message.topic == CONTROL_TOPIC
                and message.publish_packet and message.publish_packet.retain_flag):
            self.event_log.write("reject", reason="retained", client_id=client_session.client_id)
            return True
        return await super()._handle_message_delivery(client_session, handler, wait_deliver)

    async def _handle_disconnect(self, client_session, handler, disconnect_waiter):
        if (not isinstance(disconnect_waiter.result(), DisconnectPacket)
                and client_session.will_flag and client_session.will_retain
                and client_session.will_topic == CONTROL_TOPIC):
            self.event_log.write("reject", reason="retained", source="will",
                                 client_id=client_session.client_id)
            # amqtt's disconnect handler bypasses message delivery and directly
            # broadcasts/stores Will. Suppress it before delegating cleanup.
            client_session.will_flag = False
        await super()._handle_disconnect(client_session, handler, disconnect_waiter)


class RobotPeer:
    def __init__(self, log: EventLog):
        self.log = log
        self.gate = SessionGate()
        self.lock = threading.Lock()
        self.ready = threading.Event()
        self.client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2,
                                  client_id="rm-simulator-robot", protocol=mqtt.MQTTv311)
        self.client.on_connect = self.on_connect
        self.client.on_subscribe = self.on_subscribe
        self.client.on_message = self.on_message

    def on_connect(self, client, userdata, flags, reason_code, properties):
        if reason_code.is_failure:
            self.log.write("error", reason="robot_connect", detail=str(reason_code))
            return
        self.ready.clear()
        client.subscribe(CONTROL_TOPIC, qos=0)

    def on_subscribe(self, client, userdata, mid, reason_codes, properties):
        if reason_codes and all(not reason.is_failure for reason in reason_codes):
            self.ready.set()

    def _expire(self, now_ns):
        if self.gate.expire(now_ns):
            self.log.write("watchdog", session=self.gate.session, sequence=self.gate.sequence)

    def poll_watchdog(self):
        with self.lock:
            self._expire(time.monotonic_ns())

    def on_message(self, client, userdata, message):
        with self.lock:
            now_ns = time.monotonic_ns()
            self._expire(now_ns)
            try:
                if message.retain:
                    raise ProtocolError("retained")
                frame, raw = decode_control(message.payload)
                self.gate.accept(frame, now_ns)
            except ProtocolError as error:
                self.log.write("reject", reason=str(error))
                return
            self.log.write("accepted", session=frame.session_id, sequence=frame.sequence,
                           flags=frame.flags, joints=list(frame.joints), raw=raw.hex())
            result = client.publish(ECHO_TOPIC, encode_echo(raw), qos=0, retain=False)
            if result.rc != mqtt.MQTT_ERR_SUCCESS:
                self.log.write("error", reason="echo_publish", code=result.rc)


async def run(args):
    log = EventLog(args.log)
    broker = SafeBroker({
        "listeners": {"default": {"type": "tcp", "bind": f"127.0.0.1:{args.port}"}},
        "plugins": {"amqtt.plugins.authentication.AnonymousAuthPlugin": {"allow_anonymous": True}},
    }, log)
    robot = RobotPeer(log)
    broker_started = False
    loop_started = False
    try:
        if args.ready_file:
            args.ready_file.unlink(missing_ok=True)
        await broker.start()
        broker_started = True
        robot.client.connect("127.0.0.1", args.port, keepalive=10)
        robot.client.loop_start()
        loop_started = True
        deadline = time.monotonic() + 5
        while not robot.ready.is_set():
            if time.monotonic() >= deadline:
                raise RuntimeError("robot subscription was not ready within 5 seconds")
            await asyncio.sleep(0.01)
        log.write("ready", host="127.0.0.1", port=args.port)
        if args.ready_file:
            args.ready_file.parent.mkdir(parents=True, exist_ok=True)
            args.ready_file.write_text(json.dumps({"host": "127.0.0.1", "port": args.port}), encoding="utf-8")
        started = time.monotonic()
        while not args.duration or time.monotonic() - started < args.duration:
            robot.poll_watchdog()
            await asyncio.sleep(0.01)
    finally:
        if loop_started:
            robot.client.disconnect()
            await asyncio.to_thread(robot.client.loop_stop)
        if broker_started:
            await broker.shutdown()
        if args.ready_file:
            args.ready_file.unlink(missing_ok=True)
        log.write("stopped")
        log.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=3333)
    parser.add_argument("--log", type=Path, default=Path("sim/events.jsonl"))
    parser.add_argument("--duration", type=float, default=0, help="seconds; 0 runs until interrupted")
    parser.add_argument("--ready-file", type=Path)
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("--port must be in 1..65535")
    if args.duration < 0:
        parser.error("--duration must be nonnegative")
    logging.basicConfig(level=logging.WARNING)
    try:
        asyncio.run(run(args))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
