# daynight_helper.py
# 获取日出日落时间的辅助模块（使用 sunrise-sunset.org），返回本地（UTC+8）时区时间

from datetime import datetime, timezone, timedelta
from typing import Tuple

import requests


class DayNightHelper:
    # 日出/日落获取工具（默认上海）
    def __init__(self, lat: float = 31.2304, lng: float = 121.4737) -> None:
        self.lat = lat
        self.lng = lng
        self._tz = timezone(timedelta(hours=8))  # 上海为 UTC+8

    def fetch_sun_times(self, date: str = "today") -> Tuple[datetime, datetime]:
        """
        获取日出和日落时间，返回两个带时区信息（UTC+8）的 datetime（local/上海时间）。
        使用 sunrise-sunset.org API，若请求或解析失败会抛出异常。
        参数 date 可为 'today' 或 YYYY-MM-DD 字符串。
        """
        url = f"https://api.sunrise-sunset.org/json?lat={self.lat}&lng={self.lng}&date={date}&formatted=0"
        resp = requests.get(url, timeout=6)
        resp.raise_for_status()
        data = resp.json()
        if data.get("status") != "OK":
            raise RuntimeError(f"sun API status: {data.get('status')}")
        results = data.get("results", {})
        sr_text = results.get("sunrise")
        ss_text = results.get("sunset")
        if not sr_text or not ss_text:
            raise RuntimeError("sunrise/sunset not found in response")
        # 解析 ISO 字符串（API 返回 UTC 带时区或无时区均可）
        sr_dt = datetime.fromisoformat(sr_text)
        ss_dt = datetime.fromisoformat(ss_text)
        # 若无 tzinfo，则视为 UTC
        if sr_dt.tzinfo is None:
            sr_dt = sr_dt.replace(tzinfo=timezone.utc)
        if ss_dt.tzinfo is None:
            ss_dt = ss_dt.replace(tzinfo=timezone.utc)
        # 转换到上海时区
        sr_local = sr_dt.astimezone(self._tz)
        ss_local = ss_dt.astimezone(self._tz)
        return sr_local, ss_local

