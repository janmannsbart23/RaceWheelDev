using System;
using System.Collections.Concurrent;
using System.Diagnostics;
using System.Security.Cryptography;
using System.Threading;

namespace RaceWheelConfigPlugin
{
    public class UdsException : Exception
    {
        public UdsException(string message) : base(message) { }
    }

    public class UdsNegativeResponseException : UdsException
    {
        public byte Service { get; }
        public byte Nrc { get; }

        public UdsNegativeResponseException(byte service, byte nrc)
            : base(string.Format("Negative Antwort auf 0x{0:X2}: NRC 0x{1:X2} ({2})", service, nrc, NrcText(nrc)))
        {
            Service = service;
            Nrc = nrc;
        }

        public static string NrcText(byte nrc)
        {
            switch (nrc)
            {
                case 0x11: return "Dienst nicht unterstuetzt";
                case 0x12: return "Unterfunktion nicht unterstuetzt";
                case 0x13: return "falsche Laenge";
                case 0x22: return "Bedingungen nicht erfuellt";
                case 0x24: return "falsche Reihenfolge";
                case 0x31: return "Wert ausserhalb des Bereichs";
                case 0x33: return "Sicherheitszugang verweigert";
                case 0x35: return "falscher Schluessel";
                case 0x36: return "zu viele Versuche";
                case 0x37: return "Wartezeit nicht abgelaufen";
                case 0x70: return "Upload/Download nicht angenommen";
                case 0x71: return "Transfer abgebrochen";
                case 0x72: return "Programmierfehler";
                case 0x73: return "falscher Blockzaehler";
                case 0x7E: return "in dieser Session nicht unterstuetzt";
                case 0x7F: return "Dienst in dieser Session nicht unterstuetzt";
                default: return "?";
            }
        }
    }

    // ISO-TP (ISO 15765-2, 29-Bit-IDs, 8-Byte-Frames mit Fuellbytes) + UDS-Client ueber SlcanLink.
    // Ein Client je Steuergeraet (Anfrage-ID 0x1144TTNN, Antwort +0x40).
    public sealed class UdsClient : IDisposable
    {
        public const int DefaultTimeoutMs = 2000;      // P2 inkl. Funkstrecke
        public const int PendingTimeoutMs = 5000;      // nach NRC 0x78
        private const byte Padding = 0xCC;

        public uint TxId { get; }
        public uint RxId { get; }

        private readonly SlcanLink _link;
        private readonly BlockingCollection<CanFrame> _rx = new BlockingCollection<CanFrame>(new ConcurrentQueue<CanFrame>(), 4096);

        public UdsClient(SlcanLink link, uint txId, uint rxId)
        {
            _link = link;
            TxId = txId;
            RxId = rxId;
            _link.FrameReceived += OnFrame;
        }

        public static UdsClient ForDevice(SlcanLink link, byte type, byte nr = 1)
        {
            return new UdsClient(link, RaceWheelCan.UdsRequestId(type, nr), RaceWheelCan.UdsResponseId(type, nr));
        }

        private void OnFrame(CanFrame f)
        {
            if (f.Id == RxId)
            {
                _rx.TryAdd(f);
            }
        }

        public void Dispose()
        {
            _link.FrameReceived -= OnFrame;
        }

        // ------------------------------------------------------------------ UDS
        // Sendet eine Anfrage und liefert die positive Antwort (inkl. SID+0x40). Wartet bei
        // NRC 0x78 (responsePending) weiter. Negative Antworten -> UdsNegativeResponseException.
        public byte[] Request(byte[] request, int timeoutMs = DefaultTimeoutMs, CancellationToken ct = default(CancellationToken))
        {
            Drain();
            SendIsoTp(request, ct);
            var sw = Stopwatch.StartNew();
            long deadline = timeoutMs;
            while (true)
            {
                int remaining = (int)Math.Max(1, deadline - sw.ElapsedMilliseconds);
                var resp = ReceiveIsoTp(remaining, ct);
                if (resp == null)
                {
                    throw new UdsException(string.Format("Keine Antwort auf 0x{0:X2} von 0x{1:X8}", request[0], TxId));
                }
                if (resp.Length >= 3 && resp[0] == 0x7F && resp[1] == request[0])
                {
                    if (resp[2] == 0x78)
                    {
                        deadline = sw.ElapsedMilliseconds + Math.Max(PendingTimeoutMs, timeoutMs);
                        continue;
                    }
                    throw new UdsNegativeResponseException(resp[1], resp[2]);
                }
                if (resp.Length >= 1 && resp[0] == (byte)(request[0] + 0x40))
                {
                    return resp;
                }
                // alte/fremde Antwort: verwerfen und weiter warten
            }
        }

        public byte[] ReadDid(ushort did, int timeoutMs = DefaultTimeoutMs)
        {
            var r = Request(new byte[] { 0x22, (byte)(did >> 8), (byte)did }, timeoutMs);
            if (r.Length < 3 || r[1] != (byte)(did >> 8) || r[2] != (byte)did)
            {
                throw new UdsException(string.Format("Antwort passt nicht zu DID 0x{0:X4}", did));
            }
            var data = new byte[r.Length - 3];
            Array.Copy(r, 3, data, 0, data.Length);
            return data;
        }

        public void ChangeSession(byte session, int timeoutMs = DefaultTimeoutMs)
        {
            Request(new byte[] { 0x10, session }, timeoutMs);
        }

        public void EcuReset(byte type = 0x01)
        {
            Request(new byte[] { 0x11, type });
        }

        // SecurityAccess Level 1: Key = AES-128-CMAC(Geheimschluessel, Seed) - wie CSecurityAccess
        public void Unlock(byte[] secret)
        {
            var seedResp = Request(new byte[] { 0x27, 0x01 });
            var seed = new byte[seedResp.Length - 2];
            Array.Copy(seedResp, 2, seed, 0, seed.Length);
            bool zero = true;
            foreach (var b in seed)
            {
                zero &= b == 0;
            }
            if (zero)
            {
                return; // schon freigeschaltet
            }
            var key = SecurityKey.Compute(secret, seed);
            var req = new byte[2 + key.Length];
            req[0] = 0x27;
            req[1] = 0x02;
            Array.Copy(key, 0, req, 2, key.Length);
            Request(req);
        }

        // ------------------------------------------------------------------ ISO-TP
        private void Drain()
        {
            CanFrame f;
            while (_rx.TryTake(out f)) { }
        }

        private void SendFrame(byte[] payload)
        {
            var d = new byte[8];
            for (int i = 0; i < 8; i++)
            {
                d[i] = i < payload.Length ? payload[i] : Padding;
            }
            if (!_link.Send(new CanFrame(TxId, d)))
            {
                throw new UdsException("SLCAN: Senden fehlgeschlagen (Dongle getrennt?)");
            }
        }

        private void SendIsoTp(byte[] data, CancellationToken ct)
        {
            if (data.Length <= 7)
            {
                var sf = new byte[1 + data.Length];
                sf[0] = (byte)data.Length;
                Array.Copy(data, 0, sf, 1, data.Length);
                SendFrame(sf);
                return;
            }
            if (data.Length > 4095)
            {
                throw new UdsException("ISO-TP: Nachricht zu lang");
            }
            var ff = new byte[8];
            ff[0] = (byte)(0x10 | (data.Length >> 8));
            ff[1] = (byte)data.Length;
            Array.Copy(data, 0, ff, 2, 6);
            SendFrame(ff);
            int offset = 6;
            byte sn = 1;
            while (offset < data.Length)
            {
                int bs, stMinMs;
                WaitFlowControl(out bs, out stMinMs, ct);
                int sent = 0;
                while (offset < data.Length && (bs == 0 || sent < bs))
                {
                    ct.ThrowIfCancellationRequested();
                    int n = Math.Min(7, data.Length - offset);
                    var cf = new byte[1 + n];
                    cf[0] = (byte)(0x20 | (sn & 0x0F));
                    Array.Copy(data, offset, cf, 1, n);
                    SendFrame(cf);
                    offset += n;
                    sn++;
                    sent++;
                    if (stMinMs > 0)
                    {
                        Thread.Sleep(stMinMs);
                    }
                }
            }
        }

        private void WaitFlowControl(out int bs, out int stMinMs, CancellationToken ct)
        {
            var sw = Stopwatch.StartNew();
            while (sw.ElapsedMilliseconds < 1000)
            {
                CanFrame f;
                if (!_rx.TryTake(out f, 50, ct))
                {
                    continue;
                }
                if (f.Length < 3 || (f.Data[0] >> 4) != 3)
                {
                    continue;
                }
                int fs = f.Data[0] & 0x0F;
                if (fs == 1)
                {
                    sw.Restart(); // WAIT
                    continue;
                }
                if (fs == 2)
                {
                    throw new UdsException("ISO-TP: Steuergeraet meldet Ueberlauf");
                }
                bs = f.Data[1];
                byte st = f.Data[2];
                // 0x00..0x7F ms; 0xF1..0xF9 = 100..900 us -> 1 ms; reserviert -> 127 ms (ISO 15765-2)
                stMinMs = st <= 0x7F ? st : (st >= 0xF1 && st <= 0xF9) ? 1 : 127;
                return;
            }
            throw new UdsException("ISO-TP: keine FlowControl vom Steuergeraet");
        }

        private byte[] ReceiveIsoTp(int timeoutMs, CancellationToken ct)
        {
            var sw = Stopwatch.StartNew();
            while (sw.ElapsedMilliseconds < timeoutMs)
            {
                CanFrame f;
                if (!_rx.TryTake(out f, (int)Math.Max(1, Math.Min(50, timeoutMs - sw.ElapsedMilliseconds)), ct))
                {
                    continue;
                }
                if (f.Length < 1)
                {
                    continue;
                }
                int type = f.Data[0] >> 4;
                if (type == 0)
                {
                    int len = f.Data[0] & 0x0F;
                    if (len == 0 || len > f.Length - 1)
                    {
                        continue;
                    }
                    var r = new byte[len];
                    Array.Copy(f.Data, 1, r, 0, len);
                    return r;
                }
                if (type == 1 && f.Length >= 8)
                {
                    int total = ((f.Data[0] & 0x0F) << 8) | f.Data[1];
                    var r = new byte[total];
                    int got = Math.Min(6, total);
                    Array.Copy(f.Data, 2, r, 0, got);
                    SendFrame(new byte[] { 0x30, 0x00, 0x00 }); // CTS, alles am Stueck
                    byte expect = 1;
                    var cfTimer = Stopwatch.StartNew();
                    while (got < total)
                    {
                        CanFrame cf;
                        if (!_rx.TryTake(out cf, 50, ct))
                        {
                            if (cfTimer.ElapsedMilliseconds > 1000)
                            {
                                throw new UdsException("ISO-TP: ConsecutiveFrame fehlt");
                            }
                            continue;
                        }
                        if (cf.Length < 2 || (cf.Data[0] >> 4) != 2)
                        {
                            continue;
                        }
                        if ((cf.Data[0] & 0x0F) != (expect & 0x0F))
                        {
                            throw new UdsException("ISO-TP: falsche Sequenznummer");
                        }
                        int n = Math.Min(Math.Min(7, cf.Length - 1), total - got);
                        Array.Copy(cf.Data, 1, r, got, n);
                        got += n;
                        expect++;
                        cfTimer.Restart();
                    }
                    return r;
                }
            }
            return null;
        }
    }

    // AES-128-CMAC (RFC 4493) - Seed/Key wie CSecurityAccess in Firmware und UDS Tool
    public static class SecurityKey
    {
        public static readonly byte[] DevelopmentSecret =
        {
            0xBD, 0xD0, 0xD8, 0x9C, 0x87, 0xCC, 0x8A, 0x0B, 0x61, 0x33, 0x8F, 0x95, 0x44, 0xDA, 0xE2, 0x51,
        };

        public static byte[] Compute(byte[] secret, byte[] seed) => Cmac(secret, seed);

        public static byte[] Cmac(byte[] key, byte[] msg)
        {
            var l = Encrypt(key, new byte[16]);
            var k1 = Shift(l);
            var k2 = Shift(k1);
            int n = Math.Max(1, (msg.Length + 15) / 16);
            bool complete = msg.Length > 0 && msg.Length % 16 == 0;
            var x = new byte[16];
            for (int i = 0; i < n - 1; i++)
            {
                var blk = new byte[16];
                for (int j = 0; j < 16; j++) blk[j] = (byte)(x[j] ^ msg[i * 16 + j]);
                x = Encrypt(key, blk);
            }
            var last = new byte[16];
            int rest = msg.Length - (n - 1) * 16;
            if (complete)
            {
                for (int j = 0; j < 16; j++) last[j] = (byte)(msg[(n - 1) * 16 + j] ^ k1[j]);
            }
            else
            {
                for (int j = 0; j < 16; j++)
                {
                    byte b = j < rest ? msg[(n - 1) * 16 + j] : (j == rest ? (byte)0x80 : (byte)0);
                    last[j] = (byte)(b ^ k2[j]);
                }
            }
            for (int j = 0; j < 16; j++) last[j] ^= x[j];
            return Encrypt(key, last);
        }

        private static byte[] Shift(byte[] b)
        {
            var o = new byte[16];
            for (int i = 0; i < 16; i++)
            {
                o[i] = (byte)((b[i] << 1) | (i < 15 ? b[i + 1] >> 7 : 0));
            }
            if ((b[0] & 0x80) != 0) o[15] ^= 0x87;
            return o;
        }

        private static byte[] Encrypt(byte[] key, byte[] block)
        {
            using (var aes = Aes.Create())
            {
                aes.Mode = CipherMode.ECB;
                aes.Padding = PaddingMode.None;
                aes.Key = key;
                using (var enc = aes.CreateEncryptor())
                {
                    return enc.TransformFinalBlock(block, 0, 16);
                }
            }
        }
    }
}
