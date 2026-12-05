#pragma once
#include <QByteArray>
#include <QtGlobal>
#include <array>
#include <optional>

enum ControlFlag : quint16 { Follow = 1, Clutch = 2, Calibrated = 4 };
struct ControlFrame {
    quint8 version = 1;
    quint8 mode = 1; // Experimental simulator joint input, not a frozen MCU enum.
    quint16 flags = Calibrated;
    quint32 session = 0;
    quint32 sequence = 0;
    quint32 tick = 0;
    std::array<float, 6> joints{};
    quint16 buttons = 0;
    quint8 validMask = 0x3f;
    quint8 fault = 0;
    quint32 config = 1;
};
bool validFrame(const ControlFrame &f);
QByteArray encodeFrame(const ControlFrame &f);
std::optional<ControlFrame> decodeFrame(const QByteArray &bytes);
bool sequenceNewer(quint32 incoming, quint32 previous);
