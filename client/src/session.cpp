#include "session.h"
#include <QRandomGenerator>
#include <algorithm>

void Session::rotate(const QString &reason) {
    const auto previous = id_;
    do { id_ = QRandomGenerator::global()->generate(); } while (!id_ || id_ == previous);
    sequence_ = 0; following_ = false; acknowledged_ = false;
    echoAt_ = -1; rtt_ = -1; pending_.clear(); reason_ = reason;
}
void Session::connected(qint64) {
    online_ = true; sampleValid_ = false; sampledAt_ = -1;
    rotate(QStringLiteral("已连接，等待新输入与回显"));
}
void Session::disconnected() {
    online_ = false; following_ = false; acknowledged_ = false;
    sampleValid_ = false; pending_.clear(); reason_ = QStringLiteral("连接断开，跟随已解除");
}
void Session::sample(const std::array<float, 6> &joints, qint64 sampledAt) {
    ControlFrame f; f.session = id_ ? id_ : 1; f.joints = joints;
    if (!validFrame(f)) {
        if (sampleValid_) rotate(QStringLiteral("输入无效，跟随已解除"));
        sampleValid_ = false; return;
    }
    if (sampledAt < 0 || sampledAt < sampledAt_) return;
    joints_ = joints; sampledAt_ = sampledAt; sampleValid_ = true;
}
void Session::tick(qint64 now) {
    if (!online_) return;
    if (sampleValid_ && (now < sampledAt_ || now - sampledAt_ > 100)) {
        sampleValid_ = false; rotate(QStringLiteral("输入超过 100 ms 未更新，已暂停发送"));
    } else if (acknowledged_ && now - echoAt_ > 150) {
        rotate(QStringLiteral("回显超过 150 ms，跟随已解除，重新建立会话"));
    }
}
bool Session::ready(qint64 now) const {
    return online_ && sampleValid_ && now >= sampledAt_ && now - sampledAt_ <= 100 &&
           acknowledged_ && now >= echoAt_ && now - echoAt_ <= 150;
}
bool Session::requestFollow(bool value, qint64 now) {
    tick(now);
    if (!value) { following_ = false; reason_ = QStringLiteral("操作者已停止跟随"); return true; }
    if (!ready(now)) { reason_ = QStringLiteral("输入或回显未就绪，拒绝跟随"); return false; }
    following_ = true; reason_ = QStringLiteral("模拟跟随已使能"); return true;
}
std::optional<ControlFrame> Session::nextFrame(qint64 now) {
    tick(now);
    if (!online_ || !sampleValid_) return std::nullopt;
    ControlFrame f; f.session = id_; f.sequence = ++sequence_;
    f.tick = quint32(sampledAt_); f.joints = joints_;
    f.flags = Calibrated | (following_ ? Follow : 0) | (clutch_ ? Clutch : 0);
    pending_.push_back({f, now});
    while (pending_.size() > 16) pending_.pop_front();
    return f;
}
bool Session::echo(const ControlFrame &f, qint64 now) {
    tick(now);
    if (!online_ || f.session != id_ || !validFrame(f) ||
        (acknowledged_ && !sequenceNewer(f.sequence, lastEcho_))) return false;
    const auto it = std::find_if(pending_.begin(), pending_.end(), [&](const Pending &p) {
        return p.frame.sequence == f.sequence;
    });
    if (it == pending_.end() || now < it->sentAt || now - it->sentAt > 150 ||
        encodeFrame(it->frame) != encodeFrame(f)) return false;
    rtt_ = now - it->sentAt;
    pending_.erase(pending_.begin(), std::next(it));
    lastEcho_ = f.sequence; echoAt_ = now;
    if (!acknowledged_) reason_ = QStringLiteral("回显已核对，可手动使能模拟跟随");
    acknowledged_ = true; return true;
}
