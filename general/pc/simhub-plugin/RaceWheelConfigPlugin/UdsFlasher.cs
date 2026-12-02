using System;
using System.Diagnostics;
using System.Threading;

namespace RaceWheelConfigPlugin
{
    // Firmware-Update per UDS ueber den Dongle - gleicher Ablauf wie das UDS Tool (flasher.py):
    //   Silent-Broadcast -> 10 02 (App startet den UDS-Bootloader, 7F 10 78, dann 50 02)
    //   -> 27 01/02 (Seed/Key) -> 34 (Loeschen) -> 36 ... (Bloecke) -> 37 -> 11 01 -> neue App
    // Lenkrad-ESP: firmware.bin an Adresse 0 (= Update-Partition ota_0).
    // Lenkrad-STM32: App-Image ab 0x08008000 (Bootloader prueft Groesse/App-Ende selbst).
    public sealed class UdsFlasher
    {
        public const int BlockRetries = 3;
        private const int LongTimeoutMs = 15000; // RequestDownload (Loeschen), TransferExit (Pruefung)

        private readonly SlcanLink _link;
        private readonly byte[] _secret;
        private readonly Action<string> _log;
        private readonly Action<int, int, string> _progress;

        public UdsFlasher(SlcanLink link, byte[] secret, Action<string> log, Action<int, int, string> progress)
        {
            _link = link;
            _secret = secret;
            _log = log ?? (s => { });
            _progress = progress ?? ((a, b, c) => { });
        }

        // deviceType: nur fuer Tests (sonst aus der Datei: .bin -> ESP, .hex/.srec -> STM32)
        public void Flash(FirmwareFile fw, CancellationToken ct, byte deviceType = 0)
        {
            if (fw == null || !fw.IsValid)
            {
                throw new UdsException(fw?.Error ?? "Keine Firmware-Datei");
            }
            byte type = deviceType != 0 ? deviceType : fw.TargetType;
            var sw = Stopwatch.StartNew();
            using (var uds = UdsClient.ForDevice(_link, type))
            {
                try
                {
                    _log(string.Format("Update {0}: {1} ({2} Byte, CRC32 {3:X8})", RaceWheelCan.DeviceName(type),
                        System.IO.Path.GetFileName(fw.Path), fw.Size, fw.Crc32()));
                    _progress(0, fw.Size, "Flash-Modus wird angekuendigt ...");
                    Silent(true);
                    Sleep(500, ct);

                    _progress(0, fw.Size, "Wechsel in den UDS-Bootloader (10 02) ...");
                    uds.Request(new byte[] { 0x10, 0x02 }, 8000, ct);
                    _log("Programming Session aktiv");
                    ct.ThrowIfCancellationRequested();

                    _progress(0, fw.Size, "Seed/Key-Freischaltung ...");
                    uds.Unlock(_secret);
                    _log("Freigeschaltet");

                    _progress(0, fw.Size, "RequestDownload (Speicher wird geloescht) ...");
                    var req = new byte[11];
                    req[0] = 0x34;
                    req[1] = 0x00;
                    req[2] = 0x44;
                    Put32(req, 3, fw.StartAddress);
                    Put32(req, 7, (uint)fw.Size);
                    var resp = uds.Request(req, LongTimeoutMs, ct);
                    int blockLen = ParseMaxBlockLength(resp);
                    _log("Blocklaenge " + blockLen + " Byte");

                    Transfer(uds, fw, blockLen, ct);

                    _progress(fw.Size, fw.Size, "TransferExit (Pruefung) ...");
                    var exit = new byte[5];
                    exit[0] = 0x37;
                    Put32(exit, 1, fw.Crc32());
                    uds.Request(exit, LongTimeoutMs, ct);
                    _log("Image geprueft");

                    _progress(fw.Size, fw.Size, "Neustart ...");
                    try
                    {
                        uds.EcuReset(0x01);
                    }
                    catch (UdsException ex)
                    {
                        _log("Reset nicht bestaetigt: " + ex.Message);
                    }
                }
                finally
                {
                    Silent(false);
                }
            }
            _log(string.Format("Fertig in {0:0.0} s", sw.Elapsed.TotalSeconds));
        }

        private void Transfer(UdsClient uds, FirmwareFile fw, int blockLen, CancellationToken ct)
        {
            int total = fw.Size;
            int nBlocks = (total + blockLen - 1) / blockLen;
            int offset = 0;
            byte counter = 1;
            var sw = Stopwatch.StartNew();
            int idx = 0;
            while (offset < total)
            {
                ct.ThrowIfCancellationRequested();
                int n = Math.Min(blockLen, total - offset);
                var req = new byte[2 + n];
                req[0] = 0x36;
                req[1] = counter;
                Array.Copy(fw.Data, offset, req, 2, n);
                idx++;
                SendBlock(uds, req, idx, nBlocks, ct);
                offset += n;
                counter++;
                double rate = offset / Math.Max(0.001, sw.Elapsed.TotalSeconds);
                _progress(offset, total, string.Format("Block {0}/{1} - {2:0.0} KiB/s - noch {3:0} s",
                    idx, nBlocks, rate / 1024, (total - offset) / Math.Max(1.0, rate)));
            }
        }

        private void SendBlock(UdsClient uds, byte[] req, int idx, int nBlocks, CancellationToken ct)
        {
            for (int attempt = 0; ; attempt++)
            {
                try
                {
                    uds.Request(req, 3000, ct);
                    return;
                }
                catch (UdsNegativeResponseException ex)
                {
                    if (attempt > 0 && ex.Nrc == 0x73)
                    {
                        // Block war schon geschrieben, nur die Antwort ging verloren
                        _log("Block " + idx + ": schon uebernommen (NRC 0x73) - weiter");
                        return;
                    }
                    throw new UdsException(string.Format("Block {0}/{1}: {2}", idx, nBlocks, ex.Message));
                }
                catch (UdsException ex)
                {
                    if (attempt >= BlockRetries)
                    {
                        throw new UdsException(string.Format("Block {0}/{1}: keine Antwort nach {2} Versuchen ({3})",
                            idx, nBlocks, BlockRetries + 1, ex.Message));
                    }
                    _log(string.Format("Block {0}: {1} - Wiederholung {2}/{3}", idx, ex.Message, attempt + 1, BlockRetries));
                    Sleep(100, ct);
                }
            }
        }

        // Alle Teilnehmer am Lenkrad still (keine zyklischen Botschaften): STM32 und Lenkrad-ESP
        private void Silent(bool on)
        {
            var data = new byte[] { (byte)(on ? 1 : 0), 0, 0, 0, 0, 0, 0, 0 };
            for (int i = 0; i < 3; i++)
            {
                _link.Send(new CanFrame(RaceWheelCan.SilentBroadcastId(RaceWheelCan.DeviceTypeStm), data));
                _link.Send(new CanFrame(RaceWheelCan.SilentBroadcastId(RaceWheelCan.DeviceTypeEsp), data));
                Thread.Sleep(30);
            }
        }

        // ISO 14229: <LFID=0xN0> <N Byte maxNumberOfBlockLength inkl. SID+BSC>; alte FlexHub-FW: 00 F0
        public static int ParseMaxBlockLength(byte[] resp)
        {
            // resp beginnt mit 0x74
            if (resp.Length < 2)
            {
                throw new UdsException("RequestDownload-Antwort ist leer");
            }
            int lfid = resp[1] >> 4;
            int max;
            if (lfid >= 1 && lfid <= 4 && resp.Length >= 2 + lfid)
            {
                max = 0;
                for (int i = 0; i < lfid; i++) max = (max << 8) | resp[2 + i];
                max -= 2;
            }
            else if (resp.Length >= 3)
            {
                max = resp[2];
            }
            else
            {
                throw new UdsException("Unbekanntes RequestDownload-Antwortformat");
            }
            max = Math.Min(max, 4093);
            max -= max % 8;
            if (max < 8)
            {
                throw new UdsException("Ungueltige Blocklaenge vom Steuergeraet");
            }
            return max;
        }

        private static void Put32(byte[] d, int i, uint v)
        {
            d[i] = (byte)(v >> 24);
            d[i + 1] = (byte)(v >> 16);
            d[i + 2] = (byte)(v >> 8);
            d[i + 3] = (byte)v;
        }

        private static void Sleep(int ms, CancellationToken ct)
        {
            ct.WaitHandle.WaitOne(ms);
            ct.ThrowIfCancellationRequested();
        }
    }
}
