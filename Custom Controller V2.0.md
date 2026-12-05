# Custom Controller V2.0

**面向 RoboMaster 的六轴主臂控制器与自定义客户端项目**

6 × DM4310 · DM MC_02 / STM32H723 · Qt6 / C++ · MQTT / Protobuf · Windows

更新时间：2026-12-05  
当前阶段：**Windows 客户端 P1 模拟闭环已验证；控制器固件完成编译基线，尚未上板验证。**

> 项目名称中的 V2.0 是项目迭代名称，不代表全部功能已完成或已经通过比赛现场验收。当前客户端软件版本为 0.1.0。

## 项目简介

Custom Controller V2.0 旨在构建一套由六轴输入主臂和 PC 客户端组成的 RoboMaster 自定义终端。

操作者拖动由六个达妙 DM4310 构成的主臂，主控采集关节角度和操作状态；PC 客户端负责输入有效性检查、交互显示、通信转发与诊断；机器人端负责目标解析、限位、限速和实际运动控制。

项目分为两条可以独立开发、独立验证的主线：

- **控制器主线**：板卡启动 → 单电机反馈 → 六轴采集与标定 → 操作状态与串口通信 → 本地重力补偿。
- **客户端主线**：模拟输入 → MQTT/Protobuf 回显 → 真实串口接入 → 视频与诊断 → 官方链路和机器人联调。

六个 DM4310 全部用于操作者主臂，**不包含机器人执行臂**。主臂本地补偿使能与机器人跟随使能分别管理。

## 当前成果

| 模块 | 当前状态 | 验证范围 |
|---|---|---|
| Windows 原生客户端 | 已实现并运行 | Qt6/C++ 界面、六轴模拟输入、状态与日志 |
| MQTT / Protobuf | 已完成本地模拟闭环 | 独立 TCP broker、独立模拟接收端、原始载荷回显 |
| 输入与会话有效性 | 已实现并测试 | 失新、重复、乱序、旧会话、断线与重新授权 |
| 启动与打包 | 已验证 | 原生 DLL/Qt 插件部署、重复启动复用窗口 |
| MC_02 固件 | 已建立启动基线 | 本机 Keil 编译 0 错误、0 警告；未验证真实电机反馈 |
| 六轴实物采集与标定 | 待开发 | 依赖电机参数、接线及单轴反馈验证 |
| 串口输入适配 | 待开发 | 需与控制器主线冻结帧格式和 CRC |
| H.265 视频 | 待开发 | 尚未实现本项目的视频接收与显示 |
| 官方图传与机器人随动 | 待联调 | 尚无真实链路或实际运动验收结果 |

### 客户端界面

![Custom Controller V2.0 Windows 客户端模拟运行界面](client/docs/windows-p1.png)

界面展示六轴角度、连接状态、跟随与离合、发送速率、回显往返时间、数据年龄和事件日志。图中数据来自本地模拟器；截图中的端口是自动化测试使用的临时端口，日常演示默认使用 `3333`。

## 系统架构

### 已跑通的本地模拟链路

```mermaid
flowchart LR
    INPUT["六轴手动输入 / 连续波形"] --> CLIENT["Windows Qt6/C++ 客户端"]
    CLIENT -->|"CustomControl / Protobuf"| BROKER["本地 MQTT Broker"]
    BROKER --> ROBOT["Python 模拟机器人<br/>载荷与会话校验"]
    ROBOT -->|"CustomByteBlock / 原字节回显"| BROKER
    BROKER --> CLIENT
    CLIENT --> VIEW["状态界面 / JSONL 日志"]
```

客户端与模拟服务在独立进程中运行，通过真实 TCP/MQTT 收发。Python 和 C++ 分别实现载荷解析，用于交叉验证；回显不是由客户端界面自行生成。

### 最终目标架构

以下为计划中的完整系统，虚线连接尚未通过实机联调。

```mermaid
flowchart LR
    ARM["6 × DM4310 主臂"] -. "经典 CAN" .-> MCU["MC_02<br/>采集 / 标定 / 本地补偿"]
    MCU -. "USB CDC / UART" .-> PC["PC 自定义客户端"]
    PC -. "MQTT / Protobuf" .-> LINK["官方终端服务与图传链路"]
    LINK -. "0x0311 控制下行" .-> ROBOT["机器人解析与本地运动控制"]
    ROBOT -. "0x0310 状态回传" .-> LINK
    LINK -. "CustomByteBlock" .-> PC
    LINK -. "UDP 3334 / H.265" .-> VIDEO["客户端视频显示"]
```

## 硬件与软件选型

### 控制器

| 项目 | 当前选择 |
|---|---|
| 主臂电机 | 6 × 达妙 DM4310 |
| 主控 | 达妙 DM MC_02 |
| MCU | STM32H723VGTx |
| 调试器 | DAPLink / CMSIS-DAP，SWD |
| 开发工具 | STM32CubeMX、Keil µVision 5、VS Code |
| 备用主控 | 大疆 C 板，尚未进行移植 |

主臂几何、质量、重心、零位、方向、关节行程及电机具体固件参数仍需根据实物建立。外部项目的重力系数和机械参数不直接作为本项目参数。

### 客户端

| 层级 | 技术 |
|---|---|
| 正式桌面程序 | C++17、Qt6 Widgets |
| 构建 | CMake、Ninja、MinGW-w64 UCRT64 |
| 网络 | Eclipse Paho MQTT C |
| 消息序列化 | Protobuf v3 |
| 独立模拟器 | Python、amqtt、paho-mqtt、Protobuf |
| 验证 | QtTest、Python unittest、跨进程集成测试 |
| 日志 | JSONL |

首版目标是 **Windows 原生**；Linux 备选为 **Ubuntu 22.04**，尚未完成 Linux 构建验收。Ubuntu 22.04 系统自带 Protobuf 3.12 低于本项目协议所需的 3.15，需要另行升级。

MSYS2 用于安装构建工具与依赖，生成的客户端是原生 Windows 程序，运行时不依赖 WSL 或 MSYS shell。

## 快速开始

### 已有本地构建产物

在已经完成依赖安装、构建和打包的工作目录中，双击：

```text
client/Start-Demo.cmd
```

启动器会启动本地模拟器，再打开客户端。关闭客户端后，它会结束自己启动的模拟器。再次双击会切回已有窗口，连续双击不会创建重复实例。

操作步骤：

1. 等待“链路状态”显示“已连接”，确认 ECHO 计数持续增加。
2. 修改 J1–J6 数值，或勾选“连续波形”。
3. 点击“使能模拟跟随”；该操作要求输入有效且当前会话已有一致回显。
4. 使用“离合暂停”或“停止跟随”观察状态变化。
5. 勾选“暂停输入（失新测试）”，确认客户端停止转发并解除跟随。
6. 恢复输入后，重新手动使能；通过“打开日志目录”查看报文与状态变化。

默认模拟地址为 `127.0.0.1:3333`。P1 程序只支持本地模拟，没有真实机器人地址配置入口。

### 从源码准备 Windows 环境

源码下载后需要先构建，不能将 `Start-Demo.cmd` 当作包含所有依赖的独立安装程序。需要 Windows、Python 3.13，以及同一套 UCRT64 工具链。

安装 [MSYS2](https://www.msys2.org/)，在 **UCRT64 shell** 中更新系统并安装依赖：

```bash
pacman -Syu
```

若核心更新要求关闭终端，重新打开 UCRT64 shell，再执行更新，之后安装：

```bash
pacman -S --needed \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-qt6-base \
  mingw-w64-ucrt-x86_64-paho.mqtt.c \
  mingw-w64-ucrt-x86_64-protobuf
```

在项目根目录打开 **Windows PowerShell**，执行：

```powershell
cd client

# 按实际 MSYS2 安装位置修改这一项。
$toolchainRoot = 'C:\msys64\ucrt64'

python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements-sim.lock.txt

powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-windows.ps1 -ToolchainRoot $toolchainRoot
.\.venv\Scripts\python.exe scripts\package-windows.py --toolchain $toolchainRoot

.\Start-Demo.cmd
```

构建脚本会运行 C++ 核心测试。打包后的可执行文件位于：

```text
client/dist/RMTerminal/RMTerminal.exe
```

应保留其旁边的 DLL、Qt 插件和许可文件；完整本地演示还需要 Python 虚拟环境及模拟器源码。`build/`、`dist/`、`.venv/` 和运行日志是本地生成内容，不属于源码目录的必要提交内容。

MSYS2 是滚动仓库，后续安装版本可能变化。本次使用的具体依赖见 [工具链快照](client/docs/toolchain-packages.txt) 和 [Python 依赖锁定文件](client/requirements-sim.lock.txt)。更详细说明见 [客户端 README](client/README.md)。

### 控制器固件入口

当前固件位于 `firmware/mc02_single_motor/`，来自达妙官方例程的可追溯快照，并移除了入口中的自动使能、参数保存和周期控制行为。

| 工具 | 入口 |
|---|---|
| CubeMX | `firmware/mc02_single_motor/CtrBoard.ioc` |
| Keil | `firmware/mc02_single_motor/MDK-ARM/CtrBoard.uvprojx` |
| VS Code | 打开项目根目录，使用已有构建任务 |

当前版本只完成启动工程的本机编译，没有启动 CAN 采集环路，也没有验证驱动电机。进入实物测试前，应按 [固件说明](firmware/mc02_single_motor/README.md) 和 [DAPLink 首次上板步骤](docs/controller/DAPLink首次上板.md) 核对板卡与电机版本。

## 通信设计

### 官方协议边界

协议基线为《RoboMaster 2027 机甲大师高校系列赛通信协议 V1.0.0（20261029）》。后续协议更新需要重新核对。

| 项目 | 官方边界 | 当前实现 |
|---|---|---|
| MQTT | 服务端 `192.168.12.1:3333`，终端 `192.168.12.2` | P1 仅使用本地回环地址 |
| 身份 | clientID 使用所连接机器人的官方 ID | 本地测试固定为 `1` |
| 消息格式 | Protobuf 二进制，topic 为指令名 | 已实现 `CustomControl` / `CustomByteBlock` 最小消息 |
| 控制载荷 | `CustomControl.data` 最大 60 B，最高 75 Hz、最高 QoS1 | 固定 48 B，目标 50 Hz，使用 QoS0 |
| 回传 | `CustomByteBlock` 自定义数据 | 实验回显：`RME1` 标识 + 原控制载荷 |
| 机器人串口 | `0x0311` 下行、`0x0310` 上行 | 尚未实机验证 |
| 视频 | UDP 3334、H.265、1920×1080、60 fps | 尚未接入 |

### 项目内部 48 B 载荷

该格式沿用项目总览草案，当前用于本地模拟实验，**尚未冻结为 MCU 和机器人正式接口**。

| 偏移 | 字段 | 大小 | 含义 |
|---|---|---|---|
| 0 | `version` | 1 B | 实验协议版本 |
| 1 | `mode` | 1 B | 输入模式 |
| 2 | `flags` | 2 B | 跟随、离合、标定有效 |
| 4 | `session_id` | 4 B | 当前控制会话 |
| 8 | `sequence` | 4 B | 帧序号 |
| 12 | `sample_tick_ms` | 4 B | 采样单调时刻的低 32 位 |
| 16 | `joint_rad[6]` | 24 B | 六轴 float32 角度，单位 rad |
| 40 | `buttons` | 2 B | 按键状态 |
| 42 | `valid_mask` | 1 B | 六轴有效位 |
| 43 | `fault_code` | 1 B | 概要故障码 |
| 44 | `config_id` | 4 B | 配置版本 |

多字节字段采用小端编码，浮点采用 IEEE 754 float32。字段取值、回显格式和状态规则见 [P1 实验接口](client/docs/protocol-p1.md)。

### 有效性与恢复规则

- 输入超过 **100 ms** 未更新，停止转发并解除跟随。
- 回显超过 **150 ms**，解除跟随并重新建立会话。
- 新会话先发送未使能帧，收到有效回显后才接受人工使能。
- 回显必须属于当前会话、对应已发送序号，并与原始载荷逐字节一致。
- 重复、倒退、旧会话、无效数值和错误长度不能成为有效目标。
- 控制消息不使用 retained，不保存离线待重发目标；错过发送周期不补发突发积压。
- 断线或输入恢复后，不自动恢复跟随。

上述超时是本地实验参数。模拟 RTT 不代表比赛网络单向延迟，也不代替机器人端的本地看门狗、限位和限速。

## 测试与验证

2026-12-05 已记录的本机 Windows 测试结果如下：

| 测试 | 结果 |
|---|---|
| C++ 核心 | 9 个业务用例；含初始化/清理共 11 项通过 |
| Python 模拟器 | 15 项通过，包含真实 TCP 收发和 retained 遗嘱拒绝 |
| 启动器 | 2 项通过，覆盖并发/重复启动、退出清理、重新启动、外部端口占用 |
| 正常模拟闭环 | 389 发 / 389 回显，1 个会话；滑动一秒最多 50 帧，平均 RTT 3.20 ms |
| 输入失新 | 暂停后停止发送，恢复通信后保持未使能 |
| 模拟器重启 | 重连与回显恢复，未自动恢复跟随 |
| 独立打包运行 | 去除工具链 PATH 后，390 发 / 390 回显，1 个会话 |
| 固件编译 | 启动基线 0 错误、0 警告；不代表上板或电机通信成功 |

客户端结果来自短时本机模拟测试，尚未完成真实链路及长时间稳定性验证。详情见 [客户端验收记录](client/docs/verification.md) 和 [控制器工程基线记录](docs/verification/2026-12-05_工程基线.md)。

在 `client` 目录下复测：

```powershell
$toolchainRoot = 'C:\msys64\ucrt64'

powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-windows.ps1 -ToolchainRoot $toolchainRoot
.\.venv\Scripts\python.exe -m unittest discover -s tests -p test_simulator.py -v
.\.venv\Scripts\python.exe tests\integration.py --toolchain $toolchainRoot

# 以下两项要求已经完成 package-windows.py 打包。
.\.venv\Scripts\python.exe tests\integration.py --exe dist\RMTerminal\RMTerminal.exe --packaged --normal-only
.\.venv\Scripts\python.exe -m unittest discover -s tests -p test_launcher.py -v
```

图形集成测试会打开临时窗口；运行时顺序执行测试与打包，避免高负载影响短时延迟测量。

## 项目结构

```text
Custom Controller V2.0/
├── README.md                         # GitHub 首页
├── Custom Controller V2.0.md          # 项目文档同名副本
├── client/
│   ├── src/                          # Qt 界面、会话、载荷、通信线程
│   ├── proto/                        # Protobuf 消息定义
│   ├── sim/                          # 独立 broker 与模拟机器人
│   ├── tests/                        # 核心、模拟器、启动器与集成测试
│   ├── scripts/                      # Windows 构建、打包、启动
│   ├── docs/                         # 接口、测试记录与界面截图
│   ├── CMakeLists.txt
│   └── Start-Demo.cmd
├── firmware/
│   └── mc02_single_motor/            # MC_02 固件启动基线
├── docs/
│   ├── controller/                   # 控制器进度与上板步骤
│   ├── verification/                 # 固件构建验证记录
│   └── superpowers/                  # 设计与实施记录
├── tools/                            # 固件构建工具
└── research/                         # 本地调研、来源索引与参考资料
```

目录树描述当前本地项目。`research/` 是开发资料库，运行客户端不依赖其中的源码归档或 PDF；第三方资料不作为项目自有代码的一部分。

## 开发路线

### 控制器主线

- [x] 确认六轴 DM4310、MC_02、STM32H723VGTx 与 DAPLink。
- [x] 建立可追溯的固件启动基线并完成本机编译。
- [ ] 完成板卡首次下载与启动验证。
- [ ] 完成单电机真实反馈、帧统计与失联检测。
- [ ] 扩展六轴采集、零位、方向、有效位和配置管理。
- [ ] 冻结串口帧格式、CRC 与操作状态语义。
- [ ] 建立机械模型，验证单轴与多轴本地重力补偿。

### 客户端主线

- [x] 建立 Windows 原生 Qt6/C++ 工程。
- [x] 跑通六轴模拟输入、MQTT/Protobuf 与独立回显。
- [x] 实现输入失新、会话校验、人工使能与断线恢复。
- [x] 完成本地打包与重复启动处理。
- [ ] 接入真实主臂串口，验证半包、粘包、CRC 和重同步。
- [ ] 实现 H.265 视频接收、解码、断流检测与恢复。
- [ ] 接入必要比赛状态、配置管理与日志回放。
- [ ] 完成官方图传、机器人解析端与受控随动联调。
- [ ] 完成长时间稳定性、现场部署及 Ubuntu 22.04 验证。

## 文档导航

| 文档 | 内容 |
|---|---|
| [项目总览](RoboMaster_自定义终端项目总览_V0.1.md) | 总体路线、选型、职责边界与阶段验收 |
| [控制器主线进度](docs/controller/主线进度.md) | 已确认硬件、源码依据、待核实条件 |
| [控制器固件说明](firmware/mc02_single_motor/README.md) | 工程入口、编译与当前启动行为 |
| [客户端运行说明](client/README.md) | 本地启动、构建、打包与复测 |
| [客户端实验接口](client/docs/protocol-p1.md) | 48 B 格式、会话、超时与日志 |
| [客户端验收记录](client/docs/verification.md) | 测试证据、问题修复与验证边界 |
| [来源与依赖](client/docs/sources.md) | 协议、参考工程和第三方库 |

## 参考与致谢

- [达妙 motor-control-routine](https://github.com/dmBots/motor-control-routine)：MC_02 固件起点；当前引用快照为 `ae6c1031056908d3d8059f003bd015a9d6b21894`。
- [达妙 DM-MC02](https://github.com/dmBots/DM-MC02)：板卡资料参考。
- [北航 RM2027 自定义终端通信后端](https://github.com/BUAA-Transistor-alg/RM2027-CustomTerminal-CommunicationBackend)：2027 协议、模拟服务和通信边界参考。
- [复旦 RM26_Client](https://github.com/ClearWei/RM26_Client)：桌面客户端分层、视频与模拟验证思路参考。
- [山东科技大学 open_master_controller](https://github.com/Runzelee/open_master_controller)：主臂采集、补偿与参数辨识流程参考；电机配置和机械参数与本项目不同。

本项目是独立开发项目，与 DJI / RoboMaster 无官方隶属关系。参考项目的已实现能力不代表本项目已经完成对应功能。

## 许可证

本项目当前尚未指定整体开源许可证。固件上游、第三方库和素材分别保留其原有版权及许可；具体来源见各模块文档。公开仓库不等同于自动授予 MIT、GPL 或其他许可。

---

**文档状态说明：**本页以已记录的实现与测试结果为依据，后续以各模块的最新验证记录为准。文内使用仓库相对路径，上传到 GitHub 时应保持目录结构，并一并提交 `client/docs/windows-p1.png` 等被引用的文件。
