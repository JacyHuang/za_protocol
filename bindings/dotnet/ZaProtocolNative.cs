using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace ZA.Protocol.Native
{
    public sealed class NativeItem
    {
        public byte Key;
        public byte[] Value;
        public NativeItem(byte key, byte[] value) { Key = key; Value = value; }
    }
    public sealed class NativePacket
    {
        public byte Id, Command, Encryption;
        public byte[] Raw, Payload;
        public List<NativeItem> Items;
    }
    internal static class NativeMethods
    {
        const string Dll = "za_protocol_native.dll";
        static NativeMethods()
        {
            if (za_proto_dotnet_abi() != 2) throw new InvalidOperationException("ZA native ABI mismatch");
        }
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        internal delegate int Decrypt(IntPtr user, IntPtr cipher, uint length, IntPtr plain, uint capacity, out uint written);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        internal delegate void Frame(IntPtr user, IntPtr raw, uint length);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        internal delegate void Error(IntPtr user, int error);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern uint za_proto_dotnet_abi();
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern ushort za_proto_dotnet_crc(byte[] data, uint length);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern IntPtr za_proto_dotnet_result(int error);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern IntPtr za_proto_dotnet_gear_name(byte gear);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern int za_proto_dotnet_append([In, Out] byte[] buffer, uint capacity, ref uint used, byte key, byte[] value, uint length);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern int za_proto_dotnet_encode(byte id, byte command, byte encrypted, byte[] payload, uint length, [Out] byte[] output, uint capacity, out uint written);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern int za_proto_dotnet_decode(byte[] raw, uint length, [Out] byte[] payload, uint capacity, out uint written, Decrypt decrypt, IntPtr user, int stripZeros);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern int za_proto_dotnet_next(byte[] payload, uint length, ref uint offset, out byte key, out uint valueOffset, out uint valueLength);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern uint za_proto_dotnet_stream_size();
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern int za_proto_dotnet_stream_init(NativeMemory context, uint size, IntPtr rx, uint capacity, IntPtr plain, uint plainCapacity, Frame frame, Error error, Decrypt decrypt, IntPtr user);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern int za_proto_dotnet_stream_feed(NativeMemory context, byte[] data, uint length, int stripZeros);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern int za_proto_dotnet_stream_reset(NativeMemory context);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern int za_proto_dotnet_stream_expire(NativeMemory context);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)] internal static extern uint za_proto_dotnet_stream_pending(NativeMemory context);
        internal static void Check(int result)
        {
            if (result != 0) throw new FormatException("ZA protocol: " + Marshal.PtrToStringAnsi(za_proto_dotnet_result(result)));
        }
        internal static byte[] Copy(IntPtr source, uint length)
        {
            var bytes = new byte[checked((int)length)];
            if (length != 0) Marshal.Copy(source, bytes, 0, bytes.Length);
            return bytes;
        }
        internal static int DecryptBytes(Func<byte[], byte[]> decrypt, IntPtr cipher, uint length,
            IntPtr plain, uint capacity, out uint written)
        {
            written = 0;
            if (decrypt == null) return -6;
            byte[] bytes = decrypt(Copy(cipher, length));
            if (bytes == null || bytes.Length > capacity) return -7;
            if (bytes.Length != 0) Marshal.Copy(bytes, 0, plain, bytes.Length);
            written = (uint)bytes.Length;
            return 0;
        }
    }
    internal sealed class NativeMemory : SafeHandle
    {
        internal NativeMemory(int size) : base(IntPtr.Zero, true) { SetHandle(Marshal.AllocHGlobal(size)); }
        public override bool IsInvalid { get { return handle == IntPtr.Zero; } }
        protected override bool ReleaseHandle() { Marshal.FreeHGlobal(handle); return true; }
    }
    public static class NativeCodec
    {
        // CMD01/KEY02. A reserved gear code has no display name.
        public static string GearName(byte gear)
        {
            return Marshal.PtrToStringAnsi(NativeMethods.za_proto_dotnet_gear_name(gear));
        }
        public static uint AbiVersion { get { return NativeMethods.za_proto_dotnet_abi(); } }
        public static ushort Crc(byte[] bytes, int count)
        {
            if (bytes == null || count < 0 || count > bytes.Length) throw new ArgumentOutOfRangeException("count");
            return NativeMethods.za_proto_dotnet_crc(bytes, (uint)count);
        }
        public static byte[] Payload(IEnumerable<NativeItem> items)
        {
            var list = new List<NativeItem>(items);
            int size = 0;
            foreach (var item in list)
            {
                if (item == null || item.Value == null) throw new ArgumentException("Invalid item");
                if (item.Value.Length > 255) throw new FormatException("KEY content exceeds 255 bytes");
                size = checked(size + 2 + item.Value.Length);
                if (size > 65535) throw new FormatException("Payload exceeds 65535 bytes");
            }
            var payload = new byte[Math.Max(1, size)];
            uint used = 0;
            foreach (var item in list) NativeMethods.Check(NativeMethods.za_proto_dotnet_append(payload, (uint)size, ref used, item.Key, item.Value, (uint)item.Value.Length));
            if (size == 0) return new byte[0];
            return payload;
        }
        public static byte[] Encode(byte id, byte command, byte encrypted, byte[] payload)
        {
            if (payload == null) throw new ArgumentNullException("payload");
            if (payload.Length > 65535) throw new FormatException("Payload exceeds 65535 bytes");
            var output = new byte[payload.Length + 9];
            uint written;
            NativeMethods.Check(NativeMethods.za_proto_dotnet_encode(id, command, encrypted, payload, (uint)payload.Length, output, (uint)output.Length, out written));
            if (written != output.Length) throw new InvalidOperationException("Unexpected encoded length");
            return output;
        }
        public static NativePacket Decode(byte[] raw, Func<byte[], byte[]> decrypt, bool stripZeros)
        {
            if (raw == null) throw new ArgumentNullException("raw");
            var payload = new byte[Math.Max(1, raw.Length)];
            Exception cryptoError = null;
            NativeMethods.Decrypt callback = null;
            if (decrypt != null) callback = delegate(IntPtr user, IntPtr cipher, uint length, IntPtr plain, uint capacity, out uint written)
            {
                try { return NativeMethods.DecryptBytes(decrypt, cipher, length, plain, capacity, out written); }
                catch (Exception ex) { cryptoError = ex; written = 0; return -7; }
            };
            uint used;
            int result = NativeMethods.za_proto_dotnet_decode(raw, (uint)raw.Length, payload, (uint)payload.Length, out used, callback, IntPtr.Zero, stripZeros ? 1 : 0);
            GC.KeepAlive(callback);
            if (cryptoError != null) throw new FormatException("AES decode failed", cryptoError);
            NativeMethods.Check(result);
            Array.Resize(ref payload, (int)used);
            var items = new List<NativeItem>();
            uint offset = 0, valueOffset, valueLength;
            byte key;
            while ((result = NativeMethods.za_proto_dotnet_next(payload, used, ref offset, out key, out valueOffset, out valueLength)) == 0)
            {
                var bytes = new byte[valueLength];
                Buffer.BlockCopy(payload, (int)valueOffset, bytes, 0, (int)valueLength);
                items.Add(new NativeItem(key, bytes));
            }
            if (result != 1) NativeMethods.Check(result);
            return new NativePacket { Id = raw[2], Command = raw[3], Encryption = raw[4], Raw = raw, Payload = payload, Items = items };
        }
    }
    /* One serialized owner; callbacks synchronous and borrowed pointers are copied.
     * No user exception is allowed to unwind through a native callback. */
    public sealed class NativeStream : IDisposable
    {
        readonly NativeMemory memory;
        readonly NativeMethods.Frame frame;
        readonly NativeMethods.Error error;
        readonly NativeMethods.Decrypt decrypt;
        Exception callbackError;
        string decryptError;
        bool disposed;
        public Action<byte[]> OnFrame;
        public Action<string> OnError;
        public Func<byte[], byte[]> Decrypt;
        public bool StripZeroPadding;
        public NativeStream()
        {
            const int capacity = 65544;
            int size = checked((int)NativeMethods.za_proto_dotnet_stream_size());
            memory = new NativeMemory(size + capacity * 2);
            frame = delegate(IntPtr user, IntPtr raw, uint length)
            {
                try { if (OnFrame != null) OnFrame(NativeMethods.Copy(raw, length)); }
                catch (Exception ex) { if (callbackError == null) callbackError = ex; }
            };
            error = delegate(IntPtr user, int code)
            {
                try
                {
                    string message = decryptError ?? ("ZA protocol: " + Marshal.PtrToStringAnsi(NativeMethods.za_proto_dotnet_result(code)));
                    decryptError = null;
                    if (OnError != null) OnError(message);
                }
                catch (Exception ex) { if (callbackError == null) callbackError = ex; }
            };
            decrypt = delegate(IntPtr user, IntPtr cipher, uint length, IntPtr plain, uint plainCapacity, out uint written)
            {
                try { return NativeMethods.DecryptBytes(Decrypt, cipher, length, plain, plainCapacity, out written); }
                catch (Exception ex) { written = 0; decryptError = "AES decode failed: " + ex.Message; return -7; }
            };
            try
            {
                IntPtr start = memory.DangerousGetHandle();
                NativeMethods.Check(NativeMethods.za_proto_dotnet_stream_init(memory, (uint)size, IntPtr.Add(start, size), capacity,
                    IntPtr.Add(start, size + capacity), capacity, frame, error, decrypt, IntPtr.Zero));
            }
            catch { memory.Dispose(); throw; }
        }
        void Ready() { if (disposed) throw new ObjectDisposedException("NativeStream"); }
        void Finish(int result)
        {
            GC.KeepAlive(this);
            NativeMethods.Check(result);
            if (callbackError != null) { var ex = callbackError; callbackError = null; throw ex; }
        }
        public int Pending { get { Ready(); return checked((int)NativeMethods.za_proto_dotnet_stream_pending(memory)); } }
        public void Feed(byte[] bytes)
        {
            Ready();
            if (bytes == null) throw new ArgumentNullException("bytes");
            Finish(NativeMethods.za_proto_dotnet_stream_feed(memory, bytes, (uint)bytes.Length, StripZeroPadding ? 1 : 0));
        }
        public void Reset() { Ready(); Finish(NativeMethods.za_proto_dotnet_stream_reset(memory)); }
        public void Expire() { Ready(); Finish(NativeMethods.za_proto_dotnet_stream_expire(memory)); }
        public void Dispose() { if (!disposed) { disposed = true; memory.Dispose(); } }
    }
}
