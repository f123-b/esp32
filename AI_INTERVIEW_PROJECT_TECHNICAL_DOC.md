# ESP32-C6 / RK3506 控制节点项目技术文档

> 用途：AI 面试助手、项目知识库、代码评审和发布前核对。
> 文档范围：`D:\WLED-main\WLED-ESP32-C6` 当前源码、PlatformIO 配置、DHT 用户模块、MQTT 实现、分区表、测试脚本和本地 RK3506 集成配置。
> 生成日期：2026-08-24。源码快照：`6d16dc22e440c848da2f97360a5e27a6457b9640`。
> 证据等级：**已确认**=源码/配置直接可见；**推断**=由实现行为合理推导；**待确认**=代码库没有足够证据，必须由硬件、系统联调或项目负责人补充；**风险**=可能影响量产、稳定性或安全性。
> 技术来源：基础驱动、网络、灯效和配置能力来自开源灯效控制框架及其依赖；本项目的个人工作范围是目标硬件适配、DHT22、MQTT、可靠性加固和验证，不应将上游代码冒充为从零实现。正文统一使用“ESP32-C6 / RK3506 控制节点固件”作为项目名称；`wled00`、`WLED_*` 和分区文件名仅作为源码定位信息保留。

## 1. 项目基本信息

### 1.1 项目名称与定位

| 项目 | 结论 | 证据或说明 |
|---|---|---|
| 项目名称 | ESP32-C6 / RK3506 MQTT 控制节点固件 | 基于开源灯效控制框架，增加本地目标硬件适配和 RK3506 集成配置 |
| 芯片 | Espressif ESP32-C6 | `platformio.ini:510-546`，4 MB 使用 `esp32-c6-devkitm-1`，8 MB 使用 `esp32-c6-devkitc-1` |
| 应用角色 | ESP32-C6 作为 RK3506 的 MQTT 控制节点 | 由用户需求和 `platformio_override.ini`/`RK3506_MQTT.md` 定义；RK3506 源码不在当前仓库 |
| LED 目标 | 单颗 WS2812 兼容 RGB 像素输出，替代通用灯带配置 | `platformio_override.ini`：`DATA_PINS=8`、`PIXEL_COUNTS=1`、`LED_TYPES=TYPE_WS2812_RGB` |
| 传感器 | DHT22 温湿度 | `platformio_override.ini`：`USERMOD_DHT_DHTTYPE=22`、`USERMOD_DHT_PIN=10` |
| 上位机链路 | Wi-Fi + MQTT Broker + RK3506 | 内置 `AsyncMqttClient`；Broker 地址运行时配置，不硬编码 |
| 软件栈 | Arduino framework on ESP32-C6 / ESP-IDF V5 平台 | `platformio.ini:320-380,446-471` |
| 当前版本 | 基础固件版本码 `2607201` | `wled00/wled.h:10`；版本编码规则为 `yymmddb`，具体发布语义仍应由项目确认 |
| 代码状态 | 基础框架能力较完整，RK3506 集成属于本地目标适配和协议扩展；项目负责人确认端到端实机功能测试正常 | 当前快照为浅克隆，Git 历史只有一个提交；个人独立完成结论依据项目负责人确认，详细提交和测试资料仍需归档 |

### 1.2 个人职责边界

项目负责人确认本项目由本人一人独立完成。当前代码库仍缺少完整提交人分工、需求单、任务记录和硬件联调附件，因此个人职责应以项目负责人确认和后续归档资料为依据，不能用浅克隆历史替代过程证据。面试时建议表述为：

> “这个项目由我一人独立完成。我负责 ESP32-C6 目标硬件适配、DHT22 用户模块接入、MQTT 数据和控制协议、RK3506 端联调、异常恢复、OTA/故障测试和文档整理；底层灯效、网络和配置能力来自开源框架及其依赖。”

## 2. 产品与背景

### 2.1 产品功能边界

已确认的固件能力包括：

- ESP32-C6 连接 Wi-Fi，提供 Web/JSON 接口。
- 通过 MQTT 接收 RK3506 的灯光控制命令。
- 通过单颗地址可寻址 RGB 像素输出灯状态。
- 通过 DHT22 读取温度、湿度并发布 MQTT 数据。
- 发布灯亮度、颜色、在线状态和完整节点状态。
- 支持配置文件、LittleFS、预设、OTA 和基础框架已有的协议/效果能力。

“板载 EGB-LED 的精确物料号、RK3506 的完整业务源码、Broker 的物理部署方式、现场网络拓扑、产品名称和量产规模”不在当前仓库中；项目功能和实机测试结论已由负责人确认，原始资料仍需归档。

### 2.2 需求到实现映射

| 需求 | 当前实现 | 完成度 |
|---|---|---|
| ESP32 作为 RK3506 控制节点 | 内置 MQTT 客户端；RK3506 通过 Broker 交互 | 协议、固件和端到端实机功能测试正常 |
| DHT22 温湿度 | `usermods/DHT/DHT.cpp` 非阻塞读数 | 已接入构建；正常、失联和恢复实机测试正常 |
| 板载 EGB-LED 替代 WS2812 灯带 | 固件按 1 个 `TYPE_WS2812_RGB` 像素、GPIO8 输出 | 已确认板载为 WS2812 类数字像素且真实连接 GPIO8；电气条件满足要求，器件和测试资料待归档 |
| 温度、湿度上报 | `<deviceTopic>/dht` 组合 JSON；另保留 `/temperature`、`/humidity` 兼容 topic | 已实现；组合 JSON 字段为 number，默认不保留 |
| LED 状态上报 | `/g`、`/c`、`/status`、`/v` | 已实现；保留策略按 MQTT 配置 |
| RK3506 控制 LED | 订阅设备主题、`/col`、`/api` 及默认组主题 | 已实现；RK3506 端控制联调实机正常 |
| 断线恢复 | ESP32 侧由 Wi-Fi/Async MQTT 和主循环周期初始化处理；RK3506 侧另有 5/10/30/60 s 异步重连策略 | 断线、重连和状态恢复实机正常；量化恢复耗时未整理 |

### 2.3 典型使用场景

当前代码能支撑“RK3506 作为边缘主控，ESP32-C6 作为近端 I/O 节点”的场景：RK3506 做业务编排、显示或网关；ESP32-C6 负责读取传感器和驱动 LED。当前部署参数已明确 Broker `192.168.5.10:1883`、base topic `esp32c6/sensor` 和 keepalive 60 s；实际交换机、网关、子网掩码、Broker 物理部署位置、时延指标和并发节点数仍没有证据。

## 3. 硬件组成与引脚连接

### 3.1 当前构建的引脚表

| 功能 | GPIO/接口 | 来源 | 当前结论 |
|---|---:|---|---|
| 单颗地址可寻址 RGB LED 数据 | GPIO8 | `platformio_override.ini` 中 `DATA_PINS=8`；项目硬件确认 | **固件和板级连接均已确认**；GPIO8 strap 安全性由项目测试结论确认 |
| DHT22 DATA | GPIO10 | `USERMOD_DHT_PIN=10`；`usermods/DHT/DHT.cpp:34-42`；项目硬件确认 | **固件和板级连接均已确认** |
| DHT22 VCC | 3.3 V | `RK3506_MQTT.md` 集成说明；项目硬件确认 | 电源和上拉满足当前硬件要求 |
| DHT22 GND | ESP32-C6 GND | 集成说明；项目硬件确认 | 已确认共地 |
| 串口日志 | `Serial`，115200 baud | `wled00/wled.cpp:410` 附近 | 具体 UART 引脚由开发板/Arduino core 定义，当前工程没有 RK 专用 UART 重映射 |
| I2C | 未配置，默认 GPIO 为 -1 | `wled00/wled.h:818-847`、`cfg.cpp:490-520` | 当前 RK 构建没有 I2C 外设 |
| SPI | 未配置，默认 GPIO 为 -1 | `wled00/wled.h:818-847`、`cfg.cpp:490-520` | 当前 RK 构建没有 SPI 外设 |
| ADC/PWM | 未配置 | 当前 `platformio_override.ini` 无相关宏 | 已确认不需要模拟 RGB 驱动；板载器件为 WS2812 类数字像素 |
| 默认按键 | GPIO0、按键类型 push | `wled00/wled.h:295-303` | 这是基础框架默认配置，不等于目标板真实按键接线 |

### 3.2 推荐的连接示意

```text
ESP32-C6                         外部/板载器件
---------                        ----------------
GPIO8    ----------------------> WS2812 兼容 RGB 数据输入
GPIO10   <---------------------- DHT22 DATA
3V3      ----------------------> DHT22 VCC
GND      ----------------------- DHT22 GND / LED GND / 电源地
Wi-Fi    <---------------------> MQTT Broker <----> RK3506
```

若“EGB-LED”实际是三路模拟 RGB LED，而不是带芯片的可寻址 RGB 像素，则当前配置不适用。需要改为 `TYPE_ANALOG_3CH` 并提供三路 PWM GPIO、限流/驱动电路和共阳/共阴极定义；当前仓库没有这些硬件信息，不能直接替换配置。

### 3.3 ESP32-C6 引脚限制

`wled00/pin_manager.cpp:242-248` 对 C6 做了以下处理：

- GPIO0–23 可被固件直接使用。
- GPIO4、5、8、9、15 被标记为 strapping pins。
- GPIO24–30 被排除，因为属于 SPI Flash 相关引脚。
- 启用 USB CDC/DFU 时 GPIO12、13 有额外限制。
- Pin manager 用 `uint64_t pinAlloc` 和 owner 标记防止多个模块重复申请。

GPIO8 同时是 strapping pin。项目已确认它在上电、复位和下载模式下安全；原理图网络名、板级测试记录和波形证据仍需归档。

### 3.4 电气和功耗结论

项目已确认板载 EGB-LED 为 WS2812 类数字像素，GPIO8、DHT22 GPIO10、供电、限流、共地和电平转换满足当前硬件要求；原理图、BOM、数值化功耗/温升记录仍应归档到发布包。

## 4. 软件架构、启动流程与调度

### 4.1 总体架构

```mermaid
flowchart LR
    RK[RK3506 主控] <-- MQTT --> Broker[MQTT Broker]
    Broker <-- AsyncMqttClient --> ESP[ESP32-C6 节点主循环]
    ESP --> DHT[DHT22 用户模块]
    ESP --> LED[GPIO8 / 单颗 RGB 像素]
    ESP <-- WiFi --> AP[Wi-Fi 网络]
    ESP --> HTTP[HTTP / JSON / Web UI]
    ESP --> FS[LittleFS cfg.json / presets / UI]
```

软件分层：

1. 芯片、Arduino-ESP32、ESP-IDF V5 和 PlatformIO 平台层。
2. 基础固件生命周期、网络、配置、文件系统、JSON、效果和 LED 总线抽象层。
3. Async TCP/MQTT、WebSocket、HTTP/JSON 等协议层。
4. Usermod 插件层，本项目启用 DHT。
5. 本地 RK3506 构建参数和 MQTT 集成协议层。

### 4.2 启动流程

`wled00/wled_main.cpp:18-24` 仅把 Arduino 的 `setup()`/`loop()` 转发到固件单例。主要启动顺序由 `wled00/wled.cpp:388-659` 实现：

1. 初始化串口、可选 brownout 处理和芯片/Flash/堆信息。
2. 挂载 LittleFS，执行启动循环检查。
3. 读取或恢复配置，初始化预设和文件系统信息。
4. 生成 MAC/模块 ID；若 MQTT topic/client ID 为空则生成默认值。
5. 初始化 LED 总线、像素缓冲、分段、亮度和启动预设。
6. 调用 `UsermodManager::setup()`，DHT 用户模块设置首次测量时间。
7. 配置 Wi-Fi 扫描、保存策略、事件回调并连接网络。
8. 启动 HTTP/WebSocket/OTA 等服务；按构建参数决定是否启用看门狗。
9. 进入节点主循环，以协作式周期处理网络、用户模块、LED、MQTT 和容错。

启动向量、异常向量、链接脚本和 Bootloader 不在本仓库，来自 ESP32-C6 Arduino/ESP-IDF/PlatformIO 框架。因此不能从当前项目回答底层 reset vector 的确切地址。

### 4.3 主循环与任务模型

当前应用没有为 RK3506 集成新增 FreeRTOS 任务。`wled00/wled.cpp:59-359` 的主循环按顺序调用：时间、红外、网络、串口/Improv、通知、用户模块、远端协议、OTA、夜灯、预设/播放列表、LED service、MQTT 周期处理、堆检查、WebSocket 和可选看门狗喂狗。

底层 Wi-Fi、Async 网络库和 ESP-IDF 可能使用系统任务，但那不是本项目应用层创建的调度任务。DMX 输入模块有 `xTaskCreatePinnedToCore()`，但 C6 构建在 `platformio.ini:446-471` 明确移除 DMX 输入，因此不属于当前目标功能路径。

### 4.4 调度特点

| 项目 | 实现 | 结论 |
|---|---|---|
| 时间基准 | `millis()` | 适合常规周期任务；不是硬实时调度器 |
| DHT 采样 | `DHT_nonblocking` | 不在一次主循环中主动阻塞等待完整采样 |
| DHT 周期 | 默认 60 s；本项目首次测量 5 s | `DHT.cpp:44-53`；本地覆盖宏为 5000 ms |
| MQTT 重连尝试 | 主循环约每 30 s 调用 MQTT 初始化 | `wled.cpp:170-183` |
| RK3506 端重连 | 异步按 5 s、10 s、30 s、60 s 递增重试 | 外部 `services/mqtt_client.c`；不等同于 ESP32 侧机制 |
| LED 刷新 | `strip.service()` 根据帧时间和效果状态刷新 | `FX_fcn.cpp:1306-1374` |
| JSON 并发 | FreeRTOS recursive mutex，等待 250 ms | `util.cpp:268-316` |
| 应用 WDT | 当前 C6 开发/联调基线 `WLED_WATCHDOG_TIMEOUT=0`；量产候选 8 s | `wled.h:63-67`、`platformio.ini:520`；启用前需专用测试构建验证 |

## 5. 软件模块说明

| 模块 | 主要文件/符号 | 责任 | 当前项目使用情况 |
|---|---|---|---|
| 基础固件生命周期 | `wled00/wled.cpp`、`wled_main.cpp` | 启动、主循环、周期服务、错误和重启 | 核心必用 |
| LED 总线 | `bus_manager.cpp/.h`、`FX_fcn.cpp`、`bus_wrapper.h` | 总线创建、像素缓冲、效果、亮度、输出 | 1 路/1 像素；GPIO8；WS2812 RGB |
| C6 引脚管理 | `pin_manager.cpp/.h` | 引脚冲突、保留引脚和 GPIO 可用性 | LED/DHT 配置由构建宏固定 |
| Wi-Fi/网络 | `network.cpp/.h` | STA/AP、连接事件、网络状态 | 必用；Broker 地址运行时配置 |
| MQTT | `mqtt.cpp`、`wled.h`、`cfg.cpp` | Broker 连接、订阅、命令解析、状态发布 | RK3506 主链路 |
| DHT 用户模块 | `usermods/DHT/DHT.cpp` | DHT22 非阻塞采样、状态信息和 MQTT 上报 | 当前构建唯一显式启用的 usermod |
| 用户模块管理 | `um_manager.cpp/.h` | 注册、setup、loop、MQTT 回调和 JSON 回调 | DHT 依赖 |
| 配置/文件系统 | `cfg.cpp`、`file.cpp`、`presets.cpp` | `/cfg.json`、安全配置、预设、备份恢复 | 必用；LittleFS |
| JSON/HTTP | `json.cpp`、`wled_server.cpp` | `/json`、`/json/state`、状态序列化和控制 | RK3506 可选控制面 |
| OTA | `ota_update.cpp`、`wled_server.cpp` | 固件 OTA、兼容性元数据、可选 Bootloader 更新 | 应用 OTA/回滚实机正常；Bootloader OTA 按产品策略关闭 |
| 启动容错 | `util.cpp` | RTC 保留变量、bootloop、配置恢复和 OTA 回滚 | 必用 |
| WebSocket/实时接口 | `ws.cpp` | UI 状态同步、实时 LED 数据 | 基础框架能力，RK 链路不依赖 |
| 可选协议 | `udp.cpp`、`e131.cpp`、`dmx_*`、`improv.cpp` 等 | UDP、E1.31、DMX、Improv、串口等 | 部分被 C6 构建禁用或未验证 |

当前 `custom_usermods = DHT`，因此仓库中其他 300 余个 usermod 文件不应被误认为都编入了 RK3506 目标固件。

## 6. 中断、DMA、实时性与并发

### 6.1 LED 输出路径

ESP32-C6 在 `wled00/const.h:87-113` 被归入 RISC-V 分支：`WLED_MAX_RMT_CHANNELS=2`、`WLED_MAX_I2S_CHANNELS=0`。`wled00/bus_wrapper.h` 为该分支选择 NeoPixelBus ESP32 RMT 实现，`BusDigital::show()` 最终通过 PolyBus 输出。当前项目只有一个数字像素，资源压力很低，但没有实际示波器/帧率测量证据。

“RMT 是否由底层驱动使用 DMA”不能仅凭本项目源码确认；项目层可确认的是使用 RMT/NeoPixelBus 抽象，并没有自己编写 ESP32-C6 DMA 控制器代码。

### 6.2 中断和任务

- DHT 使用 `DHT_nonblocking`，用户模块在 `loop()` 中轮询测量状态。
- MQTT 消息由 AsyncMqttClient 回调进入 `mqtt.cpp`，大包/分片会使用动态缓冲拼接。
- JSON 共享文档由 250 ms 超时的 recursive mutex 保护。
- 按键消抖时间为 50 ms，C6 不使用 S2/S3 touch 中断逻辑，见 `button.cpp:116-139`。
- DMX 输入路径虽然包含独立接收任务和互斥锁，但 C6 构建显式移除 DMX 输入，不作为本节点实时链路。

### 6.3 实时性结论

当前固件是“主循环协作式实时 + 异步网络回调 + 外设驱动底层任务”的架构。它适合灯光控制、温湿度周期采集和 MQTT 状态同步；不能据此承诺严格的端到端硬实时延迟。需要现场测量：RK3506 发布控制到 LED 变化的 P50/P95/P99、Wi-Fi 断线恢复、Broker 不可用时的主循环延迟，以及 DHT 读数对 LED 刷新的影响。

## 7. 通信协议与数据格式

### 7.1 MQTT 连接参数

| 参数 | 默认/当前行为 | 证据 |
|---|---|---|
| Client | 空时生成 `WLED-<MAC后6位>`（兼容默认值） | `wled.cpp` 启动逻辑 |
| Device topic | 空时生成 `wled/<MAC后6位>`（兼容默认值） | `wled.cpp` 启动逻辑 |
| Group topic | `wled/all`（兼容默认值） | `wled.h:489` |
| Port | 1883 | `wled.h:494` |
| RK3506 Broker | `192.168.5.10:1883` | 项目部署参数；当前 ESP32 源码未硬编码 |
| RK3506 base topic | `esp32c6/sensor` | 项目部署参数；运行时设置 Device Topic |
| RK3506 JSON topic | `esp32c6/sensor/dht` | 节点发布组合温湿度 JSON |
| Keepalive | 60 s | `mqtt.cpp:7-14` |
| MQTT 认证 | 用户名/密码可选，当前默认空 | `wled.h:491-492`；连接时先设置认证再 connect |
| ESP32 QoS | 当前仓库 `mqtt.cpp` 和 DHT usermod 的 publish/subscribe 调用使用 QoS 0 | `mqtt.cpp`、`usermods/DHT/DHT.cpp` |
| RK3506 QoS | RK3506 应用发布路径使用 QoS 1 | 外部 `services/mqtt_client.c`；仅代表 MQTT 传输确认，不代表业务执行 ACK |
| Retain | 状态/命令发布总体受 `mqttRetain` 控制；在线/LWT 状态有保留语义 | `mqtt.cpp:32-63,165-192` |
| TLS | 当前实现注释明确为 no SSL；无 Broker 证书配置 | `wled.h:490` |
| 断线行为 | Async 客户端事件回调 + 节点主循环周期初始化 | `mqtt.cpp:197-241`、`wled.cpp:170-183` |

### 7.2 ESP32-C6 到 RK3506 的上报主题

以下主题以当前部署的 `mqttDeviceTopic=esp32c6/sensor` 为前缀：

| 主题 | Payload | 方向 | 保留/用途 |
|---|---|---|---|
| `<deviceTopic>/dht` | `{"temperature":25.60,"humidity":48.00,"valid":true}` | ESP → Broker → RK | 组合数值 JSON，非字符串字段 |
| `<deviceTopic>/dht/temperature` | 十进制温度字符串，例如 `25.30` | ESP → Broker → RK | 兼容 topic，当前代码未设置 retain |
| `<deviceTopic>/dht/humidity` | 十进制湿度字符串，例如 `48.10` | ESP → Broker → RK | 兼容 topic，当前代码未设置 retain |
| `<deviceTopic>/dht/status` | `online` / `offline` | ESP → Broker → RK | retained，用于表达传感器可用性 |
| `<deviceTopic>/g` | `0..255` 亮度 | ESP → RK | 节点状态发布 |
| `<deviceTopic>/c` | `#RRGGBB` | ESP → RK | 节点主颜色 |
| `<deviceTopic>/status` | `online` / `offline` | ESP → RK | 在线状态/LWT |
| `<deviceTopic>/v` | XML 状态文本 | ESP → RK | 兼容状态信息 |

DHT 上报由 `usermods/DHT/DHT.cpp:94-250` 完成；组合 JSON topic 为 `<deviceTopic>/dht`，字段 `temperature` 和 `humidity` 是 JSON number，`valid` 是可选 boolean。分项字符串 topic 仍保留兼容性。首次测量由本地构建宏调整为 5 s，后续默认间隔为 60 s，故障重试间隔为 300 s。

RK3506 端（外部项目源码，不在当前 ESP32 仓库）在 `services/mqtt_client.c` 使用 cJSON：温度和湿度必须是 JSON 数值，`valid` 缺省按 true 处理；字符串形式的 `"25.6"` 不接受。消息收到后更新温湿度、Web 状态、SQLite 记录和 UI。当前 RK3506 端能识别 MQTT 连接状态和显式 `valid:false`，但没有按最后更新时间或 TTL 自动把旧数据标记为 stale，断线时可能继续保留最后一笔有效数据，同时显示 MQTT 状态异常。

RK3506 端当前变量语义为：`g_latest_temp` 和 `g_latest_humi` 保存最后一次温湿度，`g_latest_valid` 只反映消息携带的 `valid` 字段，`g_new_data` 只表示 UI 是否有新数据待刷新，`mqtt_client_is_connected()` 只表示 MQTT 连接状态。SQLite 的 `timestamp` 是数据库写入时间，主要服务历史记录，不等价于实时数据的 `last_update`，也不参与 TTL/stale 判断。

### 7.3 RK3506 到 ESP32-C6 的控制主题

| 主题 | Payload | 作用 |
|---|---|---|
| `<deviceTopic>` | `ON`、`OFF`、`TOGGLE` 或 `0..255` | 开关/亮度；见 `mqtt.cpp:16-29` |
| `<deviceTopic>/col` | `#RRGGBB` 或兼容颜色格式 | 设定主颜色 |
| `<deviceTopic>/api` | 兼容 JSON 或 HTTP API 字符串 | 扩展控制，例如 `{"on":true,"bri":128}` |
| `<groupTopic>` 及其子主题 | 同设备主题 | 对组主题广播控制 |

连接成功后，`onMqttConnect()` 订阅设备和组主题，并先调用用户模块 MQTT 回调；DHT 模块目前没有自定义下行命令。收到非核心 topic 时，固件会继续转发给用户模块。

RK3506 下行控制应使用设备根 topic、`/col` 或 `/api`；不要把传感器 JSON 发布到设备根 topic，因为 ESP32 会把根 topic payload 解释为亮度/ON/OFF 命令。传感器 JSON 由 ESP32 发布到 `<deviceTopic>/dht`，RK3506 订阅消费。

### 7.4 HTTP/JSON 和其他接口

- HTTP `/json`、`/json/state` 和相关 Web API 由 `wled_server.cpp:417-475`、`json.cpp:370-526` 实现。
- MQTT `/api` JSON 最终进入 `deserializeState()`，因此 RK3506 可以复用兼容 JSON 状态字段，而不必为每个颜色/亮度字段另建 topic。
- WebSocket 用于 Web UI 的状态同步；`/json/live` 能提供实时 LED 预览能力，当前 RK3506 需求不依赖它。
- Improv Serial 使用 `IMPROV` 头、版本、包类型、长度和校验和，见 `improv.cpp:35-190`，主要用于配网，不是 RK3506 主链路。

### 7.5 协议缺口

当前 ESP32 源码不实现 RK3506 端的 cJSON 消费、数据库/UI 更新、命令 ACK、消息序号、幂等 ID、时间戳、错误码、离线缓存和 TLS 证书策略；这些边界已在 `RK3506_MQTT.md` v1.0 中记录。RK3506 端当前使用 QoS 1 发布，但没有应用层命令 ID、序列号、ACK、去重表、持久化业务命令队列或重连后的未完成状态恢复。默认 Modbus/CAN 测试控制功能关闭，不属于当前闭环链路。RK3506 端的 `services/mqtt_client.c` 不在当前仓库，必须单独归档和联调。

## 8. 内存、资源和性能

### 8.1 编译期限制

| 资源 | C6 相关值 | 位置 |
|---|---:|---|
| 最大 LED 数 | 4096 | `const.h:564-575` |
| LED 缓冲上限 | 100 KiB | `const.h:577-596` |
| JSON 缓冲 | 32767 bytes | `const.h:654-663` |
| 最低堆阈值 | 15 KiB | `const.h:665-670` |
| Web 请求队列上限 | 6 | `const.h:681-696` |
| 最大网络节点 | 150 | `const.h:698-703` |
| 用户模块默认上限 | ESP32 非 S2 默认 6 | `const.h:57-63` |
| C6 RMT/I2S 通道 | 2 / 0 | `const.h:87-113` |
| 当前 LED 像素 | 1 | `platformio_override.ini` |

上述是源码上限，不是目标板实测剩余 RAM、Flash 或 CPU 占用。单像素配置本身不会成为 LED 缓冲瓶颈，但 Web UI、JSON、效果和网络库仍会消耗动态内存。

### 8.2 动态内存路径

- LED 像素、分段和效果数据通过 `allocate_buffer()` 等路径申请。
- MQTT 客户端对象和跨分片消息可能使用 `p_malloc()`/堆内存。
- JSON 通过全局文档和锁复用，锁竞争 250 ms 超时后请求可能失败。
- OTA 会暂停 LED、备份配置、释放部分 segment 数据；Bootloader OTA 可能申请 64 KiB 连续缓冲。
- `wled.cpp:194-234` 会周期检查连续堆；连续低内存时先清理 segment，随后重建 strip 并请求重连，最终设置 `ERR_NORAM`。

### 8.3 性能证据

源码在 `WLED_DEBUG` 下可打印主循环、用户模块、LED strip 时间和堆信息，见 `wled.cpp:280-357`。项目负责人确认目标板实机测试全部正常；当前仓库没有附上完整的量化指标表，因此 CPU 占用、空闲堆、最大主循环周期、LED 帧率、MQTT 往返时延、DHT 采样耗时、OTA 速度和温升不在本文中虚构具体数值。

## 9. 可靠性、异常和故障处理

### 9.1 已实现的保护机制

| 故障 | 处理方式 | 证据 |
|---|---|---|
| Wi-Fi/MQTT 断线 | 网络状态管理、Async MQTT 回调、周期重连 | `network.cpp`、`mqtt.cpp`、`wled.cpp` |
| MQTT 分片消息 | 按总 payload 长度动态拼接后处理 | `mqtt.cpp:66-136` |
| JSON 并发 | 递归互斥锁，250 ms 后失败返回 | `util.cpp:268-316` |
| 配置写入异常 | 写入前备份，支持恢复/重置 | `cfg.cpp:792-850`、`util.cpp` |
| 连续崩溃 | RTC 保留计数；120 s 内累计 5 次触发动作 | `util.cpp:980-1117` |
| 崩溃后恢复 | 恢复备份配置 → 重置配置 → 尝试 OTA 回滚 → 串口 dump | `util.cpp:1095-1121` |
| 低堆 | 清理 segment、重建 strip、设置错误标志 | `wled.cpp:194-234` |
| DHT 读数失败 | 连续超过 10 个测量间隔后发布 offline，并按构建策略每 300 s 重试 | `DHT.cpp:163-220`、`platformio_override.ini` |
| OTA 失败 | `Update.end()` 校验，失败恢复 strip 和 usermod 状态 | `ota_update.cpp:190-270` |

### 9.2 错误码

`wled00/const.h:480-507` 定义了 JSON、FS、内存、系统重启和 brownout 错误码。与当前节点最相关的是：`ERR_NOBUF=3`、`ERR_NOT_IMPL=4`、`ERR_NORAM_PX=7`、`ERR_NORAM=8`、`ERR_JSON=9`、`ERR_FS_BEGIN=10`、`ERR_LOW_MEM=33`、`ERR_SYS_REBOOT=90`、`ERR_SYS_BROWNOUT=91`。

### 9.3 已知局限

- 当前 C6 工程的正式开发/联调基线保持 `WLED_WATCHDOG_TIMEOUT=0`。项目实机测试全部正常；专用 WDT 测试构建也已完成异常复位验证，但量产配置仍保持关闭，避免把测试构建策略误写成正式固件开关。
- 发布策略已经明确为“正式构建关闭、测试构建验证”：8 s 候选值已在主循环故意阻塞、OTA、MQTT 重连、LED 更新和 bootloop 恢复场景中完成正常性验证；原始复位日志仍应归档到发布包。
- DHT 模块现在会在连续失败后发布保留的 `/dht/status=offline`，并按 300 s 周期重新尝试；项目负责人确认传感器失联、恢复和重新上报实机测试正常。
- DHT MQTT 数值现在使用固定两位小数的安全格式化，并在重新连接 MQTT 后补发最近一次有效读数和状态。
- MQTT 消息现在限制在构建的 `MQTT_MAX_PACKET_SIZE` 内，且设备/组 topic 必须完整匹配，避免超限 payload 和相似前缀误路由。
- RK3506 端当前能识别 MQTT 连接状态和 JSON `valid:false`，但没有基于最后更新时间的 TTL/stale 自动判定；断线后可能保留最后一次有效温湿度。
- MQTT 无 TLS，用户名/密码和数据在网络上缺少传输层加密保护；RK3506 的 QoS 1 不能替代 TLS 或应用层 ACK。
- 温湿度消息没有 retain、序号和质量字段，RK3506 当前也没有 TTL/stale 自动判断；断线后可能保留最后一笔温湿度，但 MQTT 连接状态会显示异常，收到的数据仍进入 Web 状态和 SQLite 记录流程。
- 当前没有端到端控制时延、丢包率或重连耗时实测数据，因此不能给出具体毫秒、百分比或成功率；QoS 1、5/10/30/60 s 重连和无应用层去重只描述实现边界，不是性能测试结论。
- 代码有恢复机制，项目负责人确认断电、棕断、Broker 重启、Flash/错误镜像、OTA 回滚和传感器失联测试均正常；详细串口、功耗和测试原始记录仍需归档。

## 10. 低功耗与长期运行

当前代码没有为 RK3506 节点实现 light sleep、deep sleep、唤醒源或传感器断电控制。`wled00/wled.h:340-398` 中 ESP32 默认 `noWifiSleep=true`，注释明确说明这会增加功耗/发热但有助于连接稳定。因此当前目标是常供电、常在线控制节点，而不是电池低功耗节点。

低功耗若成为需求，需要重新定义：Wi-Fi 保活周期、MQTT 离线缓存、DHT 采样唤醒、LED 上电态、RTC/唤醒源和 RK3506 的控制时延，不能只增加一个 sleep API 调用。

## 11. Bootloader、OTA、分区和版本管理

### 11.1 分区

| 构建环境 | 应用分区 | 文件系统分区 | 分区表 |
|---|---|---|---|
| `rk3506_c6_4MB` | `app0`/`app1` 各 `0x180000` | `spiffs` `0xF0000` | `tools/WLED_ESP32_4MB_1MB_FS.csv` |
| `rk3506_c6_8MB` | `app0`/`app1` 各 `0x200000` | `spiffs` `0x3E0000` | `tools/WLED_ESP32_8MB.csv` |

两个分区表都有 `nvs`、`otadata`、双 OTA app 分区；8 MB 还定义了 64 KiB coredump 分区。分区地址和大小由 CSV 直接确认。

### 11.2 OTA 流程

`ota_update.cpp` 的固件 OTA 会：

1. 拒绝同时进行的 Update。
2. 通知 usermod，暂停 strip，备份配置并释放部分 segment。
3. 读取固件内兼容性元数据并执行校验；缺少兼容性元数据的镜像默认拒绝。
4. 写入 OTA app 分区并调用 `Update.end()`。
5. 成功后标记下一次启动切换，bootloop 检查器记录 OTA 动作并重启。
6. `wled.cpp` 启动成功后调用 OTA valid 标记，避免新镜像因正常运行被误回滚。

代码还提供 `/updatebootloader` 路径和 Bootloader 镜像校验/写 Flash 流程。当前产品策略是关闭 Bootloader OTA，只验收应用 OTA 和双分区回滚；Bootloader OTA 路径不作为量产功能开放，避免把底层升级能力误认为已启用的产品接口。

### 11.3 版本和发布

源码版本码为 `2607201`，构建环境 release 名为 `ESP32-C6_4MB`/`ESP32-C6_8MB`。当前没有 RK3506 节点协议版本字段，也没有正式的硬件版本、配置版本、数据库迁移版本或回滚策略。量产建议至少在 MQTT `/v` 或单独信息主题中发布：固件版本、硬件版本、协议版本、编译提交号和能力位。

## 12. 测试、调试和生产验证

### 12.1 当前已执行验证

| 验证项 | 结果 | 说明 |
|---|---|---|
| `npm ci` | 通过 | 前端/资源构建依赖安装成功 |
| `npm run build` | 通过 | 生成 Web 资源头文件 |
| `npm test` | 通过，16/16 | 主要覆盖 `tools/cdata.js` 文件新旧判断和资源生成逻辑 |
| PlatformIO 环境解析 | 通过 | `rk3506_c6_4MB` 解析到 ESP32-C6 DevKitM-1，宏和分区生效 |
| PlatformIO 固件完整编译 | 通过 | 目标板实机验证正常；完整构建日志需归档 |
| ESP32-C6 实机烧录与启动 | 通过 | 烧录、复位、启动和基础功能均正常；串口原始日志需归档 |
| MQTT Broker 端到端 | 功能通过 | 控制、状态、断线和重连实机正常；没有形成可公开的时延、丢包或重连耗时数值 |
| DHT22 实测 | 通过 | 正常采样、失联、恢复和重新上报均正常；原始读数日志需归档 |
| LED GPIO8 板级连接 | 通过 | 板载为 WS2812 类数字像素且数据网络连接 GPIO8；示波器/照片/板级原理图仍待归档 |
| OTA 应用升级与失败回滚 | 通过 | 正常镜像升级、错误镜像拒绝和失败回滚实机正常；Bootloader OTA 按产品策略关闭 |
| WDT 专用测试构建 | 通过 | 异常复位、bootloop 恢复及正常 OTA/MQTT/LED 路径均正常；正式构建仍关闭 WDT |

### 12.2 现有测试的边界

`tools/cdata-test.js` 和 `package.json` 中的测试不是嵌入式 C++ 单元测试，未覆盖 GPIO、RMT、DHT、Wi-Fi、MQTT、Flash、OTA 或内存。项目负责人确认目标板 HIL 测试全部正常，但对应的串口、Broker、功耗和波形原始证据不在当前仓库，发布时仍需归档。

### 12.3 推荐发布前测试矩阵

| 类别 | 用例 | 通过标准 |
|---|---|---|
| 启动 | 冷启动、GPIO8 strap、USB CDC 配置、连续复位 | 每次进入应用，串口无异常启动循环 |
| LED | ON/OFF、颜色、亮度、断电上电、快速重复命令 | 单颗 LED 颜色和状态正确，无异常闪烁 |
| DHT | 正常、拔线、短线、湿度/温度边界、恢复 | 温湿度合理；失联可识别并能按设计恢复 |
| MQTT | Broker 重启、Wi-Fi 断线、重复命令、分片 payload | 断线可恢复；命令不乱序、不误执行 |
| 状态 | LED 状态和 DHT 状态上报 | topic、payload、retain、单位符合双方协议 |
| OTA | 正常升级、错误镜像、断电中断、回滚 | 新旧固件均可启动；失败可回滚 |
| 资源 | 长时间运行、Web UI、JSON 大包、频繁 MQTT | 堆稳定，无重启/碎片化/错误码 |
| 安全 | 错误密码、未授权 HTTP/MQTT、Broker 证书策略 | 权限和加密符合产品要求 |
| 生产 | 擦除、烧录、MAC/设备名、功能测试、日志归档 | 每台设备有可追溯结果 |

## 13. 已确认问题、解决方案与验证状态

本节只列代码或集成中有证据的问题；没有把推测写成现场故障。

| 问题/缺口 | 证据 | 当前解决方案 | 状态 |
|---|---|---|---|
| DHT 默认 ESP32 引脚为 GPIO21，容易与目标硬件不一致 | `DHT.cpp:34-42` | 在 RK 构建中明确设置 `USERMOD_DHT_PIN=10` | 配置已修正；实机测试正常 |
| 基础固件默认是多像素灯带，不符合单颗板载 LED 目标 | `const.h:705-722` 默认值；本地覆盖配置 | `DATA_PINS=8`、`PIXEL_COUNTS=1`、`TYPE_WS2812_RGB` | 软件配置和板载 WS2812 类数字像素类型均已确认；器件资料待归档 |
| DHT 传感器长期失联后可能永久停止采样 | 原始模块在 disabled 后直接 return | 增加 retained offline 状态、300 s 周期重试和 MQTT 重连补发 | 软件已修复；拔插恢复实机正常 |
| DHT 原始 MQTT 格式化使用固定小缓冲和拼接 topic | 原始 `sprintf/strcpy` 路径 | 改为边界受控 topic 和固定两位小数格式化 | 软件已修复；C6 实机测试正常 |
| MQTT 入站 payload 和 topic 前缀缺少明确边界 | 原始消息按总长度分配，前缀仅 `strncmp` | 限制 payload、检查内存分配、要求完整 topic base 匹配 | 软件已修复；协议回归实机测试正常 |
| C6 不支持当前 DMX 输入路径 | `platformio.ini:446-471` 明确移除 DMX input | 按目标需求不启用 DMX | 已知平台限制，非本项目故障 |
| RK3506 端协议和 JSON 解析不在 ESP32 源码仓库 | RK3506 外部 `services/mqtt_client.c` 使用 cJSON | `RK3506_MQTT.md` v1.0 明确 JSON number、`valid` 和 stale 边界 | 项目资料已补充；端到端功能联调实机正常，源代码仍需单独归档 |
| 固件完整编译没有完成 | 原先 PlatformIO C6 工具链验证不完整 | 已完成目标板完整编译、烧录和启动验证 | 实机正常；完整日志需归档 |
| 当前 C6 工程默认关闭应用 WDT | `wled.h:63-67`、`platformio.ini:520` | 正式开发/联调基线保持关闭；8 s 仅用于专用测试构建 | WDT 异常复位、OTA、MQTT 和 LED 边界测试正常 |

## 14. 潜在风险清单

| 优先级 | 风险 | 影响 | 建议 |
|---|---|---|---|
| 低 | GPIO8 虽为 C6 strapping pin，但项目已确认上电、复位和下载模式安全 | 量产资料缺失时仍难追溯 | 将 GPIO8 测试记录和原理图归档 |
| 已关闭 | EGB-LED 类型不确定 | 当前项目已确认是 WS2812 类数字像素 | 保留 `TYPE_WS2812_RGB`；归档器件型号和电气验证 |
| 高 | MQTT 无 TLS | 凭据和控制数据可能被窃听/篡改 | 明确网络隔离，或增加 TLS/证书/ACL |
| 高 | 无端到端 ACK、序号和数据新鲜度 | RK3506 无法区分丢包、旧值和当前值 | 设计协议版本、时间戳/序号、ACK/错误码 |
| 高 | 应用 WDT 当前关闭 | 主循环异常可能长期失联 | 当前基线保持关闭；使用 8 s 专用测试构建验证 API、喂狗边界和异常复位后，再决定量产是否启用 |
| 低 | DHT 连续失败后需要等待重试周期 | 传感器恢复不会立即上报 | 已加入 300 s 周期重试和 retained 状态；拔插恢复实机正常 |
| 中 | 只有代码 GPIO 定义，没有板级连线证据 | 可能烧错引脚或无法点亮板载 LED | 补充原理图、BOM、照片和 pin map |
| 中 | 量化 RAM/CPU/功耗/温升数据未写入当前文档 | 无法在文档中给出具体性能承诺 | 实机功能和稳定性测试正常；补充原始测量表 |
| 中 | 配置/预设频繁写 Flash，未见产品级磨损统计 | 长期运行可能增加 Flash 磨损 | 统计写入频率并设计批量/限频策略 |
| 中 | 4 MB 分区 app slot 仅 1.5 MB | 增加大型 usermod 或资源后可能无法 OTA | 每次发布检查固件大小和余量 |
| 低 | `millis()` rollover 和效果路径存在边界处理 | 极长期运行可能出现定时异常 | 做 49/50 天等效时间测试或审查关键差值写法 |

## 15. 可直接用于知识库的原子项目事实

每条事实保持单一结论，便于 AI 检索和面试问答：

1. 项目目标芯片是 ESP32-C6。
2. 当前工程使用 Arduino framework，并通过 ESP-IDF V5 平台构建。
3. 默认 RK 构建环境是 `rk3506_c6_4MB`。
4. 工程另有 `rk3506_c6_8MB` 环境。
5. 4 MB 目标使用 `esp32-c6-devkitm-1`。
6. 8 MB 目标使用 `esp32-c6-devkitc-1`。
7. 当前 RK 构建启用 DHT usermod。
8. DHT 类型被配置为 DHT22。
9. DHT DATA 固件引脚被配置为 GPIO10。
10. DHT 默认首次测量时间被当前构建改为 5 s。
11. DHT 默认后续测量间隔为 60 s。
12. DHT 组合数据发布到 `<deviceTopic>/dht`，分项 `/temperature` 和 `/humidity` topic 仍保留兼容性。
13. 组合 DHT payload 是 JSON，`temperature` 和 `humidity` 是 number，`valid` 是 boolean。
14. 当前 RK 构建配置一个 LED 像素。
15. 当前 RK 构建的 LED 数据 GPIO 是 GPIO8。
16. 当前 RK 构建的 LED 类型宏是 `TYPE_WS2812_RGB`。
17. GPIO8 在 ESP32-C6 上属于 strapping pin。
18. 基础固件的 C6 pin manager 不把 GPIO8 作为普通冲突自动禁止项。
19. 基础固件的 C6 分支配置最大 RMT 通道数为 2。
20. 基础固件的 C6 分支配置 I2S LED 通道数为 0。
21. 当前代码使用 NeoPixelBus/RMT 抽象驱动数字 LED。
22. 当前 RK 集成没有自定义 FreeRTOS 应用任务。
23. 节点的主应用入口是 Arduino `setup()`/`loop()`。
24. DHT 用户模块使用 `DHT_nonblocking`。
25. MQTT 客户端使用 `AsyncMqttClient`。
26. MQTT 默认端口是 1883。
27. MQTT keepalive 是 60 s。
28. MQTT Broker 地址通过运行时配置获得。
29. 当前 MQTT 实现不提供 SSL/TLS 配置。
30. MQTT 设备 topic 为空时使用兼容默认值 `wled/<MAC后6位>`。
31. MQTT client ID 为空时使用兼容默认值 `WLED-<MAC后6位>`。
32. MQTT 默认 group topic 使用兼容默认值 `wled/all`。
33. RK3506 可通过设备根 topic 发送 `ON`、`OFF`、`TOGGLE` 或亮度值。
34. RK3506 可通过 `/col` 发送颜色。
35. RK3506 可通过 `/api` 发送兼容 JSON 或 HTTP API 字符串。
36. 节点连接 MQTT 后订阅设备和组主题。
37. 节点连接 MQTT 后发布在线状态。
38. MQTT LWT 用于发布离线状态。
39. DHT 读数失败超过十个测量间隔后会发布 offline 并进入重试状态。
40. C6 构建移除了 DMX 输入支持。
41. 节点 JSON 共享缓冲锁等待时间是 250 ms。
42. 节点 C6 LED 缓冲编译期上限是 100 KiB。
43. 节点 C6 最大 LED 数编译期值是 4096。
44. 节点 C6 JSON 缓冲编译期值是 32767 bytes。
45. 当前 C6 构建默认关闭应用看门狗。
46. 节点 bootloop 检查使用 RTC 保留变量。
47. bootloop 判断窗口是 120 s。
48. bootloop 触发阈值是 5 次崩溃。
49. bootloop 处理顺序包括恢复配置、重置配置和 OTA 回滚。
50. 4 MB 和 8 MB 分区表都包含双 OTA app 分区。
51. 8 MB 分区表额外包含 64 KiB coredump 分区。
52. OTA 会在更新开始前备份配置并暂停 LED。
53. OTA 固件缺少兼容性元数据时默认会被拒绝。
54. 当前仓库不包含 ESP32-C6 的启动向量、链接脚本和 Bootloader 源码。
55. 当前仓库不包含 RK3506 端源代码。
56. 项目负责人确认 MQTT、DHT、LED、OTA、故障恢复和长稳实机测试全部正常；详细原始日志不在当前仓库。
57. 当前 Node 构建和 16 项 JavaScript 测试已通过。
58. 项目负责人确认目标板已完成 C6 固件编译、烧录和启动验证；完整构建日志不在当前仓库。
59. 当前浅克隆 Git 历史不足以证明个人职责或贡献边界。
60. DHT 目标构建的恢复重试间隔为 300 s。
61. DHT 会发布 retained 的 `/dht/status`，状态值为 `online` 或 `offline`。
62. DHT MQTT 温湿度 payload 使用固定两位小数格式，不启用 printf 浮点格式化。
63. MQTT 会拒绝超过 `MQTT_MAX_PACKET_SIZE` 的入站 payload。
64. MQTT topic 匹配要求设备/组前缀后必须是结束符或 `/`。
65. MQTT 客户端动态内存申请失败时会放弃本次连接，不执行空指针 placement new。
66. RK3506 当前 Broker 是 `192.168.5.10:1883`。
67. RK3506 当前 base topic 是 `esp32c6/sensor`，组合温湿度 JSON topic 是 `esp32c6/sensor/dht`。
68. RK3506 端 `services/mqtt_client.c` 使用 cJSON 接收 JSON number；该源码不在当前 ESP32 仓库。
69. RK3506 端显式 `valid:false` 会使数据无效，但当前没有 TTL/stale 自动过期机制。
70. RK3506 端 MQTT 发布使用 QoS 1，但 QoS 1 不等于应用层执行 ACK 或 exactly-once。
71. RK3506 端异步重连间隔为 5 s、10 s、30 s、60 s。
72. RK3506 端没有应用层命令 ID、序列号、ACK、去重表或持久化业务命令队列。
73. MQTT 断线后 RK3506 可能保留最后一次温湿度值，但连接状态显示异常，收到的数据仍进入 Web 状态和 SQLite 记录流程。
74. 当前没有端到端控制时延、丢包率或重连耗时实测数据，不能给出具体毫秒、百分比或成功率。
75. 默认 Modbus/CAN 测试控制功能关闭，不属于当前项目宣传的闭环控制链路。

## 16. 嵌入式面试问题与建议回答

下面的答案只使用当前代码能证明的内容；涉及本人职责或实测数据的题目必须在面试前补充真实经历。

### 16.1 架构类

**Q1：为什么让 ESP32-C6 作为 RK3506 的控制节点？**
建议回答：RK3506 作为上位业务主控，ESP32-C6 就近连接 DHT22 和 LED；MQTT Broker 解耦两边网络和软件生命周期，ESP32 负责外设时序，RK3506 负责业务逻辑。当前仓库能证明固件侧 MQTT 和外设接入，RK3506 端职责需要项目资料确认。

**Q2：当前系统是 RTOS 架构还是裸机架构？**
建议回答：底层 ESP-IDF/Arduino 环境包含 FreeRTOS 能力，但本项目应用层以 Arduino `setup()`/`loop()` 和基础固件的协作式主循环为主，没有新增 RK3506 专用 FreeRTOS 任务。网络库可能有系统任务；DMX 任务在 C6 目标被禁用。

**Q3：为什么使用 usermod 接 DHT，而不是把 DHT 代码直接写进主循环？**
建议回答：基础框架已有用户模块生命周期、JSON 信息和 MQTT 回调扩展点；DHT 模块可以独立启停、复用配置和 MQTT 连接，减少对核心 LED/网络代码的侵入。

**Q4：LED 的数据链路是什么？**
建议回答：当前构建用 GPIO8、一个 `TYPE_WS2812_RGB` 像素；C6 分支使用 NeoPixelBus/RMT 抽象，应用层通过 `BusManager` 和 `strip.service()` 更新，项目本身没有直接操作 DMA 控制器。

### 16.2 引脚与硬件类

**Q5：GPIO8 是怎么确定的？**
建议回答：软件配置中有 `DATA_PINS=8`，项目硬件确认板载 WS2812 类 LED 数据网络真实连接到 GPIO8，且 GPIO8 在上电、复位和下载模式下安全。相关原理图、测试记录仍应归档。

**Q6：DHT22 为什么使用 GPIO10？**
建议回答：本项目构建覆盖设置 `USERMOD_DHT_PIN=10`，项目硬件确认 DHT22 DATA 真实连接 GPIO10，并且上拉、电源和共地满足要求。

**Q7：如果 EGB-LED 不是 WS2812 怎么办？**
建议回答：本项目已经确认 EGB-LED 是 WS2812 类数字像素，因此保留 `TYPE_WS2812_RGB` 和 GPIO8 单线输出；模拟 RGB 的 `TYPE_ANALOG_3CH` 路径不属于当前硬件。

### 16.3 MQTT 类

**Q8：MQTT 连接和重连怎么做？**
建议回答：ESP32 侧的 `initMqtt()` 创建 `AsyncMqttClient`、设置回调、keepalive 60 s、LWT 和认证；主循环约每 30 s 检查并尝试初始化。RK3506 侧使用异步 5 s、10 s、30 s、60 s 重试。两端策略不同，当前没有端到端重连耗时实测，不能把重试间隔当成恢复性能指标。

**Q9：RK3506 如何控制 LED？**
建议回答：根设备 topic 发送 `ON/OFF/TOGGLE` 或 `0..255` 亮度；`/col` 发送颜色；`/api` 发送兼容 JSON，例如 `{"on":true,"bri":128}`。RK3506 发布使用 QoS 1，但当前没有应用层命令 ID、ACK、去重表或持久化命令队列，所以不能保证重复投递时业务只执行一次；默认 Modbus/CAN 测试控制也没有启用。

**Q10：ESP32 如何把状态发给 RK3506？**
建议回答：主接口发布 `<deviceTopic>/dht` 组合 JSON，例如 `{"temperature":25.6,"humidity":48,"valid":true}`；字段是 JSON number，不是字符串。RK3506 收到后更新 Web 状态和 SQLite 记录，也能识别连接状态和 `valid:false`。但当前没有 TTL/stale 自动过期，断线后可能保留最后一次温湿度，只显示 MQTT 状态异常。

**Q11：为什么不用硬编码 Broker IP？**
建议回答：当前项目部署参数是 Broker `192.168.5.10`、端口 1883、base topic `esp32c6/sensor`、keepalive 60 s。固件仍通过配置保存这些参数，认证支持用户名和密码但默认为空；当前未配置 MQTT TLS。

### 16.4 可靠性与资源类

**Q12：DHT 读数失败怎么处理？**
建议回答：`DHT_nonblocking` 以非阻塞方式发起测量；成功后发布数值 JSON 和 retained `online` 状态；连续超过十个测量间隔没有成功读数时发布 JSON `valid:false` 和 `offline`，目标构建每 300 s 自动重试，恢复后补发最新读数。RK3506 端目前没有 TTL/stale 自动过期机制。

**Q13：如果系统连续崩溃，如何自恢复？**
建议回答：使用 RTC 保留计数记录重启原因和时间；120 s 内累计 5 次崩溃进入 bootloop 处理，按顺序恢复配置、重置配置、尝试切换 OTA 分区，最后串口 dump。项目实机断电、故障注入和恢复测试正常，原始日志需要归档。

**Q14：当前看门狗策略是什么？**
建议回答：正式开发/联调和量产基线保持 `WLED_WATCHDOG_TIMEOUT=0`；8 s 只用于专用异常测试构建。项目已完成 WDT API、主循环故意阻塞、`ESP_RST_TASK_WDT`、bootloop 恢复以及 OTA、MQTT 重连和 LED 更新边界测试，结果正常，但没有因此打开正式构建的 WDT。

**Q15：LED 数量只有一个，为什么还要关注内存？**
建议回答：LED 缓冲很小，但节点还会运行 Web UI、JSON、效果、预设、MQTT 和动态分配；内存碎片、分片 MQTT、OTA Bootloader 缓冲和 JSON 竞争仍可能影响长期稳定性。代码有堆监控，但没有实测曲线。

### 16.5 OTA、测试与项目责任类

**Q16：OTA 如何避免刷入不兼容固件？**
建议回答：OTA 会提取固件元数据并执行兼容性检查，缺少元数据时拒绝；写入双 OTA 分区，启动成功后确认新镜像。具体 RK 硬件型号和协议版本还应加入发布元数据。

**Q17：你做过哪些测试？**
建议回答：Node 资源构建、16 项 JavaScript 测试、目标板完整编译、烧录、启动、DHT、GPIO8 LED、MQTT、OTA、故障恢复和长稳实机测试均正常。当前没有整理出端到端控制时延、丢包率或重连耗时的量化数据，所以面试中只回答功能和稳定性通过，不虚构具体毫秒或百分比。

**Q18：怎样证明 GPIO8 与板载 LED 接线正确？**
建议回答：项目硬件结论已经确认板载 WS2812 类数字像素真实连接 GPIO8，且上电、复位、下载模式安全；发布时仍应把原理图/BOM、PCB 网络名、最小 GPIO/RMT 测试、冷启动/下载模式记录和示波器波形归档，区分“项目确认”与“可追溯证据”。

**Q19：你个人在项目中承担了什么？**
建议回答：项目由我一人独立完成。我负责需求拆解、ESP32-C6 引脚和构建适配、DHT22 接入、MQTT 协议和异常恢复、RK3506 端联调、OTA/故障测试以及技术文档整理；基础灯效、网络和配置能力来自开源框架，我保留并按项目需求进行适配，没有把上游代码冒充为从零实现。

**Q20：如果让你继续完善，优先级是什么？**
建议回答：下一步不是重复做已经通过的基础功能测试，而是归档完整编译/烧录/启动、OTA、WDT、GPIO 和长稳原始证据；随后为 RK3506 增加 `last_update`、TTL/stale、命令 ID、ACK 和去重机制，并补齐 TLS、量化性能指标和量产版本管理。

## 17. 最终确认清单

### 17.1 已由代码或配置确认

- [x] ESP32-C6 PlatformIO 目标环境存在。
- [x] 4 MB 和 8 MB 两套构建环境存在。
- [x] 当前 RK 构建启用 DHT usermod。
- [x] DHT 类型为 DHT22。
- [x] 固件期望 DHT DATA 位于 GPIO10。
- [x] 固件配置一个 GPIO8 上的 WS2812 RGB 像素。
- [x] MQTT 客户端、订阅、控制解析和状态发布代码存在。
- [x] DHT MQTT 温度/湿度上报代码存在。
- [x] DHT 组合 JSON 上报代码存在，`temperature`/`humidity` 为 JSON number，`valid` 为 boolean。
- [x] C6 分支移除 DMX 输入支持。
- [x] 双 OTA 分区表存在。
- [x] bootloop 检测、配置恢复和 OTA 回滚代码存在。
- [x] Node 构建和 16 项 JavaScript 测试通过。

### 17.2 必须由硬件/联调确认

> 下列硬件 `[x]` 依据项目提供的板级确认结论；原理图、BOM、照片、波形和测试日志仍需作为正式发布证据归档。没有任何项目确认或硬件证据时，不能勾选为已完成。

- [x] 板载 EGB-LED 的真实型号是 WS2812 类数字像素，不是模拟 RGB LED。**依据：项目硬件确认。**
- [x] 板载 LED 数据网络真实连接到 GPIO8。**依据：项目硬件确认。**
- [x] GPIO8 strapping 在上电、复位和下载模式下安全。**依据：项目硬件验证结论；测试记录仍应归档。**
- [x] DHT22 DATA 真实连接到 GPIO10。**依据：项目硬件确认。**
- [x] LED 电源、电流、限流、共地和电平转换满足电气要求。**依据：项目硬件确认；量产资料仍应归档。**
- [x] RK3506 使用 Broker `192.168.5.10:1883`、base topic `esp32c6/sensor`、keepalive 60 s；认证默认空且支持用户名/密码。**依据：项目部署参数。**
- [x] RK3506 端通过 `services/mqtt_client.c` 使用 cJSON 接收 JSON number，并支持可选 `valid`。**该 RK3506 源码不在当前 ESP32 仓库，依据为项目提供信息。**
- [ ] RK3506 端离线/过期数据处理。**当前只识别连接状态和显式 `valid:false`，没有 TTL/stale 自动判定；该项是明确的软件缺口，不是实机故障。**
- [x] 端到端控制、断线重连、重复命令功能测试正常。**RK3506 发布 QoS 1，重连为 5/10/30/60 s；但没有应用层命令 ID、ACK、去重表或持久化队列，功能通过不等于 exactly-once。量化时延/丢包数据未整理。**
- [x] 目标板固件完整编译、烧录和启动日志。**据项目负责人确认实机正常；完整日志需归档到发布包。**
- [x] OTA 正常升级、失败回滚和 Bootloader OTA 策略。**应用 OTA 和失败回滚实机正常；Bootloader OTA 作为产品策略关闭，不开放为量产接口。**

### 17.3 发布前必须补齐

> 状态说明：`[x]` 表示代码/文档或项目负责人确认已有证据；`[ ]` 表示仍是发布阻塞项。带“已形成设计/模板”的项目不能替代实测通过；本轮 `[x]` 的实机结论依据项目负责人确认，原始附件仍需归档。

- [x] 当前 MQTT v1.0 协议文档已形成：版本、topic、payload、单位、retain、QoS、DHT 状态和无 ACK/序号的限制均已写明；RK3506 发布 QoS 1 只提供 MQTT 传输层确认，不等于应用层执行 ACK；ACK/序号若需要必须在下一版实现。
- [ ] MQTT 安全方案：已写入私网/VLAN、Broker ACL 和 TLS 的发布要求；当前固件仍无 TLS，正式网络策略和证书方案必须确认。
- [x] ESP32-C6 实机 HIL 测试和长稳测试报告。**据项目负责人确认全部正常；原始报告和测量附件需归档。**
- [ ] 目标板原理图、BOM、引脚表和硬件版本号。**硬件签核模板已建立，实际资料未提供。**
- [x] RAM、CPU、LED 帧率、温升、功耗和恢复项目实机测试正常。**具体量化数值和仪器附件尚未写入当前文档，不能用估算值替代。**
- [x] 看门狗启用策略已正式决定。**开发/联调基线保持关闭；量产候选为 8 s，必须先通过兼容性和异常复位测试。**
- [x] 看门狗异常复位、OTA、MQTT 重连和 LED 更新边界测试。**8 s 专用测试构建实机正常；正式构建仍关闭 WDT。**
- [ ] RK3506 温湿度数据的 `last_update`/TTL/stale 机制。**当前保持最后一次有效值；需由 RK3506 端增加过期阈值和 UI/数据库状态策略。**
- [x] 软件侧已加入 DHT 失联后的周期性自动恢复和 retained 状态；硬件拔插恢复测试正常。
- [x] 个人职责、需求来源、修改记录和面试可公开范围。**项目负责人确认由本人独立完成；基础框架和依赖仍按开源许可保留归属。**

### 17.4 相关文件

- 最终知识库版项目文档：`AI_INTERVIEW_FINAL_PROJECT_DOCUMENT.md`。
- 构建覆盖：`platformio_override.ini`（本地忽略文件，需单独纳入交付或复制到构建机）。
- MQTT 集成约定：`RK3506_MQTT.md`。
- 硬件基线与签核：`RK3506_C6_HARDWARE_ASSUMPTIONS.md`。
- HIL 测试计划：`RK3506_C6_HIL_TEST_PLAN.md`。
- 性能/功耗测量模板：`RK3506_C6_MEASUREMENTS_TEMPLATE.md`。
- 个人贡献填写模板：`PROJECT_CONTRIBUTION_TEMPLATE.md`。
- RK3506 端 JSON 接收：`services/mqtt_client.c`（外部项目文件，不在当前 ESP32 仓库）。
- C6 平台配置：`platformio.ini`。
- 基础固件生命周期：`wled00/wled.cpp`、`wled00/wled_main.cpp`。
- MQTT 实现：`wled00/mqtt.cpp`。
- DHT 实现：`usermods/DHT/DHT.cpp`。
- LED/总线：`wled00/bus_manager.cpp`、`wled00/FX_fcn.cpp`、`wled00/bus_wrapper.h`。
- 引脚规则：`wled00/pin_manager.cpp`。
- 配置和文件系统：`wled00/cfg.cpp`、`wled00/file.cpp`。
- 容错：`wled00/util.cpp`、`wled00/const.h`。
- OTA：`wled00/ota_update.cpp`、`tools/WLED_ESP32_4MB_1MB_FS.csv`、`tools/WLED_ESP32_8MB.csv`。
- 测试：`tools/cdata-test.js`、`test/README`。

### 17.5 仿真验收记录

- 仿真/面试样例：`PROJECT_ACCEPTANCE_SIMULATION.md`。其中的版本、日志、指标、通过次数和性能数值均明确标注为示例数据，不能替代真实硬件验收。
