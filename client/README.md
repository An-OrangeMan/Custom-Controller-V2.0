# 六轴自定义终端 · Windows 客户端 P1

本目录是客户端主线，依据项目总览和 2027 V1.0.0 官方通信协议构建。正式界面是原生 Qt6/C++ 程序；Python 仅运行独立模拟器。当前范围是本地六轴输入与 MQTT/Protobuf 往返回显，串口、视频和真实机器人接入属于后续阶段。

## 本机启动

双击本目录的 **`Start-Demo.cmd`**。它启动本地模拟器，再打开客户端；关闭客户端后会结束它创建的模拟器。

**再次双击会切回已有窗口**，不会再启动一套模拟器；连续双击也会合并为同一个运行实例。

1. 等待“链路状态：已连接”，并看到 ECHO 计数增加。
2. 修改 J1–J6 输入框，或勾选“连续波形”，观察六轴数值及回显。
3. 点击“使能模拟跟随”。只有当前会话收到核对一致的回显后，该按钮才可用。
4. 勾选“离合暂停”观察跟随状态；点击“停止跟随”解除使能。
5. 勾选“暂停输入（失新测试）”，超过 100 ms 后客户端停止发送并解除跟随；恢复输入后必须重新手动使能。
6. “打开日志目录”可查看此次客户端和模拟器的 JSONL 原始记录。

默认只连接 `127.0.0.1:3333`。本版没有现场 IP 配置入口，不会连接真实机器人。只有端口被其他程序或没有对应客户端窗口的独立服务占用时才会报错，可关闭对应服务，或改用：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\run-demo.ps1 -Port 13333
```

## 已选平台

首版为 **Windows 原生**，备选兼容目标为 **Ubuntu 22.04**。

| 平台 | 优点 | 代价 |
|---|---|---|
| Windows | 当前电脑直接运行；与 Keil、设备管理器、串口工具协作方便；便于交付桌面程序 | 需统一编译器和依赖，打包 Qt 插件及全部 DLL；北航 Linux 后端不可直接链接 |
| Ubuntu 22.04 | 更贴近参考后端的 Linux 工具和依赖；适合 ROS/Linux 团队 | 系统 Protobuf 3.12 需升级到支持 proto3 optional 的版本；显卡、设备权限与实际桌面解码仍需验证 |

MSYS2 仅用于安装构建依赖。生成的客户端使用 UCRT64 原生 Windows DLL，不需要 WSL 或 MSYS shell 运行。

## 构建与复测

本次使用的工具链目录：

`%USERPROFILE%\.cache\rm-client-toolchain\msys64\ucrt64`

构建脚本默认按当前用户目录寻找该路径，也可传入 `-ToolchainRoot`。

```powershell
# 当前目录为 client
.\scripts\build-windows.ps1
.\.venv\Scripts\python.exe -m unittest discover -s tests -p test_simulator.py -v
.\.venv\Scripts\python.exe tests\integration.py
.\.venv\Scripts\python.exe scripts\package-windows.py
.\.venv\Scripts\python.exe tests\integration.py --exe dist\RMTerminal\RMTerminal.exe --packaged --normal-only
```

集成测试会短暂显示客户端窗口，测试正常往返、输入失新和 broker 重启。自动使能仅存在于显式 `--self-test` 测试模式，正常启动默认不使能。

独立运行模拟器：

```powershell
.\.venv\Scripts\python.exe -m sim.simulator --port 3333 --log logs\simulator.jsonl
```

若重建 Python 环境：

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements-sim.lock.txt
```

工具链初装：使用 [MSYS2 官方发布](https://github.com/msys2/msys2-installer/releases/tag/2026-11-20) 的 `msys2-base-x86_64-20261120.tar.xz`，校验 SHA-256 `bd267f65e3656706d5e3b27d4f7d6c498e8ee3a54fcc3be200b7079bfc01f74a` 后解压。在该环境的 UCRT64 shell 执行完整更新（核心更新退出后再运行一次），然后安装：

```bash
pacman -Syu
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-paho.mqtt.c mingw-w64-ucrt-x86_64-protobuf
```

这是滚动仓库，未来安装版本可能不同；本轮准确版本保存在 [依赖快照](docs/toolchain-packages.txt) 与 `requirements-sim.lock.txt` 中。不要混用 MSVC、UCRT64 和 Linux 库。

## 目录与接口

- `src/`：Qt 界面、输入会话、载荷编解码、MQTT 工作线程。
- `proto/terminal.proto`：官方 `CustomControl` / `CustomByteBlock` 最小消息定义。
- `sim/`：独立 TCP MQTT broker 与模拟机器人；动态 Protobuf 定义，与 C++ 独立实现。
- `tests/`：核心测试、模拟器测试、跨进程集成测试。
- `scripts/`：构建、DLL 打包和启动器。
- `dist/RMTerminal/`：打包后的本地原生客户端。
- `logs/`：运行报文和测试过程记录，不纳入 Git。

详见 [P1 实验接口](docs/protocol-p1.md)、[来源与依赖](docs/sources.md)。每条回显只能证明模拟接收端校验收到的数据，不能证明官方图传、串口或机器人运动成功。

本轮 P1 限制：单个本地模拟客户端，MQTT clientID 固定 `1`，QoS0、无 retained/离线控制队列；不提供真串口、比赛状态、视频、标定持久化或轨迹回放。最终比赛用 ID、QoS 策略和接口要在真实设备联调前确定。
