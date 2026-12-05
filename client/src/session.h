#pragma once
#include "control_frame.h"
#include <QString>
#include <deque>

class Session {
public:
    void connected(qint64 now);
    void disconnected();
    void sample(const std::array<float, 6> &joints, qint64 sampledAt);
    void tick(qint64 now);
    std::optional<ControlFrame> nextFrame(qint64 now);
    bool echo(const ControlFrame &frame, qint64 now);
    bool requestFollow(bool value, qint64 now);
    void setClutch(bool value) { clutch_ = value; }
    bool ready(qint64 now) const;
    bool following() const { return following_; }
    bool clutch() const { return clutch_; }
    quint32 id() const { return id_; }
    qint64 inputAge(qint64 now) const { return sampledAt_ < 0 ? -1 : now - sampledAt_; }
    qint64 echoAge(qint64 now) const { return echoAt_ < 0 ? -1 : now - echoAt_; }
    qint64 rtt() const { return rtt_; }
    QString reason() const { return reason_; }
private:
    void rotate(const QString &reason);
    struct Pending { ControlFrame frame; qint64 sentAt; };
    std::deque<Pending> pending_;
    quint32 id_ = 0, sequence_ = 0, lastEcho_ = 0;
    qint64 sampledAt_ = -1, echoAt_ = -1, rtt_ = -1;
    std::array<float, 6> joints_{};
    bool online_ = false, sampleValid_ = false, acknowledged_ = false;
    bool following_ = false, clutch_ = false;
    QString reason_ = QStringLiteral("尚未连接");
};
