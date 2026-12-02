# PhotoPainter 7.3 寸 E6 固件

支持 Waveshare ESP32-S3 PhotoPainter 800×480 E6，16 MB Flash / 8 MB OPI PSRAM，保留原厂接线和 AXP2101 / PCF85063。

```sh
# 仓库根目录
python3 install.py --profile photopainter
# firmware 目录
pio run -e photopainter -j 3
python3 tools/flash.py --profile photopainter
```

板上已有屏幕、TF 卡接口、RTC 和电源管理，无需使用外接版 GPIO 14/15 接线。照片为 800×480 JPEG，上限 3 MiB，TF `PIC`；设备侧栏区域为 x557,y16,w233,h448。

本目录的 `bin/` 包含通用、不含个人密钥的本型号固件；`display.inc` 是本型号刷新序列。2026-12-03 已在 Rev2.1 实机验证刷写、配网画面、USB 配置持久化、TF/NAS 照片同步、显示刷新、KEY1 深度休眠唤醒及人物交错换图。每日定时唤醒、热点错误密码恢复及电池功耗仍需实机验收。`bin/flash-all.bin` 是直接刷到 `0x0` 的 DIO 合并镜像；常规保留 NVS 的升级使用安装器。
