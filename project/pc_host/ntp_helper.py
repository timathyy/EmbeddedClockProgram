# ntp_helper.py
# NTP对时辅助模块

from datetime import datetime
from typing import Optional

import ntplib

from protocol import build_set_date, build_set_time


class NtpHelper:
    # NTP对时工具

    def __init__(self, server: str = "ntp.aliyun.com") -> None:
        # 初始化服务器地址
        self.server = server                  # NTP服务器
        self.last_delta_ms: Optional[int] = None # 最近一次偏差

    def fetch_time(self) -> datetime:
        # 从NTP服务器获取本地时间
        client = ntplib.NTPClient()           # 创建客户端
        response = client.request(self.server, version=3, timeout=3) # 请求NTP
        ntp_dt = datetime.fromtimestamp(response.tx_time) # 转成本地时间
        local_dt = datetime.now()             # 当前本地时间
        self.last_delta_ms = int((ntp_dt - local_dt).total_seconds() * 1000) # 记录偏差
        return ntp_dt                         # 返回NTP时间

    def build_sync_commands(self) -> list:
        # 生成下发MCU的对时命令
        dt = self.fetch_time()                # 获取NTP时间
        return [
            "*NTP SYNC",                     # NTP同步标记
            build_set_date(dt.year, dt.month, dt.day), # 日期命令
            build_set_time(dt.hour, dt.minute, dt.second), # 时间命令
        ]
