using System;
using System.Globalization;
using System.IO;
using System.IO.Ports;
using System.Net.Sockets;
using System.Text;
using System.Threading;

namespace RaceWheelConfigPlugin
{
    // SLCAN (Lawicel) ueber den COM-Port des Dongles: Kanal oeffnen (S6 = 500 kbit/s, O), Frames
    // senden ("t"/"T"-Zeilen) und empfangen. Der Dongle ist ab Firmware 2.0.0 ein SLCAN-Adapter
    // fuer den Lenkrad-CAN (Wireless CAN, siehe GeneralSoftware/Common/RaceWheelCan.h).
    // FrameReceived kommt aus dem Lese-Thread - Empfaenger duerfen dort nicht blockieren.
    public sealed class SlcanLink : IDisposable
    {
        public event Action<CanFrame> FrameReceived;

        public bool IsOpen => _stream != null && !_closed;
        public long FramesReceived => Interlocked.Read(ref _rxFrames);
        public long FramesSent => Interlocked.Read(ref _txFrames);
        public long Errors => Interlocked.Read(ref _errors);
        public string LastLine { get; private set; } = "";

        private readonly object _writeLock = new object();
        private readonly IDisposable _owner;
        private Stream _stream;
        private Thread _reader;
        private volatile bool _closed;
        private long _rxFrames, _txFrames, _errors;

        private SlcanLink(Stream stream, IDisposable owner)
        {
            _stream = stream;
            _owner = owner;
        }

        // RtsEnable/DtrEnable wie bisher: der Dongle (TinyUSB-CDC) sendet nur bei gesetztem DTR
        public static SlcanLink OpenSerial(string portName)
        {
            var port = new SerialPort(portName, 115200)
            {
                RtsEnable = true,
                DtrEnable = true,
                ReadTimeout = 200,
                WriteTimeout = 1000,
                ReadBufferSize = 64 * 1024,
                WriteBufferSize = 16 * 1024,
            };
            port.Open();
            var link = new SlcanLink(port.BaseStream, port);
            link.Start();
            return link;
        }

        // Fuer Tests (tests/fake_slcan.py des UDS Tools: SLCAN ueber TCP)
        public static SlcanLink OpenTcp(string host, int port)
        {
            var client = new TcpClient(host, port) { NoDelay = true };
            var stream = client.GetStream();
            stream.ReadTimeout = 200;
            var link = new SlcanLink(stream, client);
            link.Start();
            return link;
        }

        private void Start()
        {
            _reader = new Thread(ReadLoop) { IsBackground = true, Name = "RaceWheel SLCAN" };
            _reader.Start();
            // Kanal schliessen (falls noch offen), 500 kbit/s, oeffnen. Antworten ("\r"/"\a")
            // werden nicht abgewartet - ein schon offener Kanal antwortet auf "S6" mit Fehler.
            WriteRaw("\r\r\rC\r");
            Thread.Sleep(20);
            WriteRaw("S6\r");
            Thread.Sleep(20);
            WriteRaw("O\r");
        }

        public bool Send(CanFrame f)
        {
            if (!IsOpen || f.Length > 8)
            {
                return false;
            }
            var sb = new StringBuilder(32);
            if (f.IsExtended)
            {
                sb.Append('T').Append(f.Id.ToString("X8"));
            }
            else
            {
                sb.Append('t').Append(f.Id.ToString("X3"));
            }
            sb.Append((char)('0' + f.Length));
            foreach (var b in f.Data)
            {
                sb.Append(b.ToString("X2"));
            }
            sb.Append('\r');
            if (!WriteRaw(sb.ToString()))
            {
                return false;
            }
            Interlocked.Increment(ref _txFrames);
            return true;
        }

        private bool WriteRaw(string text)
        {
            var bytes = Encoding.ASCII.GetBytes(text);
            lock (_writeLock)
            {
                if (_stream == null || _closed)
                {
                    return false;
                }
                try
                {
                    _stream.Write(bytes, 0, bytes.Length);
                    return true;
                }
                catch (Exception)
                {
                    Interlocked.Increment(ref _errors);
                    return false;
                }
            }
        }

        private void ReadLoop()
        {
            var buf = new byte[4096];
            var line = new StringBuilder(64);
            while (!_closed)
            {
                int n;
                try
                {
                    n = _stream.Read(buf, 0, buf.Length);
                }
                catch (TimeoutException)
                {
                    continue;
                }
                catch (IOException ex) when (ex.InnerException is SocketException se && se.SocketErrorCode == SocketError.TimedOut)
                {
                    continue;
                }
                catch (Exception)
                {
                    if (!_closed)
                    {
                        Interlocked.Increment(ref _errors);
                        Thread.Sleep(100);
                    }
                    if (_stream == null || !_stream.CanRead)
                    {
                        break;
                    }
                    continue;
                }
                if (n <= 0)
                {
                    if (_stream is NetworkStream)
                    {
                        break; // Verbindung geschlossen
                    }
                    continue;
                }
                for (int i = 0; i < n; i++)
                {
                    char c = (char)buf[i];
                    if (c == '\r' || c == '\n')
                    {
                        if (line.Length > 0)
                        {
                            HandleLine(line.ToString());
                            line.Clear();
                        }
                    }
                    else if (c == '\a')
                    {
                        Interlocked.Increment(ref _errors);
                        line.Clear();
                    }
                    else if (line.Length < 200)
                    {
                        line.Append(c);
                    }
                }
            }
        }

        private void HandleLine(string s)
        {
            LastLine = s;
            char c = s[0];
            if (c != 't' && c != 'T')
            {
                return; // z/Z (Sendebestaetigung), Versionen usw.
            }
            int idLen = c == 'T' ? 8 : 3;
            if (s.Length < 1 + idLen + 1)
            {
                return;
            }
            uint id;
            if (!uint.TryParse(s.Substring(1, idLen), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out id))
            {
                return;
            }
            int dlc = s[1 + idLen] - '0';
            if (dlc < 0 || dlc > 8 || s.Length < 2 + idLen + 2 * dlc)
            {
                return;
            }
            var data = new byte[dlc];
            for (int i = 0; i < dlc; i++)
            {
                byte b;
                if (!byte.TryParse(s.Substring(2 + idLen + 2 * i, 2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out b))
                {
                    return;
                }
                data[i] = b;
            }
            Interlocked.Increment(ref _rxFrames);
            var handler = FrameReceived;
            if (handler != null)
            {
                try { handler(new CanFrame(id, data)); }
                catch { /* Fehler eines Empfaengers duerfen den Lese-Thread nicht beenden */ }
            }
        }

        public void Dispose()
        {
            if (_closed)
            {
                return;
            }
            WriteRaw("C\r");
            _closed = true;
            lock (_writeLock)
            {
                try { _stream?.Close(); } catch { /* ignore */ }
                try { _owner?.Dispose(); } catch { /* ignore */ }
                _stream = null;
            }
            try { _reader?.Join(500); } catch { /* ignore */ }
        }
    }
}
