# ZA Protocol

宙奥通用通信协议的独立 C99 实现，包含编解码、状态/事件服务、串口薄适配和 .NET 绑定。

仓库：[JacyHuang/za_protocol](https://github.com/JacyHuang/za_protocol)

## 协议文档

**完整协议见根目录 [PROTOCOL.md](PROTOCOL.md)。** 内容从用户提供的 DOCX 整理，
保留帧结构、41 项车辆 KEY、40 位位图、按键事件、MCU 升级、CANBox、传感器和主控通知，
包含源文档 SHA-256。协议来源与兼容约定见 [protocol/SOURCE.md](protocol/SOURCE.md)。

帧结构：`5A 4F | ID8 | CMD8 | ENC8 | LEN16LE | {KEY8 LEN8 VALUE} | CRC16LE`。
多字节整数按小端处理；128 字节不是解析上限。未定义的单位、符号、密钥或填充不猜测。

## 接口分类与 za_common 的关系

本库统一使用 **za_proto_** / **ZA_PROTO_** 命名空间，公共头文件名也使用同一前缀。
这样能与现有 za_common 的 za_protocol.h、za_crc16、ZA_OK 和 GPIO 按键接口共存。

| 类别 | 公共头文件 | 接口前缀及示例 |
| --- | --- | --- |
| 帧、TLV、流式解析 | za_proto_codec.h | za_proto_frame_*、za_proto_tlv_*、za_proto_parser_* |
| 车辆/CANBox/升级/传感器/主控字段 | za_proto_codec.h | za_proto_vehicle_decode、za_proto_canbox_decode、za_proto_upgrade_decode、za_proto_sensor_decode、za_proto_master_decode、za_proto_canbox_sub_mcu_decode |
| 状态、事件、统一 TX | za_proto_service.h | za_proto_service_init/feed/tick/get_vehicle/get_sensor/get_master/get_sub_mcu/poll_event/send_items |
| 串口薄适配 | za_proto_port.h | za_proto_port_init/read/write/deinit |
| C/.NET 互调 | bindings/dotnet/za_proto_dotnet.h | za_proto_dotnet_*；C# 使用 NativeCodec/NativeStream |

za_common 继续提供通用工具、OS、GPIO 按键扫描等能力；本库不引入它作为依赖，
不复制其完整 OS 适配层。项目可以用 za_os_* 实现本库已有的时钟和同步回调。
本库接收的是协议已上报的按键事件，不扫描 GPIO，也不替发送端识别长按。

旧 za_common 协议实现没有本协议的 ID 字节，KEY 长度使用两字节，部分 CMD/KEY 和位定义
也与当前文档不同，不能仅更换头文件或把两套函数名互相别名。详情见 [MIGRATION.md](MIGRATION.md)。

## 目录

```text
include/
  za_proto_codec.h         帧、字段和编解码 API
  za_proto_service.h       状态、事件和发送服务
  za_proto_port.h          纯 C 串口接口
src/
  codec/za_proto_codec.c
  service/za_proto_service.c
port/
  luban_lite/
    za_proto_port.c        UART 初始化/关闭、收发、接收通知
    SConscript
bindings/dotnet/           可选 C ABI 和 C# 绑定
examples/
  luban_lite.c             项目主循环与 UI 接入
  baremetal.c
tests/                    编解码、服务、UART 薄适配及语言绑定测试
PROTOCOL.md               完整协议正文
PORTABILITY.md            移植边界
MIGRATION.md              命名迁移和 za_common 共存
```

编解码和服务只依赖标准 C，不创建线程、不分配堆内存，不包含 RTOS、HAL、LVGL 或文件系统。
串口 port 不创建任务、锁或定时器，不调用解析器；项目负责接收调度、毫秒时钟和并发同步。
当前仅实装 Luban-Lite，Melis 在实际接入时再增加，见 [PORTABILITY.md](PORTABILITY.md)。

## 项目接入

服务内存和缓冲区由项目长期持有，接收由一个主循环或任务串行执行：

```c
#include "za_proto_service.h"
#include "za_proto_port.h"

/* 项目初始化服务、时钟和同步回调，再初始化串口。 */
za_proto_port_config_t config;
za_proto_port_config_default(&config);
config.on_rx = project_rx_notify; /* 可能在中断中执行，只通知/唤醒 */
int result = za_proto_port_init(&uart, &config);
```

项目接收任务/主循环：

```c
while ((count = za_proto_port_read(uart, bytes, sizeof(bytes))) > 0) {
    za_proto_service_feed(&service, bytes, (size_t)count, project_now_ms());
}
za_proto_service_tick(&service, project_now_ms()); /* 无数据时也周期调用 */
```

项目提供 service 的 write 回调，内部转调 za_proto_port_write；多任务环境同时提供状态锁和
独立 TX 锁。异步 DMA 发送必须等完成或复制到 port 拥有的缓冲区后再返回。
完整可编译的主循环示例见 [examples/luban_lite.c](examples/luban_lite.c)。

### 本机协议转换与虚拟接收

本机 CAN、一线通等适配层先解码各自协议，用 `za_proto_tlv_append()` 组装 KEY，
再用 `za_proto_frame_encode()` 编码成一个完整 ZA 帧，提交给同一个服务：

```c
za_proto_result_t result =
    za_proto_service_receive_frame(&service, encoded, encoded_length, project_now_ms());
```

虚拟接收复用线上帧校验、快照合并、事件、观察回调和错误统计，失败时直接返回帧错误码。
缓冲区在调用返回后可以重用。UART 的残帧和接收超时独立保留。
多个输入共用同一毫秒时钟，与 `feed()`、`tick()` 一起由项目串行调用。
同一 KEY 按提交顺序更新。UART 字节流继续用 `feed()`。
UART 和虚拟入口的按键序号分别去重。多个本机适配器共用虚拟入口时，
由项目统一分配虚拟按键事件序号。

UI 读取自己的快照：

```c
za_proto_vehicle_snapshot_t snapshot;
if (za_proto_service_get_vehicle(&service, &snapshot) == ZA_PROTO_OK &&
    za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_SPEED)) {
    ui_set_speed(snapshot.value.speed / (double)ZA_PROTO_SPEED_SCALE);
}
```

有效字段收到零值仍有效；未更新字段保留上次值。age_ms 和 za_proto_vehicle_field_fresh
支持项目自己的过期策略。updated/changed 描述最近一帧，不代表自 UI 上次读取以来的累计变化。

充电信息位于 snapshot.value.charging，先检查 KEY22 的长度有效性，再分别检查电压/电流哨兵：

```c
if (za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_CHARGING)) {
    uint32_t mv = snapshot.value.charging.voltage_mv;
    uint32_t ma = snapshot.value.charging.current_ma;
    /* mv/ma 各自等于 ZA_PROTO_CHARGE_NO_DATA 时无数据；0 是有效值。 */
    ui_set_charging(snapshot.value.charging.state, mv, ma);
}
```

传感器 CMD04 与车辆 CMD01 分开存储，KEY01 不会互相覆盖：

```c
za_proto_sensor_snapshot_t sensor;
if (za_proto_service_get_sensor(&service, &sensor) == ZA_PROTO_OK &&
    (sensor.valid & 1u)) {
    ui_set_light_lux(sensor.value.light_lux);
}
```

light_age_ms 支持项目自己的超时策略；未收到时为 UINT32_MAX，有效光照零值正常保留。
光照没有定义无数据哨兵，不能把充电信息的 FFFFFFFF 规则用于光照。

平均车速 KEY24 通过 `za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_AVERAGE_SPEED)` 检查有效性，
再读取 `snapshot.value.average_speed_raw`。即时车速和定速设定分别读取 `snapshot.value.speed`、`snapshot.value.cruise_speed`。
这三个字段均为放大10倍的线上原始值，供界面使用时除以 `ZA_PROTO_SPEED_SCALE`（10）可保留一位小数。
协议未指定速度单位及平均车速统计周期。

**档位 KEY02** 的原始值在 `snapshot.value.gear` 中。D1、D2、L 现为 `0x04`、`0x05`、`0x24`。
D、S、M、L 各支持 1～10 档。原先硬编码 `0x04` 表示 L 的项目需要改用 `ZA_PROTO_GEAR_L` 并重新编译。
`za_proto_gear_name` 返回静态档位名，未定义的编码返回 `NULL`。发送端和接收端需要使用同一版编码。

**综合警告灯（黄色）** 位于警告提示 KEY19 的 B1.bit5。故障报警 KEY18 的 B4 全部保留。以下示例只在对应字段有效时更新 UI。

```c
if (za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_GEAR))
{
    const char *name = za_proto_gear_name(snapshot.value.gear);
    ui_set_gear(name ? name : "--");
}
if (za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_WARNINGS))
{
    const uint8_t flags = snapshot.value.warnings[ZA_PROTO_WARNING_YELLOW_BYTE];
    ui_set_yellow_warning((flags & ZA_PROTO_WARNING_YELLOW_MASK) != 0);
}
```

本次里程 KEY0B 和本次能耗 KEY0D 各自支持 4 字节 A 或 8 字节 A/B。总能耗 `total_energy`（KEY0C）和本次能耗 `trip_energy`、`trip_energy_b` 均按原始值除以 10 显示。
当 `za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_TRIP_ENERGY)` 成立且 `snapshot.value.lengths[ZA_PROTO_V_TRIP_ENERGY - 1] == 8` 时，B 能耗有效。4 字节上报会清除旧的 B 值。未携带 KEY0D 的帧保留上次能耗。

剩余电量（油量）KEY0F 固定 2 字节小端，范围 0～1000。
`za_proto_vehicle_field_ok` 会检查 KEY0F 的长度和范围。以下示例将原始值 850 显示为 85.0%。

```c
if (za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_TRIP_DISTANCE)) {
    ui_set_trip_a(snapshot.value.trip_distance / 10.0);
    if (snapshot.value.lengths[ZA_PROTO_V_TRIP_DISTANCE - 1] == 8) {
        ui_set_trip_b(snapshot.value.trip_distance_b / 10.0);
    } else {
        ui_hide_trip_b();
    }
}
if (za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_LEVEL)) {
    ui_set_level_percent(snapshot.value.level / 10.0);
}
```

预估可行驶里程 `range`（KEY0E）和动态能耗 `dynamic_energy`（KEY25）均按原始值除以 10 显示。

KEY26～29 分别上报轮胎、机油、机油滤清器和空调格保养公里数。库按与下表 KEY05 参数一致的 `uint32_t` 读取 4 字节小端原值。
例如，`za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_OIL_MAINTENANCE)` 返回真时，读取 `snapshot.value.oil_maintenance_km`。
四项车辆字段与主控参数同名，快照各自独立。业务层决定如何计算保养提醒。

使用 `za_proto_vehicle_decode` 直接读取时，先检查 KEY0F 的存在位、长度为 2 且 `level <= ZA_PROTO_LEVEL_MAX`。
例如 `0F 02 52 03` 为 850，`0F 02 00 00` 为有效零值。旧的单字节上报会使快照中该字段失效。

按键使用队列或回调，初始化时任选其一：

```c
za_proto_event_t event;
while (za_proto_service_poll_event(&service, &event) == ZA_PROTO_OK) {
    project_button(event.button, event.action, event.sequence);
}
```

队列模式提供 events/event_capacity，on_event 保持 NULL；回调模式设置 on_event，不再同时入队。
只忽略与上一事件序号相同的重复事件，FF→00 正常交付；队列溢出计入 event_drops。
整帧提交后在锁外回调；异步交付须复制内容，LVGL 操作留在其所属线程。

`za_proto_codec.h` 提供 `ZA_PROTO_BUTTON_*` 常量，框架按原样交付编号和事件类型。
媒体界面键使用 `ZA_PROTO_BUTTON_MEDIA_SCREEN`（0x17）。旧常量 `ZA_PROTO_BUTTON_MUSIC_SCREEN` 仍指向同一编号。
按键表列出了语音、导航、熄屏、收音、背光、蓝牙和四路摄像头界面等新增编号。各项目可按自身功能定义对应动作。
项目可在 `project_button()` 中按当前前台页面和连接状态选定目标。例如，收到
`ZA_PROTO_BUTTON_NEXT_TRACK` 的 `ZA_PROTO_BUTTON_SHORT_PRESS` 时，
互联界面可把它交给当前互联会话，蓝牙音乐页可把它交给蓝牙播放器。
同一事件只发给选定目标。对切歌和接听等单次动作，项目按目标接口挑选一种触发事件，
避免同一次按键的按下、短按和松开分别执行一遍。需要按下与松开的控制端可按原顺序转交两种事件。
有线协议不带目标字段。未知编号或类型仍交给项目判定，项目只对已映射的组合执行动作。

现有 lihang_meter 的 za_dashboard_* 项目接口保持不变：项目接收侧先应用本帧按键和里程，
UI 继续读取 za_dashboard_get_snapshot。显示切换、本地清零、单位/动画和升级文件业务留在项目。

## 主控通知与项目行为

CMD05 的 KEY01/02/03 长度分别为4/4/1字节；心跳计数uint32，周期单位ms。
主机默认周期1000ms，收到周期0时关闭。公共库不创建心跳定时器，也不自动发送CANBox报告。

```c
za_proto_master_snapshot_t master;
if (za_proto_service_get_master(&service, &master) == ZA_PROTO_OK) {
    if ((master.updated & master.valid & 2u) != 0) {
        project_set_heartbeat_period(master.value.heartbeat_interval_ms);
    }
    if ((master.updated & master.valid & 4u) != 0 &&
        master.value.system_started == 1) {
        project_post_canbox_report();
    }
}
```

上述动作在 CMD05 的 on_frame 回调中处理，或复制通知后交给项目任务处理。
用 updated 判断本帧是否包含字段，不用 changed 去重启动通知：相同启动值再次到达仍是通知。
未收到的字段 valid 未置位，age_ms 为 UINT32_MAX；周期默认值由项目初始化为1000ms。
不要在回调里重入 feed/tick。CANBox主动上报通过项目发送队列或回调返回后执行，
沿用同一个 za_proto_service_send_items 发送通道，保留帧ID顺序。

车辆KEY23为明确的白天/黑夜模式，直接读取车辆快照的day_night（0/1）。
不从传感器光照推断模式或添加未定义阈值。

### 功能开关、数值参数及事件

CMD05/KEY04是8字节功能开关，`master.value.function_switches`保留完整64位，
`master.valid & 0x08`表示长度有效。KEY05包含类型1字节、识别码2字节和原始内容。

| KEY05 识别码 | 类型 | `master.value` 字段 | `master.valid` 掩码 | `age_ms` 下标 |
| --- | --- | --- | --- | --- |
| 0001 轮胎尺寸 | UINT16 | `tire_size_tenths_inch`（英寸×10） | `ZA_PROTO_M_TIRE_SIZE_PRESENT` | 4 |
| 0002 减速比 | UINT16 | `reduction_ratio_tenths`（×10） | `ZA_PROTO_M_REDUCTION_RATIO_PRESENT` | 5 |
| 0003 UTC 时间 | UINT32 | `utc_time` | `ZA_PROTO_M_UTC_TIME_PRESENT` | 6 |
| 0004 总里程 | UINT32 | `total_distance` | `ZA_PROTO_M_TOTAL_DISTANCE_PRESENT` | 7 |
| 0005 轮胎保养公里数 | UINT32 | `tire_maintenance_km` | `ZA_PROTO_M_TIRE_MAINTENANCE_PRESENT` | 8 |
| 0006 机油保养公里数 | UINT32 | `oil_maintenance_km` | `ZA_PROTO_M_OIL_MAINTENANCE_PRESENT` | 9 |
| 0007 机油滤清器保养公里数 | UINT32 | `oil_filter_maintenance_km` | `ZA_PROTO_M_OIL_FILTER_MAINTENANCE_PRESENT` | 10 |
| 0008 空调格保养公里数 | UINT32 | `cabin_filter_maintenance_km` | `ZA_PROTO_M_CABIN_FILTER_MAINTENANCE_PRESENT` | 11 |

主机可通过 `za_proto_master_app.h` 一次发送两项参数，以下数值均为原始整数。

```c
uint8_t utc[7], distance[7];
za_proto_item_t items[] = {
    za_proto_master_u32_item(utc, ZA_PROTO_VALUE_UTC_TIME, 123u),
    za_proto_master_u32_item(distance, ZA_PROTO_VALUE_TOTAL_DISTANCE, 456u)
};
za_proto_result_t result = za_proto_service_send_items(&service, ZA_PROTO_CMD_MASTER, items, 2);
```

接收端通过 `za_proto_service_get_master` 读取快照。用 `master.valid & ZA_PROTO_M_UTC_TIME_PRESENT` 判断 UTC 时间有效，检查当前帧时再与 `master.updated` 按位相与。
同一识别码取帧内最后一次上报。错误类型或长度只清除该参数的有效位。
UTC 时间和总里程按原始整数保存。CMD01/KEY0A 的车辆里程和 CMD05/KEY05 的主控里程分别存储。

下发机油保养 10000 km 可使用 `za_proto_master_u32_item(payload, ZA_PROTO_VALUE_OIL_MAINTENANCE, 10000u)`，其中 `payload` 为 7 字节缓冲区。
主控的 `present`、`valid`、`updated` 和 `changed` 扩为 16 位，低 8 位含义不变。车辆和主控结构均有扩展，C 调用方须与库一起重新编译。

其它识别码可在 `on_frame` 中遍历，使用 `za_proto_master_value_decode` 取得借用视图。
先检查 `content_valid`，文本和原始字节按实际长度使用。INT64/UINT64 始终为 8 字节。

KEY06 固定 3 字节，由小端 uint16 事件 ID 和 1 字节状态组成。

| 事件常量 | ID | 状态 |
| --- | --- | --- |
| `ZA_PROTO_EVENT_CLEAR_TRIP` | 0001 | 0 空闲，1 清空里程 A，2 清空里程 B |
| `ZA_PROTO_EVENT_BLUETOOTH_CONNECTION` | 0002 | 0 空闲，1 活动 |
| `ZA_PROTO_EVENT_PROJECTION_CONNECTION` | 0003 | 0 未连接，1 CarPlay，2 Android Auto，3 HiCar |
| `ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE` | 0004 | 0 空闲，1 活动 |
| `ZA_PROTO_EVENT_TRIP_DISPLAY` | 0005 | 0 默认状态，1 里程 A，2 里程 B |
| `ZA_PROTO_EVENT_RESET_REASON` | 0006 | 0x01 软件复位，0x02 升级复位，0x03 强制复位，0xFF 未知原因 |

主机使用 `za_proto_master_app.h` 发送互联状态通知，例如 Android Auto 已连接。

```c
za_proto_result_t result = za_proto_master_send_event(
    &service, ZA_PROTO_EVENT_PROJECTION_CONNECTION, ZA_PROTO_PROJECTION_ANDROID_AUTO);
```

初始化时配置`config.on_master_event`，在完整状态提交且解锁后逐条通知项目。
接收方同时检查 `event->id` 和 `event->state`。仅对已定义的状态执行相应动作。

- 清空本次里程使用 `ZA_PROTO_EVENT_CLEAR_TRIP`，状态为 `ZA_PROTO_CLEAR_TRIP_A` 或 `ZA_PROTO_CLEAR_TRIP_B`。状态 `ZA_PROTO_CLEAR_TRIP_IDLE` 不触发清零。
- 里程显示使用 `ZA_PROTO_EVENT_TRIP_DISPLAY`，状态为 `ZA_PROTO_TRIP_DISPLAY_DEFAULT`、`ZA_PROTO_TRIP_DISPLAY_A` 或 `ZA_PROTO_TRIP_DISPLAY_B`。默认显示内容由接入项目决定。
- 复位原因使用 `ZA_PROTO_EVENT_RESET_REASON`，状态依次为 `ZA_PROTO_RESET_SOFTWARE`、`ZA_PROTO_RESET_UPGRADE`、`ZA_PROTO_RESET_FORCED` 和 `ZA_PROTO_RESET_UNKNOWN`。发送接口校验这四种状态。接收回调保留其他状态的原始值。库不执行复位或电源操作。

例如，主机调用 `za_proto_master_send_event(&service, ZA_PROTO_EVENT_TRIP_DISPLAY, ZA_PROTO_TRIP_DISPLAY_B)` 通知显示里程 B。
主机调用 `za_proto_master_send_event(&service, ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE, 1)` 可发送清空总里程通知。
KEY06 事件不会改写 KEY05 的总里程参数或 CMD01 的车辆里程快照。
事件不作为可覆盖状态缓存，无协议事件序号可供去重；相同通知再次收到仍回调。
回调中的event/raw借用指针只到返回前有效，需要排队时复制所需字段，不能重入feed/tick。
未配置回调时仍可通过on_frame自行解析；不创建线程，不自动清空里程或发送ACK。
所有新增字段都是主机→MCU通知，DOCX没有定义读取命令、保存结果或重发事务。

## 子 MCU 版本

CANBox CMD03/KEY05 是1字节子MCU ID(01..FF)加版本原始字节，版本最多254字节。
KEY03的版本信息保持独立。帧内可逐个遍历KEY05：za_proto_canbox_sub_mcu_decode
返回借用视图和content_valid，不分配内存、不添加NUL；指针只在原item有效期间可用。

收到合法ID但版本长度0，表示该子MCU脱离主MCU通信，清空该ID的旧版本。
getter返回OK且version_length==0表示明确离线；返回DONE表示未收到，二者不能混同。

需要UI读取最新版本时，在初始化前提供预计数量的缓存槽：

```c
static za_proto_sub_mcu_slot_t sub_mcu_slots[4];
/* 其他RX/TX缓冲区及同步配置沿用项目初始化。 */
config.sub_mcu_slots = sub_mcu_slots;
config.sub_mcu_capacity = sizeof(sub_mcu_slots) / sizeof(sub_mcu_slots[0]);
za_proto_service_init(&service, &config);
```

UI按ID读取独立快照：

```c
za_proto_sub_mcu_snapshot_t version;
if (za_proto_service_get_sub_mcu(&service, 0x01, &version) == ZA_PROTO_OK) {
    ui_set_mcu_version(version.mcu_id, version.version, version.version_length);
}
```

版本不是以NUL结尾的字符串，UI必须使用version_length；age_ms用于项目自己的过期策略。
同一ID以最后收到的值为准，不同ID分别保存。带ID的零长度版本保留为空原始值，
不推断擦除、升级或比较规则。

缓存容量0表示禁用，getter返回ZA_PROTO_ERR_CAPACITY，此时on_frame仍可遍历所有原始报告。
容量不足时保留已有ID、刷新已知ID，新增ID未缓存，stats.sub_mcu_drops可用于诊断；
缓存更新计入sub_mcu_updates。未收到指定ID返回ZA_PROTO_DONE且out不变，ID0返回ARGUMENT。
槽内存由调用者长期持有，初始化时清空；容量按项目资源选择，不固定分配255份版本数据。

## Windows 上位机

[bindings/dotnet](bindings/dotnet/README.md) 提供固定宽度 cdecl ABI，C# 不重写 CRC、帧格式或 TLV。
WinForms、串口和原生库装载由上位机项目负责；本库绑定不依赖 UI。
当前上位机内嵌 x86/x64 原生库，仍以一个 EXE 运行。

## 构建和验证

```sh
cmake -S . -B build -DZA_SANITIZERS=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

Windows：`test-msvc.cmd x64` / `test-msvc.cmd x86`；
.NET：`bindings/dotnet/test-msvc.cmd x64` / `x86`。
可选 CMake 原生绑定：`-DZA_DOTNET_BINDING=ON`。

SCons 项目分别包含根 SConscript（纯 C）和 port/luban_lite/SConscript（选定 UART）。
测试默认只在独立构建时启用。已有验证范围见 [VALIDATION.md](VALIDATION.md)，不代替各芯片实机联调。

## 协议与版本更新

协议修改需同时更新 PROTOCOL.md、受影响实现、测试向量和 CHANGELOG.md。
各项目固定使用同一经过验证的协议库提交，显式更新子模块指针，保证构建可复现。
本库不提供未定义的 ACK、密钥、充放电方向或故障代码映射。
