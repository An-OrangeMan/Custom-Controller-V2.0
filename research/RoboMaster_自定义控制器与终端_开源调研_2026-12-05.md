# RoboMaster 自定义控制器与终端：电控开源资料调研

> GitHub 版保留调研记录与来源，文中“已下载/本地”的描述指原开发环境。下载包未随仓库发布，附件链接已指向上游来源。



检索日期：2026-12-05（北京时间）。用途：为后续研发选型和源码阅读建立资料库；本轮未修改、编译或烧录任何外部固件。



## 先看结论



- **主动关节/重力补偿**：先读山东科技大学 `open_master_controller`，再读广西大学 `gravity_identification`；中国科大 RoboWalker 项目可补运动学与完整上下位机分工。

- **低成本角度采集**：先读吉林大学两代总线舵机方案、PIONEER 磁编码器方案；入门可用华东理工 Arduino+电位器项目理解最短数据链。

- **2027终端通信**：先读北航 `RM2027-CustomTerminal-CommunicationBackend`，它明确以你提供的2027 V1.0.0为基线；再参考PIP或盐师终端，复旦2026客户端用于学习界面、视频和模拟器架构。

- **自制编码器板**：SHARK-Encoder同时提供CAN固件与硬件文件，较适合直接进入硬件/电控阅读。



## 排序与核验口径



以下各表均按日期从新到旧排序，末尾另有不分类型的总时间线。



1. 找到原始论坛发布帖时使用帖子 `createAt`，不用最后编辑日期。帖子若指向后来迁移的仓库，单独保留仓库创建时间。

2. 未找到原始发布帖时使用 GitHub `created_at` 作为检索排序替代，明确标记“仓库创建（非发布日）”。它不能证明该项目当天首次公开，仓库也可能从私有转公开。

3. 时间均转为北京时间。赛季年份、文件名中的日期、README版本日期和 `pushed_at` 不等于发布时间。

4. 已核对仓库元数据、可获得的README和多数源码树；部分关键文件做了内容抽查。作者声称的测试/实赛结果属于作者报告，本次没有复现。

5. “公开源码”不自动意味着有完整开源许可证。表中许可证为GitHub识别结果，第三方库与论坛附件声明仍需分别看；Origin的GPL与非商用文字冲突已单列。



## 本地资料与2027协议边界



你原有的三份PDF已提取文本，关键协议页已渲染核对：



- `RoboMaster 2027 机甲大师超级对抗赛比赛规则手册V1.0.0（20261015）.pdf`：PDF第29页/印刷第28页，§3.3.1，将原自定义控制器与自定义客户端合并为“自定义终端”，可包含显示设备、运算平台和输入设备，操作间有线接入。

- `RoboMaster 2027 机甲大师高校系列赛通信协议 V1.0.0（20261029）.pdf`：PDF第47页/印刷第46页起，终端侧MQTT直接承载Protobuf v3二进制，Protobuf≥3.15，topic为指令名，服务器192.168.12.1:3333，终端192.168.12.2，clientID为机器人编号。

- 同协议PDF第48、53页：`CustomControl`有效数据最大60B，最高75Hz、最高QoS1，机器人侧图传串口对应 `0x0311`。PDF第39、50、69页：反向 `0x0310` / `CustomByteBlock` 最大300B、50Hz。视频通过UDP3334、H.265、1080p60；每包8B大端分片头、最多1392B码流负载，无重传。

- `上海大学SRM战队-自定义控制器通信开源.pdf` 是旧链路说明：TTL/RS232、115200串口、CRC8/CRC16、0x0302。第4页链接 `https://github.com/CloudSmoke007/Controller.git`，本次API访问返回404，无法取得仓库，发布日期也未核实。保留本地PDF作为历史通信参考。



因此，旧固件的**传感器驱动、角度展开、零位标定、关节映射、重力补偿**仍可复用；旧 `0x0302/30B/RS232` 出口需要按实际终端架构重新适配。不能仅改一处命令字就认定满足2027。推荐的数据职责划分为：输入设备采集 → 终端内的有线数据接口 → MQTT CustomControl → 官方图传链路 → 机器人0x0311解析；终端内接口由团队设计，官方只定义对应外部链路。



还发现协议附录三示例默认使用 `ExactlyOnce`（QoS2），而指令表写最高QoS1；实现时应显式遵守指令表上限。第69页的 `RadarInfoToClient` 示例也有未完整定义的语法，不应把某个开源仓库的补全方式直接当成官方确认值。





## 自定义控制器电控/固件



共 28 项。



| 排序日期 | 时间依据 | 项目与入口 | 可参考内容及限制 |

|---|---|---|---|

| 2026-12-04 | 仓库创建（非发布日） | **高擎 S2 七轴姿态采集**<br>[GitHub](https://github.com/An-OrangeMan/Custom-Controller-V1.0) | RDK X5、SocketCAN、七轴角度/速度、软件零位、网页可视化；README 明确不含 RoboMaster 通信链路及力反馈。 |

| 2026-11-25 | 仓库创建（非发布日） | **BNGU 2025 控制器代码**<br>[GitHub](https://github.com/Lavania7/25_mech_arm_ctrler_0708) | README 称代码版本为 2025-07-08，仓库在 2026-11 才创建；有 Joint、BSP 和 STM32 工程，说明较少。 |

| 2026-10-27 | 仓库创建（非发布日） | **舵机—C板—PC—机器人参考实现**<br>[GitHub](https://github.com/Richardxrz/custom_controller) | ZP10S 总线舵机、USB CDC、MQTT CustomControl、机器人 0x0311；README 自称 AI 参考实现，基于 2026 V1.3.1，30B 载荷需对照 2027 60B 上限。 |

| 2026-10-24 | 仓库创建（非发布日） | **StandardRobotPro 派生六轴控制器**<br>[GitHub](https://github.com/hanna-cmd71/27custom_controller) | C板采集六关节位置，末端差速，UART/USB 输出，保留多种 CAN 电机驱动；名称含27，但本仓库主体是 MCU 固件，并非完整 MQTT 终端。 |

| 2026-09-22 | 仓库创建（非发布日） | **STM32H723 六舵机控制器**<br>[GitHub](https://github.com/o0yangsun/UserController) | 6×STS3215、FreeRTOS、角度累计、CRC、DMA；作者报告实车验证，输出为 0x0302 + HC-12 调试链路，须更换为目标赛季官方链路。 |

| 2026-09-15 | 仓库创建（非发布日） | **SFU Ascension 六轴主动示教臂**<br>[GitHub](https://github.com/JsonX1ng/ASN-Engineer-Custom-Controller) | C板，1×GM6020 + 5×MS4005 V3；公开代码与 CAD，README 称自稳定六自由度主臂。 |

| 2026-08-11 | 原帖发布 | **山东科技大学 SmartRobot 重力补偿控制器**<br>[原帖](https://bbs.robomaster.com/article/1938243) · [GitHub](https://github.com/Runzelee/open_master_controller) | 重点推荐：STM32H723，左右六轴 PUMA，GM6020/DM4310/JY-ME02，2ms任务、自动采样、Ridge/Huber拟合、补偿模型导出、软限位与通信健康检查。 |

| 2026-05-24 | 仓库创建（非发布日） | **天津工业大学 2026 Delta 控制器**<br>[GitHub](https://github.com/gyj0415/RM2026_Delta_Controller) | 达妙MC02/H723框架，APP/custom 中有实际关节与电机控制实现；README 多为通用框架说明，移植应阅读业务代码。 |

| 2026-04-25 | 仓库创建（非发布日） | **SkyWalker 2.1 六自由度控制器**<br>[GitHub](https://github.com/wang-fuduo/SkyWalkerControler2.1) | 达妙H7、灵足关节电机，面向26/27赛季机械臂；README 标明仍在制作中。 |

| 2026-04-05 | 原帖发布 | **贵州大学 printk 两种示教器方案**<br>[原帖](https://bbs.robomaster.com/article/1883304) | 幻尔总线舵机方案；RS00+张大头步进电机主动补偿方案，主控喵板，含关节阻抗与简单正逆解。原帖明确记录：校内正常、比赛操作间机器人无响应；304.8MB源码/机械ZIP已索引但未下载。 |

| 2026-04-03 | 仓库创建（非发布日） | **RMUL2026 工程挑战赛编码器控制器**<br>[GitHub](https://github.com/Froze23n/Engineer_Controller) | 可见 encoder.c、rs232.c、STM32F4 文件；抽查代码为多路I2C角度采集、回绕和零偏处理；仓库仅14个文件，工程依赖可能不齐。 |

| 2026-03-28 | 原帖发布 | **天津职业技术师范大学 RIEA 控制器**<br>[原帖](https://bbs.robomaster.com/article/1882875) | 达妙MC02，2×M2006+2×M3508+2×电位器；ADC/CAN采集、回绕标定、5ms保持控制、35ms DMA发送0x0302。RAR已下载，未编译。 |

| 2026-03-21 | 仓库创建（非发布日） | **太原理工大学 Nirvana 2026控制器**<br>[GitHub](https://github.com/TUT-TeamNirvana/SkyWalkerControler) | STM32F4工程、串口及板级代码公开；根目录未找到README，选型细节需进一步读源码。 |

| 2026-03-06 | 仓库创建（非发布日） | **沈阳航空航天大学 TUP 双编码器方案**<br>[GitHub](https://github.com/szc-32/TUP_2026_Engineer_User_Control) | AS5600L 与 MT6701 两套 STM32 工程；作者描述不推荐MT6701，仓库有两套驱动代码，根目录缺少README。 |

| 2026-02-11 | 仓库创建（非发布日） | **总线舵机随动臂控制器**<br>[GitHub](https://github.com/LTGBLSN/RM2026_eng_follow_arm) | 总线舵机方案，含ZP系列资料和代码；README仅简短说明，适合作驱动参考。 |

| 2026-01-02 | 仓库创建（非发布日） | **六路布瑞克编码器通信程序**<br>[GitHub](https://github.com/joyful-jogo/joyful-jogo-Season-25_Engineering-Robot_Custom-Controller) | README描述A板与USART6，包含use_custroller等三个版本；文件以压缩包提供，尚未验证完整工程，旧图传版本需区分。 |

| 2025-12-18 | 仓库创建（非发布日） | **PIONEER 2026 低成本六轴控制器**<br>[GitHub](https://github.com/woquchonglang/2026_custom_ctrl) | 重点推荐：STM32F401、AS5600/AS5600L/MT6701、两路I2C、MAX3232、OLED、FreeRTOS；默认分支 feat/module，适合研究传感采集和自制板方案。 |

| 2025-10-18 | 原帖发布 | **吉林大学 TARS_Go 2024/2025控制器**<br>[原帖](https://bbs.robomaster.com/article/764351) | 重点推荐：2024串口总线舵机，2025优必选CAN舵机，角度采集→映射→图传打包；两代电控及机械ZIP均已下载，作者报告实赛使用。 |

| 2025-08-27 | 原帖发布 | **首都师范大学 PIE 一键操作控制器**<br>[原帖](https://bbs.robomaster.com/article/803886) · [GitHub](https://github.com/sr-wrcr/rm2025--automatic-bullet-exchanger) | 物理按键触发买弹/买活等GUI操作，公开软件与硬件机械网盘；是按键辅助方案，不是六轴机械臂控制器。 |

| 2025-08-13 | 仓库创建（非发布日） | **天津工业大学框架 Delta 方案**<br>[GitHub](https://github.com/KLnormal/Custom_control_26) | H723/达妙MC02、C++业务层、APP/custom；README声明开发阶段且有未测试功能。 |

| 2025-02-13 | 原帖发布 | **厦门理工 PFA 2024 控制器**<br>[原帖](https://bbs.robomaster.com/article/437773) | XY导轨+M2006反馈、姿态手柄+陀螺仪、按键和液晶；原帖称含软件/机械；百度网盘nzuu，本次未下载检查软件包。 |

| 2025-01-17 | 仓库创建（非发布日） | **工程自定义控制器 STM32 工程**<br>[GitHub](https://github.com/SuperLiaohy/CustomCtrl) | 有STM32F4、CAN、UART、按键等代码，根目录未找到README；作为补充线索。 |

| 2024-12-08 | 仓库创建（非发布日） | **仲恺农业工程学院 奇点 2025 控制器**<br>[GitHub](https://github.com/lc6464/RM_Engineer_SelfDefined_Controller_2025) | 公开嵌入式及可视化相关工程，树中可见BMI088、EC11、按键、屏幕与回调；README简短，具体机械方案待源码分析。 |

| 2024-08-22 | 仓库创建（非发布日） | **中国科大 RoboWalker 2024 控制器**<br>[GitHub](https://github.com/RoboWalker/Engineer2024_Custom_Contoller) | 重点推荐：达妙F4、C++、Eigen矩阵运算、Controller_xyz/rpy、CAN/UART、CRC；附完整技术文档，并有配套机器人下位机和ROS2仓库。 |

| 2024-06-25 | 原帖发布 | **华东理工 Origin 电位器控制器**<br>[原帖](https://bbs.robomaster.com/article/9669) · [GitHub](https://github.com/aybguhyb/RM2024_ORIGIN_EG_CTRLER) | 重点推荐入门：电位器+Arduino，无机械臂解算；作者当时整机成本约72元，含代码、接线和机械说明。GitHub识别GPL-3.0，但README/原帖又写非商用，授权表述需核对。 |

| 2024-01-07 | 仓库创建（非发布日） | **Controller_Customer STM32 工程**<br>[GitHub](https://github.com/tiwzz/Controller_Customer) | 公开STANDARD1.7工程与驱动，说明简略；不以仓库名推断其测试完整性。 |

| 2023-11-25 | 仓库创建（非发布日） | **Alliance 2023 机械臂控制器**<br>[GitHub](https://github.com/AlrayQiu/Custom-controller) | 包含Code/Controler_C、STM32F4、MPU6050与JY-ME02 CAN相关代码；适合历史同构/姿态方案参考。 |

| 2023-10-29 | 原帖发布 | **南航 长空御风 2023 位姿控制器**<br>[原帖](https://bbs.robomaster.com/article/9514) · [GitHub](https://github.com/AbabalaT/robomaster_custom_controller) | 树莓派+RealSense T265+按键，Python采集、udp2uart.cpp、0x0302打包；论坛2023方案与GitHub2024代码同名对应，仓库未由原帖直接链接。 |



## 自定义终端与客户端软件



共 13 项。



| 排序日期 | 时间依据 | 项目与入口 | 可参考内容及限制 |

|---|---|---|---|

| 2026-11-30 | 仓库创建（非发布日） | **MA 2027 客户端候选**<br>[GitHub](https://github.com/YD07-xyt/MA_2027_Client) | 有Qt/C++客户端、sim模拟器；README仍保留RM26 Custom Client名称与2026赛季说明，不以仓库名断言已完整适配2027。 |

| 2026-11-26 | 仓库创建（非发布日） | **2027 RMUL 3V3 终端与模拟器**<br>[GitHub](https://github.com/Yang9008-max/27RM_Terminal) | Qt/C++、MQTT/Protobuf、UDP视频与模拟器；README明确保留复旦EGA的RM26_Client来源说明，列为派生候选，不能以仓库名称认定完整适配2027。 |

| 2026-11-23 | 仓库创建（非发布日） | **南京大学 Windows 终端派生项目**<br>[GitHub](https://github.com/xieyunyan-123/RM-Custom-Terminal) | 明确基于ClearWei/RM26_Client，提供Windows构建/模拟器脚本及图传实验；需补齐上游资源，属于派生版本。 |

| 2026-11-20 | 仓库创建（非发布日） | **中国石油大学北京 SPR 2027 客户端**<br>[GitHub](https://github.com/SPR-Algorithm/SPR_Client_27) | 覆盖超抗/联盟赛3V3/1V1的界面、图传和赛事交互；持续开发中，未在本机编译或接官方设备验证。 |

| 2026-11-20 | 仓库创建（非发布日） | **Alliance 2027 终端与RMCS桥接**<br>[GitHub](https://github.com/Alliance-Algorithm/Alliance-Terminal) | 控制与界面进程隔离，UDS↔MQTT，60B上行/300B下行；README有未完成阶段，不能视为整套已完成终端。 |

| 2026-11-17 | 仓库创建（非发布日） | **盐城师范 2027 自定义终端**<br>[GitHub](https://github.com/devb00ker/yctu-ctcb-main) | Python/PySide6，明确2027 V1.0.0；MQTT/Protobuf、UDP HEVC、模拟器、记录回放；地图坐标未校准，未打包独立EXE。 |

| 2026-10-30 | 仓库创建（非发布日） | **LY27 重装与指挥手终端**<br>[GitHub](https://github.com/starbeloved1/LY27_Client) | C++17/Qt6.8、23下行topic、赛事命令、UDP/H.265；实际输入设备与完整角色界面尚未接入，雷达schema含暂定项。 |

| 2026-10-29 | 原帖发布 | **北航 2027 自定义终端通信后端**<br>[原帖](https://bbs.robomaster.com/article/1972652) · [GitHub](https://github.com/BUAA-Transistor-alg/RM2027-CustomTerminal-CommunicationBackend) | 首选协议参考：明确对应2027 V1.0.0，32条消息、MQTT客户端/测试broker、UDP图传、C/Python接口、PyQt5调试面板；注意README中雷达字段的两种解释不等于官方定论。 |

| 2026-09-16 | 仓库创建（非发布日） | **RoboBraver 2027 只读信息终端**<br>[GitHub](https://github.com/zy-2006-08/RM_Terminal_27) | C++17/Qt6/QML、MQTT订阅、H.265、数据时效和模拟器；README明确不提供机器人控制上行，不能作为控制器通信成品。 |

| 2026-09-04 | 仓库创建（非发布日） | **PIP 2027 自定义终端**<br>[GitHub](https://github.com/PIP-AlgorithmGroup/PIP-Client-2027) | Qt/C++，2027协议、键鼠、HEVC、串口0x0311转CustomControl；有预发布包。README明确RMUC仍为占位页、部分HUD遥测未接入。 |

| 2026-08-26 | 原帖发布 | **复旦大学 星云EGA 2026客户端与模拟器**<br>[原帖](https://bbs.robomaster.com/article/1943329) · [GitHub](https://github.com/ClearWei/RM26_Client) | 重点推荐架构：Qt6/QML/C++、MQTT/Protobuf、视频、战术地图、独立模拟器；2026协议，迁移2027须逐条核对schema。 |

| 2026-03-30 | 原帖发布 | **江南大学 SHARK Tauri/Rust客户端**<br>[原帖](https://bbs.robomaster.com/article/1882895) · [GitHub](https://github.com/JNU-SHARK/SharkClient) | Tauri2+Vue3+Rust、H.265、MQTT、HUD；论坛2026-03-30发布，当前GitHub仓库2026-05-18创建，显示帖子与现仓库存在版本/迁移时间差。 |

| 2026-02-04 | 仓库创建（非发布日） | **Python/Qt 自定义客户端**<br>[GitHub](https://github.com/Ace-teng/RM_client) | HUD、图传、小地图、MQTT与React界面预览；主要作为2026客户端结构参考。 |



## 编码器、重力补偿、机器人接收端与模拟器



共 14 项。



| 排序日期 | 时间依据 | 项目与入口 | 可参考内容及限制 |

|---|---|---|---|

| 2026-11-17 | 仓库创建（非发布日） | **OmniX VT02/12及VT03/13图传SDK**<br>[GitHub](https://github.com/MiSAKASiRiN/vtlink) | 调试用途的直接USB/串口图传访问；作者明确不应作为2027赛场终端直连方案，正式链路仍按官方协议。 |

| 2026-10-17 | 仓库创建（非发布日） | **STM32F103 模拟图传串口桥**<br>[GitHub](https://github.com/055KiLer/simulated-video-transmission) | 115200 RS232↔921600 TTL双向透明转发，DMA环形接收+IDLE；只模拟串口通路，不实现官方赛事引擎或MQTT。 |

| 2026-10-12 | 原帖发布 | **北京理工 追梦七轴重力补偿推导**<br>[原帖](https://bbs.robomaster.com/article/1970715) | MDH、质心、势能求导、完整七轴重力贡献与递推；论坛正文与飞书文档入口已核对，飞书内容未下载。 |

| 2026-04-26 | 原帖发布 | **广西大学 ROBOTZ 静态重力参数辨识**<br>[原帖](https://bbs.robomaster.com/article/1883646) · [GitHub](https://github.com/yagami-light7/gravity_identification) | Pinocchio/URDF、串口采样、准静态清洗、thin SVD、Ridge/LS拟合并导出MCU头文件；是补偿方法模块。 |

| 2026-04-26 | 原帖发布 | **广西大学 ROBOTZ 机械臂运动学**<br>[原帖](https://bbs.robomaster.com/article/1883646) · [GitHub](https://github.com/yagami-light7/MecArm_Kinematics) | FK/Jacobian、Weighted-DLS、零空间投影、笛卡尔轨迹、H723部署；偏机器人执行端，可配合控制器研究。 |

| 2026-04-10 | 原帖发布 | **KTH7823 16位CAN磁编码器**<br>[原帖](https://bbs.robomaster.com/article/1883378) | STM32F042+KTH7823+SIT3051，拨码ID与终端电阻；原帖明确固件待更新，列为硬件参考。立创项目链接：https://oshwhub.com/vincent27/project_rvvcdmsm |

| 2026-04-08 | 原帖发布 | **SHARK CAN绝对值编码器**<br>[原帖](https://bbs.robomaster.com/article/1883346) · [GitHub](https://github.com/JNU-SHARK/SHARK-Encoder) | 重点推荐：STM32F042+MA732、14bit、CAN 1Mbps、角度/速度、RGB状态、可配ID；有固件及EDA硬件附件。 |

| 2025-11-29 | 原帖发布 | **SHARK 2026 数据模拟服务器**<br>[原帖](https://bbs.robomaster.com/article/1296480) · [GitHub](https://github.com/JNU-SHARK/SharkDataSever) | Node.js、UDP HEVC、MQTT可视化和Protobuf，适合无场地调试；2026消息需迁移。 |

| 2025-11-28 | 原帖发布 | **RMMock 第三方协议模拟器**<br>[原帖](https://bbs.robomaster.com/article/1296451) · [GitHub](https://github.com/stydxm/RMMock) | Go/OpenCV/FFmpeg，模拟视频与GameStatus；属于2026早期协议，接口覆盖有限，不能替代2027完整裁判系统。 |

| 2025-08-14 | 仓库创建（非发布日） | **青岛大学 2026 纯上位机控制框架**<br>[GitHub](https://github.com/Gcgc4514/Archit) | Linux实时内核、SocketCAN/tty、C++23、机械臂及自定义控制器输入；不属于单独操作端固件。 |

| 2025-04-12 | 原帖发布 | **哈工深 南工骁鹰串口编码器硬件**<br>[原帖](https://bbs.robomaster.com/article/714070) | STM32G030F6P6+MT6816，双4PIN串口/开漏总线选项；EDA文件已下载，密码ngxy；仅确认硬件开源，未发现固件附件。 |

| 2024-09-23 | 仓库创建（非发布日） | **PIE 遥控/自定义控制器接收模块**<br>[GitHub](https://github.com/EuwHusky/RM2024-PIE-Remote-Control) | customer_controller.c/h、remote_control.c/h，适合机器人接收端参考；不是操作端完整固件。 |

| 2024-08-22 | 仓库创建（非发布日） | **中国科大 2024 工程机器人下位机**<br>[GitHub](https://github.com/RoboWalker/Engineer_2024_Embedding) | 与控制器/ROS2配套，CAN/UART、控制转发、模式处理和备用解算；可用于理解控制器到机器人完整数据流。 |

| 2023-08-31 | 仓库创建（非发布日） | **华南虎 2023 自动兑换解算**<br>[GitHub](https://github.com/Alen-Zeng/StationLinearPath) | 主要是视觉目标到机械臂轨迹/逆解，不是自定义控制器固件；仅作为解算补充。 |



## 已识别但不计为电控源码的资料



共 3 项。



| 排序日期 | 时间依据 | 项目与入口 | 可参考内容及限制 |

|---|---|---|---|

| 2026-09-22 | 原帖发布 | **沈阳理工 Ambition 环太平洋控制器**<br>[原帖](https://bbs.robomaster.com/article/1970331) | 原帖附件仅STEP，虽有嵌入式标签且作者是电控，不能列为电控源码开源。 |

| 2024-09-27 | 原帖发布 | **香港科技大学 ENTERPRIZE 2024工程**<br>[原帖](https://bbs.robomaster.com/article/48014) | 论坛当前正文为空，能确认技术报告PDF附件；未确认自定义控制器固件下载入口。 |

| 2024-09-23 | 原帖发布 | **福建师范 Pikachu 2024控制器**<br>[原帖](https://bbs.robomaster.com/article/9612) | 正文明确为硬件与机械图纸，网盘PIKA、B站BV1EF4m177H1；未确认固件，不当作电控代码。 |



## GitHub时间、分支与许可证台账



用于区分发布时间与最近更新。`pushed_at`表示仓库最近推送，不代表最后经过实机验证。



| 仓库 | 创建日期 | 最近推送 | 默认分支 | GitHub识别许可证 |

|---|---|---|---|---|

| [An-OrangeMan/Custom-Controller-V1.0](https://github.com/An-OrangeMan/Custom-Controller-V1.0) | 2026-12-04 | 2026-12-04 | `main` | 未识别许可证 |

| [YD07-xyt/MA_2027_Client](https://github.com/YD07-xyt/MA_2027_Client) | 2026-11-30 | 2026-11-30 | `main` | MIT |

| [Yang9008-max/27RM_Terminal](https://github.com/Yang9008-max/27RM_Terminal) | 2026-11-26 | 2026-11-26 | `main` | MIT |

| [Lavania7/25_mech_arm_ctrler_0708](https://github.com/Lavania7/25_mech_arm_ctrler_0708) | 2026-11-25 | 2026-11-25 | `main` | 未识别许可证 |

| [xieyunyan-123/RM-Custom-Terminal](https://github.com/xieyunyan-123/RM-Custom-Terminal) | 2026-11-23 | 2026-11-23 | `main` | 未识别许可证 |

| [SPR-Algorithm/SPR_Client_27](https://github.com/SPR-Algorithm/SPR_Client_27) | 2026-11-20 | 2026-11-21 | `main` | MIT |

| [Alliance-Algorithm/Alliance-Terminal](https://github.com/Alliance-Algorithm/Alliance-Terminal) | 2026-11-20 | 2026-12-04 | `main` | GPL-3.0 |

| [devb00ker/yctu-ctcb-main](https://github.com/devb00ker/yctu-ctcb-main) | 2026-11-17 | 2026-11-17 | `main` | 未识别许可证 |

| [MiSAKASiRiN/vtlink](https://github.com/MiSAKASiRiN/vtlink) | 2026-11-17 | 2026-11-17 | `main` | 未识别许可证 |

| [starbeloved1/LY27_Client](https://github.com/starbeloved1/LY27_Client) | 2026-10-30 | 2026-11-10 | `main` | 未识别许可证 |

| [BUAA-Transistor-alg/RM2027-CustomTerminal-CommunicationBackend](https://github.com/BUAA-Transistor-alg/RM2027-CustomTerminal-CommunicationBackend) | 2026-10-29 | 2026-11-24 | `main` | MIT |

| [Richardxrz/custom_controller](https://github.com/Richardxrz/custom_controller) | 2026-10-27 | 2026-11-29 | `main` | 未识别许可证 |

| [hanna-cmd71/27custom_controller](https://github.com/hanna-cmd71/27custom_controller) | 2026-10-24 | 2026-10-28 | `main` | MIT |

| [055KiLer/simulated-video-transmission](https://github.com/055KiLer/simulated-video-transmission) | 2026-10-17 | 2026-10-17 | `main` | 未识别许可证 |

| [o0yangsun/UserController](https://github.com/o0yangsun/UserController) | 2026-09-22 | 2026-10-19 | `main` | 未识别许可证 |

| [zy-2006-08/RM_Terminal_27](https://github.com/zy-2006-08/RM_Terminal_27) | 2026-09-16 | 2026-11-27 | `main` | NOASSERTION |

| [JsonX1ng/ASN-Engineer-Custom-Controller](https://github.com/JsonX1ng/ASN-Engineer-Custom-Controller) | 2026-09-15 | 2026-10-12 | `main` | 未识别许可证 |

| [PIP-AlgorithmGroup/PIP-Client-2027](https://github.com/PIP-AlgorithmGroup/PIP-Client-2027) | 2026-09-04 | 2026-11-26 | `main` | Apache-2.0 |

| [ClearWei/RM26_Client](https://github.com/ClearWei/RM26_Client) | 2026-08-26 | 2026-08-26 | `main` | MIT |

| [Runzelee/open_master_controller](https://github.com/Runzelee/open_master_controller) | 2026-08-10 | 2026-08-10 | `branch-open` | MIT |

| [gyj0415/RM2026_Delta_Controller](https://github.com/gyj0415/RM2026_Delta_Controller) | 2026-05-24 | 2026-05-24 | `master` | 未识别许可证 |

| [yagami-light7/gravity_identification](https://github.com/yagami-light7/gravity_identification) | 2026-04-09 | 2026-05-02 | `main` | 未识别许可证 |

| [yagami-light7/MecArm_Kinematics](https://github.com/yagami-light7/MecArm_Kinematics) | 2026-04-20 | 2026-05-02 | `main` | 未识别许可证 |

| [wang-fuduo/SkyWalkerControler2.1](https://github.com/wang-fuduo/SkyWalkerControler2.1) | 2026-04-25 | 2026-04-25 | `master` | 未识别许可证 |

| [JNU-SHARK/SHARK-Encoder](https://github.com/JNU-SHARK/SHARK-Encoder) | 2026-01-23 | 2026-04-07 | `main` | MIT |

| [Froze23n/Engineer_Controller](https://github.com/Froze23n/Engineer_Controller) | 2026-04-03 | 2026-06-05 | `main` | 未识别许可证 |

| [JNU-SHARK/SharkClient](https://github.com/JNU-SHARK/SharkClient) | 2026-05-18 | 2026-05-21 | `main` | 未识别许可证 |

| [TUT-TeamNirvana/SkyWalkerControler](https://github.com/TUT-TeamNirvana/SkyWalkerControler) | 2026-03-21 | 2026-03-26 | `master` | 未识别许可证 |

| [szc-32/TUP_2026_Engineer_User_Control](https://github.com/szc-32/TUP_2026_Engineer_User_Control) | 2026-03-06 | 2026-03-06 | `main` | 未识别许可证 |

| [LTGBLSN/RM2026_eng_follow_arm](https://github.com/LTGBLSN/RM2026_eng_follow_arm) | 2026-02-11 | 2026-02-11 | `main` | 未识别许可证 |

| [Ace-teng/RM_client](https://github.com/Ace-teng/RM_client) | 2026-02-04 | 2026-03-04 | `main` | MIT |

| [joyful-jogo/joyful-jogo-Season-25_Engineering-Robot_Custom-Controller](https://github.com/joyful-jogo/joyful-jogo-Season-25_Engineering-Robot_Custom-Controller) | 2026-01-02 | 2026-01-02 | `main` | 未识别许可证 |

| [woquchonglang/2026_custom_ctrl](https://github.com/woquchonglang/2026_custom_ctrl) | 2025-12-18 | 2026-06-06 | `feat/module` | GPL-3.0 |

| [JNU-SHARK/SharkDataSever](https://github.com/JNU-SHARK/SharkDataSever) | 2025-11-29 | 2026-04-08 | `main` | 未识别许可证 |

| [stydxm/RMMock](https://github.com/stydxm/RMMock) | 2025-11-11 | 2026-11-12 | `main` | AGPL-3.0 |

| [sr-wrcr/rm2025--automatic-bullet-exchanger](https://github.com/sr-wrcr/rm2025--automatic-bullet-exchanger) | 2025-08-27 | 2025-08-27 | `main` | GPL-3.0 |

| [Gcgc4514/Archit](https://github.com/Gcgc4514/Archit) | 2025-08-14 | 2026-07-14 | `main` | 未识别许可证 |

| [KLnormal/Custom_control_26](https://github.com/KLnormal/Custom_control_26) | 2025-08-13 | 2025-09-29 | `master` | 未识别许可证 |

| [SuperLiaohy/CustomCtrl](https://github.com/SuperLiaohy/CustomCtrl) | 2025-01-17 | 2025-07-31 | `master` | 未识别许可证 |

| [lc6464/RM_Engineer_SelfDefined_Controller_2025](https://github.com/lc6464/RM_Engineer_SelfDefined_Controller_2025) | 2024-12-08 | 2025-03-01 | `main` | 未识别许可证 |

| [EuwHusky/RM2024-PIE-Remote-Control](https://github.com/EuwHusky/RM2024-PIE-Remote-Control) | 2024-09-23 | 2024-09-23 | `main` | 未识别许可证 |

| [RoboWalker/Engineer_2024_Embedding](https://github.com/RoboWalker/Engineer_2024_Embedding) | 2024-08-22 | 2024-08-24 | `main` | MIT |

| [RoboWalker/Engineer2024_Custom_Contoller](https://github.com/RoboWalker/Engineer2024_Custom_Contoller) | 2024-08-22 | 2024-08-24 | `main` | MIT |

| [aybguhyb/RM2024_ORIGIN_EG_CTRLER](https://github.com/aybguhyb/RM2024_ORIGIN_EG_CTRLER) | 2024-06-25 | 2024-06-25 | `main` | GPL-3.0 |

| [tiwzz/Controller_Customer](https://github.com/tiwzz/Controller_Customer) | 2024-01-07 | 2024-01-11 | `main` | 未识别许可证 |

| [AlrayQiu/Custom-controller](https://github.com/AlrayQiu/Custom-controller) | 2023-11-25 | 2023-11-25 | `main` | Unlicense |

| [AbabalaT/robomaster_custom_controller](https://github.com/AbabalaT/robomaster_custom_controller) | 2024-01-03 | 2024-01-03 | `main` | 未识别许可证 |

| [Alen-Zeng/StationLinearPath](https://github.com/Alen-Zeng/StationLinearPath) | 2023-08-31 | 2023-09-09 | `master` | 未识别许可证 |



## 已下载的资料包



下载目录：`research/downloads/`。保存原始压缩包，不执行其中的代码。`manifest.json`记录来源、字节数、SHA-256和部分源码列表；ZIP执行了完整CRC检查。RAR/EDA文件仅检查下载长度和摘要，未验证其内部工程可编译性。



| 文件 | 大小 | 来源 |

|---|---|---|

| [1938243_2026年山东科技大学SmartRobot战队工程机器人自定义控制器重力补偿开源报告.pdf](https://bbs.robomaster.com/article/1938243) | 4.43 MiB | [来源](https://bbs.robomaster.com/article/1938243) |

| [1882875_自定义控制器.rar](https://bbs.robomaster.com/article/1882875) | 19.43 MiB | [来源](https://bbs.robomaster.com/article/1882875) |

| [764351_24自定义控制器.zip](https://bbs.robomaster.com/article/764351) | 21.00 MiB | [来源](https://bbs.robomaster.com/article/764351) |

| [764351_25赛季自定义控制器.zip](https://bbs.robomaster.com/article/764351) | 8.96 MiB | [来源](https://bbs.robomaster.com/article/764351) |

| [714070_ProDoc_编码器_2025-04-12.epro](https://bbs.robomaster.com/article/714070) | 0.07 MiB | [来源](https://bbs.robomaster.com/article/714070) |

| [1883346_SharkEncoder.epro2](https://bbs.robomaster.com/article/1883346) | 0.49 MiB | [来源](https://bbs.robomaster.com/article/1883346) |

| [Runzelee__open_master_controller.zip](https://github.com/Runzelee/open_master_controller) | 2.72 MiB | [来源](https://github.com/Runzelee/open_master_controller) |

| [RoboWalker__Engineer2024_Custom_Contoller.zip](https://github.com/RoboWalker/Engineer2024_Custom_Contoller) | 14.85 MiB | [来源](https://github.com/RoboWalker/Engineer2024_Custom_Contoller) |

| [BUAA-Transistor-alg__RM2027-CustomTerminal-CommunicationBackend.zip](https://github.com/BUAA-Transistor-alg/RM2027-CustomTerminal-CommunicationBackend) | 0.89 MiB | [来源](https://github.com/BUAA-Transistor-alg/RM2027-CustomTerminal-CommunicationBackend) |

| [aybguhyb__RM2024_ORIGIN_EG_CTRLER.zip](https://github.com/aybguhyb/RM2024_ORIGIN_EG_CTRLER) | 4.79 MiB | [来源](https://github.com/aybguhyb/RM2024_ORIGIN_EG_CTRLER) |

| [JNU-SHARK__SHARK-Encoder.zip](https://github.com/JNU-SHARK/SHARK-Encoder) | 17.28 MiB | [来源](https://github.com/JNU-SHARK/SHARK-Encoder) |



源码ZIP是检索时快照。GitHub源码包不包含子模块内容，构建时需按原仓库要求补齐依赖。未下载的大型机械包、百度网盘内容在原帖保留入口，不宣称已检查。所有原始帖子JSON、仓库元数据、README和已获取源码树均保存在本目录，便于复核。



## 其他资料入口与覆盖范围



- [RoboMaster官网](https://www.robomaster.com/zh-CN)已核对，官网“论坛”指向[bbs.robomaster.com](https://bbs.robomaster.com/)。

- 官方论坛检索了“自定义控制器”“自定义终端”“自定义客户端”“重力补偿”，控制器文章结果读取了全部4页（362个宽匹配结果，不等于362个相关开源）。优先选取实际电控、硬件、协议实现，排除求助、规则问答、泛电控和无内容报告模板。

- 使用[华南虎 RM Search](https://search.scutbot.cn/search?query=自定义控制器)交叉检索论坛、专栏与PDF索引；结果可作为继续补充战队技术报告的入口。

- GitHub检索覆盖中英文仓库名/描述/README，例如 `robomaster custom controller`、`自定义控制器 in:name,description language:C`、`自定义控制器 robomaster in:readme`、`自定义终端 robomaster in:readme`。

- 同时尝试Bing、Google、百度、搜狗、DuckDuckGo、Brave；其中多处返回验证码、空页或明显不相关结果，因此没有用这些结果支撑结论。通过论坛向外追踪到了GitHub、立创、B站及百度网盘入口。**这是经过核验的一轮公开资料调研，不保证穷尽全网，也未遍历B站/CSDN所有内容。**

- 纯机械补充：[山东理工齐奇2026](https://bbs.robomaster.com/article/1991635)、[北京理工单双臂2026](https://bbs.robomaster.com/article/1942228)、[中国矿业大学2026](https://bbs.robomaster.com/article/1884197)、[中南大学FYT2024](https://bbs.robomaster.com/article/761301)。上述入口来自论坛检索，未作为独立电控源码计入。



## 全部入选资料总时间线



该表不分类型，按同一日期口径从新到旧；具体功能、复用边界见上方分表。



| 日期 | 时间依据 | 类型 | 项目 |

|---|---|---|---|



| 2026-12-04 | 仓库创建（非发布日） | 控制器 | [高擎 S2 七轴姿态采集](https://github.com/An-OrangeMan/Custom-Controller-V1.0) |

| 2026-11-30 | 仓库创建（非发布日） | 终端 | [MA 2027 客户端候选](https://github.com/YD07-xyt/MA_2027_Client) |

| 2026-11-26 | 仓库创建（非发布日） | 终端 | [2027 RMUL 3V3 终端与模拟器](https://github.com/Yang9008-max/27RM_Terminal) |

| 2026-11-25 | 仓库创建（非发布日） | 控制器 | [BNGU 2025 控制器代码](https://github.com/Lavania7/25_mech_arm_ctrler_0708) |

| 2026-11-23 | 仓库创建（非发布日） | 终端 | [南京大学 Windows 终端派生项目](https://github.com/xieyunyan-123/RM-Custom-Terminal) |

| 2026-11-20 | 仓库创建（非发布日） | 终端 | [中国石油大学北京 SPR 2027 客户端](https://github.com/SPR-Algorithm/SPR_Client_27) |

| 2026-11-20 | 仓库创建（非发布日） | 终端 | [Alliance 2027 终端与RMCS桥接](https://github.com/Alliance-Algorithm/Alliance-Terminal) |

| 2026-11-17 | 仓库创建（非发布日） | 终端 | [盐城师范 2027 自定义终端](https://github.com/devb00ker/yctu-ctcb-main) |

| 2026-11-17 | 仓库创建（非发布日） | 配套 | [OmniX VT02/12及VT03/13图传SDK](https://github.com/MiSAKASiRiN/vtlink) |

| 2026-10-30 | 仓库创建（非发布日） | 终端 | [LY27 重装与指挥手终端](https://github.com/starbeloved1/LY27_Client) |

| 2026-10-29 | 原帖发布 | 终端 | [北航 2027 自定义终端通信后端](https://bbs.robomaster.com/article/1972652) |

| 2026-10-27 | 仓库创建（非发布日） | 控制器 | [舵机—C板—PC—机器人参考实现](https://github.com/Richardxrz/custom_controller) |

| 2026-10-24 | 仓库创建（非发布日） | 控制器 | [StandardRobotPro 派生六轴控制器](https://github.com/hanna-cmd71/27custom_controller) |

| 2026-10-17 | 仓库创建（非发布日） | 配套 | [STM32F103 模拟图传串口桥](https://github.com/055KiLer/simulated-video-transmission) |

| 2026-10-12 | 原帖发布 | 配套 | [北京理工 追梦七轴重力补偿推导](https://bbs.robomaster.com/article/1970715) |

| 2026-09-22 | 仓库创建（非发布日） | 控制器 | [STM32H723 六舵机控制器](https://github.com/o0yangsun/UserController) |

| 2026-09-22 | 原帖发布 | 机械参考 | [沈阳理工 Ambition 环太平洋控制器](https://bbs.robomaster.com/article/1970331) |

| 2026-09-16 | 仓库创建（非发布日） | 终端 | [RoboBraver 2027 只读信息终端](https://github.com/zy-2006-08/RM_Terminal_27) |

| 2026-09-15 | 仓库创建（非发布日） | 控制器 | [SFU Ascension 六轴主动示教臂](https://github.com/JsonX1ng/ASN-Engineer-Custom-Controller) |

| 2026-09-04 | 仓库创建（非发布日） | 终端 | [PIP 2027 自定义终端](https://github.com/PIP-AlgorithmGroup/PIP-Client-2027) |

| 2026-08-26 | 原帖发布 | 终端 | [复旦大学 星云EGA 2026客户端与模拟器](https://bbs.robomaster.com/article/1943329) |

| 2026-08-11 | 原帖发布 | 控制器 | [山东科技大学 SmartRobot 重力补偿控制器](https://bbs.robomaster.com/article/1938243) |

| 2026-05-24 | 仓库创建（非发布日） | 控制器 | [天津工业大学 2026 Delta 控制器](https://github.com/gyj0415/RM2026_Delta_Controller) |

| 2026-04-26 | 原帖发布 | 配套 | [广西大学 ROBOTZ 静态重力参数辨识](https://bbs.robomaster.com/article/1883646) |

| 2026-04-26 | 原帖发布 | 配套 | [广西大学 ROBOTZ 机械臂运动学](https://bbs.robomaster.com/article/1883646) |

| 2026-04-25 | 仓库创建（非发布日） | 控制器 | [SkyWalker 2.1 六自由度控制器](https://github.com/wang-fuduo/SkyWalkerControler2.1) |

| 2026-04-10 | 原帖发布 | 配套 | [KTH7823 16位CAN磁编码器](https://bbs.robomaster.com/article/1883378) |

| 2026-04-08 | 原帖发布 | 配套 | [SHARK CAN绝对值编码器](https://bbs.robomaster.com/article/1883346) |

| 2026-04-05 | 原帖发布 | 控制器 | [贵州大学 printk 两种示教器方案](https://bbs.robomaster.com/article/1883304) |

| 2026-04-03 | 仓库创建（非发布日） | 控制器 | [RMUL2026 工程挑战赛编码器控制器](https://github.com/Froze23n/Engineer_Controller) |

| 2026-03-30 | 原帖发布 | 终端 | [江南大学 SHARK Tauri/Rust客户端](https://bbs.robomaster.com/article/1882895) |

| 2026-03-28 | 原帖发布 | 控制器 | [天津职业技术师范大学 RIEA 控制器](https://bbs.robomaster.com/article/1882875) |

| 2026-03-21 | 仓库创建（非发布日） | 控制器 | [太原理工大学 Nirvana 2026控制器](https://github.com/TUT-TeamNirvana/SkyWalkerControler) |

| 2026-03-06 | 仓库创建（非发布日） | 控制器 | [沈阳航空航天大学 TUP 双编码器方案](https://github.com/szc-32/TUP_2026_Engineer_User_Control) |

| 2026-02-11 | 仓库创建（非发布日） | 控制器 | [总线舵机随动臂控制器](https://github.com/LTGBLSN/RM2026_eng_follow_arm) |

| 2026-02-04 | 仓库创建（非发布日） | 终端 | [Python/Qt 自定义客户端](https://github.com/Ace-teng/RM_client) |

| 2026-01-02 | 仓库创建（非发布日） | 控制器 | [六路布瑞克编码器通信程序](https://github.com/joyful-jogo/joyful-jogo-Season-25_Engineering-Robot_Custom-Controller) |

| 2025-12-18 | 仓库创建（非发布日） | 控制器 | [PIONEER 2026 低成本六轴控制器](https://github.com/woquchonglang/2026_custom_ctrl) |

| 2025-11-29 | 原帖发布 | 配套 | [SHARK 2026 数据模拟服务器](https://bbs.robomaster.com/article/1296480) |

| 2025-11-28 | 原帖发布 | 配套 | [RMMock 第三方协议模拟器](https://bbs.robomaster.com/article/1296451) |

| 2025-10-18 | 原帖发布 | 控制器 | [吉林大学 TARS_Go 2024/2025控制器](https://bbs.robomaster.com/article/764351) |

| 2025-08-27 | 原帖发布 | 控制器 | [首都师范大学 PIE 一键操作控制器](https://bbs.robomaster.com/article/803886) |

| 2025-08-14 | 仓库创建（非发布日） | 配套 | [青岛大学 2026 纯上位机控制框架](https://github.com/Gcgc4514/Archit) |

| 2025-08-13 | 仓库创建（非发布日） | 控制器 | [天津工业大学框架 Delta 方案](https://github.com/KLnormal/Custom_control_26) |

| 2025-04-12 | 原帖发布 | 配套 | [哈工深 南工骁鹰串口编码器硬件](https://bbs.robomaster.com/article/714070) |

| 2025-02-13 | 原帖发布 | 控制器 | [厦门理工 PFA 2024 控制器](https://bbs.robomaster.com/article/437773) |

| 2025-01-17 | 仓库创建（非发布日） | 控制器 | [工程自定义控制器 STM32 工程](https://github.com/SuperLiaohy/CustomCtrl) |

| 2024-12-08 | 仓库创建（非发布日） | 控制器 | [仲恺农业工程学院 奇点 2025 控制器](https://github.com/lc6464/RM_Engineer_SelfDefined_Controller_2025) |

| 2024-09-27 | 原帖发布 | 机械参考 | [香港科技大学 ENTERPRIZE 2024工程](https://bbs.robomaster.com/article/48014) |

| 2024-09-23 | 原帖发布 | 机械参考 | [福建师范 Pikachu 2024控制器](https://bbs.robomaster.com/article/9612) |

| 2024-09-23 | 仓库创建（非发布日） | 配套 | [PIE 遥控/自定义控制器接收模块](https://github.com/EuwHusky/RM2024-PIE-Remote-Control) |

| 2024-08-22 | 仓库创建（非发布日） | 配套 | [中国科大 2024 工程机器人下位机](https://github.com/RoboWalker/Engineer_2024_Embedding) |

| 2024-08-22 | 仓库创建（非发布日） | 控制器 | [中国科大 RoboWalker 2024 控制器](https://github.com/RoboWalker/Engineer2024_Custom_Contoller) |

| 2024-06-25 | 原帖发布 | 控制器 | [华东理工 Origin 电位器控制器](https://bbs.robomaster.com/article/9669) |

| 2024-01-07 | 仓库创建（非发布日） | 控制器 | [Controller_Customer STM32 工程](https://github.com/tiwzz/Controller_Customer) |

| 2023-11-25 | 仓库创建（非发布日） | 控制器 | [Alliance 2023 机械臂控制器](https://github.com/AlrayQiu/Custom-controller) |

| 2023-10-29 | 原帖发布 | 控制器 | [南航 长空御风 2023 位姿控制器](https://bbs.robomaster.com/article/9514) |

| 2023-08-31 | 仓库创建（非发布日） | 配套 | [华南虎 2023 自动兑换解算](https://github.com/Alen-Zeng/StationLinearPath) |

