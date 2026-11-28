# 006 v0.6.1 · C1 旧板测试工程

**旧板专项测试版。** 该工程用于 `ACKF-Z1-main-V1.0` 主板与 TM1652 显示小板的排查，测试数码管、霍尔开合和压力开关驱动下的泵启停。测试程序上电即运行，显示固定的 `88` 与状态灯，没有完整实现产品版的长按开关机、计数页面、低电提示等功能。

两份旧产品固件见[固件使用说明](../../FIRMWARE.md)。它们各自带有日期和校验值，对应的原始源码工程目前未收录。

## 006 对应固件

[C1_DISPLAY_REFERENCE_006_v0.6.1.hex](images/C1_DISPLAY_REFERENCE_006_v0.6.1.hex) · [C1_DISPLAY_REFERENCE_006_v0.6.1.bin](images/C1_DISPLAY_REFERENCE_006_v0.6.1.bin)

本工程目标为 `MS32C001x2` 构建配置。BIN 装载地址为 `0x08000000`，HEX 含地址。上电验证时先断开泵和阀并移开磁铁，再观察显示、霍尔和泵控制电平。主板和接口见[旧版主板与固件指南](../../docs/legacy-c1-guide.md)。

## 构建与回归

需要 Python 3.9+、Arm GNU Toolchain 和芯片头文件。本次验证使用 Arm GNU Toolchain 15.2.Rel1、`MS.MS32C0xx_DFP` 1.0.2 的 `Device/Include` 与 MS32C001 Firmware 1.1.2 的 `Drivers/CMSIS/Include`。两个参数分别指向包含 `ms32c001x2.h` 和 `core_cm0plus.h` 的目录。若工具链未加入 PATH，设置 `C1_ARM_GCC` 为编译器完整路径。

在本目录执行：

```sh
python build.py --device-include "path/to/Device/Include" --cmsis-include "path/to/Drivers/CMSIS/Include" --test
```

如果只想在电脑上跑回归，用 `python build.py --host-only`。两种回归入口需要本机 `gcc`。构建输出在 `output/`，发布镜像的 SHA-256 在[校验清单](../../SHA256SUMS.txt)。电脑端检查覆盖显示帧、寄存器初始化、显示与泵控制流程、泵启停和超时边界。旧版整机实测应记录实际使用的产品固件日期。
