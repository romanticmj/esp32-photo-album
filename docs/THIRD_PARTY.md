# 第三方来源与许可证

- Noto Sans SC: https://github.com/notofonts/noto-cjk ，SIL OFL 1.1。分发完整字体供 Skill 跨平台渲染，固件使用派生位图。
- TinyXML2 10.0.0: https://github.com/leethomason/tinyxml2 ，zlib license，源码头部保留原声明。
- ESP32 Arduino core 2.0.17: https://github.com/espressif/arduino-esp32 ，LGPL-2.1，框架组件及 ESP-IDF 子组件遵循各自许可证。
- XPowersLib 0.2.6: https://github.com/lewisxhe/XPowersLib ，MIT。
- JPEGDEC 1.8.2: https://github.com/bitbank2/JPEGDEC ，Apache-2.0。
- ArduinoJson 6.21.5: https://github.com/bblanchon/ArduinoJson ，MIT。
- Waveshare PhotoPainter 硬件与屏幕命令参考：https://github.com/waveshareteam/ESP32-S3-PhotoPainter ，参考提交 08e9883be03674ac78965ac3ee614bc80014cb23。未整体复制其示例项目。
- Open-Meteo 天气服务：https://open-meteo.com/ ，天气数据按其来源及服务使用条款使用，展示或分发时保留来源说明。
- Pillow、NumPy、lunar-python：Skill/生成工具运行时下载，请遵循各自上游许可证。正常固件编译不需重新生成历法和字体。

项目 MIT 授权只覆盖项目自身代码。构建时下载的第三方库不自动改为 MIT。修改和分发底层库时请遵循原许可证要求。

新增 4 寸/13.3 寸驱动根据 Waveshare e-Paper 仓库的独立 E6 示例改编：[4 寸](https://github.com/waveshareteam/e-Paper/tree/d28b3c4cfc78eef1c6cd6e6e3013654e449d2864/E-paper_Separate_Program/4inch_e-Paper_E) / [13.3 寸](https://github.com/waveshareteam/e-Paper/tree/d28b3c4cfc78eef1c6cd6e6e3013654e449d2864/E-paper_Separate_Program/13.3inch_e-Paper_E)。原许可证保留在 `firmware/licenses/Waveshare-E6-MIT.txt`。参考提交固定为 d28b3c4cfc78eef1c6cd6e6e3013654e449d2864。
