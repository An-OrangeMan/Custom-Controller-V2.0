#include "main_window.h"
#include "mqtt_worker.h"
#include <QApplication>
#include <QCheckBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <cmath>

namespace {
QFrame *panel(const QString &name = {}) {
    auto *f = new QFrame; f->setObjectName(name.isEmpty() ? "panel" : name); return f;
}
QLabel *label(const QString &text, const QString &role = {}) {
    auto *l = new QLabel(text); if (!role.isEmpty()) l->setObjectName(role); return l;
}
QString ageText(double age) { return age < 0 ? QStringLiteral("—") : QString::number(qint64(age)) + " ms"; }
}
MainWindow::MainWindow(int port, const QString &path, QWidget *parent)
    : QMainWindow(parent), port_(port), logPath_(path) {
    setWindowTitle(QStringLiteral("六轴自定义终端 · Windows 本地模拟 P1"));
    resize(1160, 810); setMinimumSize(920, 700);
    setStyleSheet(R"(
        QMainWindow, QWidget#root { background: #10161f; color: #edf2f8; }
        QWidget { font-family: "Microsoft YaHei UI", "Segoe UI"; font-size: 14px; color: #dce5ef; }
        QFrame#panel { background: #1a2431; border: 1px solid #2a394c; border-radius: 12px; }
        QFrame#banner { background: #123c3c; border: 1px solid #286765; border-radius: 10px; }
        QLabel { background: transparent; border: none; }
        QLabel#eyebrow { color: #67d6c3; font-size: 12px; font-weight: 700; }
        QLabel#title { font-size: 28px; font-weight: 700; color: #ffffff; }
        QLabel#muted { color: #91a3b8; font-size: 12px; }
        QLabel#number { font-family: "Consolas"; font-size: 28px; font-weight: 600; color: #f4f7fb; }
        QLabel#section { font-size: 17px; font-weight: 600; }
        QPushButton { background: #26364a; border: 1px solid #3d5068; border-radius: 7px; padding: 9px 18px; }
        QPushButton:hover { background: #354963; }
        QPushButton#primary { background: #2cbca7; color: #071a18; border: none; font-weight: 700; }
        QPushButton#stop { background: #532e38; color: #ffbdc5; border-color: #814653; }
        QPushButton:disabled { color: #617084; background: #202b39; border-color: #293646; }
        QPushButton#primary:disabled { color: #617084; background: #202b39; border: 1px solid #293646; }
        QCheckBox { spacing: 8px; }
        QCheckBox::indicator { width: 17px; height: 17px; }
        QDoubleSpinBox { background: #111b28; border: 1px solid #3a4e64; border-radius: 6px; padding: 7px; color: #eaf1f7; }
        QPlainTextEdit { background: #111b28; border: 1px solid #2b3d51; border-radius: 7px; font-family: "Consolas", "Microsoft YaHei UI"; font-size: 12px; }
    )");
    auto *root = new QWidget; root->setObjectName("root"); setCentralWidget(root);
    auto *layout = new QVBoxLayout(root); layout->setContentsMargins(26, 22, 26, 20); layout->setSpacing(16);
    auto *top = new QHBoxLayout;
    auto *head = new QVBoxLayout; head->setSpacing(4);
    head->addWidget(label("RM TERMINAL / CLIENT P1", "eyebrow"));
    head->addWidget(label(QStringLiteral("六轴自定义终端"), "title"));
    head->addWidget(label(QStringLiteral("Windows 原生客户端  ·  输入、链路与回显诊断"), "muted"));
    top->addLayout(head); top->addStretch();
    connectButton_ = new QPushButton(QStringLiteral("连接模拟器")); connectButton_->setObjectName("primary");
    top->addWidget(connectButton_); layout->addLayout(top);
    connect(connectButton_, &QPushButton::clicked, this, [this] {
        if (worker_) stopConnection(); else startConnection();
    });
    auto *banner = panel("banner"); auto *bl = new QHBoxLayout(banner);
    bl->setContentsMargins(16, 12, 16, 12);
    bl->addWidget(label(QStringLiteral("●  本地模拟"), "section"));
    bl->addWidget(label(QStringLiteral("独立 MQTT 对端 · 六轴数据原样回显 · 尚未连接真实主臂/机器人")));
    bl->addStretch(); layout->addWidget(banner);
    auto *metrics = new QHBoxLayout; metrics->setSpacing(12);
    auto addMetric = [&](const QString &title, QLabel *&value, const QString &caption) {
        auto *card = panel(); auto *l = new QVBoxLayout(card); l->setContentsMargins(16, 14, 16, 14);
        l->addWidget(label(title,"muted")); value=label("—","number"); l->addWidget(value);
        l->addWidget(label(caption,"muted")); metrics->addWidget(card);
    };
    addMetric(QStringLiteral("链路状态"), connection_, QString("127.0.0.1:%1 / MQTT").arg(port_));
    addMetric(QStringLiteral("模拟跟随"), followState_, QStringLiteral("使能与离合独立显示"));
    addMetric(QStringLiteral("实际发送速率"), rate_, QStringLiteral("目标 50 Hz · 上限 75 Hz"));
    addMetric(QStringLiteral("最近回显 RTT"), roundtrip_, QStringLiteral("本机往返时间，不是单向延迟"));
    connection_->setText(QStringLiteral("未连接")); followState_->setText(QStringLiteral("未使能"));
    layout->addLayout(metrics);
    auto *axisPanel=panel(); auto *al=new QVBoxLayout(axisPanel); al->setContentsMargins(18,16,18,16);
    auto *atop=new QHBoxLayout; atop->addWidget(label(QStringLiteral("主臂输入 / 六轴角度"),"section")); atop->addStretch();
    wave_=new QCheckBox(QStringLiteral("连续波形")); freeze_=new QCheckBox(QStringLiteral("暂停输入（失新测试）"));
    atop->addWidget(wave_); atop->addSpacing(16); atop->addWidget(freeze_); al->addLayout(atop);
    auto *grid=new QGridLayout; grid->setHorizontalSpacing(14); grid->setVerticalSpacing(6);
    for(int i=0;i<6;++i) {
        grid->addWidget(label(QString("J%1").arg(i+1),"eyebrow"),0,i);
        axisValues_[i]=label("0.000","number"); grid->addWidget(axisValues_[i],1,i);
        axes_[i]=new QDoubleSpinBox; axes_[i]->setRange(-3.14,3.14); axes_[i]->setDecimals(3);
        axes_[i]->setSingleStep(0.05); axes_[i]->setSuffix(" rad"); grid->addWidget(axes_[i],2,i);
    }
    al->addLayout(grid); al->addWidget(label(QStringLiteral("输入单位 rad · 实验范围 ±3.14 rad · 该范围不是实物机械限位"),"muted"));
    layout->addWidget(axisPanel);
    auto *actions=new QHBoxLayout;
    followButton_=new QPushButton(QStringLiteral("使能模拟跟随")); followButton_->setObjectName("primary"); followButton_->setEnabled(false);
    stopButton_=new QPushButton(QStringLiteral("停止跟随")); stopButton_->setObjectName("stop"); stopButton_->setEnabled(false);
    clutch_=new QCheckBox(QStringLiteral("离合暂停"));
    actions->addWidget(followButton_); actions->addWidget(stopButton_); actions->addSpacing(14); actions->addWidget(clutch_); actions->addStretch();
    auto *openLogs=new QPushButton(QStringLiteral("打开日志目录")); actions->addWidget(openLogs); layout->addLayout(actions);
    connect(followButton_,&QPushButton::clicked,this,[this]{ if(worker_) worker_->requestFollow(true,quint32(status_["session"].toDouble())); });
    connect(stopButton_,&QPushButton::clicked,this,[this]{ if(worker_) worker_->requestFollow(false,quint32(status_["session"].toDouble())); });
    connect(clutch_,&QCheckBox::toggled,this,[this](bool b){ if(worker_) worker_->setClutch(b); });
    connect(openLogs,&QPushButton::clicked,this,[this]{ QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(logPath_).absolutePath())); });
    auto *details=panel(); auto *dl=new QVBoxLayout(details); dl->setContentsMargins(18,14,18,14);
    reason_=label(QStringLiteral("启动模拟器后连接。新会话收到有效回显后，才可手动使能。")); reason_->setWordWrap(true); dl->addWidget(reason_);
    auto *line=new QHBoxLayout; counts_=label("TX 0   /   ECHO 0   /   REJECT 0","muted");
    ages_=label(QStringLiteral("输入年龄 —  ·  回显年龄 —"),"muted");
    line->addWidget(counts_); line->addStretch(); line->addWidget(ages_); dl->addLayout(line);
    session_=label(QStringLiteral("会话 —  /  序号 —"),"muted"); dl->addWidget(session_); layout->addWidget(details);
    events_=new QPlainTextEdit; events_->setReadOnly(true); events_->setMaximumBlockCount(150); events_->setMinimumHeight(70);
    layout->addWidget(events_,1);
    layout->addWidget(label(QStringLiteral("P1 模拟闭环  ·  串口、H.265 视频与真实官方图传将在后续阶段接入"),"muted"));
    sampleTimer_=new QTimer(this); sampleTimer_->setTimerType(Qt::PreciseTimer); sampleTimer_->setInterval(20);
    connect(sampleTimer_,&QTimer::timeout,this,&MainWindow::updateSample); sampleTimer_->start();
    startedAt_=monotonicMs(); appendEvent(QStringLiteral("程序已启动。当前模式：本地模拟；跟随默认关闭。"));
}
MainWindow::~MainWindow() { stopConnection(); }
void MainWindow::startConnection() {
    if(worker_) return;
    status_={}; previousStatsAt_=monotonicMs(); previousTx_=0;
    worker_=new MqttWorker(port_,logPath_,this);
    connect(worker_,&MqttWorker::snapshot,this,&MainWindow::updateStatus);
    worker_->setClutch(clutch_->isChecked()); worker_->start();
    connectButton_->setText(QStringLiteral("断开连接")); appendEvent(QStringLiteral("正在连接独立模拟对端……"));
}
void MainWindow::stopConnection() {
    if(!worker_) return;
    disconnect(worker_,nullptr,this,nullptr); worker_->stop(); worker_->wait(); delete worker_; worker_=nullptr;
    status_={}; connectButton_->setText(QStringLiteral("连接模拟器")); followButton_->setEnabled(false); stopButton_->setEnabled(false);
    connection_->setText(QStringLiteral("未连接")); followState_->setText(QStringLiteral("未使能"));
    reason_->setText(QStringLiteral("已断开。下次连接需要重新建立会话并手动使能。"));
    appendEvent(QStringLiteral("已断开连接，跟随解除。"));
}
void MainWindow::updateSample() {
    if(freeze_->isChecked()) return;
    std::array<float,6> values;
    const double t=double(monotonicMs()-startedAt_)/1000.0;
    for(int i=0;i<6;++i) {
        axes_[i]->setEnabled(!wave_->isChecked());
        values[i]=wave_->isChecked()?float(0.75*std::sin(t*0.7+i*0.5)):float(axes_[i]->value());
        axisValues_[i]->setText(QString::number(values[i],'f',3));
    }
    if(worker_) worker_->submitSample(values);
}
void MainWindow::updateStatus(const QJsonObject &s) {
    status_=s;
    const bool online=s["online"].toBool(), following=s["following"].toBool();
    connection_->setText(online?QStringLiteral("已连接"):QStringLiteral("等待连接"));
    connection_->setStyleSheet(online?"color:#67d6c3":"color:#efbd71");
    followState_->setText(following?(s["clutch"].toBool()?QStringLiteral("离合暂停"):QStringLiteral("跟随中")):QStringLiteral("未使能"));
    followState_->setStyleSheet(following?"color:#67d6c3":"color:#edf2f8");
    followButton_->setEnabled(s["ready"].toBool()&&!following); stopButton_->setEnabled(following);
    roundtrip_->setText(ageText(s["rtt_ms"].toDouble(-1)));
    counts_->setText(QString("TX %1   /   ECHO %2   /   REJECT %3").arg(s["tx"].toInteger()).arg(s["rx"].toInteger()).arg(s["rejected"].toInteger()));
    ages_->setText(QStringLiteral("输入年龄 %1  ·  回显年龄 %2").arg(ageText(s["input_age_ms"].toDouble(-1)),ageText(s["echo_age_ms"].toDouble(-1))));
    session_->setText(QStringLiteral("会话 %1  /  序号 %2  /  配置 SIM-1").arg(quint32(s["session"].toDouble()),8,16,QChar('0')).arg(s["sequence"].toInteger()));
    reason_->setText(s["reason"].toString());
    const auto now=monotonicMs();
    if(now-previousStatsAt_>=1000) {
        rate_->setText(QString::number((s["tx"].toDouble()-previousTx_)*1000.0/double(now-previousStatsAt_),'f',1)+" Hz");
        previousStatsAt_=now; previousTx_=s["tx"].toDouble();
    }
    if(lastEvent_!=s["reason"].toString()) { lastEvent_=s["reason"].toString(); appendEvent(lastEvent_); }
}
void MainWindow::appendEvent(const QString &s) { events_->appendPlainText(QTime::currentTime().toString("HH:mm:ss.zzz")+"  "+s); }
void MainWindow::runAutomated(int seconds,const QString &screenshot,int freezeAtMs) {
    wave_->setChecked(true); startConnection();
    // A single test-only intent. It is never repeated after a reconnect.
    QTimer::singleShot(1500,this,[this]{ if(worker_) worker_->requestFollow(true,quint32(status_["session"].toDouble())); });
    if(freezeAtMs>0) {
        QTimer::singleShot(freezeAtMs,this,[this]{ freeze_->setChecked(true); });
        QTimer::singleShot(freezeAtMs+700,this,[this]{ freeze_->setChecked(false); });
    }
    QTimer::singleShot(seconds*1000,this,[this,screenshot]{
        // Screenshot encoding is deliberately outside the active control interval.
        if(worker_) { worker_->stop(); worker_->wait(); }
        if(!screenshot.isEmpty()) {
            QDir().mkpath(QFileInfo(screenshot).absolutePath()); grab().save(screenshot);
        }
        close();
    });
}
