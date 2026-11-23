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
