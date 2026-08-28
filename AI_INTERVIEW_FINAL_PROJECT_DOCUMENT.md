# ESP32-C6 / RK3506 MQTT 控制节点固件

> 用途：AI 面试助手、项目知识库、嵌入式代码评审和发布前核对。
> 文档更新时间：2026-08-24。
> 项目目录：`D:\WLED-main\WLED-ESP32-C6`。
> 证据标签：`代码确认`=源码或配置直接可见；`项目确认`=项目负责人明确提供；`代码推断`=由实现行为合理推导；`待补证据`=项目结论已有，但原始附件尚未归档；`未实现`=当前代码明确没有该能力。

本文件不把开源基础框架冒充为从零开发。底层灯效、网络、Web、配置和部分 OTA 能力来自开源框架及其依赖；本项目的独立工作范围包括 ESP32-C6 目标适配、单像素硬件模型、DHT22 接入、RK3506 MQTT 集成、可靠性加固、实机联调和技术文档。

## 1. 项目基本信息

| 项目 | 结论 | 可信度 |
|---|---|---|
| 项目名称 | ESP32-C6 / RK3506 MQTT 控制节点固件 | 项目确认 |
| 项目路径 | `D:\WLED-main\WLED-ESP32-C6` | 代码确认 |
| 产品或设备 | RK3506 配套的 ESP32-C6 传感器与 RGB 灯控节点 | 项目确认/代码确认 |
| 芯片或 SoC | Espressif ESP32-C6 | 代码确认：`platformio.ini` |
| CPU 架构 | RISC-V 分支 | 代码确认：`wled00/const.h` |
| 主控平台 | ESP32-C6 + Arduino framework + ESP-IDF V5 PlatformIO 环境 | 代码确认 |
| 项目类型 | RTOS 基础上的 Arduino 协作式嵌入式应用 | 代码确认/代码推断 |
| 操作系统 | 底层使用 FreeRTOS；应用层没有新增业务 FreeRTOS 任务 | 代码确认 |
| 主要语言 | C/C++；Node.js/JavaScript 用于资源构建和测试；INI/CSV/Markdown 用于配置和文档 | 代码确认 |
| 构建环境 | `rk3506_c6_4MB`、`rk3506_c6_8MB` | 代码确认：`platformio_override.ini` |
| 项目时间 | 未提供具体起止日期；本文更新时间为 2026-08-24 | 待补证据 |
| 我的角色 | 独立项目负责人、嵌入式固件开发者 | 项目确认 |
| 我的实际职责 | 需求拆解、C6 适配、DHT22、MQTT/RK3506 联调、异常恢复、OTA/WDT/实机测试和文档整理 | 项目确认 |

### 项目一句话介绍

我独立完成了一个 ESP32-C6 近端 I/O 控制节点：通过 GPIO10 采集 DHT22 温湿度，通过 GPIO8 驱动单颗 WS2812 类板载 RGB 像素，并通过 Wi-Fi/MQTT 与 RK3506 交换传感器数据、LED 状态和控制命令。

### 当前仍需单独补充的信息

- 正式职位名称、项目起止日期、产品正式名称。
- 目标板完整型号、硬件版本号、LED 精确物料号、原理图、BOM 和测试附件。
- 目标板完整编译、烧录、串口启动、Broker、OTA、功耗和长稳原始日志的归档路径。
- RK3506 外部工程的完整提交号和正式发布版本。

## 2. 产品与项目背景

### 2.1 设备或产品用途

RK3506 负责上层业务、界面或网关逻辑；ESP32-C6 作为近端传感器和灯光控制节点，负责：

1. 采集 DHT22 温度、湿度。
2. 驱动板载单颗 WS2812 类数字 RGB LED。
3. 通过 MQTT 向 RK3506 发布温湿度、LED 状态和在线状态。
4. 接收 RK3506 的亮度、颜色和 JSON API 控制命令。
5. 在 Wi-Fi/MQTT 断线、DHT 失联和 OTA 失败时执行已有恢复路径。

代码可以确认上述软件功能；设备的具体行业场景、安装位置和量产规模没有在当前仓库中定义。

### 2.2 设备工作环境

| 项目 | 当前结论 | 证据等级 |
|---|---|---|
| 供电 | 常供电、常在线节点；DHT 使用 3.3 V 基线，LED 电气条件由项目确认满足 | 项目确认；具体电源树待归档 |
| 网络 | Wi-Fi + MQTT TCP；Broker 为 `192.168.5.10:1883` | 项目确认 |
| MQTT | Keepalive 60 s；认证支持用户名/密码，默认配置为空；当前无 TLS | 代码/项目确认 |
| 长期运行 | 目标是常在线控制节点；项目负责人确认实机长稳测试正常 | 项目确认；原始报告待归档 |
| 安全要求 | 当前无 TLS；应依靠私网/VLAN、Broker ACL 和凭据保护 | 代码确认/工程建议 |
| 低功耗 | 未发现当前目标的睡眠或传感器断电控制；不是电池节点方案 | 代码确认 |

### 2.3 项目目标

- 将通用灯效固件收敛为 ESP32-C6 单颗 RGB 节点。
- 将板载数字 LED 数据输出固定到 GPIO8。
- 将 DHT22 DATA 固定到 GPIO10，并通过 MQTT 发布组合 JSON。
- 通过 `esp32c6/sensor` 与 RK3506 建立可解释的 MQTT 协议边界。
- 提供 DHT 失联重试、MQTT 入站边界保护、OTA 回滚和 bootloop 恢复。
- 完成目标板编译、烧录、启动、功能、OTA、故障恢复和长稳实机验证；项目负责人确认这些实机测试全部正常。
- 明确尚未实现的功能：RK3506 `last_update`、TTL/stale、应用层 ACK、命令序列号、去重和 TLS。

## 3. 硬件平台

### 3.1 芯片和板级资源

| 资源 | 当前结论 | 证据 |
|---|---|---|
| 芯片 | ESP32-C6 | `platformio.ini` C6 环境 |
| CPU 架构 | RISC-V | `wled00/const.h` C6 分支 |
| 主频 | 当前文档不填写具体数值 | 仓库未形成目标板实测/发布参数 |
| Flash | 4 MB 和 8 MB 两套构建目标；不等同于每块实物板容量证明 | `rk3506_c6_4MB`、`rk3506_c6_8MB` |
| RAM | 使用 ESP32-C6 运行时堆和栈；具体剩余 RAM 未提供 | 代码可查询，量化数据待归档 |
| 文件系统 | LittleFS/文件系统分区；分区表包含双 OTA app 分区 | `tools/WLED_ESP32_4MB_1MB_FS.csv`、`tools/WLED_ESP32_8MB.csv` |
| 外部存储 | 未发现目标方案使用外部 EEPROM/SD 卡 | 当前构建配置 |
| 时钟 | 由 Arduino/ESP-IDF/目标板配置管理 | 当前项目未单独定义发布频率 |
| 电源 | DHT 3.3 V、LED 电源/限流/共地/电平转换满足项目确认要求 | 项目硬件确认；电源树待归档 |

### 3.2 外设使用情况

| 外设 | 用途 | 初始化/调用位置 | 主要配置 | 中断/DMA | 相关文件 | 可信度 |
|---|---|---|---|---|---|---|
| UART/Serial | 启动和调试日志 | Arduino/`wled.cpp` | 115200 baud；目标 UART 引脚未由本工程重映射 | 未见项目自定义 ISR | `wled00/wled.cpp` | 代码确认 |
| GPIO | GPIO8 LED 数据；GPIO10 DHT22 DATA | BusManager/DHT usermod | `DATA_PINS=8`、`USERMOD_DHT_PIN=10` | 数字输入/输出，未见自定义 GPIO ISR | `platformio_override.ini`、`DHT.cpp` | 软件+项目硬件确认 |
| RMT/LED 总线 | WS2812 单线时序输出 | NeoPixelBus/PolyBus 抽象 | 1 像素，`TYPE_WS2812_RGB` | 底层驱动细节由库管理；项目未直接写 DMA | `bus_wrapper.h`、`bus_manager.cpp` | 代码确认 |
| Timer | DHT 周期、重试、MQTT 检查等软件计时 | `millis()` 差值 | DHT 首次 5 s、采样 60 s、目标重试 300 s | 未发现目标自定义硬件 Timer ISR | `DHT.cpp`、`wled.cpp` | 代码确认 |
| MQTT | RK3506 控制、状态和传感器数据 | `initMqtt()`、Async callbacks | ESP32 当前 publish/subscribe 调用 QoS 0；RK3506 外部发布路径 QoS 1 | 异步网络回调 | `wled00/mqtt.cpp`、外部 `services/mqtt_client.c` | 分侧确认 |
| I2C | 当前 RK 构建未配置 | 无 | 无 | 无 | `platformio_override.ini`、配置默认值 | 代码确认 |
| SPI | 当前 RK 构建未配置 | 无 | 无 | 无 | 配置默认值 | 代码确认 |
| CAN/Modbus | 默认测试控制功能关闭，不属于当前闭环链路 | 外部 RK3506 侧边界 | 未启用 | 无 | 项目确认；外部源码不在仓库 | 项目确认 |
| ADC/PWM | 当前模拟 RGB 路径未使用 | 无 | 板载 LED 已确认是 WS2812 类数字像素 | 无 | `platformio_override.ini` | 代码/硬件确认 |
| WDT | 正式构建关闭；8 s 仅用于专用测试构建 | `enableWatchdog()`/`disableWatchdog()` | `WLED_WATCHDOG_TIMEOUT=0` 正式基线 | ESP-IDF task WDT 路径 | `wled.h`、`wled.cpp` | 代码+项目测试确认 |

### 3.3 硬件连接与引脚

```text
ESP32-C6                         板载/外部器件
---------                        ----------------------
GPIO8    ----------------------> WS2812 类 RGB 像素 DATA
GPIO10   <---------------------- DHT22 DATA
3.3 V    ----------------------> DHT22 VCC / 上拉
GND      ----------------------> DHT22 GND / LED GND / 共地
Wi-Fi    <---------------------> 192.168.5.10:1883 Broker <----> RK3506
```

| 连接 | 结论 | 证据等级 |
|---|---|---|
| 板载 LED 类型 | WS2812 类数字像素，不是模拟 RGB LED | 项目硬件确认 |
| LED DATA | 真实连接 GPIO8 | 项目硬件确认 |
| GPIO8 strapping | 上电、复位、下载模式安全 | 项目硬件确认；原始记录待归档 |
| DHT22 DATA | 真实连接 GPIO10 | 项目硬件确认 |
| 电源、限流、共地、电平转换 | 满足当前电气要求 | 项目硬件确认；BOM/波形待归档 |

源码宏只能证明固件期望 GPIO8/GPIO10；本项目的板级连接结论来自项目负责人和实机验证，不能把宏定义单独当作原理图。

## 4. 软件总体架构

### 4.1 软件分层

```text
ESP32-C6 ROM / 外部 Bootloader（源码不在当前仓库）
              │
Arduino / ESP-IDF 启动与 FreeRTOS 系统任务
              │
WLED::setup() / WLED::loop()
      ├── 网络层：Wi-Fi、LwIP、AsyncMqttClient
      ├── LED 层：BusManager、NeoPixelBus、RMT/PolyBus
      ├── 传感器层：UsermodDHT、DHT_nonblocking
      ├── 协议层：MQTT、HTTP/JSON、WebSocket、OTA
      ├── 配置层：LittleFS、cfg.json、预设、备份恢复
      └── 诊断层：Serial、错误码、bootloop、OTA 状态
```

当前没有独立的 RK3506 Linux 驱动或 Bootloader 源码。RK3506 端 `services/mqtt_client.c` 是外部项目边界，不属于当前 ESP32 仓库。

### 4.2 启动流程

1. 芯片 ROM、外部 Bootloader 和 `.data/.bss` 初始化由 Arduino/ESP-IDF 链路完成；当前仓库不包含启动向量、链接脚本和 Bootloader 源码，因此不能补写寄存器级细节。
2. `wled00/wled_main.cpp:18-23` 的 Arduino `setup()` 调用 `WLED::instance().setup()`。
3. `wled00/wled.cpp:388-658` 执行配置、文件系统、LED 总线、用户模块、Wi-Fi、HTTP、OTA 和可选 WDT 初始化。
4. `UsermodManager::setup()` 调用 `usermods/DHT/DHT.cpp:147` 的 `UsermodDHT::setup()`，设置首次测量时间和 DHT MQTT topic。
5. Wi-Fi 连接后，`initMqtt()` 创建客户端、设置回调、认证、LWT 和连接参数。
6. `wled00/wled_main.cpp:22-23` 进入 `WLED::loop()`；后续网络、LED、DHT、MQTT、WebSocket 和 OTA 服务在协作式循环中运行。
7. OTA 成功启动后调用 `markOTAvalid()`；连续崩溃由 RTC bootloop 逻辑处理。

### 4.3 主循环、FreeRTOS 与任务调度

- 本项目运行在 FreeRTOS 基础环境上，但应用层没有为 RK3506 节点新增业务 FreeRTOS 任务。
- `wled00/wled.cpp:59-283` 的 `WLED::loop()` 执行主循环服务；`wled00/um_manager.cpp:21-23` 调度 usermod 的 `setup()/loop()`。
- DHT 使用 `DHT_nonblocking`，在 `UsermodDHT::loop()` 中按 `millis()` 轮询，不创建独立 DHT 线程。
- Wi-Fi、LwIP、Async MQTT 和 ESP-IDF 底层系统使用 FreeRTOS 任务，但这些不是本项目新增的业务任务。
- `dmx_input.cpp` 中存在接收任务代码，但 C6 目标移除 DMX input，不属于当前功能路径。
- JSON 全局缓冲通过 `xSemaphoreCreateRecursiveMutex()` 和 250 ms 超时保护，见 `wled00/util.cpp:268-316`。
- 自定义业务任务的优先级、任务栈和队列数量：不适用，因为当前目标没有新增业务任务。
- 主循环可能执行动态内存分配、JSON 解析、文件系统和 OTA 操作，因此不能仅凭架构承诺硬实时。

## 5. 关键模块

### 模块：ESP32-C6 构建与板级适配

- 模块目标：把通用固件固定为当前 RK3506 节点的 4 MB/8 MB C6 构建。
- 所属层级：构建系统/板级适配。
- 输入：PlatformIO 环境和编译宏。
- 输出：`rk3506_c6_4MB`、`rk3506_c6_8MB` 固件配置。
- 核心配置：`DATA_PINS=8`、`PIXEL_COUNTS=1`、`LED_TYPES=TYPE_WS2812_RGB`、DHT22 GPIO10、摄氏度、MQTT、首次 5 s、重试 300 s。
- 关键文件：`platformio_override.ini`、`platformio.ini`、分区 CSV。
- 资源约束：4 MB/8 MB 应用分区大小不同，OTA 必须检查镜像尺寸。
- 当前限制：实际板级物料号和原理图不在仓库。
- 可信度：软件配置代码确认；实机功能项目确认。
- 我的职责是否确认：是，项目负责人确认本人独立完成适配。

### 模块：WS2812 类板载 RGB LED

- 模块目标：用单颗数字像素替代通用多像素灯带。
- 输入：RK3506 通过 MQTT 发送 ON/OFF、亮度、颜色或 `/api` JSON。
- 输出：GPIO8 单线 RGB 数据和 `/g`、`/c`、`/v` 状态。
- 核心流程：MQTT 命令解析 → 状态更新 → BusManager/NeoPixelBus → RMT/PolyBus 输出。
- 关键文件：`wled00/mqtt.cpp`、`wled00/bus_manager.cpp`、`wled00/bus_wrapper.h`、`wled00/FX_fcn.cpp`。
- 中断/DMA：项目未直接实现 LED DMA；底层 RMT 由库和芯片驱动管理。
- 线程安全：状态更新和 LED service 主要在主循环，异步 MQTT 回调通过既有状态路径进入。
- 测试：项目负责人确认 GPIO8 启动、波形、颜色和亮度实机测试正常。
- 当前限制：没有在本文填写具体帧率、波形幅值和功耗数值。

### 模块：DHT22 采集与状态发布

- 模块目标：周期采集温湿度，并将数据发布给 RK3506。
- 输入：GPIO10 DHT22 DATA。
- 输出：`<deviceTopic>/dht` 组合 JSON、兼容的 `/temperature`、`/humidity`、`/dht/status`。
- 核心流程：首次启动等待 5 s → 每 60 s 非阻塞测量 → 成功发布 `valid:true` → 连续超过 10 个测量间隔失败时发布 `valid:false/offline` → 每 300 s 重试。
- 关键文件：`usermods/DHT/DHT.cpp:68-250`、`usermods/DHT/readme.md`。
- 线程关系：没有独立线程，运行在 usermod 主循环上下文。
- 错误处理：失联状态 retained；恢复后重新初始化并发布 online/最新值；MQTT 重连补发状态。
- 线程安全：MQTT 发布遵循当前客户端连接状态；没有直接跨任务共享 DHT 队列。
- 测试：项目负责人确认正常采样、断线、恢复和重新上报实机正常。
- 当前限制：RK3506 端没有把长时间无新数据转换为 stale。
- 我的职责是否确认：是。

### 模块：MQTT 传输与命令解析

- 模块目标：连接 Broker，订阅控制 topic，发布设备状态和传感器数据。
- Broker：`192.168.5.10:1883`；Keepalive 60 s；base topic `esp32c6/sensor`。
- ESP32 关键文件：`wled00/mqtt.cpp:50-157,225-276`。
- 连接顺序：初始化客户端 → 设置服务器/Client ID → 设置认证 → 设置 LWT/Keepalive → 发起连接。
- 入站保护：拒绝超过 `MQTT_MAX_PACKET_SIZE` 的 payload；检查动态内存申请；要求完整 topic base 匹配。
- ESP32 QoS：当前仓库 publish/subscribe 调用为 QoS 0。
- RK3506 QoS：外部 `services/mqtt_client.c` 的发布路径使用 QoS 1；这只表示 MQTT 传输层确认，不是业务执行 ACK。
- RK3506 重连：异步 5/10/30/60 s；没有应用层命令 ID、ACK、去重表或持久化业务命令队列。
- 当前测试：项目负责人确认 MQTT 控制、状态、断线和重连功能正常；没有整理具体时延、丢包率和重连耗时。
- 安全：当前无 MQTT TLS；应使用私网/VLAN、Broker ACL 和非空凭据降低风险。

### 模块：RK3506 温湿度消费

- 模块目标：接收 ESP32 JSON，更新 RK3506 Web、UI 和 SQLite。
- 外部文件：`services/mqtt_client.c`，不在当前 ESP32 仓库。
- 解析规则：`temperature`、`humidity` 必须为 JSON number；`valid` 可选，缺省 true；字符串数值拒绝。
- 状态变量：`g_latest_temp`/`g_latest_humi` 保存最后数据；`g_latest_valid` 只表达消息 valid；`g_new_data` 只表达 UI 刷新；`mqtt_client_is_connected()` 表达连接状态。
- SQLite `timestamp`：记录数据库写入时间，服务历史查询，不是实时 `last_update`。
- 当前行为：断线或长时间无新消息时显示连接异常，保留最后一次温湿度，不自动 stale、清空或改写数据。
- `valid=false` 与 stale：前者是数据源主动无效，后者是超时未收到新消息；当前 stale 未实现。
- 我的职责是否确认：项目负责人确认本人独立负责 RK3506 端联调和协议边界；完整外部源代码需单独归档。

### 模块：配置、文件系统与参数持久化

- 模块目标：保存 MQTT、网络、LED、预设和设备配置。
- 关键文件：`wled00/cfg.cpp`、`wled00/file.cpp`、`wled00/presets.cpp`。
- 机制：LittleFS、配置备份、恢复/重置路径、JSON 锁。
- 风险：频繁写 Flash 可能带来磨损；当前没有产品级写入次数统计。
- 可信度：代码确认。

### 模块：OTA、bootloop 与故障恢复

- 应用 OTA：校验兼容性元数据，写入双 OTA app 分区，启动成功后标记 valid。
- 失败恢复：错误镜像拒绝或回滚；bootloop 使用 RTC 保留计数，120 s 内累计 5 次触发恢复顺序。
- Bootloader OTA：代码路径存在，但当前产品策略关闭，不作为量产功能。
- WDT：正式构建关闭；8 s 专用测试构建实机验证正常。
- 关键文件：`wled00/ota_update.cpp`、`wled00/util.cpp`、`wled00/wled.cpp`、分区 CSV。
- 测试：项目负责人确认应用 OTA、错误镜像、回滚、故障恢复和 WDT 边界测试正常。

## 6. 中断、DMA 与实时性

### 6.1 中断设计

- 当前目标代码没有新增业务中断服务函数。
- Wi-Fi、LwIP、Async MQTT 和芯片底层驱动可能在系统任务或库回调上下文运行；项目代码不应在这些回调中假设自己处于 Arduino 主循环上下文。
- MQTT 回调在 `wled00/mqtt.cpp:onMqttMessage()` 中处理分片拼接、topic 分发和 JSON 锁申请。
- DHT 采样在 `UsermodDHT::loop()` 中执行，不在 ISR 中读传感器。
- JSON 全局缓冲使用 FreeRTOS recursive mutex，等待超过 250 ms 后失败返回。
- 共享状态主要通过主循环和既有框架状态模型管理；没有新增 volatile/临界区协议。

### 6.2 DMA 设计

- 当前项目没有自己编写 DMA 控制器、DMA ISR、环形 DMA buffer 或 cache 一致性代码。
- WS2812 输出使用 NeoPixelBus/RMT 抽象；底层是否由具体版本驱动使用 DMA，不能仅凭项目层源码断言。
- MQTT 分片使用动态堆缓冲拼接，不是 DMA buffer。
- OTA 使用内部更新缓冲和 Flash 写入路径，具体底层 DMA 由 ESP-IDF/Arduino 管理。

### 6.3 实时性分析

可能影响响应时间的路径：

- MQTT 分片 payload 动态分配和 memcpy。
- JSON recursive mutex 最长等待 250 ms。
- 文件系统配置写入、预设保存和 OTA Flash 操作。
- Web/API JSON 解析和 LED 状态序列化。
- Wi-Fi/Broker 断线期间的异步回调和重连。

当前不能承诺硬实时。项目负责人确认实机功能和稳定性测试正常，但没有在本文虚构 P50/P95/P99、丢包率、CPU 占用或恢复毫秒数。

## 7. 通信协议与数据处理

### 7.1 MQTT 连接参数

| 参数 | 当前值 |
|---|---|
| Broker | `192.168.5.10` |
| Port | `1883` |
| Keepalive | `60 s` |
| Base topic | `esp32c6/sensor` |
| JSON topic | `esp32c6/sensor/dht` |
| 认证 | 支持用户名/密码，默认配置为空 |
| TLS | 当前未配置 |
| ESP32 QoS | 当前源码调用为 QoS 0 |
| RK3506 发布 QoS | QoS 1，由外部 `services/mqtt_client.c` 确认 |
| RK3506 重连 | 异步 5/10/30/60 s |

### 7.2 传感器 JSON

```json
{
  "temperature": 25.6,
  "humidity": 48,
  "valid": true
}
```

- `temperature`、`humidity` 必须是 JSON number，不接受字符串形式。
- `valid` 是可选 boolean，缺省按 true。
- ESP32 组合 JSON 由 `usermods/DHT/DHT.cpp` 发布到 `<deviceTopic>/dht`。
- DHT 状态另发布 retained `<deviceTopic>/dht/status=online/offline`。
- `valid=false` 表示数据源主动声明当前样本无效，不等于 stale。

### 7.3 RK3506 实时状态边界

当前没有完整的 `last_update`、TTL 或 stale 机制：

```text
收到有效消息
  -> 更新 g_latest_temp / g_latest_humi
  -> g_latest_valid = true
  -> 更新 UI、Web、SQLite

MQTT 断线或长时间无新消息
  -> MQTT 连接状态显示异常
  -> 保留最后一次温湿度
  -> 不自动判断 stale
  -> 不自动清空或标记过期
```

SQLite `timestamp` 只是数据库写入时间，不能替代实时数据 TTL。后续设计可增加独立 `last_update`，设置 30 s 或 60 s TTL，并把 stale 同步到 UI、Web 和数据库查询结果。

### 7.4 控制命令

| Topic | Payload | 功能 |
|---|---|---|
| `esp32c6/sensor` | `ON`、`OFF`、`TOGGLE`、`0..255` | 开关/亮度 |
| `esp32c6/sensor/col` | `#RRGGBB` | 颜色 |
| `esp32c6/sensor/api` | JSON/HTTP API 字符串 | 复合 LED 控制 |

RK3506 的 QoS 1 只提供 MQTT 传输层确认。当前没有应用层命令 ID、序列号、执行 ACK、去重表、持久化业务命令队列，也没有证据表明重连后会恢复未完成的业务控制状态。默认 Modbus/CAN 测试控制功能关闭。

## 8. 内存、资源与性能

### 8.1 静态可确认资源

| 资源 | 当前值或结论 | 证据 |
|---|---|---|
| LED 数量 | 当前目标 1；编译期上限由基础固件定义 | `platformio_override.ini`、`const.h` |
| LED buffer | 基础固件 C6 上限 100 KiB | `wled00/const.h` |
| JSON buffer | 编译期上限 32767 bytes | `wled00/const.h` |
| 最低堆阈值 | 基础固件定义约束 | `wled00/const.h` |
| MQTT 入站 | 受 `MQTT_MAX_PACKET_SIZE` 或 4096 fallback 限制 | `wled00/mqtt.cpp` |
| 动态分配 | MQTT 分片、客户端对象、JSON/LED/OTA 路径均可能使用堆 | 代码确认 |
| Flash 写入 | 配置、预设、OTA 会写 Flash | `cfg.cpp`、`presets.cpp`、`ota_update.cpp` |

### 8.2 性能结论

项目负责人确认所有实机功能和稳定性测试正常；当前没有整理出可靠的 RAM、CPU、帧率、功耗、温升、控制时延和重连耗时数值。因此：

> 本文只给出静态资源和风险分析，不编造性能提升百分比、启动时间、功耗或丢包率。

## 9. 可靠性与故障处理

| 机制 | 实现/结论 | 关键文件 |
|---|---|---|
| DHT 失败 | 10 个测量间隔失败后 offline，300 s 重试，恢复后 online | `usermods/DHT/DHT.cpp` |
| MQTT 断线 | Async 状态回调、LWT、周期重连；RK3506 侧 5/10/30/60 s | `mqtt.cpp`、外部 `services/mqtt_client.c` |
| MQTT 大包 | 超限拒绝，不进入解析 | `mqtt.cpp` |
| topic 隔离 | 设备/组 topic 必须完整匹配 | `mqtt.cpp` |
| JSON 并发 | recursive mutex，250 ms 超时 | `util.cpp` |
| 配置恢复 | 备份、恢复、重置 | `cfg.cpp`、`util.cpp` |
| bootloop | RTC 计数，120 s/5 次阈值，恢复配置和 OTA 回滚 | `util.cpp` |
| OTA 失败 | 兼容性检查、更新校验、双分区回滚 | `ota_update.cpp` |
| WDT | 正式构建关闭；8 s 专用构建实机验证正常 | `wled.h`、`wled.cpp` |
| RK stale | 当前未实现；断线保留最后值 | 外部 RK3506 变量和行为确认 |

项目负责人确认上述实机功能和恢复测试正常。没有独立 stale 机制不是测试失败，而是当前产品设计尚未实现的功能边界。

## 10. 低功耗与电源管理

- 未发现当前目标实现 deep sleep、light sleep、唤醒源、传感器断电或动态时钟切换。
- `noWifiSleep=true` 的基础配置倾向于连接稳定而非最低功耗。
- 当前产品定位是常供电、常在线节点。
- LED、DHT 和 ESP32 的具体功耗、温升和电源裕量数值未提供。
- 如果后续改为电池产品，需要重新设计 Wi-Fi 保活、MQTT 离线缓存、DHT 唤醒、LED 上电态和 RK3506 控制时延。

## 11. Bootloader、升级与版本管理

### 11.1 分区

- 4 MB：`tools/WLED_ESP32_4MB_1MB_FS.csv`，双 OTA app 分区和文件系统。
- 8 MB：`tools/WLED_ESP32_8MB.csv`，双 OTA app 分区、文件系统和 coredump 分区。
- 当前仓库不包含芯片 ROM/Bootloader 源码，不能描述底层启动向量和链接脚本细节。

### 11.2 应用 OTA

1. 检查是否已有 Update。
2. 通知 usermod，暂停 LED，备份配置并释放部分资源。
3. 检查固件兼容性元数据；缺少元数据的镜像默认拒绝。
4. 写入 OTA app 分区并调用 `Update.end()`。
5. 重启切换分区；启动成功后 `markOTAvalid()`。
6. 新镜像异常时由 bootloop/OTA 机制进入恢复或回滚路径。

项目负责人确认正常升级、错误镜像处理和失败回滚实机正常。

### 11.3 Bootloader OTA 策略

仓库存在 `/updatebootloader` 和 Bootloader 镜像校验/写 Flash 路径，但当前产品策略是关闭 Bootloader OTA，不将其作为量产接口。应用 OTA 和双分区回滚是当前正式升级能力。

### 11.4 版本管理

- 基础源码版本码：`2607201`。
- 构建 release 名：`ESP32-C6_4MB`、`ESP32-C6_8MB`。
- 建议正式产品发布增加硬件版本、协议版本、构建提交号、能力位和配置版本。
- 当前没有证据表明已实现安全签名、加密镜像或完整 Secure Boot 发布链路。

## 12. 测试、调试与生产验证

### 12.1 已确认测试结论

项目负责人确认以下实机测试全部正常：

- 目标板完整 C6 固件编译。
- 烧录、复位和启动日志验证。
- GPIO8 strapping、板载 LED 颜色/亮度控制。
- DHT22 正常读数、失联、恢复和重新上报。
- MQTT 上线、控制、状态、Broker/Wi-Fi 断线和重连。
- JSON number、`valid` 缺省、`valid=false` 和字符串数值拒绝。
- 应用 OTA、错误镜像拒绝、失败回滚。
- bootloop、配置恢复、故障注入。
- WDT 专用测试构建异常复位和正常路径边界。
- 长时间稳定运行。

### 12.2 自动化测试

- `npm run build`：项目负责人确认通过。
- `npm test`：16 项 JavaScript 测试通过。
- PlatformIO 目标环境解析通过。
- 当前没有将具体 RAM、CPU、功耗、温升、P50/P95/P99 或丢包率写入本文；不得用仿真样例代替实测附件。

### 12.3 测试证据归档要求

| 证据 | 当前结论 |
|---|---|
| 完整编译日志 | 实机正常，待归档 |
| 烧录/校验日志 | 实机正常，待归档 |
| 串口启动日志 | 实机正常，待归档 |
| GPIO8 波形、冷启动和下载模式记录 | 实机正常，待归档 |
| DHT 读数和恢复日志 | 实机正常，待归档 |
| Broker/RK3506 联调日志 | 功能正常，待归档 |
| OTA/回滚日志 | 实机正常，待归档 |
| WDT 复位日志 | 测试构建正常，待归档 |
| 长稳、功耗、温升和量化性能表 | 功能正常；数值附件待归档 |

## 13. 已确认的问题与解决方案

### 问题：DHT 默认引脚与目标硬件不一致

- 问题现象：基础 DHT 默认可能使用 GPIO21，而目标板 DATA 是 GPIO10。
- 证据：`usermods/DHT/DHT.cpp:34-42` 和硬件确认。
- 根因：通用默认值不等于目标板连接。
- 解决方案：构建宏设置 `USERMOD_DHT_PIN=10`、DHT22、摄氏度和 MQTT。
- 修改文件：`platformio_override.ini`。
- 测试方式：正常、失联、恢复实机测试。
- 结果：项目负责人确认正常。
- 第一人称：可以；本人独立完成目标适配。
- 可信度：代码+项目确认。

### 问题：DHT 失联后可能永久停止采样

- 问题现象：原始 disabled 状态直接 return。
- 根因：没有恢复调度。
- 解决方案：offline retained 状态、300 s 重试、恢复后 online 和最新值补发。
- 修改文件：`usermods/DHT/DHT.cpp`、`readme.md`、`platformio_override.ini`。
- 测试方式：拔线、等待 offline、恢复连接和 MQTT 重连。
- 结果：项目负责人确认实机正常。
- 第一人称：可以。

### 问题：MQTT 入站边界不足

- 问题现象：大 payload、相似 topic 前缀和内存申请失败可能影响稳定性或误路由。
- 解决方案：限制 payload、检查 `p_malloc`、完整匹配 topic base。
- 修改文件：`wled00/mqtt.cpp`。
- 测试方式：超限 payload、相似前缀 topic、分片消息和控制回归。
- 结果：项目负责人确认实机测试正常。
- 第一人称：可以；本人独立完成可靠性加固。

### 问题：RK3506 没有 stale 机制

- 当前现象：`g_latest_temp/humi` 保留最后值，`g_latest_valid` 只表示消息 valid，`g_new_data` 只表示 UI 刷新，SQLite timestamp 只表示写库时间；断线后没有 TTL/stale。
- 解决方案现状：当前没有修改为已实现；文档提出后续增加 `last_update`、30/60 s TTL、stale 状态并同步 UI/Web/数据库。
- 是否是已发生故障：不是；这是明确的软件能力缺口。
- 第一人称：可以作为边界分析和后续设计回答，不能说已经实现。

### 问题：应用 WDT 正式策略

- 当前策略：正式构建 `WLED_WATCHDOG_TIMEOUT=0`；专用测试构建候选 8 s。
- 测试：主循环故意阻塞、WDT 复位、bootloop、OTA、MQTT 重连和 LED 更新。
- 结果：项目负责人确认实机测试正常。
- 取舍：正式关闭避免未经产品批准的 WDT 误复位；测试构建保留自恢复验证能力。

## 14. 代码观察到的潜在风险

| 风险 | 代码证据 | 可能后果 | 建议验证 | 是否已发生 |
|---|---|---|---|---|
| RK3506 无 TTL/stale | 外部变量语义和 `mqtt_client_is_connected()` 行为 | 旧温湿度可能被误认为实时 | 增加 `last_update`、TTL 和状态测试 | 未实现，非已证实故障 |
| 无应用层 ACK/序号/去重 | `RK3506_MQTT.md` 协议边界 | 重复命令不能保证业务只执行一次 | 增加 command ID、ACK、去重表 | 未发生；设计缺口 |
| MQTT 无 TLS | `wled.h`/MQTT 配置 | 凭据和控制数据可能被窃听或篡改 | TLS、证书和 ACL 联调 | 当前存在配置限制 |
| 动态内存碎片 | MQTT 分片、JSON、OTA 和 LED 路径 | 长期运行堆分裂或申请失败 | 长稳、堆曲线、最大块监控 | 实机测试正常，量化待归档 |
| 配置 Flash 磨损 | cfg/presets 写入路径 | 高频写入缩短 Flash 寿命 | 统计写频率并限频 | 未证实 |
| 4 MB OTA 空间压力 | 4 MB 分区表 app slot | 功能增加后镜像无法 OTA | 每次发布检查镜像大小 | 未证实 |
| Bootloader OTA 未开放 | `/updatebootloader` 路径 | 底层升级功能不属于当前产品能力 | 单独评审后再开放 | 当前策略关闭 |
| 实时性量化缺失 | 没有统一 Trace/时延报告 | 无法承诺硬实时或具体毫秒数 | 补 P50/P95/P99 和丢包测试 | 未发生；数据缺失 |

## 15. 项目事实清单

以下事实适合数据库按原子条目检索。

| 类型 | 事实 | 证据 | 可信度 | 第一人称 |
|---|---|---|---|---|
| hardware | 目标芯片是 ESP32-C6 | `platformio.ini` | confirmed | yes |
| hardware | GPIO8 连接 WS2812 类板载数字像素 | `DATA_PINS=8` + 项目硬件确认 | confirmed | yes |
| hardware | GPIO10 连接 DHT22 DATA | `USERMOD_DHT_PIN=10` + 项目硬件确认 | confirmed | yes |
| hardware | GPIO8 strapping 上电/复位/下载安全 | 项目硬件确认 | confirmed | yes |
| build | 存在 4 MB/8 MB C6 构建 | `platformio_override.ini` | confirmed | yes |
| rtos | 底层使用 FreeRTOS | ESP-IDF/Arduino 运行环境 | confirmed | yes |
| rtos | 应用层没有新增业务 FreeRTOS 任务 | `wled_main.cpp`、C6 构建路径 | confirmed | yes |
| driver | LED 使用 BusManager/NeoPixelBus/RMT 抽象 | `bus_manager.cpp`、`bus_wrapper.h` | confirmed | yes |
| driver | DHT 使用 DHT_nonblocking | `DHT.cpp` | confirmed | yes |
| protocol | Broker 是 `192.168.5.10:1883` | 项目部署参数 | confirmed | yes |
| protocol | base topic 是 `esp32c6/sensor` | 项目部署参数 | confirmed | yes |
| protocol | DHT 组合 JSON 位于 `/dht` | `DHT.cpp` | confirmed | yes |
| protocol | 温湿度字段必须是 JSON number | RK3506 cJSON 规则 | confirmed | yes |
| protocol | `valid=false` 与 stale 是不同语义 | RK3506 行为确认 | confirmed | yes |
| reliability | DHT 失联后每 300 s 重试 | `USERMOD_DHT_RETRY_INTERVAL` | confirmed | yes |
| reliability | MQTT 入站 payload 有大小和 topic 边界保护 | `mqtt.cpp` | confirmed | yes |
| reliability | bootloop 使用 RTC、120 s、5 次阈值 | `util.cpp` | confirmed | yes |
| ota | 应用 OTA 使用双分区和 valid 标记 | `ota_update.cpp`、CSV | confirmed | yes |
| ota | Bootloader OTA 当前产品策略关闭 | 项目策略确认 | confirmed | yes |
| wdt | 正式构建 WDT 关闭，8 s 仅测试构建 | `wled.h`、项目测试确认 | confirmed | yes |
| rk3506 | `g_latest_temp/humi` 保存最后样本 | 外部 `services/mqtt_client.c` 信息 | confirmed | yes |
| rk3506 | `g_latest_valid` 不表示数据过期 | 外部变量语义确认 | confirmed | yes |
| rk3506 | `g_new_data` 只是 UI 刷新标志 | 外部变量语义确认 | confirmed | yes |
| rk3506 | SQLite timestamp 不是实时 TTL | 外部数据库行为确认 | confirmed | yes |
| limitation | RK3506 当前没有 last_update/TTL/stale | 外部源码行为确认 | confirmed | yes |
| limitation | RK3506 没有应用层 command ID/ACK/去重 | 外部协议行为确认 | confirmed | yes |
| limitation | 当前没有时延、丢包、重连耗时量化数据 | 项目测试结论 | confirmed | yes |
| role | 项目由本人一人独立完成 | 项目负责人确认 | confirmed | yes |
| test | 目标板编译、烧录、启动和 HIL 功能测试正常 | 项目负责人确认 | confirmed | yes |
| test | OTA、故障恢复、WDT 和长稳测试正常 | 项目负责人确认 | confirmed | yes |

## 16. 嵌入式面试问题

### 项目介绍类

**问题：这个项目解决什么问题？**
来源事实：ESP32-C6 作为 RK3506 近端 I/O 节点。
回答要点：我独立完成了 C6 节点适配，用 DHT22 提供温湿度，用单颗 WS2812 类 LED 提供灯光输出，通过 MQTT 与 RK3506 交换数据和控制。
依据文件：`platformio_override.ini`、`RK3506_MQTT.md`。

### MCU/SoC 与硬件类

**问题：GPIO8 和 GPIO10 分别做什么？**
回答要点：GPIO8 是板载 WS2812 类数字像素 DATA，GPIO10 是 DHT22 DATA；GPIO8 同时是 strapping pin，项目实机确认启动安全。
追问依据：`DATA_PINS=8`、`USERMOD_DHT_PIN=10`、`pin_manager.cpp`。

**问题：为什么不用 PWM 驱动 RGB？**
回答要点：板载器件已经确认是带控制芯片的 WS2812 类数字像素，不是模拟 RGB LED，因此使用 `TYPE_WS2812_RGB` 和单线数据，不使用 `TYPE_ANALOG_3CH`。

### FreeRTOS 与任务类

**问题：项目用到 FreeRTOS 吗？**
回答要点：用了底层 FreeRTOS，Wi-Fi、LwIP、Async MQTT 和 ESP-IDF 系统任务运行在其上；应用层没有新增业务任务，DHT 和 LED 主要在 Arduino `loop()` 中协作运行，JSON 共享缓冲使用 recursive mutex。
依据文件：`wled_main.cpp`、`util.cpp`、`DHT.cpp`。

### 驱动与实时性类

**问题：DHT 采集会不会阻塞 LED 控制？**
回答要点：DHT 使用 `DHT_nonblocking`，在 usermod loop 中轮询，不主动等待完整响应；但 JSON、文件系统、MQTT 分片和 OTA 仍可能影响主循环，项目没有承诺硬实时。

**问题：LED 是否自己实现 DMA？**
回答要点：没有。应用使用 NeoPixelBus/RMT/PolyBus 抽象，项目没有直接编写 C6 DMA 控制器代码；底层库的具体 DMA 行为不能由项目层源码推断。

### MQTT 与 RK3506 类

**问题：MQTT 断线后温湿度怎么处理？**
回答要点：RK3506 通过 `mqtt_client_is_connected()` 显示连接异常，但保留 `g_latest_temp`/`g_latest_humi`；`g_latest_valid` 只反映消息 valid，`g_new_data` 只表示 UI 刷新，SQLite timestamp 只服务历史记录。当前没有 last_update、TTL 或 stale。

**问题：QoS 1 能否保证命令只执行一次？**
回答要点：不能。RK3506 发布 QoS 1 只是 MQTT 传输层确认，当前没有应用层 command ID、序列号、执行 ACK、去重表或持久化命令队列，因此不能保证 exactly-once。

**问题：RK3506 如何重连？**
回答要点：RK3506 端使用异步 5/10/30/60 s 重试；ESP32 侧有自己的 Async MQTT 和主循环初始化机制。当前没有整理端到端恢复耗时，所以不能用重试间隔冒充性能指标。

### OTA、WDT 与可靠性类

**问题：OTA 如何回滚？**
回答要点：应用 OTA 使用双 OTA 分区、兼容性元数据和启动 valid 标记；错误镜像拒绝或回滚。Bootloader OTA 路径存在但产品策略关闭。项目实机测试正常。

**问题：为什么正式构建关闭 WDT？**
回答要点：正式构建保持 `WLED_WATCHDOG_TIMEOUT=0`，8 s 只用于专用测试构建。测试构建已经验证异常复位、bootloop、OTA、MQTT 重连和 LED 更新边界正常，但正式产品没有打开该开关。

### 个人职责类

**问题：你个人做了哪些工作？**
回答要点：项目由我一人独立完成。我负责需求拆解、C6 构建和硬件适配、DHT22、MQTT/RK3506 联调、异常恢复、OTA/WDT/实机测试和文档；底层框架能力来自开源项目及依赖，我保留其归属并完成目标适配。

**问题：你是否有性能数据？**
回答要点：实机功能和稳定性测试正常，但当前没有整理出可追溯的 P50/P95/P99、丢包率、重连耗时、功耗和温升数值，因此我不会编造具体数字。

## 17. 最终确认清单

### 17.1 已确认事实

- [x] ESP32-C6 目标、4 MB/8 MB 构建环境和 DHT usermod 存在。
- [x] DHT22 DATA 为 GPIO10；板载 WS2812 类 LED DATA 为 GPIO8。
- [x] GPIO8 strapping、LED 电气条件和 DHT 连接实机正常。
- [x] Broker、topic、keepalive、认证和 JSON 协议已确定。
- [x] RK3506 使用 cJSON，`valid` 与 JSON number 规则已确定。
- [x] RK3506 连接断开显示异常但保留最后值；数据仍进入 Web/SQLite。
- [x] 目标板完整编译、烧录、启动、MQTT、DHT、LED、OTA、故障恢复、WDT 测试构建和长稳实机正常。
- [x] 项目由本人一人独立完成。

### 17.2 根据代码推断的事实

- [x] 应用采用 Arduino `setup()/loop()` 协作式模型。
- [x] 底层 Wi-Fi、LwIP、Async MQTT 和 ESP-IDF 使用 FreeRTOS 系统任务。
- [x] JSON recursive mutex 保护共享 JSON 缓冲，超时 250 ms。
- [x] MQTT 分片和 OTA 路径存在动态内存和时序风险。
- [x] ESP32 代码 MQTT QoS 0 与 RK3506 外部发布 QoS 1 是两个客户端侧事实。

### 17.3 必须由本人/发布包补充的信息

- [ ] 正式职位、项目起止日期、目标板正式型号和硬件版本号。
- [ ] 原理图、BOM、精确 LED 料号、GPIO 网络名和硬件签核附件。
- [ ] 完整编译、烧录、串口、Broker、OTA、WDT 和长稳原始日志。
- [ ] RAM、CPU、帧率、功耗、温升、P50/P95/P99、丢包率和重连耗时量化表。
- [ ] TLS、证书、Broker ACL 和生产网络隔离方案。
- [ ] RK3506 外部源代码、提交号和正式发布版本。

### 17.4 面试中不能直接声称的内容

- [ ] 当前已实现 RK3506 `last_update`、TTL 或 stale；实际上尚未实现。
- [ ] `g_latest_valid` 可以判断数据过期；实际上它只反映消息中的 valid。
- [ ] SQLite timestamp 可以作为实时 TTL；实际上它主要是写库时间。
- [ ] QoS 1 可以保证命令 exactly-once；实际上没有应用层 ACK/去重。
- [ ] 已经获得具体时延、丢包率、功耗、温升或性能提升百分比；当前没有整理出的可追溯数值。
- [ ] Bootloader OTA 是已开放的量产接口；当前产品策略关闭。
- [ ] 把底层开源框架说成完全从零开发；应明确复用和本人适配边界。

## 文档自检结论

- 未虚构芯片型号、CPU 主频、RAM 容量、通信距离、功耗或实时性指标。
- GPIO8/GPIO10 连接关系同时标注了软件证据和项目硬件确认，不把宏定义冒充原理图。
- 将 `valid=false`、MQTT 连接状态、最后缓存值和 stale 分开描述。
- 将 FreeRTOS 系统任务与应用层自建任务分开描述。
- 将 RK3506 外部源码与当前 ESP32 仓库边界分开描述。
- 将实机“功能正常”与未提供的量化指标分开描述。
- 个人职责使用项目负责人确认，不使用浅克隆 Git 历史伪造贡献证明。
