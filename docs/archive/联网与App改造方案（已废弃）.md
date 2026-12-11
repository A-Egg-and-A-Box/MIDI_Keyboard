> ## ⚠️ 本文档已废弃（2026-12-11 归档）
>
> 这是项目**早期**的方案调研，保留论证过程供参考，**不要再照着实施**。
>
> | 本文档当时的设想 | 实际落地的做法 |
> |---|---|
> | 换 STM32F103**CBT6** 扩容 Flash | 没换芯片，压代码后仍装进 C8T6 的 36 KB |
> | BLE-MIDI + WebSocket 双通道 | 只做 WiFi + WebSocket（iOS Safari 不支持 Web Bluetooth） |
> | App 用 Flutter 写原生 | 先做**网页**（由 ESP32 内置 Web 服务承载），后续再转 App / 小程序 |
> | ESP32-S3-WROOM 模组 | ESP32-S3-**N16R8 NANO** 开发板 |
> | 供电最终 18650 + 升压 | 原型阶段 ESP32 独立 USB 供电，只共地 |
>
> **现行方案请看根目录 `README.md` 的第 9 章（串口协议）与第 10 章（ESP32 桥接）。**

---
# MIDI 音乐键盘 · 联网化 + App 适配 改造方案

> 针对 `MIDI_Keyboard`（STM32F103C8T6 + VS1053，3×5 键，4 槽录放）的增量改造设计。
> 结论：**不改主控架构，加一颗 ESP32 做"网络协处理器"，STM32 只保留实时发声**；App 分三步走，先让设备被现成 App 认出来，再写自己的。

![系统架构](系统架构图.png)

---

## 0. 一句话结论

| 问题 | 答案 |
|---|---|
| 联网怎么做 | 新增 ESP32-S3 模块，走 UART 与 STM32 相连；ESP32 负责 WiFi/BLE/MQTT/OTA，STM32 只发 MIDI |
| App 怎么适配 | 双通道：**BLE-MIDI**（免驱，GarageBand / FL Studio Mobile 直接认）＋ **WebSocket-JSON**（自研 App 的遥控与曲库） |
| 最该先做的事 | 先把"按键→发声"的 27ms 主循环阻塞修掉，否则网络再做也白搭（见 §1.3） |
| 最大的坑 | 3.3V 供电（ESP32 发射峰值 350–500mA，Blue Pill 板载 LDO 扛不住） |
| 硬性前提 | Flash 只剩 4KB，必须换 **STM32F103CBT6**（LQFP48 引脚完全兼容） |

---

## 1. 现状盘点（按你的工程实测，不是估算）

### 1.1 资源余量

| 项目 | 现状 | 结论 |
|---|---|---|
| MCU | STM32F103C8T6，64KB Flash / 20KB SRAM | — |
| 代码体积 | `-O1` 下 text ≈ 32KB（`.map` 实测） | 相对 36KB 上限只剩 **4KB** |
| 录音区 | 4 槽 × 6KB = 24KB，占 0x08009000–0x0800F000 | 已固定，不能动 |
| RAM | data 204B + bss 9.4KB（含 6000B 录音缓冲） | 可用约 **9KB**，够，但要省着用 |
| 空闲引脚 | PA11/PA12（USB）、PB10/PB11（USART3）、PB0/PB1/PB2、PC13 | **正好够**接一颗 ESP32 还有富余 |

> 有些 C8T6 实际是 128K 的 die，"偷"容量能跑，但批次不可控。**建议直接换 CBT6（¥6–9）**，一劳永逸。

### 1.2 代码结构（改造面比想象中小得多）

所有发声都收敛在 `Lib/Src/vs1053_midi.c` 的 6 个函数里：

```
VS1053_MIDI_NoteOn / NoteOff / ControlChange
SetInstrument / SetDamperPedal / SetModulation / SetReverb / SetChorus / SetExpression
        ↓ 全部走
VS1053_MIDI_WriteData(hvs, status, d1, d2)   ← static，只差暴露成 public
```

也就是说：**只要在这一个函数上开个口，整机就变成"可被网络驱动的 MIDI 音源"**，不用碰 MODE/MENU/RECORD 的任何逻辑。这是本方案改动量小的根本原因。

### 1.3 ⚠️ 必须先修的一个既有问题

`MODE.c` 的弹奏循环是：

```c
OLED_NewFrame();      // 清显存
MIDI_Play();          // 扫描键盘 + 发声
OLED_Param_Update();  // 画
OLED_ShowFrame();     // 整帧 I2C 上屏，≈27ms（README 第 8.5 条自述）
```

整帧刷新期间 CPU 完全阻塞，所以**按键到发声的延迟最坏 ≈ 27ms，平均 ≈ 13ms**。手指能明显感觉到"粘"。加了网络之后，这个延迟会和网络延迟叠加，体验会更差。

**修改建议（二选一，都不改架构）**：

- **方案 A（推荐）**：把 `keyboard3_5_Scan` + `Play_ScanKeys` 搬进 TIM3 的 1kHz 中断（反正 §6 的调度器也要用 TIM3），主循环只管画屏 → 按键延迟 ≤2ms。
- **方案 B（省事）**：`OLED_ShowFrame()` 改为每 3 帧刷一次（约 10fps 显示），键盘扫描每帧跑 → 延迟 ≈9ms。屏幕参数变化本来就不需要 30fps。

方案 A 会让 SPI 在中断里被两处调用（TIM1 回放、TIM3 弹奏），**两者抢占优先级必须设成相同**，否则高优先级中断会在 SPI 传输中途打断低优先级，VS1053 收到半个字节就废了。这一点踩过的人很多。

---

## 2. 路线选择

| 路线 | 做法 | 延迟 | 工作量 | 结论 |
|---|---|---|---|---|
| **A. ESP32 协处理器** | UART 挂 ESP32，网络全在 ESP32 | 板内 <0.2ms | 中 | ✅ **推荐** |
| B. 换 ESP32 当主控 | 抛弃现有整套 C 代码，重写 VS1053/I2S 驱动 | — | 极大 | ❌ 等于重做项目 |
| C. STM32 原生 USB + 电脑转发 | 用 PA11/PA12 做 USB-MIDI，靠 PC 上网 | 1–3ms | 小 | ⚠️ 无独立联网能力，只能当补充 |
| D. ESP-01S（ESP8266）AT 指令 | 最便宜，串口透传 | 中 | 小 | ⚠️ 只有 WiFi、无 BLE，AT 固件折腾 WebSocket 很难受 |

选 A，理由很实在：

1. **实时性和网络栈物理隔离**。WiFi 协议栈是"不可预测的怪物"（重连、扫描、DHCP 都能卡几十毫秒），把它关在另一颗芯片里，STM32 的 20ms 录音节拍永远不会被它拖累。
2. **STM32 侧代码增量只有 ~4KB**，C8T6 换 CBT6 后毫无压力；如果强行把 TCP/JSON 塞进 STM32，F103 的 RAM 和算力根本撑不住 TLS。
3. **ESP32 顺手白送三样东西**：BLE-MIDI（手机免驱）、mDNS（App 自动发现，不用输 IP）、OTA（以后改固件不用拆机）。

---

## 3. 目标架构

五层，数据流单向清晰：

```
手机 App / DAW  ──WiFi WebSocket──┐
                ──BLE-MIDI───────┤
                ──MQTT(公网)─────┤
                                 ▼
                    ESP32（协议翻译 + 全部重活）
                                 │  UART 921600，二进制帧
                                 ▼
              STM32F103（实时发声 + 调度器 + 原有全部逻辑）
                                 │  SPI2 / I2C1 / GPIO
                                 ▼
                     VS1053 / OLED / 键盘 / 编码器
```

### 3.1 传输通道分工（不要什么都往 WiFi 上堆）

| 通道 | 典型延迟 | 抖动 | 该用它干什么 |
|---|---|---|---|
| UART（板内） | <0.2ms | 极小 | 一切内部通信 |
| **BLE-MIDI** | 8–20ms | 小 | **实时演奏**、连现成 App、演示 |
| WebSocket（局域网） | 8–30ms | 10–50ms | 参数遥控、状态镜像、曲库下发 |
| MQTT（公网） | 50–200ms | 大 | 远程合奏、异地控制、固件分发 |
| USB-MIDI（可选） | 1–3ms | 极小 | 接电脑 DAW 演出 |
| 传统 5-pin DIN | 1–2ms | 极小 | 接硬件音源（本方案暂不做） |

**关键认知**：WiFi 不适合"手指按下就出声"，但非常适合"把一首曲子的音符提前 400ms 批量丢过去"。所以演奏走 BLE，播放走 WiFi + 调度器（§6）。把这两件事分开，是整个方案能成立的核心。

---

## 4. 硬件改造

### 4.1 无线模块选型

| 型号 | 尺寸 | 价格 | 适用 |
|---|---|---|---|
| ESP32-C3-MINI-1 | 13.2×16.6mm | ¥10 | 够用，单核 RISC-V 160MHz，WiFi+BLE5 |
| **ESP32-S3-WROOM-1-N8R2** | 25.5×18mm | ¥22 | ✅ **推荐**：双核、带 PSRAM、**原生 USB**（可直接做 USB-MIDI） |
| ESP32-WROOM-32E | 25.5×18mm | ¥15 | 经典款，资料最多，无 USB |

**原型阶段别画板**：买一块 ESP32-C3 SuperMini / S3 开发板（¥15–25），杜邦线接 4 根线就能跑通全部协议。**跑通再画扩展板**（立创 EDA，打样 ¥5/5 片）。

### 4.2 接线表

| STM32 | ESP32-S3 | 说明 |
|---|---|---|
| 3.3V | 3V3 | **独立 LDO 供**，见 §4.3 |
| GND | GND | 单点接地，靠近 LDO |
| PB10（USART3_TX） | GPIO17（U1RXD） | 帧发送 |
| PB11（USART3_RX） | GPIO18（U1TXD） | 帧接收 |
| PB0（EXTI，可选） | GPIO16 | ESP32→STM32 数据就绪，可省 |
| PC13（可选） | EN | 网络模块硬复位，可省 |

C3 版本对应 GPIO6/GPIO7（避开 GPIO2/8/9 三个 strapping 脚，它们上电电平决定启动模式）。

其余：ESP32 的 EN 需 10k 上拉 + 0.1µF 到地；BOOT 引脚留一个按键或排针（烧写用）；模块天线区域**正下方和正前方 5mm 内不能有铺铜、电池、金属外壳**。

### 4.3 供电（本方案最容易翻车的地方）

功耗实测口径：

| 负载 | 平均 | 峰值 |
|---|---|---|
| STM32 @72MHz | 30mA | 40mA |
| VS1053 播放中 | 40mA | 60mA |
| OLED | 20mA | 25mA |
| ESP32 WiFi 连接态 | 80–120mA | **350–500mA（发射瞬间）** |
| **合计** | ~250mA | **~600mA** |

Blue Pill 板载的 AMS1117-3.3 标称 800mA，但 SOT-223 封装在 5V→3.3V、500mA 时耗散约 0.85W，结温直接冲到 100°C 以上，会热保护掉压 → ESP32 brownout 复位 → 无限重启循环。**典型症状：一联网就重启，或者手机刚连上就断。**

推荐电源树：

```
USB 5V ─┬─ VS1053 模块 5V（模块自带 LDO）
        ├─ 3.3V/1A 降压（SY8089A / MP1584 / 或第二片 AMS1117）
        │        └─ 470µF 电解 + 10µF 陶瓷 + 0.1µF ──> ESP32
        └─ Blue Pill 5V（板载 LDO 只带 STM32 + OLED）
```

要点：
- 470µF 必须放在**ESP32 模块引脚旁边 10mm 内**，不是放在电源入口；
- 两颗芯片的 3.3V 之间串一个 0Ω 或磁珠，避免 WiFi 的电流尖峰拉低 STM32 的电压；
- 若用锂电池供电，直接选 3.7V→3.3V 的 LDO 方案（ME6211 500mA 刚好够，但要确认瞬态）。

### 4.4 BOM 增量（约 ¥35）

| 项 | 数量 | 单价 |
|---|---|---|
| ESP32-S3-WROOM-1-N8R2 | 1 | ¥22 |
| AMS1117-3.3 / SY8089A | 1 | ¥1.5 |
| 470µF/10V 电解 + 10µF + 0.1µF×3 | 1 组 | ¥2 |
| 排针 2.54 1×6（烧写口） | 1 | ¥0.5 |
| 轻触开关（BOOT/RESET） | 2 | ¥0.5 |
| 扩展板 PCB（5×5cm，5 片起） | 1 | ¥1 |
| 杂项（杜邦线、焊锡） | — | ¥5 |

### 4.5 可选的"顺手加分"改造

用剩下那几个空脚，成本几块钱，但演示效果明显：

- **PB0 / PB1（ADC8/ADC9）**：接一个电位器做"表情踏板 / 力度旋钮"，映射到 CC11 或 Velocity。现在的 15 键是纯开关，力度固定 100，加上这个就有了"表情"。**这是 App 端最能出效果的一个点**——手机键盘可以按触控 Y 坐标发真力度，实体键盘有了踏板才对称。
- **PC13**：板载 LED 做网络状态灯（慢闪=配网中，常亮=已连，快闪=有数据）。
- **PA11/PA12（USB DM/DP）**：F103 自带 USB 全速设备控制器，可直接枚举成 **USB-MIDI 类设备**（免驱，Windows/macOS/iOS 全认），延迟 1–3ms。但 USB 和 ESP32 的 UART 会抢 RAM，建议放最后做。

---

## 5. 通信协议

### 5.1 为什么板内必须用二进制帧

如果用 JSON 在 STM32 和 ESP32 之间传，一个 NoteOn 要 40 字节，还得在 F103 上跑 JSON 解析——RAM 和算力都浪费。所以：

- **STM32 ↔ ESP32：紧凑二进制帧**（≤72 字节，CRC8）
- **ESP32 ↔ App：JSON**（好调试、好扩展，带宽不是问题）

这也正是把 ESP32 当协处理器的好处：翻译层放在有算力的那一边。

### 5.2 L1 帧格式（STM32 ↔ ESP32）

```
偏移  0    1    2     3     4     5     6 … 6+len-1   末尾
      A5   5A  VER  TYPE   SEQ   LEN   PAYLOAD      CRC8
```

- `VER` 固定 0x01，握手时校验，不一致就报错
- `SEQ` 0–255 自增，用于 ACK 与丢帧统计
- `LEN` 0–64（一颗音符帧只有 3 字节，一条调度帧 7 字节）
- `CRC8` 多项式 0x07，覆盖 VER…PAYLOAD

**重同步**：解析器用状态机，遇到非法 LEN 或 CRC 错，丢掉首字节，状态回"找 A5"，从头扫。因为帧头是双字节 A5 5A，误同步概率极低。

### 5.3 L1 命令表

| TYPE | 名称 | 方向 | PAYLOAD | 说明 |
|---|---|---|---|---|
| 0x01 | MIDI_RAW | 双向 | status, d1, d2 | **核心**：原始 MIDI 消息直通。上行→BLE/WS/USB；下行→VS1053 |
| 0x03 | PARAM_SET | 下行 | id, val_lo, val_hi | App 改乐器/八度/大调/CC |
| 0x04 | PARAM_RPT | 上行 | id, val_lo, val_hi | 旋钮被拧了，主动上报（App 界面同步） |
| 0x05 | STATE | 上行 | mode, ch_mask, rec_state, ms(4), flags | 心跳，1 秒一次 + 变化时立即 |
| 0x06 | SCHED_EV | 下行 | due_ms(4), status, d1, d2 | 定时音符，见 §6 |
| 0x07 | TRANSPORT | 下行 | cmd | 0 停 1 播 2 开录 3 停录 4 复位 5 存 Flash |
| 0x08 | FILE_REQ | 下行 | slot | 请求导出录音槽 |
| 0x09 | FILE_DATA | 上行 | slot, off(2), len, data | 分包，每包 48 字节 |
| 0x0A | FILE_END | 上行 | slot, crc16(2), total(2) | 传输结束 |
| 0x0B | HELLO | 双向 | fw_ver, caps | 上电握手，ESP32 先发 |
| 0x7F | ACK | 双向 | ack_seq, code | 0=OK，1=CRC错，2=队列满，3=不支持 |

`PARAM` 的 id 定义（直接映射你现有的 `MIDI_Parameters` 字段）：

| id | 含义 | 范围 |
|---|---|---|
| 1 | Instrument_Index | 0–127 |
| 2 | Octave_Index | 1–7 |
| 3 | Major_Index | 0–11 |
| 4 | DamperPedal_state | 0/100 |
| 5 | Expression | 0–127 |
| 6 | Reverb | 0–127 |
| 7 | Chorus | 0–127 |
| 8 | Modulation | 0–127 |
| 9 | Volume | 0–127 |
| 10 | Channel | 0–15 |
| 11 | Keymap（键位映射表序号） | 0–N |

### 5.4 L2 协议（ESP32 ↔ App，JSON over WebSocket）

连接后服务端先发：

```json
{"t":"hello","proto":1,"dev":"MK-01","fw":"1.2.0",
 "caps":["note","param","sched","file","ota"],"ch":6}
```

状态推送（1Hz + 变化时）：

```json
{"t":"state","mode":"play",
 "param":{"inst":24,"oct":5,"key":0,"damp":0,"expr":120,"rev":40,"cho":0,"mod":0},
 "rec":{"slot":1,"state":"idle","ms":0},
 "net":{"rssi":-52,"ip":"192.168.1.37"}}
```

下行指令：

```json
{"t":"set","id":1,"val":40}
{"t":"note","ch":0,"n":60,"v":100,"on":true}
{"t":"transport","cmd":"record_start"}
{"t":"sync","t0":1733568000123}
{"t":"sched","start":48210,"ev":[[0,0,60,100],[240,0,60,0],[240,0,64,90]]}
{"t":"file_req","slot":1}
```

`sync` 用于时钟同步（§6.2），`sched` 里的时间戳一律以**键盘的 1ms 计数器**为基准，不是手机时间。

> 音符流用 JSON 会不会卡？15 键演奏满速约 20 事件/秒，每条约 45 字节 → 不到 1KB/s，WiFi 完全无压力。真要极致，可以后续把 `note` 换成 WebSocket 二进制帧（带 1 字节类型前缀），但没必要一开始就做。

### 5.5 BLE-MIDI 的实现细节（这一步踩坑最多）

想让 GarageBand / FL Studio Mobile 直接认，必须严格照 Apple 的规范：

- **Service UUID**：`03B80E5A-EDE8-4B33-A751-6CE34EC4C700`
- **Characteristic UUID**：`7772E5DB-3868-4112-A1A9-F2669D106BF3`
- 属性：Read + Write Without Response + Notify，**必须开 Notify 手机才收得到**
- 包格式（每个包都是"头字节 + 若干时间戳+消息"）：

```
[0x80 | TS高6位] [0x80 | TS低7位] [MIDI status] [data1] [data2]
```

时间戳是 13 位毫秒（低 13 位有效），必须**单调递增**。很多人图省事全填 0——iOS 通常能忍，但部分安卓 App 会直接丢包。**建议老老实实用 `HAL_GetTick() & 0x1FFF`。**

三条实战经验：

1. 广播包里要带 Service UUID，否则手机扫不到；
2. 连接间隔（connection interval）设 **7.5–15ms**，比默认 30ms 手感好一大截；
3. ESP-IDF 里 BLE 和 WiFi 共存要调 `esp_coex_preference_set()`，否则开 WiFi 时 BLE 延迟会飙到 100ms 以上。**只想演奏时用 BLE，就关掉 WiFi。**

---

## 6. 核心难点：怎么吸收网络抖动

### 6.1 问题量化

WiFi 局域网的**单次延迟**可能只有 10ms，但**抖动**（jitter）能到 30–50ms。如果手机算好"第 500ms 弹这个音"然后实时发过去，落地时间会在 480–550ms 之间乱跳，听感就是"节奏散架"——比整体延迟 100ms 还难听。

真延迟可以接受，**抖动不能接受**。解决办法只有一个：**提前量 + 设备端定时**。

### 6.2 时钟同步（NTP 那一套，缩小版）

```
App → {"t":"sync","t0":<手机毫秒>}
ESP32 → {"t":"sync_ack","t0":<原样回传>,"tk":<键盘毫秒>}
```

App 连发 8 次，取 **RTT 最小**的那次计算偏移：

```
offset = tk - (t0 + rtt/2)
```

取最小值是为了避开排队延迟（排队只会让 RTT 变大，不会变小），精度能到 ±2ms。之后所有 `sched` 时间戳都用 `键盘时钟`。

漂移不用担心：STM32 用 8MHz 晶振（±20ppm），跑 3 分钟累积误差 3.6ms，忽略即可。ESP32 每次心跳重算一次偏移更保险。

### 6.3 调度队列（STM32 侧）

```
sched 队列：96 项 × 8 字节 = 768 字节 RAM（CBT6 后毫无压力）
每项：{ uint32 due; uint8 status, d1, d2; }
```

流程：

1. App 每 **500ms** 推一批，覆盖未来 **0–400ms** 的事件；
2. STM32 收一个 `SCHED_EV` 就按 `due` **插到队尾**（App 保证有序，不必做排序）；
3. TIM3 每 1ms 看队头：`now >= due` 就发出并出队。

参数取值建议：

| 参数 | 建议值 | 理由 |
|---|---|---|
| 提前量（lookahead） | 400ms | 覆盖 99% 的 WiFi 抖动；再大操作感变"迟钝" |
| 队列深度 | 96 | 400ms 内最多 60 事件，留 1.6 倍余量 |
| 迟到阈值 | 60ms | 超了说明网络出问题，立即发出并计 `late_cnt` |
| 每次中断最多发 | 4 条 | 单条 SPI 写 ≈40µs，4 条 160µs，不会顶穿 1ms |

### 6.4 异常处理

- **队列满**：回 `ACK(code=2)`，App 暂停推送并跳到下一批起点（宁可漏，不可乱）；
- **事件迟到**：立即发出，不清队列（清队列会造成大段静音，更难听）；
- **断线**：`now` 继续走，队列自然耗尽即静音；重连后 App 重新发 `sync` + 从头推；
- **切歌**：App 发 `transport:stop`，STM32 清空队列 + 对所有通道发 All Notes Off（CC123），避免挂音。

> "挂音"是网络 MIDI 最常见的故障——NoteOn 发出去，NoteOff 丢包，音就一直响。除了 CC123，建议加一个看门狗：任何音符超过 10 秒未收到 Off 就强制关掉。

### 6.5 STM32 侧实现要点

- TIM3 配 1kHz（PSC=71, ARR=999，72MHz/72=1MHz，1MHz/1000=1kHz），无引脚占用；
- **TIM1（20ms 录放）和 TIM3（1ms 调度）抢占优先级必须相同**——两者都会调 SPI 写 VS1053，谁也不能打断谁；
- 按键扫描也放 TIM3 里（§1.3 方案 A），按键延迟从 27ms 降到 ≤2ms；
- 中断里只做"出队 + 写 SPI"，绝不做 JSON、不做 Flash 操作。

---

## 7. STM32 固件改造清单

### 7.1 文件级改动

| 文件 | 动作 | 说明 |
|---|---|---|
| `App/Inc/link.h` + `App/Src/link.c` | **新增** | 链路层：DMA 收帧、CRC8、命令分发 |
| `App/Inc/sched.h` + `App/Src/sched.c` | **新增** | 1ms 调度队列 |
| `App/Inc/export.h` + `App/Src/export.c` | **新增** | 录音槽分包导出 |
| `Lib/Src/vs1053_midi.c` | 改 1 处 | `VS1053_MIDI_WriteData` 去掉 `static`，加一行 `VS1053_MIDI_Raw()` 封装 |
| `App/Src/MIDI.c` | 加 2 处 Hook | ① `Play_ScanKeys` 发声后同步 `Link_SendMidi`；② 每个旋钮回调末尾 `Link_SendParam` |
| `App/Src/MODE.c` | 加 2 处 | 模式切换时 `Link_SendState`；`Loop` 里每帧调 `Link_Poll` |
| `App/Src/RECORD.c` | 加 1 处 | 存 Flash 后上报 transport 状态 |
| `Core/Src/tim.c` + `.ioc` | **新增 TIM3** | 1kHz，用于按键扫描 + 调度 |
| `Core/Src/usart.c` + `stm32f1xx_it.c` | **新增 USART3** | 921600 8N1，DMA + IDLE 中断 |
| `STM32F103C8TX_FLASH.ld` | 改 | 换 CBT6 后改 128K，录音槽地址重排 |

### 7.2 CBT6 后的 Flash 布局

| 区域 | 地址范围 | 大小 | 用途 |
|---|---|---|---|
| 代码 | 0x08000000–0x08007FFF | 32KB | 现有 + 新增代码（预计 36KB，留到 0x08009000 也行） |
| 槽 1 | 0x08008000 | 16KB | 录音 1（原来是 6KB，扩容 2.7 倍） |
| 槽 2 | 0x0800C000 | 16KB | 录音 2 |
| 槽 3 | 0x08010000 | 16KB | 录音 3 |
| 槽 4 | 0x08014000 | 16KB | 录音 4 |
| 预留 | 0x08018000–0x0801FFFF | 32KB | 未来代码 / 双备份固件 |

每槽 16KB ≈ 录音时长翻到 8–10 分钟（按中等密度估算），`Recordable_bytes` 改成 16000 即可，其余格式不变。

### 7.3 关键代码骨架

**link.h**

```c
#ifndef LINK_H
#define LINK_H
#include "main.h"

#define LINK_RX_SIZE   256
#define LINK_FRAME_MAX 80

void Link_Init(void);
void Link_IdleHook(void);     /* USART3_IRQHandler 内调用 */
void Link_Poll(void);
void Link_SendMidi(uint8_t st, uint8_t d1, uint8_t d2);
void Link_SendParam(uint8_t id, int16_t v);
void Link_SendState(void);
#endif
```

**link.c（帧解析核心）**

```c
static uint8_t  rx_dma[LINK_RX_SIZE];
static volatile uint16_t rx_rd;

static uint8_t  fb[LINK_FRAME_MAX]; static uint8_t fb_len;
static uint8_t  tx_seq;

static uint8_t crc8(const uint8_t *p, uint8_t n)
{
    uint8_t c = 0;
    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (c & 0x80) ? (c << 1) ^ 0x07 : (c << 1); }
    return c;
}

void Link_IdleHook(void)
{
    if (__HAL_UART_GET_FLAG(&huart3, UART_FLAG_IDLE) == RESET) return;
    __HAL_UART_CLEAR_IDLEFLAG(&huart3);
    uint16_t wr = LINK_RX_SIZE - __HAL_DMA_GET_COUNTER(huart3.hdmarx);
    while (rx_rd != wr) { Link_Byte(rx_dma[rx_rd]); rx_rd = (rx_rd + 1) % LINK_RX_SIZE; }
}

static void Link_Byte(uint8_t b)
{
    if (fb_len == 0 && b != 0xA5) return;
    if (fb_len == 1 && b != 0x5A) { fb_len = (b == 0xA5); return; }
    fb[fb_len++] = b;
    if (fb_len < 6) return;

    uint8_t len = fb[5];
    if (len > LINK_FRAME_MAX - 7) { fb_len = 0; return; }
    if (fb_len < len + 7) return;

    if (crc8(&fb[2], 4 + len) == fb[6 + len]) Link_Dispatch(fb[3], &fb[6], len);
    fb_len = 0;
}

void Link_Send(uint8_t type, const uint8_t *p, uint8_t len)
{
    uint8_t f[LINK_FRAME_MAX] = {0xA5, 0x5A, 0x01, type, ++tx_seq, len};
    for (uint8_t i = 0; i < len; i++) f[6 + i] = p[i];
    f[6 + len] = crc8(&f[2], 4 + len);
    HAL_UART_Transmit_DMA(&huart3, f, len + 7);   /* 或用环形缓冲发送，避免 DMA 忙 */
}
```

**sched.c**

```c
#define SCHED_N 96
typedef struct { uint32_t due; uint8_t st, d1, d2; } SchedEv;

static SchedEv q[SCHED_N];
static volatile uint8_t  head, tail;
static volatile uint32_t now_ms;
volatile uint16_t late_cnt, drop_cnt;

void SCHED_Push(uint32_t due, uint8_t st, uint8_t d1, uint8_t d2)
{
    uint8_t n = (tail + 1) % SCHED_N;
    if (n == head) { drop_cnt++; return; }
    q[tail].due = due; q[tail].st = st; q[tail].d1 = d1; q[tail].d2 = d2;
    tail = n;
}

void SCHED_Tick(void)          /* TIM3 1ms 中断里调 */
{
    now_ms++;
    for (uint8_t k = 0; k < 4 && head != tail; k++) {
        if ((int32_t)(now_ms - q[head].due) < 0) break;
        if ((int32_t)(now_ms - q[head].due) > 60) late_cnt++;
        VS1053_MIDI_Raw(&hvs1053, q[head].st, q[head].d1, q[head].d2);
        head = (head + 1) % SCHED_N;
    }
}

void SCHED_Clear(void) { head = tail = 0; VS1053_MIDI_AllNotesOff(&hvs1053); }
```

**vs1053_midi.c 增加一行（把 static 去掉即可）**

```c
void VS1053_MIDI_Raw(VS1053_HandleTypeDef *hvs, uint8_t st, uint8_t d1, uint8_t d2)
{
    VS1053_MIDI_WriteData(hvs, st, d1, d2);   /* 内部已按 0xF0 判断两字节/三字节 */
}
```

**MIDI.c 的两处 Hook（各一行）**

```c
/* Play_ScanKeys 里，发完 VS1053 之后 */
VS1053_MIDI_NoteOn(&hvs1053, 0, note, 100);
Link_SendMidi(0x90, note, 100);          /* ← 新增：镜像给 App */

/* 每个 onKnob1Forward 等回调末尾 */
MIDI_Param->Instrument_Index++;
Link_SendParam(1, MIDI_Param->Instrument_Index);   /* ← 新增 */
```

---

## 8. ESP32 固件改造清单

用 ESP-IDF（别用 Arduino，BLE-MIDI 和 OTA 都要动底层）。

### 8.1 任务划分

| 任务 | 优先级 | 栈 | 职责 |
|---|---|---|---|
| `uart_rx_task` | 12 | 3KB | 读 UART 帧，丢进 `ringbuf` |
| `link_task` | 10 | 4KB | 解析帧 → 分发（WS / BLE / MQTT） |
| `ble_midi_task` | 9 | 4KB | 组 BLE-MIDI 包，`esp_ble_gatts_send_indicate` |
| `ws_task` | 6 | 6KB | WebSocket 广播 + JSON 解析 |
| `mqtt_task` | 5 | 6KB | 可选，公网 |
| `app_task` | 4 | 6KB | 状态机、配网、OTA |

### 8.2 关键组件

```c
/* BLE-MIDI 服务 */
static const uint8_t svc_uuid[16] = {0x00,0xC7,0xC4,0x4E,0xE3,0x6C,0x51,0xA7,
                                     0x33,0x4B,0xE8,0xED,0x5A,0x0E,0xB8,0x03};
/* 字节序为小端翻转，实际用 ESP_UUID_LEN_128 逐字节填 */ 
```

- WiFi：`esp_wifi` + `esp_event`，掉线自动重连（`wifi_config` 组件有现成状态机）
- 配网：`wifi_provisioning`（BLE 传输），App 里扫码/按键配网，不用改代码烧 SSID
- 发现：`mdns` 注册 `_midikey._tcp`，端口 8080，TXT 里带 `fw` 和 `name`
- WebSocket：`esp_http_server` 的 `httpd_ws_*`
- JSON：`cJSON`（IDF 自带）
- OTA：`esp_https_ota` + 双分区表（`partitions_two_ota.csv`）

### 8.3 UART 帧转发（核心 20 行）

```c
static void link_task(void *arg)
{
    uint8_t f[80];
    while (1) {
        size_t n = 0;
        if (xRingbufferReceive(rb_uart, (void **)&f, &n, portMAX_DELAY) != pdTRUE) continue;
        switch (f[3]) {
        case 0x01:
            ble_midi_send(&f[6], f[5]);
            ws_broadcast_bin(&f[6], f[5]);
            break;
        case 0x04: ws_send_param(&f[6]);          break;
        case 0x05: ws_send_state(&f[6]);          break;
        case 0x09: ws_send_file(&f[6], f[5]);     break;
        }
        vRingbufferReturnItem(rb_uart, f);
    }
}
```

### 8.4 与 STM32 的握手

上电后 ESP32 先发 `HELLO`，STM32 回 `ACK`。ESP32 收到前，所有下行指令排队丢弃——避免 STM32 还在 `APP_Init` 时就灌数据。

---

## 9. App 设计

### 9.1 技术选型

| 方案 | 优势 | 劣势 | 建议 |
|---|---|---|---|
| **Flutter** | 一套代码跑安卓/iOS/Windows，UI 好做，演示效果最好 | BLE-MIDI 要用插件 | ✅ **推荐** |
| Kotlin（原生安卓） | `android.media.midi` 原生支持 USB/BLE MIDI，延迟最低 | 只有安卓 | 只做安卓可选 |
| Web（PWA） | 最快，免安装，扫码即用 | 移动端 Safari 无 Web MIDI，只能走 WS | 做"演示版"很快 |
| 微信小程序 | 传播方便 | BLE-MIDI 得手写 GATT，性能受限 | 不建议做主力 |

**推荐组合**：Flutter 主 App（WebSocket 控制 + 曲库）+ `flutter_midi_command` 插件处理 BLE-MIDI。

### 9.2 功能优先级

**P0（能演示就靠这些）**

1. **自动发现 + 一键连接**（mDNS 扫 `_midikey._tcp`，或 BLE 扫描）
2. **状态镜像大屏**：当前乐器名（GM 音色表）、调式、八度、5 个 CC 值、录音进度
3. **参数遥控**：乐器/八度/调式/CC 的下拉与滑杆，双向同步（旋钮拧了 App 也跟着变）
4. **录音管理**：列出 4 个槽位，播放/停止/叠加、导出 `.mid`、删除

**P1（拉开差距）**

5. **曲库播放**：内置 10 首示例曲，从手机下发到键盘，用 ch5 演奏（**这时候机器就变成一台"网络自动钢琴"**）
6. **键位映射编辑器**：15 个键想弹什么音就弹什么音（弥补"没有黑键"这个先天缺陷），可存多套方案
7. **手机当第二键盘**：竖屏钢琴卷帘，触控 Y 坐标 = 力度，跟实体键盘一起弹（多声部）

**P2（锦上添花）**

8. 云端曲库（MQTT 拉列表 + HTTP 下载）
9. 远程合奏（两台设备同步时钟，一个房间一个网络）
10. OTA 固件升级

### 9.3 界面结构

```
Tab1 演奏    ── 连接状态卡 + 实体键盘镜像（15 键亮起反馈）+ 走带控制
Tab2 音色    ── 乐器网格（16 类 × 8 个）、调式轮盘、八度滑杆、5 个 CC 旋钮
Tab3 曲库    ── 列表 + 搜索 + 播放（进度条、循环、速度）
Tab4 录音    ── 4 个槽位卡片（时长、音符数、试听、导出、删除）
Tab5 设置    ── 配网、固件版本、校准、日志
```

### 9.4 几个必须写对的实现点

**① 自动发现**

```dart
final clients = await MDnsClient.start();
await for (final p in clients) {
  if (p.serviceType == '_midikey._tcp') { connect('${p.host}:${p.port}'); }
}
```
搜不到就退化成"手动输 IP"，再退化成"BLE 直连"——**三级降级**，演示时不会翻车。

**② 时钟同步**（对应 §6.2）

```dart
Future<int> syncOffset() async {
  int best = 1 << 30, off = 0;
  for (var i = 0; i < 8; i++) {
    final t0 = DateTime.now().millisecondsSinceEpoch;
    final ack = await sendAndWait({'t': 'sync', 't0': t0});
    final t1 = DateTime.now().millisecondsSinceEpoch;
    final rtt = t1 - t0;
    if (rtt < best) { best = rtt; off = ack['tk'] - (t0 + rtt ~/ 2); }
  }
  return off;
}
```

**③ MIDI 文件 → 事件流**

自己写 SMF 解析（约 200 行，比引三方库可控）：

1. 读 header（格式 0/1，division = PPQ）；
2. 每条 track 累加 delta tick，维护 tempo map（默认 500000 µs/四分音符）；
3. tick → 毫秒：`ms += delta * tempo / (PPQ * 1000)`；
4. 只取 NoteOn（vel>0）/ NoteOff，**合并所有 track 按时间排序**；
5. 按 500ms 一批、每批带 `start` 基准，切成 `sched` 消息发出去。

超出键盘范围的音符不用担心——**ch5 走的是 VS1053 合成器，能弹 0–127 全音域**，不受 15 个实体键的限制。

**④ 录音导出成标准 .mid**

你在 `RECORD.h` 里的格式是"1 tick = 20ms"，这个可以**无损**映射到标准 MIDI：

```
PPQ   = 25  （每四分音符 25 tick）
Tempo = 500000 µs/四分音符（120 BPM）
→ 1 tick = 500000/25 = 20000 µs = 20ms  ✓ 完全等价
```

所以 App 端生成 SMF 时：`division=25`，第一件事写 `FF 51 03 07 A1 20`（tempo），然后把"时间差 + 音符字节"原样翻译成 delta + NoteOn/Off，再补上 `Program Change`（音色）和几组 CC（音量 125、延音、混响、合唱、表情）。**导出来的文件在任何播放器里速度都跟你弹的一模一样**，这个技巧能让"导出"功能看起来非常专业。

---

## 10. 分阶段计划

| 阶段 | 目标 | 工期 | 验收标准 |
|---|---|---|---|
| **M0** | 修 27ms 阻塞 + 换 CBT6 | 2–3 天 | 按键到发声用示波器/听觉确认 ≤3ms；工程能编译进新 Flash |
| **M1** | UART 链路通 | 4–5 天 | PC 串口助手发 `0xA5 0x5A 01 01 01 03 90 3C 64 CRC`，键盘响；敲键盘，PC 收到同样的帧，连续 1 小时不丢帧 |
| **M2** | 被现成 App 认出 | 4–6 天 | iPhone GarageBand 里能选到 "MIDI Keyboard"，弹奏有声、无卡顿；安卓 FL Studio Mobile 同样 |
| **M3** | 自研 App P0 | 7–10 天 | 自动发现、状态镜像、参数遥控、4 槽录音管理全部可用 |
| **M4** | 曲库 + 调度器 | 5–7 天 | 一首 3 分钟的曲子，播放全程节奏误差 <10ms（用手机录音后对波形验证） |
| **M5** | 扩展板 + OTA | 5 天 | 自己画的扩展板一次点亮；OTA 升级固件成功 |

**总工期约 5–6 周**（按每天 3–4 小时算）。

**关键顺序**：先 M2 后 M3。**先让现成 App 认出来，说明 BLE-MIDI 链路完全正确**；如果先写自己的 App，两端同时调试，出问题时你根本分不清是 ESP32 的包格式错了还是 App 的解析错了。这个顺序能省掉至少一周。

---

## 11. 坑清单（按踩到概率排序）

| # | 现象 | 原因 | 对策 |
|---|---|---|---|
| 1 | 一联网就重启 / 手机刚连上就断 | 3.3V 掉压，ESP32 brownout | 独立 1A 降压 + 470µF 贴着模块放（§4.3） |
| 2 | 手机能搜到但没声音 | BLE 特征值没开 Notify，或首包时间戳非法 | 严格照 §5.5 的包格式；用 nRF Connect 抓包验证 |
| 3 | 编译报 Flash 溢出 | 只剩 4KB | 换 CBT6，别硬塞 |
| 4 | 偶尔卡一个音不响 / 一直响 | UART 丢字节、NoteOff 丢包 | CRC8 + 重同步；CC123 All Notes Off + 10s 看门狗 |
| 5 | 弹奏时突然一个刺耳噪声 | TIM1 和 TIM3 抢 SPI，传输被打断 | 两者抢占优先级设成相同 |
| 6 | 播放曲库时节奏忽快忽慢 | 没有调度器，实时转发 | 提前量 400ms + 设备端定时（§6） |
| 7 | WiFi 一开，BLE 延迟飙到 100ms+ | 射频共存抢占 | `esp_coex_preference_set()`，或演奏时关 WiFi |
| 8 | 连不上 WiFi / 反复重连 | 2.4G 信道拥挤、天线被遮挡 | 天线区域禁铺铜；支持 5G 手机热点做演示备份 |
| 9 | App 搜不到设备 | mDNS 被路由器挡（很多企业/校园网屏蔽组播） | 三级降级：mDNS → 手输 IP → BLE |
| 10 | 导出 .mid 速度不对 | 时间基换算错 | 用 PPQ=25 / tempo=500000 的等价映射（§9.4④） |
| 11 | 按键仍有明显延迟 | 只改了网络，没改 OLED 阻塞 | 先做 M0 |
| 12 | OTA 变砖 | 没有回滚 | 双分区 + `esp_ota_mark_app_valid` 前先自检 |

---

## 12. 参考资料

- ESP-IDF 编程指南：`esp_http_server`（WebSocket）、`esp_ble_gatts`、`esp_https_ota`
- Apple **BLE-MIDI Specification**（Service/Characteristic UUID 与包格式的权威定义）
- MIDI 1.0 规范：CC123 = All Notes Off，CC64 = 延音，CC11 = 表情，CC91/93 = 混响/合唱
- 工程内：`VS1053_cn.pdf`、`App/Inc/RECORD.h`（私有录放格式定义）、`README.md` 第 2.2 节（引脚表）
