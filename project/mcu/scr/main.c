#include <stdint.h>                         // 引入整数类型
#include <stdbool.h>                        // 引入布尔类型
#include <string.h>                         // 引入字符串比较函数

#include "hw_memmap.h"                      // 引入硬件地址映射
#include "hw_ints.h"                        // 引入中断号定义
#include "debug.h"                          // 引入调试支持
#include "gpio.h"                           // 引入GPIO驱动
#include "hw_i2c.h"                         // 引入I2C硬件定义
#include "hw_types.h"                       // 引入硬件通用类型
#include "i2c.h"                            // 引入I2C驱动
#include "pin_map.h"                        // 引入引脚复用映射
#include "sysctl.h"                         // 引入系统控制驱动
#include "systick.h"                        // 引入TivaWare SysTick驱动
#include "interrupt.h"                      // 引入中断驱动
#include "uart.h"                           // 引入TivaWare UART驱动


// 宏定义
#define DISP_LEN 8                          // 数码管位数
#define TCA6424_I2CADDR          0x22       // TCA6424地址
#define PCA9557_I2CADDR          0x18       // PCA9557地址
#define PCA9557_INPUT            0x00       // PCA9557输入寄存器
#define PCA9557_OUTPUT           0x01       // PCA9557输出寄存器
#define PCA9557_POLARITY         0x02       // PCA9557极性寄存器
#define PCA9557_CONFIG           0x03       // PCA9557方向寄存器
#define TCA6424_INPUT_PORT0      0x00       // TCA6424 Port0输入寄存器
#define TCA6424_INPUT_PORT1      0x01       // TCA6424 Port1输入寄存器
#define TCA6424_INPUT_PORT2      0x02       // TCA6424 Port2输入寄存器
#define TCA6424_OUTPUT_PORT0     0x04       // TCA6424 Port0输出寄存器
#define TCA6424_OUTPUT_PORT1     0x05       // TCA6424 Port1输出寄存器
#define TCA6424_OUTPUT_PORT2     0x06       // TCA6424 Port2输出寄存器
#define TCA6424_CONFIG_PORT0     0x0C       // TCA6424 Port0方向寄存器
#define TCA6424_CONFIG_PORT1     0x0D       // TCA6424 Port1方向寄存器
#define TCA6424_CONFIG_PORT2     0x0E       // TCA6424 Port2方向寄存器
#define KEY_QUEUE_SIZE 16                   // 按键队列长度
#define KEY_DEBOUNCE_MS 20                  // 防抖时间
#define KEY_LONG_MS 800                     // 长按时间
#define LINE_MAX 64                         // 串口命令最大长度
#define SERIAL_RX_BUF_SIZE 128              // 串口接收环形缓冲区长度
#define SCROLL_BUF_LEN 40                   // 滚动缓存长度
#define BEEP_PORT_BASE GPIO_PORTK_BASE       // 蜂鸣器端口
#define BEEP_GPIO_PIN GPIO_PIN_5             // 蜂鸣器引脚PK5
#define BOOT_STUDENT_ID "31910613"          // 学号后8位，不足补空格
#define BOOT_NAME "TURUIFEN"                // 姓名拼音占位
#define BOOT_VERSION " V6.2  "              // 版本号
#define SERIAL_IDLE_MS 100                  // 串口空闲判定时间，单位ms


// 类型声明
typedef enum
{
    FMT_LEFT = 0,                            // 左格式
    FMT_RIGHT                                // 右格式
} format_t;
typedef enum
{
    KEY_NONE = 0,                            // 无按键
    KEY_FUNC,                                // FUNC键
    KEY_SHIFT,                               // SHIFT键
    KEY_ADD,                                 // ADD键
    KEY_SAVE,                                // SAVE键
    KEY_DISP,                                // DISP键
    KEY_SPEED,                               // SPEED键
    KEY_FORMAT,                              // FORMAT键
    KEY_EXT,                                 // EXT键
    KEY_USER1,                               // USER1键
    KEY_USER2                                // USER2键
} key_code_t;
typedef enum
{
    KEV_NONE = 0,                            // 无事件
    KEV_DOWN,                                // 按下事件
    KEV_UP,                                  // 松开事件
    KEV_LONG,                                // 长按事件
    KEV_SHORT,                               // 短按事件
    KEV_REPEAT                               // 连发事件
} key_event_t;
typedef struct
{
    key_code_t code;                         // 按键编号
    key_event_t event;                       // 按键事件
    bool virtual;                            // 虚拟事件标志
} KeyQueueItem;                              // 按键队列项
typedef struct
{
    uint16_t y;                              // 年
    uint8_t m;                               // 月
    uint8_t d;                               // 日
    uint8_t wday;                            // 星期
} date_t;
typedef struct
{
    uint8_t h;                               // 时
    uint8_t mi;                              // 分
    uint8_t s;                               // 秒
} time_t_;
typedef struct
{
    time_t_ t;                               // 闹钟时间
    uint8_t enabled;                         // 闹钟使能
    uint8_t ringing;                         // 闹钟响铃
} alarm_t;
typedef enum
{
    DISP_MODE_TIME = 0,
    DISP_MODE_DATE = 1
} display_clock_mode;
typedef enum
{
    EDIT_IDLE = 0,                           // 空闲状态
    EDIT_DATE,                               // 编辑日期
    EDIT_TIME,                               // 编辑时间
    EDIT_ALARM                               // 编辑闹钟
} edit_state_t;
typedef enum
{
    NTP_UNSYNCED = 0,                        // 未同步
    NTP_SYNCED,                              // 已同步
    NTP_DRIFT                                // 漂移
} ntp_state_t;
typedef enum
{
    SPEED_SLOW = 500,
    SPEED_FAST = 250
} speed_t;
typedef enum
{
    WEA_NONE = 0,                            // 无天气
    WEA_SUN,                                 // 晴
    WEA_CLD,                                 // 多云
    WEA_OVC,                                 // 阴
    WEA_RAI,                                 // 雨
    WEA_SNO,                                 // 雪
    WEA_FOG                                  // 雾
} weather_code_t;
typedef enum
{
    BOOT_STAGE_ALL_ON_1 = 0,                 // 全亮阶段
    BOOT_STAGE_ALL_OFF_1,                    // 全灭阶段
	  BOOT_STAGE_ALL_ON_2,                   	 // 全亮阶段
    BOOT_STAGE_ALL_OFF_2,                    // 全灭阶段
    BOOT_STAGE_ID_ON,                        // 学号显示阶段
    BOOT_STAGE_ID_OFF,                       // 学号闪灭阶段
    BOOT_STAGE_NAME_ON,                      // 姓名显示阶段
    BOOT_STAGE_NAME_OFF,                     // 姓名闪灭阶段
    BOOT_STAGE_VERSION,                      // 版本显示阶段
    BOOT_STAGE_DONE                          // 完成阶段
} boot_stage_t;


// 变量声明
uint32_t g_sys_clock = 0;                   // 系统时钟频率
volatile uint32_t g_tick_ms = 0;            // 系统毫秒计数
volatile uint8_t flag_5ms = 0;              // 5ms任务标志
volatile uint8_t flag_10ms = 0;             // 10ms任务标志
volatile uint8_t flag_100ms = 0;            // 100ms任务标志
volatile uint8_t flag_200ms = 0;              // 200ms任务标志
volatile uint8_t flag_500ms = 0;               // 500ms任务标志
volatile uint8_t flag_1s = 0;               // 1s任务标志
uint8_t disp_buf[DISP_LEN] = {0};           // 数码管段码缓存
uint8_t disp_dp[DISP_LEN] = {0};            // 数码管小数点缓存
char disp_text[9] = {0};                        // 数码管文本缓存
uint8_t disp_blink_mask = 0;                // 闪烁掩码
uint8_t disp_on = 1;                        // 显示开关
uint8_t last_disp_on = 1;                   // 上次显示状态
char now_disp_str[DISP_LEN + 1] = {0};           // 当前显示字符串缓存
char last_disp_str[DISP_LEN + 1] = {0};          // 上次显示字符串缓存
uint8_t now_dp_bitmap = 0;                     // 当前小数点位图
uint8_t last_dp_bitmap = 0;                    // 上次小数点位图
static uint8_t display_pos = 0;             // 当前刷新位
static const uint8_t display_pos_table[DISP_LEN] =
{
    0x01,                                   // 第1位
    0x02,                                   // 第2位
    0x04,                                   // 第3位
    0x08,                                   // 第4位
    0x10,                                   // 第5位
    0x20,                                   // 第6位
    0x40,                                   // 第7位
    0x80                                    // 第8位
};
format_t g_format = FMT_LEFT;               // 当前显示格式
static uint8_t led_state = 0x00;            // LED逻辑状态，1表示亮
static uint8_t last_led_state = 0x00;       // 上次LED逻辑状态，用于判断变化
static uint8_t led_direct_enable = 0;        // LED直控使能
static uint8_t led_direct_value = 0x00;      // LED直控值
static uint8_t led_alarm_enabled = 0;        // 闹钟使能状态
static uint8_t led_alarm_ringing = 0;        // 闹钟响铃状态
static uint8_t led_editing = 0;              // 编辑状态
static uint32_t led_uart_until = 0;          // UART指示保持时间
bool ntp_led = 0;
bool weather_led4 = 0;
bool weather_led5 = 0;
bool weather_led6 = 0;
static uint16_t key_last_raw = 0;            // 上一次原始键值
static uint16_t key_stable_raw = 0;          // 稳定键值
static uint32_t key_change_tick = 0;         // 键值变化时间
static uint32_t key_down_tick[11] = {0};     // 按下时间
static uint8_t key_long_sent[11] = {0};      // 长按已发送标志
static KeyQueueItem key_queue[KEY_QUEUE_SIZE]; // 按键事件队列
static uint8_t key_queue_head = 0;           // 队列头
static uint8_t key_queue_tail = 0;           // 队列尾
volatile uint8_t rx_line_ready = 0;         // 行接收完成标志
char cmd_line[LINE_MAX] = {0};              // 命令行缓存
static volatile uint8_t rx_buf[SERIAL_RX_BUF_SIZE] = {0}; // 接收环形缓冲区
static volatile uint16_t rx_head = 0;       // 接收缓冲区头指针
static volatile uint16_t rx_tail = 0;       // 接收缓冲区尾指针
static char line_buf[LINE_MAX] = {0};       // 行整理缓存
static uint8_t line_len = 0;                // 当前行长度
static uint8_t line_overflow = 0;           // 当前行溢出标志
static uint8_t last_is_cr = 0;              // 上一个字符是否为回车
static volatile uint32_t last_rx_tick = 0;  // 最近一次接收字节的时间
static volatile uint8_t rx_active = 0;      // 当前是否正在接收一条无换行命令
date_t g_date = {2026, 1, 1, 4};             // 当前日期
time_t_ g_time = {0, 0, 0};                  // 当前时间
alarm_t g_alarm = {{7, 0, 0}, 0, 0};         // 当前闹钟
static uint32_t clock_last_tick = 0;         // 上次秒走时时间
static uint32_t alarm_start_tick = 0;        // 闹钟开始时间
static uint32_t alarm_extra_ms = 0;          // 闹钟额外持续时间
display_clock_mode display_mode = DISP_MODE_TIME; // 当前显示模式
speed_t g_speed = SPEED_SLOW;               // 当前滚动速度
static char scroll_buf[SCROLL_BUF_LEN] = {0}; // 滚动字符串缓存
static uint8_t scroll_dp_buf[SCROLL_BUF_LEN] = {0}; // 滚动小数点缓存
static uint8_t scroll_len = 0;               // 滚动内容长度
static uint8_t scroll_offset = 0;            // 当前滚动偏移
static uint16_t scroll_speed_ms = 500;       // 滚动速度
static uint32_t scroll_last_tick = 0;        // 上一次滚动时间
static uint8_t scroll_active = 0;            // 滚动启用状态
static uint8_t scroll_once_count = 0;        // 已滚动步数
static uint32_t scroll_start_time = 0;      // 滚动开始时间
static uint8_t beep_active = 0;              // 蜂鸣器激活状态
static uint8_t beep_alarm_mode = 0;          // 闹钟节奏模式
static uint8_t beep_output = 0;              // 当前输出状态
static uint32_t beep_start_tick = 0;         // 蜂鸣开始时间
static uint32_t beep_span_ms = 0;            // 蜂鸣持续时间
static uint32_t beep_toggle_tick = 0;        // 上次节奏切换时间
edit_state_t g_edit_state = EDIT_IDLE;      // 当前编辑状态
static date_t edit_date;                    // 编辑缓存日期
static time_t_ edit_time;                   // 编辑缓存时间
static alarm_t edit_alarm;                  // 编辑缓存闹钟
static uint8_t edit_index = 0;              // 当前编辑字段
static uint32_t edit_last_key_tick = 0;     // 上次按键时间
static uint8_t edit_blink_mask = 0;         // 当前闪烁掩码
bool fast_add = false;                      // 快速增加标志
static boot_stage_t boot_stage = BOOT_STAGE_ALL_ON_1; // 当前开机阶段
static uint32_t boot_stage_tick = 0;         // 阶段开始时间
uint8_t boot_done = 0;                // 开机完成标志
static char protocol_line[LINE_MAX] = {0};  // 协议行缓存
static uint8_t protocol_mode_night = 0;     // 昼夜模式，0白天，1夜间
static uint8_t protocol_alarm_enabled = 0;   // 白天模式下闹钟使能状态
static int8_t weather_temp = 0;             // 天气温度
static weather_code_t weather_code = WEA_NONE; // 天气码
static uint8_t weather_has_data = 0;        // 是否有天气数据
static uint32_t weather_update_tick = 0;    // 天气更新时间
static uint32_t weather_show_until = 0;     // 天气短显结束时间
static uint8_t weather_showing = 0;         // 天气短显状态
static uint8_t weather_show_blink = 0;      // 天气短显闪烁标志
ntp_state_t g_ntp_state = NTP_UNSYNCED;     // NTP状态
static uint32_t ntp_sync_tick = 0;          // 上次同步时间
static uint32_t ntp_show_until = 0;         // 显示结束时间
static uint8_t ntp_showing = 0;             // 显示状态


// 函数声明
static const char *Main_KeyName(key_code_t key);                            // 函数声明
int main(void);                                                             // 函数声明
void Init(void);                                                            // 函数声明
void Tick_Init(uint32_t sys_clock);                                         // 函数声明
void SysTick_Handler(void);                                                 // 函数声明
uint8_t Tick_TimedOut(uint32_t start, uint32_t span_ms);                    // 函数声明
uint32_t Tick_GetMs(void);                                                  // 函数声明
void Display_Init(void);                                                    // 函数声明
void Display_Refresh(void);                                                 // 函数声明
void Display_SetStr(const char *s, uint8_t dp_bitmap);                      // 函数声明
char* Display_GetStr(void);                                                 // 函数声明
uint8_t Display_GetDpBitmap(void);                                          // 函数声明
void Display_SetRaw(uint8_t pos, uint8_t seg, uint8_t dp);                  // 函数声明
void Display_SetOn(uint8_t on);                                             // 函数声明
uint8_t Display_CharToSeg(char ch);                                         // 函数声明
void S800_I2C0_Init(void);                                                  // 函数声明
uint8_t I2C0_WriteByte(uint8_t dev_addr, uint8_t reg_addr, uint8_t write_data); // 函数声明
uint8_t I2C0_ReadByte(uint8_t dev_addr, uint8_t reg_addr, uint8_t *read_data); // 函数声明
void Display_SetFormat(format_t format);                                    // 函数声明
void Display_ToggleFormat(void);                                            // 函数声明
void LED_Init(void);                                                        // 函数声明
void LED_Update(void);                                                      // 函数声明
void LED_SetDirect(uint8_t hex);                                            // 函数声明
void LED_SetAlarm(uint8_t enabled, uint8_t ringing);                        // 函数声明
void LED_SetEdit(uint8_t editing);                                          // 函数声明
void LED_UartPulse(void);                                                   // 函数声明
uint8_t LED_GetState(void);                                                 // 函数声明
void Key_PushEvent(key_code_t code, key_event_t event, bool virtual);       // 函数声明
void Key_Init(void);                                                        // 函数声明
void Key_Scan(void);                                                        // 函数声明
key_event_t Key_GetEvent(key_code_t *out);                                  // 函数声明
bool Key_GetVirtual(key_code_t *out);                                       // 函数声明
uint16_t Key_ReadRaw(void);                                                 // 函数声明
static void Serial_FinishLine(void);                                        // 函数声明
void Serial_Init(uint32_t baud);                                            // 函数声明
void Serial_Task(void);                                                     // 函数声明
void Serial_SendChar(char ch);                                              // 函数声明
void Serial_SecretlySendChar(char ch);                                      // 函数声明
void Serial_SendString(const char *s);                                      // 函数声明
void Serial_SecretlySendString(const char *s);                              // 函数声明
void Serial_SendLine(const char *s);                                        // 函数声明
void Serial_SecretlySendLine(const char *s);                                // 函数声明
void Serial_RxIsrHandler(uint8_t byte);                                     // 函数声明
uint8_t Serial_GetLine(char *out);                                          // 函数声明
void UART0_Handler(void);                                                   // 函数声明
void Clock_Init(void);                                                      // 函数声明
void Clock_Task(void);                                                      // 函数声明
void Clock_Tick1s(void);                                                    // 函数声明
void Clock_SetDate(date_t date);                                            // 函数声明
void Clock_SetTime(time_t_ time);                                           // 函数声明
void Clock_SetAlarm(alarm_t alarm);                                         // 函数声明
void Clock_AlarmStop(void);                                                 // 函数声明
uint8_t Clock_IsLeapYear(uint16_t year);                                    // 函数声明
uint8_t Clock_GetMonthDays(uint16_t year, uint8_t month);                   // 函数声明
uint8_t Clock_CheckDate(date_t date);                                       // 函数声明
uint8_t Clock_CheckTime(time_t_ time);                                      // 函数声明
void Clock_FormatTime(char *out, uint8_t *dp_bitmap);                       // 函数声明
void Clock_Display(void);                                                   // 函数声明
void Clock_DisplayToggle(void);                                             // 函数声明
void Scroll_UpdateWindow(void);                                             // 函数声明
void Scroll_Init(void);                                                     // 函数声明
void Scroll_Set(const char *text, uint8_t dp_bitmap);                       // 函数声明
void Scroll_Tick(void);                                                     // 函数声明
void Scroll_SetSpeed(uint16_t speed_ms);                                    // 函数声明
void Scroll_ToggleSpeed(void);                                              // 函数声明
void Scroll_Stop(void);                                                     // 函数声明
uint8_t Scroll_IsActive(void);                                              // 函数声明
void Beep_Init(void);                                                       // 函数声明
void Beep_On(void);                                                         // 函数声明
void Beep_Off(void);                                                        // 函数声明
void Beep_Start(uint16_t ms);                                               // 函数声明
void Beep_Stop(void);                                                       // 函数声明
void Beep_Task(void);                                                       // 函数声明
void Beep_AlarmStart(void);                                                 // 函数声明
void Beep_AlarmStop(void);                                                  // 函数声明
uint8_t Beep_IsActive(void);                                                // 函数声明
static void FSM_UpdateDisplay(void);                                        // 函数声明
static void FSM_Enter(edit_state_t state);                                  // 函数声明
void FSM_AddField(void);                                                    // 函数声明
void FSM_Init(void);                                                        // 函数声明
void FSM_Task(void);                                                        // 函数声明
void FSM_HandleKey(key_code_t key, key_event_t event);                      // 函数声明
void FSM_ExitSave(void);                                                    // 函数声明
void FSM_ExitCancel(void);                                                  // 函数声明
uint8_t FSM_IsEditing(void);                                                // 函数声明
uint8_t FSM_GetBlinkMask(void);                                             // 函数声明
void Boot_Init(void);                                                       // 函数声明
void Boot_Run(void);                                                        // 函数声明
uint8_t Boot_IsDone(void);                                                  // 函数声明
void Boot_Reset(void);                                                      // 函数声明
static char *Protocol_FindChar(char *s, char ch);                           // 函数声明
uint8_t Protocol_IsNightMode(void);                                         // 函数声明
static void Protocol_ApplyMode(void);                                       // 函数声明
static void Protocol_SetModeNight(uint8_t night);                           // 函数声明
static void Protocol_SendDate(void);                                        // 函数声明
static void Protocol_SendTime(void);                                        // 函数声明
static void Protocol_SendAlarm(void);                                       // 函数声明
static void Protocol_HandleGet(char *sub);                                  // 函数声明
static void Protocol_SetDate(char *ctx);                                    // 函数声明
static void Protocol_SetTime(char *ctx);                                    // 函数声明
static void Protocol_SetAlarm(char *ctx);                                   // 函数声明
static key_code_t Convert_Name2Num(char *name);                             // 函数声明
static void Protocol_SetKey(char *ctx);                                     // 函数声明
static void Protocol_HandleSet(char *sub);   // 函数声明
void Protocol_Init(void);                                                   // 函数声明
void Protocol_Task(void);                                                   // 函数声明
void Protocol_ParseLine(char *line);                                        // 函数声明
void Protocol_SendOK(void);                                                 // 函数声明
void Protocol_SendError(const char *reason);                                // 函数声明
void Protocol_SendEventKey(const char *name);                               // 函数声明
void Protocol_SendEventDisp(const char *text, uint8_t dp_hex);              // 函数声明
void Protocol_SendEventLed(uint8_t led_hex);                                // 函数声明
void Protocol_SecretlySendEventLed(uint8_t led_hex);                        // 函数声明
void Protocol_SendEventAlarm(uint8_t ringing);                              // 函数声明
void Protocol_SendPong(void);                                               // 函数声明
void Protocol_Send1Second(void);                                            // 函数声明
static void Weather_UpdateLed(void);                                        // 函数声明
void Weather_Init(void);                                                    // 函数声明
void Weather_Set(int8_t temp, weather_code_t code);                         // 函数声明
void Weather_Task(void);                                                    // 函数声明
void Weather_Show(void);                                                    // 函数声明
bool Weather_ShowOver(void);                                                // 函数声明
weather_code_t Weather_ParseCode(const char *s);                            // 函数声明
const char *Weather_CodeToStr(weather_code_t code);                         // 函数声明
uint8_t Weather_HasData(void);                                              // 函数声明
int8_t Weather_GetTemp(void);                                               // 函数声明
weather_code_t Weather_GetCode(void);                                       // 函数声明
static void NTP_UpdateLed(void);                                            // 函数声明
void NTP_Init(void);                                                        // 函数声明
void NTP_SetSynced(void);                                                   // 函数声明
void NTP_SetUnsynced(void);                                                 // 函数声明
void NTP_Task(void);                                                        // 函数声明
void NTP_ShowState(void);                                                   // 函数声明
bool NTP_ShowOver(void);                                                    // 函数声明
const char *NTP_StateToStr(ntp_state_t state);                              // 函数声明
uint32_t NTP_GetSyncAgeHour(void);                                          // 函数声明
void Delay(uint32_t value);                                                 // 函数声明
uint8_t Utils_ToUpper(uint8_t ch);                                          // 函数声明
uint8_t Utils_IsDigit(uint8_t ch);                                          // 函数声明
uint8_t Utils_IsSpace(uint8_t ch);                                          // 函数声明
uint16_t Utils_StrToUint(const char *s);                                    // 函数声明
int16_t Utils_StrToInt(const char *s);                                      // 函数声明
uint8_t Utils_HexToByte(const char *s, uint8_t *out);                       // 函数声明
void Utils_ByteToHex(uint8_t value, char *out);                             // 函数声明
uint8_t Utils_StrCaseEq(const char *a, const char *b);                      // 函数声明
uint8_t Utils_StrStartsWithCase(const char *s, const char *prefix);         // 函数声明
void Utils_Trim(char *s);                                                   // 函数声明
void Utils_NormalizeCmd(char *s);                                           // 函数声明
char *Utils_NextToken(char **ctx);                                          // 函数声明


// 主函数


// 主函数
int main(void)
{
    key_code_t key_code = KEY_NONE;          // 当前按键编号
    key_event_t key_event = KEV_NONE;        // 当前按键事件
    uint8_t last_alarm_ringing = 0;          // 上一次闹钟响铃状态
    uint8_t now_alarm_ringing = 0;           // 当前闹钟响铃状态
    uint8_t one_second_flag = 0;             // 本轮1秒标志
    bool if_ntp = false;                     // 是否正在显示ntp
    bool if_weather = false;                 // 是否正在显示weather

    g_sys_clock = SysCtlClockFreqSet(        // 配置系统时钟
        (SYSCTL_XTAL_16MHZ |                 // 使用16MHz晶振参数
            SYSCTL_OSC_INT |                 // 使用内部振荡器
            SYSCTL_USE_OSC),                 // 直接使用振荡器
        16000000);                           // 设置目标频率16MHz

    Init();                                  // 初始化系统

    IntMasterEnable();                       // 开启总中断

    last_alarm_ringing = g_alarm.ringing;    // 保存初始闹钟响铃状态

    while (1)                                // 主循环
    {
        Display_Refresh();                   // 刷新一位数码管

        LED_Update();                        // 更新LED状态

        if (flag_5ms != 0)                   // 判断5ms任务标志
        {
            flag_5ms = 0;                    // 清除5ms任务标志

            Key_Scan();                      // 扫描按键
        }

        if (flag_100ms != 0)                 // 判断100ms任务标志
        {
            flag_100ms = 0;                  // 清除100ms任务标志
        }

        if (flag_200ms != 0)                 // 判断200ms任务标志
        {
            flag_200ms = 0;                  // 清除200ms任务标志

            if (fast_add)                       // 判断快速增加标志
            {
                FSM_AddField();                      // 字段加1
            }
        }

        if (flag_1s != 0)                    // 判断1秒任务标志
        {
            flag_1s = 0;                     // 清除1秒任务标志

            one_second_flag = 1;             // 保存本轮1秒事件
        }
        else
        {
            one_second_flag = 0;             // 本轮没有1秒事件
        }

        if (flag_500ms != 0)                 // 判断500ms任务标志
        {
            flag_500ms = 0;                  // 清除500ms任务标志

            if (disp_blink_mask != 0 && !one_second_flag && disp_on)              // 判断是否有闪烁
            {
                Protocol_SendEventDisp(Display_GetStr(), Display_GetDpBitmap()); // 上报显示状态
            }
        }

        Serial_Task();                       // 整理串口接收行

        Protocol_Task();                     // 处理串口协议

        Clock_Task();                        // 处理时钟走时和闹钟状态

        Beep_Task();                         // 处理蜂鸣器定时

        Weather_Task();                      // 处理天气显示和状态

        NTP_Task();                          // 处理NTP状态

        now_alarm_ringing = g_alarm.ringing; // 读取当前闹钟响铃状态

        if ((last_alarm_ringing == 0) &&     // 判断闹钟刚开始响
            (now_alarm_ringing != 0))
        {
            Beep_AlarmStart();               // 启动闹钟蜂鸣

            Protocol_SendEventAlarm(1);      // 上报闹钟开始
        }

        if ((last_alarm_ringing != 0) &&     // 判断闹钟刚停止
            (now_alarm_ringing == 0))
        {
            Beep_AlarmStop();                // 停止闹钟蜂鸣

            Protocol_SendEventAlarm(0);      // 上报闹钟停止
        }

        last_alarm_ringing = now_alarm_ringing; // 更新闹钟响铃状态

        if (Boot_IsDone() == 0)              // 判断开机动画是否未完成
        {
            Boot_Run();                      // 执行开机动画

            if (one_second_flag != 0)            // 判断1秒事件
            {
                Protocol_Send1Second();       // 上报1秒事件
            }

            continue;                        // 开机期间不执行普通显示
        }

        FSM_Task();                          // 执行编辑状态机任务

        bool virtual = Key_GetVirtual(&key_code); // 获取按键是否虚拟事件

        key_event = Key_GetEvent(&key_code); // 获取按键事件

        if (key_event != KEV_NONE)           // 判断是否有按键事件
        {
            if ((key_event == KEV_SHORT ||     // 判断按下事件
                key_event == KEV_LONG) && !virtual)       // 判断长按事件
            {
                Protocol_SendEventKey(Main_KeyName(key_code)); // 上报物理按键事件
            }

            if (Scroll_IsActive())          // 判断滚动显示是否激活
            {
                if ((key_code == KEY_FUNC || key_code == KEY_SHIFT || key_code == KEY_ADD || key_code == KEY_SAVE
                    || key_code == KEY_DISP || key_code == KEY_EXT) && key_event == KEV_SHORT) // 判断FUNC/SHIFT/ADD/SAVE
                {
                    Scroll_Stop();           // 停止滚动显示
                    Clock_Display();         // 立即显示时钟

                    if (one_second_flag != 0)            // 判断1秒事件
                    {
                        Protocol_Send1Second();       // 上报1秒事件
                    }

                    continue;                    // 其他按键事件在滚动停止后处理
                }
            }

            if ((g_alarm.ringing != 0) &&    // 判断闹钟正在响
                (key_code == KEY_FUNC) &&    // 判断FUNC键
                ((key_event == KEV_SHORT) ||  // 判断短按
                 (key_event == KEV_LONG)))   // 判断长按
            {
                Clock_AlarmStop();           // 停止闹钟状态

                Beep_AlarmStop();            // 停止蜂鸣器
            }
            else if ((key_code == KEY_USER1) && // 判断USER1
                     (key_event == KEV_LONG))   // 判断长按
            {
                NTP_ShowState();             // 显示NTP状态
                if_ntp = true;
            }
            else if ((key_code == KEY_USER2) && // 判断USER2
                     (key_event == KEV_SHORT))   // 判断短按
            {
                Weather_Show();              // 短显天气
                if_weather = true;
            }
            else if ((key_code == KEY_DISP) && // 判断K5
                     (key_event == KEV_SHORT))   // 判断短按
            {
                Clock_DisplayToggle();
            }
            else if ((key_code == KEY_SPEED) && // 判断K6
                     (key_event == KEV_SHORT))   // 判断短按
            {
                Scroll_ToggleSpeed();
            }
            else if ((key_code == KEY_FORMAT) && // 判断K7
                     (key_event == KEV_SHORT))   // 判断短按
            {
                Display_ToggleFormat();
            }
            else
            {
                FSM_HandleKey(key_code, key_event); // 交给编辑状态机处理
            }
        }

        if (if_ntp)                          // 判断是否处于显示ntp阶段
        {
            if (NTP_ShowOver())
            {
                if_ntp = false;              // 更新标志
                Clock_Display();             // 结束显示立即用时钟覆盖
            }
            else
            {
                if (one_second_flag != 0)            // 判断1秒事件
                {
                    Protocol_Send1Second();       // 上报1秒事件
                }

                continue;                    // 显示ntp时不覆盖显示
            }
        }

        if (if_weather)                      // 判断是否处于显示天气阶段
        {
            if (Weather_ShowOver())
            {
                if_weather = false;          // 更新标志
                Clock_Display();             // 结束显示立即用时钟覆盖
            }
            else
            {
                if ( one_second_flag != 0)            // 判断1秒事件
                {
                    Protocol_Send1Second();       // 上报1秒事件
                }
                continue;                    // 显示天气时不覆盖显示
            }
        }

        if (FSM_IsEditing() != 0)            // 判断正在编辑
        {
            if (one_second_flag != 0)            // 判断1秒事件
            {
                Protocol_Send1Second();       // 上报1秒事件
            }

            continue;                        // 编辑时不覆盖显示
        }

        if (Scroll_IsActive() != 0)          // 判断滚动显示是否激活
        {
            Scroll_Tick();                   // 执行滚动显示

            if (one_second_flag != 0)            // 判断1秒事件
            {
                Protocol_Send1Second();       // 上报1秒事件
            }
            continue;                        // 滚动时不显示普通时间
        }

        if (one_second_flag != 0)            // 判断是否到1秒刷新
        {
            Clock_Display();                 // 显示时钟

            Protocol_Send1Second();           // 上报1秒事件
        }
    }
}

////////////////////// main ///////////////////////////



// 按键名转换
static const char *Main_KeyName(key_code_t key)
{
    switch (key)                             // 判断按键编号
    {
        case KEY_FUNC:
            return "FUNC";                   // FUNC键

        case KEY_SHIFT:
            return "SHIFT";                  // SHIFT键

        case KEY_ADD:
            return "ADD";                    // ADD键

        case KEY_SAVE:
            return "SAVE";                   // SAVE键

        case KEY_DISP:
            return "DISP";                   // DISP键

        case KEY_SPEED:
            return "SPEED";                  // SPEED键

        case KEY_FORMAT:
            return "FORMAT";                 // FORMAT键

        case KEY_EXT:
            return "EXT";                    // EXT键

        case KEY_USER1:
            return "USER1";                  // USER1键

        case KEY_USER2:
            return "USER2";                  // USER2键

        default:
            return "NONE";                   // 无按键
    }
}


void Init(void)
{
    Display_Init();                          // 初始化I2C和数码管

    LED_Init();                              // 初始化8位LED

    Key_Init();                              // 初始化按键

    Serial_Init(115200);                     // 初始化串口115200

    Clock_Init();                            // 初始化日期时间闹钟

    Scroll_Init();                           // 初始化滚动显示

    Beep_Init();                             // 初始化蜂鸣器

    FSM_Init();                              // 初始化编辑状态机

    Weather_Init();                          // 初始化天气模块

    NTP_Init();                              // 初始化NTP模块

    Protocol_Init();                         // 初始化串口协议

    Boot_Init();                             // 初始化开机动画

    Tick_Init(g_sys_clock);                  // 初始化1ms系统时基
}

////////////////////// tick ///////////////////////////



// 初始化SysTick
void Tick_Init(uint32_t sys_clock)
{
    g_tick_ms = 0;                          // 清零系统计数

    flag_5ms = 0;                           // 清零5ms标志

    flag_10ms = 0;                          // 清零10ms标志

    flag_100ms = 0;                         // 清零100ms标志

    flag_200ms = 0;                         // 清零200ms标志

    flag_500ms = 0;                         // 清零500ms标志

    flag_1s = 0;                            // 清零1s标志

    SysTickPeriodSet(sys_clock / 1000);      // 设置1ms周期

    IntPrioritySet(FAULT_SYSTICK, 0xE0);     // 设置SysTick为较低优先级

    SysTickIntEnable();                     // 开启SysTick中断

    SysTickEnable();                        // 启动SysTick
}


// SysTick中断函数
void SysTick_Handler(void)
{
    g_tick_ms++;                            // 毫秒计数加1

    if ((g_tick_ms % 5) == 0)               // 判断是否到5ms
    {
        flag_5ms = 1;                       // 置位5ms标志
    }

    if ((g_tick_ms % 10) == 0)              // 判断是否到10ms
    {
        flag_10ms = 1;                      // 置位10ms标志
    }

    if ((g_tick_ms % 100) == 0)             // 判断是否到100ms
    {
        flag_100ms = 1;                     // 置位100ms标志
    }

    if ((g_tick_ms % 200) == 0)             // 判断是否到200ms
    {
        flag_200ms = 1;                     // 置位200ms标志
    }

    if ((g_tick_ms % 1000) == 0)            // 判断是否到1s
    {
        flag_1s = 1;                        // 置位1s标志
    }

    if ((g_tick_ms % 500) == 0)            // 判断是否到500ms
    {
        flag_500ms = 1;                        // 置位500ms标志
    }
}


// 判断是否超时
uint8_t Tick_TimedOut(uint32_t start, uint32_t span_ms)
{
    uint32_t now = 0;                       // 当前时间

    now = g_tick_ms;                        // 读取当前毫秒数

    if ((uint32_t)(now - start) >= span_ms) // 判断间隔是否达到
    {
        return 1;                           // 返回已经超时
    }

    return 0;                               // 返回未超时
}


// 获取当前毫秒数
uint32_t Tick_GetMs(void)
{
    return g_tick_ms;                       // 返回系统毫秒数
}

////////////////////// display ///////////////////////////


// 初始化数码管
void Display_Init(void)
{
    S800_I2C0_Init();                       // 初始化I2C0

    disp_on = 1;                            // 打开显示

    disp_blink_mask = 0;                    // 关闭闪烁

    g_format = FMT_LEFT;                     // 默认左格式
}


// 刷新数码管
void Display_Refresh(void)
{
    uint8_t seg_data = 0;                   // 段码数据
    uint8_t blink_off = 0;                  // 闪烁关闭标志
    uint8_t right_blink_off = 0;            // 右格式小数点闪烁关闭标志
    uint8_t night_mode = 0;                 // 夜间模式标志

    if ((Boot_IsDone() != 0) && (Protocol_IsNightMode() != 0)) // 判断是否夜间模式
    {
        night_mode = 1;                     // 启用夜间显示限制
    }

    for (display_pos = 0; display_pos < DISP_LEN; display_pos ++)
    {
        seg_data = 0;
        blink_off = 0;
        right_blink_off = 0;
        I2C0_WriteByte(TCA6424_I2CADDR,         // 访问TCA6424
            TCA6424_OUTPUT_PORT2,               // 选择位选寄存器
            0x00);                              // 先关闭所有位选防止鬼影

        if (disp_on == 0)                       // 判断显示是否关闭
        {
            I2C0_WriteByte(TCA6424_I2CADDR,     // 访问TCA6424
                TCA6424_OUTPUT_PORT1,           // 选择段码寄存器
                0x00);                          // 输出空段码

            return;                             // 结束刷新
        }

        last_disp_on = disp_on;                   // 更新上次显示状态

        if ((disp_blink_mask & (1 << display_pos)) != 0) // 判断当前位是否闪烁
        {
            if (((g_tick_ms / 500) % 2) != 0)   // 判断是否处于灭阶段
            {
                blink_off = 1;                  // 设置闪烁关闭
            }
        }

        if ((night_mode != 0) && (display_pos >= 4)) // 判断夜间模式后四位是否隐藏
        {
            seg_data = 0x00;                    // 后四位熄灭
        }
        else if (blink_off != 0)                // 判断当前位是否要灭
        {
            seg_data = 0x00;                    // 当前位熄灭
        }
        else
        {
            seg_data = disp_buf[display_pos];   // 读取当前位段码
        }

        if (g_format == FMT_LEFT)                // 判断右格式
        {
            if ((disp_dp[display_pos] != 0) && (blink_off == 0) &&
                !((night_mode != 0) && (display_pos == 3)))      // 判断小数点是否亮
            {
                seg_data |= 0x80;               // 添加小数点位
            }
        }
        else                                    // 左格式小数点在前一位
        {
            if (display_pos > 0)
            {
                if ((disp_blink_mask & (1 << (display_pos - 1))) != 0) // 判断当前位是否闪烁
                {
                    if (((g_tick_ms / 500) % 2) != 0)   // 判断是否处于灭阶段
                    {
                        right_blink_off = 1;                  // 设置闪烁关闭
                    }
                }
                if ((disp_dp[display_pos - 1] != 0) && (right_blink_off == 0) &&
                    !((night_mode != 0) && (display_pos - 1 == 3))) // 判断前一位小数点是否亮
                {
                    seg_data |= 0x80;           // 添加小数点位
                }

                if (display_pos == 7)
                {
                    if ((disp_blink_mask & (1 << display_pos)) != 0) // 判断当前位是否闪烁
                    {
                        if (((g_tick_ms / 500) % 2) != 0)   // 判断是否处于灭阶段
                        {
                            right_blink_off = 1;                  // 设置闪烁关闭
                        }
                    }
                    if ((disp_dp[display_pos] != 0) && (right_blink_off == 0) &&
                        !((night_mode != 0) && (display_pos == 3))) // 判断当前位小数点是否亮
                    {
                        seg_data |= 0x80;           // 添加小数点位
                    }
                }
            }
        }

        I2C0_WriteByte(TCA6424_I2CADDR,         // 访问TCA6424
            TCA6424_OUTPUT_PORT1,               // 选择段码寄存器
            seg_data);                          // 输出段码

        I2C0_WriteByte(TCA6424_I2CADDR,         // 访问TCA6424
            TCA6424_OUTPUT_PORT2,               // 选择位选寄存器
            g_format? display_pos_table[DISP_LEN - 1 - display_pos] : display_pos_table[display_pos]);    // 打开当前位
    }

    //display_pos += 1;
    //if (display_pos >= DISP_LEN) display_pos = 0;

    I2C0_WriteByte(TCA6424_I2CADDR,         // 访问TCA6424
            TCA6424_OUTPUT_PORT2,               // 选择位选寄存器
            0x00);                          // 关闭所有位选防止鬼影
}


// 设置字符串
void Display_SetStr(const char *s, uint8_t dp_bitmap)
{
    memset(disp_text, 0, sizeof(disp_text));
    disp_text[8] = '\0';                     // 确保文本缓存以空字符结尾

    uint8_t i = 0;                          // 循环变量

    for (i = 0; i < DISP_LEN; i++)          // 遍历8位
    {
        if ((s != 0) && (s[i] != '\0'))     // 判断字符是否有效
        {
            if (s[i] == '.')              // 小数点不显示
            {
                disp_buf[i] = 0x00;         // 小数点位置段码置空

                dp_bitmap |= (1 << i);          // 设置小数点位图

                disp_text[i] = '_';             // 文本缓存置空格
            }
            else if (s[i] == ' ')         // 空格显示为下划线
            {
                disp_buf[i] = Display_CharToSeg(s[i]); // 转换字符段码
                disp_text[i] = '_';             // 文本缓存置空格
            }
            else
            {
                disp_buf[i] = Display_CharToSeg(s[i]); // 转换字符段码
                disp_text[i] = s[i];             // 设置文本缓存
            }
        }
        else
        {
            disp_buf[i] = 0x00;             // 无字符则清空

            disp_text[i] = '_';             // 文本缓存置空格
        }

        if ((dp_bitmap & (1 << i)) != 0)    // 判断小数点位图
        {
            disp_dp[i] = 1;                 // 设置小数点
        }
        else
        {
            disp_dp[i] = 0;                 // 清除小数点
        }
    }

    if (disp_on == 0)                       // 判断显示是否关闭
    {
        return;                             // 结束设置
    }

    strncpy(now_disp_str, Display_GetStr(), DISP_LEN + 1); // 获取当前显示字符串
    now_dp_bitmap = Display_GetDpBitmap();           // 获取当前小数点位图

    if (strcmp(now_disp_str, last_disp_str) != 0 || now_dp_bitmap != last_dp_bitmap) // 判断显示内容是否变化
    {
        Protocol_SendEventDisp(now_disp_str, now_dp_bitmap); // 上报显示状态

        strncpy(last_disp_str, now_disp_str, DISP_LEN + 1); // 更新上次显示字符串

        last_dp_bitmap = now_dp_bitmap;           // 更新上次小数点位图
    }
}


// 获取当前显示字符串
char* Display_GetStr(void)
{
    char masked_disp_text[9] = {0};    // 初始化掩码显示文本
    for (uint8_t i = 0; i < DISP_LEN; i++)    // 复制当前显示文本
    {
        masked_disp_text[i] = disp_text[i];
    }

    if ((Boot_IsDone() != 0) && (Protocol_IsNightMode() != 0)) // 判断是否夜间模式
    {
        for (uint8_t i = 4; i < DISP_LEN; i++)    // 隐藏后四位
        {
            masked_disp_text[i] = '_';    // 后四位显示为空
        }
    }

    for (uint8_t i = 0; i < DISP_LEN; i++)          // 遍历8位
    {
        if ((disp_blink_mask & (1 << i)) != 0) // 判断当前位是否闪烁
        {
            if (((g_tick_ms / 500) % 2) != 0)   // 判断是否处于灭阶段
            {
                masked_disp_text[i] = '_';       // 设置闪烁位为下划线
            }
        }
    }


    if (g_format == FMT_LEFT)                // 判断左格式
    {
        masked_disp_text[8] = '\0';                     // 确保文本以空字符结尾
        static char left_disp_text[9] = {0};    // 左格式显示文本缓存
        for (uint8_t i = 0; i < DISP_LEN; i++)          // 遍历8位
        {
            left_disp_text[i] = masked_disp_text[i]; // 直接复制文本
        }

        return left_disp_text;
    }

    static char right_disp_text[9] = {0};    // 右格式显示文本缓存
    uint8_t i = 0;                          // 循环变量
    for (i = 0; i < DISP_LEN; i++)          // 遍历8位
    {
        right_disp_text[i] = masked_disp_text[DISP_LEN - 1 - i]; // 反向文本
    }
    right_disp_text[DISP_LEN] = '\0';
    return right_disp_text;
}


// 获取当前显示小数点位图
uint8_t Display_GetDpBitmap(void)
{
    uint8_t dp_bitmap = 0;                // 小数点位图

    uint8_t i = 0;                      // 循环变量

    for (i = 0; i < DISP_LEN; i++)      // 遍历8位
    {
        if (disp_dp[i] != 0)             // 判断小数点是否设置
        {
            dp_bitmap |= (1 << i);          // 设置小数点位图
        }
    }

    if ((Boot_IsDone() != 0) && (Protocol_IsNightMode() != 0)) // 判断是否夜间模式
    {
        dp_bitmap &= 0x07;               // 仅保留前四位并去掉分钟后的点
    }

    if ((disp_blink_mask & (1 << display_pos)) != 0) // 判断当前位是否闪烁
        {
            if (((g_tick_ms / 500) % 2) != 0)   // 判断是否处于灭阶段
            {
                dp_bitmap &= ~(1 << display_pos); // 熄灭当前位小数点
            }
        }

    if (g_format == FMT_LEFT)                // 判断右格式
    {
        return dp_bitmap;
    }
    uint8_t right_dp_bitmap = 0;          // 右格式小数点位图
    for (i = 0; i < DISP_LEN - 1; i++)      // 遍历8位
    {
        if ((dp_bitmap & (1 << i)) != 0)    // 判断小数点位图
        {
            right_dp_bitmap |= (1 << (DISP_LEN - 2 - i)); // 设置右格式小数点位图
        }
    }

    if (disp_dp[7] != 0) // 判断当前位小数点是否亮
    {
        right_dp_bitmap |= 1;           // 添加小数点位
    }

    return right_dp_bitmap;
}


// 设置原始段码
void Display_SetRaw(uint8_t pos, uint8_t seg, uint8_t dp)
{
    if (pos >= DISP_LEN)                    // 判断位置是否合法
    {
        return;                             // 非法位置直接返回
    }

    disp_buf[pos] = seg;                    // 写入段码

    disp_dp[pos] = dp;                      // 写入小数点
}


// 设置显示开关
void Display_SetOn(uint8_t on)
{
    if (on != 0)                            // 判断是否打开
    {
        disp_on = 1;                        // 打开显示
        Protocol_SendEventDisp(Display_GetStr(), Display_GetDpBitmap()); // 上报显示状态
    }
    else
    {
        disp_on = 0;                        // 关闭显示
        Protocol_SendEventDisp("________", 0); // 上报显示状态
    }
}


// 字符转段码
uint8_t Display_CharToSeg(char ch)
{
    if ((ch >= 'a') && (ch <= 'z'))         // 判断是否小写字母
    {
        ch = ch - 'a' + 'A';                // 转换为大写字母
    }

    switch (ch)
	{
        case '0': return 0x3f;
        case '1': return 0x06;
        case '2': return 0x5b;
        case '3': return 0x4f;
        case '4': return 0x66;
        case '5': return 0x6d;
        case '6': return 0x7d;
        case '7': return 0x07;
        case '8': return 0x7f;
        case '9': return 0x6f;

        case 'A': return 0x77;
        case 'B': return 0x7c;
        case 'C': return 0x39;
        case 'D': return 0x5e;
        case 'E': return 0x79;
        case 'F': return 0x71;
        case 'G': return 0x3d;
        case 'H': return 0x76;
        case 'I': return 0x10;
        case 'J': return 0x0e;
        case 'K': return 0x7a;
        case 'L': return 0x38;
        case 'M': return 0x55;
        case 'N': return 0x54;
        case 'O': return 0x5c;
        case 'P': return 0x73;
        case 'Q': return 0x67;
        case 'R': return 0x50;
        case 'S': return 0x64;
        case 'T': return 0x78;
        case 'U': return 0x3e;
        case 'V': return 0x1c;
        case 'W': return 0x6a;
        case 'X': return 0x36;
        case 'Y': return 0x6e;
        case 'Z': return 0x49;

        case '~': return 0x63; // 摄氏度
        case '-': return 0x40;
        case '_': return 0x08;
        case ' ': return 0x00;

        default: return 0x00;
    }
}


// 初始化I2C0
void S800_I2C0_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_I2C0);      // 使能I2C0

    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);     // 使能GPIOB

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_I2C0)) // 等待I2C0就绪
    {
    }

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB)) // 等待GPIOB就绪
    {
    }

    GPIOPinConfigure(GPIO_PB2_I2C0SCL);              // PB2复用为I2C0SCL

    GPIOPinConfigure(GPIO_PB3_I2C0SDA);              // PB3复用为I2C0SDA

    GPIOPinTypeI2CSCL(GPIO_PORTB_BASE, GPIO_PIN_2);  // 配置PB2为SCL

    GPIOPinTypeI2C(GPIO_PORTB_BASE, GPIO_PIN_3);     // 配置PB3为SDA

    I2CMasterInitExpClk(I2C0_BASE,                   // 初始化I2C0
        g_sys_clock,                                 // 系统时钟
        true);                                       // 使用快速模式

    I2CMasterEnable(I2C0_BASE);                      // 使能I2C0主机

    I2C0_WriteByte(TCA6424_I2CADDR,                  // 访问TCA6424
        TCA6424_CONFIG_PORT0,                        // 配置Port0方向
        0xFF);                                       // Port0作为输入

    I2C0_WriteByte(TCA6424_I2CADDR,                  // 访问TCA6424
        TCA6424_CONFIG_PORT1,                        // 配置Port1方向
        0x00);                                       // Port1作为输出

    I2C0_WriteByte(TCA6424_I2CADDR,                  // 访问TCA6424
        TCA6424_CONFIG_PORT2,                        // 配置Port2方向
        0x00);                                       // Port2作为输出

    I2C0_WriteByte(PCA9557_I2CADDR,                  // 访问PCA9557
        PCA9557_CONFIG,                              // 配置方向寄存器
        0x00);                                       // 8位LED全部输出

    I2C0_WriteByte(PCA9557_I2CADDR,                  // 访问PCA9557
        PCA9557_OUTPUT,                              // 输出寄存器
        0xFF);                                       // 熄灭全部LED
}


// I2C写一个字节
uint8_t I2C0_WriteByte(uint8_t dev_addr, uint8_t reg_addr, uint8_t write_data)
{
    uint8_t result = 0;                              // 返回结果

    while (I2CMasterBusy(I2C0_BASE))                 // 等待I2C空闲
    {
    }

    I2CMasterSlaveAddrSet(I2C0_BASE, dev_addr, false); // 设置从机地址和写方向

    I2CMasterDataPut(I2C0_BASE, reg_addr);           // 写寄存器地址

    I2CMasterControl(I2C0_BASE, I2C_MASTER_CMD_BURST_SEND_START); // 发送开始

    while (I2CMasterBusy(I2C0_BASE))                 // 等待发送完成
    {
    }

    result = (uint8_t)I2CMasterErr(I2C0_BASE);       // 读取错误状态

    if (result != I2C_MASTER_ERR_NONE)               // 判断是否出错
    {
        return result;                               // 返回错误
    }

    I2CMasterDataPut(I2C0_BASE, write_data);         // 写数据

    I2CMasterControl(I2C0_BASE, I2C_MASTER_CMD_BURST_SEND_FINISH); // 发送结束

    while (I2CMasterBusy(I2C0_BASE))                 // 等待发送完成
    {
    }

    result = (uint8_t)I2CMasterErr(I2C0_BASE);       // 获取最终错误状态

    return result;                                   // 返回结果
}


// I2C读一个字节
uint8_t I2C0_ReadByte(uint8_t dev_addr, uint8_t reg_addr, uint8_t *read_data)
{
    uint8_t result = 0;                              // 返回结果

    if (read_data == 0)                              // 判断指针是否为空
    {
        return 1;                                    // 返回错误
    }

    while (I2CMasterBusy(I2C0_BASE))                 // 等待I2C空闲
    {
    }

    I2CMasterSlaveAddrSet(I2C0_BASE, dev_addr, false); // 设置从机地址和写方向

    I2CMasterDataPut(I2C0_BASE, reg_addr);           // 写寄存器地址

    I2CMasterControl(I2C0_BASE, I2C_MASTER_CMD_SINGLE_SEND); // 发送寄存器地址

    while (I2CMasterBusy(I2C0_BASE))                 // 等待发送完成
    {
    }

    result = (uint8_t)I2CMasterErr(I2C0_BASE);       // 获取错误状态

    if (result != I2C_MASTER_ERR_NONE)               // 判断是否出错
    {
        return result;                               // 返回错误
    }

    I2CMasterSlaveAddrSet(I2C0_BASE, dev_addr, true); // 设置从机地址和读方向

    I2CMasterControl(I2C0_BASE, I2C_MASTER_CMD_SINGLE_RECEIVE); // 单字节读取

    while (I2CMasterBusy(I2C0_BASE))                 // 等待读取完成
    {
    }

    result = (uint8_t)I2CMasterErr(I2C0_BASE);       // 获取错误状态

    if (result == I2C_MASTER_ERR_NONE)               // 判断是否无错误
    {
        *read_data = (uint8_t)I2CMasterDataGet(I2C0_BASE); // 读取数据
    }

    return result;                                   // 返回结果
}


// 设置显示格式
void Display_SetFormat(format_t format)
{
    g_format = format;                       // 保存显示格式

    if (Scroll_IsActive() != 0)                  // 判断滚动显示是否激活
    {
        Scroll_UpdateWindow();                   // 立即刷新小数点和方向
    }
    else
    {
        Clock_Display();                         // 立即刷新显示
    }
}


// 切换显示格式
void Display_ToggleFormat(void)
{
    if (g_format == FMT_LEFT)
    {
        Display_SetFormat(FMT_RIGHT);
    }
    else
    {
        Display_SetFormat(FMT_LEFT);
    }
}

////////////////////// led ///////////////////////////



// 初始化LED
void LED_Init(void)
{
    led_state = 0x00;                        // 清空LED逻辑状态

    led_direct_enable = 0;                   // 关闭直控

    led_direct_value = 0x00;                 // 清空直控值

    led_alarm_enabled = 0;                   // 清空闹钟使能

    led_alarm_ringing = 0;                   // 清空闹钟响铃

    led_editing = 0;                         // 清空编辑状态

    led_uart_until = 0;                      // 清空UART指示时间

    I2C0_WriteByte(PCA9557_I2CADDR,          // 访问PCA9557
        PCA9557_CONFIG,                      // 配置寄存器
        0x00);                               // 全部配置为输出

    I2C0_WriteByte(PCA9557_I2CADDR,          // 访问PCA9557
        PCA9557_OUTPUT,                      // 输出寄存器
        0xFF);                               // 全部熄灭
}


// 更新LED状态
void LED_Update(void)
{
    uint8_t out_data = 0x00;                 // 输出逻辑值

    if ((Boot_IsDone() != 0) && (g_alarm.ringing != 0) &&
        (Weather_HasData() != 0) && (Weather_GetTemp() >= 30)) // 高温闹钟模式
    {
        out_data = ((g_tick_ms / 500) % 2) == 0 ? 0xFF : 0x00; // 8个LED慢闪1Hz
    }
    else if ((Boot_IsDone() != 0) && (Protocol_IsNightMode() != 0)) // 判断是否夜间模式
    {
        out_data = ((g_tick_ms / 500) % 2) == 0 ? 0x01 : 0x00; // 仅保留LED0闪烁
    }
    else if (led_direct_enable != 0)         // 判断是否直控
    {
        out_data = led_direct_value;         // 使用直控值
        led_state = out_data;                    // 保存逻辑状态
    }
    else
    {
        out_data = 0x00;                     // 清空默认状态

        if (!boot_done)
        {
            led_state = out_data;                    // 保存逻辑状态

            I2C0_WriteByte(PCA9557_I2CADDR,          // 访问PCA9557
                PCA9557_OUTPUT,                      // 输出寄存器
                (uint8_t)(~out_data));               // 取反输出，0表示点亮

            return;
        }

        if (((g_tick_ms / 500) % 2) == 0)    // 生成LED0 1Hz心跳
        {
            out_data |= 0x01;                // LED0点亮
        }

        if (led_alarm_ringing != 0)          // 判断闹钟是否响铃
        {
            if (((g_tick_ms / 100) % 2) == 0) // 响铃时快闪
            {
                out_data |= 0x02;            // LED1点亮
            }
        }
        else if (led_alarm_enabled != 0)     // 判断闹钟是否使能
        {
            out_data |= 0x02;                // LED1常亮
        }

        if (led_editing != 0)                // 判断是否编辑模式
        {
            out_data |= 0x04;                // LED2常亮
        }

        if (Tick_TimedOut(led_uart_until, 100) == 0) // 判断UART闪烁时间
        {
            out_data |= 0x08;                // LED3点亮
        }

        if (ntp_led)
        {
            out_data |= 0x80;                // LED7点亮
        }

        if (weather_led4)
        {
            out_data |= 0x10;                // LED4点亮
        }

        if (weather_led5)
        {
            out_data |= 0x20;                // LED5点亮
        }

        if (weather_led6)
        {
            out_data |= 0x40;                // LED6点亮
        }
    }

    led_state = out_data;                    // 保存逻辑状态

    if (led_state != last_led_state)          // 判断状态是否变化
    {
        if ((led_state | 0x08) == (last_led_state | 0x08)) // 判断UART指示是否变化
        {
            Protocol_SecretlySendEventLed(led_state);          // 上报LED状态
        }
        else
        {
            Protocol_SendEventLed(led_state);              // 上报LED状态
        }
        last_led_state = led_state;              // 更新上次状态
    }

    I2C0_WriteByte(PCA9557_I2CADDR,          // 访问PCA9557
        PCA9557_OUTPUT,                      // 输出寄存器
        (uint8_t)(~out_data));               // 取反输出，0表示点亮
}


// 设置LED直控
void LED_SetDirect(uint8_t hex)
{
    if (hex == 0x00)                         // 判断是否退出接管
    {
        led_direct_enable = 0;               // 关闭直控
    }
    else
    {
        led_direct_enable = 1;               // 开启直控

        led_direct_value = hex;              // 保存直控值
    }

    LED_Update();                            // 立即更新LED
}


// 设置闹钟LED状态
void LED_SetAlarm(uint8_t enabled, uint8_t ringing)
{
    led_alarm_enabled = enabled;             // 保存闹钟使能状态

    led_alarm_ringing = ringing;             // 保存闹钟响铃状态
}


// 设置编辑LED状态
void LED_SetEdit(uint8_t editing)
{
    led_editing = editing;                   // 保存编辑状态
}


// 设置UART事件闪烁
void LED_UartPulse(void)
{
    led_uart_until = g_tick_ms;              // 记录UART事件开始时间
}


// 获取LED状态
uint8_t LED_GetState(void)
{
    return led_state;                        // 返回LED逻辑状态
}

////////////////////// key ///////////////////////////



// 按键事件入队
void Key_PushEvent(key_code_t code, key_event_t event, bool virtual)
{
    uint8_t next_tail = 0;                   // 下一队尾

    next_tail = (uint8_t)((key_queue_tail + 1) % KEY_QUEUE_SIZE); // 计算下一队尾

    if (next_tail == key_queue_head)         // 判断队列是否满
    {
        return;                              // 队列满则丢弃
    }

    key_queue[key_queue_tail].code = code;   // 写入按键编号

    key_queue[key_queue_tail].event = event; // 写入按键事件

    key_queue[key_queue_tail].virtual = virtual; // 写入虚拟事件标志

    key_queue_tail = next_tail;              // 更新队尾
}


// 初始化按键
void Key_Init(void)
{
    uint8_t i = 0;                           // 循环变量

    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOJ); // 使能GPIOJ

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOJ)) // 等待GPIOJ就绪
    {
    }

    GPIOPinTypeGPIOInput(GPIO_PORTJ_BASE,    // 配置GPIOJ
        GPIO_PIN_0 | GPIO_PIN_1);            // PJ0 PJ1作为输入

    GPIOPadConfigSet(GPIO_PORTJ_BASE,        // 配置GPIOJ上拉
        GPIO_PIN_0 | GPIO_PIN_1,             // 选择PJ0 PJ1
        GPIO_STRENGTH_2MA,                   // 2mA驱动
        GPIO_PIN_TYPE_STD_WPU);              // 标准上拉输入

    key_last_raw = 0;                        // 清空原始键值

    key_stable_raw = 0;                      // 清空稳定键值

    key_change_tick = g_tick_ms;             // 初始化变化时间

    key_queue_head = 0;                      // 清空队列头

    key_queue_tail = 0;                      // 清空队列尾

    for (i = 0; i < 11; i++)                 // 遍历状态数组
    {
        key_down_tick[i] = 0;                // 清空按下时间

        key_long_sent[i] = 0;                // 清空长按标志
    }
}


// 扫描按键
void Key_Scan(void)
{
    uint16_t raw = 0;                        // 当前原始键值
    uint16_t changed = 0;                    // 稳定变化位
    uint8_t i = 0;                           // 循环变量
    key_code_t code = KEY_NONE;              // 当前按键编号

    raw = Key_ReadRaw();                     // 读取当前按键

    if (raw != key_last_raw)                 // 判断键值是否变化
    {
        key_last_raw = raw;                  // 更新上一次键值

        key_change_tick = g_tick_ms;         // 记录变化时间

        return;                              // 等待防抖稳定
    }

    if (Tick_TimedOut(key_change_tick, KEY_DEBOUNCE_MS) == 0) // 判断是否通过防抖时间
    {
        return;                              // 未稳定则返回
    }

    if (raw != key_stable_raw)               // 判断稳定键值是否变化
    {
        changed = raw ^ key_stable_raw;      // 计算变化位

        for (i = 0; i < 10; i++)             // 遍历10个按键
        {
            if ((changed & (1 << i)) != 0)   // 判断此按键是否变化
            {
                code = (key_code_t)(i + 1);  // 位序转按键编号

                if ((raw & (1 << i)) != 0)   // 判断是否按下
                {
                    key_down_tick[code] = g_tick_ms; // 记录按下时间

                    key_long_sent[code] = 0; // 清除长按发送标志

                    Key_PushEvent(code, KEV_DOWN, 0); // 发送按下事件
                }
                else
                {
                    Key_PushEvent(code, KEV_UP, 0); // 发送松开事件

                    if(key_long_sent[code])
                    {
                        key_long_sent[code] = 0; // 清除长按发送标志
                    }
                    else
                    {
                        Key_PushEvent(code, KEV_SHORT, 0);
                    }

                }
            }
        }

        key_stable_raw = raw;                // 更新稳定键值
    }

    for (i = 0; i < 10; i++)                 // 遍历10个按键
    {
        code = (key_code_t)(i + 1);          // 位序转按键编号

        if ((key_stable_raw & (1 << i)) != 0) // 判断按键是否保持按下
        {
            if (key_long_sent[code] == 0)    // 判断长按是否未发送
            {
                if (Tick_TimedOut(key_down_tick[code], KEY_LONG_MS) != 0) // 判断是否达到长按
                {
                    key_long_sent[code] = 1; // 标记长按已发送
                    Key_PushEvent(code, KEV_LONG, 0);
                }
            }
        }
    }
}


// 获取按键事件
key_event_t Key_GetEvent(key_code_t *out)
{
    key_event_t event = KEV_NONE;            // 默认无事件

    if (out != 0)                            // 判断输出指针
    {
        *out = KEY_NONE;                     // 默认无按键
    }

    if (key_queue_head == key_queue_tail)    // 判断队列是否为空
    {
        return KEV_NONE;                     // 返回无事件
    }

    if (out != 0)                            // 判断输出指针
    {
        *out = key_queue[key_queue_head].code; // 输出按键编号
    }

    event = key_queue[key_queue_head].event; // 读取事件

    key_queue_head = (uint8_t)((key_queue_head + 1) % KEY_QUEUE_SIZE); // 更新队头

    return event;                            // 返回事件
}


// 获取按键是否虚拟事件
bool Key_GetVirtual(key_code_t *out)
{
    bool virtual = 0;                          // 默认非虚拟事件

    if (out != 0)                            // 判断输出指针
    {
        *out = KEY_NONE;                     // 默认无按键
    }

    if (key_queue_head == key_queue_tail)    // 判断队列是否为空
    {
        return KEV_NONE;                     // 返回无事件
    }

    if (out != 0)                            // 判断输出指针
    {
        *out = key_queue[key_queue_head].code; // 输出按键编号
    }

    virtual = key_queue[key_queue_head].virtual; // 读取虚拟标志

    return virtual;                          // 返回虚拟标志
}


// 读取原始按键
uint16_t Key_ReadRaw(void)
{
    uint8_t tca_raw = 0xFF;                  // TCA6424原始输入
    uint32_t pj_raw = 0;                     // PJ原始输入
    uint16_t result = 0;                     // 返回键值

    I2C0_ReadByte(TCA6424_I2CADDR,           // 访问TCA6424
        TCA6424_INPUT_PORT0,                 // 读取Port0输入
        &tca_raw);                           // 保存读取结果

    tca_raw = (uint8_t)(~tca_raw);           // TCA6424输入取反，按下为1

    result |= (uint16_t)(tca_raw & 0x01) << 0; // P0.0映射FUNC

    result |= (uint16_t)((tca_raw >> 1) & 0x01) << 1; // P0.1映射SHIFT

    result |= (uint16_t)((tca_raw >> 2) & 0x01) << 2; // P0.2映射ADD

    result |= (uint16_t)((tca_raw >> 3) & 0x01) << 3; // P0.3映射SAVE

    result |= (uint16_t)((tca_raw >> 4) & 0x01) << 4; // P0.4映射DISP

    result |= (uint16_t)((tca_raw >> 5) & 0x01) << 5; // P0.5映射SPEED

    result |= (uint16_t)((tca_raw >> 6) & 0x01) << 6; // P0.6映射FORMAT

    result |= (uint16_t)((tca_raw >> 7) & 0x01) << 7; // P0.7映射EXT

    pj_raw = GPIOPinRead(GPIO_PORTJ_BASE,    // 读取GPIOJ
        GPIO_PIN_0 | GPIO_PIN_1);            // 读取PJ0 PJ1

    if ((pj_raw & GPIO_PIN_0) == 0)          // 判断PJ0是否按下
    {
        result |= (1 << 8);                  // PJ0映射USER1
    }

    if ((pj_raw & GPIO_PIN_1) == 0)          // 判断PJ1是否按下
    {
        result |= (1 << 9);                  // PJ1映射USER2
    }

    return result;                           // 返回原始按键值
}

////////////////////// serial ///////////////////////////



// 串口完成当前行
static void Serial_FinishLine(void)
{
    uint8_t i = 0;                          // 循环变量

    if (line_overflow != 0)                 // 判断是否行溢出
    {
        line_len = 0;                       // 清空行长度

        line_overflow = 0;                  // 清除溢出标志

        rx_active = 0;                      // 清除接收活动标志

        Serial_SendLine("ERROR LINE TOO LONG"); // 发送行过长错误

        return;                             // 直接返回
    }

    if (line_len == 0)                      // 判断是否为空行
    {
        rx_active = 0;                      // 清除接收活动标志

        return;                             // 空行不处理
    }

    if (rx_line_ready == 0)                 // 判断命令缓存是否空闲
    {
        for (i = 0; i < line_len; i++)      // 复制行内容
        {
            cmd_line[i] = line_buf[i];      // 写入命令缓存
        }

        cmd_line[line_len] = '\0';          // 添加字符串结束符

        rx_line_ready = 1;                  // 置位行完成标志
    }

    line_len = 0;                           // 清空行长度

    rx_active = 0;                          // 清除接收活动标志
}


// 初始化串口
void Serial_Init(uint32_t baud)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA); // 使能GPIOA

    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0); // 使能UART0

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA)) // 等待GPIOA就绪
    {
    }

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_UART0)) // 等待UART0就绪
    {
    }

    GPIOPinConfigure(GPIO_PA0_U0RX);        // PA0复用为UART0 RX

    GPIOPinConfigure(GPIO_PA1_U0TX);        // PA1复用为UART0 TX

    GPIOPinTypeUART(GPIO_PORTA_BASE,        // 配置GPIOA
        GPIO_PIN_0 | GPIO_PIN_1);           // PA0 PA1作为UART引脚

    UARTConfigSetExpClk(UART0_BASE,         // 配置UART0
        g_sys_clock,                        // 系统时钟
        baud,                               // 设置波特率
        UART_CONFIG_WLEN_8 |                // 8位数据位
        UART_CONFIG_STOP_ONE |              // 1位停止位
        UART_CONFIG_PAR_NONE);              // 无校验

    UARTFIFOEnable(UART0_BASE);             // 开启UART FIFO

    UARTIntEnable(UART0_BASE,               // 开启UART中断
        UART_INT_RX | UART_INT_RT);         // 开启接收和接收超时中断

    IntEnable(INT_UART0);                   // 使能UART0中断

    UARTEnable(UART0_BASE);                 // 使能UART0

    rx_head = 0;                            // 清空接收头指针

    rx_tail = 0;                            // 清空接收尾指针

    rx_line_ready = 0;                      // 清除行完成标志

    line_len = 0;                           // 清空行长度

    line_overflow = 0;                      // 清除溢出标志

    last_is_cr = 0;                         // 清除回车标志

    last_rx_tick = 0;                       // 清空最近接收时间

    rx_active = 0;                          // 清除接收活动标志
}


// 串口行整理任务
void Serial_Task(void)
{
    uint8_t byte = 0;                       // 当前字节
    uint16_t next_tail = 0;                 // 下一个尾指针
    uint32_t now_tick = 0;                  // 当前系统时间

    while (rx_tail != rx_head)              // 判断环形缓冲区是否有数据
    {
        byte = rx_buf[rx_tail];             // 取出一个字节

        next_tail = (uint16_t)((rx_tail + 1) % SERIAL_RX_BUF_SIZE); // 计算下一个尾指针

        rx_tail = next_tail;                // 更新尾指针

        if ((byte == '\r') || (byte == '\n')) // 判断是否为行结束符
        {
            if ((byte == '\n') && (last_is_cr != 0)) // 判断是否是\r\n中的\n
            {
                last_is_cr = 0;             // 清除回车标志

                continue;                   // 跳过重复换行
            }

            if (byte == '\r')               // 判断是否为回车
            {
                last_is_cr = 1;             // 设置回车标志
            }
            else
            {
                last_is_cr = 0;             // 清除回车标志
            }

            Serial_FinishLine();            // 完成当前行

            continue;                       // 处理下一个字符
        }

        last_is_cr = 0;                     // 普通字符清除回车标志

        rx_active = 1;                      // 标记正在接收命令

        if (line_len >= (LINE_MAX - 1))     // 判断是否超过最大行长
        {
            line_overflow = 1;              // 标记行溢出

            continue;                       // 丢弃当前字符
        }

        line_buf[line_len] = (char)byte;    // 保存当前字符

        line_len++;                         // 行长度加1
    }

    now_tick = g_tick_ms;                   // 获取当前时间

    if ((rx_active != 0) &&                 // 判断是否正在接收
        (rx_line_ready == 0) &&             // 判断命令缓存是否空闲
        ((uint32_t)(now_tick - last_rx_tick) >= SERIAL_IDLE_MS)) // 判断是否空闲超时
    {
        Serial_FinishLine();                // 空闲超时后完成当前行
    }
}


// 发送一个字符
void Serial_SendChar(char ch)
{
    UARTCharPut(UART0_BASE, ch);            // 阻塞发送一个字符

    LED_UartPulse();                        // UART LED闪烁
}


// 发送一个字符
void Serial_SecretlySendChar(char ch)
{
    UARTCharPut(UART0_BASE, ch);            // 阻塞发送一个字符
}


// 发送字符串
void Serial_SendString(const char *s)
{
    if (s == 0)                             // 判断字符串指针是否为空
    {
        return;                             // 空指针直接返回
    }

    while (*s != '\0')                      // 遍历字符串
    {
        Serial_SendChar(*s);                // 发送当前字符

        s++;                                // 指针后移
    }
}


// 发送字符串
void Serial_SecretlySendString(const char *s)
{
    if (s == 0)                             // 判断字符串指针是否为空
    {
        return;                             // 空指针直接返回
    }

    while (*s != '\0')                      // 遍历字符串
    {
        Serial_SecretlySendChar(*s);                // 发送当前字符

        s++;                                // 指针后移
    }
}


// 发送一行字符串
void Serial_SendLine(const char *s)
{
    Serial_SendString(s);                   // 发送正文

    Serial_SendString("\r\n");             // 发送换行
}


// 发送一行字符串
void Serial_SecretlySendLine(const char *s)
{
    Serial_SecretlySendString(s);           // 发送正文

    Serial_SecretlySendString("\r\n");     // 发送换行
}


// 串口接收字节处理
void Serial_RxIsrHandler(uint8_t byte)
{
    uint16_t next_head = 0;                 // 下一个头指针

    next_head = (uint16_t)((rx_head + 1) % SERIAL_RX_BUF_SIZE); // 计算下一个头指针

    if (next_head == rx_tail)               // 判断缓冲区是否满
    {
        return;                             // 满则丢弃
    }

    rx_buf[rx_head] = byte;                 // 存入接收字节

    rx_head = next_head;                    // 更新头指针

    last_rx_tick = g_tick_ms;               // 记录最近接收时间

    rx_active = 1;                          // 标记正在接收

    LED_UartPulse();                        // UART LED闪烁
}


// 获取整理后的行
uint8_t Serial_GetLine(char *out)
{
    uint8_t i = 0;                          // 循环变量

    if (out == 0)                           // 判断输出指针是否为空
    {
        return 0;                           // 返回失败
    }

    if (rx_line_ready == 0)                 // 判断是否没有完整行
    {
        return 0;                           // 返回失败
    }

    for (i = 0; i < LINE_MAX; i++)          // 复制命令行
    {
        out[i] = cmd_line[i];               // 写入输出缓存

        if (cmd_line[i] == '\0')            // 判断是否到字符串结尾
        {
            break;                          // 结束复制
        }
    }

    rx_line_ready = 0;                      // 清除行完成标志

    return 1;                               // 返回成功
}


// UART0中断函数
void UART0_Handler(void)
{
    uint32_t status = 0;                    // 中断状态
    int32_t ch = 0;                         // 接收字符

    status = UARTIntStatus(UART0_BASE, true); // 获取中断状态

    UARTIntClear(UART0_BASE, status);       // 清除中断标志

    while (UARTCharsAvail(UART0_BASE))      // 判断FIFO是否有数据
    {
        ch = UARTCharGetNonBlocking(UART0_BASE); // 读取一个字节

        if (ch >= 0)                        // 判断读取有效
        {
            Serial_RxIsrHandler((uint8_t)ch); // 放入环形缓冲区
        }
    }
}

////////////////////// clock ///////////////////////////



// 初始化时钟
void Clock_Init(void)
{
    g_date.y = 2026;                         // 初始化年

    g_date.m = 1;                            // 初始化月

    g_date.d = 1;                            // 初始化日

    g_date.wday = 4;                         // 初始化星期

    g_time.h = 0;                            // 初始化小时

    g_time.mi = 0;                           // 初始化分钟

    g_time.s = 0;                            // 初始化秒

    g_alarm.t.h = 7;                         // 初始化闹钟小时

    g_alarm.t.mi = 0;                        // 初始化闹钟分钟

    g_alarm.t.s = 0;                         // 初始化闹钟秒

    g_alarm.enabled = 1;                     // 默认关闭闹钟

    g_alarm.ringing = 0;                     // 默认响铃

    clock_last_tick = g_tick_ms;             // 记录当前时间

    alarm_start_tick = 0;                    // 清空响铃开始时间

    alarm_extra_ms = 0;                      // 清空额外持续时间

    LED_SetAlarm(g_alarm.enabled, g_alarm.ringing); // 更新闹钟LED
}


// 时钟任务
void Clock_Task(void)
{
    if (Tick_TimedOut(clock_last_tick, 1000) != 0) // 判断是否到1秒
    {
        clock_last_tick += 1000;             // 推进上次秒走时时间

        Clock_Tick1s();                      // 执行秒走时
    }

    if (g_alarm.ringing != 0)                // 判断闹钟是否正在响
    {
        if (Tick_TimedOut(alarm_start_tick, 10000UL + alarm_extra_ms) != 0) // 判断是否响够时间
        {
            Clock_AlarmStop();              // 自动停止闹钟
        }
    }
}


// 秒走时
void Clock_Tick1s(void)
{
    g_time.s++;                              // 秒加1

    if (g_time.s >= 60)                      // 判断秒是否进位
    {
        g_time.s = 0;                        // 秒清零

        g_time.mi++;                         // 分加1
    }

    if (g_time.mi >= 60)                     // 判断分是否进位
    {
        g_time.mi = 0;                       // 分清零

        g_time.h++;                          // 时加1
    }

    if (g_time.h >= 24)                      // 判断时是否进位
    {
        g_time.h = 0;                        // 时清零

        g_date.d++;                          // 日期加1

        g_date.wday++;                       // 星期加1

        if (g_date.wday > 7)                 // 判断星期是否越界
        {
            g_date.wday = 1;                 // 星期回到1
        }

        if (g_date.d > Clock_GetMonthDays(g_date.y, g_date.m)) // 判断日期是否越界
        {
            g_date.d = 1;                    // 日期回到1

            g_date.m++;                      // 月加1
        }

        if (g_date.m > 12)                   // 判断月份是否越界
        {
            g_date.m = 1;                    // 月回到1

            g_date.y++;                      // 年加1
        }
    }

    if ((g_alarm.enabled != 0) && (Protocol_IsNightMode() == 0)) // 判断闹钟是否使能且非夜间
    {
        if ((g_time.h == g_alarm.t.h) &&     // 判断小时是否相等
            (g_time.mi == g_alarm.t.mi) &&   // 判断分钟是否相等
            (g_time.s == g_alarm.t.s))       // 判断秒是否相等
        {
            g_alarm.ringing = 1;             // 设置响铃状态

            alarm_start_tick = g_tick_ms;    // 记录响铃开始时间

            alarm_extra_ms = 0;              // 默认无额外持续时间

            if (Weather_HasData() != 0)      // 判断是否有天气数据
            {
                weather_code_t code = Weather_GetCode(); // 读取天气码

                if ((code == WEA_RAI) || (code == WEA_SNO)) // 判断雨雪
                {
                    alarm_extra_ms = 1200;   // 额外多响3声
                }
            }
        }
    }

    LED_SetAlarm(g_alarm.enabled, g_alarm.ringing); // 更新闹钟LED
}


// 设置日期
void Clock_SetDate(date_t date)
{
    if (Clock_CheckDate(date) == 0)          // 判断日期是否合法
    {
        return;                              // 非法日期直接返回
    }

    g_date = date;                           // 保存日期
}


// 设置时间
void Clock_SetTime(time_t_ time)
{
    if (Clock_CheckTime(time) == 0)          // 判断时间是否合法
    {
        return;                              // 非法时间直接返回
    }

    g_time = time;                           // 保存时间
}


// 设置闹钟
void Clock_SetAlarm(alarm_t alarm)
{
    if (Clock_CheckTime(alarm.t) == 0)       // 判断闹钟时间是否合法
    {
        return;                              // 非法时间直接返回
    }

    g_alarm = alarm;                         // 保存闹钟

    if (g_alarm.enabled == 0)                // 判断闹钟是否关闭
    {
        g_alarm.ringing = 0;                 // 关闭响铃状态
    }

    LED_SetAlarm(g_alarm.enabled, g_alarm.ringing); // 更新闹钟LED
}


// 停止闹钟
void Clock_AlarmStop(void)
{
    g_alarm.ringing = 0;                     // 关闭响铃状态

    alarm_start_tick = 0;                    // 清空响铃开始时间

    alarm_extra_ms = 0;                      // 清空额外持续时间

    LED_SetAlarm(g_alarm.enabled, g_alarm.ringing); // 更新闹钟LED
}


// 判断闰年
uint8_t Clock_IsLeapYear(uint16_t year)
{
    if ((year % 400) == 0)                   // 判断是否400整除
    {
        return 1;                            // 是闰年
    }

    if ((year % 100) == 0)                   // 判断是否100整除
    {
        return 0;                            // 不是闰年
    }

    if ((year % 4) == 0)                     // 判断是否4整除
    {
        return 1;                            // 是闰年
    }

    return 0;                                // 不是闰年
}


// 获取月份天数
uint8_t Clock_GetMonthDays(uint16_t year, uint8_t month)
{
    static const uint8_t month_days[12] =
    {
        31,                                  // 1月
        28,                                  // 2月
        31,                                  // 3月
        30,                                  // 4月
        31,                                  // 5月
        30,                                  // 6月
        31,                                  // 7月
        31,                                  // 8月
        30,                                  // 9月
        31,                                  // 10月
        30,                                  // 11月
        31                                   // 12月
    };

    if ((month < 1) || (month > 12))         // 判断月份是否合法
    {
        return 31;                           // 非法月份返回31
    }

    if (month == 2)                          // 判断是否2月
    {
        if (Clock_IsLeapYear(year) != 0)     // 判断是否闰年
        {
            return 29;                       // 闰年2月29天
        }
    }

    return month_days[month - 1];            // 返回普通月份天数
}


// 检查日期是否合法
uint8_t Clock_CheckDate(date_t date)
{
    if (date.y < 2000)                       // 判断年份下限
    {
        return 0;                            // 非法
    }

    if (date.y > 2099)                       // 判断年份上限
    {
        return 0;                            // 非法
    }

    if ((date.m < 1) || (date.m > 12))       // 判断月份
    {
        return 0;                            // 非法
    }

    if (date.d < 1)                          // 判断日期下限
    {
        return 0;                            // 非法
    }

    if (date.d > Clock_GetMonthDays(date.y, date.m)) // 判断日期上限
    {
        return 0;                            // 非法
    }

    return 1;                                // 合法
}


// 检查时间是否合法
uint8_t Clock_CheckTime(time_t_ time)
{
    if (time.h > 23)                         // 判断小时
    {
        return 0;                            // 非法
    }

    if (time.mi > 59)                        // 判断分钟
    {
        return 0;                            // 非法
    }

    if (time.s > 59)                         // 判断秒
    {
        return 0;                            // 非法
    }

    return 1;                                // 合法
}


// 格式化时间HH.MM.SS
void Clock_FormatTime(char *out, uint8_t *dp_bitmap)
{
    if (display_mode == DISP_MODE_TIME)      // 判断显示模式
    {
        if (out == 0)                            // 判断指针
        {
            return;                              // 空指针返回
        }

        if (dp_bitmap != 0)
        {
            *dp_bitmap = 0x0A;                   // 小数点在HH后和MM后
        }

        out[0] = (char)('0' + g_time.h / 10);    // 写小时十位

        out[1] = (char)('0' + g_time.h % 10);    // 写小时个位

        out[2] = (char)('0' + g_time.mi / 10);   // 写分钟十位

        out[3] = (char)('0' + g_time.mi % 10);   // 写分钟个位

        out[4] = (char)('0' + g_time.s / 10);    // 写秒十位

        out[5] = (char)('0' + g_time.s % 10);    // 写秒个位

        out[6] = ' ';                            // 补空格

        out[7] = ' ';                            // 补空格

        out[8] = '\0';                           // 字符串结束

        *dp_bitmap = 0x0A;                        // 小数点在HH后和MM后
    }
    else
    {
        uint8_t yy = 0;                          // 两位年份

        if (out == 0)                            // 判断指针
        {
            return;                              // 空指针返回
        }

        out[0] = (char)('0' + g_date.y / 1000);          // 写年份千位

        out[1] = (char)('0' + g_date.y % 1000 / 100);          // 写年份百位

        out[2] = (char)('0' + g_date.y % 100 / 10);          // 写年份十位

        out[3] = (char)('0' + g_date.y % 10);          // 写年份个位

        out[4] = (char)('0' + g_date.m / 10);    // 写月份十位

        out[5] = (char)('0' + g_date.m % 10);    // 写月份个位

        out[6] = (char)('0' + g_date.d / 10);    // 写日期十位

        out[7] = (char)('0' + g_date.d % 10);    // 写日期个位

        out[8] = '\0';                           // 字符串结束

        *dp_bitmap = 0x08;                        // 小数点在HH后和MM后
    }
}


void Clock_Display(void)
{
    char time_text[9] = {0};         // 时间显示缓存
    uint8_t dp_bitmap = 0x00;        // 小数点位图

    Clock_FormatTime(time_text, &dp_bitmap);     // 格式化当前时间

    Display_SetStr(time_text, dp_bitmap); // 显示HH.MM.SS，小数点在HH后和MM后
}


void Clock_DisplayToggle(void)
{
    display_mode = 1 - display_mode; // 切换显示模式
    Clock_Display();                 // 显示时钟
}

////////////////////// scroll ///////////////////////////



// 刷新滚动窗口
void Scroll_UpdateWindow(void)
{
    uint8_t i = 0;                           // 循环变量
    uint8_t src = 0;                         // 源索引
    uint8_t dp = 0;                          // 小数点状态
    uint8_t out_pos = 0;                     // 输出位置

    if (scroll_len == 0)                     // 判断内容是否为空
    {
        Display_SetStr("        ", 0);

        return;                              // 直接返回
    }

    char win_buf[DISP_LEN + 1];
    uint8_t win_dp = 0;

    for (i = 0; i < DISP_LEN; i++)           // 遍历8位显示窗口
    {
        src = (uint8_t)((scroll_offset + i) % scroll_len); // 计算源字符位置

        win_buf[i] = scroll_buf[src];      // 填充窗口字符串

        if (scroll_dp_buf[src])            // 读取本位小数点
        {
            win_dp |= (1 << i);           // 设置窗口小数点位图
        }
    }

    win_buf[DISP_LEN] = '\0';

    Display_SetStr(win_buf, win_dp);     // 使用字符串/小数点位图一次性设置
}


// 初始化滚动显示
void Scroll_Init(void)
{
    uint8_t i = 0;                           // 循环变量

    for (i = 0; i < SCROLL_BUF_LEN; i++)     // 遍历缓存
    {
        scroll_buf[i] = '\0';                // 清空字符缓存

        scroll_dp_buf[i] = 0;                // 清空小数点缓存
    }

    scroll_len = 0;                          // 清空长度

    scroll_offset = 0;                       // 清空偏移

    g_speed = SPEED_SLOW;                    // 默认曼速500ms

    scroll_last_tick = g_tick_ms;            // 初始化滚动时间

    scroll_active = 0;                       // 默认不滚动

    scroll_once_count = 0;                   // 清空滚动步数
}


// 设置滚动内容
void Scroll_Set(const char *text, uint8_t dp_bitmap)
{
    uint8_t i = 0;                           // 循环变量

    for (i = 0; i < SCROLL_BUF_LEN; i++)     // 清空缓存
    {
        scroll_buf[i] = ' ';                 // 默认填空格

        scroll_dp_buf[i] = 0;                // 默认无小数点
    }

    scroll_len = 0;                          // 清空长度

    if (text != 0)                           // 判断字符串是否有效
    {
        while ((text[scroll_len] != '\0') && // 判断未到字符串结尾
               (scroll_len < (SCROLL_BUF_LEN - 1))) // 判断未超过缓存
        {
            scroll_buf[scroll_len] = text[scroll_len]; // 保存字符

            if (scroll_buf[scroll_len] == '.') // 判断是否为小数点
            {
                scroll_buf[scroll_len] = ' '; // 小数点不显示字符
                scroll_dp_buf[scroll_len] = 1; // 设置前一位小数点
            }
            else if ((dp_bitmap & (1 << scroll_len)) != 0) // 判断小数点位图
            {
                scroll_dp_buf[scroll_len] = 1; // 设置小数点
            }
            else
            {
                scroll_dp_buf[scroll_len] = 0; // 清除小数点
            }

            scroll_len++;                   // 长度加1
        }
    }

    if (scroll_len == 0)                     // 判断是否没有内容
    {
        Scroll_Stop();                       // 停止滚动

        return;                              // 直接返回
    }

    if (scroll_len < DISP_LEN)               // 判断长度是否小于8
    {
        while (scroll_len < DISP_LEN)        // 补齐到8位
        {
            scroll_buf[scroll_len] = ' ';    // 补空格

            scroll_dp_buf[scroll_len] = 0;   // 补无小数点

            scroll_len++;                   // 长度加1
        }
    }

    scroll_offset = 0;                       // 从开头显示

    scroll_last_tick = g_tick_ms;            // 更新滚动时间

    scroll_once_count = 0;                   // 清空已滚动步数

    scroll_active = 1;                       // 启动滚动

    Scroll_UpdateWindow();                   // 立即刷新窗口
}


// 滚动任务
void Scroll_Tick(void)
{
    if (scroll_active == 0)                  // 判断是否未启用滚动
    {
        return;                              // 直接返回
    }

    if (Tick_TimedOut(scroll_last_tick, scroll_speed_ms) == 0) // 判断是否到滚动时间
    {
        return;                              // 时间未到直接返回
    }

    if (scroll_len <= DISP_LEN)          // 短消息滚动一圈后停止
    {
        scroll_active = 1;                   // 启动消息显示

        if (scroll_start_time == 0) // 判断是否刚开始滚动
        {
            scroll_start_time = g_tick_ms;       // 记录开始时间
        }
        else
        {
            uint32_t now = g_tick_ms;             // 获取当前时间

            uint32_t elapsed = now - scroll_start_time; // 计算已滚动秒数

            if (elapsed >= 2000)                // 判断是否已经滚动2秒
            {
                Scroll_Stop();               // 停止滚动

                Clock_Display();             // 滚动结束显示时钟

                scroll_start_time = 0;     // 重置开始时间

                return;                      // 返回
            }
        }
        return;
    }

    scroll_last_tick = g_tick_ms;            // 更新滚动时间

    scroll_offset++;                         // 偏移加1

    if (scroll_offset >= scroll_len)         // 判断是否超过长度
    {
        scroll_offset = 0;                   // 回到开头
    }

    scroll_once_count++;                     // 滚动步数加1

    Scroll_UpdateWindow();                   // 更新显示窗口

    if (scroll_once_count >= scroll_len)     // 判断是否已经完整滚动一圈
    {
        scroll_once_count = 0;               // 清空步数
    }
}


// 设置滚动速度
void Scroll_SetSpeed(uint16_t speed_ms)
{
    if (speed_ms < 50)                       // 判断速度下限
    {
        speed_ms = 50;                       // 限制最小50ms
    }

    scroll_speed_ms = speed_ms;              // 保存滚动速度
}


// 切换滚动速度
void Scroll_ToggleSpeed(void)
{
    if (g_speed == SPEED_SLOW)
    {
        g_speed = SPEED_FAST;
        Scroll_SetSpeed(g_speed);
    }
    else
    {
        g_speed = SPEED_SLOW;
        Scroll_SetSpeed(g_speed);
    }
}


// 停止滚动
void Scroll_Stop(void)
{
    scroll_active = 0;                       // 关闭滚动

    scroll_offset = 0;                       // 清空偏移

    scroll_once_count = 0;                   // 清空步数
}


// 获取滚动状态
uint8_t Scroll_IsActive(void)
{
    return scroll_active;                    // 返回滚动启用状态
}

////////////////////// beep ///////////////////////////



// 初始化蜂鸣器
void Beep_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOK);     // 使能GPIOK

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOK)) // 等待GPIOK就绪
    {
    }

    GPIOPinTypeGPIOOutput(BEEP_PORT_BASE, BEEP_GPIO_PIN); // 配置PK5为输出

    Beep_Off();                              // 默认关闭蜂鸣器

    beep_active = 0;                         // 清空激活状态

    beep_alarm_mode = 0;                     // 清空闹钟模式

    beep_start_tick = 0;                     // 清空开始时间

    beep_span_ms = 0;                        // 清空持续时间

    beep_toggle_tick = 0;                    // 清空切换时间
}


// 打开蜂鸣器
void Beep_On(void)
{
    GPIOPinWrite(BEEP_PORT_BASE,             // 选择GPIOK
        BEEP_GPIO_PIN,                       // 选择PK5
        BEEP_GPIO_PIN);                      // 输出高电平

    beep_output = 1;                         // 保存输出状态
}


// 关闭蜂鸣器
void Beep_Off(void)
{
    GPIOPinWrite(BEEP_PORT_BASE,             // 选择GPIOK
        BEEP_GPIO_PIN,                       // 选择PK5
        0x00);                               // 输出低电平

    beep_output = 0;                         // 保存输出状态
}


// 启动定时蜂鸣
void Beep_Start(uint16_t ms)
{
    if (ms < 10)                             // 判断最短时间
    {
        ms = 10;                             // 限制为10ms
    }

    if (ms > 5000)                           // 判断最长时间
    {
        ms = 5000;                           // 限制为5000ms
    }

    beep_active = 1;                         // 设置激活状态

    beep_alarm_mode = 0;                     // 关闭闹钟节奏模式

    beep_start_tick = g_tick_ms;             // 记录开始时间

    beep_span_ms = ms;                       // 保存持续时间

    Beep_On();                               // 打开蜂鸣器
}


// 停止蜂鸣
void Beep_Stop(void)
{
    beep_active = 0;                         // 清除激活状态

    beep_alarm_mode = 0;                     // 清除闹钟模式

    beep_span_ms = 0;                        // 清除持续时间

    beep_start_tick = 0;                     // 清除开始时间

    beep_toggle_tick = 0;                    // 清除切换时间

    Beep_Off();                              // 关闭蜂鸣器
}


// 蜂鸣器任务
void Beep_Task(void)
{
    if (beep_active == 0)                    // 判断蜂鸣器是否未激活
    {
        return;                              // 直接返回
    }

    if (beep_alarm_mode == 0)                // 判断是否普通定时蜂鸣
    {
        if (Tick_TimedOut(beep_start_tick, beep_span_ms) != 0) // 判断是否超时
        {
            Beep_Stop();                     // 停止蜂鸣
        }

        return;                              // 普通模式结束
    }

    if (Tick_TimedOut(beep_start_tick, 10000) != 0) // 判断闹钟是否超过10秒
    {
        Beep_Stop();                         // 自动停止闹钟蜂鸣

        return;                              // 返回
    }

    if (Tick_TimedOut(beep_toggle_tick, 200) != 0) // 判断是否到200ms节奏
    {
        beep_toggle_tick = g_tick_ms;        // 更新切换时间

        if (beep_output == 0)                // 判断当前是否关闭
        {
            Beep_On();                       // 打开蜂鸣器
        }
        else
        {
            Beep_Off();                      // 关闭蜂鸣器
        }
    }
}


// 启动闹钟节奏蜂鸣
void Beep_AlarmStart(void)
{
    beep_active = 1;                         // 设置激活状态

    beep_alarm_mode = 1;                     // 设置闹钟节奏模式

    beep_start_tick = g_tick_ms;             // 记录开始时间

    beep_toggle_tick = g_tick_ms;            // 记录切换时间

    Beep_On();                               // 先打开蜂鸣器
}


// 停止闹钟节奏蜂鸣
void Beep_AlarmStop(void)
{
    Beep_Stop();                             // 停止蜂鸣
}


// 获取蜂鸣器状态
uint8_t Beep_IsActive(void)
{
    return beep_active;                      // 返回激活状态
}

////////////////////// fsm_edit ///////////////////////////



// 更新编辑显示
static void FSM_UpdateDisplay(void)
{
    char text[9] = {0};                      // 8位显示字符串

    if (g_edit_state == EDIT_DATE)           // 判断是否编辑日期
    {
        text[0] = (char)('0' + edit_date.y / 1000); // 年千位
        text[1] = (char)('0' + (edit_date.y % 1000) / 100); // 年百位
        text[2] = (char)('0' + (edit_date.y % 100) / 10); // 年十位
        text[3] = (char)('0' + edit_date.y % 10); // 年个位
        text[4] = (char)('0' + edit_date.m / 10); // 月十位
        text[5] = (char)('0' + edit_date.m % 10); // 月个位
        text[6] = (char)('0' + edit_date.d / 10); // 日十位
        text[7] = (char)('0' + edit_date.d % 10); // 日个位
        text[8] = '\0';                     // 结束符

        if (edit_index == 0)                // 编辑年
        {
            edit_blink_mask = 0x0F;         // 年两位闪烁
        }
        else if (edit_index == 1)           // 编辑月
        {
            edit_blink_mask = 0x30;         // 月两位闪烁
        }
        else
        {
            edit_blink_mask = 0xC0;         // 日两位闪烁
        }

        Display_SetStr(text, 0x08);         // 显示YY.MM.DD
    }
    else if (g_edit_state == EDIT_TIME)      // 判断是否编辑时间
    {
        text[0] = (char)('0' + edit_time.h / 10); // 时十位
        text[1] = (char)('0' + edit_time.h % 10); // 时个位
        text[2] = (char)('0' + edit_time.mi / 10); // 分十位
        text[3] = (char)('0' + edit_time.mi % 10); // 分个位
        text[4] = (char)('0' + edit_time.s / 10); // 秒十位
        text[5] = (char)('0' + edit_time.s % 10); // 秒个位
        text[6] = ' ';                      // 补空格
        text[7] = ' ';                      // 补空格
        text[8] = '\0';                     // 结束符

        if (edit_index == 0)                // 编辑时
        {
            edit_blink_mask = 0x03;         // 时两位闪烁
        }
        else if (edit_index == 1)           // 编辑分
        {
            edit_blink_mask = 0x0C;         // 分两位闪烁
        }
        else
        {
            edit_blink_mask = 0x30;         // 秒两位闪烁
        }

        Display_SetStr(text, 0x0A);         // 显示HH.MM.SS
    }
    else if (g_edit_state == EDIT_ALARM)     // 判断是否编辑闹钟
    {
        text[0] = (char)('0' + edit_alarm.t.h / 10); // 时十位
        text[1] = (char)('0' + edit_alarm.t.h % 10); // 时个位
        text[2] = (char)('0' + edit_alarm.t.mi / 10); // 分十位
        text[3] = (char)('0' + edit_alarm.t.mi % 10); // 分个位
        text[4] = (char)('0' + edit_alarm.t.s / 10); // 秒十位
        text[5] = (char)('0' + edit_alarm.t.s % 10); // 秒个位
        text[6] = edit_alarm.enabled ? 'O' : 'O'; // 闹钟开关字符
        text[7] = edit_alarm.enabled ? 'N' : 'F'; // 闹钟开关字符
        text[8] = '\0';                     // 结束符

        if (edit_index == 0)                // 编辑时
        {
            edit_blink_mask = 0x03;         // 时闪烁
        }
        else if (edit_index == 1)           // 编辑分
        {
            edit_blink_mask = 0x0C;         // 分闪烁
        }
        else if (edit_index == 2)           // 编辑秒
        {
            edit_blink_mask = 0x30;         // 秒闪烁
        }
        else
        {
            edit_blink_mask = 0xC0;         // ON/OFF闪烁
        }

        Display_SetStr(text, 0x0A);         // 显示闹钟
    }

    disp_blink_mask = edit_blink_mask;       // 设置闪烁掩码
}


// 进入指定编辑状态
static void FSM_Enter(edit_state_t state)
{
    g_edit_state = state;                    // 设置编辑状态

    edit_index = 0;                          // 默认编辑第一个字段

    edit_last_key_tick = g_tick_ms;          // 记录进入时间

    edit_date = g_date;                      // 拷贝日期

    edit_time = g_time;                      // 拷贝时间

    edit_alarm = g_alarm;                    // 拷贝闹钟

    LED_SetEdit(1);                          // 点亮编辑LED

    FSM_UpdateDisplay();                     // 更新显示
}


// 当前字段加1
void FSM_AddField(void)
{
    edit_last_key_tick = g_tick_ms;          // 更新时间戳

    if (g_edit_state == EDIT_DATE)           // 判断编辑日期
    {
        if (edit_index == 0)                 // 年
        {
            edit_date.y++;                   // 年加1

            if (edit_date.y > 9999)         // 判断上限
            {
                edit_date.y = 0000;          // 回到2000
            }

            if (edit_date.d > Clock_GetMonthDays(edit_date.y, edit_date.m)) // 修正日
            {
                edit_date.d = Clock_GetMonthDays(edit_date.y, edit_date.m); // 钳制日期
            }
        }
        else if (edit_index == 1)            // 月
        {
            edit_date.m++;                   // 月加1

            if (edit_date.m > 12)           // 判断上限
            {
                edit_date.m = 1;             // 回到1月
            }

            if (edit_date.d > Clock_GetMonthDays(edit_date.y, edit_date.m)) // 修正日
            {
                edit_date.d = Clock_GetMonthDays(edit_date.y, edit_date.m); // 钳制日期
            }
        }
        else                                 // 日
        {
            edit_date.d++;                   // 日加1

            if (edit_date.d > Clock_GetMonthDays(edit_date.y, edit_date.m)) // 判断上限
            {
                edit_date.d = 1;             // 回到1日
            }
        }
    }
    else if (g_edit_state == EDIT_TIME)      // 判断编辑时间
    {
        if (edit_index == 0)                 // 时
        {
            edit_time.h = (uint8_t)((edit_time.h + 1) % 24); // 小时加1
        }
        else if (edit_index == 1)            // 分
        {
            edit_time.mi = (uint8_t)((edit_time.mi + 1) % 60); // 分钟加1
        }
        else                                 // 秒
        {
            edit_time.s = (uint8_t)((edit_time.s + 1) % 60); // 秒加1
        }
    }
    else if (g_edit_state == EDIT_ALARM)     // 判断编辑闹钟
    {
        if (edit_index == 0)                 // 时
        {
            edit_alarm.t.h = (uint8_t)((edit_alarm.t.h + 1) % 24); // 小时加1
        }
        else if (edit_index == 1)            // 分
        {
            edit_alarm.t.mi = (uint8_t)((edit_alarm.t.mi + 1) % 60); // 分钟加1
        }
        else if (edit_index == 2)            // 秒
        {
            edit_alarm.t.s = (uint8_t)((edit_alarm.t.s + 1) % 60); // 秒加1
        }
        else
        {
            edit_alarm.enabled = (uint8_t)!edit_alarm.enabled; // 切换使能
        }
    }

    FSM_UpdateDisplay();                     // 更新显示
}


// 初始化编辑状态机
void FSM_Init(void)
{
    g_edit_state = EDIT_IDLE;                // 设置为空闲

    edit_index = 0;                          // 清空编辑索引

    edit_last_key_tick = 0;                  // 清空按键时间

    edit_blink_mask = 0;                     // 清空闪烁掩码

    disp_blink_mask = 0;                     // 关闭显示闪烁

    LED_SetEdit(0);                          // 熄灭编辑LED
}


// 编辑状态机任务
void FSM_Task(void)
{
    if (g_edit_state == EDIT_IDLE)           // 判断是否空闲
    {
        return;                              // 空闲直接返回
    }

    if (Tick_TimedOut(edit_last_key_tick, 5000) != 0) // 判断5秒无操作
    {
        FSM_ExitCancel();                    // 放弃退出
    }
}


// 处理按键
void FSM_HandleKey(key_code_t key, key_event_t event)
{
    if (event == KEV_NONE)                   // 判断无事件
    {
        return;                              // 直接返回
    }

    if (key != KEY_ADD && event != KEV_SHORT && event != KEV_LONG) // 只处理按下和长按
    {
        return;                              // 其他事件忽略
    }

    edit_last_key_tick = g_tick_ms;          // 更新时间戳

    if (g_edit_state == EDIT_IDLE)           // 判断当前空闲
    {
        if ((key == KEY_FUNC) && (event == KEV_SHORT)) // FUNC短按进入日期编辑
        {
            FSM_Enter(EDIT_DATE);            // 进入日期编辑
        }

        return;                              // 空闲处理结束
    }

    if ((key == KEY_FUNC) && (event == KEV_LONG)) // FUNC长按保存退出
    {
        FSM_ExitSave();                      // 保存退出

        return;                              // 结束
    }

    if ((key == KEY_SAVE) && (event == KEV_SHORT)) // SAVE保存退出
    {
        FSM_ExitSave();                      // 保存退出

        return;                              // 结束
    }

    if ((key == KEY_FUNC) && (event == KEV_SHORT)) // FUNC短按切换编辑项
    {
        if (g_edit_state == EDIT_DATE)       // 当前日期编辑
        {
            FSM_Enter(EDIT_TIME);            // 进入时间编辑
        }
        else if (g_edit_state == EDIT_TIME)  // 当前时间编辑
        {
            FSM_Enter(EDIT_ALARM);           // 进入闹钟编辑
        }
        else
        {
            FSM_ExitCancel();                // 回到空闲且不保存
        }

        return;                              // 结束
    }

    if ((key == KEY_SHIFT) && (event == KEV_SHORT)) // SHIFT移动字段
    {
        edit_index++;                        // 编辑字段加1

        if (g_edit_state == EDIT_ALARM)      // 判断闹钟字段数量
        {
            if (edit_index >= 4)             // 闹钟有4个字段
            {
                edit_index = 0;              // 回到第一个字段
            }
        }
        else
        {
            if (edit_index >= 3)             // 日期/时间有3个字段
            {
                edit_index = 0;              // 回到第一个字段
            }
        }

        FSM_UpdateDisplay();                 // 更新显示

        return;                              // 结束
    }

    if ((key == KEY_ADD) && (event == KEV_SHORT)) // ADD加当前字段
    {
        FSM_AddField();                      // 字段加1

        return;                              // 结束
    }

    if ((key == KEY_ADD) && (event == KEV_LONG)) // ADD长按快速加
    {
        fast_add = true;                    // 设置快速增加标志

        return;                              // 结束
    }

    if ((key == KEY_ADD) && (event == KEV_UP)) // ADD长按松开
    {
        fast_add = false;                   // 取消快速增加标志

        return;                              // 结束
    }
}


// 保存并退出
void FSM_ExitSave(void)
{
    if (g_edit_state == EDIT_DATE)           // 判断保存日期
    {
        Clock_SetDate(edit_date);            // 写入日期
    }
    else if (g_edit_state == EDIT_TIME)      // 判断保存时间
    {
        Clock_SetTime(edit_time);            // 写入时间
    }
    else if (g_edit_state == EDIT_ALARM)     // 判断保存闹钟
    {
        Clock_SetAlarm(edit_alarm);          // 写入闹钟
    }

    g_edit_state = EDIT_IDLE;                // 回到空闲

    edit_index = 0;                          // 清空索引

    edit_blink_mask = 0;                     // 清空闪烁掩码

    disp_blink_mask = 0;                     // 关闭闪烁

    LED_SetEdit(0);                          // 熄灭编辑LED
}


// 放弃并退出
void FSM_ExitCancel(void)
{
    g_edit_state = EDIT_IDLE;                // 回到空闲

    edit_index = 0;                          // 清空索引

    edit_blink_mask = 0;                     // 清空闪烁掩码

    disp_blink_mask = 0;                     // 关闭闪烁

    LED_SetEdit(0);                          // 熄灭编辑LED
}


// 获取是否编辑中
uint8_t FSM_IsEditing(void)
{
    if (g_edit_state == EDIT_IDLE)           // 判断是否空闲
    {
        return 0;                            // 返回未编辑
    }

    return 1;                                // 返回编辑中
}


// 获取闪烁掩码
uint8_t FSM_GetBlinkMask(void)
{
    return edit_blink_mask;                  // 返回闪烁掩码
}

////////////////////// boot ///////////////////////////



// 初始化开机动画
void Boot_Init(void)
{
    Boot_Reset();                            // 重置开机动画
}


// 开机动画任务
void Boot_Run(void)
{
    if (boot_done != 0)                      // 判断是否已经完成
    {
        return;                              // 完成则返回
    }

    switch (boot_stage)                      // 判断当前阶段
    {
        case BOOT_STAGE_ALL_ON_1:
            Display_SetStr("88888888", 0xFF); // 数码管全亮

            LED_SetDirect(0xFF);             // LED全亮

            if (Tick_TimedOut(boot_stage_tick, 800) != 0) // 判断阶段时间
            {
                boot_stage = BOOT_STAGE_ALL_OFF_1; // 进入全灭阶段

                boot_stage_tick = g_tick_ms; // 更新阶段时间
            }
            break;

        case BOOT_STAGE_ALL_OFF_1:
            Display_SetStr("        ", 0);                 // 数码管全灭

            LED_SetDirect(0x00);             // 退出LED直控并恢复默认

            if (Tick_TimedOut(boot_stage_tick, 800) != 0) // 判断阶段时间
            {
                boot_stage = BOOT_STAGE_ALL_ON_2; // 进入学号阶段

                boot_stage_tick = g_tick_ms; // 更新阶段时间
            }
            break;

		case BOOT_STAGE_ALL_ON_2:
            Display_SetStr("88888888", 0xFF); // 数码管全亮

            LED_SetDirect(0xFF);             // LED全亮

            if (Tick_TimedOut(boot_stage_tick, 800) != 0) // 判断阶段时间
            {
                boot_stage = BOOT_STAGE_ALL_OFF_2; // 进入全灭阶段

                boot_stage_tick = g_tick_ms; // 更新阶段时间
            }
            break;

        case BOOT_STAGE_ALL_OFF_2:
            Display_SetStr("        ", 0);

            LED_SetDirect(0x00);             // 退出LED直控并恢复默认

            if (Tick_TimedOut(boot_stage_tick, 800) != 0) // 判断阶段时间
            {
                boot_stage = BOOT_STAGE_ID_ON; // 进入学号阶段

                boot_stage_tick = g_tick_ms; // 更新阶段时间
            }
            break;

        case BOOT_STAGE_ID_ON:
            Display_SetStr(BOOT_STUDENT_ID, 0x00); // 显示学号

            if (Tick_TimedOut(boot_stage_tick, 800) != 0) // 判断阶段时间
            {
                boot_stage = BOOT_STAGE_ID_OFF; // 进入学号熄灭阶段

                boot_stage_tick = g_tick_ms; // 更新阶段时间
            }
            break;

        case BOOT_STAGE_ID_OFF:
            Display_SetStr("        ", 0);                 // 清空显示

            if (Tick_TimedOut(boot_stage_tick, 300) != 0) // 判断阶段时间
            {
                boot_stage = BOOT_STAGE_NAME_ON; // 进入姓名阶段

                boot_stage_tick = g_tick_ms; // 更新阶段时间
            }
            break;

        case BOOT_STAGE_NAME_ON:
            Display_SetStr(BOOT_NAME, 0x00); // 显示姓名拼音

            if (Tick_TimedOut(boot_stage_tick, 800) != 0) // 判断阶段时间
            {
                boot_stage = BOOT_STAGE_NAME_OFF; // 进入姓名熄灭阶段

                boot_stage_tick = g_tick_ms; // 更新阶段时间
            }
            break;

        case BOOT_STAGE_NAME_OFF:
            Display_SetStr("        ", 0);                 // 清空显示

            if (Tick_TimedOut(boot_stage_tick, 300) != 0) // 判断阶段时间
            {
                boot_stage = BOOT_STAGE_VERSION; // 进入版本阶段

                boot_stage_tick = g_tick_ms; // 更新阶段时间
            }
            break;

        case BOOT_STAGE_VERSION:
            Display_SetStr(BOOT_VERSION, 0x00); // 显示版本号V6.2

            if (Tick_TimedOut(boot_stage_tick, 1000) != 0) // 判断阶段时间
            {
                boot_stage = BOOT_STAGE_DONE; // 进入完成阶段

                boot_stage_tick = g_tick_ms; // 更新阶段时间
            }
            break;

        case BOOT_STAGE_DONE:
            boot_done = 1;                   // 设置完成标志

            LED_SetDirect(0x00);             // 确保退出LED直控

            Display_SetStr("        ", 0);                 // 清空显示
            break;

        default:
            boot_stage = BOOT_STAGE_DONE;    // 异常时直接完成
            LED_SetDirect(0x00);             // 确保退出LED直控

            boot_done = 1;                   // 设置完成
            break;
    }
}


// 判断开机动画是否完成
uint8_t Boot_IsDone(void)
{
    return boot_done;                        // 返回完成标志
}


// 重置开机动画
void Boot_Reset(void)
{
    boot_stage = BOOT_STAGE_ALL_ON_1;          // 回到全亮阶段

    boot_stage_tick = g_tick_ms;             // 记录阶段时间

    boot_done = 0;                           // 清除完成标志
}

////////////////////// protocol ///////////////////////////



// 查找字符
static char *Protocol_FindChar(char *s, char ch)
{
    if (s == 0)                              // 判断空指针
    {
        return 0;                            // 返回空
    }

    while (*s != '\0')                       // 遍历字符串
    {
        if (*s == ch)                        // 判断是否匹配
        {
            return s;                        // 返回位置
        }

        s++;                                 // 指针后移
    }

    return 0;                                // 未找到
}


// 获取是否夜间模式
uint8_t Protocol_IsNightMode(void)
{
    return protocol_mode_night;              // 返回夜间模式标志
}


// 应用昼夜模式
static void Protocol_ApplyMode(void)
{
    alarm_t alarm = g_alarm;                 // 闹钟临时变量

    if (protocol_mode_night != 0)            // 判断是否夜间模式
    {
        if (alarm.ringing != 0)              // 判断是否正在响铃
        {
            Clock_AlarmStop();               // 夜间自动停止响铃
            alarm = g_alarm;                 // 重新读取停止后的状态
        }

        alarm.enabled = 0;                   // 夜间强制关闭闹钟
        alarm.ringing = 0;                   // 夜间不允许响铃
        Clock_SetAlarm(alarm);               // 回写闹钟状态
    }
    else
    {
        alarm.enabled = protocol_alarm_enabled; // 恢复白天闹钟使能状态
        alarm.ringing = 0;                   // 退出夜间时不保留响铃
        Clock_SetAlarm(alarm);               // 回写闹钟状态
    }

    Protocol_SendEventDisp(Display_GetStr(), Display_GetDpBitmap()); // 上报显示状态以更新显示
    Protocol_SendEventLed(LED_GetState());              // 上报LED状态以更新LED
}


// 设置昼夜模式
static void Protocol_SetModeNight(uint8_t night)
{
    if ((night != 0) && (protocol_mode_night == 0)) // 判断是否从白天切到夜间
    {
        protocol_alarm_enabled = g_alarm.enabled; // 记录白天模式闹钟使能状态
    }

    protocol_mode_night = (night != 0) ? 1 : 0; // 保存模式
    Protocol_ApplyMode();                    // 立即应用模式影响
}


// 发送当前日期
static void Protocol_SendDate(void)
{
    char text[16] = {0};                     // 发送缓存

    text[0] = 'O';                           // 应答头
    text[1] = 'K';                           //
    text[2] = ' ';                           // 空格

    if (g_format == FMT_LEFT)
    {
        text[3] = (char)('0' + (g_date.y / 1000) % 10); // 年千位
        text[4] = (char)('0' + (g_date.y / 100) % 10); // 年百位
        text[5] = (char)('0' + (g_date.y / 10) % 10); // 年十位
        text[6] = (char)('0' + g_date.y % 10);  // 年个位
        text[7] = '.';                          // 分隔符
        text[8] = (char)('0' + g_date.m / 10); // 月十位
        text[9] = (char)('0' + g_date.m % 10); // 月个位
        text[10] = '.';                          // 分隔符
        text[11] = (char)('0' + g_date.d / 10); // 日十位
        text[12] = (char)('0' + g_date.d % 10); // 日个位
        text[13] = '\0';                         // 结束符

        Serial_SendLine(text);                   // 发送日期
    }
    else
    {
        text[3] = (char)('0' + g_date.d % 10);
        text[4] = (char)('0' + g_date.d / 10);
        text[5] = '.';
        text[6] = (char)('0' + g_date.m % 10);
        text[7] = (char)('0' + g_date.m / 10);
        text[8] = '.';
        text[9] = (char)('0' + g_date.y % 10);
        text[10] = (char)('0' + (g_date.y / 10) % 10);
        text[11] = (char)('0' + (g_date.y / 100) % 10);
        text[12] = (char)('0' + (g_date.y / 1000) % 10);
        text[13] = '\0';

        Serial_SendLine(text);                   // 发送日期
    }
}


// 发送当前时间
static void Protocol_SendTime(void)
{
    char text[16] = {0};                     // 发送缓存

    text[0] = 'O';                           // 应答头
    text[1] = 'K';
    text[2] = ' ';

    if (g_format == FMT_LEFT)
    {
        text[3] = (char)('0' + g_time.h / 10);  // 时十位
        text[4] = (char)('0' + g_time.h % 10);  // 时个位
        text[5] = '.';                          // 分隔符
        text[6] = (char)('0' + g_time.mi / 10); // 分十位
        text[7] = (char)('0' + g_time.mi % 10); // 分个位
        text[8] = '.';                          // 分隔符
        text[9] = (char)('0' + g_time.s / 10);  // 秒十位
        text[10] = (char)('0' + g_time.s % 10); // 秒个位
        text[11] = '\0';                         // 结束符

        Serial_SendLine(text);                   // 发送时间
    }
    else
    {
        text[3] = (char)('0' + g_time.s % 10);
        text[4] = (char)('0' + g_time.s / 10);
        text[5] = '.';
        text[6] = (char)('0' + g_time.mi % 10);
        text[7] = (char)('0' + g_time.mi / 10);
        text[8] = '.';
        text[9] = (char)('0' + g_time.h % 10);
        text[10] = (char)('0' + g_time.h / 10);
        text[11] = '\0';

        Serial_SendLine(text);                   // 发送时间
    }
}


// 发送闹钟
static void Protocol_SendAlarm(void)
{
    char text[24] = {0};                     // 发送缓存

    text[0] = 'O';                           // 应答头
    text[1] = 'K';
    text[2] = ' ';

    if (g_format == FMT_LEFT)
    {
        text[3] = (char)('0' + g_alarm.t.h / 10);  // 时十位
        text[4] = (char)('0' + g_alarm.t.h % 10);  // 时个位
        text[5] = '.';                          // 分隔符
        text[6] = (char)('0' + g_alarm.t.mi / 10); // 分十位
        text[7] = (char)('0' + g_alarm.t.mi % 10); // 分个位
        text[8] = '.';                          // 分隔符
        text[9] = (char)('0' + g_alarm.t.s / 10);  // 秒十位
        text[10] = (char)('0' + g_alarm.t.s % 10); // 秒个位
        text[11] = '\0';                         // 结束符

        Serial_SendLine(text);                   // 发送时间
    }
    else
    {
        text[3] = (char)('0' + g_alarm.t.s % 10);
        text[4] = (char)('0' + g_alarm.t.s / 10);
        text[5] = '.';
        text[6] = (char)('0' + g_alarm.t.mi % 10);
        text[7] = (char)('0' + g_alarm.t.mi / 10);
        text[8] = '.';
        text[9] = (char)('0' + g_alarm.t.h % 10);
        text[10] = (char)('0' + g_alarm.t.h / 10);
        text[11] = '\0';

        Serial_SendLine(text);                   // 发送时间
    }
}


// 处理GET命令
static void Protocol_HandleGet(char *sub)
{
    sub++;
    Utils_Trim(sub);                              // 去除前后空格

    if (Utils_StrCaseEq(sub, "DATE") != 0) // 判断DATE
    {
        Protocol_SendDate();                 // 发送日期
    }
    else if (Utils_StrCaseEq(sub, "TIME") != 0) // 判断TIME
    {
        Protocol_SendTime();                 // 发送时间
    }
    else if (Utils_StrCaseEq(sub, "ALARM") != 0) // 判断ALARM
    {
        Protocol_SendAlarm();                // 发送闹钟
    }
    else if (Utils_StrCaseEq(sub, "DISP") != 0) // 判断DISP
    {
        if (g_format == FMT_LEFT) Serial_SendLine(disp_on ? "OK ON" : "OK OFF"); // 发送显示状态
        else Serial_SendLine(disp_on ? "OK NO" : "OK FFO"); // 发送显示状态
    }
    else if (Utils_StrCaseEq(sub, "FORMAT") != 0) // 判断FORMAT
    {
        Serial_SendLine(g_format == FMT_LEFT ? "OK LEFT" : "OK THGIR"); // 发送格式
    }
    else
    {
        Protocol_SendError("SYNTAX");        // 发送语法错误
    }
}


// 处理SET DATE
static void Protocol_SetDate(char *ctx)
{
    int amount = 0;                          // 参数数量
    int level = 3;                           // 参数级别
    bool has_digit = false;                 // 是否遇到数字

    char *p[6] = {0};                        // 参数指针数组
    date_t date = g_date;                    // 日期临时变量

    bool has_year = 0;                      // 是否有年
    bool has_month = 0;                     // 是否有月
    bool has_day = 0;                       // 是否有日

    for (int i = 0; i < 2 * level; i++)              // 获取3个参数
    {
        amount += 1;

        p[i] = Utils_NextToken(&ctx);        // 获取参数

        if (!has_digit && p[i][0] >= '0' && p[i][0] <= '9') // 判断参数是否以数字开头
        {
            level = amount - 1;

            if (level == 0 || level > 3)                  // 判断是否有参数
            {
                Protocol_SendError("SYNTAX");    // 发送语法错误

                return;                          // 返回
            }

            has_digit = true;                // 标记遇到数字
        }

        if (has_digit && !(p[i][0] >= '0' && p[i][0] <= '9'))
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }

        if (p[i] == 0)                       // 判断参数是否为空
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }
    }

    char *rest = Utils_NextToken(&ctx);          // 获取剩余参数

    if (rest != 0)                          // 判断是否有多余参数
    {
        Protocol_SendError("SYNTAX");        // 发送语法错误

        return;                              // 返回
    }

    for (int i = 0; i < level; i++)              // 判断参数级别
    {
        if (Utils_StrCaseEq(p[i], "YEAR"))             // 判断年
        {
            has_year = true;                 // 标记有年
            date.y = Utils_StrToUint(p[i + level]);   // 设置年
        }
        else if (Utils_StrCaseEq(p[i], "MONTH"))             // 判断月
        {
            has_month = true;                // 标记有月
            date.m = (uint8_t)Utils_StrToUint(p[i + level]);  // 设置月
        }
        else if (Utils_StrCaseEq(p[i], "DATE"))               // 判断日
        {
            has_day = true;                  // 标记有日
            date.d = (uint8_t)Utils_StrToUint(p[i + level]);   // 设置日
        }
        else
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }
    }

    if (!has_year)
    {
        date.y = g_date.y;                   // 使用当前年
    }

    if (!has_month)
    {
        date.m = g_date.m;                   // 使用当前月
    }

    if (!has_day)
    {
        date.d = g_date.d;                   // 使用当前日
    }

    if (Clock_CheckDate(date) == 0)
    {
        Protocol_SendError("SYNTAX");        // 发送语法错误

        return;                              // 返回
    }

    Clock_SetDate(date);                     // 设置日期

    Protocol_SendOK();                       // 发送OK
}


// 处理SET TIME
static void Protocol_SetTime(char *ctx)
{
    int amount = 0;                          // 参数数量
    int level = 3;                           // 参数级别
    bool has_digit = false;                 // 是否遇到数字

    char *p[6] = {0};                        // 参数指针数组
    time_t_ time = g_time;                   // 时间临时变量

    bool has_hour = 0;                      // 是否有小时
    bool has_minute = 0;                    // 是否有分钟
    bool has_second = 0;                    // 是否有秒

    for (int i = 0; i < 2 * level; i++)              // 获取3个参数
    {
        amount += 1;

        p[i] = Utils_NextToken(&ctx);        // 获取参数

        if (!has_digit && p[i][0] >= '0' && p[i][0] <= '9') // 判断参数是否以数字开头
        {
            level = amount - 1;

            if (level == 0 || level > 3)                  // 判断是否有参数
            {
                Protocol_SendError("SYNTAX");    // 发送语法错误

                return;                          // 返回
            }

            has_digit = true;                // 标记遇到数字
        }

        if (has_digit && !(p[i][0] >= '0' && p[i][0] <= '9'))
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }

        if (p[i] == 0)                       // 判断参数是否为空
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }
    }

    char *rest = Utils_NextToken(&ctx);          // 获取剩余参数

    if (rest != 0)                          // 判断是否有多余参数
    {
        Protocol_SendError("SYNTAX");        // 发送语法错误

        return;                              // 返回
    }

    for (int i = 0; i < level; i++)              // 判断参数级别
    {
        if (Utils_StrCaseEq(p[i], "HOUR"))             // 判断小时
        {
            has_hour = true;                 // 标记有小时
            time.h = (uint8_t)Utils_StrToUint(p[i + level]);   // 设置小时
        }
        else if (Utils_StrCaseEq(p[i], "MINUTE") || Utils_StrCaseEq(p[i], "MIN") || Utils_StrCaseEq(p[i], "MINU") || Utils_StrCaseEq(p[i], "MINUT"))         // 判断分钟
        {
            has_minute = true;               // 标记有分钟
            time.mi = (uint8_t)Utils_StrToUint(p[i + level]);  // 设置分钟
        }
        else if (Utils_StrCaseEq(p[i], "SECOND") || Utils_StrCaseEq(p[i], "SEC") || Utils_StrCaseEq(p[i], "SECO") || Utils_StrCaseEq(p[i], "SECON"))         // 判断秒
        {
            has_second = true;               // 标记有秒
            time.s = (uint8_t)Utils_StrToUint(p[i + level]);   // 设置秒
        }
        else
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }
    }

    // 获取现在时间
    if (!has_hour)                         // 如果没有小时参数
    {
        time.h = g_time.h;                   // 使用当前小时
    }

    if (!has_minute)                       // 如果没有分钟参数
    {
        time.mi = g_time.mi;                 // 使用当前分钟
    }

    if (!has_second)                       // 如果没有秒参数
    {
        time.s = g_time.s;                   // 使用当前秒
    }

    if (Clock_CheckTime(time) == 0)          // 判断时间范围
    {
        Protocol_SendError("RANGE");         // 发送范围错误

        return;                              // 返回
    }

    Clock_SetTime(time);                     // 设置时间

    Protocol_SendOK();                       // 发送OK
}


// 处理SET ALARM
static void Protocol_SetAlarm(char *ctx)
{
    int amount = 0;                          // 参数数量
    int level = 3;                           // 参数级别
    bool has_digit = false;                 // 是否遇到数字

    char *p[6] = {0};                        // 参数指针数组
    alarm_t alarm = g_alarm;                    // 闹钟临时变量

    bool has_hour = 0;                      // 是否有小时
    bool has_minute = 0;                    // 是否有分钟
    bool has_second = 0;                    // 是否有秒

    for (int i = 0; i < 2 * level; i++)              // 获取3个参数
    {
        amount += 1;

        p[i] = Utils_NextToken(&ctx);        // 获取参数

        if (i == 0 && Utils_StrCaseEq(p[i], "OFF") != 0)     // 判断关闭
        {
            alarm.enabled = 0;                   // 关闭闹钟

            alarm.ringing = 0;                   // 关闭响铃

            Clock_SetAlarm(alarm);              // 设置闹钟

            protocol_alarm_enabled = alarm.enabled; // 记录白天模式闹钟使能状态

            Protocol_ApplyMode();                // 按当前昼夜模式应用

            Protocol_SendOK();                  // 发送OK

            return;                             // 返回
        }

        if (!has_digit && p[i][0] >= '0' && p[i][0] <= '9') // 判断参数是否以数字开头
        {
            level = amount - 1;

            if (level == 0 || level > 3)                  // 判断是否有参数
            {
                Protocol_SendError("SYNTAX");    // 发送语法错误

                return;                          // 返回
            }

            has_digit = true;                // 标记遇到数字
        }

        if (has_digit && !(p[i][0] >= '0' && p[i][0] <= '9'))
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }

        if (p[i] == 0)                       // 判断参数是否为空
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }
    }

    char *rest = Utils_NextToken(&ctx);          // 获取剩余参数

    if (rest != 0)                          // 判断是否有多余参数
    {
        Protocol_SendError("SYNTAX");        // 发送语法错误

        return;                              // 返回
    }

    for (int i = 0; i < level; i++)              // 判断参数级别
    {
        if (Utils_StrCaseEq(p[i], "HOUR"))             // 判断小时
        {
            has_hour = true;                 // 标记有小时
            alarm.t.h = (uint8_t)Utils_StrToUint(p[i + level]);   // 设置小时
        }
        else if (Utils_StrCaseEq(p[i], "MINUTE") || Utils_StrCaseEq(p[i], "MIN") || Utils_StrCaseEq(p[i], "MINU") || Utils_StrCaseEq(p[i], "MINUT"))         // 判断分钟
        {
            has_minute = true;               // 标记有分钟
            alarm.t.mi = (uint8_t)Utils_StrToUint(p[i + level]);  // 设置分钟
        }
        else if (Utils_StrCaseEq(p[i], "SECOND") || Utils_StrCaseEq(p[i], "SEC") || Utils_StrCaseEq(p[i], "SECO") || Utils_StrCaseEq(p[i], "SECON"))         // 判断秒
        {
            has_second = true;               // 标记有秒
            alarm.t.s = (uint8_t)Utils_StrToUint(p[i + level]);   // 设置秒
        }
        else
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }
    }

    // 获取现在时间
    if (!has_hour)                         // 如果没有小时参数
    {
        alarm.t.h = g_alarm.t.h;                   // 使用当前小时
    }

    if (!has_minute)                       // 如果没有分钟参数
    {
        alarm.t.mi = g_alarm.t.mi;                 // 使用当前分钟
    }

    if (!has_second)                       // 如果没有秒参数
    {
        alarm.t.s = g_alarm.t.s;                   // 使用当前秒
    }

    if (Clock_CheckTime(alarm.t) == 0)       // 判断时间范围
    {
        Protocol_SendError("RANGE");         // 发送范围错误

        return;                              // 返回
    }

    alarm.enabled = 1;                       // 开启闹钟

    alarm.ringing = 0;                       // 关闭响铃

    Clock_SetAlarm(alarm);                   // 设置闹钟

    protocol_alarm_enabled = alarm.enabled;   // 记录白天模式闹钟使能状态

    Protocol_ApplyMode();                    // 按当前昼夜模式应用

    Protocol_SendOK();                       // 发送OK
}


// 将按键名称转换为编号
static key_code_t Convert_Name2Num(char *name)
{
    if (Utils_StrCaseEq(name, "FUNC") != 0)             // 判断FUNC
    {
        return KEY_FUNC;
    }
    else if (Utils_StrCaseEq(name, "SHIFT") != 0)             // 判断SHIFT
    {
        return KEY_SHIFT;
    }
    else if (Utils_StrCaseEq(name, "ADD") != 0)             // 判断ADD
    {
        return KEY_ADD;
    }
    else if (Utils_StrCaseEq(name, "SAVE") != 0)             // 判断SAVE
    {
        return KEY_SAVE;
    }
    else if (Utils_StrCaseEq(name, "DISP") != 0)             // 判断DISP
    {
        return KEY_DISP;
    }
    else if (Utils_StrCaseEq(name, "SPEED") != 0)             // 判断SPEED
    {
        return KEY_SPEED;
    }
    else if (Utils_StrCaseEq(name, "FORMAT") != 0)             // 判断FORMAT
    {
        return KEY_FORMAT;
    }
    else if (Utils_StrCaseEq(name, "EXT") != 0)             // 判断EXT
    {
        return KEY_EXT;
    }
    else if (Utils_StrCaseEq(name, "USER1") != 0)             // 判断USER1
    {
        return KEY_USER1;
    }
    else if (Utils_StrCaseEq(name, "USER2") != 0)             // 判断USER2
    {
        return KEY_USER2;
    }

    return 0;                               // 未找到返回0
}


// 处理SET KEY
static void Protocol_SetKey(char *ctx)
{
    char *p1 = Utils_NextToken(&ctx);     // 获取按键编号

    char *rest = Utils_NextToken(&ctx);          // 获取剩余参数

    if (rest != 0)                          // 判断是否有多余参数
    {
        Protocol_SendError("SYNTAX");        // 发送语法错误

        return;                              // 返回
    }

    key_code_t key_code = Convert_Name2Num(p1);     // 转换按键名称为编号

    if (key_code == 0)                         // 判断参数
    {
        Protocol_SendError("PARAM");    // 参数错误

        return;                          // 返回
    }

    Key_PushEvent(key_code, KEV_DOWN, 1);
    Key_PushEvent(key_code, KEV_UP, 1);
    Key_PushEvent(key_code, KEV_SHORT, 1);

    Protocol_SendOK();                  // 发送OK
}


// 处理SET命令
static void Protocol_HandleSet(char *sub)
{
    uint8_t hex = 0;                         // HEX数据
    int16_t temp = 0;                        // 温度
    char *p1 = 0;                            // 参数1
    char *p2 = 0;                            // 参数2
    weather_code_t weather = WEA_NONE;       // 天气码

    sub ++;
    Utils_Trim(sub);                              // 去除前后空格

    char *space = 0;                          // 空格位置
    char *ctx_norm = 0;                        // 标准化参数
    char *ctx_raw = 0;                         // 原始参数

    space = Protocol_FindChar(sub, ' '); // 找参数空格

    if (space != 0)                      // 判断是否有参数
    {
        *space = '\0';                   // 截断子命令

        ctx_norm = space + 1;            // 标准化参数
    }

    if (Utils_StrCaseEq(sub, "DATE") != 0) // 判断DATE
    {
        Protocol_SetDate(ctx_norm);          // 设置日期
    }
    else if (Utils_StrCaseEq(sub, "TIME") != 0) // 判断TIME
    {
        Protocol_SetTime(ctx_norm);          // 设置时间
    }
    else if (Utils_StrCaseEq(sub, "ALARM") != 0) // 判断ALARM
    {
        Protocol_SetAlarm(ctx_norm);         // 设置闹钟
    }
    else if (Utils_StrCaseEq(sub, "DISP") || Utils_StrCaseEq(sub, "DISPL") || Utils_StrCaseEq(sub, "DISPLA") || Utils_StrCaseEq(sub, "DISPLAY")!= 0) // 判断DISP
    {
        p1 = Utils_NextToken(&ctx_norm);     // 获取ON/OFF

        if (Utils_StrCaseEq(p1, "ON") != 0) // 判断ON
        {
            Display_SetOn(1);                // 打开显示

            Protocol_SendOK();              // 发送OK
        }
        else if (Utils_StrCaseEq(p1, "OFF") != 0) // 判断OFF
        {
            Display_SetOn(0);                // 关闭显示

            Protocol_SendOK();              // 发送OK
        }
        else
        {
            Protocol_SendError("PARAM");    // 参数错误
        }
    }
    else if (Utils_StrCaseEq(sub, "FORMAT") != 0) // 判断FORMAT
    {
        p1 = Utils_NextToken(&ctx_norm);     // 获取LEFT/RIGHT

        if (Utils_StrCaseEq(p1, "LEFT") != 0) // 判断LEFT
        {
            Display_SetFormat(FMT_LEFT);      // 设置左格式

            Protocol_SendOK();              // 发送OK
        }
        else if (Utils_StrCaseEq(p1, "RIGHT") != 0) // 判断RIGHT
        {
            Display_SetFormat(FMT_RIGHT);     // 设置右格式

            Protocol_SendOK();              // 发送OK
        }
        else
        {
            Protocol_SendError("PARAM");    // 参数错误
        }
    }
    else if (Utils_StrCaseEq(sub, "MSG") != 0) // 判断MSG
    {
        if (ctx_norm == 0)                    // 判断消息是否为空
        {
            Protocol_SendError("PARAM");    // 参数错误

            return;                          // 返回
        }

        Utils_Trim(ctx_norm);                 // 去除首尾空格但保留大小写

        Scroll_Set(ctx_norm, 0x00);           // 设置滚动消息

        Protocol_SendOK();                  // 发送OK
    }
    else if (Utils_StrCaseEq(sub, "BEEP") != 0) // 判断BEEP
    {
        p1 = Utils_NextToken(&ctx_norm);     // 获取蜂鸣时间

        if (p1 == 0)                         // 判断参数
        {
            Protocol_SendError("PARAM");    // 参数错误

            return;                          // 返回
        }

        hex = 0;                             // 临时复用变量

        temp = Utils_StrToInt(p1);           // 转为整数

        if ((temp < 10) || (temp > 5000))    // 判断范围
        {
            Protocol_SendError("RANGE");    // 范围错误

            return;                          // 返回
        }

        Beep_Start((uint16_t)temp);          // 启动蜂鸣

        Protocol_SendOK();                  // 发送OK
    }
    else if (Utils_StrCaseEq(sub, "LED") != 0) // 判断LED
    {
        p1 = Utils_NextToken(&ctx_norm);     // 获取HEX参数

        if ((p1 == 0) || (Utils_HexToByte(p1, &hex) == 0)) // 判断HEX是否合法
        {
            Protocol_SendError("PARAM");    // 参数错误

            return;                          // 返回
        }

        LED_SetDirect(hex);                  // 设置LED直控

        Protocol_SendOK();                  // 发送OK
    }
    else if (Utils_StrCaseEq(sub, "WEA") != 0) // 判断天气
    {
        p1 = Utils_NextToken(&ctx_norm);     // 获取温度

        p2 = Utils_NextToken(&ctx_norm);     // 获取天气码

        if ((p1 == 0) || (p2 == 0))          // 判断参数
        {
            Protocol_SendError("PARAM");    // 参数错误

            return;                          // 返回
        }

        temp = Utils_StrToInt(p1);           // 转换温度

        if ((temp < -40) || (temp > 50))     // 判断温度范围
        {
            Protocol_SendError("RANGE");    // 范围错误

            return;                          // 返回
        }

        weather = Weather_ParseCode(p2);     // 解析天气码

        if (weather == WEA_NONE)             // 判断天气码
        {
            Protocol_SendError("PARAM");    // 参数错误

            return;                          // 返回
        }

        Weather_Set((int8_t)temp, weather);  // 设置天气

        Protocol_SendOK();                  // 发送OK
    }
    else if (Utils_StrCaseEq(sub, "MODE") != 0) // 判断MODE
    {
        p1 = Utils_NextToken(&ctx_norm);     // 获取DAY/NIGHT

        if (Utils_StrCaseEq(p1, "DAY") != 0) // 判断DAY
        {
            Protocol_SetModeNight(0);        // 设置白天模式

            Protocol_SendOK();              // 发送OK
        }
        else if (Utils_StrCaseEq(p1, "NIGHT") != 0) // 判断NIGHT
        {
            Protocol_SetModeNight(1);        // 设置夜间模式

            Protocol_SendOK();              // 发送OK
        }
        else
        {
            Protocol_SendError("PARAM");    // 参数错误
        }
    }
    else if (Utils_StrCaseEq(sub, "KEY") != 0) // 判断KEY
    {
        Protocol_SetKey(ctx_norm);         // 设置按键
    }
    else
    {
        Protocol_SendError("SYNTAX");        // 发送语法错误
    }
}


// 初始化协议模块
void Protocol_Init(void)
{
    protocol_alarm_enabled = 1;              // 默认闹钟白天使能状态
    Protocol_SetModeNight(0);                // 默认白天模式
}


// 协议任务
void Protocol_Task(void)
{
    if (Serial_GetLine(protocol_line) != 0)  // 判断是否收到一行
    {
        Protocol_ParseLine(protocol_line);   // 解析命令
    }
}


// 解析一行命令
void Protocol_ParseLine(char *line)
{
    char raw_line[LINE_MAX] = {0};           // 原始行
    char norm_line[LINE_MAX] = {0};          // 标准化行
    char *colon = 0;                         // 冒号位置
    char *space = 0;                         // 空格位置
    char *cmd = 0;                           // 主命令
    char *sub = 0;                           // 子命令
    char *ctx_raw = 0;                       // 原始参数
    char *ctx_norm = 0;                      // 标准化参数
    uint8_t i = 0;                           // 循环变量
    bool end_of_line = false;                   // 是否到达行尾

    if (line == 0)                           // 判断空指针
    {
        return;                              // 直接返回
    }

    for (i = 0; i < LINE_MAX; i++)           // 复制原始行
    {
        raw_line[i] = line[i];               // 保存原始大小写

        norm_line[i] = line[i];              // 保存标准化输入

        if (line[i] == '\0')                 // 判断结束
        {
            end_of_line = true;              // 标记到达行尾
            break;                           // 退出
        }
    }

    if (!end_of_line)                      // 判断是否超长
    {
        Protocol_SendError("LINE TOO LONG");   // 发送过长错误

        return;                              // 返回
    }

    Utils_Trim(raw_line);                    // 整理原始行首尾空格

    Utils_NormalizeCmd(norm_line);           // 标准化命令

    if (Utils_StrCaseEq(norm_line, "*PING") != 0) // 判断PING
    {
        Protocol_SendPong();                 // 发送PONG

        return;                              // 返回
    }

    if (Utils_StrCaseEq(norm_line, "*RST") != 0) // 判断复位
    {
        Display_SetOn(1);                    // 打开显示

        Display_SetFormat(FMT_LEFT);          // 默认左格式

        LED_SetDirect(0x00);                 // 退出LED接管

        Clock_Init();                        // 复位时钟

        protocol_alarm_enabled = 1;          // 复位后恢复默认闹钟使能

        Protocol_SetModeNight(0);            // 恢复白天模式

        Protocol_SendOK();                  // 发送OK

        return;                              // 返回
    }

    if (Utils_StrStartsWithCase(norm_line, "*GET") != 0) // 判断GET
    {
        cmd = norm_line;                     // 主命令指向标准行

        colon = Protocol_FindChar(cmd, ':'); // 找冒号

        if (colon == 0)                      // 判断是否有子命令
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }

        sub = colon;                         // 子命令从冒号开始

        Protocol_HandleGet(sub);             // 处理GET

        return;                              // 返回
    }

    if (Utils_StrStartsWithCase(norm_line, "*SET") != 0) // 判断SET
    {
        colon = Protocol_FindChar(norm_line, ':'); // 标准行找冒号

        if (colon == 0)                      // 判断是否有冒号
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }

        sub = colon;                         // 子命令从冒号开始

        Protocol_HandleSet(sub);             // 处理SET

        return;                              // 返回
    }

    if (Utils_StrStartsWithCase(norm_line, "*NTP") != 0) // 判断NTP同步通知
    {
        space = Protocol_FindChar(norm_line, ' '); // 找空格
        if (space == 0)                      // 判断是否有参数
        {
            Protocol_SendError("SYNTAX");    // 发送语法错误

            return;                          // 返回
        }

        ctx_norm = space + 1;                // 标准化参数

        if (Utils_StrCaseEq(ctx_norm, "SYNC") != 0) // 判断参数
        {
            NTP_SetSynced();                     // 设置NTP同步
            Protocol_SendOK();                  // 发送OK

            return;
        }
        else
        {
            Protocol_SendError("PARAM");    // 参数错误

            return;                          // 返回
        }
    }

    Protocol_SendError("SYNTAX");            // 未知命令
}


// 发送OK
void Protocol_SendOK(void)
{
    Serial_SendLine("OK");                   // 发送OK
}


// 发送错误
void Protocol_SendError(const char *reason)
{
    Serial_SendString("ERROR ");             // 发送错误头

    Serial_SendLine(reason);                 // 发送错误原因
}


//上报按键事件
void Protocol_SendEventKey(const char *name)
{
    Serial_SendString("*EVT:KEY ");          // 发送事件头

    Serial_SendLine(name);                   // 发送按键名
}


// 上报显示事件
void Protocol_SendEventDisp(const char *text, uint8_t dp_hex)
{
    char hex[3] = {0};                       // HEX字符串

    Utils_ByteToHex(dp_hex, hex);            // 转换小数点位图

    Serial_SendString("*EVT:DISP ");         // 发送事件头

    Serial_SendString(text);                 // 发送8字符文本

    Serial_SendChar(' ');                    // 发送空格

    Serial_SendLine(hex);                    // 发送小数点HEX
}


// 上报LED事件
void Protocol_SendEventLed(uint8_t led_hex)
{
    char hex[3] = {0};                       // HEX字符串

    Utils_ByteToHex(led_hex, hex);           // 转换LED状态

    Serial_SendString("*EVT:LED ");          // 发送事件头

    Serial_SendLine(hex);                    // 发送HEX
}


// 上报LED事件
void Protocol_SecretlySendEventLed(uint8_t led_hex)
{
    char hex[3] = {0};                       // HEX字符串

    Utils_ByteToHex(led_hex, hex);           // 转换LED状态

    Serial_SecretlySendString("*EVT:LED ");          // 发送事件头

    Serial_SecretlySendLine(hex);                    // 发送HEX
}


// 上报闹钟事件
void Protocol_SendEventAlarm(uint8_t ringing)
{
    if (ringing != 0)                        // 判断是否响铃
    {
        Serial_SendLine("*EVT:ALARM");       // 上报闹钟开始
    }
    else
    {
        Serial_SendLine("*EVT:ALARM_OFF");   // 上报闹钟停止
    }
}


// 发送PONG
void Protocol_SendPong(void)
{
    uint32_t uptime = 0;                     // 运行秒数
    char text[20] = {0};                     // 发送缓存
    uint8_t i = 0;                           // 位数
    char rev[10] = {0};                      // 反向数字缓存

    uptime = g_tick_ms / 1000;               // 计算运行秒数

    Serial_SendString("*PONG ");             // 发送PONG头

    if (uptime == 0)                         // 判断是否为0
    {
        Serial_SendChar('0');                // 发送0

        Serial_SendString("\r\n");           // 发送换行

        return;                              // 返回
    }

    while (uptime > 0)                       // 转换数字
    {
        rev[i] = (char)('0' + uptime % 10);  // 保存一位

        uptime /= 10;                        // 除10

        i++;                                 // 位数加1
    }

    while (i > 0)                            // 反向输出
    {
        i--;                                 // 指向上一位

        Serial_SendChar(rev[i]);             // 发送数字
    }

    text[0] = '\0';                          // 防止未使用告警

    Serial_SendString("\r\n");               // 发送换行
}


// 上报1s事件
void Protocol_Send1Second(void)
{
    Protocol_SendEventLed(LED_GetState());  // 上报LED状态
    if (disp_on)                            // 判断显示是否打开
    {
        Protocol_SendEventDisp(Display_GetStr(), Display_GetDpBitmap()); // 上报显示状态
    }
    else
    {
        Protocol_SendEventDisp("________", 0x00); // 上报显示关闭
    }
}

////////////////////// weather ///////////////////////////



// 更新天气LED
static void Weather_UpdateLed(void)
{
    if (weather_has_data == 0)              // 判断是否没有天气数据
    {
        return;                             // 直接返回
    }

    weather_led4 = weather_code == WEA_SUN; // 判断晴天LED4常亮

    if ((weather_code == WEA_RAI) || (weather_code == WEA_SNO)) // 判断雨雪
    {
        if (((g_tick_ms / 500) % 2) == 0)   // 1Hz闪烁近似呼吸
        {
            weather_led5 = 1;
        }
        else
        {
            weather_led5 = 0;
        }
    }
    else
    {
        weather_led5 = 0;
    }

    weather_led6 = weather_temp >= 30;                        // 判断高温LED6常亮
}


// 初始化天气模块
void Weather_Init(void)
{
    weather_temp = 0;                       // 清空温度

    weather_code = WEA_NONE;                // 清空天气码

    weather_has_data = 0;                   // 标记无天气数据

    weather_update_tick = 0;                // 清空更新时间

    weather_show_until = 0;                 // 清空短显结束时间

    weather_showing = 0;                    // 清空短显状态

    weather_show_blink = 0;                 // 清空短显闪烁标志
}


// 设置天气
void Weather_Set(int8_t temp, weather_code_t code)
{
    if (temp < -40)                         // 判断温度下限
    {
        temp = -40;                         // 钳制到-40
    }

    if (temp > 50)                          // 判断温度上限
    {
        temp = 50;                          // 钳制到50
    }

    weather_temp = temp;                    // 保存温度

    weather_code = code;                    // 保存天气码

    weather_has_data = 1;                   // 标记有数据

    weather_update_tick = g_tick_ms;        // 记录更新时间

    Weather_UpdateLed();                    // 更新天气LED
}


// 天气任务
void Weather_Task(void)
{
    if (weather_has_data != 0)              // 判断是否有天气数据
    {
        Weather_UpdateLed();                // 周期更新LED5闪烁
    }
}


// 短显天气
void Weather_Show(void)
{
    char text[9] = {0};                     // 显示文本
    int8_t temp = 0;                        // 温度临时变量
    const char *code_str = 0;               // 天气码字符串

    weather_show_blink = 0;                 // 默认不闪烁

    if (weather_has_data == 0)              // 判断是否无天气数据
    {
        disp_blink_mask = 0;                // 关闭闪烁

        Display_SetStr("--C --- ", 0x02);   // 显示无天气数据

        weather_showing = 1;                // 设置短显状态

        weather_show_until = g_tick_ms + 5000; // 设置结束时间

        return;                             // 返回
    }

    if (Tick_TimedOut(weather_update_tick, 3600000UL) != 0) // 判断是否超过1小时未更新
    {
        weather_show_blink = 1;             // 启用1Hz闪烁
    }

    if (weather_show_blink != 0)            // 判断是否需要闪烁
    {
        disp_blink_mask = 0xFF;             // 整个天气界面闪烁
    }
    else
    {
        disp_blink_mask = 0;                // 关闭闪烁
    }

    temp = weather_temp;                    // 读取温度

    if (temp < 0)                           // 判断负温度
    {
        text[0] = '-';                      // 写负号

        temp = (int8_t)(-temp);             // 转正
    }
    else
    {
        text[0] = ' ';                      // 正温度补空格
    }

    text[1] = (char)('0' + temp / 10);      // 温度十位

    text[2] = (char)('0' + temp % 10);      // 温度个位

    text[3] = 'C';                          // 摄氏度C

    text[4] = ' ';                          // 空格

    code_str = Weather_CodeToStr(weather_code); // 获取天气字符串

    text[5] = code_str[0];                  // 天气第1字符

    text[6] = code_str[1];                  // 天气第2字符

    text[7] = code_str[2];                  // 天气第3字符

    text[8] = '\0';                         // 结束符

    Display_SetStr(text, 0x04);             // 显示温度和天气

    weather_showing = 1;                    // 设置短显状态

    weather_show_until = g_tick_ms + 5000;  // 设置结束时间
}


// 判断天气显示是否结束
bool Weather_ShowOver(void)
{
    if (g_tick_ms > weather_show_until)
    {
        weather_showing = 0;
        weather_show_blink = 0;
        disp_blink_mask = 0;                // 恢复正常显示
        return true;
    }
    return false;
}


// 解析天气码
weather_code_t Weather_ParseCode(const char *s)
{
    if (Utils_StrCaseEq(s, "SUN") != 0)     // 判断晴
    {
        return WEA_SUN;                     // 返回晴
    }

    if (Utils_StrCaseEq(s, "CLD") != 0)     // 判断多云
    {
        return WEA_CLD;                     // 返回多云
    }

    if (Utils_StrCaseEq(s, "OVC") != 0)     // 判断阴
    {
        return WEA_OVC;                     // 返回阴
    }

    if (Utils_StrCaseEq(s, "RAI") != 0)     // 判断雨
    {
        return WEA_RAI;                     // 返回雨
    }

    if (Utils_StrCaseEq(s, "SNO") != 0)     // 判断雪
    {
        return WEA_SNO;                     // 返回雪
    }

    if (Utils_StrCaseEq(s, "FOG") != 0)     // 判断雾
    {
        return WEA_FOG;                     // 返回雾
    }

    return WEA_NONE;                        // 默认无天气
}


// 天气码转字符串
const char *Weather_CodeToStr(weather_code_t code)
{
    switch (code)                           // 判断天气码
    {
        case WEA_SUN:
            return "SUN";                   // 晴

        case WEA_CLD:
            return "CLD";                   // 多云

        case WEA_OVC:
            return "OVC";                   // 阴

        case WEA_RAI:
            return "RAI";                   // 雨

        case WEA_SNO:
            return "SNO";                   // 雪

        case WEA_FOG:
            return "FOG";                   // 雾

        default:
            return "---";                   // 无数据
    }
}


// 判断是否有天气数据
uint8_t Weather_HasData(void)
{
    return weather_has_data;                // 返回数据状态
}


// 获取温度
int8_t Weather_GetTemp(void)
{
    return weather_temp;                    // 返回温度
}


// 获取天气码
weather_code_t Weather_GetCode(void)
{
    return weather_code;                    // 返回天气码
}

////////////////////// ntp ///////////////////////////



// 更新NTP LED
static void NTP_UpdateLed(void)
{
		ntp_led = 0;
    if (g_ntp_state == NTP_SYNCED)          // 判断已同步
    {
        ntp_led = 1;                        // LED7常亮
    }
    else if (g_ntp_state == NTP_DRIFT)      // 判断漂移
    {
        if (((g_tick_ms / 500) % 2) == 0)   // 1Hz闪烁
        {
            ntp_led = 1;                    // LED7点亮
        }
    }
}


// 初始化NTP状态
void NTP_Init(void)
{
    g_ntp_state = NTP_UNSYNCED;             // 默认未同步

    ntp_sync_tick = 0;                      // 清空同步时间

    ntp_show_until = 0;                     // 清空显示结束时间

    ntp_showing = 0;                        // 清空显示状态
}


// 设置已同步
void NTP_SetSynced(void)
{
    g_ntp_state = NTP_SYNCED;               // 设置为已同步

    ntp_sync_tick = g_tick_ms;              // 记录同步时间

    NTP_UpdateLed();                        // 更新LED
}


// 设置未同步
void NTP_SetUnsynced(void)
{
    g_ntp_state = NTP_UNSYNCED;             // 设置为未同步

    ntp_sync_tick = 0;                      // 清空同步时间

    NTP_UpdateLed();                        // 更新LED
}


// NTP任务
void NTP_Task(void)
{
    if (g_ntp_state == NTP_SYNCED)          // 判断已同步
    {
        if (Tick_TimedOut(ntp_sync_tick, 86400000UL) != 0) // 判断是否超过24小时
        {
            g_ntp_state = NTP_DRIFT;        // 设置为漂移
        }
    }

    NTP_UpdateLed();                        // 周期更新LED7
}


// 显示NTP状态
void NTP_ShowState(void)
{
    char text[9] = {0};                     // 显示文本
    uint32_t hour = 0;                      // 小时数
    const char *state = 0;                  // 状态字符串

    hour = NTP_GetSyncAgeHour();            // 获取同步经过小时

    if (hour >= 9) hour = 9;

    state = NTP_StateToStr(g_ntp_state);    // 获取状态字符串

    text[0] = (g_ntp_state == NTP_UNSYNCED)? '_' : (char)('0' + hour % 10);      // 小时个位

    text[1] = ' ';                          // 空格

    text[2] = 'S';                          // 标识S

    text[3] = 'Y';                          // 标识Y

    text[4] = ' ';                          // 空格

    text[5] = state[0];                     // 状态第1位

    text[6] = state[1];                     // 状态第2位

    text[7] = ' ';                          // 空格

    text[8] = '\0';                         // 结束符

    Display_SetStr(text, 0x12);             // 显示状态

    ntp_showing = 1;                        // 设置显示状态

    ntp_show_until = g_tick_ms + 3000;      // 显示3秒
}


// NTP显示是否结束
bool NTP_ShowOver(void)
{
    if (g_tick_ms > ntp_show_until)
    {
        ntp_showing = 0;
        return true;
    }
    return false;
}


// NTP状态转字符串
const char *NTP_StateToStr(ntp_state_t state)
{
    switch (state)                          // 判断状态
    {
        case NTP_SYNCED:
            return "OK";                    // 已同步

        case NTP_DRIFT:
            return "DR";                    // 漂移

        default:
            return "NO";                    // 未同步
    }
}


// 获取同步经过小时数
uint32_t NTP_GetSyncAgeHour(void)
{
    if (ntp_sync_tick == 0)                 // 判断是否未同步
    {
        return 0;                           // 返回0
    }

    return (uint32_t)((g_tick_ms - ntp_sync_tick) / 3600000UL); // 返回小时数
}

////////////////////// utils ///////////////////////////



// 软件延时
void Delay(uint32_t value)
{
    uint32_t i = 0;                         // 循环变量

    for (i = 0; i < value; i++)             // 空循环
    {
    }
}


// 字符转大写
uint8_t Utils_ToUpper(uint8_t ch)
{
    if ((ch >= 'a') && (ch <= 'z'))         // 判断是否小写字母
    {
        return (uint8_t)(ch - 'a' + 'A');   // 转换为大写
    }

    return ch;                              // 返回原字符
}


// 判断数字字符
uint8_t Utils_IsDigit(uint8_t ch)
{
    if ((ch >= '0') && (ch <= '9'))         // 判断是否数字
    {
        return 1;                           // 是数字
    }

    return 0;                               // 不是数字
}


// 判断空白字符
uint8_t Utils_IsSpace(uint8_t ch)
{
    if ((ch == ' ') || (ch == '\t'))        // 判断空格或TAB
    {
        return 1;                           // 是空白
    }

    return 0;                               // 不是空白
}


// 字符串转无符号整数
uint16_t Utils_StrToUint(const char *s)
{
    uint16_t value = 0;                     // 结果值

    if (s == 0)                             // 判断空指针
    {
        return 0;                           // 返回0
    }

    while (Utils_IsDigit((uint8_t)*s) != 0) // 遍历数字
    {
        value = (uint16_t)(value * 10 + (*s - '0')); // 累加数值

        s++;                                // 指针后移
    }

    return value;                           // 返回结果
}


// 字符串转有符号整数
int16_t Utils_StrToInt(const char *s)
{
    int16_t sign = 1;                       // 符号
    int16_t value = 0;                      // 结果值

    if (s == 0)                             // 判断空指针
    {
        return 0;                           // 返回0
    }

    if (*s == '-')                          // 判断负号
    {
        sign = -1;                          // 设置负号

        s++;                                // 跳过负号
    }
    else if (*s == '+')                     // 判断正号
    {
        s++;                                // 跳过正号
    }

    while (Utils_IsDigit((uint8_t)*s) != 0) // 遍历数字
    {
        value = (int16_t)(value * 10 + (*s - '0')); // 累加数值

        s++;                                // 指针后移
    }

    return (int16_t)(value * sign);         // 返回带符号结果
}


// 两位HEX转字节
uint8_t Utils_HexToByte(const char *s, uint8_t *out)
{
    uint8_t i = 0;                          // 循环变量
    uint8_t value = 0;                      // 当前值
    uint8_t ch = 0;                         // 当前字符

    if ((s == 0) || (out == 0))             // 判断空指针
    {
        return 0;                           // 返回失败
    }

    for (i = 0; i < 2; i++)                 // 处理两位HEX
    {
        ch = Utils_ToUpper((uint8_t)s[i]);  // 读取并转大写

        value = (uint8_t)(value << 4);      // 左移4位

        if ((ch >= '0') && (ch <= '9'))     // 判断数字
        {
            value |= (uint8_t)(ch - '0');   // 转换数字
        }
        else if ((ch >= 'A') && (ch <= 'F')) // 判断A-F
        {
            value |= (uint8_t)(ch - 'A' + 10); // 转换字母
        }
        else
        {
            return 0;                       // 非法HEX
        }
    }

    *out = value;                           // 输出结果

    return 1;                               // 返回成功
}


// 字节转两位HEX
void Utils_ByteToHex(uint8_t value, char *out)
{
    static const char hex[] = "0123456789ABCDEF"; // HEX表

    if (out == 0)                            // 判断空指针
    {
        return;                              // 直接返回
    }

    out[0] = hex[(value >> 4) & 0x0F];       // 写高4位

    out[1] = hex[value & 0x0F];              // 写低4位

    out[2] = '\0';                           // 添加结束符
}


// 忽略大小写比较
uint8_t Utils_StrCaseEq(const char *a, const char *b)
{
    uint8_t ca = 0;                          // 字符a
    uint8_t cb = 0;                          // 字符b

    if ((a == 0) || (b == 0))                // 判断空指针
    {
        return 0;                            // 返回不相等
    }

    while ((*a != '\0') && (*b != '\0'))     // 遍历字符串
    {
        ca = Utils_ToUpper((uint8_t)*a);     // a转大写

        cb = Utils_ToUpper((uint8_t)*b);     // b转大写

        if (ca != cb)                        // 判断是否不同
        {
            return 0;                        // 返回不相等
        }

        a++;                                 // a后移

        b++;                                 // b后移
    }

    if ((*a == '\0') && (*b == '\0'))        // 判断是否同时结束
    {
        return 1;                            // 返回相等
    }

    return 0;                                // 返回不相等
}


// 忽略大小写前缀判断
uint8_t Utils_StrStartsWithCase(const char *s, const char *prefix)
{
    uint8_t cs = 0;                          // 字符s
    uint8_t cp = 0;                          // 字符prefix

    if ((s == 0) || (prefix == 0))           // 判断空指针
    {
        return 0;                            // 返回失败
    }

    while (*prefix != '\0')                  // 遍历前缀
    {
        cs = Utils_ToUpper((uint8_t)*s);     // 源字符转大写

        cp = Utils_ToUpper((uint8_t)*prefix); // 前缀字符转大写

        if (cs != cp)                        // 判断不同
        {
            return 0;                        // 返回失败
        }

        s++;                                 // 源指针后移

        prefix++;                            // 前缀指针后移
    }

    return 1;                                // 前缀匹配
}


// 去除首尾空格
void Utils_Trim(char *s)
{
    uint16_t start = 0;                      // 起始位置
    uint16_t end = 0;                        // 结束位置
    uint16_t i = 0;                          // 循环变量

    if (s == 0)                              // 判断空指针
    {
        return;                              // 直接返回
    }

    while (Utils_IsSpace((uint8_t)s[start]) != 0) // 跳过前导空格
    {
        start++;                             // 起始后移
    }

    end = start;                             // 初始化结束位置

    while (s[end] != '\0')                   // 找到字符串结尾
    {
        end++;                               // 结束后移
    }

    while ((end > start) && (Utils_IsSpace((uint8_t)s[end - 1]) != 0)) // 去除尾空格
    {
        end--;                               // 结束前移
    }

    for (i = 0; i < (end - start); i++)      // 移动字符串
    {
        s[i] = s[start + i];                 // 复制字符
    }

    s[end - start] = '\0';                   // 添加结束符
}


// 命令整理为大写并压缩空格
void Utils_NormalizeCmd(char *s)
{
    uint16_t r = 0;                          // 读指针
    uint16_t w = 0;                          // 写指针
    uint8_t in_space = 1;                    // 当前是否处于空格

    if (s == 0)                              // 判断空指针
    {
        return;                              // 直接返回
    }

    Utils_Trim(s);                           // 先去除首尾空格

    while (s[r] != '\0')                     // 遍历字符串
    {
        if (Utils_IsSpace((uint8_t)s[r]) != 0) // 判断空白字符
        {
            if (in_space == 0)               // 判断前面不是空格
            {
                s[w] = ' ';                  // 写入一个空格

                w++;                         // 写指针后移

                in_space = 1;                // 标记空格
            }
        }
        else
        {
            s[w] = (char)Utils_ToUpper((uint8_t)s[r]); // 转大写写入

            w++;                             // 写指针后移

            in_space = 0;                    // 标记非空格
        }

        r++;                                 // 读指针后移
    }

    if ((w > 0) && (s[w - 1] == ' '))        // 判断末尾是否空格
    {
        w--;                                 // 去除末尾空格
    }

    s[w] = '\0';                             // 添加结束符
}


// 获取下一个参数
char *Utils_NextToken(char **ctx)
{
    char *start = 0;                         // 参数起始

    if ((ctx == 0) || (*ctx == 0))           // 判断上下文指针
    {
        return 0;                            // 返回空
    }

    while (Utils_IsSpace((uint8_t)**ctx) != 0) // 跳过空白
    {
        (*ctx)++;                            // 后移
    }

    if (**ctx == '\0')                       // 判断是否结束
    {
        return 0;                            // 返回空
    }

    start = *ctx;                            // 记录起始

    while ((**ctx != '\0') && (Utils_IsSpace((uint8_t)**ctx) == 0)) // 找参数结尾
    {
        (*ctx)++;                            // 后移
    }

    if (**ctx != '\0')                       // 判断是否不是结束符
    {
        **ctx = '\0';                        // 切断参数

        (*ctx)++;                            // 后移到下一个字符
    }

    return start;                            // 返回参数
}
