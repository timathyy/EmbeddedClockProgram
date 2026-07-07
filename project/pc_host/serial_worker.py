# serial_worker.py
# 后台串口线程，负责COM扫描、收发，在线状态由MCU每秒EVT心跳判断

import time
from typing import List, Optional

import serial
from serial.tools import list_ports
from PyQt5.QtCore import QMutex, QMutexLocker, QThread, pyqtSignal



class SerialWorker(QThread):
    # 串口工作线程
    line_received = pyqtSignal(str)          # 收到一行文本
    line_sent = pyqtSignal(str)              # 发出一行文本
    connection_changed = pyqtSignal(bool)    # 连接状态变化
    latency_updated = pyqtSignal(int)        # PING延迟更新
    error_occurred = pyqtSignal(str)         # 错误信息

    def __init__(self) -> None:
        # 初始化线程状态
        super().__init__()                   # 初始化父类
        self.port_name: str = ""             # 串口名
        self.baud_rate: int = 115200         # 波特率
        self.serial_obj: Optional[serial.Serial] = None # 串口对象
        self.running: bool = False           # 线程运行标志
        self.connected: bool = False         # 在线状态
        self.tx_queue: List[str] = []        # 待发送队列
        self.mutex = QMutex()                # 队列互斥锁
        self.last_rx_time: float = 0.0       # 上次收到任意报文时间
        self.last_event_time: float = 0.0    # 上次收到EVT心跳时间
        self.pending_ping_time: float = 0.0  # 保留字段，兼容手动PING延迟
        # 新增：用于基于 *PONG 判断在线/离线
        self.pong_miss_count: int = 0        # 未收到PONG的连续计数
        self.last_pong_time: float = 0.0     # 上次收到PONG时间

    @staticmethod
    def list_serial_ports() -> List[str]:
        # 扫描可用串口
        ports = list(list_ports.comports())  # 获取串口对象
        names = [p.device for p in ports]    # 提取设备名
        usb_names = [p.device for p in ports if "USB" in (p.description or "").upper()] # USB优先
        return usb_names + [n for n in names if n not in usb_names] # 返回排序结果

    def open_port(self, port_name: str, baud_rate: int = 115200) -> None:
        # 请求打开串口
        self.port_name = port_name           # 保存串口名
        self.baud_rate = baud_rate           # 保存波特率
        if not self.isRunning():
            self.running = True              # 设置运行标志
            self.start()                     # 启动线程

    def close_port(self) -> None:
        # 请求关闭串口
        self.running = False                 # 停止线程
        self.wait(1000)                      # 等待线程结束

    def send_line(self, line: str) -> None:
        # 加入发送队列
        clean_line = line.strip()            # 去掉多余空白
        if not clean_line:
            return                           # 空命令不发送
        with QMutexLocker(self.mutex):
            self.tx_queue.append(clean_line) # 入队

    def mark_pong(self) -> None:
        # 兼容手动PING的PONG延迟显示，同时用于自动PONG在线判定
        now = time.time()                    # 当前时间
        self.last_rx_time = now              # 更新接收时间
        self.last_pong_time = now            # 记录PONG时间
        self.pong_miss_count = 0             # 收到PONG，重置未收到计数
        if self.pending_ping_time > 0:
            latency = int((now - self.pending_ping_time) * 1000) # 计算延迟
            self.latency_updated.emit(latency) # 发射延迟信号
            self.pending_ping_time = 0.0     # 清空待测时间

    def mark_event_heartbeat(self) -> None:
        # 主线程解析到EVT:LED或EVT:DISP后回写心跳状态（兼容旧逻辑）
        now = time.time()                    # 当前时间
        self.last_rx_time = now              # 更新接收时间
        self.last_event_time = now           # 更新事件心跳时间

    def run(self) -> None:
        # 串口线程主循环
        rx_buf = bytearray()                 # 接收缓存
        try:
            self.serial_obj = serial.Serial(self.port_name, self.baud_rate, timeout=0.1) # 打开串口

            self.connected = False
            self.last_rx_time = time.time()  # 初始化接收时间
            self.last_event_time = 0.0       # 尚未收到MCU事件心跳
            self.pong_miss_count = 0         # 重置未收到PONG计数
            self.last_pong_time = 0.0        # 重置PONG时间
            self.connection_changed.emit(False) # 初始为离线，等待PONG确认在线
        except Exception as exc:
            self.error_occurred.emit(str(exc)) # 通知错误
            self.connection_changed.emit(False) # 通知离线
            return                           # 退出线程

        next_ping_time = time.time() + 1.0   # 下次发送PING时间点

        while self.running:
            try:
                data = self.serial_obj.read(128) # 非阻塞读
                if data:
                    rx_buf.extend(data)      # 追加数据
                    while b"\n" in rx_buf or b"\r" in rx_buf:
                        pos_n = rx_buf.find(b"\n") if b"\n" in rx_buf else 10 ** 9 # 查找换行
                        pos_r = rx_buf.find(b"\r") if b"\r" in rx_buf else 10 ** 9 # 查找回车
                        pos = min(pos_n, pos_r) # 取最近行尾
                        line_bytes = rx_buf[:pos] # 取出一行
                        rx_buf = rx_buf[pos + 1:] # 剩余缓存
                        line = line_bytes.decode("utf-8", errors="ignore").strip() # 转字符串
                        if line:
                            self.last_rx_time = time.time() # 更新接收时间
                            if line.upper().startswith("*EVT:LED") or line.upper().startswith("*EVT:DISP"):
                                self.last_event_time = self.last_rx_time # 更新EVT心跳时间
                            self.line_received.emit(line) # 发射接收信号

                self._send_queued_lines()    # 发送排队命令

                # 每秒发送 *PING 和 *GET:FORMAT 两个命令，用于判定在线/离线和获取FORMAT状态
                now = time.time()
                if now >= next_ping_time:
                    # 发送PING
                    try:
                        if self.serial_obj and self.serial_obj.is_open:
                            self.serial_obj.write(("*PING\r\n").encode("utf-8")) # 直接写串口
                            self.line_sent.emit("*PING")    # 通知发送（记录日志）
                            self.pending_ping_time = now    # 记录发送时间用于延迟计算
                            # 每发送一次未收到PONG就视为一次潜在丢失，收到PONG时会重置为0
                            self.pong_miss_count += 1
                    except Exception:
                        # 写串口可能失败，交由后续错误处理
                        pass
                    # 同时发送 *GET:FORMAT 获取FORMAT状态
                    try:
                        if self.serial_obj and self.serial_obj.is_open:
                            self.serial_obj.write(("*GET:FORMAT\r\n").encode("utf-8")) # 直接写串口
                            self.line_sent.emit("*GET:FORMAT") # 通知发送（记录日志）
                    except Exception:
                        # 写串口可能失败，交由后续错误处理
                        pass
                    next_ping_time = now + 1.0

                # 根据连续未收到PONG次数判断在线/离线
                self._connection_watch_task()

            except Exception as exc:
                self.error_occurred.emit(str(exc)) # 通知错误
                self.connected = False       # 标记离线
                self.connection_changed.emit(False) # 通知离线
                break                        # 退出循环

        self._close_serial()                 # 关闭串口

    def _send_queued_lines(self) -> None:
        # 发送队列中的所有命令
        lines: List[str] = []                # 临时列表
        with QMutexLocker(self.mutex):
            lines = list(self.tx_queue)      # 复制队列
            self.tx_queue.clear()            # 清空队列
        for line in lines:
            if self.serial_obj and self.serial_obj.is_open:
                self.serial_obj.write((line + "\r\n").encode("utf-8")) # 写串口
                self.line_sent.emit(line)    # 通知发送

    def _connection_watch_task(self) -> None:
        # 使用 *PONG 作为在线判定依据：连续三次未收到PONG则判为离线
        if self.pong_miss_count >= 3:
            if self.connected:
                self.connected = False
                self.connection_changed.emit(False)
        else:
            # 少于 3 次未收到PONG时视为在线（收到PONG会将 pong_miss_count 置为0）
            if not self.connected and self.pong_miss_count == 0:
                self.connected = True
                self.connection_changed.emit(True)

    def _close_serial(self) -> None:
        # 关闭串口对象
        try:
            if self.serial_obj and self.serial_obj.is_open:
                self.serial_obj.close()      # 关闭串口
        finally:
            self.serial_obj = None           # 清空对象
            self.connected = False           # 标记离线
            self.connection_changed.emit(False) # 通知离线
