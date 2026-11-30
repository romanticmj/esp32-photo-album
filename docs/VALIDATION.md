# 验证

```sh
cd firmware
pio run -j 3
c++ -std=c++17 -Iinclude tests/core_test.cpp src/graphics.cpp src/sidebar.cpp src/webdav_core.cpp src/tinyxml2.cpp -o /tmp/album-core-test
/tmp/album-core-test
python3 tests/check_glyphs.py
uv run tests/check_calendar.py
```

主机测试覆盖日期提取、数字排序、周年优先、完整一轮不重复、失败播放重试、播放历史映射、旧状态迁移、WebDAV 目录解析、余量与电池提醒边界以及侧栏写入范围。历法测试与 lunar-python 交叉验证。

必须在目标实机验收：首次热点及网页配网、错误密码恢复、配置断电保存、USB 导入、TF 上传、NAS 增量与目录切换、按键唤醒、每日定时唤醒、SHTC3 检测与小时刷新、电池功耗。编译通过和主机测试不能替代这些硬件测试。

公开样例与本地链接检查：

```sh
python3 docs/tests/check_public.py
uv run skills/baby-photo-frame/tests/test_render.py
```

带已知私有配置的凭据隔离检查只在本机运行，将文件置于仓库外：`python3 docs/tests/check_public.py --private-config /path/to/private/frame-config.json --archive release/esp32-photo-album.zip`。该检查不输出密码内容。

本次验证通过：固件编译、主机播放策略与侧栏边界、159 个侧栏中文字符、362 组历法日期、多尺寸彩色/黑白渲染及 18 份样例主体保留。配置页浏览器验证覆盖字段提交、中文 WebDAV 路径编码、会话令牌流程与 390px 手机宽度无横向溢出。网页检查使用本机预览服务，未替代实机断电持久化测试。

## 三型号固件验证

`pio run -e photopainter -e e6_4in -e e6_13in3 -j 3` 构建三套固件。`python3 firmware/tests/run_panels.py` 验证三种侧栏边界、缓冲区哨兵、90°/180° 方向、13.3 寸片选分区、像素字节数与 8MB PSRAM 预算。`python3 firmware/tests/installer_test.py` 验证型号选择、无 USB dry-run、已有 Skill 保留与替换备份、校验失败和非16MB芯片在刷写前停止。

4 寸/13.3 寸命令序列来自 Waveshare 官方独立示例，已在本项目移植并编译，尚无本项目对应外接屏的实机验收结果。GPIO接线与供电须按各型号目录说明。
