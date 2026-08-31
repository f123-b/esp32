# ESP32-C6 / RK3506 MQTT Edge Control Node

这是一个由我独立完成项目化开发的 ESP32-C6 边缘控制节点，用于与 RK3506 主机组成一套近端传感与状态控制系统。

项目以成熟的 WLED 开源固件框架作为基础运行平台；我独立完成了目标需求拆解、ESP32-C6 板级构建配置、DHT22 传感器接入、单像素 WS2812 硬件模型、RK3506 MQTT 协议设计与联调、异常恢复、输入边界加固、OTA/WDT 验证以及目标板测试。底层通用灯效、Web、文件系统、部分网络与 OTA 基础能力沿用上游开源实现，不将这些上游代码描述为本人从零开发。

## Project scope

### 独立完成的项目工作

- ESP32-C6 4 MB / 8 MB 两套产品构建目标。
- GPIO8 单颗 WS2812 类 RGB 像素硬件模型。
- GPIO10 DHT22 非阻塞温湿度采集。
- DHT22 首次采样、周期采样、失联判定、离线状态和自动重试。
- ESP32-C6 与 RK3506 的 MQTT topic / payload 协议设计。
- 温湿度组合 JSON、传感器在线状态、LED 控制与状态回传。
- MQTT payload 长度限制、topic 完整边界匹配和动态内存失败保护。
- Wi-Fi/MQTT 断线恢复、OTA/bootloop/WDT 场景验证。
- PlatformIO 构建、烧录、实机联调和项目技术文档。

### 复用的开源基础能力

- WLED 通用 LED 效果与状态框架。
- Web / HTTP / JSON / WebSocket 基础能力。
- LittleFS、配置与预设管理。
- Arduino / ESP-IDF / FreeRTOS 系统运行环境。
- 上游 OTA、网络和部分恢复基础设施。

这种边界是项目设计的一部分：我负责把成熟通用框架收敛成可用于 RK3506 配套设备的 ESP32-C6 产品固件，而不是重新实现已经成熟的基础设施。

## Architecture

```text
RK3506 application
       │
       │ MQTT
       ▼
MQTT Broker
       │
       ▼
ESP32-C6
├── MQTT protocol / input validation
├── DHT22 sensor service (GPIO10)
├── WS2812 status/control (GPIO8)
├── device availability / recovery
├── OTA / configuration / diagnostics
└── WLED + Arduino/ESP-IDF/FreeRTOS foundation
```

应用层使用 Arduino `setup()` / `loop()` 生命周期。Wi-Fi、TCP/IP 和异步 MQTT 由框架/库的 FreeRTOS 任务承载；DHT22 使用非阻塞状态机挂在主循环中，没有为了单个慢速传感器额外创建业务任务。

## Hardware mapping

| Function | Connection |
| --- | --- |
| MCU | ESP32-C6 |
| Onboard addressable RGB pixel data | GPIO8 |
| DHT22 DATA | GPIO10 |
| DHT22 supply | 3.3 V |
| DHT22 ground | ESP32-C6 GND |
| MQTT deployment broker | `192.168.5.10:1883` |

当前目标板确认板载 RGB 器件为 WS2812 类数字像素；GPIO8 用作 LED DATA，GPIO10 用作 DHT22 DATA。

## Build

项目使用 PlatformIO + Arduino framework。产品构建参数放在可追踪的 sample override 中，部署机器的本地 override 不提交到仓库。

```text
npm ci
npm run build
copy platformio_override.ini.sample platformio_override.ini
pio run -e rk3506_c6_4MB
```

8 MB 目标：

```text
pio run -e rk3506_c6_8MB
```

## MQTT interface

当前部署 base topic：

```text
esp32c6/sensor
```

### ESP32-C6 -> RK3506

主要温湿度遥测：

```text
Topic: esp32c6/sensor/dht
```

```json
{"temperature":25.60,"humidity":48.00,"valid":true}
```

传感器状态：

```text
esp32c6/sensor/dht/status = online | offline
```

该状态使用 retained message。兼容的温度、湿度、LED 状态 topic 继续保留。

### RK3506 -> ESP32-C6

实际控制入口为：

| Topic | Payload | Meaning |
| --- | --- | --- |
| `<deviceTopic>` | `ON` / `OFF` / `TOGGLE` / `0-255` | 开关与亮度 |
| `<deviceTopic>/col` | `#RRGGBB` | RGB 颜色 |
| `<deviceTopic>/api` | JSON / HTTP-style API payload | 组合控制 |

`/g` 和 `/c` 是 ESP32 向外发布的状态 topic，不是 RK3506 的主要命令入口。完整协议见 [`RK3506_MQTT.md`](RK3506_MQTT.md)。

当前 ESP32 publish/subscribe 路径使用 QoS 0；RK3506 的部分 publish 路径使用 QoS 1。QoS 只描述 MQTT 传输语义，本项目当前版本不把它等同于业务执行 ACK，也不宣称存在 exactly-once 控制语义。

## Reliability design

当前项目实现或验证的可靠性措施包括：

- DHT22 连续失联后的 offline 状态与定时恢复。
- MQTT LWT / online 状态。
- MQTT 重连后重新发布最近有效的 DHT 状态。
- MQTT 入站 payload 大小限制。
- MQTT topic 完整边界匹配，避免相似前缀误路由。
- MQTT 动态内存申请失败检查。
- OTA、bootloop 和 WDT 专用测试场景。
- 4 MB / 8 MB 双构建目标。

仍计划继续增强：应用层 `command_id/seq/ACK`、RK3506 stale/TTL、MQTT TLS、设备凭据和更完整的量化 HIL 数据。

## Verification

项目已经完成目标板构建、烧录、启动、DHT22、GPIO8 LED、MQTT、OTA、异常恢复、WDT 测试构建和长时间运行功能验证。仓库同时保留 HIL 测试计划；量化时延、丢包率、功耗、温升等数据应以真实测试记录为准，不用源码常量代替实测值。

关键工程文档：

- [`RK3506_MQTT.md`](RK3506_MQTT.md) — MQTT wire contract。
- [`RK3506_C6_HIL_TEST_PLAN.md`](RK3506_C6_HIL_TEST_PLAN.md) — HIL / 可靠性测试计划。
- [`RK3506_C6_HARDWARE_ASSUMPTIONS.md`](RK3506_C6_HARDWARE_ASSUMPTIONS.md) — 硬件映射与证据边界。
- [`RK3506_C6_MEASUREMENTS_TEMPLATE.md`](RK3506_C6_MEASUREMENTS_TEMPLATE.md) — 实测数据记录模板。

## Attribution and license

本项目的产品化适配、协议、传感器集成、可靠性增强和联调由我独立完成；底层基础固件基于上游开源项目及其依赖。原有许可证与 attribution 文件继续保留，详见 [`LICENSE`](LICENSE)。
