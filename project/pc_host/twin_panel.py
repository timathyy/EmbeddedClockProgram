# twin_panel.py
# MCU数字孪生镜像面板：8位七段管、8个LED、9个虚拟按键

from typing import Dict, List

from PyQt5.QtCore import Qt, QTimer, pyqtSignal
from PyQt5.QtGui import QColor, QPainter, QPen, QBrush, QPolygonF
from PyQt5.QtCore import QPointF
from PyQt5.QtWidgets import QPushButton, QGridLayout, QLabel, QWidget, QVBoxLayout, QHBoxLayout


SEG_MAP: Dict[str, int] = {
    "0": 0x3F, "1": 0x06, "2": 0x5B, "3": 0x4F, "4": 0x66,
    "5": 0x6D, "6": 0x7D, "7": 0x07, "8": 0x7F, "9": 0x6F,
    "A": 0x77, "B": 0x7C, "C": 0x39, "D": 0x5E, "E": 0x79,
    "F": 0x71, "G": 0x3D, "H": 0x76, "I": 0x10, "J": 0x0E,
    "L": 0x38, "M": 0x55, "N": 0x54, "O": 0x5C, "P": 0x73,
    "Q": 0x67, "R": 0x50, "S": 0x64, "T": 0x78, "U": 0x3E,
    "V": 0x1C, "W": 0x6A, "X": 0x36, "Y": 0x6E, "Z": 0x49,
    "-": 0x40, "_": 0x00, " ": 0x00,
}


class SevenSegDigit(QWidget):
    # 单个七段数码管控件

    def __init__(self) -> None:
        # 初始化数码管，固定长宽比但允许等比例缩放
        super().__init__()                  # 初始化父类
        self.char = " "                     # 当前字符
        self.dp_on = False                  # 小数点状态

        # 基准尺寸与长宽比（与原最小尺寸保持一致）
        self._base_w = 62
        self._base_h = 100
        self._aspect = float(self._base_h) / float(self._base_w)

        self.setMinimumSize(self._base_w, self._base_h)  # 设置最小尺寸
        self.setAutoFillBackground(False)   # 由paintEvent自行绘制背景

        # 使用合适的 SizePolicy，使布局在调整宽度时查询 heightForWidth
        from PyQt5.QtWidgets import QSizePolicy
        self.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Preferred)

    def sizeHint(self):
        from PyQt5.QtCore import QSize
        return QSize(self._base_w, self._base_h)

    def hasHeightForWidth(self) -> bool:
        # 启用基于宽度计算高度的机制，保证等比例缩放
        return True

    def heightForWidth(self, w: int) -> int:
        # 根据宽度返回保持长宽比的高度
        return int(round(w * self._aspect))

    def set_value(self, char: str, dp_on: bool) -> None:
        # 更新显示值
        self.char = char[:1] if char else " " # 保存字符
        self.dp_on = dp_on                  # 保存小数点
        self.update()                       # 触发重绘

    def _segment_polygon(self, x: float, y: float, w: float, h: float, horizontal: bool) -> QPolygonF:
        # 生成带斜角的段码多边形
        cut = min(w, h) * 0.45              # 斜角尺寸
        if horizontal:
            points = [
                QPointF(x + cut, y), QPointF(x + w - cut, y),
                QPointF(x + w, y + h / 2), QPointF(x + w - cut, y + h),
                QPointF(x + cut, y + h), QPointF(x, y + h / 2),
            ]                               # 横段点集
        else:
            points = [
                QPointF(x + w / 2, y), QPointF(x + w, y + cut),
                QPointF(x + w, y + h - cut), QPointF(x + w / 2, y + h),
                QPointF(x, y + h - cut), QPointF(x, y + cut),
            ]                               # 竖段点集
        return QPolygonF(points)            # 返回多边形

    def paintEvent(self, event) -> None:
        # 绘制七段管
        del event                           # 忽略事件参数
        painter = QPainter(self)            # 创建绘图器
        painter.setRenderHint(QPainter.Antialiasing) # 开启抗锯齿
        painter.fillRect(self.rect(), QColor("#020202")) # 绘制黑色底板

        on_color = QColor("#ff3030")        # 段点亮颜色
        off_color = QColor("#2b0505")       # 段熄灭颜色，避免全黑
        border_color = QColor("#120202")    # 段边框颜色
        mask = SEG_MAP.get(self.char.upper(), 0x00) # 获取段码
        w = float(self.width())              # 控件宽度
        h = float(self.height())             # 控件高度
        margin = max(5.0, w * 0.08)          # 外边距
        seg_t = max(8.0, w * 0.16)           # 段厚度
        gap = max(2.0, w * 0.035)            # 段间隙
        left = margin                        # 左边界
        right = w - margin - seg_t           # 右边界
        top = margin                         # 顶部
        bottom = h - margin - seg_t - 12.0   # 底部，留出小数点
        mid = (top + bottom) / 2.0           # 中间位置
        horiz_w = right - left - seg_t       # 横段长度
        vert_h = (bottom - top - seg_t) / 2.0 - gap # 竖段高度

        seg_polygons = [
            self._segment_polygon(left + seg_t / 2, top, horiz_w, seg_t, True), # A段
            self._segment_polygon(right, top + seg_t / 2 + gap, seg_t, vert_h, False), # B段
            self._segment_polygon(right, mid + seg_t / 2 + gap, seg_t, vert_h, False), # C段
            self._segment_polygon(left + seg_t / 2, bottom, horiz_w, seg_t, True), # D段
            self._segment_polygon(left, mid + seg_t / 2 + gap, seg_t, vert_h, False), # E段
            self._segment_polygon(left, top + seg_t / 2 + gap, seg_t, vert_h, False), # F段
            self._segment_polygon(left + seg_t / 2, mid, horiz_w, seg_t, True), # G段
        ]

        painter.setPen(QPen(border_color, 1)) # 设置边框笔
        for index, polygon in enumerate(seg_polygons):
            bit_on = (mask & (1 << index)) != 0 # 判断该段是否点亮
            painter.setBrush(QBrush(on_color if bit_on else off_color)) # 设置亮灭刷子
            painter.drawPolygon(polygon)     # 绘制段码

        dp_color = on_color if self.dp_on else off_color # 小数点颜色
        painter.setBrush(QBrush(dp_color))   # 设置小数点刷子
        painter.setPen(QPen(border_color, 1)) # 设置小数点边框
        painter.drawEllipse(int(w - margin - 11), int(h - margin - 10), 10, 10) # 绘制小数点
        painter.end()                       # 结束绘制



class LedLamp(QWidget):
    # 单个LED灯控件

    def __init__(self, index: int) -> None:
        # 初始化LED灯
        super().__init__()                  # 初始化父类
        self.index = index                  # LED编号
        self.on = False                     # 亮灭状态
        self.setMinimumSize(70, 38)         # 设置最小尺寸

    def set_on(self, on: bool) -> None:
        # 设置LED亮灭
        self.on = on                        # 保存状态
        self.update()                       # 重绘

    def paintEvent(self, event) -> None:
        # 绘制LED灯
        del event                           # 忽略事件参数
        painter = QPainter(self)            # 创建绘图器
        painter.setRenderHint(QPainter.Antialiasing) # 开启抗锯齿
        painter.fillRect(self.rect(), QColor("#FFFFFF")) # 绘制背景
        cx = 17                             # 圆心x
        cy = self.height() // 2             # 圆心y
        radius = 12                         # 半径
        if self.on:
            fill = QColor("#25ff58")        # 点亮颜色
            edge = QColor("#0d7a2c")        # 点亮边框
        else:
            fill = QColor("#303030")        # 熄灭颜色
            edge = QColor("#666666")        # 熄灭边框
        painter.setBrush(QBrush(fill))      # 设置LED刷子
        painter.setPen(QPen(edge, 2))       # 设置边框
        painter.drawEllipse(cx - radius, cy - radius, radius * 2, radius * 2) # 绘制LED
        text = QColor("#9a9a9a")  # 熄灭文字
        painter.setPen(text)                # 设置文字颜色
        painter.drawText(34, 0, self.width() - 34, self.height(), Qt.AlignVCenter, f"LED{self.index}") # 绘制标签
        painter.end()                       # 结束绘制


class TwinPanel(QWidget):
    # MCU镜像面板

    key_clicked = pyqtSignal(str)            # 虚拟按键点击信号

    def __init__(self) -> None:
        # 初始化面板
        super().__init__()                  # 初始化父类
        self.digits: List[SevenSegDigit] = [] # 数码管列表
        self.led_labels: List[LedLamp] = []  # LED控件列表
        self.key_buttons: Dict[str, QPushButton] = {} # 按键按钮
        self.mode_state = "DAY"             # 当前模式
        self.last_text = "________"         # 最近显示内容
        self.last_dp_mask = 0               # 最近小数点位图
        self._build_ui()                    # 创建界面

    def _build_ui(self) -> None:
        # 创建控件布局
        root_layout = QVBoxLayout(self)      # 根布局
        title = QLabel("MCU 数字孪生镜像")    # 标题
        title.setAlignment(Qt.AlignCenter)   # 居中
        root_layout.addWidget(title)         # 添加标题

        digit_layout = QHBoxLayout()         # 数码管布局
        digit_layout.setSpacing(4)           # 设置间距
        for _ in range(8):
            digit = SevenSegDigit()          # 创建一位数码管
            self.digits.append(digit)        # 保存控件
            digit_layout.addWidget(digit)    # 加入布局
        root_layout.addLayout(digit_layout)  # 加入根布局

        led_layout = QHBoxLayout()           # LED布局
        led_layout.setSpacing(4)             # 设置间距
        for index in range(8):
            led = LedLamp(index)             # 创建LED灯
            self.led_labels.append(led)      # 保存控件
            led_layout.addWidget(led)        # 加入布局
        root_layout.addLayout(led_layout)    # 加入根布局

        key_layout = QGridLayout()           # 按键布局
        first_row = ["USER2", "EXT", "FORMAT", "SPEED", "DISP"] # 第一排按键顺序
        second_row = ["USER1", "FUNC", "SHIFT", "ADD", "SAVE"] # 第二排按键顺序
        for col, name in enumerate(first_row):
            self._add_key_button(key_layout, name, 0, col) # 添加第一排按钮
        for col, name in enumerate(second_row):
            self._add_key_button(key_layout, name, 1, col) # 添加第二排按钮
        root_layout.addLayout(key_layout)    # 加入根布局
        self.set_display("________", 0x00)  # 初始空屏，熄灭段仍可见
        self.set_leds(0x00)                 # 初始LED熄灭，灰色可见

    def _add_key_button(self, layout: QGridLayout, name: str, row: int, col: int) -> None:
        # 添加单个虚拟按键
        button = QPushButton(name)           # 创建按钮
        button.setMinimumHeight(34)          # 设置按钮高度
        button.clicked.connect(lambda checked=False, n=name: self.key_clicked.emit(n)) # 绑定点击
        self.key_buttons[name] = button      # 保存按钮
        layout.addWidget(button, row, col)   # 加入布局

    def set_display(self, text: str, dp_mask: int) -> None:
        # 更新8位数码管显示，显示内容来自*EVT:DISP的8字符和dpHex
        normalized = (text.replace("_", " ") + "        ")[:8] # 下划线按空位处理
        self.last_text = normalized          # 保存8位文本
        self.last_dp_mask = dp_mask & 0xFF   # 保存小数点位图
        for index, digit in enumerate(self.digits):
            dp_on = (self.last_dp_mask & (1 << index)) != 0 # 判断小数点
            if self.mode_state == "NIGHT" and index >= 4:
                digit.set_value(" ", False) # NIGHT模式仅显示前4位
            else:
                digit.set_value(self.last_text[index], dp_on) # 更新单个数码管

    def set_leds(self, led_mask: int) -> None:
        # 更新8个LED，LED0对应bit0，LED7对应bit7
        for index, led in enumerate(self.led_labels):
            is_on = (led_mask & (1 << index)) != 0 # 判断LED是否点亮
            led.set_on(is_on)               # 更新控件

    def flash_key(self, name: str, duration_ms: int = 200) -> None:
        # 高亮指定按键一段时间
        key_name = name.upper()              # 转大写
        button = self.key_buttons.get(key_name) # 获取按钮
        if not button:
            return                           # 未找到则返回
        old_style = button.styleSheet()      # 保存旧样式
        button.setStyleSheet("background:#FFD966; color:#000000; font-weight:bold;") # 设置高亮
        QTimer.singleShot(duration_ms, lambda: button.setStyleSheet(old_style)) # 定时恢复

    def set_mode(self, mode: str) -> None:
        # 设置昼夜模式
        self.mode_state = mode.upper()       # 保存模式
        self.set_display(self.last_text, self.last_dp_mask) # 按当前模式重绘
