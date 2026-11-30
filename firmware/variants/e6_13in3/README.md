# E6 13.3 寸 固件

照片与侧栏坐标使用横向 **1600×1200**；屏幕原生为 1200×1600，驱动负责 90° 旋转映射。13.3 寸使用 CS_M/CS_S 分别写原生左、右各 600×1600 区域，数据始终在同一片选事务内写入。

```sh
# 在仓库根目录，由向导逐步安装
python3 install.py --profile e6_13in3
# 在 firmware 目录直接构建
pio run -e e6_13in3 -j 3
# 已下载的 bin 可直接刷写
python3 tools/flash.py --profile e6_13in3
```

此目录的 `bin/` 包含该屏幕专用的 `bootloader.bin`、`partitions.bin`、`firmware.bin` 和 SHA-256 校验清单。公共业务源码在 `firmware/src`，本屏驱动在 `display.inc`，尺寸与元数据在 `profile.json`。

照片固定放 TF 的 `PIC`，真实 JPEG，尺寸 1600×1200，文件上限 2 MiB。首次配网、天气、农历、WebDAV、小时温湿度与周年优先规则共用主程序。

## 公共接线（仅外接 E6 模块）

开发板必须为 **ESP32-S3-DevKitC-1 / ESP32-S3-WROOM-1 N16R8，16 MB Flash + 8 MB OPI PSRAM**。接带驱动板的 Waveshare E6 模块，不直接连接裸屏。

| 模块信号 | ESP32-S3 GPIO |
| --- | --- |
| SCK / CLK | 10 |
| MOSI / DIN | 11 |
| CS（13.3 寸为 CS_M） | 9 |
| DC | 8 |
| RST | 12 |
| BUSY | 13 |
| PWR / 电源使能（模块有该信号时） | 14 |
| CS_S（仅 13.3 寸） | 15 |
| KEY 下一张按钮 | 4，按钮另一端接 GND |
| TF CLK / CMD / D0（1-bit SDMMC） | 39 / 41 / 40 |
| 可选 I2C SDA / SCL | 47 / 48 |

屏幕模块按其说明接 VCC 与 GND，ESP32 逻辑电平为 3.3 V。TF 卡座用 3.3 V 供电，CMD/D0 加 10k 上拉；不要连接 5 V 逻辑。推荐稳定 USB 供电。GPIO 14 是模块 PWR 信号，不能用 GPIO 直接给大屏供电；没有 PWR 引脚的模块使用其正规的电源输入。

可选 RTC 为 PCF85063（I2C 0x51），温湿度为 SHTC3（0x70）。未接 RTC 时，深睡期间依靠 ESP32 RTC 计时，彻底断电后需要联网对时；未接传感器时不开启温湿度。外接版本没有 AXP2101 电池计，电量未知时不显示虚构低电量提示。

## 验证状态

驱动命令、原生方向及传输分区依据 Waveshare 官方示例实现，已做编译与主机映射检查。**本项目尚未对该外接屏完成实机刷新、供电和休眠功耗验收。** 不同版本的 HAT 或转接板可能需要修改接线；同分辨率的黑白屏、七色 ACeP 屏不能使用本固件。
