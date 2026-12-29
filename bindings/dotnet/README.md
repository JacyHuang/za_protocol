# .NET binding

The same C codec is used through a fixed-width cdecl ABI. No C structure layout
or size_t crosses the managed boundary. ZaProtocolNative.cs needs no UI framework
and does not implement framing/CRC/TLV rules.

On Windows, run build-msvc.cmd x64 or x86 here. Default output is the component's
build/dotnet-ARCH/za_protocol_native.dll. The caller may pass its build directory
as the second argument for normal downstream integration. The DLL uses /MT.

test-msvc.cmd x64 and x86 build and run real .NET processes of each bitness.
The independent native DLL can also be built with CMake:
ZA_DOTNET_BINDING=ON. The C# binding here is validated on Windows/.NET Framework.
Other .NET runtimes/operating systems need their native library resolver/loader
adaptation and tests; this is separate from the portable protocol core.

Load the matching native library before calling NativeCodec or NativeStream.
The WinForms project embeds both architectures and owns extraction/loading in
its src/NativeRuntime.cs, outside the protocol component.

NativeCodec builds TLVs, encodes/decodes full frames and iterates items via C.
NativeCodec.GearName(code) reads the CMD01/KEY02 label from the C codec and
returns null for undefined codes. Use the matching rebuilt native DLL.
NativeStream uses za_proto_parser_t for segmentation, concatenation, noise/CRC/TLV
rejection and explicit residual-frame expiry. One serialized owner per stream;
dispose only after its users stop. The native memory is owned by SafeHandle.
Callbacks copy borrowed bytes, retain delegates and defer managed user exceptions
until native processing has unwound.

AES is injected as a managed decrypt function, never a built-in key/padding.
Explicit Zeros padding uses the C iterator to strip only an all-zero suffix at a
TLV boundary, retaining zeros inside a declared value. This matches the desktop's
previous explicit Zeros policy; it remains ambiguous with terminal zero KEYs and
is not a universal protocol rule. Encryption remains an application crypto hook.
Native stream crypto failures are reported through OnError; they do not unwind
through C or leave the stream busy.

The desktop displays raw frames, including repeated button reports for diagnosis.
Instrument state accumulation and event deduplication remain the portable
za_proto_service_* API. The desktop has no instrument state view, so it uses the codec
and stream API directly rather than adding an unused second state model.
