using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;

namespace RaceWheelConfigPlugin
{
    // Firmware-Datei fuer das Update per UDS, vor dem Flashen geprueft:
    //   firmware.bin  -> Lenkrad-ESP (Wheel_ESP, ESP-Image 0xE9, Adresse 0 = Update-Partition ota_0)
    //   .hex / .srec  -> Lenkrad-STM32 (App ab 0x08008000, Luecken mit 0xFF gefuellt)
    public class FirmwareFile
    {
        // Wheel_ESP/src/main.cpp - Projektkennung und "#Wheel_ESP-Version/<x.y.z>/<DEVICE_NAME>#"
        public const string EspProjectMarker = "#RaceWheel-Wheel_ESP-Firmware/1#";
        private static readonly Regex EspVersionTag = new Regex(@"#Wheel_ESP-Version/([0-9A-Za-z.\-]+)/([^#\x00]{1,24})#");

        public const uint StmAppStart = 0x08008000;
        public const int StmMaxSize = 164 * 1024;  // App bis 0x08031000 (EEPROM von BasicGT3)
        public const int EspMaxSize = 0x2A0000;    // ota_0 (uds_single_4MB.csv)

        public string Path { get; private set; }
        public byte[] Data { get; private set; }
        public uint StartAddress { get; private set; }
        public byte TargetType { get; private set; }   // RaceWheelCan.DeviceTypeStm / DeviceTypeEsp
        public string Version { get; private set; }    // nur Wheel_ESP (aus dem Versions-Tag)
        public string WheelName { get; private set; }
        public string Error { get; private set; }

        public bool IsValid => Error == null;
        public int Size => Data?.Length ?? 0;

        public static FirmwareFile Load(string path)
        {
            var f = new FirmwareFile { Path = path };
            try
            {
                if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
                {
                    f.Error = "Datei nicht gefunden.";
                    return f;
                }
                string ext = System.IO.Path.GetExtension(path).ToLowerInvariant();
                if (ext == ".bin")
                {
                    f.LoadEsp(File.ReadAllBytes(path));
                }
                else if (ext == ".hex" || ext == ".ihex")
                {
                    f.LoadStm(ParseIntelHex(File.ReadAllLines(path)));
                }
                else if (ext == ".srec" || ext == ".s19" || ext == ".s28" || ext == ".s37" || ext == ".mot")
                {
                    f.LoadStm(ParseSrec(File.ReadAllLines(path)));
                }
                else
                {
                    f.Error = "Unbekanntes Format - firmware.bin (Lenkrad-ESP) oder .hex/.srec (Lenkrad-STM32) waehlen.";
                }
            }
            catch (Exception ex)
            {
                f.Error = "Datei nicht lesbar: " + ex.Message;
            }
            return f;
        }

        private void LoadEsp(byte[] data)
        {
            TargetType = RaceWheelCan.DeviceTypeEsp;
            StartAddress = 0;
            Data = data;
            if (data.Length < 1024 || data[0] != 0xE9)
            {
                Error = "Kein ESP32-Firmware-Image (firmware.bin aus .pio/build/<env>/ waehlen).";
                return;
            }
            if (data.Length > EspMaxSize)
            {
                Error = "Image groesser als die App-Partition (2,6 MB).";
                return;
            }
            // Latin1 bildet jedes Byte 1:1 auf ein Zeichen ab
            string text = Encoding.GetEncoding(28591).GetString(data);
            if (text.IndexOf(EspProjectMarker, StringComparison.Ordinal) < 0)
            {
                Error = "Keine Wheel_ESP-Firmware ab 2.0.0 (Kennung fehlt).";
                return;
            }
            var m = EspVersionTag.Match(text);
            if (m.Success)
            {
                Version = m.Groups[1].Value;
                WheelName = m.Groups[2].Value;
            }
        }

        private void LoadStm(SortedDictionary<uint, byte> mem)
        {
            TargetType = RaceWheelCan.DeviceTypeStm;
            if (mem.Count == 0)
            {
                Error = "Die Datei enthaelt keine Daten.";
                return;
            }
            uint first = 0, last = 0;
            bool any = false;
            foreach (var kv in mem)
            {
                if (!any) { first = kv.Key; any = true; }
                last = kv.Key;
            }
            long len = (long)last - first + 1;
            if (len > 512 * 1024)
            {
                Error = "Adressbereich zu gross - keine STM32-App?";
                return;
            }
            var data = new byte[len];
            for (int i = 0; i < data.Length; i++) data[i] = 0xFF;
            foreach (var kv in mem) data[kv.Key - first] = kv.Value;
            Data = data;
            StartAddress = first;
            if (first != StmAppStart)
            {
                Error = string.Format("App beginnt bei 0x{0:X8}, erwartet 0x{1:X8} (Linker-Skript mit Bootloader).", first, StmAppStart);
                return;
            }
            if (data.Length > StmMaxSize)
            {
                Error = string.Format("App ist {0} KB gross, erlaubt sind {1} KB.", data.Length / 1024, StmMaxSize / 1024);
            }
        }

        public string Describe()
        {
            if (!IsValid)
            {
                return Error;
            }
            if (TargetType == RaceWheelCan.DeviceTypeEsp)
            {
                return string.Format("Lenkrad-ESP: Version {0}, Lenkrad {1}, {2:0} KB",
                    Version ?? "unbekannt", WheelName ?? "unbekannt", Size / 1024.0);
            }
            return string.Format("Lenkrad-STM32: {0:0} KB ab 0x{1:X8}", Size / 1024.0, StartAddress);
        }

        public uint Crc32()
        {
            uint crc = 0xFFFFFFFF;
            foreach (var b in Data)
            {
                crc ^= b;
                for (int k = 0; k < 8; k++)
                {
                    crc = (crc & 1) != 0 ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
                }
            }
            return ~crc;
        }

        // ------------------------------------------------------------------ Formate
        public static SortedDictionary<uint, byte> ParseIntelHex(IEnumerable<string> lines)
        {
            var mem = new SortedDictionary<uint, byte>();
            uint upper = 0;
            int lineNo = 0;
            foreach (var raw in lines)
            {
                lineNo++;
                var l = raw.Trim();
                if (l.Length == 0) continue;
                if (l[0] != ':') throw new FormatException("Intel-HEX Zeile " + lineNo + ": ':' fehlt");
                var b = HexBytes(l.Substring(1), lineNo);
                if (b.Length < 5 || b.Length != b[0] + 5) throw new FormatException("Intel-HEX Zeile " + lineNo + ": Laenge");
                byte sum = 0;
                foreach (var x in b) sum += x;
                if (sum != 0) throw new FormatException("Intel-HEX Zeile " + lineNo + ": Pruefsumme");
                int n = b[0];
                uint addr = (uint)((b[1] << 8) | b[2]);
                switch (b[3])
                {
                    case 0x00:
                        for (int i = 0; i < n; i++) mem[upper + addr + (uint)i] = b[4 + i];
                        break;
                    case 0x01:
                        return mem;
                    case 0x02:
                        upper = (uint)((b[4] << 8) | b[5]) << 4;
                        break;
                    case 0x04:
                        upper = (uint)((b[4] << 8) | b[5]) << 16;
                        break;
                }
            }
            return mem;
        }

        public static SortedDictionary<uint, byte> ParseSrec(IEnumerable<string> lines)
        {
            var mem = new SortedDictionary<uint, byte>();
            int lineNo = 0;
            foreach (var raw in lines)
            {
                lineNo++;
                var l = raw.Trim();
                if (l.Length < 4) continue;
                if (l[0] != 'S') throw new FormatException("S-Record Zeile " + lineNo + ": 'S' fehlt");
                char t = l[1];
                var b = HexBytes(l.Substring(2), lineNo);
                if (b.Length < 1 || b.Length != b[0] + 1) throw new FormatException("S-Record Zeile " + lineNo + ": Laenge");
                byte sum = 0;
                foreach (var x in b) sum += x;
                if (sum != 0xFF) throw new FormatException("S-Record Zeile " + lineNo + ": Pruefsumme");
                int alen = t == '1' ? 2 : t == '2' ? 3 : t == '3' ? 4 : 0;
                if (alen == 0) continue; // S0, S5, S7..S9
                uint addr = 0;
                for (int i = 0; i < alen; i++) addr = (addr << 8) | b[1 + i];
                int n = b[0] - alen - 1;
                for (int i = 0; i < n; i++) mem[addr + (uint)i] = b[1 + alen + i];
            }
            return mem;
        }

        private static byte[] HexBytes(string s, int lineNo)
        {
            if (s.Length % 2 != 0) throw new FormatException("Zeile " + lineNo + ": ungerade Anzahl Hex-Zeichen");
            var r = new byte[s.Length / 2];
            for (int i = 0; i < r.Length; i++)
            {
                r[i] = byte.Parse(s.Substring(2 * i, 2), NumberStyles.HexNumber, CultureInfo.InvariantCulture);
            }
            return r;
        }
    }
}
