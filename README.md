# 小印 Xiaoyin · ESP32-S3 智能语音助手

> 基于开源项目 [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32)（小智 AI 聊天机器人）二次开发的 ESP32-S3 语音助手。
> 在保留上游完整语音交互与 MCP 多端控制能力的基础上，**自研串口唤醒机制**、**接入 STM32 协处理器实现外设联动**，并**新增 2.0 寸 LCD 驱动库**。

![platform](https://img.shields.io/badge/platform-ESP32--S3-blue) ![framework](https://img.shields.io/badge/framework-ESP--IDF%20%2B%20LVGL-green) ![llm](https://img.shields.io/badge/LLM-Qwen%20%2F%20DeepSeek-orange) ![license](https://img.shields.io/badge/license-MIT-lightgrey)

## 项目简介

小印是一款以 ESP32-S3 为核心、接入 Qwen / DeepSeek 等大模型的智能语音助手。它作为语音交互入口，通过 **MCP（Model Context Protocol）** 协议将大模型的决策能力映射到真实硬件设备上，实现「语音 → 大模型 → 设备控制」的完整闭环。

本项目基于小智 v2 分支二次开发，针对**嵌入式多机协同**与**小尺寸交互屏**两个真实需求做了深度定制，主要工作如下：

| 二次开发内容 | 说明 |
| --- | --- |
| 🔔 串口唤醒机制 | 外部 MCU（STM32）可通过 UART 指令远程唤醒 / 挂断语音助手，支持状态机感知的安全决策 |
| 🖥️ 2.0 寸 LCD 驱动库 | SPI 多驱动支持（ST7789 / ST7735 / ST7796 / ILI9341 / GC9A01），手写 GC9107 初始化序列 |
| 🔗 STM32 协处理器联动 | 通过 MCP 协议注册自定义工具，让大模型直接操控热敏打印机与扩展屏 |

---

## 二次开发亮点

### 1. 串口唤醒机制

在原生的「唤醒词检测（Wakenet）」之外，新增一条**串口唤醒通道**，使语音助手不再局限于语音唤醒，可被任意主控设备远程触发，适用于车载中控、桌面机器人、IoT 网关等多机协同场景。

- **硬件链路**：ESP32-S3 UART2 ↔ STM32 协处理器，`115200` 波特率，TX=`GPIO17`、RX=`GPIO18`
- **实现方式**：独立 FreeRTOS 后台任务逐行解析串口数据，采用**基于设备状态机的安全唤醒决策**

| 收到指令 | 设备当前状态 | 处理动作 |
| --- | --- | --- |
| `WAKE` | `Idle`（空闲） | 调用 `WakeWordInvoke("你好小智")` 直接唤醒进入对话 |
| `WAKE` | `Listening` / `Speaking` | 调用 `ToggleChatState()` 挂断当前对话 |
| `WAKE` | `Starting` / `Connecting` / `Activating` | 安全忽略，避免非法状态迁移 |
| `IDLE` | `Listening` / `Speaking` | 挂断当前对话 |

- **可靠性**：每条指令均回传 `OK` / `UNKNOWN` 应答，便于主控侧确认与重试；行缓冲上限保护防止长数据溢出
- **核心代码**：`main/boards/bread-compact-wifi-lcd/compact_wifi_board_lcd.cc` 中的 `InitializeStm32Uart()`

### 2. 2.0 寸 LCD 驱动库

为适配 2.0 寸 SPI 屏幕，扩展了板级显示驱动，支持多种屏型一键切换，并针对国产 GC9A01 / GC9107 面板补齐了完整初始化序列。

- **总线**：SPI3（MOSI=`GPIO47`、CLK=`GPIO21`、CS=`GPIO41`、DC=`GPIO40`、RST=`GPIO45`、BL=`GPIO42`）
- **支持驱动**：`ST7789`（240×320 / 240×280 / 240×240 / 170×320 / 172×320 等）、`ST7735`、`ST7796`、`ILI9341`、`GC9A01`
- **手写 GC9107 初始化序列**：20+ 条寄存器配置，涵盖电压基准、gamma 曲线、色阶、坐标偏移等，解决 GC9107 屏默认白屏 / 花屏问题
- **可配置项**：分辨率、偏移、镜像、反色、XY 交换、RGB 顺序，全部通过 Kconfig 菜单（`CONFIG_LCD_*`）切换
- **核心代码**：`main/boards/bread-compact-wifi-lcd/config.h`、`compact_wifi_board_lcd.cc`

### 3. STM32 协处理器联动 + MCP 工具

打通了「大模型 ↔ ESP32 ↔ STM32 ↔ 外设」的完整链路，让 AI 在对话中即可自主操控硬件。

- 定义 JSON 指令协议，通过 UART 下发：
  - `{"cmd":"print","content":"..."}` —— 控制热敏打印机
  - `{"cmd":"ui_alert","message":"..."}` —— 主控屏幕弹窗
- 通过 MCP 协议注册自定义工具，大模型可自主调用：
  - `打印机.打印文本`：让连接的打印机打印指定文本
  - `界面.弹出提示`：在主控屏幕上弹出提示框
- **核心代码**：`main/boards/bread-compact-wifi/uart.h`

---

## 硬件平台

| 模块 | 说明 | 关键引脚 |
| --- | --- | --- |
| 主控 | ESP32-S3 | — |
| 音频输入 | I2S 麦克风（Simplex） | WS=`GPIO4`、SCK=`GPIO5`、DIN=`GPIO6` |
| 音频输出 | I2S 功放 / 喇叭 | DOUT=`GPIO7`、BCLK=`GPIO15`、LRCK=`GPIO16` |
| 显示 | 2.0 寸 SPI LCD | MOSI=`47`、CLK=`21`、CS=`41`、DC=`40`、RST=`45`、BL=`42` |
| 交互 | LED / 按键 | LED=`48`、BOOT=`0`、音量+ =`38`、音量− =`39` |
| 协处理器 | STM32（UART 联动） | ESP32 TX=`17`、RX=`18` |
| 扩展外设 | 热敏打印机、扩展屏（经 STM32） | — |

## 软件架构

```
┌─────────────┐   MCP 协议    ┌──────────────────┐
│ Qwen/DeepSeek│ ◄──────────► │  xiaozhi-esp32 v2 │
│   大模型      │   (WebSocket) │   (本项目主体)     │
└─────────────┘               │  ┌────────────┐  │
                              │  │ 唤醒词引擎  │  │  AFE / Wakenet
                              │  │ 串口唤醒   │  │  ← 二次开发
                              │  │ LVGL 显示  │  │  ← 2.0寸 LCD 库
                              │  │ MCP 工具   │  │  ← STM32 联动
                              │  └────────────┘  │
                              └───────┬──────────┘
                                      │ UART2
                              ┌───────▼──────────┐
                              │ STM32 协处理器    │
                              │ 打印机 / 扩展屏   │
                              └──────────────────┘
```

- 框架：ESP-IDF + LVGL（图形界面）
- 唤醒：Espressif AFE + Wakenet 唤醒词引擎
- 通信：WebSocket 接入大模型，MCP 协议实现设备控制

## 目录结构

```
xiaoyin-esp32-s3/
├── main/
│   ├── application.cc               # 应用主逻辑（对话状态机）
│   ├── audio/wake_words/            # 唤醒词引擎（AFE / Wakenet）
│   ├── boards/
│   │   ├── bread-compact-wifi/      # ★ 基础板：uart.h 定义 STM32 联动 + MCP 工具
│   │   └── bread-compact-wifi-lcd/  # ★ LCD 板：串口唤醒 + 2.0寸 LCD 驱动库
│   ├── display/                     # 显示抽象层（LVGL）
│   ├── led/  protocols/  audio/     # 指示灯 / 通信协议 / 音频链路
│   └── assets/                      # 字体、图标、语言包等资源
├── partitions/                      # 分区表（v1 / v2）
├── scripts/                         # 资源生成与转换脚本
├── docs/                            # 说明文档
├── sdkconfig.defaults*              # 各芯片默认配置
├── CMakeLists.txt
├── README.md
└── LICENSE
```

> ★ 标记的目录为本项目二次开发的核心改动位置。

## 构建方法

### 1. 准备 ESP-IDF 环境

安装 ESP-IDF v5.x，并激活环境：

```bash
idf.py --version
```

### 2. 配置目标芯片与板型

```bash
idf.py set-target esp32s3
idf.py menuconfig
```

在菜单中配置：

- `XIAOZHI` → `Board Type` 选择 **`bread-compact-wifi-lcd`**
- `XIAOZHI` → LCD 屏型选择对应分辨率（如 `CONFIG_LCD_ST7789_240X320`）
- 配置 Wi-Fi 与大模型服务端（可选：使用官方服务器或自建服务）

### 3. 编译与烧录

```bash
idf.py build
idf.py -p COMx flash monitor
```

## 二次开发改动清单

| 文件 | 改动内容 |
| --- | --- |
| `main/boards/bread-compact-wifi-lcd/compact_wifi_board_lcd.cc` | 新增 `InitializeStm32Uart()` 串口唤醒（WAKE/IDLE 状态机）、扩展多驱动 LCD 初始化、GC9107 初始化序列 |
| `main/boards/bread-compact-wifi-lcd/config.h` | 扩展 LCD 屏型定义（GC9A01 / CUSTOM / 2.0寸 240×320 等）与完整引脚映射 |
| `main/boards/bread-compact-wifi/uart.h` | 新增 STM32Controller：UART 初始化 + MCP 工具注册（打印机 / 界面弹窗） |
| `main/boards/bread-compact-wifi/compact_wifi_board.cc` | 接入 STM32 串口联动 |

## 致谢与许可

- 本项目基于 [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32)（小智 AI 聊天机器人）二次开发，感谢原作者与社区贡献者。
- 上游项目由深圳芯智未来科技有限公司与社区维护，采用 **MIT** 许可证。
- 本仓库同样以 **MIT** 许可发布，二次开发部分版权归本项目作者所有。详见 [LICENSE](LICENSE)。
