# C1B 0.1.1 固件源码

适用于采用 `MS32C001BF24U7TR` 的 C1B 主板。此版本基于已有产品行为重新实现，涵盖按键、霍尔、压力开关、真空泵状态机、计数、供电和 TM1652 显示。旧板的两个 8 KiB 快照见[固件使用说明](../../FIRMWARE.md)。

## 构建与测试

需要 Python 3.9 或更新版本和 Arm GNU Toolchain。要运行电脑端回归，另需本机 `gcc`。从仓库根目录执行：

```sh
python firmware/c1b/build.py --test
```

可用 `--profile wide4` 或 `--profile square6` 只构建指定屏型。Arm 工具链若不在 PATH，设置 `C1_ARM_GCC` 指向 `arm-none-eabi-gcc` 可执行文件。构建使用本目录中的源码和链接脚本，生成 HEX、BIN、ELF 和校验清单到 `firmware/c1b/output/`。发布验证使用 Arm GNU Toolchain 15.2.Rel1。

| 配置 | 接口 | 目标 |
| --- | --- | --- |
| `wide4` | CN7 四针主板，CN8 宽屏 | `C1B_v0_1_1_wide4.hex` |
| `square6` | CN1 六针主板，CN2 方屏 | `C1B_v0_1_1_square6.hex` |

目标主 Flash 为 16 KiB，BIN 装载地址为 `0x08000000`，HEX 已包含地址。烧录前核对主控完整型号、主板和显示接口。

## 源码入口与验证范围

- `main.c` 是主循环，`app.c` 处理产品状态和显示内容，`board.c` 负责 GPIO、时基、电压采样和显示时序。
- `drivers/pump_control.c` 实现达压停泵、开盖停泵、补抽和超时保护。`drivers/tm1652.c` 负责显示协议。
- 两个屏型均通过构建和 8 项电脑端回归。四针配置已在目标芯片写入、读回，并验证待机启动和主控端显示时序。
- 当前无电池、仅 Type-C 的台架条件下，升压启动可触发主控复位。屏幕持续点亮、实际抽气及整机回归待验证。
