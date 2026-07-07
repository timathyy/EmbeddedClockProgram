# weather_helper.py
# 天气获取与协议转换

from dataclasses import dataclass
from typing import Dict

import requests

from protocol import build_set_weather


@dataclass
class WeatherInfo:
    # 天气信息
    temp: int = 0                             # 温度
    cond: str = "CLD"                         # 天气码
    raw: str = ""                             # 原始天气文本


class WeatherHelper:
    # wttr.in天气获取工具

    def __init__(self, location: str = "Shanghai") -> None:
        # 初始化位置
        self.location = location              # 查询地点
        self.last_info = WeatherInfo()        # 最近天气

    def fetch_weather(self) -> WeatherInfo:
        # 获取天气
        url = f"https://wttr.in/{self.location}?format=j1" # 请求地址
        response = requests.get(url, timeout=5) # 发起请求
        response.raise_for_status()           # 检查错误
        data: Dict = response.json()          # 解析JSON
        current = data.get("current_condition", [{}])[0] # 当前天气
        temp = int(current.get("temp_C", 0))  # 温度
        desc = current.get("weatherDesc", [{}])[0].get("value", "Cloudy") # 天气描述
        cond = self._map_condition(desc)      # 映射天气码
        self.last_info = WeatherInfo(temp=temp, cond=cond, raw=desc) # 保存天气
        return self.last_info                 # 返回天气

    def build_weather_command(self) -> str:
        # 生成天气下发命令
        info = self.fetch_weather()           # 获取天气
        return build_set_weather(info.temp, info.cond) # 返回命令

    def _map_condition(self, desc: str) -> str:
        # 将天气描述映射为MCU天气码
        text = desc.upper()                   # 大写描述
        if "SNOW" in text:
            return "SNO"                     # 雪
        if "RAIN" in text or "SHOWER" in text:
            return "RAI"                     # 雨
        if "FOG" in text or "MIST" in text or "HAZE" in text:
            return "FOG"                     # 雾
        if "SUN" in text or "CLEAR" in text:
            return "SUN"                     # 晴
        if "OVERCAST" in text:
            return "OVC"                     # 阴
        return "CLD"                         # 多云
