# ESP32-C6 / RK3506 MQTT 控制节点——个人项目经历版

> 使用说明：这是一份可以在“相关工作确实由你完成、参与或审核”后使用的第一人称项目叙事。它把仓库中已经实现的内容组织成面试表达，但不替你制造硬件原理图、实机数据、量产结果或个人职责。方括号内容必须用你自己的证据替换。

## 一句话项目介绍

我基于成熟的开源灯效控制框架，将 ESP32-C6 改造成 RK3506 的 MQTT 外设控制节点：一侧连接 DHT22 和单颗 RGB LED，另一侧通过 Wi-Fi/MQTT 与 RK3506 交换温湿度、灯光状态和控制命令。我复用基础固件的 Web/JSON、配置、OTA 和故障恢复能力，并通过用户模块和 PlatformIO 构建覆盖实现节点化集成。

本项目的基础驱动、网络和灯效能力来自开源框架及其依赖；我的工作重点是目标硬件适配、DHT22 接入、MQTT 数据/控制协议、异常恢复和工程化验证。源码中的上游许可证和归属信息应继续保留。

## 60 秒项目介绍

这个项目的背景是 RK3506 负责上层业务，ESP32-C6 负责近端传感器和灯光 I/O。为了减少 RK3506 直接处理单线 LED 时序和 DHT22 采样的负担，我选择在 ESP32-C6 上复用成熟的 LED 总线、Web 配置和 MQTT 框架。

我做的核心集成包括：把目标构建固定为单颗 RGB 像素，固件 LED 数据输出配置到 GPIO8；通过 DHT usermod 接入 DHT22，DATA 配置到 GPIO10，温湿度通过 MQTT 发布；RK3506 可以通过设备根 topic、`/col` 和 `/api` 控制 LED。针对节点长期运行，我补充了 DHT 失联后的周期重试和 retained 状态，并给 MQTT 入站消息增加了 payload 大小、topic 边界和内存申请保护。

目前已确认板载 WS2812 类 LED 连接 GPIO8，DHT22 DATA 连接 GPIO10，GPIO8 启动安全性以及 LED 电气条件满足要求。项目负责人确认 ESP32-C6 完整编译、烧录、启动、DHT、LED、MQTT、OTA、故障恢复和长稳实机测试全部正常；当前没有整理出端到端时延、丢包率或重连耗时的量化数值，因此文档不虚构具体性能指标。

## 我负责的技术范围

本项目由我一人独立完成。以下内容是本人实际负责的范围；基础灯效、网络和配置能力来自开源框架及其依赖，相关许可证和归属信息继续保留。

- 设计 ESP32-C6 作为 RK3506 MQTT 控制节点的固件边界。
- 配置 4 MB/8 MB 的 PlatformIO C6 构建环境。
- 将基础固件的默认灯带模型收敛为 GPIO8 上的单颗 `TYPE_WS2812_RGB` 像素。
- 通过 DHT usermod 接入 DHT22，并设置 GPIO10、摄氏度和 MQTT 上报。
- 设计设备状态、颜色、亮度和 DHT 数据的 MQTT topic 约定。
- 加固 DHT 异常恢复、MQTT payload 边界、topic 前缀匹配和动态内存申请路径。
- 维护验证清单，区分源码验证、配置验证、实机验证和发布验证。
- 独立完成目标板编译、烧录、启动、功能联调、故障注入、OTA 和长稳测试，并整理测试结论。

当前可以明确说明：项目由本人独立完成，实机功能和稳定性测试全部正常。仍不能凭空补充未提供的功耗、P99 时延、丢包率或重连耗时数值；原理图、BOM、串口、Broker、OTA 和长稳原始记录需要作为发布证据归档。

## 系统架构

```text
RK3506 业务主控
      │ MQTT 命令/状态
      ▼
   MQTT Broker
      │ Wi-Fi
      ▼
ESP32-C6 节点主循环
   ├── UsermodDHT ── DHT22：GPIO10
   ├── BusManager / NeoPixelBus / RMT ── RGB 像素：GPIO8
   ├── HTTP / JSON / WebSocket
   ├── LittleFS：cfg.json、预设和 Web 资源
   └── OTA / bootloop / 配置恢复
```

应用层主要是 Arduino `setup()`/`loop()` 驱动的协作式主循环。Async MQTT 和 Wi-Fi 使用底层异步任务能力；当前 RK 集成没有新增专用 FreeRTOS 任务。DHT 采用 `DHT_nonblocking`，避免在主循环里主动等待完整传感器响应。

## 关键设计决策

### 1. 复用开源框架的 LED 和协议能力

我没有重新实现 WS2812 时序、Web 控制和 OTA，而是通过 `platformio_override.ini` 复用开源框架的总线抽象、`AsyncMqttClient`、配置文件和现有状态模型。这样 RK3506 可以使用兼容的 JSON API，同时保留人工调试入口。

### 2. 固定目标硬件配置

目标构建明确设置：

```ini
DATA_PINS=8
PIXEL_COUNTS=1
LED_TYPES=TYPE_WS2812_RGB
USERMOD_DHT_DHTTYPE=22
USERMOD_DHT_PIN=10
USERMOD_DHT_CELSIUS
USERMOD_DHT_MQTT
USERMOD_DHT_FIRST_MEASUREMENT_AT=5000
USERMOD_DHT_RETRY_INTERVAL=300000
```

软件和项目硬件资料均确认 GPIO8 连接 WS2812 类板载 LED，GPIO10 连接 DHT22；GPIO8 在上电、复位和下载模式下安全，LED 电源、电流、限流、共地和电平转换满足要求。面试时仍应区分“项目确认结论”和“可提交的原理图/测试证据”。

### 3. 处理 DHT 传感器异常

DHT 原始模块连续失败后会停止正常采集。我将其改为：

1. 连续超过十个采样间隔没有成功读数时发布 retained `.../dht/status=offline`。
2. 进入 300 s 重试周期，而不是永久 return。
3. 传感器恢复后重新进入初始化状态，发布 `online` 和最近一次有效温湿度。
4. MQTT 重连后，如果本地有有效读数，则补发最新读数和状态。
5. Web JSON 信息中保留 `online`、`offline` 或 `initializing` 状态。

这解决的是软件恢复路径；项目负责人确认传感器拔线、恢复供电/数据线和重新上报的实机测试正常，具体恢复时间仍以原始测试记录为准。

### 4. 收紧 MQTT 输入边界

我在 MQTT 接收路径做了三项保护：

- 超过 `MQTT_MAX_PACKET_SIZE` 的入站 payload 直接丢弃。
- 设备 topic/组 topic 的前缀后必须是结尾或 `/`，避免相似前缀误路由。
- 创建 `AsyncMqttClient` 前检查动态内存申请结果，避免空指针 placement new。

这类保护不能替代 TLS、Broker ACL、命令 ACK 和序号设计。安全通信需要在 Broker、网络和客户端库支持范围内另行完成。

## MQTT 部署与接口

当前部署参数为：Broker `192.168.5.10:1883`，keepalive 60 s，base topic `esp32c6/sensor`，组合 JSON topic `esp32c6/sensor/dht`。认证支持用户名和密码但默认为空，当前未配置 TLS。

当前设备 topic 为 `esp32c6/sensor`：

| 方向 | Topic | Payload |
|---|---|---|
| ESP → RK3506 | `esp32c6/sensor/dht` | `{"temperature":25.60,"humidity":48.00,"valid":true}` |
| ESP → RK3506 | `esp32c6/sensor/dht/temperature` | `25.30`，兼容 topic |
| ESP → RK3506 | `esp32c6/sensor/dht/humidity` | `48.10`，兼容 topic |
| ESP → RK3506 | `esp32c6/sensor/dht/status` | retained `online`/`offline` |
| ESP → RK3506 | `esp32c6/sensor/g` | `0..255` |
| ESP → RK3506 | `esp32c6/sensor/c` | `#RRGGBB` |
| ESP → RK3506 | `esp32c6/sensor/status` | `online`/`offline` |
| RK3506 → ESP | `esp32c6/sensor` | `ON`/`OFF`/`TOGGLE`/`0..255` |
| RK3506 → ESP | `esp32c6/sensor/col` | `#00FF00` |
| RK3506 → ESP | `esp32c6/sensor/api` | 兼容 JSON |

组合温湿度消息是 JSON number，RK3506 在 `services/mqtt_client.c` 中使用 cJSON 解析，字符串形式的温度和湿度不接受；`valid` 缺省按 true 处理。收到的数据会进入 Web 状态和 SQLite 记录流程。RK3506 能识别 MQTT 连接状态和显式 `valid:false`，但当前没有独立的 `last_update`、TTL 或 stale 状态：断线或长时间无新消息时会保留最后一次有效数据，同时显示 MQTT 状态异常，不会自动清空或标记过期。RK3506 发布使用 QoS 1，异步重连为 5/10/30/60 s，但没有应用层命令 ID、序列号、ACK、去重表或持久化业务命令队列；当前没有整理端到端控制时延、丢包率或重连耗时的具体数值。正式交付前仍需补充 ACK、序号、错误码、ACL 和 TLS 方案。

RK3506 端的变量边界也需要区分：`g_latest_temp`/`g_latest_humi` 是最后一次缓存值，`g_latest_valid` 是消息有效性字段，`g_new_data` 是 UI 刷新标志，`mqtt_client_is_connected()` 是连接状态，SQLite `timestamp` 是历史记录写入时间；这些字段组合起来仍不构成实时 TTL 或 stale 状态。

面试时可以明确说明：QoS 1 是 MQTT 传输层确认，不是业务命令执行确认；重复投递时当前不能保证业务层只执行一次。默认 Modbus/CAN 测试控制功能关闭，不应宣传为完整闭环控制链路。

## 启动、故障和 OTA 的面试表达

节点启动时挂载文件系统、执行 bootloop 检查、读取配置、初始化 LED 和用户模块、连接 Wi-Fi、启动 HTTP/OTA，然后进入主循环。连续崩溃检测使用 RTC 保留状态：在 120 s 窗口内达到 5 次后，按恢复配置、重置配置、尝试切换 OTA 分区的顺序处理。项目实机启动、故障恢复和 OTA 测试均正常。

当前 C6 正式构建仍为 `WLED_WATCHDOG_TIMEOUT=0`；8 s 仅用于专用 WDT 测试构建。项目已完成异常复位、bootloop 恢复、OTA、MQTT 重连和 LED 更新边界测试，结果正常，因此正式版本保持关闭并由发布策略控制。

## 测试结论的正确说法

可以说：

- Node 依赖安装成功。
- Web 资源构建成功。
- JavaScript 测试 16/16 通过。
- PlatformIO 能解析 `rk3506_c6_4MB` 和 `rk3506_c6_8MB` 的目标、宏和分区。

可以说：

- “项目由我一人独立完成，目标板实机编译、烧录、启动和功能测试正常”。
- “GPIO8 连接 WS2812 类板载 LED，GPIO10 连接 DHT22，启动和电气测试正常”。
- “DHT 拔线、恢复和重新上报测试正常”。
- “OTA 正常升级、错误镜像处理和失败回滚测试正常，Bootloader OTA 作为产品策略关闭”。

仍不能在没有原始测量表时给出具体 MQTT 延迟、丢包率、重连耗时、功耗或温升数值。

需要填入真实证据的字段：

```text
目标板型号：____________________
LED 真实器件型号：____________________
固件完整编译命令与结果：已通过，日志归档位置：____________________
串口启动日志位置：____________________
MQTT Broker/ACL/TLS 测试结果：____________________
DHT 拔线/恢复测试结果：____________________
GPIO8 冷启动和下载模式测试结果：____________________
控制时延 P50/P95/P99：____________________
长稳运行时长：测试正常，具体时长记录：____________________
本人实际职责和代码提交：本人独立完成，提交/版本记录：____________________
```

## 推荐面试收尾

> 这个项目的重点不是简单改成能点灯，而是把通用灯带固件收敛成明确的 ESP32-C6 节点：用构建宏固定硬件模型，用用户模块隔离传感器，用 MQTT 对接 RK3506，再通过失联恢复、输入边界和状态主题提升长期运行的可维护性。对于 GPIO、电气、TLS、时延和 OTA，我会把源码结论和实机验收结论分开，避免把设计假设当成测试结果。
