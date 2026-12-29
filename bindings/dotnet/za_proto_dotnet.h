#ifndef ZA_PROTO_DOTNET_H
#define ZA_PROTO_DOTNET_H
#include <stdint.h>
#ifdef _WIN32
#define ZA_PROTO_DOTNET_API __declspec(dllexport)
#define ZA_PROTO_DOTNET_CALL __cdecl
#else
#define ZA_PROTO_DOTNET_API
#define ZA_PROTO_DOTNET_CALL
#endif
#ifdef __cplusplus
extern "C" {
#endif
/* Fixed-width C ABI. No public C structure layout crosses the managed boundary. */
typedef int (ZA_PROTO_DOTNET_CALL *za_proto_dotnet_decrypt_fn)(void *, const uint8_t *, uint32_t,
    uint8_t *, uint32_t, uint32_t *);
typedef void (ZA_PROTO_DOTNET_CALL *za_proto_dotnet_frame_fn)(void *, const uint8_t *, uint32_t);
typedef void (ZA_PROTO_DOTNET_CALL *za_proto_dotnet_error_fn)(void *, int);
ZA_PROTO_DOTNET_API uint32_t ZA_PROTO_DOTNET_CALL za_proto_dotnet_abi(void);
ZA_PROTO_DOTNET_API uint16_t ZA_PROTO_DOTNET_CALL za_proto_dotnet_crc(const uint8_t *, uint32_t);
ZA_PROTO_DOTNET_API const char *ZA_PROTO_DOTNET_CALL za_proto_dotnet_result(int);
ZA_PROTO_DOTNET_API const char *ZA_PROTO_DOTNET_CALL za_proto_dotnet_gear_name(uint8_t gear);
ZA_PROTO_DOTNET_API int ZA_PROTO_DOTNET_CALL za_proto_dotnet_append(uint8_t *, uint32_t, uint32_t *, uint8_t, const uint8_t *, uint32_t);
ZA_PROTO_DOTNET_API int ZA_PROTO_DOTNET_CALL za_proto_dotnet_encode(uint8_t, uint8_t, uint8_t, const uint8_t *, uint32_t, uint8_t *, uint32_t, uint32_t *);
ZA_PROTO_DOTNET_API int ZA_PROTO_DOTNET_CALL za_proto_dotnet_decode(const uint8_t *, uint32_t, uint8_t *, uint32_t, uint32_t *, za_proto_dotnet_decrypt_fn, void *, int);
ZA_PROTO_DOTNET_API int ZA_PROTO_DOTNET_CALL za_proto_dotnet_next(const uint8_t *, uint32_t, uint32_t *, uint8_t *, uint32_t *, uint32_t *);
ZA_PROTO_DOTNET_API uint32_t ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_size(void);
ZA_PROTO_DOTNET_API int ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_init(void *, uint32_t, uint8_t *, uint32_t,
    uint8_t *, uint32_t, za_proto_dotnet_frame_fn, za_proto_dotnet_error_fn, za_proto_dotnet_decrypt_fn, void *);
ZA_PROTO_DOTNET_API int ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_feed(void *, const uint8_t *, uint32_t, int);
ZA_PROTO_DOTNET_API int ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_reset(void *);
ZA_PROTO_DOTNET_API int ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_expire(void *);
ZA_PROTO_DOTNET_API uint32_t ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_pending(void *);
#ifdef __cplusplus
}
#endif
#endif
