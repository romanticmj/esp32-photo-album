# 三型号固件与安装

推荐在仓库根目录运行 `python3 install.py`，一步步选型号、USB、刷机和配网。只检查用 `python3 install.py --profile e6_4in --dry-run`。以下直接刷机示例以 PhotoPainter 为例，外接版替换 profile。

提供三个专用版本：`photopainter`（PhotoPainter 800×480）、`e6_4in`（ESP32-S3 N16R8 + 4 寸 E6 600×400）、`e6_13in3`（ESP32-S3 N16R8 + 双片选 13.3 寸 E6 1600×1200）。各版本驱动与预编译二进制位于 `variants/<profile>/`，请核对该目录接线说明。均要求 16 MB Flash 和 8 MB OPI PSRAM。

## 从安装包刷机

安装 Python 3.10 或更新版本，用 USB 数据线连接设备。在本目录运行：

```sh
python3 tools/flash.py --profile photopainter
# 多个串口时明确指定：
python3 tools/flash.py --profile photopainter --port /dev/your-port
# 导入仓库外的个人配置：
python3 tools/flash.py --profile photopainter --config /path/to/private/frame-config.json
```

首次执行会创建独立安装环境并安装 esptool。macOS 可双击 `install.command`，Windows 可运行 `install.bat`。无法识别串口时按住 BOOT 后复位进入下载模式，再运行安装。需要网络下载刷机工具。

**从之前的个人固件迁移**：新增 LittleFS 配置分区，先备份 TF 和个人配置，再用 `--factory --config ...` 执行一次迁移。`--factory` 会清空板载 Flash（含播放进度和配置），不会清空 TF。之后正常升级不带 `--factory`，会保留板载配置和播放进度。

没有外部配置时，首次开机自动显示热点名和随机密码。手机连接热点后打开 `http://192.168.4.1`；仅支持家中 2.4 GHz Wi-Fi。点击“保存并测试 Wi-Fi”可验证连接，再点击“完成并恢复相框”。本板没有触摸屏，键盘由手机网页提供。

## 照片

TF 卡使用 FAT32，照片固定读取根目录 `PIC`：

```text
PIC/
  001_宝宝_2025-01-01.jpg
  002_宝宝_2025-02-12.jpg
```

每张为真实 JPEG，尺寸与所选 profile 一致，4 寸/7.3 寸不超过 3 MiB，13.3 寸不超过 2 MiB；右侧留白区域 `x=557,y=16,width=233,height=448` 用于设备绘制。使用 Skill 生成符合这一布局的底图。当前目录上限 2000 张。上传不会覆盖原图，设备只处理 PIC 中的最终底图。

辅助日期清单可选 `photos.json`：`{"version":1,"photos":[{"file":"001_成长.jpg","date":"2025-01-01"}]}`。无日期文件可以顺序播放，但不会参与“过去的今天”匹配。通过网页上传或 NAS 下载的文件要求文件名含有效拍摄日期。

```sh
uv run tools/prepare_sd.py --input /path/to/jpg --output /path/to/new-card-folder
```

将生成的 `PIC` 和 `photos.json` 拷到 TF 根目录。源照片保留。

## 源码编译

安装 PlatformIO，再运行 `pio run -e photopainter -e e6_4in -e e6_13in3 -j 3`。运行 `python3 tools/package.py --output ../release/esp32-photo-album.zip` 生成通用安装包。个人设置只在刷机时导入；通用固件的源码和二进制无需重编译个人密码。

## 配置与功耗

自动翻页支持 1、3、6、12、24 小时；每天联网时间可设 00:00–23:00。24 小时模式在每日联网时间翻页，其余模式按上次成功翻页后的间隔计算，并在每日联网时翻页。短按 KEY 会重新计算下一次间隔。

天气和 WebDAV 每天共享一次 Wi-Fi 会话；手动退出配置时也会尝试同步，普通按键和小时温湿度唤醒不重复联网。联网失败使用 RTC 和现有照片，下次每日会话重试，天气过期不冒充今日天气。

温湿度使用 I2C SHTC3，读取结果做 CRC 校验并休眠传感器；每小时完整刷新当前画面，不改变已读照片计数。缺少传感器时显示未连接。E6 完整刷新比较耗电，推荐关闭传感器或使用常供电。电池百分比与低压检测由 AXP2101 提供。

每次热点配置均需先连接设备热点；网页不回显密码。配置密码留空保留原值，另有清除密码开关。屏幕显示的热点密码随机生成并保存，重新开机保持一致。热点开放期间仅接受热点网段请求，修改接口验证会话令牌。
