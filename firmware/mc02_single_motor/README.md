# MC_02 单电机工程起点

当前状态：**可用于开发的启动基线；不是已验证的电机采集固件。**

来源、阶段状态及待确认信息见[控制器主线进度](../../docs/controller/主线进度.md)。原始 `USAGE.md` 是上游例程说明，其中自动使能与控制流程不适用于本地修改后的启动版本。

## 工具与入口

| 工具 | 本机位置/版本 | 职责 |
|---|---|---|
| STM32CubeMX | `D:/Application/STM32CubeMX/STM32CubeMX.exe`，安装记录 6.14.1 | 打开 [CtrBoard.ioc](CtrBoard.ioc)，配置外设、生成代码 |
| Keil µVision 5 | `D:/Application/Keil V5/UV4/UV4.exe`，安装记录 5.32 | 打开 [CtrBoard.uvprojx](MDK-ARM/CtrBoard.uvprojx)，编译、下载、单步调试 |
| ARM Compiler | 本机实际编译使用 5.06 update 7 build 960 | 原工程声明 update 6；已保留原声明，本机解析到 update 7 |
| VS Code | `D:/Application/Microsoft VS Code/Microsoft VS Code/Code.exe` | 打开整个项目根目录，编辑业务代码，按 Ctrl+Shift+B 调用 Keil |

Keil 5 是 IDE 版本，ARM Compiler 5/6 是编译器版本，两者分别记录。首期沿用本机已经能构建此例程的 ARM Compiler 5。

命令行编译（在项目根目录）：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\build-keil.ps1
```

编译日志写到 `docs/verification/mc02-build-*.log`。脚本只编译，不下载。

## CubeMX 与手写代码边界

1. 先保留当前已能编译的文件副本，再用 CubeMX 打开已有 `.ioc`，不要从空白芯片工程重建板级配置。
2. 目标 Toolchain/IDE 保持 MDK-ARM V5；保留用户代码选项开启。
3. `Core/` 内手写入口放在 `USER CODE BEGIN/END` 区域，业务模块放 `User/`。新增文件也要加入 Keil Group。
4. 初次打开若提示固件包升级/迁移，先记录原 `.ioc` 版本和升级差异；新 CubeMX 打开成功不等于重新生成代码无差异。
5. 每次生成后检查 `.ioc`、时钟、FDCAN、GPIO、工程文件和 `User/` 引用，再重新编译。

上游 `.ioc` 记录 CubeMX 6.11.1、STM32Cube FW_H7 V1.11.2。本轮没有操作 CubeMX 重新生成，因此尚未验证本机 CubeMX 6.14.1 对该旧工程的迁移结果。

## 本地启动行为

- 保留官方时钟与 GPIO/FDCAN/TIM/UART 外设初始化。
- PC14 保持 `GPIO_PIN_RESET`；仅表示源码设置，不保证对外接独立电源的电机实现断电。
- 不启动 CAN，不开启 TIM3 周期任务，不发送电机使能、模式写入、参数保存或控制指令。
- 没有采集环路、故障状态机、串口控制协议和六轴业务。它们按主线里程碑逐步加入。

相对上游，本轮业务修改仅在 `Core/Src/main.c` 的用户区；Keil 调试器选择另按 DAPLink 调整。驱动函数仍保留供下一阶段审查，不能因函数存在就视作已验证。

## 首次上板验收顺序

1. 确认 MC_02 实物与例程芯片/板卡接口匹配，确认调试器和供电；先不连接电机负载。
2. 按 [DAPLink 首次上板步骤](../../docs/controller/DAPLink首次上板.md)，先验证连接芯片、下载和运行到 `while (1)`。
3. 记录板卡版本、调试器、下载日志和启动是否正常；此时只完成板卡启动验收。
4. 再根据对应 DM4310 手册建立经典 CAN 只读反馈版本，接单电机并检查真实收发。
5. 单电机有效反馈、失联检测和电机参数记录完成后才扩展六轴。

当前没有进行下载或驱动电机。完整接线表在实物版本确认后补充，不用例程引脚替代连接器定义。
