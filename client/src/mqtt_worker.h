#pragma once
#include <QThread>
#include <QMutex>
#include <QJsonObject>
#include <array>
#include <atomic>

qint64 monotonicMs();
class MqttWorker : public QThread {
    Q_OBJECT
public:
    explicit MqttWorker(int port, QString logPath, QObject *parent = nullptr);
    ~MqttWorker() override;
    void submitSample(const std::array<float, 6> &joints);
    void requestFollow(bool enabled, quint32 expectedSession);
    void setClutch(bool enabled) { clutch_.store(enabled); }
    void stop() { stopping_.store(true); }
signals:
    void snapshot(QJsonObject data);
protected:
    void run() override;
private:
    int port_;
    QString logPath_;
    QMutex mutex_;
    std::array<float, 6> joints_{};
    qint64 sampledAt_ = -1;
    quint64 generation_ = 0;
    int followRequest_ = -1;
    quint32 requestedSession_ = 0;
    std::atomic<bool> stopping_{false}, clutch_{false};
};
