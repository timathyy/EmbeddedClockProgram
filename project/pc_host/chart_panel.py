# chart_panel.py
# matplotlib数据看板骨架

from collections import Counter

from PyQt5.QtWidgets import QPushButton, QVBoxLayout, QWidget
from matplotlib.backends.backend_qt5agg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.figure import Figure

from data_logger import EventLogger


class ChartPanel(QWidget):
    # 数据可视化看板

    def __init__(self, logger: EventLogger) -> None:
        # 初始化图表面板
        super().__init__()                   # 初始化父类
        self.logger = logger                 # 事件记录器
        self.figure = Figure(figsize=(5, 3)) # 图对象
        self.canvas = FigureCanvas(self.figure) # 画布
        self.refresh_button = QPushButton("Refresh") # 刷新按钮
        self.refresh_button.clicked.connect(self.refresh_chart) # 绑定刷新
        layout = QVBoxLayout(self)           # 布局
        layout.addWidget(self.canvas)        # 加入画布
        layout.addWidget(self.refresh_button) # 加入按钮
        self.refresh_chart()                 # 首次绘图

    def refresh_chart(self) -> None:
        # 刷新事件分布图
        rows = list(self.logger.read_rows()) # 读取CSV
        counts = Counter(row.get("type", "UNKNOWN") for row in rows) # 统计事件类型
        self.figure.clear()                  # 清空图表
        ax = self.figure.add_subplot(111)    # 创建坐标轴
        if counts:
            ax.bar(list(counts.keys()), list(counts.values())) # 绘制柱状图
        else:
            ax.text(0.5, 0.5, "No events yet.", ha="center", va="center") # 无数据提示
        ax.set_title("Events Distribution")          # 标题
        ax.set_ylabel("Times")                # 纵轴
        self.canvas.draw()                   # 重绘
