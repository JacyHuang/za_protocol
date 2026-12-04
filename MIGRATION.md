# 接口命名与旧项目迁移

## 命名规则

公共 C 类型和函数统一为 za_proto_*，常量统一为 ZA_PROTO_*。
文件名与模块对应：za_proto_codec.h、za_proto_service.h、za_proto_port.h。
帧、TLV、解析器和数据类型各有子前缀；服务和串口不使用无模块归属的 za_feed/za_port_* 名字。

| 原独立库接口 | 当前接口 |
| --- | --- |
| za_protocol.h | za_proto_codec.h |
| za_service.h | za_proto_service.h |
| za_port.h | za_proto_port.h |
| za_protocol_crc16 | za_proto_crc16 |
| za_frame_encode/decode | za_proto_frame_encode/decode |
| za_parser_init/feed/expire | za_proto_parser_init/feed/expire |
| za_service_init | za_proto_service_init |
| za_feed / za_tick | za_proto_service_feed / za_proto_service_tick |
| za_get_vehicle | za_proto_service_get_vehicle |
| za_poll_event | za_proto_service_poll_event |
| za_send_items | za_proto_service_send_items |
| za_field_ok / za_field_fresh | za_proto_vehicle_field_ok / za_proto_vehicle_field_fresh |
| za_port_init/read/write/deinit | za_proto_port_init/read/write/deinit |
| za_vehicle_snapshot_t / za_event_t | za_proto_vehicle_snapshot_t / za_proto_event_t |
| ZA_OK / ZA_ERR_* / ZA_V_* | ZA_PROTO_OK / ZA_PROTO_ERR_* / ZA_PROTO_V_* |
| za_net_* C ABI | za_proto_dotnet_* C ABI（ABI 2） |

此整理不修改线上字节、CRC 算法、字段长度、状态合并或事件去重规则。
库内不提供旧名称宏，避免污染 za_common 的命名空间。
现有上位机 portable/ 目录的兼容转发由上位机项目维护，不属于公共库接口。

## 与 za_common 共存

审核对象为用户提供的 za_common 现有源码。它的 za_protocol.h/za_protocol.c 是旧协议：
包头后直接是 CMD/ENC/LEN，没有当前 ID 字节，KEY 长度占两字节。
旧 CMD03、车灯位定义和升级 KEY 也不能直接按当前文档解释。

- 保留旧 za_common 的 za_protocol_* 和 za_crc16，继续服务原有调用者。
- 新协议代码明确包含 za_proto_codec.h/za_proto_service.h，调用 za_proto_*。
- 不把旧数据包交给新解析器，不将旧协议函数直接宏映射为新协议函数。
- 旧 GPIO za_button_* 与本库接收到的 button/action/sequence 是不同职责。
- za_common 的 ZA_OK 等宏不会与 ZA_PROTO_OK 枚举冲突。
- 项目可以绑定自己的 za_os_* 回调，但协议库不依赖或复制 za_common。

## C# 绑定

原生 DLL 和 ZaProtocolNative.cs 必须一起更新。导出入口归入 za_proto_dotnet_*，
ABI 检查更新为 2；不可混用旧 DLL。帧结构和托管侧 Frame/UI 数据不变。

## 本次已同步的调用者

Luban-Lite lihang_meter 的兼容层、RX 运行层、升级发送和测试已切换新接口，
其 za_dashboard_* UI 入口保持不变。Windows 上位机通过新版 .NET 绑定调用同一核心。

## 0.3.0：充电和传感器

车辆视图新增 charging.state/voltage_mv/current_ma，lengths 和服务 age_ms 数组扩展为34项。
这改变了 C 结构体布局，所有 C 调用者与库一起重新编译，不能混用旧头文件和新静态库。
车辆 KEY22 长度有效不代表每项测量有数据，电压/电流分别检查 ZA_PROTO_CHARGE_NO_DATA。

新增 za_proto_sensor_decode、za_proto_sensor_t、za_proto_sensor_snapshot_t 和
za_proto_service_get_sensor。传感器快照独立于车辆快照；valid bit0 表示光照长度为4，
light_age_ms 可用于项目超时判断。光照的 FFFFFFFF 不使用充电信息的无数据规则。

已有帧、串口、事件接口保持原行为；固定宽度 .NET C ABI 仍为2，WinForms版本更新到V1.12。

## 0.4.0：主控通知与白天黑夜

车辆视图新增day_night，lengths和服务age_ms扩展为35项；所有C调用者须随库重新编译。
新增za_proto_master_t、za_proto_master_snapshot_t、za_proto_master_decode和
za_proto_service_get_master。主控快照present/valid/updated/changed的bit0/1/2对应KEY01/02/03。

CMD05心跳计数按最新DOCX修正为4字节；不接受旧2字节作为有效业务长度。
启动通知使用on_frame处理，依据updated与valid触发项目上报，重复启动通知不按changed去重。
心跳定时、uint32计数递增/回绕、设置0关闭和主动上报由项目负责，port仍只处理UART。
.NET固定宽度ABI仍为2，WinForms更新到V1.13。上位机周期心跳模拟默认关闭，
启动完成后的自动CANBox报告默认开启，厂商/车型必含，版本号/升级文件名采用勾选配置。

## 0.5.0：子 MCU 版本

CANBox新增ZA_PROTO_C_SUB_MCU_VERSION(KEY05)。基础za_proto_canbox_t仍保存原有四类元数据；
子MCU通过za_proto_canbox_sub_mcu_decode逐项解析，避免多个ID被一个版本字段覆盖。
该借用视图携带raw、content_valid、mcu_id、version_length和version指针。

需要状态缓存的项目在config.sub_mcu_slots/sub_mcu_capacity中提供长期存储，
调用za_proto_service_get_sub_mcu按ID读取快照。默认不开缓存，不引入堆分配。
配置及统计结构体新增字段，所有C调用者与库一起重新编译；.NET固定宽度ABI仍为2。
配置应先用{0}或memset整体清零；旧项目逐字段赋值时，也要把新增槽指针和容量置0或正确配置。
WinForms V1.14在05行支持01,V1.0;02,V2.0输入，分号仅为工具输入分隔符，
线上是多个独立KEY05。原始版本含分号或非ASCII字节时用hex:。
