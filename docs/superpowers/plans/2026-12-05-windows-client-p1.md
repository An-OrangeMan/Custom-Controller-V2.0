# Windows 客户端 P1 Implementation Plan

> **For agentic workers:** Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox syntax for tracking. 用户已要求先在 Windows 跑通，本会话直接执行，不再重复询问平台或执行方式。

**Goal:** 在原生 Windows 上编译并运行 Qt6/C++ 客户端，通过真实 MQTT/Protobuf 与独立 Python 模拟对端完成六轴回显。

**Architecture:** 客户端分为固定格式载荷、输入有效性/会话状态、MQTT 工作线程与 Qt Widgets 界面。Python 模拟器包含仅监听回环地址的 broker 与独立 Paho 机器人连接，双方分别编解码载荷。默认仅模拟模式；本轮不开放真实设备控制入口。

**Tech Stack:** Windows UCRT64 GCC、Qt6 Widgets/Network/Test、CMake、Ninja、Paho MQTT C、Protobuf；Python venv、amqtt、paho-mqtt、protobuf。Ubuntu 兼容目标为 22.04，后续单独验收。

## 文件边界

- `client/CMakeLists.txt`：构建客户端、协议与 QtTest。
- `client/proto/terminal.proto`：官方 CustomControl、CustomByteBlock 最小消息定义。
- `client/src/control_frame.{h,cpp}`：48 B 小端载荷及有效性。
- `client/src/session.{h,cpp}`：使能、离合、失新、会话与回显有效性。
- `client/src/mqtt_worker.{h,cpp}`：工作线程中的连接、订阅、发送、收包及停机。
- `client/src/main_window.{h,cpp}`、`main.cpp`：中文诊断界面、模拟轴输入与日志。
- `client/sim/simulator.py`：本地 broker、机器人解析、重复/乱序拒绝及回显。
- `client/tests/test_core.cpp`：黄金字节、异常值、时效和序号测试。
- `client/tests/integration.py`：启动独立进程并验证正常链路、断线恢复和日志内容。
- `client/scripts/`：Windows 构建、启动、打包入口。
- `client/docs/`：实验接口、上游来源、复现说明及结果。

## Task 1：本地工具链

- [x] 下载固定 MSYS2 2026-11-20 归档并验证发布 SHA-256。
- [x] 在用户缓存目录解压，安装同一 UCRT64 体系的 GCC、Qt6、CMake、Ninja、Paho、Protobuf。
- [x] 创建 `client/.venv`，安装并锁定模拟器依赖；保存 `pacman -Q` 和 `pip freeze`。
- [x] 验证 `g++ --version`、`cmake --version`、`protoc --version`。

## Task 2：载荷与会话

- [x] 先编写 QtTest 黄金向量：固定头 `01 01 04 00`，48 B 长度，六个 float32 角度；错误长度、版本、NaN、无效 mask 必须拒绝。
- [x] 实现 `encodeFrame` / `decodeFrame`，使用显式字节偏移；模式 1=模拟关节，flags bit0=跟随、bit1=离合、bit2=标定有效，剩余位必须为 0。
- [x] 会话以客户端随机非零 ID 标识；首帧必须未使能，收到同会话回显后才允许操作者使能。失新、回显超时、重连均清除使能并更新会话。
- [x] 测试序号回绕（0xffffffff→0）接受，重复/倒退拒绝；输入 100 ms、回显 150 ms 超时解除跟随。

## Task 3：独立模拟对端

- [x] 创建仅绑定 `127.0.0.1:3333` 的 amqtt broker，并以独立 Paho 连接订阅 CustomControl。
- [x] 用 Python struct `<BBHIII6fHBBI` 解码，与 C++ 独立实现交叉校验。
- [x] 回显协议为 `RME1` 标记 + 原样 48 B 载荷，经 CustomByteBlock.data 发布。它只表示模拟机器人已接收校验，不表示实际运动或官方回传格式。
- [x] 校验错误长度、无效值、retained、旧会话、重复、倒退；按本地单调时钟记录看门狗。

## Task 4：Windows 客户端

- [x] Qt 主线程只维护界面和最新输入；工作线程处理 Paho C 同步 API，避免 UI 阻塞。
- [x] 网络周期 20 ms；使用最新快照，不追赶漏掉的周期。QoS0（不超过官方最高 QoS1）、retained=false、clean session=true，离线不缓存。
- [x] 断线后工作线程重连并重新订阅，主线程清除授权；默认 clientID 为仅本地测试的机器人 ID。
- [x] 显示六轴、跟随/离合、连接、当前会话、发送/回显计数、输入/回显年龄与错误原因；模拟测试中明确标识来源。
- [x] 增加可重复的自动验证模式及 JSONL 日志，正常启动仍需人工使能。

## Task 5：验证与可运行交付

- [x] 运行 `ctest --test-dir client/build --output-on-failure`，所有核心测试通过。
- [x] 运行独立进程集成验证：至少 5 秒正常回显、六轴字节比对、50 Hz 目标速率且不超 75 Hz、模拟器停止/重启后不自动恢复跟随。
- [x] 启动可见 Qt 程序，保存截图并检查连接状态和轴值显示。
- [x] 打包必要 DLL 与 Qt platforms 插件，在不依赖编译目录 PATH 的进程中执行启动验证。
- [x] 写 README、双击启动入口、依赖快照与阶段记录。明确视频、真串口、真实官方链路尚未验收。

## 已知边界

本轮交付对应设计 P0/P1；Qt 网络线程使用 Paho C，避免移植北航 POSIX broker。官方消息定义来自本地协议；北航和复旦作为架构/协议核对参考，不复制其整套程序。Ubuntu 22.04 默认 Protobuf 3.12 不满足 proto3 optional 要求，后续部署需升级。

## 执行结果

Windows P0/P1 已完成，证据见 `client/docs/verification.md`。已运行9个C++业务测试（含初始化清理共11项）、15个Python测试、3个跨进程场景和独立打包启动验证。已执行规格与代码审查，修复采样时间竞争及retained遗嘱绕过。工作保留在 `client` 独立本地仓库，未发布远端。
