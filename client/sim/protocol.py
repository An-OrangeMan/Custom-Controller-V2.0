"""Wire format and conservative session gate for simulated joints.

The abs(joint) <= pi check is an experimental simulator input constraint, not
a hardware joint limit. Real robot limits must come from its own configuration.
No physical motion or competition-protocol extension is implemented here.
"""

from dataclasses import dataclass
import math
import struct

from google.protobuf import descriptor_pb2, descriptor_pool, message_factory
from google.protobuf.message import DecodeError

CONTROL_TOPIC = "CustomControl"
ECHO_TOPIC = "CustomByteBlock"
ECHO_MAGIC = b"RME1"
PAYLOAD_STRUCT = struct.Struct("<BBHIII6fHBBI")
WATCHDOG_NS = 150_000_000
FOLLOW = 1


def _message_classes():
    schema = descriptor_pb2.FileDescriptorProto(
        name="rm_terminal_sim.proto", package="rm_terminal_sim", syntax="proto3"
    )
    for name in (CONTROL_TOPIC, ECHO_TOPIC):
        message = schema.message_type.add(name=name)
        message.oneof_decl.add(name="_data")
        message.field.add(
            name="data", number=1,
            label=descriptor_pb2.FieldDescriptorProto.LABEL_OPTIONAL,
            type=descriptor_pb2.FieldDescriptorProto.TYPE_BYTES,
            proto3_optional=True, oneof_index=0,
        )
    pool = descriptor_pool.DescriptorPool()
    pool.Add(schema)
    return tuple(message_factory.GetMessageClass(
        pool.FindMessageTypeByName("rm_terminal_sim." + name)
    ) for name in (CONTROL_TOPIC, ECHO_TOPIC))


CustomControl, CustomByteBlock = _message_classes()


class ProtocolError(ValueError):
    """A stable machine-readable rejection reason."""


@dataclass(frozen=True)
class Frame:
    version: int
    mode: int
    flags: int
    session_id: int
    sequence: int
    sample_tick_ms: int
    joints: tuple[float, ...]
    buttons: int
    valid_mask: int
    fault_code: int
    config_id: int


def decode_payload(raw: bytes) -> Frame:
    if len(raw) != PAYLOAD_STRUCT.size:
        raise ProtocolError("payload_length")
    values = PAYLOAD_STRUCT.unpack(raw)
    frame = Frame(*values[:6], tuple(values[6:12]), *values[12:])
    checks = (
        (frame.version == 1, "version"),
        (frame.mode == 1, "mode"),
        (frame.flags & ~7 == 0, "reserved_flags"),
        (bool(frame.flags & 4), "calibration_invalid"),
        (frame.session_id != 0, "session_zero"),
        (all(math.isfinite(value) for value in frame.joints), "joint_nonfinite"),
        (all(abs(value) <= math.pi for value in frame.joints), "joint_range"),
        (frame.valid_mask == 0x3F, "valid_mask"),
        (frame.fault_code == 0, "fault_code"),
        (frame.config_id != 0, "config_zero"),
    )
    for valid, reason in checks:
        if not valid:
            raise ProtocolError(reason)
    return frame


def decode_control(wire: bytes) -> tuple[Frame, bytes]:
    message = CustomControl()
    try:
        message.ParseFromString(wire)
    except DecodeError as error:
        raise ProtocolError("protobuf") from error
    if not message.HasField("data"):
        raise ProtocolError("data_missing")
    return decode_payload(message.data), message.data


def encode_echo(raw: bytes) -> bytes:
    return CustomByteBlock(data=ECHO_MAGIC + raw).SerializeToString()


class SessionGate:
    """Caller serializes access; rejected frames never refresh the watchdog.

    A timeout latches until a different, never-retired session starts disabled.
    Retired session IDs are never evicted. Capacity exhaustion fails closed for
    session changes until process restart, bounding memory without replay risk.
    """

    def __init__(self, retired_limit: int = 4096):
        if retired_limit < 0:
            raise ValueError("retired_limit must be nonnegative")
        self.retired_limit = retired_limit
        self.retired: set[int] = set()
        self.session: int | None = None
        self.sequence: int | None = None
        self.last_accepted_ns: int | None = None
        self.timed_out = False

    def expire(self, now_ns: int) -> bool:
        if (self.last_accepted_ns is not None and not self.timed_out
                and now_ns - self.last_accepted_ns >= WATCHDOG_NS):
            self.timed_out = True
            return True
        return False

    def accept(self, frame: Frame, now_ns: int) -> None:
        self.expire(now_ns)
        if frame.session_id != self.session:
            if frame.session_id in self.retired:
                raise ProtocolError("retired_session")
            if frame.flags & FOLLOW:
                raise ProtocolError("session_requires_disabled")
            if self.session is not None:
                if len(self.retired) >= self.retired_limit:
                    raise ProtocolError("retired_capacity")
                self.retired.add(self.session)
            self.session = frame.session_id
            self.timed_out = False
        else:
            if self.timed_out and frame.flags & FOLLOW:
                raise ProtocolError("watchdog_requires_new_session")
            delta = (frame.sequence - self.sequence) & 0xFFFFFFFF
            if not 0 < delta < 0x80000000:
                raise ProtocolError("sequence_not_forward")
        self.sequence = frame.sequence
        self.last_accepted_ns = now_ns
