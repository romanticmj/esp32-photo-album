# ESP32 Photo Album

**把照片里的小日子，留在墨水屏上。**

一套从照片制作到相框播放的开放方案：用 AI Skill 看图、写文案、保留拍摄日期并适配构图；用 ESP32-S3 驱动 E6 墨水屏，显示照片、日历、今日与明日天气。通过手机配置 Wi-Fi 和 NAS，相框每天自动补充照片，日常不用拔 TF 卡。

![800×480 相框合成示意：照片、文案、日期与天气侧栏](docs/assets/hero.png)

> 上图是软件合成示意，并非墨水屏实拍。侧栏日期与天气为固定演示数据；公开素材缺少可核验拍摄日期，因此照片文案区标注“拍摄日期未公开”。真实家庭照片保留实际拍摄日期。图片来源和许可见 [图片说明](docs/IMAGE_CREDITS.md)。

[快速开始](#快速开始) · [多分辨率样例](#多分辨率样例) · [手机配置](#手机配置) · [照片规则](#照片规则) · [私有配置](#私有配置) · [编译与测试](#编译与测试) · [常见问题](#常见问题)

## 功能

| 部分 | 能做什么 |
| --- | --- |
| 照片 Skill | 按用户条件筛选，看图写童趣文案，主体完整裁剪，保留真实拍摄日期 |
| 自适应构图 | 横图：大照片 + 下方文案；竖图：左侧正立竖排文案 + 中间通高照片 |
| 显示选项 | 首次选尺寸、彩色/黑白及是否留侧栏，默认 E6 800×480 彩色 |
| 照片播放 | 优先交替不同人物，一轮内不重复；在轮到的人物中优先显示“过去的今天”，其余按拍摄日期 |
| 信息侧栏 | 公历、星期、农历与节气、今日和明日天气、补图提醒、低电量提醒 |
| 手机设置 | 首次热点配网，网页上传照片，配置翻页频率与各项开关 |
| NAS 更新 | 每日 WebDAV 增量下载大序号照片，满卡滚动删除小序号缓存 |
| 可选温湿度 | SHTC3 每小时采样并刷新当前画面；增加耗电，默认关闭 |
| 私人设置导入 | 一个仓库外的 JSON 保存全部个人配置，刷机时通过 USB 导入 |

## 支持的设备

固件提供三套独立目录、屏幕驱动和预编译二进制。共同要求 16 MB Flash、8 MB OPI PSRAM；请同时核对开发板和屏幕模块，不能只按尺寸刷机。

| 屏幕与照片尺寸 | 所需硬件 | 专用固件目录 |
| --- | --- | --- |
| E6 4 寸，600×400 | ESP32-S3-DevKitC-1 N16R8 + Waveshare 4 寸 E6 SPI 模块 | [e6_4in](firmware/variants/e6_4in/README.md) |
| E6 7.3 寸，800×480 | Waveshare ESP32-S3 PhotoPainter | [photopainter](firmware/variants/photopainter/README.md) |
| E6 13.3 寸，1600×1200 | ESP32-S3-DevKitC-1 N16R8 + Waveshare 13.3 寸 E6 双片选 SPI 模块 | [e6_13in3](firmware/variants/e6_13in3/README.md) |

每个目录的 `bin/` 提供该型号的 bootloader、分区表、固件与 SHA-256。4 寸/13.3 寸驱动负责原生竖向屏幕的 90° 旋转，13.3 寸分别写入双控制器区域；7.3 寸保留 PhotoPainter 电源管理和安装方向。

**三套驱动已实现并通过编译、坐标映射与布局检查，尚待对应目标实机验收。** 外接版使用 USB 稳定供电，不具备 PhotoPainter 的 AXP2101 电池计；RTC、温湿度传感器为选配。接线和功能差异见各目录说明。

黑白是照片处理选项，物理驱动仍为 E6 六色，不支持同尺寸黑白屏、七色 ACeP 或其他控制器。设备没有触摸键盘，首次配网用手机网页输入。

## 一键安装与安装 Skill

已下载仓库时，在根目录执行：

```sh
python3 install.py
```

向导按步骤引导：**选择屏幕与开发板 → 确认接线 → 检查 USB 和 16MB Flash → 校验并刷写对应固件 → 配网与 PIC 照片说明 → 安装两个 Skill**。刷机工具在独立环境中安装，不改动全局公司 Git 配置。

还没有仓库时，macOS/Linux 可以运行这一行，下载引导程序后开始向导（需要 Python 3.10+）：

```sh
curl -fsSL https://raw.githubusercontent.com/romanticmj/esp32-photo-album/main/install.py -o esp32-photo-album-install.py && python3 esp32-photo-album-install.py
```

Windows 使用浏览器下载仓库 ZIP，解压后运行 `py -3 install.py`。安装器会取得公共源码与三套固件，不要求 GitHub 登录。

```sh
# 指定型号，仍按步骤交互
python3 install.py --profile e6_4in
python3 install.py --profile photopainter
python3 install.py --profile e6_13in3
# 只检查计划，不接触 USB 或刷写
python3 install.py --profile e6_13in3 --dry-run
# 只安装 Skill 到默认 ~/.agents/skills
python3 install.py --skills-only
# 其他助手可指定 Skill 目录
python3 install.py --skills-only --skills-dir /path/to/skills
```

两个 Skill 分别为 [baby-photo-frame](skills/baby-photo-frame/SKILL.md)（生成底图）和 [esp32-photo-album-install](skills/esp32-photo-album-install/SKILL.md)（引导安装与升级）。可对助手说：“用安装 Skill 帮我安装 E6 4 寸相框，我的开发板是 ESP32-S3 N16R8。”已有 Skill 默认保留，显式 `--replace-skills` 才会备份旧版本并替换。

三种尺寸使用各自固件侧栏绘制的合成示意（固定演示日期/天气，非实机照片）：

| 4 寸 600×400 | 7.3 寸 800×480 | 13.3 寸 1600×1200 |
| --- | --- | --- |
| ![4 寸侧栏](docs/assets/device-preview-e6_4in.png) | ![7.3 寸侧栏](docs/assets/device-preview-photopainter.png) | ![13.3 寸侧栏](docs/assets/device-preview-e6_13in3.png) |

## 多分辨率样例

三张公开照片分别展示横图、俯拍和竖图构图。下方用高清 JPG 展示排版，链接同时提供对应的 E6 六色模拟图；模拟图中的网点用于墨水屏色彩近似。所有图片均存放在仓库内，GitHub 使用相对链接即可展示，无需第三方图床。

### 600×400 · E6 4 寸

![600×400 墨镜与泳圈样例](docs/assets/examples/600x400/color/sunglasses.jpg)

[高清 JPG](docs/assets/examples/600x400/color/sunglasses.jpg) · [E6 六色模拟](docs/assets/examples/600x400/color/sunglasses.png) · [黑白版本](docs/assets/examples/600x400/mono/sunglasses.jpg)

### 800×480 · E6 7.3 寸（默认）

![800×480 小熊竖图样例：左文案、中间通高照片、右侧预留](docs/assets/examples/800x480/color/bear-suit.jpg)

[高清 JPG](docs/assets/examples/800x480/color/bear-suit.jpg) · [E6 六色模拟](docs/assets/examples/800x480/color/bear-suit.png) · [黑白版本](docs/assets/examples/800x480/mono/bear-suit.jpg)

### 1600×1200 · E6 13.3 寸

![1600×1200 书本与玩具样例](docs/assets/examples/1600x1200/color/playtime.jpg)

[高清 JPG](docs/assets/examples/1600x1200/color/playtime.jpg) · [E6 六色模拟](docs/assets/examples/1600x1200/color/playtime.png) · [黑白版本](docs/assets/examples/1600x1200/mono/playtime.jpg)

### 彩色与黑白

| 彩色高清底图 | 黑白抖动底图 |
| --- | --- |
| ![800×480 彩色](docs/assets/examples/800x480/color/sunglasses.jpg) | ![800×480 黑白](docs/assets/examples/800x480/mono/sunglasses.jpg) |

**照片铺满分配给它的区域。** 右侧纯白栏专门留给设备叠加日历与天气；竖图的文案移到左侧，照片从顶部连续铺到底部。照片区域采用等比 cover 裁剪，不拉伸，也不使用虚化背景或补边。

<details>
<summary>全部样例：3 张照片 × 3 个分辨率 × 2 种色彩模式</summary>

| 照片 | 600×400 | 800×480 | 1600×1200 |
| --- | --- | --- | --- |
| 墨镜与泳圈 | [彩色](docs/assets/examples/600x400/color/sunglasses.jpg) / [黑白](docs/assets/examples/600x400/mono/sunglasses.jpg) | [彩色](docs/assets/examples/800x480/color/sunglasses.jpg) / [黑白](docs/assets/examples/800x480/mono/sunglasses.jpg) | [彩色](docs/assets/examples/1600x1200/color/sunglasses.jpg) / [黑白](docs/assets/examples/1600x1200/mono/sunglasses.jpg) |
| 书本与玩具 | [彩色](docs/assets/examples/600x400/color/playtime.jpg) / [黑白](docs/assets/examples/600x400/mono/playtime.jpg) | [彩色](docs/assets/examples/800x480/color/playtime.jpg) / [黑白](docs/assets/examples/800x480/mono/playtime.jpg) | [彩色](docs/assets/examples/1600x1200/color/playtime.jpg) / [黑白](docs/assets/examples/1600x1200/mono/playtime.jpg) |
| 小熊连体衣 | [彩色](docs/assets/examples/600x400/color/bear-suit.jpg) / [黑白](docs/assets/examples/600x400/mono/bear-suit.jpg) | [彩色](docs/assets/examples/800x480/color/bear-suit.jpg) / [黑白](docs/assets/examples/800x480/mono/bear-suit.jpg) | [彩色](docs/assets/examples/1600x1200/color/bear-suit.jpg) / [黑白](docs/assets/examples/1600x1200/mono/bear-suit.jpg) |

同名 PNG 为对应的 E6 模拟或黑白预览。构图、主体框和裁剪区域见 [生成清单](docs/assets/examples.json)，来源见 [素材清单](docs/assets/sources.json)。

</details>

## 快速开始

### 1. 准备硬件

- 上表对应开发板与 E6 屏幕；外接 4 寸/13.3 寸先阅读目录接线说明。
- USB 数据线和电源；电池为可选项。
- FAT32 格式 TF 卡，根目录建立 `PIC`。32 GB 通常足够存放大量处理后的照片；本版本目录上限 2000 张，容量与轮播周期还取决于文件大小和刷新频率。
- 家中 2.4 GHz Wi-Fi；使用 WebDAV 时，ESP32 必须能访问 NAS。

### 2. 安装 Skill

将 `skills/baby-photo-frame` 整个目录复制到助手支持的 Skill 目录。对于使用 `~/.agents/skills` 的环境：

```sh
mkdir -p ~/.agents/skills
cp -R skills/baby-photo-frame ~/.agents/skills/
```

Skill 附带 OFL 中文字体，支持 macOS、Windows 和 Linux。运行渲染脚本需要 Python 3.10+ 与 [uv](https://docs.astral.sh/uv/)，脚本声明的依赖会由 uv 安装。

给助手的请求示例：

> 处理这个文件夹里的照片，用 E6 800×480 彩色，右侧留白。筛选清晰的单人照片，保留真实拍摄日期，给每张配一句贴合画面的童趣文案，并按序号递增命名。

助手先让用户选择设备与显示参数，然后查看和筛选照片，再逐张处理及检查。真实拍摄日期优先读取 EXIF，缺失时使用可信源文件名或用户提供的信息；不能使用文件修改时间替代。

### 3. 刷入固件

从本项目生成的安装 ZIP 解压后进入 `firmware`，或先按后面的步骤从源码编译并打包。安装 Python，再用 USB 连接设备：

```sh
cd firmware
python3 tools/flash.py --profile photopainter
# 外接屏将 profile 换成 e6_4in 或 e6_13in3；连接多个串口时：
python3 tools/flash.py --profile photopainter --port /dev/your-port
```

macOS 可双击 `install.command`；Windows 可运行 `install.bat`。工具会创建独立安装环境并下载 esptool，校验固件 SHA-256 后刷写。

使用图形刷机工具时，选择对应型号 `firmware/variants/<profile>/bin/flash-all.bin`，地址填 `0x0`，参数为 **DIO / 80 MHz / 16 MB**。合并文件保留原始 DIO 引导头；不要改成 QIO。合并文件覆盖 NVS，常规保留播放记录的升级应使用安装器的三个独立镜像。

PhotoPainter Rev2.1 进入下载模式：长按 PWR 5 秒关机，按住 BOOT，再短按 PWR 上电，最后松开 BOOT。正常开机时不用按 BOOT。短按 KEY1 唤醒并换图，长按约 3 秒打开配置模式；PWR 控制电源与休眠。

USB 私人配置导入在正常开机最初 15 秒监听，macOS 导入工具不会切换串口控制线。设备已休眠时，正常开机后执行 `--provision-only --config /path/to/private/frame-config.json`。


从旧个人版迁移时新增了配置分区，先备份配置与 TF，再执行一次 `--factory`；它会清空板载 Flash 的播放进度与设置，不会清空 TF。正常后续升级不加该参数。[详细安装说明](firmware/README.md)

### 4. 配网并放入照片

首次开机，手机连接屏幕上的 `PhotoAlbum-xxxxxx` 热点，输入屏幕给出的随机密码，打开：

```text
http://192.168.4.1
```

填写家中 Wi-Fi 后点击“保存并测试 Wi-Fi”，成功后点击“完成并恢复相框”。将生成的所选型号尺寸 JPG 放到 TF 的 `PIC`，也可通过该网页上传或配置 NAS 自动加载。

## 手机配置

<img src="docs/assets/config-mobile.png" alt="手机配置页预览" width="320">

| 设置 | 行为 |
| --- | --- |
| Wi-Fi | 名称、密码；仅支持 2.4 GHz |
| 自动换图 | 1 / 3 / 6 / 12 / 24 小时，默认每天一次 |
| 每日联网时间 | 00:00–23:00，默认 01:00 |
| 天气位置 | 城市标签、经纬度、天气时区和设备时区 |
| 农历、天气 | 可分别开启或关闭；今日天气下方显示明日天气 |
| 室内温湿度 | 默认关闭；开启后 SHTC3 每小时采样并完整刷新当前画面 |
| 照片、电量提醒 | 本轮剩余张数阈值、低电量百分比阈值 |
| WebDAV | 协议、地址、端口、目录路径、账号、密码、缓存保留空间 |
| 照片上传 | 上传与当前固件尺寸一致的 JPG 到 `PIC` |

配置保存到设备 LittleFS `/frame-config.json`，断电后保留。网页不回显已存密码，密码输入留空保留原值，另有明确的清除密码开关。

热点仅在配置期间开放，5 分钟无操作自动关闭。重新打开时长按 KEY 3 秒即可。温湿度开启意味着每小时唤醒和完整 E6 刷新，会增加耗电；推荐电池使用时保持关闭。

## 照片规则

```text
TF 卡根目录/
├── PIC/
│   ├── 001_宝宝_2025-01-01.jpg
│   ├── 002_宝宝_2025-02-12.jpg
│   └── 003_宝宝_2025-03-08.jpg
└── photos.json                   # 可选，补充拍摄日期
```

- 每张为真实 JPEG，尺寸与所选型号一致；4 寸/7.3 寸不超过 3 MiB，13.3 寸不超过 2 MiB；仅把扩展名改为 `.jpg` 无效。
- 7.3 寸底图右栏预留区为 `x=557, y=16, width=233, height=448`；其他型号见 `profile.json`；照片、文案和拍摄日期预先生成，当天信息由设备叠加。
- 默认成品命名为 `<补零序号>_<输入文件夹名称>_<YYYY-MM-DD>.jpg`。统一补零，让按文件名排序与数字顺序一致。
- 设备从文件名末尾提取拍摄日期，按月份与日期优先匹配“过去的今天”。没有匹配时继续按数字顺序播放。
- 一轮内读过的照片不会再次显示，直到全部选择过才进入下一轮。显示失败不会消耗照片的已读状态。
- TF 直放照片可用 `photos.json` 补充日期；完全无日期的文件只参与顺序播放。网页与 NAS 导入要求文件名带有效日期。
- 单目录上限为 2000 张。不要将预览 PNG、重复 BMP 和最终 JPG 混在播放目录。

准备 TF 目录的辅助命令：

```sh
uv run firmware/tools/prepare_sd.py \
  --profile photopainter \
  --input /path/to/processed-jpg \
  --output /path/to/new-card-folder
```

将生成的 `PIC` 和 `photos.json` 拷到 TF 根目录。源照片保留。

## NAS 与 WebDAV

配置页分别填写协议、主机、端口和目录，设备将其保存为完整 `webdav_url`。例如：

```text
协议：http
地址：nas.local
端口：5005
路径：/albums/family/
```

每天联网时列目录，按数字序号下载比本地更大的照片。下载内容先在 PSRAM 中验证，校验通过才回收旧缓存；空间不足时滚动删除最小序号的本地照片，NAS 原文件不删除。

同目录追加照片时保持序号递增。切换 WebDAV 目录可换一整组相册，固件在首张新照片校验通过后再退出旧缓存。同一目录中替换同序号文件不会触发增量更新，建议新编号或切换目录。

人物从 `001_人物_YYYY-MM-DD.jpg` 文件名识别，使用上一张照片的人物决定下次优先选择另一人；某个人物的本轮照片先播完后，继续播放其他人物的剩余照片。无需重命名已有照片，NAS 界面的排序不会改变本地播放规则。

天气按配置的经纬度从 Open-Meteo 公共 HTTP 接口获取今日和明日预报。HTTP 请求不包含 NAS 或 Wi-Fi 认证信息。

PhotoPainter Rev2.1 休眠期间保留部分辅助供电以保证唤醒恢复；待机电流仍需实测。

普通按键切图和每小时传感器更新不轮询 NAS。每天一次请求通常不会让 NAS 因相框持续活动，但 NAS 是否能休眠取决于它的其他服务。HTTPS 会校验证书，当前根证书集支持 ISRG 根；自签名证书需要额外适配。

## 工作方式

```mermaid
flowchart TD
    A[唤醒或开机] --> B{需要配置?}
    B -->|首次或长按 KEY| C[启动热点与手机配置页]
    C --> D[保存设备 JSON 配置]
    B -->|已配置| E{每日联网任务?}
    D --> E
    E -->|是| F[Wi-Fi 对时 / 天气 / WebDAV]
    E -->|否| G{换图任务?}
    F --> G
    G -->|是| H[优先过去的今天 / 顺序选未读照片]
    G -->|否且温湿度到期| I[读取传感器 / 保留当前照片]
    H --> J[合成侧栏 / 完整刷新 / 保存播放进度]
    I --> J
    J --> K[深度休眠至下一次任务或按键]
```

24 小时模式在每天设定联网时间换图；更短模式按上次成功换图后的间隔运行，并在每日联网时换图。短按 KEY 也会更新下一次间隔起点。

日期与天气缓存和照片播放进度分开保存。同一天普通按钮仅切换图片；温湿度按小时更新当前照片，不占用下一张。E6 使用完整帧刷新，没有预设局部刷新能力。

## 私有配置

所有私人 Wi-Fi、NAS 账号、密码和其他运行参数放在**仓库之外的一个 JSON**。复制空模板后填写：

```sh
mkdir -p ~/photo-album-private
cp firmware/examples/config.example.json ~/photo-album-private/frame-config.json
```

刷机时导入，无需把密码编译进公开固件：

```sh
cd firmware
python3 tools/flash.py --config ~/photo-album-private/frame-config.json
# 已刷固件，只导入设置：重启设备后立即执行
python3 tools/flash.py --provision-only --config ~/photo-album-private/frame-config.json
```

也可首次启动前将 JSON 放在 TF 根目录 `/frame-config.json`；设备内部已有有效配置时优先使用内部文件。后续手机配置写入同一内部文件，正常升级保留设置。

公开源码、通用二进制与安装 ZIP 不带任何个人凭据。不要在仓库内填写真实示例密码，也不要提交私人照片。配置在设备上明文保存，请按私人资料保管。[完整字段说明](docs/CONFIGURATION.md)

## 编译与测试

安装 PlatformIO CLI，进入固件目录：

```sh
cd firmware
pio run -e photopainter -e e6_4in -e e6_13in3 -j 3
python3 tools/package.py --output ../release/esp32-photo-album.zip
```

安装包包含源码、Skill、字体和许可证、三种型号各自的刷机文件与安装工具。打包脚本使用明确的文件清单，拦截私人配置和包含非空密码的 JSON。源码检验与 Skill 渲染验证：

```sh
cd firmware
c++ -std=c++17 -Iinclude tests/core_test.cpp \
  src/graphics.cpp src/sidebar.cpp src/webdav_core.cpp src/tinyxml2.cpp \
  -o /tmp/album-core-test
/tmp/album-core-test
python3 tests/check_glyphs.py
uv run tests/check_calendar.py
cd ..
uv run skills/baby-photo-frame/tests/test_render.py
python3 firmware/tests/run_panels.py
python3 firmware/tests/installer_test.py
```

固件已通过编译，主机测试覆盖播放策略、日期与历法、WebDAV 解析、状态迁移、提醒边界和多个尺寸的彩色/黑白出图。**首次配网、配置断电恢复、TF/NAS 更新、定时唤醒、传感器及电池功耗仍需目标实机验收。** 详细检查项见 [验证说明](docs/VALIDATION.md)。

重建 README 图片：

```sh
uv run docs/render_examples.py
uv run docs/generate_panel_previews.py
c++ -std=c++17 -Ifirmware/include docs/sidebar_preview.cpp \
  firmware/src/graphics.cpp firmware/src/sidebar.cpp -o /tmp/album-sidebar-preview
/tmp/album-sidebar-preview /tmp/album-sidebar.ppm
uv run docs/compose_previews.py --sidebar /tmp/album-sidebar.ppm
```

## 项目结构

```text
esp32-photo-album/
├── README.md                    # GitHub 使用说明与样例
├── LICENSE                      # 项目代码 MIT
├── NOTICE                       # 第三方与素材许可说明
├── install.py                   # 独立引导安装器
├── skills/baby-photo-frame/      # Skill、渲染脚本、中文字体、测试
├── firmware/
│   ├── include/ src/            # 固件源码
│   ├── web/                     # 手机配置页
│   ├── examples/                # 无密码配置模板
│   ├── variants/                # 三套驱动、说明、profile 与 bin
│   ├── tools/                   # 刷机、打包、TF 准备工具
│   └── tests/                   # 主机行为测试
└── docs/
    ├── assets/                  # 三种分辨率的照片样例及来源清单
    ├── CONFIGURATION.md
    ├── IMAGE_CREDITS.md
    ├── THIRD_PARTY.md
    └── VALIDATION.md
```

## 常见问题

<details>
<summary>为什么底图右侧是空白？</summary>

右栏是设备动态信息区域。预先处理的底图包含照片、文案和真实拍摄日期；相框每天用当前公历、农历和天气覆盖右栏，再刷新整屏。README 开头展示的是两者合成后的示意。

</details>

<details>
<summary>为什么竖图不用横向裁成大头照？</summary>

竖图优先使用左侧文案、中间通高照片、右侧动态栏。主体框需包含关键头发、脸、手脚与动作，构图不合适时尝试其他布局。照片铺满分配的区域，同时尽量保留主体。

</details>

<details>
<summary>能直接用其他尺寸的屏幕或加触摸键盘吗？</summary>

本项目实现上表三套明确硬件的 E6 驱动；其他屏幕仍需要控制器、供电与驱动适配。触摸键盘需要实际触摸硬件。当前方案用手机输入完成首次配网。

</details>

<details>
<summary>没联网、没照片或电量低会怎样？</summary>

网络失败时保留 RTC 时间和现有照片，过期天气显示未更新。没有有效日期时需要完成配网对时；没有照片时提示向 PIC 添加 JPG。达到剩余照片或低电量阈值时，侧栏提示补图或充电。未检测到电池时不会捏造电量百分比。

</details>

<details>
<summary>适合买多大的 TF 卡？能存两年吗？</summary>

32 GB 是容易购买且足够充裕的选择，实际使用 FAT32 格式。800×480 底图远小于手机原图，每天一张、两年约 730 张，低于本版本 2000 张上限。若每小时换图，同样数量会更快循环；先按照片张数和刷新频率估算，再看存储容量。

</details>

<details>
<summary>照片日期缺失可以用下载时间吗？</summary>

不能。先查 EXIF、可信文件名或用户记录。正式批次无法确定时应集中补齐日期；公开文档素材可清楚标注“拍摄日期未公开”。本仓库样例没有使用下载时间冒充拍摄时间。

</details>

## 许可证与参与

项目自身代码采用 [MIT](LICENSE)。Noto Sans SC 与派生位图遵循 SIL OFL 1.1，其他库保留原许可证，见 [第三方说明](docs/THIRD_PARTY.md)。样例照片按 Unsplash License 使用，见 [图片来源](docs/IMAGE_CREDITS.md)。天气由 [Open-Meteo](https://open-meteo.com/) 提供。

欢迎提交设备适配、构图改进和实机验证结果。报告硬件问题时请附屏幕型号、板卡型号、固件版本与脱敏串口日志；贡献前运行对应测试，提交中不要包含个人配置或家庭照片。
