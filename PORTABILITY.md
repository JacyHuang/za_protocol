# 可移植性和接入约定

协议核心与状态/事件服务面向支持标准 C99 定宽整数的芯片平台，不绑定 Linux、RTOS 或特定芯片。
最低要求为 8 位字节、stdint.h/stddef.h，以及 memcpy/memmove/memset/memcmp。
8/16 位 MCU 也需要编译器提供 uint32_t/uint64_t；资源、栈和性能应按目标芯片验证，
不能把“源码不依赖平台”理解为每种编译器和芯片均已实测。

## 固定边界

- include/、src/codec/、src/service/：只包含标准 C 头文件，无 HAL、RT-Thread、LVGL、
  Linux API、堆分配、任务创建和硬件寄存器访问。
- 固定宽度整数描述协议数值；按字节显式处理小端，不把线上字节强转为结构体或未对齐整数。
  普通 C 结构体只在同一编译环境内部使用，不能直接写到线上或跨语言共享其内存布局。
- RX/TX 和事件存储由调用者提供。1024 字节是当前产品资源配置，不是协议上限。
  小内存芯片按业务选容量，超容量必须报错；不偷偷截断或限制为 128 字节。
- include/za_proto_port.h 定义纯 C 串口接口；port/ 只负责初始化/关闭、收发和接收通知。
  `port/luban_lite` 和 `port/melis` 各自调用对应 SDK 串口接口，不创建线程、锁或定时器，
  不读取系统时钟，不调用解析器。Melis SDK 自行注册 Kconfig 入口，项目负责选择串口。
- 接收任务/主循环、状态锁、TX 锁、毫秒时钟和周期调用由项目运行层负责，
  通过现有 service 回调接入；不建立通用 RTOS 服务层。
- bindings/dotnet/：固定宽度 C ABI 和 C# 绑定，只负责数据转换、回调寿命和异常边界。
  不在 C# 中重写 CRC、帧格式或 TLV 解析。
- `src/application/` 是可选应用协议层。CMD05 心跳和编码由调用方提供时钟与发送服务。
  CMD02 发送状态机通过回调读取文件、发送 TLV 和管理包位图，文件大小和位图容量由调用方配置。
  CMake 可用 `ZA_PROTOCOL_APPS=ON` 启用 `za_protocol_apps`。
- UI 布局、单位展示、模拟、里程显示清零、文件选择、Flash 擦写和重启属于项目业务。
  项目将协议快照转换成 UI 的状态和有效位，串口配置留在项目运行层。

## 新平台只需接这些接口

1. 用自己的缓冲区调用 za_proto_service_init。
2. 在一个主循环或接收任务中按顺序调用 za_proto_service_feed(bytes, length, now_ms)；
   即使没有收到字节，也应周期调用 za_proto_service_tick(now_ms)。
3. 发送接入 write；多任务访问时接入状态锁和独立 TX 锁。
   write 同步返回实际完成复制/发送的字节数，返回前不得继续借用调用者缓冲区；
   异步 DMA 要由 port 等待完成或复制到自己拥有的 TX 缓冲区。
4. now_ms 是单调的 uint32 毫秒计时，不是 RTC 时间；正常回绕使用无符号差值处理。
5. 裸机单执行流可省锁。中断/DMA 完成只入环形缓冲区或唤醒；
   不允许中断和主循环并发调用同一实例的 feed/tick。
6. UI 调用 za_proto_service_get_vehicle 获取自有快照；事件选择 za_proto_service_poll_event 或 on_event。
   回调不持状态锁，但运行在 feed 所在线程，必须短小，不重入 feed/tick，
   不直接操作另一个线程拥有的 UI。异步交付必须复制事件/数据。

串口 port 的通知可能运行在中断或初始化期间，只能记录状态或唤醒接收任务。
通知传入的是就绪提示，调用方反复非阻塞读取直到无数据。同一句柄的收发和生命周期由项目串行化，
解析与回调在串口锁外运行。
Luban 内部使用 SDK 的 rt_device 串口接口；公共接口不暴露 RTOS 对象。
当前 ISR 注册表按单核 Luban BSP 实现，SMP 等平台需验证自己的 IRQ 同步方式。
lihang_meter 的线程、信号量、锁和时钟均位于项目 za_dashboard_rtt.c；
UART3、115200/8N1、FIFO2048、优先级12、栈4096和100ms残帧超时保持原行为。

## 协议更新和仓库同步

该目录作为独立协议仓库。Windows 工程挂载在 shared/za_protocol，
D21 工程挂载在 components/za_protocol。核心、服务、port、绑定、示例和测试一起管理。
已指定远端 https://github.com/JacyHuang/za_protocol.git，两个工作目录使用相同源码。
Luban-Lite 通过 components/za_protocol 子模块记录提交；Windows 上位机的 shared/za_protocol
为同一远端的独立 checkout，待上位机主目录纳入 Git 后再登记为子模块。构建目录不提交。

子模块固定提交以保证复现。上游协议更新后，各项目显式更新到同一经过验证的提交，
并提交各自的子模块指针；不会仅因远端有新提交而自动改变正在使用的固件。
新增字段或界面呈现仍需要项目 UI 的相应展示代码；共用解析器不自动生成新控件。

协议定义仍以 protocol/SOURCE.md 指定的 DOCX 为准；密钥、填充、未定义单位和保留值
不能从某个演示平台的行为推断为通用协议。

## 2026-11-23 的实际验证

- 独立 GCC/ASan/UBSan：4/4 CTests，含状态事件、C++ 接口及 Luban 串口薄适配。
- 无操作系统 RISC-V RV32IMAC/ILP32 和 RV64IMAC/LP64：严格 C99 编译检查通过；
  仅编译检查，未在这些裸机配置运行。
- MSVC x86/x64：15 组编解码、状态事件服务、C++ 和裸机示例编译/测试通过。
- 项目层实际接收生命周期单独回归：初始化失败回收、锁外回调、按键同帧动作、超时、并发 TX。
- .NET x86/x64 实际进程：原生 ABI、固定帧、流式分包和 GC 回调寿命测试通过。
- Windows 上位机：公共 C 核心已替换旧 C# 帧算法；75 项自测和既有 UI 流程通过。

这些结果不代表所有 MCU、Keil/IAR、大端芯片或其他 OS 已实测。
新芯片需要验证自己的 port、编译器和实际串口/DMA时序。
