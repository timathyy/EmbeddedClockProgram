# main.py
# PC上位机程序入口与主窗口逻辑

import sys
from datetime import datetime

from PyQt5.QtCore import QTimer
from PyQt5.QtGui import QColor, QTextCharFormat, QTextCursor
from PyQt5.QtWidgets import QApplication, QMainWindow, QMessageBox

from ui_main_window import Ui_MainWindow
from serial_worker import SerialWorker
from protocol import (
    ProtocolParser, build_get, build_set_alarm, build_set_beep, build_set_date,
    build_set_display, build_set_format, build_set_key, build_set_led,
    build_set_message, build_set_mode, build_set_time, parse_date_fields,
    parse_disp_event, parse_led_event, parse_time_fields
)
from ntp_helper import NtpHelper
from weather_helper import WeatherHelper
from daynight_helper import DayNightHelper  # 新增：昼夜时间助手


class MainWindow(QMainWindow, Ui_MainWindow):
    # 主窗口类

    def __init__(self) -> None:
        # 初始化窗口
        super().__init__()                  # 初始化父类
        self.setupUi(self)                  # 创建UI
        self.parser = ProtocolParser()      # 协议解析器
        self.serial_worker = SerialWorker() # 串口线程
        self.ntp_helper = NtpHelper()       # NTP工具
        self.weather_helper = WeatherHelper("Shanghai") # 天气工具
        self.daynight_helper = DayNightHelper() # 昼夜工具，默认上海
        self._connect_signals()             # 连接信号
        self.refresh_ports()                # 扫描串口

        # 天气自动更新：使用 QTimer，但仅在串口连接且勾选时启动
        self.weather_timer = QTimer(self)
        self.weather_timer.timeout.connect(self.update_weather)
        self.weather_timer.setInterval(30 * 60 * 1000) # 30 分钟

        # 自动昼夜模式检测：每1分钟检查一次是否需要切换
        self.mode_timer = QTimer(self)
        self.mode_timer.timeout.connect(self._check_and_update_mode)
        self.mode_timer.setInterval(60 * 1000) # 1 分钟

        self.format = True # 默认格式为LEFT

        # 初始不自动启动，等串口连接信号触发
        # ...existing code...

    def _connect_signals(self) -> None:
        # 连接所有信号槽
        self.refresh_port_button.clicked.connect(self.refresh_ports) # 刷新串口
        self.connect_button.clicked.connect(self.connect_serial) # 连接串口
        self.disconnect_button.clicked.connect(self.disconnect_serial) # 断开串口
        self.manual_send_button.clicked.connect(self.send_manual_command) # 手动发送
        self.manual_command_edit.returnPressed.connect(self.send_manual_command) # 回车发送

        self.serial_worker.line_received.connect(self.on_line_received) # 接收行
        self.serial_worker.line_sent.connect(lambda line: self.append_log("→", line, "send")) # 发送行
        self.serial_worker.connection_changed.connect(self.on_connection_changed) # 连接变化
        self.serial_worker.latency_updated.connect(self.on_latency_updated) # 延迟变化
        self.serial_worker.error_occurred.connect(self.on_serial_error) # 串口错误

        self.set_date_button.clicked.connect(self.send_date_command) # 设置日期
        self.get_date_button.clicked.connect(lambda: self.send_command(build_get("DATE"))) # 查询日期
        self.set_time_button.clicked.connect(self.send_time_command) # 设置时间
        self.get_time_button.clicked.connect(lambda: self.send_command(build_get("TIME"))) # 查询时间
        self.set_alarm_button.clicked.connect(self.send_alarm_command) # 设置闹钟
        self.alarm_off_button.clicked.connect(lambda: self.send_command(build_set_alarm(off=True))) # 关闭闹钟
        self.get_alarm_button.clicked.connect(lambda: self.send_command(build_get("ALARM"))) # 查询闹钟
        self.display_on_button.clicked.connect(lambda: self.send_command(build_set_display(True))) # 显示开
        self.display_off_button.clicked.connect(lambda: self.send_command(build_set_display(False))) # 显示关
        self.get_display_button.clicked.connect(lambda: self.send_command("*GET:DISP")) # 读取显示（新增）
        self.format_left_button.clicked.connect(lambda: self.send_command(build_set_format("LEFT"))) # LEFT
        self.format_right_button.clicked.connect(lambda: self.send_command(build_set_format("RIGHT"))) # RIGHT
        self.get_format_button.clicked.connect(lambda: self.send_command("*GET:FORMAT")) # 读取格式（新增）
        self.send_message_button.clicked.connect(lambda: self.send_command(build_set_message(self.message_edit.text()))) # 消息
        self.beep_button.clicked.connect(lambda: self.send_command(build_set_beep(self.beep_spin.value()))) # 蜂鸣
        self.led_button.clicked.connect(lambda: self.send_command(build_set_led(self.led_edit.text()))) # LED直控
        self.reset_button.clicked.connect(lambda: self.send_command("*RST")) # 复位
        self.ntp_button.clicked.connect(self.sync_ntp) # NTP对时
        self.weather_button.clicked.connect(self.update_weather) # 天气更新
        self.auto_weather_check.stateChanged.connect(lambda _: self._update_timers_based_on_state())
        self.auto_mode_check.stateChanged.connect(lambda _: self._update_timers_based_on_state())
        self.day_button.clicked.connect(lambda: self.send_command(build_set_mode("DAY"))) # 白天
        self.night_button.clicked.connect(lambda: self.send_command(build_set_mode("NIGHT"))) # 夜间
        self.twin_panel.key_clicked.connect(lambda name: self.key_clicked_connection(name)) # 虚拟按键
        self.exit_action.triggered.connect(self.close) # 退出
        self.show_caps.clicked.connect(lambda: self.send_command("*geT:TiMe"))
        self.show_spaces.clicked.connect(lambda: self.send_command("*SET :   BEEP   500"))
        self.show_error.clicked.connect(lambda: self.send_command("*SET"))

    def key_clicked_connection(self, name: str) -> None:
        # 虚拟按键点击连接
        if name == "USER1":
            self.sync_ntp()
        self.send_command(build_set_key(name)) # 发送按键命令

    def refresh_ports(self) -> None:
        # 刷新串口列表
        ports = SerialWorker.list_serial_ports() # 获取串口
        self.port_combo.clear()             # 清空下拉框
        self.port_combo.addItems(ports)     # 添加串口

    def connect_serial(self) -> None:
        # 连接串口
        port = self.port_combo.currentText() # 当前串口
        if not port:
            QMessageBox.warning(self, "串口", "没有可用串口") # 提示
            return                          # 返回
        self.serial_worker.open_port(port, 115200) # 打开串口

    def disconnect_serial(self) -> None:
        # 断开串口
        self.serial_worker.close_port()     # 关闭串口

    def send_command(self, command: str) -> None:
        # 发送命令到MCU
        if not command.strip():
            return                          # 空命令不发送
        self.serial_worker.send_line(command) # 发送命令

    def send_manual_command(self) -> None:
        # 发送手动命令
        command = self.manual_command_edit.text().strip() # 读取文本
        self.send_command(command)          # 发送命令
        self.manual_command_edit.clear()    # 清空输入

    def send_date_command(self) -> None:
        # 按组合方式发送日期命令
        date_value = self.date_edit.date()  # 获取日期
        fields = parse_date_fields(self.date_combo.currentText()) # 获取字段组合
        year = date_value.year() if "YEAR" in fields else None # 年
        month = date_value.month() if "MONTH" in fields else None # 月
        day = date_value.day() if "DATE" in fields else None # 日
        self.send_command(build_set_date(year, month, day, fields=fields)) # 发送命令

    def send_time_command(self) -> None:
        # 按组合方式发送时间命令
        time_value = self.time_edit.time()  # 获取时间
        fields = parse_time_fields(self.time_combo.currentText()) # 获取字段组合
        hour = time_value.hour() if "HOUR" in fields else None # 时
        minute = time_value.minute() if "MINUTE" in fields else None # 分
        second = time_value.second() if "SECOND" in fields else None # 秒
        self.send_command(build_set_time(hour, minute, second, fields=fields)) # 发送命令

    def send_alarm_command(self) -> None:
        # 按组合方式发送闹钟命令
        time_value = self.alarm_time_edit.time() # 获取时间
        fields = parse_time_fields(self.alarm_combo.currentText()) # 获取字段组合
        hour = time_value.hour() if "HOUR" in fields else None # 时
        minute = time_value.minute() if "MINUTE" in fields else None # 分
        second = time_value.second() if "SECOND" in fields else None # 秒
        self.send_command(build_set_alarm(hour, minute, second, fields=fields)) # 发送命令

    def on_line_received(self, line: str) -> None:
        # 处理收到的一行文本
        parsed = self.parser.parse_line(line) # 解析文本
        self.append_log("←", line, parsed.kind.lower()) # 写日志
        if parsed.kind == "PONG":
            self.serial_worker.mark_pong()  # 更新心跳
        elif parsed.kind == "ERROR":
            self.status_bar.showMessage(line, 3000) # 状态栏提示
        elif parsed.kind == "OK":
            self.handle_OK(parsed.name, parsed.args, line)
        elif parsed.kind == "EVT":
            if parsed.name in ("LED", "DISP"):
                self.serial_worker.mark_event_heartbeat() # 用MCU每秒事件维持在线状态
            self.handle_event(parsed.name, parsed.args, line) # 处理事件

    def handle_event(self, name: str, args: list, raw_line: str) -> None:
        # 处理MCU事件
        self.event_logger.log_event(name, " ".join(args)) # 记录事件
        if name == "DISP":
            data = parse_disp_event(args)   # 解析显示事件
            self.twin_panel.set_display(data["text"], data["dp_mask"]) # 更新镜像
            if self.format:
                if args[0][5] != '_':
                    self.status_mode.setText("MODE: DAY")
                else:
                    self.status_mode.setText("MODE: NIGHT")
            else:
                if args[0][2] != '_':
                    self.status_mode.setText("MODE: DAY")
                else:
                    self.status_mode.setText("MODE: NIGHT")
        elif name == "LED":
            self.twin_panel.set_leds(parse_led_event(args)) # 更新LED
            # 用LED灯的点亮来判断闹钟是否处于打开状态
            if args[0][1] in ('2', '3', '6', '7', 'E', 'F', 'A', 'B'):
                self.status_alarm.setText("ALARM: ON")
            else:
                self.status_alarm.setText("ALARM: OFF")
        elif name == "KEY":
            key_name = args[0] if args else "" # 按键名
            self.twin_panel.flash_key(key_name) # 高亮按键
            if key_name.upper() == "USER1":
                self.sync_ntp()             # USER1自动对时
        elif name == "MODE":
            mode = args[0] if args else "DAY" # 模式
            self.twin_panel.set_mode(mode)  # 更新模式
            self.status_mode.setText("MODE: " + mode.upper()) # 更新状态栏
        elif name == "ALARM":
            self.status_alarm.setText("ALARM: ON") # 更新闹钟状态
        elif name == "ALARM_OFF":
            self.status_alarm.setText("ALARM: OFF") # 更新闹钟状态

    def handle_OK(self, name: str, args: list, raw_line: str) -> None:
        if args:
            if args[0] == "LEFT":
                self.status_format.setText("FORMAT: LEFT")
                self.format = True
            elif args[0] == "THGIR":
                self.status_format.setText("FORMAT: RIGHT")
                self.format = False

    def on_connection_changed(self, online: bool) -> None:
        # 更新连接显示
        if online:
            self.status_label.setText("● 在线") # 在线文本
            self.status_label.setStyleSheet("color:green;") # 在线颜色
            self.status_conn.setText("连接: 在线") # 状态栏
        else:
            self.status_label.setText("○ 离线") # 离线文本
            self.status_label.setStyleSheet("color:gray;") # 离线颜色
            self.status_conn.setText("连接: 离线") # 状态栏

        # 根据连接状态与勾选项启动/停止自动任务
        self._update_timers_based_on_state(connected=online)
        if online and self.auto_mode_check.isChecked():
            self._check_and_update_mode()

    def _update_timers_based_on_state(self, connected: bool = None) -> None:
        """
        根据串口连接状态和自动勾选框启停两个定时器。
        若 connected 参数为 None，则以当前 serial_worker.connected 为准。
        在从离线变为在线且对应自动功能开启时会立即触发一次对应操作。
        """
        if connected is None:
            connected = bool(self.serial_worker.connected)

        # 自动天气：需要串口在线并且勾选框选中
        if connected and self.auto_weather_check.isChecked():
            if not self.weather_timer.isActive():
                self.weather_timer.start()
                # 立即执行一次更新以确保刚连上能同步天气
                try:
                    self.update_weather()
                except Exception:
                    # update_weather 内部会处理弹窗和日志；这里不再重复处理
                    pass
        else:
            if self.weather_timer.isActive():
                self.weather_timer.stop()

        # 自动昼夜模式：需要串口在线并且勾选框选中
        if connected and self.auto_mode_check.isChecked():
            if not self.mode_timer.isActive():
                self._check_and_update_mode()
                self.mode_timer.start()
            elif not self.sun_time_label.text().startswith("上海 日出:"):
                self._check_and_update_mode()
        else:
            if self.mode_timer.isActive():
                self.mode_timer.stop()

    def _check_and_update_mode(self) -> None:
        """
        获取本地日出/日落时间并根据当前时间判断是否需要切换 DAY/NIGHT。
        若获取日出日落失败，仅写日志（append_log）记录错误（按需求）。
        """
        try:
            sunrise, sunset = self.daynight_helper.fetch_sun_times()
            self.sun_time_label.setText(
                f"上海 日出: {sunrise.strftime('%H:%M')}  日落: {sunset.strftime('%H:%M')}"
            )
        except Exception as exc:
            self.append_log("!", f"获取日出日落失败: {exc}", "error")
            return

        now = datetime.now(sunrise.tzinfo)
        target_mode = "DAY" if sunrise <= now < sunset else "NIGHT"

        if self.twin_panel.mode_state != target_mode:
            self.send_command(build_set_mode(target_mode))

    def on_latency_updated(self, latency_ms: int) -> None:
        # 更新延迟显示
        self.latency_label.setText(f"手动PING延迟: {latency_ms} ms") # 显示延迟

    def on_serial_error(self, message: str) -> None:
        # 串口错误处理
        self.append_log("!", message, "error") # 写错误日志
        QMessageBox.warning(self, "串口错误", message) # 弹窗

    def sync_ntp(self) -> None:
        # 执行NTP对时
        try:
            commands = self.ntp_helper.build_sync_commands() # 生成命令
            for command in commands:
                self.send_command(command)  # 逐条发送
            delta = self.ntp_helper.last_delta_ms # 获取偏差
            self.event_logger.log_event("SYNC", str(delta)) # 记录事件
        except Exception as exc:
            QMessageBox.warning(self, "NTP错误", str(exc)) # 弹窗

    def update_weather(self) -> None:
        # 更新天气并下发MCU
        try:
            command = self.weather_helper.build_weather_command() # 生成天气命令
            self.send_command(command)      # 发送命令
        except Exception as exc:
            QMessageBox.warning(self, "天气错误", str(exc)) # 弹窗
            self.append_log("!", str(exc), "error") # 写日志

    def append_log(self, direction: str, text: str, kind: str) -> None:
        # 追加彩色日志，同时更新完整日志和控制面板小日志
        time_text = datetime.now().strftime("%H:%M:%S.%f")[:-3] # 时间戳
        line = f"[{time_text}] {direction} {text}" # 日志行
        color_map = {
            "send": QColor("blue"),        # 发送蓝
            "ok": QColor("green"),         # OK绿
            "evt": QColor("purple"),       # 事件紫
            "error": QColor("red"),        # 错误红
        }
        color = color_map.get(kind, QColor("black")) # 获取颜色
        self._append_log_to_edit(self.log_edit, line, color, 1000) # 写完整日志
        self._append_log_to_edit(self.mini_log_edit, line, color, 120) # 写小日志

    def _append_log_to_edit(self, edit: object, line: str, color: QColor, max_lines: int) -> None:
        # 向指定日志框追加一行并限制最大行数
        fmt = QTextCharFormat()             # 文本格式
        fmt.setForeground(color)            # 设置颜色
        cursor = edit.textCursor()          # 获取光标
        cursor.movePosition(QTextCursor.End) # 移到末尾
        cursor.insertText(line + "\n", fmt) # 插入文本
        edit.setTextCursor(cursor)          # 应用光标
        document = edit.document()          # 获取文档
        while document.blockCount() > max_lines:
            first_cursor = QTextCursor(document.firstBlock()) # 首行光标
            first_cursor.select(QTextCursor.BlockUnderCursor) # 选择首行
            first_cursor.removeSelectedText() # 删除首行
            first_cursor.deleteChar()        # 删除换行

    def closeEvent(self, event) -> None:
        # 窗口关闭事件
        self.serial_worker.close_port()     # 关闭串口
        super().closeEvent(event)           # 调用父类


def main() -> None:
    # 程序入口
    app = QApplication(sys.argv)             # 创建应用
    window = MainWindow()                    # 创建窗口
    window.show()                            # 显示窗口
    sys.exit(app.exec_())                    # 进入事件循环


if __name__ == "__main__":
    main()                                   # 启动程序
