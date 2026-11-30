---
name: esp32-photo-album-install
description: >
  引导用户安装、刷写或升级 ESP32 照片相框固件，支持 PhotoPainter 7.3 寸 E6、ESP32-S3 N16R8 外接 E6 4 寸和 13.3 寸。
  用户说“一键安装相框”“刷入 E6 固件”“安装 ESP32 相册”“更新相框程序”“配置 TF 和 Wi-Fi”时使用。
  识别硬件、选择对应固件、检查 USB 和安装环境、引导热点配网、照片目录与私有配置导入。
---

# ESP32 Photo Album 安装引导

目标是完成实际可使用的安装，先确认硬件，使用仓库现有安装器。仓库：https://github.com/romanticmj/esp32-photo-album 。

## 1. 确认型号与已有授权

集中询问屏幕与开发板，不能只问分辨率或按 USB 设备推断屏幕。支持选择：

| 固件 profile | 硬件 | 照片尺寸 |
| --- | --- | --- |
| photopainter | Waveshare PhotoPainter 7.3 寸 E6，16MB/8MB OPI | 800×480 |
| e6_4in | ESP32-S3-DevKitC-1 N16R8 + Waveshare 4 寸 E6 SPI 模块 | 600×400 |
| e6_13in3 | ESP32-S3-DevKitC-1 N16R8 + Waveshare 13.3 寸 E6 双片选 SPI 模块 | 1600×1200 |

用户已明确型号时直接沿用。没有硬件信息时先下载项目、检查 Python 和 USB，不进行依赖屏幕型号的刷机。普通 ESP32、黑白屏、七色 ACeP 或裸屏不适用。

外接版读取 `firmware/variants/<profile>/README.md` 核对实际接线，尤其 13.3 寸 CS_M/CS_S。所有新驱动尚待实机验收，不把“已编译”说成“已实机验证”。

## 2. 准备项目与检查

如果用户已有 checkout，先 `git status`，保留本地修改；不要清理私人配置或重置用户仓库。否则将公开仓库克隆到新的目录；不修改全局公司 Git 或 SSH 配置。

依赖 Python 3.10+。安装器会创建独立 esptool 环境。先运行：

```sh
python3 install.py --profile <profile> --dry-run
```

该检查不会刷写或擦除设备。随后显示具体固件型号、端口和普通升级/首次迁移区别。用户已明确要求在已确认型号上刷机时，执行授权范围内的安装。需要用户操作 BOOT/RESET 或浏览器登录时说明具体操作。

## 3. 安装

在项目根目录执行：

```sh
python3 install.py --profile <profile>
```

向导交互在有用户操作的终端运行；助手运行时按已确认选择使用明确参数：

```sh
python3 install.py --profile <profile> --port <port> --yes
```

`--yes` 只在用户已经确认型号与刷机后使用，不以此代替缺失的硬件信息。`--factory` 会删除板载配置和播放进度，保留 TF；只在用户已授权首次迁移或恢复出厂时使用。正常升级保留配置。

个人配置只通过仓库外的 JSON 导入：`--config /path/to/private/frame-config.json`。不要在聊天中要求密码，不把私人 JSON、令牌或含密钥的固件提交到 GitHub。

## 4. 配网与 TF

引导用户用手机连接屏幕上的 PhotoAlbum 热点及随机密码，访问 http://192.168.4.1，填写 2.4 GHz Wi-Fi，测试后完成。屏幕没有触摸键盘。

照片固定 TF `/PIC`，FAT32；上限 2000 张，4 寸/7.3 寸 JPEG 最大 3MiB，13.3 寸最大 2MiB。指导 photo Skill 使用正确尺寸并保留侧栏、真实拍摄日期和数字序号。短按 KEY 下一张，长按3秒配网。

外接版无 AXP2101，不能提供电池百分比；PCF85063 RTC、SHTC3 为选配。打开小时温湿度会增加耗电。公开样例日期未公开，不拿它验证周年匹配。

## 5. 交付

报告所选型号、安装结果、是否导入私人配置、下一步配网或 TF 操作。分别说明 dry-run、编译、真实刷机和实际屏幕测试的完成情况，不能声称没有执行的硬件操作成功。失败时保留日志并给出具体恢复命令，避免盲目重复擦除。
