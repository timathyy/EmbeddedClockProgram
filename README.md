# S800 智能联网时钟系统

本项目为上海交通大学嵌入式系统与接口技术 ARM 大作业。系统由 S800 板 MCU 端程序和 PC 端 PyQt5 上位机组成，实现本地独立运行、串口远程控制、数字孪生镜像、NTP 对时、天气联动、昼夜模式和事件数据看板。

学生信息：学号 524031910613，班级 2492。MCU 开机画面使用学号后 8 位 `31910613` 和姓名拼音 `TURUIFEN`。

## 目录结构

```text
大作业524031910613-涂瑞峰/
├── mcu/
│   ├── Inc/                 # TivaWare/课程提供头文件，保持原样
│   ├── Driverlib/           # 硬件驱动库，保持原样
│   ├── src/
│   │   └── main.c           # MCU 自编代码，所有模块已合并到单文件
│   └── obj/main.axf         # Keil 编译输出，可烧写文件
├── pc_host/
│   ├── main.py              # PC 上位机入口
│   ├── serial_worker.py     # 串口后台线程
│   ├── protocol.py          # 协议解析与命令生成
│   ├── twin_panel.py        # 数字孪生镜像面板
│   ├── ui_main_window.py    # 手写 PyQt5 UI 文件
│   ├── ntp_helper.py        # NTP 对时
│   ├── weather_helper.py    # 天气获取
│   ├── daynight_helper.py   # 自动昼夜模式
│   ├── data_logger.py       # 事件 CSV 记录
│   ├── chart_panel.py       # 数据可视化面板
│   └── requirements.txt     # Python 依赖
├── docs/
│   └── 大作业524031910613-涂瑞峰.pdf      # 简介文档
└── README.md                # 本文件，编译和运行说明
```

说明：题目推荐包含 `.ui` 文件。本项目当前 PC 端界面由 `ui_main_window.py` 直接手写生成，不依赖 Qt Designer 的 `.ui` 文件。

## MCU 端功能概述

MCU 端使用 TM4C1294NCPDT 和 S800 扩展板，代码集中在 `main.c`。程序以 1 ms SysTick 为系统时基，中断只置位轻量标志，主循环消费 5 ms、100 ms、200 ms、500 ms、1 s 等任务标志，避免阻塞式延时影响走时和串口响应。

主要模块如下：

1. `tick`：提供 `g_tick_ms`、软定时标志和 `Tick_TimedOut()`，用于按键防抖、蜂鸣计时、滚动显示、NTP 状态老化等。
2. `display`：通过 I2C 控制 TCA6424 和 PCA9557，支持 8 位七段数码管、字符段码、小数点、闪烁、高亮、LEFT/RIGHT 格式以及夜间模式显示限制。
3. `led`：实现 LED0 心跳、LED1 闹钟、LED2 编辑、LED3 UART 收发、LED4/5/6 天气、LED7 NTP 同步状态，以及 `*SET:LED` 直控接管。
4. `key`：实现 20 ms 防抖、800 ms 长按检测、按键队列、物理键与虚拟键统一处理。
5. `serial`：UART0 以 115200 8N1 工作，中断接收字节，主循环整理命令行，支持 `\r`、`\n`、`\r\n`，并对超长行返回 `ERROR LINE TOO LONG`。
6. `clock`：实现日期、时间、闹钟、闰年、月末进位、23:59:59 进位、闹钟触发和停止。
7. `scroll`：支持 `*SET:MSG` 滚动消息，文本保留原大小写，滚动完整一遍后自动返回时钟。
8. `beep`：蜂鸣器接在 PK5，支持远程蜂鸣和闹钟 200 ms 响/200 ms 停节奏。
9. `fsm_edit`：FUNC/SHIFT/ADD/SAVE 控制日期、时间、闹钟编辑，支持闪烁高亮、长按保存、5 s 无操作放弃。
10. `boot`：开机显示 LED/数码管全亮全灭、学号后 8 位、姓名拼音和版本号。
11. `protocol`：解析 `*SET`、`*GET`、`*RST`、`*PING`、`*NTP` 命令并主动上报 `*EVT` 事件。
12. `weather` 和 `ntp`：实现天气接收、天气 LED 联动、USER2 短显天气、NTP 同步状态、USER1 查询同步状态。

## PC 端功能概述

PC 上位机使用 Python 3.11 和 PyQt5。界面由 `main.py` 启动，主要由以下文件组成：

1. `serial_worker.py`：后台串口线程，自动扫描 COM 口，使用 115200 波特率，1 Hz 发送 `*PING` 并用 `*PONG` 判定在线状态，避免阻塞 UI。
2. `protocol.py`：封装命令生成函数和 MCU 返回行解析，支持日期、时间、闹钟多字段组合命令。
3. `twin_panel.py`：自绘 8 位七段数码管、8 位 LED 和虚拟按键，接收 MCU 的 `*EVT:DISP`、`*EVT:LED`、`*EVT:KEY` 后同步显示。
4. `ui_main_window.py`：搭建串口管理区、控制面板、日志页、数据看板页和状态栏。
5. `main.py`：连接按钮和业务逻辑，处理 PC→MCU 命令、MCU→PC 事件、NTP、天气、自动昼夜模式。
6. `ntp_helper.py`：请求 `ntp.aliyun.com`，生成 `*SET:DATE`、`*SET:TIME` 和 `*NTP SYNC`。
7. `weather_helper.py`：请求 `wttr.in`，把天气描述映射为 `SUN/CLD/OVC/RAI/SNO/FOG` 并下发 `*SET:WEA`。
8. `daynight_helper.py`：获取上海日出日落时间，根据当前时间自动发送 `*SET:MODE DAY/NIGHT`。
9. `data_logger.py` 和 `chart_panel.py`：把事件写入 `events.csv`，并在数据看板中绘制事件类型统计图。

## Python 环境安装

建议使用 Python 3.11。已在 Python 3.11.15 环境下按项目依赖编写。

```bash
cd pc_host
python -m venv .venv
.venv\Scripts\activate
pip install -r requirements.txt
python main.py
```

Linux/macOS 下激活虚拟环境时使用：

```bash
source .venv/bin/activate
```

## Keil uVision 编译与烧写

1. 打开 uVision 工程。
2. 将 MCU 自编源码放在 `mcu/src/main.c`，或者按老师要求直接把当前 `main.c` 加入工程。
3. 确认 `Inc/`、`Driverlib/` 等课程提供文件路径已经加入 Include Paths。
4. 编译工程，生成 `obj/main.axf`。
5. 连接 S800 板并下载程序。
6. 复位后观察开机画面，完成后进入时钟显示。

## 串口连接

PC 端连接步骤：

1. 用 USB 虚拟串口连接 S800 板和 PC。
2. 启动 `python main.py`。
3. 点击“刷新COM”，选择 USB 串口。
4. 点击“连接”。状态灯由灰色变为绿色表示已经收到 `*PONG`。
5. 默认串口参数为 115200 baud、8N1。

## 常用协议命令

```text
*PING
*RST
*GET:DATE
*GET:TIME
*GET:ALARM
*GET:DISP
*GET:FORMAT
*SET:DATE YEAR MONTH DATE 2026 06 25
*SET:TIME HOUR MINUTE SECOND 23 59 50
*SET:ALARM HOUR MINUTE SECOND 7 30 0
*SET:ALARM OFF
*SET:DISP ON
*SET:DISP OFF
*SET:FORMAT LEFT
*SET:FORMAT RIGHT
*SET:MSG Hello_S800
*SET:BEEP 500
*SET:LED AA
*SET:LED 00
*SET:WEA 32 SUN
*SET:MODE DAY
*SET:MODE NIGHT
*SET:KEY FUNC
*NTP SYNC
```

说明：`*SET:LED 00` 和 `*RST` 会退出 LED 直控接管；`*SET:MSG` 的文本部分保留原大小写。

## 功能测试建议

1. 开机测试：复位 S800 板，观察 LED/数码管全亮全灭、学号、姓名拼音、版本号和时钟显示。
2. 时间测试：发送 `*SET:TIME HOUR MINUTE SECOND 23 59 50`，观察跨日进位。
3. 日期测试：发送闰年和月末日期，验证 02/29、月末进位。
4. 闹钟测试：设置接近当前时间的闹钟，验证到点响铃、LED1 快闪、10 s 内自动停止、FUNC 可立即停止。
5. 显示格式测试：点击 LEFT/RIGHT，检查数码管和 PC 镜像方向一致，小数点跟随正确。
6. 滚动消息测试：发送小于等于 8 字符和大于 8 字符的消息，观察静态短显和滚动回到时钟。
7. 远程蜂鸣测试：发送 `*SET:BEEP 100`、`*SET:BEEP 500`、`*SET:BEEP 2000`。
8. LED 直控测试：发送 `*SET:LED AA`、`*SET:LED 55`、`*SET:LED 00`。
9. NTP 测试：点击 PC 端 NTP 对时按钮，或按下 USER1 后观察 PC 自动对时。
10. 天气测试：点击更新天气，或等待自动天气定时器，随后短按 USER2 显示天气。
11. 昼夜模式测试：点击 DAY/NIGHT，或勾选自动昼夜模式，观察夜间仅显示时分 4 位且 LED 仅保留心跳。
12. 日志和看板测试：观察收发日志颜色、时间戳和数据看板事件统计。

## 常见问题

1. 如果 PC 端无法连接串口，先确认 Keil 调试器没有占用虚拟串口，再点击“刷新COM”。
2. 如果天气或日出日落失败，检查 PC 是否联网；程序会弹窗或在日志中记录错误。
3. 如果 NTP 同步失败，检查网络和 `ntp.aliyun.com` 是否可访问。
4. 如果 PC 显示与实物不同步，先确认 MCU 正在持续上报 `*EVT:DISP` 和 `*EVT:LED`。
5. 如果老师要求 `.ui` 文件，当前项目需要补充 Qt Designer 版 `ui/main_window.ui`，否则以手写 `ui_main_window.py` 说明。
