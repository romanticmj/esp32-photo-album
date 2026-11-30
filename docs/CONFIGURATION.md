# 配置说明

所有运行参数保存在设备 LittleFS `/frame-config.json`，写入先用临时文件并回读验证，再备份旧文件并替换；启动可读取备份。首次创建文件系统只允许未标记初始化的设备，已初始化卷挂载失败时不会自动格式化。TF `/frame-config.json` 仅用于内部尚无配置时导入。

| 字段 | 默认 | 含义 |
| --- | --- | --- |
| wifi_ssid / wifi_password | 空 | 2.4 GHz Wi-Fi，空密码可用于开放网络 |
| setup_password | 空时随机生成 | 配置热点密码，8–63 字符 |
| refresh_hours / refresh_hour | 24 / 1 | 自动换图间隔，每日联网小时 |
| lunar / weather / sensor | true / true / false | 农历、今日明日天气、室内温湿度 |
| city / latitude / longitude | 北京 / 39.9 / 116.4 | 天气标签与位置，请按自己的位置修改 |
| timezone | CST-8 | 设备 POSIX 时区；正负号与常见 UTC 写法相反 |
| weather_timezone | Asia/Shanghai | Open-Meteo 时区名，需要和设备时区一致 |
| webdav | false | 是否每日同步 NAS |
| webdav_url | 空 | 完整目录 URL，包含协议、主机、端口与路径 |
| webdav_username / webdav_password | 空 | HTTP Basic 认证信息 |
| reserve_mb | 32 | 缓存保留空间，8–1024 MiB |
| reminder_remaining | 7 | 本轮照片低于此数量显示补图提醒 |
| low_battery_percent | 20 | 低电量提醒阈值，5–50% |

页面将协议、地址、端口与路径合成 `webdav_url`。中文路径自动编码；已编码的路径可直接使用。普通 HTTP 可用于局域网 NAS；HTTPS 验证证书，当前证书根集支持 ISRG 根，无法直接连接自签名证书服务器。

NAS 仅列目录并下载更大数字序号的照片，下载内容在 PSRAM 校验成功后才回收旧缓存。换目录先安装有效新照片，再退出旧目录缓存。建议所有照片编号保持全局递增。照片上限 2000，TF 空间不足时删除最小数字序号的缓存，NAS 原文件不会删除。每天联网一次通常不会让 NAS 因相框持续活动，但磁盘是否休眠仍取决于 NAS 其他服务。

设备无网络且 RTC 无有效日期时保留配网提示，需完成 Wi-Fi 对时。没有 TF 卡时仍可配置网络，但照片上传与播放需要 TF 卡。配置门户有 5 分钟无操作超时，可长按 KEY 再进入。

固件型号由刷写时的 `--profile` 选择，不属于网页运行配置。4寸600×400、7.3寸800×480、13.3寸1600×1200使用不同驱动；不能在配置文件中修改宽高来切换屏幕。每个 profile 的 JPEG 上限和侧栏范围写在 `firmware/variants/<profile>/profile.json`。
