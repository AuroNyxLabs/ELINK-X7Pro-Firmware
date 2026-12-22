# ELINK OS · 墨云芯 X7 Pro 离线长续航固件（主固件仓）

[简体中文](#简体中文) | [English](#english) | [上游 BoBoOS 原始说明](README-UPSTREAM.md)

> **默认离线 · 极致续航 · 可自由定制的 Windows Phone 风格非对称墨水屏桌面**
>
> 基于 [BoBo-Firmware](https://github.com/xzgzszrh/BoBo-Firmware) (`v2.5.7`, MPL-2.0) 与 [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) (MIT) 深度定制开发。
> 配套思澈 SF32LB57 板级编译仓：[AuroNyxLabs/ELINK-X7Pro-Sifli](https://github.com/AuroNyxLabs/ELINK-X7Pro-Sifli)

### 真机实拍 · Real Hardware Showcase

| 日间非对称方块首页 (Day Metro Home) | 夜间反色首页 (Night Mode) | 显示与方块布局设置 (Settings) | 先天八卦待机锁屏 (Bagua Sleep) |
| :---: | :---: | :---: | :---: |
| <img src="docs/images/x7pro-home-day.jpg" width="210" alt="ELINK X7 Pro Day Metro Home" /> | <img src="docs/images/x7pro-home-night.jpg" width="210" alt="ELINK X7 Pro Night Metro Home" /> | <img src="docs/images/x7pro-settings-display.jpg" width="210" alt="ELINK X7 Pro Display & Tile Layout Settings" /> | <img src="docs/images/x7pro-bagua-sleep.jpg" width="240" alt="ELINK X7 Pro Pure Bagua Sleep Screen" /> |

---

## 简体中文

### 一、为什么做这个固件？

墨云芯 X7 Pro（思澈 SF32LB57 + 4.7 英寸 684×1216 E0470A03 墨水屏）拥有极佳的机身手感与翻页速度，但原厂系统偏向云端、AI 语音和固定布局。**ELINK Edition** 以「**回归纯粹阅读、掌控无线电与数据主权、超越标称续航、高度可玩可定制**」为原则重构了系统体验：

1. **有界 Windows Phone 非对称方块首页（支持 `5–12` 块动态布局）**
   - **开箱即用（默认 8 块精简阅读布局）**：无需任何云账号、后端服务器或外部配置，装上就能用：
     - `正在阅读`（真实 EPUB 图书封面大图，固定首位）
     - `书架`、`阅读统计`、`番茄钟`、`传书`、`夜间`、`应用`、`设置`
   - **可选内建进阶模块**（随需开关）：
     - `背单词`：内置离线 **FSRS-5** 记忆曲线背词系统（双键「认识 / 不认识」、音节分割点、双标签零截断翻页详情、支持离线 MP3 英音发音）。
     - `今日待办`：离线可勾选待办清单（完成带删除线，本地修改队列化）。
     - `本地同步`：手动一键局域网 HTTP 同步与校时（同步完立即硬断 Wi-Fi，默认零后台联网）。
   - **支持第三方应用固定到首页（`app:<id>`）**：未来安装更多 Lua 轻应用或原生 ELF 应用（兼容 BoBo App SDK API 1–8）时，系统自动发现并允许把常用应用固定为首页方块（上限 `12` 块），其余应用全部归入 `应用` 抽屉。
   - **防锁死与不撞缝排版**：核心三项（`正在阅读`、`书架`、`设置`）不可误删；从 `5` 块到 `12` 块每一档都配有独立交错非对称瀑布流几何算法（屏幕利用率 `92.3%–95.9%`，最小方块 `156×175 px`，相邻区域永不共列缝）。

2. **设备端可视化自定义 + TF 卡 JSON 配置**
   - **机身直接改**：进入 **`设置 › 显示与锁屏 › 首页 › 首页方块布局`**，触控即可：
     - 增删方块（严格受 `5–12` 上下限保护）
     - 调节排列顺序（`上` / `下`，靠前槽位自动获得更大方块面积）
     - 独立切换每个方块的 **`黑底` / `白底`**（阴阳反差自由配）
     - 一键切换 **`精简 8块`** 与 **`全功能 11块`** 预设
   - **开发者 JSON 配置**：自动同步持久化至 TF 卡 `/elink/home_layout.json`，支持直接编辑、版本管理与社区分享：
     ```json
     {
       "version": 1,
       "min_tiles": 5,
       "max_tiles": 12,
       "tiles": [
         { "id": "reading",  "black": false },
         { "id": "shelf",    "black": true  },
         { "id": "stats",    "black": false },
         { "id": "pomodoro", "black": true  },
         { "id": "transfer", "black": false },
         { "id": "invert",   "black": true  },
         { "id": "apps",     "black": false },
         { "id": "settings", "black": true  }
       ]
     }
     ```
     固定第三方应用示例：`{ "id": "app:your-app-slug", "black": true, "label": "自定义名称" }`。

3. **深度续航与电源架构优化**
   - **默认彻底离线**：无云端账号、无 AI 语音/闪念胶囊后台、无定时扫描与心跳（`WIFI powered=0`）。
   - **翻页间隙硬件 DEEP 深度休眠**：配合板级仓电源补丁，X7 Pro 真机实测待机 **硬件 DEEP 休眠驻留率达 `97.35%`**，空闲自动降频至 `48 MHz`，电池 ADC 采样周期优化至 `60 s`，彻底消除电池冷启动 120 秒满载空转。
   - **全局统一被动式「电池内百分比」胶囊**：首页、书架、设置、应用、传书及阅读器底栏完全统一，严格被动随交互重绘（零定时刷屏唤醒），充电闪电标直接绑定真实硬件充电引脚（`powerManager.isCharging()`），拔线或充满不虚标。

4. **全系统统一 SemiBold 字重与极简先天八卦锁屏**
   - 全系统 UI 字体统一流式加载完整 20,902 字 `BoBoSerifSC-Regular.ttf` 并施加均匀 `em/30` SemiBold（`~600`）轮廓加粗，彻底消除中英文与粗细混排；阅读器正文字体保持独立可调。
   - 默认待机锁屏为纯净居中 **先天八卦 · 太极阴阳**（无文字、无时钟、零 RTC 唤醒），也可在 `设置 › 显示与锁屏 › 锁屏` 自由切回图书封面或自定义壁纸。

### 二、可选 TF 卡扩展目录（零隐私硬编码）

本仓库不包含任何个人书籍、词库、Token 或私有 IP：

- `/elink/home_layout.json`：首页方块布局（在设置里修改时自动生成）。
- `/elink/decks/ielts_3661.tsv` + `.idx`（可选离线词库）：Tab 分隔列为 `id\tword\tsyllables\tphonetic\tpos\tmeaning\tex_en\tex_zh\troots\tmemory`；可选离线发音音频放于 `/elink/audio/<id/100:02d>/<id:04d>.mp3`。
- `/.epd/box_config.cfg` + `/.epd/x7_box_token.tok`（可选自托管局域网同步）：
  - `box_config.cfg` 写入你自己的局域网服务地址，例如 `192.168.1.10:8790`
  - `x7_box_token.tok` 写入 Bearer Token（系统绝不打印日志或回显）
  - 协议接口：`GET /v1/health`（返回 `{"server_epoch": <unix秒>}` 即时同步设备时钟）、`GET /v1/x7/today.json`、`POST /v1/x7/ops`。

### 三、如何编译？

请前往配套思澈板级仓 [**AuroNyxLabs/ELINK-X7Pro-Sifli**](https://github.com/AuroNyxLabs/ELINK-X7Pro-Sifli) 查看完整的 macOS Apple Silicon / Linux 编译指南与 A/B 分区安全刷机边界说明。

### 四、特别致谢

本项目完全站在巨人肩膀上完成二次开发，由衷感谢以下开源项目与开发者们的无私奉献：

- **衷心感谢 [BoBo OS](https://github.com/xzgzszrh/BoBo-Firmware) 与 [BoBo-Sifli](https://github.com/xzgzszrh/BoBo-Sifli) 的作者 `xzgzszrh` 及各位贡献者**：本项目核心固件架构、墨水屏 16 阶波形管线、触控手势与轻应用 SDK 均基于 BoBo OS 开源基线二次开发，没有他们的扎实工程与开放精神，就没有本固件。
- **衷心感谢思澈科技（[OpenSiFli](https://github.com/OpenSiFli)）**：感谢开源 [SiFli-SDK](https://github.com/OpenSiFli/SiFli-SDK) 与 [SiFli-EPD-Platform](https://github.com/OpenSiFli/SiFli-EPD-Platform)，让社区开发者得以在 SF32LB57 墨水屏平台上自由探索硬件底层、低功耗与显示驱动。
- **感谢 [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) 与 [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk) 社区**：提供了优秀的 EPUB 排版阅读引擎、字体渲染与硬件抽象基础。

---

## English

### Overview

**ELINK Edition** is an offline-first, ultra-endurance custom firmware fork for **MoYunXin X7 Pro** (SiFli `SF32LB57`, 4.7" `684×1216` E0470A03 E-Ink panel), built on [BoBo-Firmware](https://github.com/xzgzszrh/BoBo-Firmware) (`v2.5.7`, MPL-2.0) and [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) (MIT).
Companion board repository: [AuroNyxLabs/ELINK-X7Pro-Sifli](https://github.com/AuroNyxLabs/ELINK-X7Pro-Sifli).

### Key Features

1. **Bounded Windows Phone Asymmetric Metro Home (`5–12` Tiles)**
   - **Clean Public Default (8 Tiles)**: Ready out of the box with zero cloud accounts or servers — `Reading (Live EPUB Cover)`, `Bookshelf`, `Reading Stats`, `Pomodoro`, `Transfer`, `Night Mode`, `Apps`, `Settings`.
   - **Optional Built-In Power Modules**: Toggle anytime — Offline **FSRS-5** Vocabulary Card (`vocab`), Checkable Todos (`todos`), and One-Shot Manual LAN Sync (`sync`).
   - **Third-Party Lua / ELF App Pinning**: Any installed app under `/apps/<slug>/` (BoBo App SDK API 1–8) is automatically discovered and can be pinned as `"app:<slug>"` up to `MAX = 12` tiles, while `Apps` holds the full launcher.
   - **Dedicated Staggered Masonry (`N = 5..12`)**: Core tiles (`reading`, `shelf`, `settings`) are protected from accidental lockout. Every tile count `5..12` uses its own asymmetric staggered geometry (`92.3%–95.9%` screen fill, minimum tile `156×175 px`, zero repeated vertical seams).

2. **In-Device Layout Editor & Developer JSON (`/elink/home_layout.json`)**
   - On device: **Settings › Display & Lock › Home › 首页方块布局** — toggle tiles within `5–12`, reorder priority (earlier = larger area), flip **Black / White** polarity independently per tile, or switch presets (`8-tile Reader` / `11-tile Full`).
   - Developers can also version-control or share `/elink/home_layout.json` directly on the TF card.

3. **Ultra-Endurance E-Ink Power Architecture**
   - Strictly offline by default (`WIFI powered=0`, zero AI voice/cloud daemons, zero background timers).
   - Paired with [ELINK-X7Pro-Sifli](https://github.com/AuroNyxLabs/ELINK-X7Pro-Sifli): measured **`97.35%` hardware DEEP sleep residency** at idle, `48 MHz` idle CPU scaling, `60 s` battery ADC sampling, and zero 120-second cold-boot busy-spin on battery.
   - Unified passive percentage-inside-battery capsule across Home, Settings, Bookshelf, Apps, Transfer, and Reader status bar (zero periodic timer redraws; charging indicator bound to the real hardware charger STAT pin).

4. **Uniform SemiBold UI Typography & Pure Bagua Sleep Screen**
   - Uniform `em/30` SemiBold (`~600`) outline weight across all 20,902 CJK + Latin UI glyphs; reader fonts remain independent.
   - Default sleep screen: pure centered **Bagua Taiji** (zero text, zero clock, zero RTC wakeups); switchable to Book Cover or custom wallpaper in Settings.

### Acknowledgements & License

This project is a derivative open-source fork standing on the shoulders of extraordinary upstream work. Deepest gratitude to:

- **[BoBo OS](https://github.com/xzgzszrh/BoBo-Firmware) & [BoBo-Sifli](https://github.com/xzgzszrh/BoBo-Sifli) (`xzgzszrh` and contributors)** — whose MPL-2.0 open-source firmware, E-Ink grayscale pipeline, touch gestures, and App SDK form the foundation of this project.
- **SiFli / [OpenSiFli](https://github.com/OpenSiFli)** — for open-sourcing [SiFli-SDK](https://github.com/OpenSiFli/SiFli-SDK) and [SiFli-EPD-Platform](https://github.com/OpenSiFli/SiFli-EPD-Platform), making community firmware engineering on `SF32LB57` possible.
- **[CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader)** (MIT) and **[FreeInk SDK](https://github.com/Free-Ink/freeink-sdk)** contributors for the EPUB reader engine and display libraries.

**Licenses:**
- ELINK modifications and upstream BoBoOS contributions: **MPL-2.0** ([LICENSE](LICENSE)).
- Upstream CrossPoint Reader components: **MIT** ([licenses/MIT-CrossPoint-Reader.txt](licenses/MIT-CrossPoint-Reader.txt)).
- Fonts: **SIL OFL 1.1** ([assets/fonts/OFL.txt](assets/fonts/OFL.txt)).
- Full third-party notices: [NOTICE.md](NOTICE.md) and [README-UPSTREAM.md](README-UPSTREAM.md).
