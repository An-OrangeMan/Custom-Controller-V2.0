#include "mqtt_worker.h"
#include "control_frame.h"
#include "session.h"
#include "terminal.pb.h"
#include <MQTTClient.h>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMutexLocker>
#include <chrono>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
namespace {
struct TimerResolution {
    bool active = timeBeginPeriod(1) == TIMERR_NOERROR;
    ~TimerResolution() { if (active) timeEndPeriod(1); }
};
}
#endif

qint64 monotonicMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
MqttWorker::MqttWorker(int port, QString path, QObject *parent)
    : QThread(parent), port_(port), logPath_(std::move(path)) {}
MqttWorker::~MqttWorker() { stop(); wait(); }
void MqttWorker::submitSample(const std::array<float, 6> &joints) {
    QMutexLocker lock(&mutex_);
    joints_ = joints; sampledAt_ = monotonicMs(); ++generation_;
}
void MqttWorker::requestFollow(bool enabled, quint32 expectedSession) {
    QMutexLocker lock(&mutex_);
    followRequest_ = enabled ? 1 : 0; requestedSession_ = expectedSession;
}
void MqttWorker::run() {
#ifdef _WIN32
    const TimerResolution timerResolution;
#endif
    QDir().mkpath(QFileInfo(logPath_).absolutePath());
    QFile log(logPath_);
    if (!log.open(QIODevice::WriteOnly | QIODevice::Append)) {
        emit snapshot({{"online", false}, {"reason", QStringLiteral("日志文件无法打开：") + log.errorString()}});
        return;
    }
    auto record = [&](QString event, QJsonObject data = {}) {
        data["event"] = event; data["t_ms"] = double(monotonicMs());
        data["wall_time"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
        log.write(QJsonDocument(data).toJson(QJsonDocument::Compact) + '\n');
    };
    auto frameJson = [](const ControlFrame &f) {
        QJsonArray axes; for (const auto x : f.joints) axes.append(double(x));
        return QJsonObject{{"session", double(f.session)}, {"sequence", double(f.sequence)},
            {"flags", int(f.flags)}, {"joints", axes}, {"raw", QString::fromLatin1(encodeFrame(f).toHex())}};
    };
    // This P1 executable deliberately supports loopback simulation only.
    const QByteArray uri = QString("tcp://127.0.0.1:%1").arg(port_).toLatin1();
    MQTTClient client = nullptr;
    const int created = MQTTClient_create(&client, uri.constData(), "1",
                                         MQTTCLIENT_PERSISTENCE_NONE, nullptr);
    if (created != MQTTCLIENT_SUCCESS) {
        record("fatal", {{"code", created}});
        emit snapshot({{"online", false}, {"reason", QStringLiteral("MQTT 初始化失败")}});
        return;
    }
    Session session;
    bool online = false;
    quint64 observedGeneration = 0, tx = 0, rx = 0, rejected = 0;
    qint64 nextConnect = 0, nextSend = 0, nextState = 0;
    quint32 lastSequence = 0;
    QString transportReason = QStringLiteral("连接本地模拟器中");
    QString lastState;
    record("started", {{"endpoint", QString::fromLatin1(uri)}, {"qos", 0}, {"period_ms", 20}});
    while (!stopping_.load()) {
        auto now = monotonicMs();
        if (!online && now >= nextConnect) {
            MQTTClient_connectOptions options = MQTTClient_connectOptions_initializer;
            options.keepAliveInterval = 2; options.cleansession = 1;
            options.connectTimeout = 1; options.retryInterval = 0;
            options.MQTTVersion = MQTTVERSION_3_1_1;
            int rc = MQTTClient_connect(client, &options);
            if (rc == MQTTCLIENT_SUCCESS) rc = MQTTClient_subscribe(client, "CustomByteBlock", 0);
            now = monotonicMs();
            if (rc == MQTTCLIENT_SUCCESS) {
                online = true; session.connected(now); observedGeneration = 0;
                nextSend = now;
                { QMutexLocker lock(&mutex_); followRequest_ = -1; }
                record("connected", {{"session", double(session.id())}});
            } else {
                if (MQTTClient_isConnected(client)) MQTTClient_disconnect(client, 100);
                transportReason = QStringLiteral("本地模拟器未连接，1 秒后重试（%1）").arg(rc);
                record("connect_failed", {{"code", rc}}); nextConnect = now + 1000;
            }
        }
        if (online) {
            {
                QMutexLocker lock(&mutex_);
                if (generation_ != observedGeneration) {
                    session.sample(joints_, sampledAt_); observedGeneration = generation_;
                }
                // A UI sample can arrive after the loop's earlier timestamp.
                // Read the clock only AFTER acquiring that sample, not before the lock.
                now = monotonicMs();
                session.tick(now);
                if (followRequest_ != -1) {
                    const bool accepted = (!followRequest_ || requestedSession_ == session.id()) &&
                        session.requestFollow(followRequest_ == 1, now);
                    record("follow_request", {{"enabled", followRequest_ == 1}, {"accepted", accepted}});
                    followRequest_ = -1;
                }
            }
            session.setClutch(clutch_.load());
            now = monotonicMs();
            if (now >= nextSend) {
                // Reset from actual dispatch time. No catch-up burst or offline queue.
                nextSend = now + 20;
                if (const auto frame = session.nextFrame(now)) {
                    const auto bytes = encodeFrame(*frame);
                    rm_terminal::CustomControl message;
                    message.set_data(bytes.constData(), size_t(bytes.size()));
                    const auto wire = message.SerializeAsString();
                    const int rc = MQTTClient_publish(client, "CustomControl", int(wire.size()),
                        const_cast<char *>(wire.data()), 0, 0, nullptr);
                    if (rc == MQTTCLIENT_SUCCESS) {
                        ++tx; lastSequence = frame->sequence; record("sent", frameJson(*frame));
                    } else {
                        record("publish_failed", {{"code", rc}}); online = false;
                    }
                }
            }
            // Bound work per pass so an incoming flood cannot starve freshness checks.
            for (int i = 0; online && i < 4; ++i) {
                char *topic = nullptr; int topicLength = 0; MQTTClient_message *incoming = nullptr;
                const int rc = MQTTClient_receive(client, &topic, &topicLength, &incoming, 0);
                if (rc != MQTTCLIENT_SUCCESS) {
                    if (incoming) MQTTClient_freeMessage(&incoming);
                    if (topic) MQTTClient_free(topic);
                    online = false; record("receive_failed", {{"code", rc}}); break;
                }
                if (!incoming) { if (topic) MQTTClient_free(topic); break; }
                const QByteArray topicBytes(topic, topicLength ? topicLength : int(std::strlen(topic)));
                bool valid = false;
                if (topicBytes == "CustomByteBlock" && !incoming->retained && incoming->payloadlen <= 512) {
                    rm_terminal::CustomByteBlock block;
                    if (block.ParseFromArray(incoming->payload, incoming->payloadlen) && block.has_data()) {
                        const auto &d = block.data();
                        if (d.size() == 52 && d.compare(0, 4, "RME1") == 0) {
                            const auto f = decodeFrame(QByteArray(d.data() + 4, 48));
                            if (f && session.echo(*f, monotonicMs())) {
                                ++rx; valid = true;
                                auto detail = frameJson(*f); detail["rtt_ms"] = double(session.rtt());
                                record("echo", detail);
                            }
                        }
                    }
                }
                if (!valid) { ++rejected; record("echo_rejected"); }
                MQTTClient_freeMessage(&incoming); MQTTClient_free(topic);
            }
            if (!MQTTClient_isConnected(client)) online = false;
            if (!online) {
                session.disconnected(); MQTTClient_disconnect(client, 100);
                nextConnect = monotonicMs() + 1000;
                transportReason = QStringLiteral("连接断开，跟随已解除，等待重连");
                record("disconnected");
            }
        }
        now = monotonicMs(); session.tick(now);
        if (now >= nextState) {
            nextState = now + 100;
            QJsonObject state{{"online", online}, {"ready", session.ready(now)},
                {"following", session.following()}, {"clutch", session.clutch()},
                {"session", double(session.id())}, {"sequence", double(lastSequence)},
                {"tx", double(tx)}, {"rx", double(rx)}, {"rejected", double(rejected)},
                {"input_age_ms", double(session.inputAge(now))},
                {"echo_age_ms", double(session.echoAge(now))}, {"rtt_ms", double(session.rtt())},
                {"reason", online ? session.reason() : transportReason}};
            emit snapshot(state);
            const QString key = QString("%1/%2/%3/%4/%5").arg(online).arg(session.ready(now))
                .arg(session.following()).arg(session.id()).arg(state["reason"].toString());
            if (key != lastState) { record("state", state); lastState = key; }
            log.flush();
        }
        msleep(1);
    }
    session.requestFollow(false, monotonicMs());
    // Best-effort disabled sample; receiver watchdog remains responsible if this is lost.
    if (online) {
        if (const auto frame = session.nextFrame(monotonicMs())) {
            const auto b = encodeFrame(*frame); rm_terminal::CustomControl message;
            message.set_data(b.constData(), size_t(b.size())); const auto wire = message.SerializeAsString();
            MQTTClient_publish(client, "CustomControl", int(wire.size()), const_cast<char *>(wire.data()), 0, 0, nullptr);
        }
        MQTTClient_disconnect(client, 100);
    }
    MQTTClient_destroy(&client);
    record("stopped", {{"tx", double(tx)}, {"rx", double(rx)}}); log.flush();
}
