# data_logger.py
# 事件持久化，供可视化看板使用

import csv
from datetime import datetime
from pathlib import Path
from typing import Iterable


class EventLogger:
    # CSV事件记录器

    def __init__(self, path: str = "events.csv") -> None:
        # 初始化文件路径
        self.path = Path(path)                # CSV路径
        self._ensure_file()                   # 确保文件存在

    def _ensure_file(self) -> None:
        # 创建CSV表头
        if not self.path.exists():
            with self.path.open("w", newline="", encoding="utf-8") as file_obj:
                writer = csv.writer(file_obj) # 创建写入器
                writer.writerow(["time", "type", "value"]) # 写表头

    def log_event(self, event_type: str, value: str) -> None:
        # 写入一条事件
        with self.path.open("a", newline="", encoding="utf-8") as file_obj:
            writer = csv.writer(file_obj)     # 创建写入器
            writer.writerow([datetime.now().isoformat(timespec="seconds"), event_type, value]) # 写事件

    def read_rows(self) -> Iterable[dict]:
        # 读取事件记录
        self._ensure_file()                   # 确保文件存在
        with self.path.open("r", newline="", encoding="utf-8") as file_obj:
            reader = csv.DictReader(file_obj) # 创建读取器
            for row in reader:
                yield row                     # 返回一行
