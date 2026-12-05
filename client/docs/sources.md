# 来源与依赖记录

## 规范与参考

- 官方本地资料：《RoboMaster 2027 机甲大师高校系列赛通信协议 V1.0.0（20261029）》，§2、§2.2.2、§2.2.20。proto文件保留字段1 bytes的线上格式。
- 本地总览：项目根目录 `RoboMaster_自定义终端项目总览_V0.1.md`；48B内部载荷沿用该文档草案。
- [北航 RM2027 通信后端](https://github.com/BUAA-Transistor-alg/RM2027-CustomTerminal-CommunicationBackend)：阅读 README、CMake、协议和移植边界，作为协议参考；本P1没有复制其POSIX broker、视频或C API源码。
- 北航归档 SHA-256：`7be1265fd15450f1089560e407c74ac9360d0de5ad17d78501d663babaca4024`；对应项目 `research/downloads/` 内main归档，不等同已核实的Git提交。
- [复旦 RM26_Client](https://github.com/ClearWei/RM26_Client)：参考模块组织与模拟验证思想；没有复制其2026 schema或界面素材。

## 使用的库

| 依赖 | 用途 | 上游许可入口 |
|---|---|---|
| Qt6 | 原生界面、核心工具、测试 | https://www.qt.io/licensing/ |
| Eclipse Paho MQTT C | Windows MQTT客户端 | https://github.com/eclipse-paho/paho.mqtt.c |
| Protobuf | 官方消息编解码 | https://github.com/protocolbuffers/protobuf |
| amqtt 0.11.3 | 本地模拟broker，覆盖retained遗嘱过滤 | https://github.com/Yakifo/amqtt |
| paho-mqtt 2.1.0 | 独立Python机器人对端 | https://github.com/eclipse-paho/paho.mqtt.python |
| MSYS2 / MinGW UCRT64 | 构建工具和原生运行库 | https://www.msys2.org/ |

准确版本在 `toolchain-packages.txt` / `requirements-sim.lock.txt`。打包脚本把MSYS2依赖许可文件复制到 `dist/RMTerminal/licenses/`，并保存DLL依赖关系清单。当前为本地可运行验证目录，尚未制作公开发布安装器。
