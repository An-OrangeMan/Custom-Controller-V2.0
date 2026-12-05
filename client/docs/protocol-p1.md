# P1 实验接口 v1

这是 Windows 本地模拟约定，尚未冻结为 MCU/机器人实机接口。保持总览的 48 B 布局，并对模拟模式明确取值。

## 官方封装

MQTT 3.1.1：本地 broker `127.0.0.1:3333`。客户端 ID `1`；机器人模拟对端使用独立调试 ID。topic=`CustomControl`，protobuf `optional bytes data=1`；回显 topic=`CustomByteBlock`，同样使用字段 1。包命名空间不参与 protobuf wire 格式匹配。

控制数据固定 48 B，小于官方 60 B 上限；发送目标 50 Hz，漏过周期不追赶补发。使用 QoS0（官方规定最高 QoS1，未要求必须 QoS1），retained=false、clean session=true、无持久化；断线期间不调用 publish，也不存储待重发控制消息。

## 控制载荷

| 偏移 | 字段 | 类型/约束 |
|---|---|---|
| 0 | version | u8=1 |
| 1 | mode | u8=1，本地模拟关节输入 |
| 2 | flags | u16，bit0=跟随请求，bit1=离合暂停，bit2=标定有效且必须为1；其他位为0 |
| 4 | session_id | 非零 u32，新连接或失效恢复生成新 ID |
| 8 | sequence | u32，按模2³²递增；重复/倒退不接受 |
| 12 | sample_tick_ms | u32，客户端单调采样时刻低32位，不与机器人时钟直接相减 |
| 16 | joint_rad[6] | float32×6；有限值，实验范围严格 abs≤数学π，UI 使用±3.14 |
| 40 | buttons | u16，当前为0 |
| 42 | valid_mask | u8=0x3f |
| 43 | fault_code | u8=0 |
| 44 | config_id | 非零u32，当前为1（SIM-1） |

以上多字节字段全部小端；不使用 C++ 原生结构体 memcpy 打包。实验角度范围不是实物机械限位。连续波形是程序生成的模拟数据，标定有效位只代表该模拟配置有效。

## 回显与授权

`CustomByteBlock.data = b'RME1' + 原控制载荷48B`，共52B。这是实验回显，不是官方定义的机器人业务数据。客户端要求当前会话、已发序号、全部原始字节一致，且发送到收到回显不超过150ms；重复、未知、过期、旧会话回显被拒绝。

新会话第一帧必须未使能。界面收到该会话有效回显且输入新鲜后才开放“使能模拟跟随”。网络重连、输入超过100ms未更新、回显超过150ms后解除跟随；数据恢复后仍需人工操作。测试模式只在启动后1500ms请求使能一次，绝不在重连后重复授权。

离合为独立状态位。`follow=1,clutch=1` 表示暂停目标推进的操作意图，本模拟器只校验和回显，不实现机械映射或机器人运动。

模拟接收端150ms看门狗按其本地时钟工作，重复或无效帧不刷新。超时后同会话未使能帧可以作为诊断输入回显，但不会解除超时锁存；恢复使能必须建立新会话。退休会话保留，最多4096个，超过后拒绝新会话并要求重启模拟器。

正常 retained PUBLISH 与 retained Last Will 均在 broker 入口拒绝；因为 MQTT 3 实时转发会清除 RETAIN 标志，仅在订阅端检查该标志不足。该模拟器补丁固定针对 amqtt 0.11.3，并有真实 TCP 回归测试。

## 日志与测量

客户端 JSONL：`started/connected/sent/echo/state/follow_request/disconnected/stopped`，含进程单调毫秒、UTC时间，控制帧记录会话/序号/flags/六轴/raw十六进制。模拟端记录 `ready/accepted/reject/watchdog/stopped` 及单调纳秒。

界面速率是窗口计数实测，不假定定时器恰好50Hz；RTT只表示本机模拟往返。两个进程时钟不能直接作为不同设备的同步时钟。最终控制超时与频率须用实际链路重新验证。
