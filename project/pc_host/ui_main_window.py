# ui_main_window.py
# 手写版UI骨架，后续可用pyuic5生成文件替换

from PyQt5.QtCore import QDate, QTime
from PyQt5.QtWidgets import (
    QAction, QCheckBox, QComboBox, QDateEdit, QGridLayout, QGroupBox,
    QHBoxLayout, QLabel, QLineEdit, QMainWindow, QPushButton,
    QPlainTextEdit, QSizePolicy, QSpinBox, QStatusBar, QTabWidget,
    QTimeEdit, QVBoxLayout, QWidget
)

from chart_panel import ChartPanel
from data_logger import EventLogger
from twin_panel import TwinPanel


class Ui_MainWindow(object):
    # 主窗口UI类

    def setupUi(self, main_window: QMainWindow) -> None:
        # 创建主窗口控件
        main_window.setWindowTitle("S800 ARM 大作业 PC 上位机") # 设置标题
        main_window.resize(1260, 780)        # 设置窗口大小

        self.central_widget = QWidget(main_window) # 中央控件
        main_window.setCentralWidget(self.central_widget) # 设置中央控件
        self.root_layout = QVBoxLayout(self.central_widget) # 根布局

        self._build_serial_group()           # 创建串口组
        self._build_tabs()                   # 创建标签页
        self._build_status_bar(main_window)  # 创建状态栏
        self._build_menu(main_window)        # 创建菜单

    def _build_serial_group(self) -> None:
        # 创建串口控制区
        self.serial_group = QGroupBox("串口管理") # 分组框
        layout = QHBoxLayout(self.serial_group) # 横向布局
        self.port_combo = QComboBox()        # 串口下拉框
        self.refresh_port_button = QPushButton("刷新COM") # 刷新按钮
        self.connect_button = QPushButton("连接") # 连接按钮
        self.disconnect_button = QPushButton("断开") # 断开按钮
        self.status_label = QLabel("○ 离线") # 在线状态
        self.latency_label = QLabel("心跳: EVT:LED/DISP") # 心跳标签
        layout.addWidget(QLabel("端口"))     # 添加端口标签
        layout.addWidget(self.port_combo)    # 添加下拉框
        layout.addWidget(self.refresh_port_button) # 添加刷新按钮
        layout.addWidget(self.connect_button) # 添加连接按钮
        layout.addWidget(self.disconnect_button) # 添加断开按钮
        layout.addStretch(1)                 # 添加弹性空白
        layout.addWidget(self.status_label)  # 添加状态
        layout.addWidget(self.latency_label) # 添加延迟
        self.root_layout.addWidget(self.serial_group) # 添加到根布局

    def _build_tabs(self) -> None:
        # 创建主标签页
        self.tabs = QTabWidget()             # 标签控件
        self.root_layout.addWidget(self.tabs) # 添加标签控件
        self._build_control_tab()            # 控制页，含数字孪生和小日志
        self._build_log_tab()                # 完整日志页
        self._build_chart_tab()              # 图表页

    def _build_control_tab(self) -> None:
        # 创建合并后的控制面板页
        self.control_tab = QWidget()         # 控制页控件
        root = QHBoxLayout(self.control_tab) # 左右布局

        left_widget = QWidget()              # 左侧控制区容器
        left_layout = QGridLayout(left_widget) # 左侧网格布局
        left_layout.setColumnStretch(1, 1)   # 设置输入列拉伸

        self.date_edit = QDateEdit(QDate.currentDate()) # 日期输入
        self.date_edit.setCalendarPopup(True) # 弹出日历
        self.date_combo = QComboBox()        # 日期组合方式
        self.date_combo.addItems(["YEAR MONTH DATE", "YEAR DATE", "MONTH DATE", "YEAR", "MONTH", "DATE"]) # 组合演示
        self.set_date_button = QPushButton("设置日期") # 设置日期
        self.get_date_button = QPushButton("读取日期") # 读取日期

        time_combo_items = [
            "HOUR MINUTE SECOND", "HOUR MINUTE", "HOUR SECOND", "MINUTE SECOND",
            "HOUR", "MINUTE", "SECOND"
        ]                                   # 时间/闹钟字段组合

        self.time_edit = QTimeEdit(QTime.currentTime()) # 时间输入
        self.time_edit.setDisplayFormat("HH:mm:ss") # 显示时分秒
        self.time_combo = QComboBox()        # 时间组合方式
        self.time_combo.addItems(time_combo_items) # 添加时间字段组合
        self.set_time_button = QPushButton("设置时间") # 设置时间
        self.get_time_button = QPushButton("读取时间") # 读取时间

        self.alarm_time_edit = QTimeEdit(QTime(7, 0, 0)) # 闹钟输入
        self.alarm_time_edit.setDisplayFormat("HH:mm:ss") # 显示时分秒
        self.alarm_combo = QComboBox()       # 闹钟组合方式
        self.alarm_combo.addItems(time_combo_items) # 添加闹钟字段组合
        self.set_alarm_button = QPushButton("设置闹钟") # 设置闹钟
        self.alarm_off_button = QPushButton("关闭闹钟") # 关闭闹钟
        self.get_alarm_button = QPushButton("读取闹钟") # 读取闹钟

        self.display_on_button = QPushButton("显示ON") # 显示开
        self.display_off_button = QPushButton("显示OFF") # 显示关
        self.get_display_button = QPushButton("读取显示") # 读取显示

        self.format_left_button = QPushButton("LEFT") # 左格式
        self.format_right_button = QPushButton("RIGHT") # 右格式
        self.get_format_button = QPushButton("读取格式") # 读取格式

        self.message_edit = QLineEdit()      # 消息输入
        self.message_edit.setPlaceholderText("≤32字节滚动消息，保留大小写") # 提示
        self.send_message_button = QPushButton("发送消息") # 发送消息

        self.beep_spin = QSpinBox()          # 蜂鸣时长
        self.beep_spin.setRange(10, 5000)    # 设置范围
        self.beep_spin.setValue(500)         # 设置默认值
        self.beep_button = QPushButton("蜂鸣") # 蜂鸣按钮

        self.led_edit = QLineEdit("00")      # LED十六进制
        self.led_button = QPushButton("LED直控") # LED按钮

        self.reset_button = QPushButton("复位RST") # 复位按钮
        self.ntp_button = QPushButton("NTP对时") # NTP按钮
        self.weather_button = QPushButton("更新天气") # 天气按钮
        self.auto_weather_check = QCheckBox("自动更新天气") # 自动更新天气
        self.auto_weather_check.setChecked(True)
        self.day_button = QPushButton("DAY") # 白天按钮
        self.night_button = QPushButton("NIGHT") # 夜间按钮
        self.auto_mode_check = QCheckBox("自动昼夜模式") # 自动模式
        self.auto_mode_check.setChecked(True) # 默认选中
        self.sun_time_label = QLabel("上海 日出: --:--  日落: --:--") # 日出日落显示

        self.show_caps = QPushButton("大小写演示")
        self.show_spaces = QPushButton("空格演示")
        self.show_error = QPushButton("错误演示")

        rows = [
            (QLabel("日期"), self.date_edit, self.date_combo, self.set_date_button, self.get_date_button),
            (QLabel("时间"), self.time_edit, self.time_combo, self.set_time_button, self.get_time_button),
            (QLabel("闹钟"), self.alarm_time_edit, self.alarm_combo, self.set_alarm_button, self.alarm_off_button, self.get_alarm_button),
            (QLabel("显示"), self.display_on_button, self.display_off_button, self.get_display_button),
            (QLabel("显示格式"), self.format_left_button, self.format_right_button, self.get_format_button),
            (QLabel("消息"), self.message_edit, self.send_message_button, QLabel(""), QLabel("")),
            (QLabel("蜂鸣"), self.beep_spin, self.beep_button, QLabel(""), QLabel("")),
            (QLabel("LED"), self.led_edit, self.led_button),
            (QLabel("复位"), self.reset_button),
            (QLabel("扩展"), self.ntp_button, self.auto_weather_check, self.weather_button),
            (QLabel("模式"), self.auto_mode_check, self.day_button, self.night_button, self.sun_time_label),
            (QLabel("演示"), self.show_caps, self.show_spaces, self.show_error),
        ]
        for row, row_widgets in enumerate(rows):
            for col, widget in enumerate(row_widgets):
                left_layout.addWidget(widget, row, col) # 添加控件

        right_widget = QWidget()             # 右侧镜像和小日志容器
        right_layout = QVBoxLayout(right_widget) # 右侧纵向布局
        self.twin_panel = TwinPanel()        # 数字孪生面板
        self.twin_panel.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding) # 设置拉伸
        self.mini_log_edit = QPlainTextEdit() # 控制面板小日志
        self.mini_log_edit.setReadOnly(True) # 设置只读
        self.mini_log_edit.setMaximumHeight(150) # 限制高度
        self.mini_log_edit.setPlaceholderText("实时日志预览，完整日志见“收发日志”页签") # 设置提示
        right_layout.addWidget(self.twin_panel) # 添加数字孪生
        right_layout.addWidget(QLabel("实时日志")) # 添加小日志标题
        right_layout.addWidget(self.mini_log_edit) # 添加小日志

        root.addWidget(left_widget, 5)       # 添加左侧控制区
        root.addWidget(right_widget, 4)      # 添加右侧镜像区
        self.tabs.addTab(self.control_tab, "控制面板") # 添加合并后的标签页

    def _build_log_tab(self) -> None:
        # 创建完整日志页
        self.log_tab = QWidget()             # 日志页
        layout = QVBoxLayout(self.log_tab)   # 布局
        self.log_edit = QPlainTextEdit()     # 日志控件
        self.log_edit.setReadOnly(True)      # 只读
        self.manual_command_edit = QLineEdit() # 手动命令
        self.manual_command_edit.setPlaceholderText("手动输入串口命令，例如 *GET:TIME") # 提示
        self.manual_send_button = QPushButton("发送") # 发送按钮
        send_layout = QHBoxLayout()          # 发送布局
        send_layout.addWidget(self.manual_command_edit) # 添加输入框
        send_layout.addWidget(self.manual_send_button) # 添加按钮
        layout.addWidget(self.log_edit)      # 添加完整日志
        layout.addLayout(send_layout)        # 添加发送布局
        self.tabs.addTab(self.log_tab, "收发日志") # 添加标签页

    def _build_chart_tab(self) -> None:
        # 创建图表页
        self.event_logger = EventLogger()    # 事件记录器
        self.chart_panel = ChartPanel(self.event_logger) # 图表面板
        self.tabs.addTab(self.chart_panel, "数据看板") # 添加图表页

    def _build_status_bar(self, main_window: QMainWindow) -> None:
        # 创建状态栏
        self.status_bar = QStatusBar(main_window) # 状态栏
        main_window.setStatusBar(self.status_bar) # 设置状态栏
        self.status_conn = QLabel("连接: 离线") # 连接状态
        self.status_format = QLabel("FORMAT: LEFT") # 格式状态
        self.status_mode = QLabel("MODE: DAY") # 模式状态
        self.status_alarm = QLabel("ALARM: OFF") # 闹钟状态
        for label in (self.status_conn, self.status_format, self.status_mode, self.status_alarm):
            self.status_bar.addPermanentWidget(label) # 加入状态栏

    def _update_status_bar(self, conn: bool, format: bool, mode: bool, alarm: bool) -> None:
        # 更新状态栏显示
        self.status_conn.setText(f"连接: {'在线' if conn else '离线'}") # 连接状态
        self.status_format.setText(f"FORMAT: {'LEFT' if format else 'RIGHT'}") # 格式状态
        self.status_mode.setText(f"MODE: {'DAY' if mode else 'NIGHT'}")       # 模式状态
        self.status_alarm.setText(f"ALARM: {'ON' if alarm else 'OFF'}") # 闹钟状态

    def _build_menu(self, main_window: QMainWindow) -> None:
        # 创建菜单
        self.exit_action = QAction("退出", main_window) # 退出动作
        file_menu = main_window.menuBar().addMenu("文件") # 文件菜单
        file_menu.addAction(self.exit_action) # 添加动作
