#ifndef ZA_PROTO_CODEC_H
#define ZA_PROTO_CODEC_H

/* 可移植 C99；无动态内存、串口驱动、操作系统或结构体对齐依赖。 */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZA_PROTO_HEADER_SIZE 7u
#define ZA_PROTO_FRAME_OVERHEAD 9u
#define ZA_PROTO_MAX_PAYLOAD 65535u
#define ZA_PROTO_MAX_KEY_LENGTH 255u
#define ZA_PROTO_MAX_FIRMWARE_DATA 248u
#define ZA_PROTO_MAX_SUB_MCU_VERSION 254u
#define ZA_PROTO_FAULT_CODE_LENGTH 7u
/* CMD01/KEY19, B1.bit5 综合警告灯（黄色） */
#define ZA_PROTO_WARNING_YELLOW_BYTE 1u
#define ZA_PROTO_WARNING_YELLOW_MASK 0x20u
#define ZA_PROTO_VEHICLE_KEY_COUNT 41u
#define ZA_PROTO_LEVEL_MAX 1000u /* CMD01/KEY0F */
#define ZA_PROTO_SPEED_SCALE 10u /* KEY01, KEY1D set speed, KEY24 */

enum
{
    ZA_PROTO_CMD_VEHICLE = 1,
    ZA_PROTO_CMD_UPGRADE = 2,
    ZA_PROTO_CMD_CANBOX = 3,
    ZA_PROTO_CMD_SENSOR = 4,
    ZA_PROTO_CMD_MASTER = 5
};
enum
{
    ZA_PROTO_V_SPEED = 0x01,
    ZA_PROTO_V_GEAR,
    ZA_PROTO_V_LIGHTS,
    ZA_PROTO_V_DOORS,
    ZA_PROTO_V_ACC,
    ZA_PROTO_V_BRAKE,
    ZA_PROTO_V_SEATBELT,
    ZA_PROTO_V_HOLD,
    ZA_PROTO_V_TIMESTAMP,
    ZA_PROTO_V_TOTAL_DISTANCE,
    ZA_PROTO_V_TRIP_DISTANCE,
    ZA_PROTO_V_TOTAL_ENERGY,
    ZA_PROTO_V_TRIP_ENERGY,
    ZA_PROTO_V_RANGE,
    ZA_PROTO_V_LEVEL,
    ZA_PROTO_V_DRIVE_MODE,
    ZA_PROTO_V_TIRE_PRESSURE,
    ZA_PROTO_V_TIRE_TEMPERATURE,
    ZA_PROTO_V_CABIN_TEMPERATURE,
    ZA_PROTO_V_LANE_WARNING,
    ZA_PROTO_V_HANDBRAKE,
    ZA_PROTO_V_RPM,
    ZA_PROTO_V_WATER_TEMPERATURE,
    ZA_PROTO_V_FAULTS,
    ZA_PROTO_V_WARNINGS,
    ZA_PROTO_V_SYSTEM_STATE,
    ZA_PROTO_V_BUTTON_EVENT,
    ZA_PROTO_V_BATTERY_LEVEL,
    ZA_PROTO_V_CRUISE_CONTROL,
    ZA_PROTO_V_OUTSIDE_TEMPERATURE,
    ZA_PROTO_V_MAIN_BATTERY_VOLTAGE,
    ZA_PROTO_V_MAIN_BATTERY_CURRENT,
    ZA_PROTO_V_FAULT_CODE,
    ZA_PROTO_V_CHARGING,
    ZA_PROTO_V_DAY_NIGHT,
    ZA_PROTO_V_AVERAGE_SPEED,
    ZA_PROTO_V_DYNAMIC_ENERGY,
    ZA_PROTO_V_TIRE_MAINTENANCE,
    ZA_PROTO_V_OIL_MAINTENANCE,
    ZA_PROTO_V_OIL_FILTER_MAINTENANCE,
    ZA_PROTO_V_CABIN_FILTER_MAINTENANCE
};
enum
{
    ZA_PROTO_S_LIGHT_LUX = 1
};
/* CMD01/KEY1B button IDs and actions. The service passes through unknown values. */
enum
{
    ZA_PROTO_BUTTON_TRIP = 0x01,
    ZA_PROTO_BUTTON_UP = 0x02,
    ZA_PROTO_BUTTON_DOWN = 0x03,
    ZA_PROTO_BUTTON_LEFT = 0x04, /* Left / rotate left. */
    ZA_PROTO_BUTTON_RIGHT = 0x05, /* Right / rotate right. */
    ZA_PROTO_BUTTON_OK = 0x06,
    ZA_PROTO_BUTTON_BACK = 0x07,
    ZA_PROTO_BUTTON_HOME = 0x08,
    ZA_PROTO_BUTTON_PREVIOUS_TRACK = 0x09,
    ZA_PROTO_BUTTON_NEXT_TRACK = 0x0A,
    ZA_PROTO_BUTTON_PLAY = 0x0B,
    ZA_PROTO_BUTTON_PAUSE = 0x0C,
    ZA_PROTO_BUTTON_PLAY_PAUSE = 0x0D,
    ZA_PROTO_BUTTON_PUSH_LEFT = 0x0E,
    ZA_PROTO_BUTTON_PUSH_RIGHT = 0x0F,
    ZA_PROTO_BUTTON_VOLUME_UP = 0x10,
    ZA_PROTO_BUTTON_VOLUME_DOWN = 0x11,
    ZA_PROTO_BUTTON_MUTE = 0x12,
    ZA_PROTO_BUTTON_MODE = 0x13,
    ZA_PROTO_BUTTON_ANSWER = 0x14,
    ZA_PROTO_BUTTON_HANG_UP = 0x15,
    ZA_PROTO_BUTTON_ANSWER_HANG_UP = 0x16,
    ZA_PROTO_BUTTON_MEDIA_SCREEN = 0x17,
    ZA_PROTO_BUTTON_MUSIC_SCREEN = ZA_PROTO_BUTTON_MEDIA_SCREEN, /* Legacy name for 0x17. */
    ZA_PROTO_BUTTON_VIDEO_SCREEN = 0x18,
    ZA_PROTO_BUTTON_UI_SCREEN = 0x19,
    ZA_PROTO_BUTTON_VOICE = 0x1A,
    ZA_PROTO_BUTTON_MENU_SCREEN = 0x1B,
    ZA_PROTO_BUTTON_NAVIGATION_SCREEN = 0x1C,
    ZA_PROTO_BUTTON_SCREEN_OFF = 0x1D,
    ZA_PROTO_BUTTON_FM_SCREEN = 0x1E,
    ZA_PROTO_BUTTON_AM_SCREEN = 0x1F,
    ZA_PROTO_BUTTON_BACKLIGHT_UP = 0x20,
    ZA_PROTO_BUTTON_BACKLIGHT_DOWN = 0x21,
    ZA_PROTO_BUTTON_BLUETOOTH_SCREEN = 0x22,
    ZA_PROTO_BUTTON_FRONT_CAMERA_SCREEN = 0x23,
    ZA_PROTO_BUTTON_REAR_CAMERA_SCREEN = 0x24,
    ZA_PROTO_BUTTON_LEFT_CAMERA_SCREEN = 0x25,
    ZA_PROTO_BUTTON_RIGHT_CAMERA_SCREEN = 0x26,
    ZA_PROTO_BUTTON_PHONE_SCREEN = 0x27,
    ZA_PROTO_BUTTON_BACKLIGHT_ON = 0x28
};
enum
{
    ZA_PROTO_BUTTON_RELEASE = 0x00,
    ZA_PROTO_BUTTON_PRESS = 0x01,
    ZA_PROTO_BUTTON_SHORT_PRESS = 0x02,
    ZA_PROTO_BUTTON_LONG_PRESS = 0x03,
    ZA_PROTO_BUTTON_DOUBLE_CLICK = 0x04
};
enum
{
    ZA_PROTO_FAULT_TYPE_BMS = 0x0001,
    ZA_PROTO_FAULT_TYPE_MOTOR_CONTROLLER = 0x0002
};
enum
{
    ZA_PROTO_M_HEARTBEAT = 1,
    ZA_PROTO_M_HEARTBEAT_INTERVAL = 2,
    ZA_PROTO_M_SYSTEM_STARTED = 3,
    ZA_PROTO_M_FUNCTION_SWITCHES = 4,
    ZA_PROTO_M_VALUE = 5,
    ZA_PROTO_M_EVENT = 6
};
enum
{
    ZA_PROTO_VALUE_BYTES = 0, ZA_PROTO_VALUE_I8, ZA_PROTO_VALUE_U8,
    ZA_PROTO_VALUE_I16, ZA_PROTO_VALUE_U16, ZA_PROTO_VALUE_I32,
    ZA_PROTO_VALUE_U32, ZA_PROTO_VALUE_I64, ZA_PROTO_VALUE_U64
};
enum
{
    ZA_PROTO_VALUE_TIRE_SIZE = 1,
    ZA_PROTO_VALUE_REDUCTION_RATIO = 2,
    ZA_PROTO_VALUE_UTC_TIME = 3,
    ZA_PROTO_VALUE_TOTAL_DISTANCE = 4,
    ZA_PROTO_VALUE_TIRE_MAINTENANCE = 5,
    ZA_PROTO_VALUE_OIL_MAINTENANCE = 6,
    ZA_PROTO_VALUE_OIL_FILTER_MAINTENANCE = 7,
    ZA_PROTO_VALUE_CABIN_FILTER_MAINTENANCE = 8
};
enum
{
    ZA_PROTO_EVENT_CLEAR_TRIP = 1,
    ZA_PROTO_EVENT_BLUETOOTH_CONNECTION = 2,
    ZA_PROTO_EVENT_PROJECTION_CONNECTION = 3,
    ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE = 4,
    ZA_PROTO_EVENT_TRIP_DISPLAY = 5,
    ZA_PROTO_EVENT_RESET_REASON = 6
};
enum
{
    ZA_PROTO_RESET_SOFTWARE = 0x01,
    ZA_PROTO_RESET_UPGRADE = 0x02,
    ZA_PROTO_RESET_FORCED = 0x03,
    ZA_PROTO_RESET_UNKNOWN = 0xff
};
enum
{
    ZA_PROTO_CLEAR_TRIP_IDLE = 0,
    ZA_PROTO_CLEAR_TRIP_A = 1,
    ZA_PROTO_CLEAR_TRIP_B = 2
};
enum
{
    ZA_PROTO_TRIP_DISPLAY_DEFAULT = 0,
    ZA_PROTO_TRIP_DISPLAY_A = 1,
    ZA_PROTO_TRIP_DISPLAY_B = 2
};
enum
{
    ZA_PROTO_PROJECTION_DISCONNECTED = 0,
    ZA_PROTO_PROJECTION_CARPLAY = 1,
    ZA_PROTO_PROJECTION_ANDROID_AUTO = 2,
    ZA_PROTO_PROJECTION_HICAR = 3
};
#define ZA_PROTO_MASTER_VALUE_COUNT 8u
#define ZA_PROTO_MASTER_FIELD_COUNT (4u + ZA_PROTO_MASTER_VALUE_COUNT)
/* Snapshot bits0..3: KEY01..04; bits4..11: KEY05 value IDs1..8. */
#define ZA_PROTO_M_TIRE_SIZE_PRESENT 0x10u
#define ZA_PROTO_M_REDUCTION_RATIO_PRESENT 0x20u
#define ZA_PROTO_M_UTC_TIME_PRESENT 0x40u
#define ZA_PROTO_M_TOTAL_DISTANCE_PRESENT 0x80u
#define ZA_PROTO_M_TIRE_MAINTENANCE_PRESENT 0x0100u
#define ZA_PROTO_M_OIL_MAINTENANCE_PRESENT 0x0200u
#define ZA_PROTO_M_OIL_FILTER_MAINTENANCE_PRESENT 0x0400u
#define ZA_PROTO_M_CABIN_FILTER_MAINTENANCE_PRESENT 0x0800u
enum
{
    ZA_PROTO_CHARGE_IDLE = 0,
    ZA_PROTO_CHARGE_ACTIVE = 1,
    ZA_PROTO_CHARGE_FULL = 2
};
#define ZA_PROTO_CHARGE_NO_DATA UINT32_MAX

enum
{
    ZA_PROTO_U_FILE_SIZE = 1,
    ZA_PROTO_U_CHUNK_SIZE = 2,
    ZA_PROTO_U_PACKET_COUNT = 3,
    ZA_PROTO_U_PACKET_REQUEST = 4,
    ZA_PROTO_U_PACKET_DATA = 4,
    ZA_PROTO_U_COMPLETE = 5,
    /* Deprecated source aliases; use the names above for the current protocol. */
    ZA_PROTO_U_READY = ZA_PROTO_U_FILE_SIZE,
    ZA_PROTO_U_START_REQUEST = ZA_PROTO_U_CHUNK_SIZE,
    ZA_PROTO_U_START_ACK = ZA_PROTO_U_PACKET_COUNT
};
enum
{
    ZA_PROTO_C_VENDOR = 1,
    ZA_PROTO_C_MODEL = 2,
    ZA_PROTO_C_VERSION = 3,
    ZA_PROTO_C_FIRMWARE_NAME = 4,
    ZA_PROTO_C_SUB_MCU_VERSION = 5
};
enum
{
    ZA_PROTO_GEAR_P = 0x00,
    ZA_PROTO_GEAR_R = 0x01,
    ZA_PROTO_GEAR_N = 0x02,
    ZA_PROTO_GEAR_D = 0x03,
    ZA_PROTO_GEAR_D1 = 0x04,
    ZA_PROTO_GEAR_D2 = 0x05,
    ZA_PROTO_GEAR_D3 = 0x06,
    ZA_PROTO_GEAR_D4 = 0x07,
    ZA_PROTO_GEAR_D5 = 0x08,
    ZA_PROTO_GEAR_D6 = 0x09,
    ZA_PROTO_GEAR_D7 = 0x0A,
    ZA_PROTO_GEAR_D8 = 0x0B,
    ZA_PROTO_GEAR_D9 = 0x0C,
    ZA_PROTO_GEAR_D10 = 0x0D,
    ZA_PROTO_GEAR_S = 0x0E,
    ZA_PROTO_GEAR_S1 = 0x0F,
    ZA_PROTO_GEAR_S2 = 0x10,
    ZA_PROTO_GEAR_S3 = 0x11,
    ZA_PROTO_GEAR_S4 = 0x12,
    ZA_PROTO_GEAR_S5 = 0x13,
    ZA_PROTO_GEAR_S6 = 0x14,
    ZA_PROTO_GEAR_S7 = 0x15,
    ZA_PROTO_GEAR_S8 = 0x16,
    ZA_PROTO_GEAR_S9 = 0x17,
    ZA_PROTO_GEAR_S10 = 0x18,
    ZA_PROTO_GEAR_M = 0x19,
    ZA_PROTO_GEAR_M1 = 0x1A,
    ZA_PROTO_GEAR_M2 = 0x1B,
    ZA_PROTO_GEAR_M3 = 0x1C,
    ZA_PROTO_GEAR_M4 = 0x1D,
    ZA_PROTO_GEAR_M5 = 0x1E,
    ZA_PROTO_GEAR_M6 = 0x1F,
    ZA_PROTO_GEAR_M7 = 0x20,
    ZA_PROTO_GEAR_M8 = 0x21,
    ZA_PROTO_GEAR_M9 = 0x22,
    ZA_PROTO_GEAR_M10 = 0x23,
    ZA_PROTO_GEAR_L = 0x24,
    ZA_PROTO_GEAR_L1 = 0x25,
    ZA_PROTO_GEAR_L2 = 0x26,
    ZA_PROTO_GEAR_L3 = 0x27,
    ZA_PROTO_GEAR_L4 = 0x28,
    ZA_PROTO_GEAR_L5 = 0x29,
    ZA_PROTO_GEAR_L6 = 0x2A,
    ZA_PROTO_GEAR_L7 = 0x2B,
    ZA_PROTO_GEAR_L8 = 0x2C,
    ZA_PROTO_GEAR_L9 = 0x2D,
    ZA_PROTO_GEAR_L10 = 0x2E
};
enum
{
    ZA_PROTO_MODE_COMFORT = 0,
    ZA_PROTO_MODE_ECO = 1,
    ZA_PROTO_MODE_SPORT = 2,
    ZA_PROTO_MODE_CUSTOM = 3,
    ZA_PROTO_MODE_WET = 4,
    ZA_PROTO_MODE_OFFROAD = 5
};
enum
{
    ZA_PROTO_LIGHT_LEFT = 0x0001,
    ZA_PROTO_LIGHT_RIGHT = 0x0002,
    ZA_PROTO_LIGHT_HAZARD = 0x0004,
    ZA_PROTO_LIGHT_HIGH = 0x0008,
    ZA_PROTO_LIGHT_LOW = 0x0010,
    ZA_PROTO_LIGHT_REAR_FOG = 0x0020,
    ZA_PROTO_LIGHT_POSITION = 0x0040,
    ZA_PROTO_LIGHT_FRONT_FOG = 0x0080,
    ZA_PROTO_LIGHT_AUTO = 0x0100
};
enum
{
    ZA_PROTO_DOOR_FRONT_LEFT = 1,
    ZA_PROTO_DOOR_FRONT_RIGHT = 2,
    ZA_PROTO_DOOR_REAR_LEFT = 4,
    ZA_PROTO_DOOR_REAR_RIGHT = 8,
    ZA_PROTO_DOOR_TRUNK = 16,
    ZA_PROTO_DOOR_HOOD = 32
};
enum
{
    ZA_PROTO_SEATBELT_DRIVER = 1,
    ZA_PROTO_SEATBELT_PASSENGER = 2,
    ZA_PROTO_LANE_LEFT = 1,
    ZA_PROTO_LANE_RIGHT = 2
};
enum
{
    ZA_PROTO_VENDOR_MSN = 1,
    ZA_PROTO_VENDOR_WY = 2,
    ZA_PROTO_VENDOR_OD = 3,
    ZA_PROTO_VENDOR_RZC = 4,
    ZA_PROTO_VENDOR_HIWORLD = 5,
    ZA_PROTO_VENDOR_LZ = 6,
    ZA_PROTO_VENDOR_XP = 7,
    ZA_PROTO_VENDOR_BNR = 8,
    ZA_PROTO_VENDOR_XBS = 9,
    ZA_PROTO_VENDOR_MOST = 10
};

typedef enum
{
    ZA_PROTO_OK = 0,
    ZA_PROTO_DONE = 1,
    ZA_PROTO_ERR_ARGUMENT = -1,
    ZA_PROTO_ERR_CAPACITY = -2,
    ZA_PROTO_ERR_HEADER = -3,
    ZA_PROTO_ERR_LENGTH = -4,
    ZA_PROTO_ERR_CRC = -5,
    ZA_PROTO_ERR_ENCRYPTION = -6,
    ZA_PROTO_ERR_DECRYPT = -7,
    ZA_PROTO_ERR_TLV = -8,
    ZA_PROTO_ERR_KEY_LENGTH = -9,
    ZA_PROTO_ERR_COMMAND = -10,
    ZA_PROTO_ERR_TIMEOUT = -11,
    ZA_PROTO_ERR_BUSY = -12,
    ZA_PROTO_ERR_IO = -13
} za_proto_result_t;

typedef struct
{
    uint8_t key;
    uint8_t length;
    const uint8_t *value;
} za_proto_item_t;
typedef struct
{
    uint8_t id;
    uint8_t command;
    uint8_t encrypted;
    const uint8_t *raw;
    size_t raw_length;
    const uint8_t *payload;
    size_t payload_length;
} za_proto_frame_t;
typedef struct
{
    const uint8_t *payload;
    size_t length;
    size_t offset;
} za_proto_iterator_t;

/* AES-128 ECB 适配器：必须自行按设备约定解密并去填充。
 * 成功返回 ZA_PROTO_OK 和实际明文长度，失败返回其他值；不可超出 out_capacity。
 * 不提供默认密钥、默认填充，也不将密文当作明文解析。
 */
typedef za_proto_result_t (*za_proto_decrypt_fn)(void *user, const uint8_t *cipher, size_t cipher_length,
    uint8_t *out, size_t out_capacity, size_t *out_length);
typedef struct
{
    za_proto_decrypt_fn decrypt;
    void *user;
    uint8_t *plaintext;
    size_t plaintext_capacity;
} za_proto_crypto_t;

/* 底层工具：CRC 在 length>0 时要求 data 有效；read/write 指针须至少有2/4字节。 */
uint16_t za_proto_crc16(const uint8_t *data, size_t length);
uint16_t za_proto_read_u16le(const uint8_t *p);
uint32_t za_proto_read_u32le(const uint8_t *p);
void za_proto_write_u16le(uint8_t *p, uint16_t value);
void za_proto_write_u32le(uint8_t *p, uint32_t value);
const char *za_proto_result_string(za_proto_result_t result);

/* 整帧校验：KEY 完全按收到的 length 拆分，不检查固定业务长度。
 * 仅检查 TLV 是否越过实际 payload 边界；未知命令/KEY 原样保留。
 * 成功后 frame 引用 raw 或 crypto.plaintext；失败时 frame 不变。
 * raw、plaintext、输出结构不得重叠。*/
za_proto_result_t za_proto_frame_decode(
    const uint8_t *raw, size_t length, const za_proto_crypto_t *crypto, za_proto_frame_t *frame);
za_proto_result_t za_proto_iterator_init(za_proto_iterator_t *it, const za_proto_frame_t *frame);
za_proto_result_t za_proto_iterator_next(za_proto_iterator_t *it, za_proto_item_t *item);

/* present 的 bit(key-1) 表示本帧包含该字段。不自动合并跨帧数据。
 * 重复 KEY 最后一个覆盖前一个；未知 KEY 可通过迭代器读取。
 * lengths[key-1] 保存实际收到的长度（包括0）。便捷数值视图按小端读取，
 * 短值高位补零、长值仅取目标类型低位；数组短值补零、长值取前缀。
 * KEY0F 非 2 字节时 level 为 0。KEY21 非 7 字节时等级、类型和代码均为 0。
 * 业务应结合 lengths 使用；需要完整新格式时使用迭代器，不依赖此旧版视图。 */
#define ZA_PROTO_V_PRESENT(key) (UINT64_C(1) << ((key)-1u)) /* key 必须为 1..ZA_PROTO_VEHICLE_KEY_COUNT */
typedef struct
{
    uint8_t state; /* 0未充电，1充电中，2已充满；其他值原样保留 */
    uint32_t voltage_mv; /* UINT32_MAX 表示无数据；0 是有效数值 */
    uint32_t current_ma; /* UINT32_MAX 表示无数据；符号未定义 */
} za_proto_charging_t;
typedef struct
{
    uint64_t present;
    uint16_t speed; /* KEY01，原始值为车速×10 */
    uint16_t lights;
    uint16_t cabin_temperature_raw;
    uint8_t gear; /* KEY02 原始值，含未定义编码 */
    uint8_t doors;
    uint8_t acc;
    uint8_t brake;
    uint8_t seatbelt;
    uint8_t hold;
    uint32_t timestamp;
    uint32_t total_distance;
    uint32_t trip_distance; /* KEY0B，本次里程 A ×10 */
    uint32_t trip_distance_b; /* 本次里程 B ×10，仅 lengths[ZA_PROTO_V_TRIP_DISTANCE-1] 为 8 时有效 */
    uint32_t total_energy; /* KEY0C，原始值放大10倍 */
    uint32_t trip_energy; /* KEY0D，本次能耗 A ×10 */
    uint32_t range; /* KEY0E，预估可行驶里程 ×10 */
    uint16_t level; /* KEY0F，固定 2 字节小端，原始值 0..1000 */
    uint8_t drive_mode;
    uint8_t tire_pressure[4];
    uint8_t tire_temperature[4];
    uint8_t lane_warning;
    uint8_t handbrake;
    uint8_t rpm_raw; /* 实际 RPM = rpm_raw * 100 */
    int16_t water_temperature_raw; /* KEY17，2字节有符号小端，未定义放大倍率 */
    uint8_t faults[5];
    uint8_t warnings[5];
    uint8_t system_state[5];
    uint8_t button_event[3]; /* 编号、类型、序号；去重及动作由调用方处理 */
    uint8_t battery_level; /* 文档未定义单位及范围 */
    uint8_t cruise_switch; /* 0关闭、1开启；其他值原样保留 */
    uint16_t cruise_speed; /* KEY1D，设定速度×10，线上偏移1处的uint16小端 */
    int16_t outside_temperature_raw; /* int16小端；℃ = 原始值 / 10.0 */
    uint32_t main_battery_voltage_mv; /* KEY1F，原始mV小端 */
    uint32_t main_battery_current_raw; /* KEY20，原始mA小端；符号未定义 */
    int32_t fault_code; /* KEY21，偏移3，int32小端，二进制补码 */
    uint16_t fault_type; /* KEY21，偏移1，uint16小端；未知类型保留 */
    uint8_t fault_level; /* KEY21，偏移0；协议最低等级为1 */
    za_proto_charging_t charging; /* KEY22，线上为1+4+4，不直接映射结构体布局 */
    uint8_t day_night; /* KEY23：0白天，1黑夜，其他值原样保留 */
    uint16_t average_speed_raw; /* KEY24，原始值为平均车速×10，单位及统计周期未定义 */
    uint32_t dynamic_energy; /* KEY25，动态能耗（油耗）×10 */
    uint32_t tire_maintenance_km;
    uint32_t oil_maintenance_km;
    uint32_t oil_filter_maintenance_km;
    uint32_t cabin_filter_maintenance_km;
    uint8_t lengths[ZA_PROTO_VEHICLE_KEY_COUNT];
    uint32_t trip_energy_b; /* KEY0D，本次能耗 B ×10，仅 lengths[ZA_PROTO_V_TRIP_ENERGY-1] 为 8 时有效 */
} za_proto_vehicle_t;
/* CANBox present: bit0 厂商，bit1 车型，bit2 版本，bit3 固件名/匹配式。 */
typedef struct
{
    uint8_t present;
    uint8_t vendor_id;
    uint32_t model_id;
    uint8_t lengths[4];
    /* 原始文本字节，不补 NUL；有效长度取 lengths[2/3]。 */
    uint8_t version[ZA_PROTO_MAX_KEY_LENGTH];
    uint8_t firmware_name[ZA_PROTO_MAX_KEY_LENGTH];
} za_proto_canbox_t;
/* KEY05 可重复上报不同MCU；本视图借用原始item内存，不分配版本表。 */
typedef struct
{
    uint8_t mcu_id;
    uint8_t version_length;
    const uint8_t *version;
    uint8_t content_valid; /* KEY长度>=1且ID为01..FF；N=0表示脱离主MCU通信 */
    za_proto_item_t raw;
} za_proto_sub_mcu_version_t;
typedef struct
{
    uint8_t present; /* bit0: KEY01；缺失与有效零值分开 */
    uint8_t lengths[1];
    uint32_t light_lux; /* CMD04/KEY01，uint32小端，单位lux */
} za_proto_sensor_t;
typedef struct
{
    uint16_t present; /* bit0..3: KEY01..04; bit4..11: KEY05 IDs1..8 */
    uint8_t lengths[ZA_PROTO_MASTER_FIELD_COUNT];
    uint32_t heartbeat_count; /* 主机->MCU，4字节计数，回绕到0 */
    uint32_t heartbeat_interval_ms; /* MCU->主机；0关闭心跳 */
    uint8_t system_started; /* 主机->MCU；1为启动完成，其余值保留 */
    uint8_t function_switches[8]; /* 64位，保留位按原始数据保留 */
    uint16_t tire_size_tenths_inch; /* ID0001，UINT16，英寸x10 */
    uint16_t reduction_ratio_tenths; /* ID0002，UINT16，减速比x10 */
    uint8_t value_types[ZA_PROTO_MASTER_VALUE_COUNT]; /* 按 KEY05 识别码减 1 索引，保存实际收到的类型 */
    uint32_t utc_time; /* ID0003，UINT32，UTC 时间原始值，起点及单位未定义 */
    uint32_t total_distance; /* ID0004，UINT32，总里程原始值，单位及倍率未定义 */
    uint32_t tire_maintenance_km;
    uint32_t oil_maintenance_km;
    uint32_t oil_filter_maintenance_km;
    uint32_t cabin_filter_maintenance_km;
} za_proto_master_t;

/* Borrowed KEY05 view; bytes/text have no assumed encoding or NUL terminator. */
typedef struct
{
    uint8_t type, data_length, content_valid;
    uint16_t id;
    const uint8_t *data;
    za_proto_item_t raw;
} za_proto_master_value_t;
typedef struct
{
    uint16_t id;
    uint8_t state; /* 按 id 解释，见 ZA_PROTO_CLEAR_TRIP_*、ZA_PROTO_PROJECTION_*、ZA_PROTO_TRIP_DISPLAY_*、ZA_PROTO_RESET_* */
    uint8_t content_valid; /* 仅表示 KEY06 长度为 3，未定义的状态原样保留 */
    za_proto_item_t raw;
} za_proto_master_event_t;
typedef struct
{
    uint8_t key;
    uint32_t packet_index;
    const uint8_t *data;
    size_t data_length;
    za_proto_item_t raw;
    uint8_t packet_index_length;
    uint8_t content_valid;
    uint32_t file_size, packet_count;
    uint16_t chunk_size; /* 0 on wire is exposed as 248. */
    uint8_t completion;
    uint8_t mcu_id; /* KEY01: ID byte followed by uint32LE file size. */
} za_proto_upgrade_t;
za_proto_result_t za_proto_vehicle_decode(const za_proto_frame_t *frame, za_proto_vehicle_t *vehicle);
za_proto_result_t za_proto_canbox_decode(const za_proto_frame_t *frame, za_proto_canbox_t *canbox);
/* 仅接收CANBox KEY05；错误KEY/无效指针返回ARGUMENT，字段合法性看content_valid。
 * 原始字节保留；version仅在原item有效期间可用，不补NUL。 */
za_proto_result_t za_proto_canbox_sub_mcu_decode(const za_proto_item_t *item, za_proto_sub_mcu_version_t *version);
/* 与车辆便捷视图相同：记录实际长度，未知KEY跳过，重复KEY最后一次覆盖。 */
za_proto_result_t za_proto_sensor_decode(const za_proto_frame_t *frame, za_proto_sensor_t *sensor);
/* 只解析通知；周期调度和收到启动完成后的厂商上报留在项目层。 */
za_proto_result_t za_proto_master_decode(const za_proto_frame_t *frame, za_proto_master_t *master);
za_proto_result_t za_proto_master_value_decode(const za_proto_item_t *item, za_proto_master_value_t *value);
za_proto_result_t za_proto_master_event_decode(const za_proto_item_t *item, za_proto_master_event_t *event);
/* 升级逐 KEY 解析，无固定长度限制，raw 保留完整 KEY。
 * 仅04取最多4字节序号，其余字节为data；packet_index_length<4表示序号不完整，
 * 业务层应检查 content_valid；只验证字段，不驱动升级。其他KEY（含未知KEY）的data为全部收到的内容。 */
za_proto_result_t za_proto_upgrade_decode(const za_proto_item_t *item, za_proto_upgrade_t *upgrade);
/* KEY02 档位名为静态 ASCII 字符串，未定义的编码返回 NULL。 */
const char *za_proto_gear_name(uint8_t gear);
/* 四轮顺序为左前/右前/左后/右后；胎压以整数毫 bar 返回并四舍五入。 */
uint16_t za_proto_tire_pressure_mbar(uint8_t raw);
int16_t za_proto_tire_temperature_c(uint8_t raw);

/* 可选发送辅助；TLV append 的 value 不得与 buffer 重叠。
 * frame_encode 允许 payload 与 out 重叠（先移动内容再写包头）。失败时 used/out_length 不变。
 * encrypted=1 时 payload 必须由平台先完成 AES 加密，长度是密文字节数。
 * encrypted=0 时 payload 为 KEY/长度/值序列。ID 由调用方管理。 */
za_proto_result_t za_proto_tlv_append(uint8_t *buffer, size_t capacity, size_t *used, uint8_t key,
    const uint8_t *value, size_t length);
za_proto_result_t za_proto_frame_encode(uint8_t id, uint8_t command, uint8_t encrypted, const uint8_t *payload,
    size_t payload_length, uint8_t *out, size_t capacity, size_t *out_length);

typedef void (*za_proto_frame_fn)(void *user, const za_proto_frame_t *frame);
typedef void (*za_proto_error_fn)(void *user, za_proto_result_t error);
typedef struct
{
    uint8_t *buffer;
    size_t capacity;
    size_t used;
    za_proto_crypto_t crypto;
    za_proto_frame_fn on_frame;
    za_proto_error_fn on_error;
    void *user;
    uint8_t busy;
} za_proto_parser_t;
/* 每个串口使用一个独立 parser 和缓冲区。buffer 至少9字节，容量限制可接收帧长。
 * crypto 可为 NULL；有 AES 时 plaintext 与 buffer 必须分开。
 * 初始化成功后，parser 不可复制；除重新初始化外禁止修改其成员。
 */
za_proto_result_t za_proto_parser_init(za_proto_parser_t *parser, uint8_t *buffer, size_t capacity,
    const za_proto_crypto_t *crypto, za_proto_frame_fn on_frame, za_proto_error_fn on_error, void *user);
/* 任意分包/连包；回调同步发生。frame/item/data 指针仅在回调返回前有效。
 * frames 可为 NULL。协议错误通过 on_error 通知后继续恢复；返回值表示调用本身状态。
 * 同一 parser 不支持并发或回调中重入 feed/reset/expire。 */
za_proto_result_t za_proto_parser_feed(za_proto_parser_t *parser, const uint8_t *data, size_t length, size_t *frames);
za_proto_result_t za_proto_parser_reset(za_proto_parser_t *parser);
/* 由平台定时器在接收间隔超时后调用；清空残帧并通知 ZA_PROTO_ERR_TIMEOUT。 */
za_proto_result_t za_proto_parser_expire(za_proto_parser_t *parser);

#ifdef __cplusplus
}
#endif
#endif
