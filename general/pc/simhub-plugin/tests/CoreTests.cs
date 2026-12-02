// Tests der SimHub-unabhaengigen Teile des Plugins (SLCAN, ISO-TP/UDS, Seed/Key, Firmware-Dateien,
// Telemetrie-Kodierung). Ohne SimHub, mit Mono oder .NET Framework:
//   build.sh                         -> build/CoreTests.exe
//   mono build/CoreTests.exe          Einzeltests
//   mono build/CoreTests.exe frames <json> <out>         Telemetrie-Frames in eine Datei (Gegenprobe C++)
//   mono build/CoreTests.exe flash <port> <datei> <typ>  Flash ueber TCP-SLCAN (tests/e2e_flash.py)
//   mono build/CoreTests.exe read <port> <typ> <did>     DID lesen ueber TCP-SLCAN
using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using Newtonsoft.Json.Linq;
using RaceWheelConfigPlugin;

public static class CoreTests
{
    private static int _ok, _fail;

    private static void Check(bool cond, string what)
    {
        if (cond) _ok++;
        else { _fail++; Console.WriteLine("FEHLER: " + what); }
    }

    private static byte[] Hex(string s) => Enumerable.Range(0, s.Length / 2).Select(i => Convert.ToByte(s.Substring(2 * i, 2), 16)).ToArray();
    private static string ToHex(byte[] b) => BitConverter.ToString(b).Replace("-", "").ToLowerInvariant();

    public static int Main(string[] args)
    {
        if (args.Length > 0 && args[0] == "frames") return Frames(args[1], args[2]);
        if (args.Length > 0 && args[0] == "flash") return FlashTcp(int.Parse(args[1]), args[2], Convert.ToByte(args[3], 16));
        if (args.Length > 0 && args[0] == "read") return ReadTcp(int.Parse(args[1]), Convert.ToByte(args[2], 16), Convert.ToUInt16(args[3], 16));

        TestCmac();
        TestTelemetry();
        TestFirmwareFiles();
        TestBlockLength();
        Console.WriteLine(_ok + " Pruefungen OK, " + _fail + " Fehler");
        return _fail == 0 ? 0 : 1;
    }

    // RFC 4493 Testvektoren
    private static void TestCmac()
    {
        var key = Hex("2b7e151628aed2a6abf7158809cf4f3c");
        Check(ToHex(SecurityKey.Cmac(key, new byte[0])) == "bb1d6929e95937287fa37d129b756746", "CMAC leer");
        Check(ToHex(SecurityKey.Cmac(key, Hex("6bc1bee22e409f96e93d7e117393172a"))) == "070a16b46b4d4144f79bdd9dd04a287c", "CMAC 16");
        Check(ToHex(SecurityKey.Cmac(key, Hex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411"))) == "dfa66747de9ae63030ca32611497c827", "CMAC 40");
    }

    private static void TestTelemetry()
    {
        var j = JObject.Parse(@"{""rpm"":88,""speed"":300,""limiter"":true,""gear"":""4"",""f_black"":1,""f_blue"":0,
            ""f_checkered"":0,""f_green"":1,""f_white"":0,""f_yellow"":1,""absActive"":1,""absLevel"":5,""tcActive"":1,
            ""tcLevel"":4,""bbalLevel"":56,""tireFLpres"":1.6,""tireFRpres"":1.61,""tireRLpres"":1.59,""tireRRpres"":-1.0,
            ""brakeFLtmp"":350.7,""brakeFRtmp"":351,""brakeRLtmp"":200,""brakeRRtmp"":201,""fuelRemainingLaps"":12.34,
            ""fuelLiters"":50,""position"":3,""lap"":12,""timeDelta"":-0.5,""engineMap"":7,""brakePres"":12,""throtPres"":99,
            ""timeLastLap"":90.0,""timeFastestLap"":89.0,""rpmAbs"":8000.0,""airTemp"":-1.0,""roadTemp"":30.0,
            ""isInPitLane"":true,""pitSpeedLimit"":null}");
        var f = RaceWheelCan.EncodeTelemetry(j);
        Check(f.Count == 8 && f[0].Id == 0x201 && f[7].Id == 0x208, "8 Frames 0x201..0x208");
        Check(ToHex(f[0].Data) == "000405030307" + "29" + "58", "0x201 " + ToHex(f[0].Data));
        Check(ToHex(f[1].Data) == "012c1f4038030c34", "0x202 " + ToHex(f[1].Data));
        Check(ToHex(f[2].Data) == "00a000a1009fff9c", "0x203 " + ToHex(f[2].Data));
        Check(ToHex(f[3].Data) == "015e015f00c800c9", "0x204 " + ToHex(f[3].Data));
        Check(f[4].Data[4] == 99 && f[4].Data[5] == 12 && f[4].Data[6] == 0, "0x205");
        Check(ToHex(f[5].Data) == "007b01f4fff6012c", "0x206 " + ToHex(f[5].Data));
        Check(ToHex(f[6].Data) == "fffffe0c00000000", "0x207 " + ToHex(f[6].Data));
        Check(ToHex(f[7].Data) == "00015f9000015ba8", "0x208 " + ToHex(f[7].Data));

        // fehlende/kaputte Werte -> 0 (wie ArduinoJson)
        var e = RaceWheelCan.EncodeTelemetry(JObject.Parse(@"{""speed"":""abc"",""gear"":null,""timeLastLap"":-5}"));
        Check(e.All(x => x.Data.Length == 8) && e[1].Data.All(b => b == 0) && e[7].Data.All(b => b == 0), "leeres JSON");

        var led = RaceWheelCan.EncodeLedConfig(new[] { new LedSlotColor { SlotId = 3, R = 255, G = 1, B = 2 } });
        Check(led.Count == 1 && led[0].Id == 0x210 && ToHex(led[0].Data) == "03ff010200000000", "LED-Frame");

        Check(RaceWheelCan.DecodeButtons(Hex("0004000000100080")) == ((1UL << 10) | (1UL << 44) | (1UL << 63)), "Tastenmaske");
        var hb = NodeStatus.FromHeartbeat(new CanFrame(0x1144F601, Hex("0012060102000004")));
        Check(hb != null && hb.Type == 6 && hb.InBootloader && hb.Version == "2.0.0", "Heartbeat");
    }

    private static void TestFirmwareFiles()
    {
        string dir = Path.Combine(Path.GetTempPath(), "rw_fw_test");
        Directory.CreateDirectory(dir);
        // Intel-HEX: 0x08008000 4 Byte, Luecke, 0x08008008 2 Byte
        string hex = Path.Combine(dir, "app.hex");
        File.WriteAllLines(hex, new[] { ":020000040800F2", ":0480000011223344D2", ":02800800AABB11", ":00000001FF" });
        var h = FirmwareFile.Load(hex);
        Check(h.IsValid && h.TargetType == 5 && h.StartAddress == 0x08008000 && h.Size == 10, "HEX: " + h.Describe());
        Check(h.IsValid && ToHex(h.Data) == "11223344ffffffffaabb", "HEX Daten");
        // S-Record S3 mit gleichem Inhalt
        string srec = Path.Combine(dir, "app.srec");
        File.WriteAllLines(srec, new[] { "S00600004844521B", "S3090800800011223344C4", "S30708008008AABB03", "S7050800800072" });
        var s = FirmwareFile.Load(srec);
        Check(s.IsValid && ToHex(s.Data) == "11223344ffffffffaabb", "SREC: " + s.Describe());
        // falscher Start
        File.WriteAllLines(hex, new[] { ":020000040800F2", ":040000001122334452", ":00000001FF" });
        Check(!FirmwareFile.Load(hex).IsValid, "HEX ab 0x08000000 abgelehnt");
        // ESP-Image mit Kennung
        string bin = Path.Combine(dir, "firmware.bin");
        var img = new byte[4096];
        img[0] = 0xE9;
        var tag = Encoding.ASCII.GetBytes(FirmwareFile.EspProjectMarker + "....#Wheel_ESP-Version/2.0.0/BasicGT3#");
        Array.Copy(tag, 0, img, 100, tag.Length);
        File.WriteAllBytes(bin, img);
        var b = FirmwareFile.Load(bin);
        Check(b.IsValid && b.TargetType == 6 && b.Version == "2.0.0" && b.WheelName == "BasicGT3" && b.StartAddress == 0, "BIN: " + b.Describe());
        img[100] = (byte)'X';
        File.WriteAllBytes(bin, img);
        Check(!FirmwareFile.Load(bin).IsValid, "BIN ohne Kennung abgelehnt");
        Check(new FirmwareFile().GetType() != null, "");
    }

    private static void TestBlockLength()
    {
        Check(UdsFlasher.ParseMaxBlockLength(Hex("742004 02".Replace(" ", ""))) == 1024, "LFID 2 -> 1024");
        Check(UdsFlasher.ParseMaxBlockLength(Hex("7400F0")) == 240, "Legacy F0");
    }

    // ------------------------------------------------------------------ Kommandos
    private static int Frames(string jsonPath, string outPath)
    {
        var f = RaceWheelCan.EncodeTelemetry(JObject.Parse(File.ReadAllText(jsonPath)));
        File.WriteAllLines(outPath, f.Select(x => x.Id.ToString("X3") + " " + ToHex(x.Data)));
        return 0;
    }

    private static int FlashTcp(int port, string file, byte type)
    {
        var fw = FirmwareFile.Load(file);
        if (!fw.IsValid)
        {
            Console.WriteLine("Datei: " + fw.Error);
            return 2;
        }
        using (var link = SlcanLink.OpenTcp("127.0.0.1", port))
        {
            Thread.Sleep(200);
            var flasher = new UdsFlasher(link, SecurityKey.DevelopmentSecret, Console.WriteLine,
                (done, total, text) => { if (done == total || done % 20480 < 1024) Console.WriteLine("  " + done + "/" + total + " " + text); });
            try
            {
                flasher.Flash(fw, CancellationToken.None, type);
            }
            catch (Exception ex)
            {
                Console.WriteLine("FEHLER: " + ex.Message);
                return 1;
            }
        }
        return 0;
    }

    private static int ReadTcp(int port, byte type, ushort did)
    {
        using (var link = SlcanLink.OpenTcp("127.0.0.1", port))
        using (var uds = UdsClient.ForDevice(link, type))
        {
            Thread.Sleep(200);
            try
            {
                Console.WriteLine(ToHex(uds.ReadDid(did)));
                return 0;
            }
            catch (Exception ex)
            {
                Console.WriteLine("FEHLER: " + ex.Message);
                return 1;
            }
        }
    }
}
