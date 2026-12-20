# MIDI Keyboard · 奶蛙 MIDI 音乐键盘

一台自制的小型电子琴：**15 个琴键 + 128 种 GM1 音色 + 12 个大调 + 7 个八度 + 网页曲库**。

- **STM32F103C8T6**：负责键盘扫描、旋钮调参、OLED 显示与 VS1053 实时 MIDI 发声。
- **ESP32-S3-N16R8**：负责 WiFi 热点 / BLE 桥接、网页控制台、MIDI 曲库播放与 MP3 推流。
- 两颗芯片通过 USART3 连接（PB10→GPIO17、PB11→GPIO18，**921600 8N1**，共地）。

当前版本：**v1220i**。

---

## 功能概览

| 模块 | 说明 |
|---|---|
| 演奏 | 3×5 矩阵键盘，硬件防鬼影；支持延音、力度、混响、EarSpeaker |
| OLED | 0.96" SSD1306，分页刷新降低阻塞；显示状态栏、参数页与当前音名 |
| 网页控制台 | 手机浏览器弹琴、调参、OLED 镜像、曲库上传 / 播放 / 暂停 / 进度控制 |
| 曲库与 MP3 | ESP32 解析标准 `.mid` 按毫秒调度；本地 MP3 推流（带字节额度流控） |
| 聆听游戏 | 听音猜音、节奏模仿，多难度关卡与计分 |
| 旋律跟弹 | 内置《两只老虎》《生日快乐》等曲目；先听示范，可随时「跳过示范」直接跟弹 |
| 开机动画 | 奶蛙捧腹大笑 + 笑声；WiFi 热点页与线上页统一奶黄背景、进度条与音画同步 |
| 连接方式 | WiFi 热点 `MIDI-Keyboard` / `midi123456`，`http://192.168.4.1`；也可用 Web Bluetooth |
| 线上页 | <https://a-egg-and-a-box.github.io/MIDI_Keyboard/>（v1220i） |

---

## 仓库结构

```text
MIDI_Keyboard/
├── Core/                       # CubeMX 生成的启动、时钟与外设初始化
│   ├── Src/main.c              # 主循环：APP_Init / Mode_Play_Loop / Link_Poll
│   └── Src/usart.c, dma.c ...  # USART3 + DMA、I2C、SPI、TIM 编码器
├── App/                        # STM32 业务层
│   ├── Inc/MIDI.h              # 参数结构、旋钮档位与弹奏接口
│   ├── Src/MIDI.c              # 参数管理、旋钮调节、键盘扫描、发声
│   ├── Inc/MODE.h              # 唯一弹奏模式与参数页接口
│   ├── Src/MODE.c              # 弹奏循环与 OLED 参数页绘制
│   ├── Inc/link.h              # ★ 串口协议契约（帧格式、类型码、参数编号）
│   └── Src/link.c              # 收帧、CRC8、命令分发、状态上报、MP3 流控
├── Lib/                        # STM32 外设驱动（自写部分）
│   ├── Src/oled.c              # SSD1306 显存与分页刷新
│   ├── Src/vs1053.c            # SPI 寄存器读写、复位、音量
│   ├── Src/vs1053_midi.c       # 实时 MIDI 补丁、全局音效、MP3 码流环
│   ├── Src/keyboard.c          # 3×5 矩阵扫描
│   ├── Src/my_knob.c           # 旋转编码器与按键消抖
│   ├── Src/delay.c             # DWT 周期延时
│   └── Src/flash.c             # Flash 页写入工具（保留）
├── ESP32/
│   ├── MIDI_Bridge/
│   │   ├── MIDI_Bridge.ino     # 主流程：UART 收发、HTTP/WS 路由、启动与主循环
│   │   ├── midi_player.h       # 曲库存储、MIDI 解析与播放调度
│   │   ├── net_ext.h           # 本地 MP3 推流与字节额度流控
│   │   ├── ble_bridge.h        # BLE NUS 透明管道（NimBLE）
│   │   ├── boot_anim.h         # 开机动画资源（自动生成，不手改）
│   │   ├── web_page.h          # 内置网页资源（自动生成，不手改）
│   │   ├── partitions.csv      # 自定义分区表
│   │   └── sketch.yaml         # Arduino IDE 板子与参数配置
│   ├── web/
│   │   ├── index.html          # 网页唯一真源（HTML/CSS/JS 内嵌单文件）
│   │   └── boot/               # 开机动画雪碧图与音频资源
│   └── tools/                  # web_page.h / boot_anim.h 生成脚本
├── docs/                       # 系统架构图、引脚图、产品说明书
├── MIDI_Keyboard.ioc           # CubeMX 工程（6.15 格式）
├── STM32F103C8TX_FLASH.ld      # 链接脚本
└── README.md
```

> 说明：网页与开机动画保持**单文件 / 资源目录**发布形态，是为了让 ESP32 固件内置、GitHub Pages 部署和离线打开共用同一份资源；`index.html` 内部已按功能分区并附带注释。

---

## 编译与烧录

### 1. STM32（STM32CubeIDE）

环境：STM32CubeIDE 1.19.0（GNU Tools for STM32 13.3）。

1. 用 CubeIDE 打开工程并 Build，会自动生成/更新 `Debug/`。
2. 重新生成 hex（**仅 make 不会自动刷新 hex**）：

```bash
cd Debug
make -j8 all
arm-none-eabi-objcopy -O ihex MIDI_Keyboard.elf MIDI_Keyboard.hex
```

3. 烧录（ST-Link，SWD 接线 SWDIO=PA13、SWCLK=PA14、GND、3.3V）：

```bash
STM32_Programmer_CLI.exe -c port=SWD -w Debug\MIDI_Keyboard.hex -v -rst
```

成功后输出 `Download verified successfully` 与 `MCU Reset`。

### 2. ESP32-S3（arduino-cli / Arduino IDE）

环境：ESP32 core **3.3.0**，依赖库 WebSockets **2.7.2**（Markus Sattler）、NimBLE-Arduino **2.6.0**、ArduinoJson **7.4.3**。

FQBN：

```text
esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=custom,USBMode=hwcdc
```

```powershell
arduino-cli compile --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=custom,USBMode=hwcdc" --build-path build ESP32\MIDI_Bridge
arduino-cli upload  -p COM4 --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=custom,USBMode=hwcdc" --build-path build ESP32\MIDI_Bridge
```

也可用 `ESP32\MIDI_Bridge\build\MIDI_Bridge.ino.merged.bin` 从地址 `0x0` 整片烧录。分区表必须使用工程自带的自定义分区，否则 FFat 曲库挂载失败。

### 3. 修改网页后的固定流程

```powershell
# 1) 修改 ESP32/web/index.html（唯一真源）
# 2) 重新生成固件内置头文件
powershell -ExecutionPolicy Bypass -File ESP32\tools\gen_web_page.ps1
# 3) 重新编译并烧录 ESP32
# 4) 推送到 main，GitHub Actions 自动发布 ESP32/web 到 Pages
```

开机动画资源更新后运行 `ESP32\tools\gen_boot_anim.ps1` 重新生成 `boot_anim.h`。

---

## 通信协议摘要

STM32 ↔ ESP32 使用轻量二进制帧，完整定义见 `App/Inc/link.h`：

```text
| A5 | 5A | VER(0x01) | TYPE | SEQ | LEN | PAYLOAD[LEN] | CRC8 |
```

- CRC8：多项式 `0x07`，初值 `0x00`，覆盖 `VER..PAYLOAD`。
- 常用类型：`0x02 NOTE`、`0x03 PARAM_SET`、`0x04 PARAM_RPT`、`0x05 STATE`、`0x07 KEY_NOTE`、`0x09 UI_STATE`、`0x0A PLAYER`、`0x0F AUDIO`、`0x11 AUDIO_ACK`、`0x12 APP_STATE`。
- 双方算法必须保持一致：STM32 在 `link.c`，ESP32 在 `MIDI_Bridge.ino`，网页在 `index.html`。

---

## 使用注意

- ESP32 请使用独立 Type-C 供电（充电头/充电宝），不要从 Blue Pill 的 5V 取电；两板必须共地。
- ESP32 GPIO 不耐 5V，串口与按键信号均为 3.3V 逻辑。
- 线上蓝牙页通过 Web Bluetooth 连接（需 Chrome/Edge 等支持浏览器）；本机热点页直接通过 WiFi 访问。
- 产品说明书随提交材料提供（`03_产品说明书/`）。