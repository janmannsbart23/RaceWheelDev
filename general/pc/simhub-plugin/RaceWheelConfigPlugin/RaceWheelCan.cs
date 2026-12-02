using System;
using System.Collections.Generic;
using System.Globalization;
using Newtonsoft.Json.Linq;

namespace RaceWheelConfigPlugin
{
    // Ein CAN-Frame (Classic CAN, max. 8 Byte). Extended = ID > 0x7FF (wie die Firmware).
    public struct CanFrame
    {
        public uint Id;
        public byte[] Data;

        public CanFrame(uint id, byte[] data)
        {
            Id = id;
            Data = data ?? new byte[0];
        }

        public bool IsExtended => Id > 0x7FF;
        public int Length => Data?.Length ?? 0;

        public override string ToString()
        {
            return (IsExtended ? Id.ToString("X8") : Id.ToString("X3")) + " " + BitConverter.ToString(Data ?? new byte[0]).Replace("-", " ");
        }
    }

    // CAN-Schema der Lenkraeder - Gegenstueck zu general/common/include/RaceWheelCan.h.
    // Bei Aenderungen beide Dateien anpassen.
    public static class RaceWheelCan
    {
        public const int SchemaVersion = 1;

        public const uint AnalogIn = 0x199;
        public const uint EncoderStatus = 0x200;
        public const uint Status = 0x201;
        public const uint Telemetry1 = 0x202;
        public const uint Telemetry2 = 0x203;
        public const uint Telemetry3 = 0x204;
        public const uint Telemetry4 = 0x205;
        public const uint Telemetry5 = 0x206;
        public const uint Telemetry6 = 0x207;
        public const uint Telemetry7 = 0x208;
        public const uint Telemetry8 = 0x209;
        public const uint LedConfig = 0x210;
        public const uint HidButtons = 0x220;
        public const uint HidState = 0x221;
        public const uint DongleStatus = 0x222;
        public const uint DongleInfo = 0x223;
        public const uint DongleCommand = 0x224;
        public const uint DongleDiag = 0x225;   // Dongle -> PC/Lenkrad, 1 s: Zustand (RaceWheelCan.h)

        public const byte DongleFlagLink = 0x01;
        public const byte DongleFlagPeer = 0x02;
        public const byte DongleFlagHid = 0x04;
        public const byte DongleCmdForgetPeer = 0x01;

        public const byte DeviceTypeStm = 0x05;
        public const byte DeviceTypeEsp = 0x06;
        public const byte DeviceTypeDongle = 0x07;
        public const ushort DidWheelVariant = 0x0100;

        public static uint UdsRequestId(byte type, byte nr = 1) => 0x11440000u | ((uint)type << 8) | nr;
        public static uint UdsResponseId(byte type, byte nr = 1) => UdsRequestId(type, nr) + 0x40u;
        public static uint HeartbeatId(byte type, byte nr = 1) => 0x1144F000u | ((uint)type << 8) | nr;
        public static uint SilentBroadcastId(byte type) => 0x114400FFu | ((uint)type << 8);

        public static string VariantName(int variant)
        {
            switch (variant)
            {
                case 1: return "BasicGT3";
                case 2: return "AdvancedGT3";
                case 3: return "AdvancedDisplay";
                default: return "unbekannt";
            }
        }

        public static string DeviceName(byte type)
        {
            switch (type)
            {
                case DeviceTypeStm: return "Lenkrad-STM32";
                case DeviceTypeEsp: return "Lenkrad-ESP";
                case DeviceTypeDongle: return "Dongle";
                default: return "Typ 0x" + type.ToString("X2");
            }
        }

        // ------------------------------------------------------------------ Telemetrie
        // Das JSON des Telemetrie-Skripts (gleiche Felder wie bisher) -> Frames 0x201..0x208.
        // Gleiche Umrechnung wie die alte Wheel_ESP-Firmware (TASK_CANTx), damit der STM32 nichts
        // merkt. 0x201 Byte 0, 0x205 Byte 6 und 0x209 fuellt der Lenkrad-ESP selbst.
        public static List<CanFrame> EncodeTelemetry(JObject t)
        {
            var frames = new List<CanFrame>(8);

            var st = new byte[8];
            st[1] = B(I(t, "tcLevel"));
            st[2] = B(I(t, "absLevel"));
            st[3] = (byte)((I(t, "tcActive") & 1) | ((I(t, "absActive") & 1) << 1));
            st[4] = (byte)((Bool(t, "limiter") ? 1 : 0) | (Bool(t, "isInPitLane") ? 2 : 0));
            st[5] = B(I(t, "engineMap"));
            st[6] = (byte)((I(t, "f_black") & 1) | ((I(t, "f_blue") & 1) << 1) | ((I(t, "f_checkered") & 1) << 2)
                | ((I(t, "f_green") & 1) << 3) | ((I(t, "f_white") & 1) << 4) | ((I(t, "f_yellow") & 1) << 5));
            st[7] = B(I(t, "rpm"));
            frames.Add(new CanFrame(Status, st));

            var t1 = new byte[8];
            Put16(t1, 0, I(t, "speed"));
            Put16(t1, 2, (int)F(t, "rpmAbs"));
            t1[4] = B(I(t, "bbalLevel"));
            t1[5] = B(I(t, "position"));
            t1[6] = B(I(t, "lap"));
            t1[7] = GearChar(t);
            frames.Add(new CanFrame(Telemetry1, t1));

            var t2 = new byte[8];
            Put16(t2, 0, (int)(F(t, "tireFLpres") * 100f));
            Put16(t2, 2, (int)(F(t, "tireFRpres") * 100f));
            Put16(t2, 4, (int)(F(t, "tireRLpres") * 100f));
            Put16(t2, 6, (int)(F(t, "tireRRpres") * 100f));
            frames.Add(new CanFrame(Telemetry2, t2));

            var t3 = new byte[8];
            Put16(t3, 0, (int)F(t, "brakeFLtmp"));
            Put16(t3, 2, (int)F(t, "brakeFRtmp"));
            Put16(t3, 4, (int)F(t, "brakeRLtmp"));
            Put16(t3, 6, (int)F(t, "brakeRRtmp"));
            frames.Add(new CanFrame(Telemetry3, t3));

            var t4 = new byte[8];
            t4[4] = B(I(t, "throtPres"));
            t4[5] = B(I(t, "brakePres"));
            frames.Add(new CanFrame(Telemetry4, t4));

            var t5 = new byte[8];
            Put16(t5, 0, (int)(F(t, "fuelRemainingLaps") * 10f));
            Put16(t5, 2, (int)(F(t, "fuelLiters") * 10f));
            Put16(t5, 4, (int)(F(t, "airTemp") * 10f));
            Put16(t5, 6, (int)(F(t, "roadTemp") * 10f));
            frames.Add(new CanFrame(Telemetry5, t5));

            var t6 = new byte[8];
            Put32(t6, 0, unchecked((uint)(int)(F(t, "timeDelta") * 1000f)));
            frames.Add(new CanFrame(Telemetry6, t6));

            var t7 = new byte[8];
            Put32(t7, 0, Ms(F(t, "timeLastLap")));
            Put32(t7, 4, Ms(F(t, "timeFastestLap")));
            frames.Add(new CanFrame(Telemetry7, t7));

            return frames;
        }

        public static List<CanFrame> EncodeLedConfig(IEnumerable<LedSlotColor> slots)
        {
            var frames = new List<CanFrame>();
            foreach (var s in slots)
            {
                frames.Add(new CanFrame(LedConfig, new byte[] { (byte)s.SlotId, s.R, s.G, s.B, 0, 0, 0, 0 }));
            }
            return frames;
        }

        // ------------------------------------------------------------------ Hilfen
        private static uint Ms(float seconds)
        {
            float ms = seconds * 1000f;
            if (double.IsNaN(ms) || ms <= 0) return 0;
            if (ms >= uint.MaxValue) return uint.MaxValue;
            return (uint)ms;
        }

        private static byte B(int v) => unchecked((byte)v);

        private static void Put16(byte[] d, int i, int v)
        {
            d[i] = (byte)((v >> 8) & 0xFF);
            d[i + 1] = (byte)(v & 0xFF);
        }

        private static void Put32(byte[] d, int i, uint v)
        {
            d[i] = (byte)(v >> 24);
            d[i + 1] = (byte)(v >> 16);
            d[i + 2] = (byte)(v >> 8);
            d[i + 3] = (byte)v;
        }

        private static byte GearChar(JObject t)
        {
            var tok = t["gear"];
            string s = tok == null || tok.Type == JTokenType.Null ? "" : tok.ToString();
            return s.Length > 0 && s[0] < 0x80 ? (byte)s[0] : (byte)0;
        }

        // Wie ArduinoJson auf dem alten Dongle: fehlende/ungueltige Werte = 0
        private static double D(JObject t, string name)
        {
            var tok = t[name];
            if (tok == null) return 0;
            try
            {
                switch (tok.Type)
                {
                    case JTokenType.Integer:
                    case JTokenType.Float:
                        double v = tok.Value<double>();
                        return double.IsNaN(v) || double.IsInfinity(v) ? 0 : v;
                    case JTokenType.Boolean:
                        return tok.Value<bool>() ? 1 : 0;
                    case JTokenType.String:
                        double p;
                        return double.TryParse(tok.Value<string>(), NumberStyles.Float, CultureInfo.InvariantCulture, out p) ? p : 0;
                    default:
                        return 0;
                }
            }
            catch
            {
                return 0;
            }
        }

        // Wie die alte Firmware (telemetryData_t mit float-Feldern): erst nach float, dann rechnen
        private static float F(JObject t, string name) => (float)D(t, name);

        private static int I(JObject t, string name)
        {
            double v = D(t, name);
            if (v >= int.MaxValue) return int.MaxValue;
            if (v <= int.MinValue) return int.MinValue;
            return (int)v;
        }

        private static bool Bool(JObject t, string name) => D(t, name) != 0;

        // ------------------------------------------------------------------ Lenkrad -> PC
        public static ulong DecodeButtons(byte[] d)
        {
            ulong v = 0;
            for (int i = 0; i < 8 && i < d.Length; i++)
            {
                v |= (ulong)d[i] << (8 * i);
            }
            return v;
        }
    }

    // Heartbeat 0x1144FTNN (FlexHub-Schema): [1] Bit 4 = Bootloader, [2] Typ [3] Nr [4..6] Version
    public class NodeStatus
    {
        public byte Type;
        public byte Number;
        public bool InBootloader;
        public string Version;
        public DateTime LastSeen;

        public static NodeStatus FromHeartbeat(CanFrame f)
        {
            if ((f.Id & 0xFFFFF000u) != 0x1144F000u || f.Length < 8)
            {
                return null;
            }
            return new NodeStatus
            {
                Type = (byte)((f.Id >> 8) & 0x0F),
                Number = (byte)(f.Id & 0xFF),
                InBootloader = (f.Data[1] & 0x10) != 0,
                Version = f.Data[4] + "." + f.Data[5] + "." + f.Data[6],
                LastSeen = DateTime.Now,
            };
        }

        public bool Alive => (DateTime.Now - LastSeen).TotalSeconds < 3;

        public string Describe()
        {
            if (!Alive)
            {
                return "nicht erreichbar";
            }
            return (InBootloader ? "UDS-Bootloader " : "App ") + Version;
        }
    }

    public class LedSlotColor
    {
        public int SlotId;
        public byte R;
        public byte G;
        public byte B;
    }
}
