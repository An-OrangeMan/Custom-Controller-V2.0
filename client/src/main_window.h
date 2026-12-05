#pragma once
#include <QMainWindow>
#include <QJsonObject>
#include <array>

class QLabel; class QPushButton; class QCheckBox; class QDoubleSpinBox;
class QPlainTextEdit; class QTimer; class MqttWorker;
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(int port, const QString &logPath, QWidget *parent = nullptr);
    ~MainWindow() override;
    void startConnection();
    void runAutomated(int seconds, const QString &screenshot, int freezeAtMs = 0);
private:
    void stopConnection();
    void updateSample();
    void updateStatus(const QJsonObject &s);
    void appendEvent(const QString &s);
    int port_;
    QString logPath_;
    MqttWorker *worker_ = nullptr;
    QJsonObject status_;
    QTimer *sampleTimer_;
    qint64 startedAt_ = 0, previousStatsAt_ = 0;
    double previousTx_ = 0;
    std::array<QDoubleSpinBox *, 6> axes_{};
    std::array<QLabel *, 6> axisValues_{};
    QLabel *connection_, *followState_, *rate_, *roundtrip_, *counts_, *ages_, *session_, *reason_;
    QPushButton *connectButton_, *followButton_, *stopButton_;
    QCheckBox *wave_, *freeze_, *clutch_;
    QPlainTextEdit *events_;
    QString lastEvent_;
};
