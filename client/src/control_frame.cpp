#include "control_frame.h"
#include <QtEndian>
#include <cmath>
#include <cstring>
#include <limits>

static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
bool validFrame(const ControlFrame &f) {
    if (f.version != 1 || f.mode != 1 || (f.flags & ~quint16(7)) ||
        !(f.flags & Calibrated) || !f.session || !f.config || f.validMask != 0x3f || f.fault)
        return false;
    for (float joint : f.joints)
        if (!std::isfinite(joint) || std::abs(double(joint)) > 3.141592653589793) return false;
    return true;
}
QByteArray encodeFrame(const ControlFrame &f) {
    if (!validFrame(f)) return {};
    QByteArray b(48, '\0');
    auto *p = reinterpret_cast<uchar *>(b.data());
    p[0] = f.version; p[1] = f.mode;
    qToLittleEndian<quint16>(f.flags, p + 2);
    qToLittleEndian<quint32>(f.session, p + 4);
    qToLittleEndian<quint32>(f.sequence, p + 8);
    qToLittleEndian<quint32>(f.tick, p + 12);
    for (int i = 0; i < 6; ++i) {
        quint32 bits; std::memcpy(&bits, &f.joints[i], 4);
        qToLittleEndian<quint32>(bits, p + 16 + 4 * i);
    }
    qToLittleEndian<quint16>(f.buttons, p + 40);
    p[42] = f.validMask; p[43] = f.fault;
    qToLittleEndian<quint32>(f.config, p + 44);
    return b;
}
std::optional<ControlFrame> decodeFrame(const QByteArray &b) {
    if (b.size() != 48) return std::nullopt;
    const auto *p = reinterpret_cast<const uchar *>(b.constData());
    ControlFrame f;
    f.version = p[0]; f.mode = p[1];
    f.flags = qFromLittleEndian<quint16>(p + 2);
    f.session = qFromLittleEndian<quint32>(p + 4);
    f.sequence = qFromLittleEndian<quint32>(p + 8);
    f.tick = qFromLittleEndian<quint32>(p + 12);
    for (int i = 0; i < 6; ++i) {
        const auto bits = qFromLittleEndian<quint32>(p + 16 + i * 4);
        std::memcpy(&f.joints[i], &bits, 4);
    }
    f.buttons = qFromLittleEndian<quint16>(p + 40);
    f.validMask = p[42]; f.fault = p[43];
    f.config = qFromLittleEndian<quint32>(p + 44);
    if (!validFrame(f)) return std::nullopt;
    return f;
}
bool sequenceNewer(quint32 incoming, quint32 previous) {
    const quint32 delta = incoming - previous;
    return delta != 0 && delta < 0x80000000u;
}
