# DAPLink + MC_02 首次上板

已确认：STM32H723VGTx、DAPLink；当前固件仅验证板卡启动。

## 接线与工具

先按实物 MC_02 的 SWD 接口标注连接 DAPLink 的 SWDIO、SWCLK、GND；需要时接 NRST。参考电压/3.3 V 引脚的用途以你的 DAPLink 版本为准，避免把参考电压脚误当电源输出。这里未指定连接器针脚顺序，因为板卡版本和接口朝向还未核对。

首次只验证板卡，不连接电机负载。板卡按对应手册供电；下载器能被 USB 识别与目标板能被 SWD 识别是两件事。

## Keil 设置

1. 打开 [CtrBoard.uvprojx](../../firmware/mc02_single_motor/MDK-ARM/CtrBoard.uvprojx)。
2. `Options for Target → Debug → Use` 选择 **CMSIS-DAP Debugger**。工程已将上游 J-Link 选择改为此项；若 CubeMX 重生成后变化，重新核对。
3. 打开 `Settings`，选择实际 DAPLink，Port 选择 **SW**（SWD），首次可从约 1 MHz 或更低速率开始，具体以下拉选项为准。
4. 确认调试窗口显示目标 SW-DP/芯片信息。没有目标时先检查板卡供电、共地、SWD 接线、接口朝向和设备识别，不修改业务代码猜测原因。
5. `Utilities` 使用目标调试驱动；`Flash Download` 检查 STM32H72x/H73x 1 MB 对应算法、地址 `0x08000000`。项目原有其他下载器配置不代表 CMSIS-DAP 的 Flash 设置已验证。
6. Rebuild 后查看 `0 Error(s)`；通过后手动 Download，再进入 Debug、Run。
7. 在 `main.c` 的 `while (1)` 附近设断点，确认能到达。记录是否进入 `Error_Handler()` 或 HardFault。

不要直接运行 `research/official/` 下的上游原版固件：它会自动写模式、保存参数和使能电机。请使用 `firmware/mc02_single_motor/` 下的本地启动版本。

## 本阶段验收记录

| 项目 | 结果 |
|---|---|
| DAPLink 型号/固件 | 待现场记录 |
| MC_02 板卡版本 | 待现场记录 |
| Debug Settings 能显示目标 | 未实测 |
| 下载成功 | 未实测 |
| 能运行到主循环 | 未实测 |
| 复位后能再次进入主循环 | 未实测 |
| CAN/DM4310 反馈 | 本启动基线不包含此功能 |

首次完成后，将 Keil 下载日志和上述结果补充到主线记录。下一阶段才加入经典 CAN 收发与单电机只读探测。
