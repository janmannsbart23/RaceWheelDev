using System;
using System.Collections.Generic;
using System.IO.Ports;
using System.Linq;
using System.Threading;
using System.Windows.Controls;
using System.Windows.Media;
using GameReaderCommon;
using Newtonsoft.Json.Linq;
using SimHub.Plugins;

namespace RaceWheelConfigPlugin
{
    // SimHub-Plugin fuer die RaceWheel-Lenkraeder. Ab 2.0.0 ("Wireless CAN") ist der Dongle ein
    // SLCAN-Adapter fuer den Lenkrad-CAN (general/common/include/RaceWheelCan.h):
    //   * Telemetrie: das Telemetrie-Skript liefert wie bisher JSON, das Plugin macht daraus die
    //     CAN-Frames 0x201..0x208 (RaceWheelCan.EncodeTelemetry) - der Lenkrad-ESP reicht sie an
    //     den STM32 weiter.
    //   * LED-Farben: CAN 0x210 (ein Frame je Slot).
    //   * Eingaben: Tasten-Frames 0x220/0x221 vom Lenkrad (Reiter "Eingabe-Status").
    //   * Status: Dongle 0x222/0x223, Heartbeats von STM32/Lenkrad-ESP/Dongle (FlexHub-Schema).
    //   * Firmware-Update von Lenkrad-ESP und STM32 per UDS (UdsFlasher, Reiter "Firmware").
    // Der COM-Port gehoert waehrend SimHub laeuft dem Plugin - das UDS Tool nur bei geschlossenem
    // SimHub (oder Port im Plugin abwaehlen) benutzen.
    [PluginDescription("RaceWheel telemetry, LED config and firmware updates (Wireless CAN)")]
    [PluginAuthor("Jan")]
    [PluginName("RaceWheel Config Plugin")]
    public class RaceWheelPlugin : IPlugin, IDataPlugin, IWPFSettingsV2
    {
        private const int AfterConnectWaitMs = 1000;

        public PluginManager PluginManager { get; set; }
        public ImageSource PictureIcon => null;
        public string LeftMenuTitle => "RaceWheel Config";

        // Surfaced by RaceWheelSettingsControl.
        public string ComPort => _settings.ComPort;
        public double TelemetryHz => _settings.TelemetryHz;
        public string SerialStatusText { get; private set; } = "Noch nicht gestartet";
        public bool SimHubDataAvailable { get; private set; }
        public int TelemetryMessagesSent { get; private set; }
        public DateTime? LastTelemetrySentAt { get; private set; }
        public int ConfigPushesSent { get; private set; }
        public DateTime? LastConfigPushAt { get; private set; }
        public string TelemetryScript => _settings.TelemetryScript;
        public string LastScriptError => _scriptRunner?.LastError;

        // Eingaben vom Lenkrad (CAN 0x220/0x221) - Reiter "Eingabe-Status"
        public ulong ButtonMask { get; private set; }
        public byte InputClutch { get; private set; }
        public byte InputMode { get; private set; }
        public byte InputActivePage { get; private set; }
        public byte InputBitepoint { get; private set; }
        public byte WheelVariant { get; private set; }
        public DateTime? LastButtonsReceivedAt { get; private set; }

        // Diagnose: SerialLinesReceived = alle empfangenen CAN-Frames, ButtonsMessagesReceived =
        // davon Tasten-Frames, LastRawSerialLine = letztes Frame als Text
        public int SerialLinesReceived => (int)(_link?.FramesReceived ?? 0);
        public int ButtonsMessagesReceived { get; private set; }
        public string LastRawSerialLine { get; private set; } = "";

        // Reiter "Firmware"
        public DongleStatusSnapshot LastDongleStatus { get; private set; }
        public bool IsFlashing => _flashing != 0;

        private SlcanLink _link;
        private RaceWheelPluginSettings _settings;
        private readonly TelemetryScriptRunner _scriptRunner = new TelemetryScriptRunner();
        private DateTime _lastSent = DateTime.MinValue;
        private DateTime _linkReadyAt = DateTime.MaxValue;
        private readonly object _linkLock = new object();
        private readonly Dictionary<byte, NodeStatus> _nodes = new Dictionary<byte, NodeStatus>();
        private int _flashing;

        public void Init(PluginManager pluginManager)
        {
            SimHub.Logging.Current.Info("[RaceWheel] Starting plugin");
            try
            {
                _settings = this.ReadCommonSettings("Settings", () => new RaceWheelPluginSettings());
            }
            catch (Exception ex)
            {
                SimHub.Logging.Current.Error("[RaceWheel] Konnte Einstellungen nicht laden, verwende Standardwerte: " + ex);
                _settings = new RaceWheelPluginSettings();
            }
            OpenLink(_settings.ComPort);
        }

        // Lists the COM ports Windows currently knows about, for the port picker in the UI.
        public static List<string> GetAvailablePorts()
        {
            return SerialPort.GetPortNames().Distinct().OrderBy(p => p).ToList();
        }

        // Called when the user picks a different port in the UI - closes the old connection
        // (if any), opens the new one, and remembers the choice for next time.
        public void SetComPort(string portName)
        {
            _settings.ComPort = portName;
            this.SaveCommonSettings("Settings", _settings);
            OpenLink(portName);
        }

        public void SetTelemetryScript(string script)
        {
            _settings.TelemetryScript = script;
            this.SaveCommonSettings("Settings", _settings);
        }

        public void SetTelemetryHz(double hz)
        {
            _settings.TelemetryHz = hz > 0 ? hz : 1;
            this.SaveCommonSettings("Settings", _settings);
        }

        private void OpenLink(string portName)
        {
            lock (_linkLock)
            {
                if (_link != null)
                {
                    _link.FrameReceived -= OnFrame;
                    try { _link.Dispose(); } catch { /* ignore */ }
                    _link = null;
                }

                if (string.IsNullOrWhiteSpace(portName))
                {
                    SerialStatusText = "Kein Port ausgewaehlt";
                    return;
                }

                try
                {
                    _link = SlcanLink.OpenSerial(portName);
                    _link.FrameReceived += OnFrame;
                    _linkReadyAt = DateTime.Now.AddMilliseconds(AfterConnectWaitMs);
                    SerialStatusText = "Verbunden (" + portName + ", SLCAN)";
                    SimHub.Logging.Current.Info("[RaceWheel] Opened " + portName + " (SLCAN)");
                }
                catch (Exception ex)
                {
                    SerialStatusText = "Fehler (" + portName + "): " + ex.Message;
                    SimHub.Logging.Current.Error("[RaceWheel] Could not open " + portName + ": " + ex.Message);
                }
            }
        }

        public bool IsSerialReady
        {
            get
            {
                lock (_linkLock)
                {
                    return _link != null && _link.IsOpen && DateTime.Now >= _linkReadyAt;
                }
            }
        }

        private SlcanLink ReadyLink()
        {
            lock (_linkLock)
            {
                return _link != null && _link.IsOpen && DateTime.Now >= _linkReadyAt ? _link : null;
            }
        }

        private bool SendFrames(IEnumerable<CanFrame> frames)
        {
            var link = ReadyLink();
            if (link == null)
            {
                return false;
            }
            bool ok = true;
            foreach (var f in frames)
            {
                ok &= link.Send(f);
            }
            return ok;
        }

        public void DataUpdate(PluginManager pluginManager, ref GameData data)
        {
            // Updated every tick regardless of the send-rate throttle below, so the UI shows
            // this live even while no telemetry is actually due to be sent yet.
            SimHubDataAvailable = data.GameRunning;

            var now = DateTime.UtcNow;
            var hz = _settings.TelemetryHz > 0 ? _settings.TelemetryHz : 1;
            if ((now - _lastSent).TotalSeconds < 1.0 / hz)
            {
                return;
            }
            _lastSent = now;

            if (!data.GameRunning || IsFlashing)
            {
                return;
            }

            var json = _scriptRunner.Run(_settings.TelemetryScript, pluginManager);
            if (json == null)
            {
                SimHub.Logging.Current.Error("[RaceWheel] Telemetry-Skript-Fehler: " + _scriptRunner.LastError);
                return;
            }

            JObject obj;
            try
            {
                obj = JObject.Parse(json.Trim());
            }
            catch (Exception ex)
            {
                SimHub.Logging.Current.Error("[RaceWheel] Telemetrie ist kein JSON-Objekt: " + ex.Message);
                return;
            }
            if (SendFrames(RaceWheelCan.EncodeTelemetry(obj)))
            {
                TelemetryMessagesSent++;
                LastTelemetrySentAt = DateTime.Now;
            }
        }

        // "Push to Wheel" im Reiter LED-Farben: CAN 0x210 je Slot (geht direkt an den STM32)
        public void PushConfig(List<LedSlotColor> slots)
        {
            if (!SendFrames(RaceWheelCan.EncodeLedConfig(slots)))
            {
                SimHub.Logging.Current.Error("[RaceWheel] LED-Farben nicht gesendet (Dongle nicht verbunden?)");
                return;
            }
            ConfigPushesSent++;
            LastConfigPushAt = DateTime.Now;
            SimHub.Logging.Current.Info("[RaceWheel] Pushed " + slots.Count + " slot color(s) to wheel (CAN 0x210)");
        }

        // Dongle: Lenkrad vergessen und neu koppeln (CAN 0x224)
        public bool ForgetWheel()
        {
            return SendFrames(new[] { new CanFrame(RaceWheelCan.DongleCommand, new byte[] { RaceWheelCan.DongleCmdForgetPeer, 0, 0, 0, 0, 0, 0, 0 }) });
        }

        // Status aus den Heartbeats (STM32 0x05, Lenkrad-ESP 0x06, Dongle 0x07)
        public NodeStatus GetNode(byte type)
        {
            lock (_nodes)
            {
                NodeStatus n;
                return _nodes.TryGetValue(type, out n) ? n : null;
            }
        }

        // Eigener UDS-Client fuer Diagnose aus dem UI (Neustart, Versionen lesen)
        public UdsClient CreateUdsClient(byte type)
        {
            var link = ReadyLink();
            return link == null ? null : UdsClient.ForDevice(link, type);
        }

        // Firmware-Update (blockiert - aus einem Hintergrund-Thread aufrufen). Telemetrie ruht so lange.
        public void FlashFirmware(FirmwareFile fw, Action<string> log, Action<int, int, string> progress, CancellationToken ct)
        {
            var link = ReadyLink();
            if (link == null)
            {
                throw new UdsException("Dongle nicht verbunden (COM-Port waehlen)");
            }
            if (Interlocked.Exchange(ref _flashing, 1) != 0)
            {
                throw new UdsException("Es laeuft schon ein Update");
            }
            try
            {
                new UdsFlasher(link, SecurityKey.DevelopmentSecret, log, progress).Flash(fw, ct);
            }
            finally
            {
                Interlocked.Exchange(ref _flashing, 0);
            }
        }

        public string FirmwarePath => _settings.FirmwarePath;

        public void SetFirmwarePath(string path)
        {
            _settings.FirmwarePath = path ?? "";
            this.SaveCommonSettings("Settings", _settings);
        }

        public RaceWheelProject LoadProject(string wheelId)
        {
            try
            {
                return this.ReadCommonSettings("Project_" + wheelId, () => new RaceWheelProject());
            }
            catch (Exception ex)
            {
                SimHub.Logging.Current.Error("[RaceWheel] Konnte Projekt " + wheelId + " nicht laden, verwende leeres Projekt: " + ex);
                return new RaceWheelProject();
            }
        }

        public void SaveProject(string wheelId, RaceWheelProject project)
        {
            this.SaveCommonSettings("Project_" + wheelId, project);
        }

        // Aus dem Lese-Thread des SlcanLink: nur Felder setzen, das UI fragt per Timer ab
        private void OnFrame(CanFrame f)
        {
            LastRawSerialLine = f.ToString();
            switch (f.Id)
            {
                case RaceWheelCan.HidButtons:
                    ButtonMask = RaceWheelCan.DecodeButtons(f.Data);
                    LastButtonsReceivedAt = DateTime.Now;
                    ButtonsMessagesReceived++;
                    return;
                case RaceWheelCan.HidState:
                    if (f.Length >= 7)
                    {
                        InputClutch = f.Data[0];
                        InputMode = f.Data[1];
                        InputActivePage = f.Data[2];
                        InputBitepoint = f.Data[3];
                        WheelVariant = f.Data[6];
                    }
                    return;
                case RaceWheelCan.DongleStatus:
                    if (f.Length >= 8)
                    {
                        var prev = LastDongleStatus;
                        LastDongleStatus = new DongleStatusSnapshot
                        {
                            Flags = f.Data[0],
                            WheelMac = MacText(f.Data, 1),
                            WheelVariant = f.Data[7],
                            DongleMac = prev?.DongleMac ?? "",
                            DongleFirmware = prev?.DongleFirmware ?? 0,
                            ReceivedAt = DateTime.Now,
                        };
                    }
                    return;
                case RaceWheelCan.DongleInfo:
                    if (f.Length >= 8)
                    {
                        var prev = LastDongleStatus ?? new DongleStatusSnapshot();
                        LastDongleStatus = new DongleStatusSnapshot
                        {
                            Flags = prev.Flags,
                            WheelMac = prev.WheelMac,
                            WheelVariant = prev.WheelVariant,
                            DongleMac = MacText(f.Data, 0),
                            DongleFirmware = f.Data[6],
                            ReceivedAt = prev.ReceivedAt == default(DateTime) ? DateTime.Now : prev.ReceivedAt,
                        };
                    }
                    return;
            }
            var hb = NodeStatus.FromHeartbeat(f);
            if (hb != null)
            {
                lock (_nodes)
                {
                    _nodes[hb.Type] = hb;
                }
            }
        }

        private static string MacText(byte[] d, int i)
        {
            return string.Join(":", d.Skip(i).Take(6).Select(b => b.ToString("X2")));
        }

        public Control GetWPFSettingsControl(PluginManager pluginManager)
        {
            return new RaceWheelSettingsControl(this);
        }

        public void End(PluginManager pluginManager)
        {
            lock (_linkLock)
            {
                try { _link?.Dispose(); } catch { /* ignore */ }
                _link = null;
            }
        }
    }

    public class DongleStatusSnapshot
    {
        public byte Flags;
        public string WheelMac = "";
        public byte WheelVariant;
        public string DongleMac = "";
        public byte DongleFirmware;
        public DateTime ReceivedAt;

        public bool Fresh => (DateTime.Now - ReceivedAt).TotalSeconds < 2;
        public bool LinkAlive => Fresh && (Flags & RaceWheelCan.DongleFlagLink) != 0;
        public bool HasWheel => (Flags & RaceWheelCan.DongleFlagPeer) != 0;
        public bool ButtonsArrive => Fresh && (Flags & RaceWheelCan.DongleFlagHid) != 0;
    }

    public class RaceWheelPluginSettings
    {
        public string ComPort = "";
        public string FirmwarePath = "";
        public double TelemetryHz = 20.0; // matches the old Custom Serial Device's "Hz" setting
        public string TelemetryScript = TelemetryScriptDefaults.Default;
    }
}
