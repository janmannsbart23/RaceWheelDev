using System;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Threading;
using Microsoft.Win32;

namespace RaceWheelConfigPlugin
{
    // Reiter "Firmware" (ab 2.0.0, Wireless CAN): Status von Dongle, Lenkrad-ESP und STM32 aus
    // Statusframes und Heartbeats, Neu koppeln, Neustart per UDS und Firmware-Update per UDS:
    //   firmware.bin (Wheel_ESP)   -> Lenkrad-ESP ueber dessen UDS-Bootloader
    //   .hex / .srec (Lenkrad-App) -> STM32 ueber den RaceWheel-UDS-Bootloader
    public class FirmwareTab : UserControl
    {
        private readonly RaceWheelPlugin _plugin;
        private readonly DispatcherTimer _timer;

        private TextBlock _dongleText;
        private TextBlock _espText;
        private TextBlock _stmText;
        private TextBox _fileBox;
        private TextBlock _fileInfoText;
        private Button _startBtn;
        private Button _cancelBtn;
        private ProgressBar _progress;
        private TextBlock _progressText;
        private TextBox _logBox;
        private Button[] _actionButtons;

        private FirmwareFile _file;
        private CancellationTokenSource _cts;
        private bool _busy;

        public FirmwareTab(RaceWheelPlugin plugin)
        {
            _plugin = plugin;
            Content = BuildUi();
            LoadFile(_plugin.FirmwarePath);

            _timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(500) };
            _timer.Tick += (s, e) => RefreshStatus();
            Loaded += (s, e) => { _timer.Start(); RefreshStatus(); };
            Unloaded += (s, e) => _timer.Stop();
        }

        private static Button MakeButton(string text, RoutedEventHandler onClick)
        {
            var b = new Button { Content = text, Padding = new Thickness(10, 4, 10, 4), Margin = new Thickness(0, 0, 8, 0) };
            b.Click += onClick;
            return b;
        }

        private static TextBlock Heading(string text)
        {
            return new TextBlock { Text = text, FontWeight = FontWeights.SemiBold, FontSize = 14, Margin = new Thickness(0, 12, 0, 6) };
        }

        private UIElement BuildUi()
        {
            var panel = new StackPanel { Margin = new Thickness(16) };

            // ---- Status ----
            panel.Children.Add(Heading("Verbindung"));
            _dongleText = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 4) };
            panel.Children.Add(_dongleText);
            _espText = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 4) };
            panel.Children.Add(_espText);
            _stmText = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 8) };
            panel.Children.Add(_stmText);

            var cmdBar = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 4) };
            _actionButtons = new[]
            {
                MakeButton("Lenkrad neu koppeln", (s, e) => OnForgetWheel()),
                MakeButton("Lenkrad-ESP neu starten", (s, e) => OnReset(RaceWheelCan.DeviceTypeEsp)),
                MakeButton("STM32 neu starten", (s, e) => OnReset(RaceWheelCan.DeviceTypeStm)),
            };
            foreach (var b in _actionButtons)
            {
                cmdBar.Children.Add(b);
            }
            panel.Children.Add(cmdBar);

            // ---- Update ----
            panel.Children.Add(Heading("Firmware-Update per UDS (Lenkrad-ESP oder STM32)"));

            var fileBar = new DockPanel { Margin = new Thickness(0, 0, 0, 4) };
            var pickBtn = MakeButton("Datei waehlen", (s, e) => OnPickFile());
            pickBtn.Margin = new Thickness(8, 0, 0, 0);
            DockPanel.SetDock(pickBtn, Dock.Right);
            fileBar.Children.Add(pickBtn);
            _fileBox = new TextBox { IsReadOnly = true, VerticalContentAlignment = VerticalAlignment.Center };
            fileBar.Children.Add(_fileBox);
            panel.Children.Add(fileBar);

            _fileInfoText = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 8) };
            panel.Children.Add(_fileInfoText);

            var runBar = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 4) };
            _startBtn = MakeButton("Update starten", (s, e) => OnStartUpdate());
            _startBtn.FontWeight = FontWeights.Bold;
            runBar.Children.Add(_startBtn);
            _cancelBtn = MakeButton("Abbrechen", (s, e) => _cts?.Cancel());
            _cancelBtn.IsEnabled = false;
            runBar.Children.Add(_cancelBtn);
            _progress = new ProgressBar { Width = 300, Height = 18, Minimum = 0, Maximum = 100, VerticalAlignment = VerticalAlignment.Center };
            runBar.Children.Add(_progress);
            panel.Children.Add(runBar);
            _progressText = new TextBlock { Foreground = Brushes.Gray, Margin = new Thickness(0, 0, 0, 8) };
            panel.Children.Add(_progressText);

            _logBox = new TextBox
            {
                IsReadOnly = true,
                Height = 220,
                TextWrapping = TextWrapping.Wrap,
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12,
            };
            panel.Children.Add(_logBox);

            panel.Children.Add(new TextBlock
            {
                Text = "Das erste Flashen (ESP-UDS-Bootloader, Wheel_ESP 2.0.0, Dongle 2.0.0) geht nur per USB, "
                     + "der STM32-Bootloader per ST-Link. Waehrend eines Updates ruht die Telemetrie.",
                Foreground = Brushes.Gray,
                TextWrapping = TextWrapping.Wrap,
                Margin = new Thickness(0, 8, 0, 0),
            });

            return new ScrollViewer { Content = panel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        }

        // ------------------------------------------------------------------------ Status
        private void RefreshStatus()
        {
            if (!_plugin.IsSerialReady)
            {
                _dongleText.Text = "Dongle: COM-Port nicht verbunden (" + _plugin.SerialStatusText + ")";
                _dongleText.Foreground = Brushes.OrangeRed;
            }
            else
            {
                var d = _plugin.LastDongleStatus;
                var dn = _plugin.GetNode(RaceWheelCan.DeviceTypeDongle);
                if (d == null || !d.Fresh)
                {
                    _dongleText.Text = "Dongle: keine Statusmeldung - Firmware 2.0.0 (SLCAN) auf dem Dongle?";
                    _dongleText.Foreground = Brushes.OrangeRed;
                }
                else
                {
                    string wheel = d.LinkAlive
                        ? "Lenkrad verbunden (" + d.WheelMac + (d.WheelVariant != 0 ? ", " + RaceWheelCan.VariantName(d.WheelVariant) : "") + ")"
                        : d.HasWheel ? "Lenkrad " + d.WheelMac + " meldet sich nicht" : "noch kein Lenkrad gekoppelt";
                    _dongleText.Text = "Dongle " + (dn != null && dn.Alive ? dn.Version : d.DongleFirmware + ".x") + " (" + d.DongleMac + "): " + wheel
                        + (d.LinkAlive && !d.ButtonsArrive ? " - keine Tasten-Frames (Lenkrad-ESP im Bootloader?)" : "");
                    _dongleText.Foreground = d.LinkAlive ? Brushes.LightGreen : Brushes.Orange;
                }
            }
            SetNodeText(_espText, "Lenkrad-ESP (0x11440601)", _plugin.GetNode(RaceWheelCan.DeviceTypeEsp));
            SetNodeText(_stmText, "Lenkrad-STM32 (0x11440501)", _plugin.GetNode(RaceWheelCan.DeviceTypeStm));
            UpdateButtons();
        }

        private static void SetNodeText(TextBlock t, string name, NodeStatus n)
        {
            if (n == null)
            {
                t.Text = name + ": noch kein Heartbeat";
                t.Foreground = Brushes.Gray;
                return;
            }
            t.Text = name + ": " + n.Describe() + (n.Alive ? "" : " (zuletzt " + n.LastSeen.ToString("HH:mm:ss") + ")");
            t.Foreground = !n.Alive ? Brushes.Gray : n.InBootloader ? Brushes.Orange : Brushes.LightGreen;
        }

        private void UpdateButtons()
        {
            bool ready = _plugin.IsSerialReady && !_busy;
            foreach (var b in _actionButtons)
            {
                b.IsEnabled = ready;
            }
            _startBtn.IsEnabled = ready && _file != null && _file.IsValid;
            _cancelBtn.IsEnabled = _busy;
        }

        // ------------------------------------------------------------------------ Aktionen
        private void OnForgetWheel()
        {
            Log(_plugin.ForgetWheel()
                ? "Dongle: Lenkrad vergessen - das naechste Lenkrad, das sich meldet, wird gekoppelt."
                : "Dongle nicht verbunden.");
        }

        private void OnReset(byte type)
        {
            RunBusy("Neustart " + RaceWheelCan.DeviceName(type), ct =>
            {
                var uds = _plugin.CreateUdsClient(type);
                if (uds == null)
                {
                    throw new UdsException("Dongle nicht verbunden");
                }
                using (uds)
                {
                    uds.EcuReset(0x01);
                }
                Log(RaceWheelCan.DeviceName(type) + " startet neu.");
            });
        }

        private void OnPickFile()
        {
            var dialog = new OpenFileDialog
            {
                Title = "Firmware waehlen",
                Filter = "Firmware (firmware.bin, *.hex, *.srec)|*.bin;*.hex;*.ihex;*.srec;*.s19;*.s28;*.s37;*.mot|Alle Dateien|*.*",
            };
            if (!string.IsNullOrEmpty(_plugin.FirmwarePath))
            {
                try { dialog.InitialDirectory = System.IO.Path.GetDirectoryName(_plugin.FirmwarePath); } catch { /* ignore */ }
            }
            if (dialog.ShowDialog() == true)
            {
                _plugin.SetFirmwarePath(dialog.FileName);
                LoadFile(dialog.FileName);
            }
        }

        private void LoadFile(string path)
        {
            _fileBox.Text = path ?? "";
            if (string.IsNullOrWhiteSpace(path))
            {
                _file = null;
                _fileInfoText.Text = "Keine Datei gewaehlt.";
                _fileInfoText.Foreground = Brushes.Gray;
            }
            else
            {
                _file = FirmwareFile.Load(path);
                _fileInfoText.Text = _file.Describe();
                _fileInfoText.Foreground = _file.IsValid ? Brushes.LightGreen : Brushes.OrangeRed;
            }
            UpdateButtons();
        }

        private void OnStartUpdate()
        {
            // Datei frisch laden (koennte neu gebaut worden sein)
            LoadFile(_fileBox.Text);
            var fw = _file;
            if (fw == null || !fw.IsValid)
            {
                return;
            }
            if (fw.TargetType == RaceWheelCan.DeviceTypeEsp && fw.WheelName != null)
            {
                int variant = _plugin.WheelVariant;
                string connected = variant != 0 ? RaceWheelCan.VariantName(variant) : null;
                if (connected != null && !string.Equals(connected, fw.WheelName, StringComparison.OrdinalIgnoreCase))
                {
                    var answer = MessageBox.Show("Die Datei ist fuer " + fw.WheelName + ", verbunden ist " + connected + ". Trotzdem flashen?",
                        "RaceWheel Firmware", MessageBoxButton.YesNo, MessageBoxImage.Warning);
                    if (answer != MessageBoxResult.Yes)
                    {
                        return;
                    }
                }
            }
            _progress.Value = 0;
            RunBusy("Update " + RaceWheelCan.DeviceName(fw.TargetType), ct =>
            {
                _plugin.FlashFirmware(fw, Log, (done, total, text) => Dispatcher.BeginInvoke(new Action(() =>
                {
                    _progress.Value = total > 0 ? 100.0 * done / total : 0;
                    _progressText.Text = text;
                })), ct);
                Log("Update erfolgreich. Das Geraet startet die neue Firmware.");
            });
        }

        private void RunBusy(string what, Action<CancellationToken> work)
        {
            if (_busy)
            {
                return;
            }
            _busy = true;
            _cts = new CancellationTokenSource();
            var ct = _cts.Token;
            UpdateButtons();
            Log(what + " ...");
            Task.Run(() =>
            {
                try
                {
                    work(ct);
                }
                catch (OperationCanceledException)
                {
                    Log("Abgebrochen.");
                }
                catch (Exception ex)
                {
                    Log("FEHLER: " + ex.Message);
                }
                finally
                {
                    Dispatcher.BeginInvoke(new Action(() =>
                    {
                        _busy = false;
                        UpdateButtons();
                    }));
                }
            });
        }

        private void Log(string msg)
        {
            string line = DateTime.Now.ToString("HH:mm:ss") + "  " + msg + Environment.NewLine;
            Dispatcher.BeginInvoke(new Action(() =>
            {
                _logBox.AppendText(line);
                _logBox.ScrollToEnd();
            }));
            SimHub.Logging.Current.Info("[RaceWheel] " + msg);
        }
    }
}
