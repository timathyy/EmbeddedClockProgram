# protocol.py
# MCU串口协议解析与命令生成

from dataclasses import dataclass
from typing import Dict, List, Optional


@dataclass
class ParsedLine:
    # 解析后的串口行
    kind: str = "UNKNOWN"                  # 行类型
    name: str = ""                         # 事件名或应答名
    args: List[str] = None                  # 参数列表
    raw: str = ""                          # 原始行

    def __post_init__(self) -> None:
        # 初始化默认列表
        if self.args is None:
            self.args = []                  # 防止可变默认值


class ProtocolParser:
    # MCU协议解析器

    def __init__(self) -> None:
        # 初始化状态缓存
        self.format_state = "LEFT"          # 当前显示方向
        self.mode_state = "DAY"             # 当前昼夜模式
        self.alarm_enabled = False           # 当前闹钟使能

    def parse_line(self, line: str) -> ParsedLine:
        # 解析一行MCU返回文本
        raw_line = line.strip()              # 去除行尾空白
        if not raw_line:
            return ParsedLine(kind="EMPTY", raw=line)  # 空行

        upper_line = raw_line.upper()        # 协议关键字大小写不敏感
        parts = raw_line.split()             # 用空白分割参数
        upper_parts = upper_line.split()     # 大写参数用于判断

        if upper_line.startswith("*EVT:"):
            return self._parse_event(raw_line, parts)   # 事件行

        if upper_line.startswith("*PONG"):
            return ParsedLine(kind="PONG", name="PONG", args=parts[1:], raw=raw_line)  # 心跳应答

        if upper_line.startswith("OK"):
            return ParsedLine(kind="OK", name="OK", args=parts[1:], raw=raw_line)      # 成功应答

        if upper_line.startswith("ERROR"):
            return ParsedLine(kind="ERROR", name="ERROR", args=parts[1:], raw=raw_line) # 错误应答

        if upper_line.startswith("*GET") or upper_line.startswith("*SET"):
            return ParsedLine(kind="REPLY", name=upper_parts[0], args=parts[1:], raw=raw_line) # 查询或设置回显

        return ParsedLine(kind="TEXT", name="TEXT", args=parts, raw=raw_line)          # 普通文本

    def _parse_event(self, raw_line: str, parts: List[str]) -> ParsedLine:
        # 解析*EVT事件
        head = parts[0] if parts else ""     # 事件头
        name = head[5:].upper() if len(head) > 5 else ""  # 取出事件名
        args = parts[1:]                     # 事件参数

        if name == "MODE" and args:
            self.mode_state = args[0].upper() # 缓存模式

        if name == "ALARM":
            self.alarm_enabled = True         # 缓存闹钟状态

        if name == "ALARM_OFF":
            self.alarm_enabled = False        # 缓存闹钟关闭

        return ParsedLine(kind="EVT", name=name, args=args, raw=raw_line) # 返回事件对象


def _ordered_fields(combo_text: str, valid_fields: List[str]) -> List[str]:
    # 按下拉框文本生成字段顺序
    fields = [item.upper() for item in combo_text.split()] # 拆分字段名
    return [item for item in fields if item in valid_fields] # 过滤合法字段


def _build_field_value_command(prefix: str, field_values: Dict[str, Optional[object]], fields: Optional[List[str]]) -> str:
    # 生成“字段列表在前，数值列表在后”的SET命令
    if fields is None:
        fields = [name for name, value in field_values.items() if value is not None] # 默认使用非空字段
    clean_fields = [name for name in fields if field_values.get(name) is not None] # 去掉无值字段
    values = [str(field_values[name]) for name in clean_fields] # 生成值列表
    return prefix + " " + " ".join(clean_fields + values) # 返回命令


def build_set_date(year: Optional[int] = None,
                   month: Optional[int] = None,
                   day: Optional[int] = None,
                   fields: Optional[List[str]] = None) -> str:
    # 生成日期设置命令，格式如：*SET:DATE YEAR MONTH DATE 2026 8 11
    field_values = {
        "YEAR": str(year) if year is not None else None,
        "MONTH": f"{month:02d}" if month is not None else None,
        "DATE": f"{day:02d}" if day is not None else None,
    } # 日期字段和值
    return _build_field_value_command("*SET:DATE", field_values, fields) # 返回命令


def build_set_time(hour: Optional[int] = None,
                   minute: Optional[int] = None,
                   second: Optional[int] = None,
                   fields: Optional[List[str]] = None) -> str:
    # 生成时间设置命令，格式如：*SET:TIME HOUR MINUTE SECOND 7 8 9
    field_values = {"HOUR": hour, "MINUTE": minute, "SECOND": second} # 时间字段和值
    return _build_field_value_command("*SET:TIME", field_values, fields) # 返回命令


def build_set_alarm(hour: Optional[int] = None,
                    minute: Optional[int] = None,
                    second: Optional[int] = None,
                    off: bool = False,
                    fields: Optional[List[str]] = None) -> str:
    # 生成闹钟设置命令，格式如：*SET:ALARM HOUR SECOND 7 11
    if off:
        return "*SET:ALARM OFF"             # 关闭闹钟
    field_values = {"HOUR": hour, "MINUTE": minute, "SECOND": second} # 闹钟字段和值
    return _build_field_value_command("*SET:ALARM", field_values, fields) # 返回命令


def parse_date_fields(combo_text: str) -> List[str]:
    # 解析日期字段组合
    return _ordered_fields(combo_text, ["YEAR", "MONTH", "DATE"]) # 返回日期字段


def parse_time_fields(combo_text: str) -> List[str]:
    # 解析时间/闹钟字段组合
    return _ordered_fields(combo_text, ["HOUR", "MINUTE", "SECOND"]) # 返回时间字段


def build_set_display(enabled: bool) -> str:
    # 生成显示开关命令
    return "*SET:DISP " + ("ON" if enabled else "OFF") # 返回命令


def build_set_format(fmt: str) -> str:
    # 生成方向设置命令
    value = fmt.upper()                     # 转成大写
    if value not in ("LEFT", "RIGHT"):
        value = "LEFT"                     # 非法值回退
    return "*SET:FORMAT " + value          # 返回命令


def build_set_message(text: str) -> str:
    # 生成滚动消息命令，保留原大小写
    safe_text = text[:32]                   # 限制32字节风格长度
    return "*SET:MSG " + safe_text         # 返回命令


def build_set_beep(ms: int) -> str:
    # 生成蜂鸣命令
    return "*SET:BEEP " + str(ms)          # 返回命令


def build_set_led(hex_text: str) -> str:
    # 生成LED直控命令
    return "*SET:LED " + hex_text.upper().zfill(2)[-2:] # 返回命令


def build_set_key(name: str) -> str:
    # 生成远程按键命令
    return "*SET:KEY " + name.upper()      # 返回命令


def build_set_mode(mode: str) -> str:
    # 生成昼夜模式命令
    value = mode.upper()                    # 转成大写
    if value not in ("DAY", "NIGHT"):
        value = "DAY"                      # 非法值回退
    return "*SET:MODE " + value            # 返回命令


def build_set_weather(temp: int, cond: str) -> str:
    # 生成天气下发命令
    return f"*SET:WEA {temp} {cond.upper()}" # 返回命令


def build_get(name: str) -> str:
    # 生成查询命令
    return "*GET:" + name.upper()          # 返回命令


def build_ping() -> str:
    # 生成心跳命令
    return "*PING"                         # 返回命令


def parse_disp_event(args: List[str]) -> Dict[str, object]:
    # 解析*EVT:DISP参数
    text = args[0] if args else "________" # 8字符显示内容
    dp_hex = args[1] if len(args) > 1 else "00" # 小数点位图
    try:
        dp_mask = int(dp_hex, 16)           # 转成整数位图
    except ValueError:
        dp_mask = 0                         # 非法值置零
    text = (text + "________")[:8]         # 保证8位
    return {"text": text, "dp_mask": dp_mask} # 返回结果


def parse_led_event(args: List[str]) -> int:
    # 解析*EVT:LED参数
    try:
        return int(args[0], 16) if args else 0 # 转成LED位图
    except ValueError:
        return 0                            # 非法值置零
