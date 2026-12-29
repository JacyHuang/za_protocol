using System;
using System.Linq;
using ZA.Protocol.Native;
internal static class NativeSmoke
{
    static void Check(bool value) { if (!value) throw new Exception("Native binding contract failed"); }
    static int Main()
    {
        try
        {
            Check(NativeCodec.AbiVersion == 2);
            Check(NativeCodec.GearName(4) == "D1" && NativeCodec.GearName(0x24) == "L");
            Check(NativeCodec.GearName(0x2e) == "L10" && NativeCodec.GearName(0x2f) == null);
            Check(NativeCodec.Crc(System.Text.Encoding.ASCII.GetBytes("123456789"),9) == 0x4b37);
            byte[] raw = NativeCodec.Encode(0x12,1,0,NativeCodec.Payload(new[] {new NativeItem(1,new byte[] {0x34,0x12})}));
            Check(BitConverter.ToString(raw) == "5A-4F-12-01-00-04-00-01-02-34-12-36-C0");
            Check(NativeCodec.Decode(raw,null,false).Items.Single().Value.SequenceEqual(new byte[] {0x34,0x12}));
            using (var stream = new NativeStream())
            {
                int frames = 0;
                stream.OnFrame = bytes => { Check(bytes.SequenceEqual(raw)); ++frames; };
                stream.Feed(raw.Take(7).ToArray());
                GC.Collect(); GC.WaitForPendingFinalizers();
                Check(stream.Pending == 7);
                stream.Feed(raw.Skip(7).ToArray());
                Check(frames == 1 && stream.Pending == 0);
            }
            Console.WriteLine("PASS .NET/native ABI, CRC, codec, split stream and GC: " + (IntPtr.Size * 8) + "-bit process");
            return 0;
        }
        catch (Exception ex) { Console.Error.WriteLine(ex); return 1; }
    }
}
