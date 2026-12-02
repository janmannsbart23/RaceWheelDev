using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using System.Windows.Threading;
using Microsoft.Win32;

namespace RaceWheelConfigPlugin
{
    // The whole RaceWheel Configurator UI, built in code (no XAML) directly inside SimHub's
    // plugin settings page: pick a photo, drag markers onto the real buttons, pick a color per
    // marker, push to the wheel - all in-process now, no separate app/IPC.
    public class RaceWheelSettingsControl : UserControl
    {
        private const double PhotoBoxWidth = 640;
        private const double PhotoBoxHeight = 400;

        private readonly RaceWheelPlugin _plugin;

        private WheelProfile _profile;
        private RaceWheelProject _project;

        private ComboBox _wheelSelect;
        private ComboBox _portSelect;
        private TextBox _hzTextBox;
        private Button _addMarkerBtn;
        private TextBlock _statusText;
        private Image _photoImage;
        private TextBlock _photoPlaceholder;
        private Canvas _markerCanvas;
        private StackPanel _slotListPanel;

        private TextBlock _serialStatusText;
        private TextBlock _simHubDataText;
        private TextBlock _telemetryText;
        private TextBlock _pushText;
        private DispatcherTimer _footerTimer;
        private DispatcherTimer _inputStatusTimer;

        private TextBox _scriptTextBox;
        private TextBlock _scriptStatusText;

        private readonly Border[] _buttonIndicators = new Border[64];
        private TextBlock _inputInfoText;
        private TextBlock _diagnosticsText;
        private TextBlock _encoderDecodeText;

        private static readonly string[] ModeNames =
        {
            "DRIVE_SETTINGS", "ENGINE_SETTINGS", "VIEW_SETTINGS", "EXT_SETTINGS", "TBD1", "TBD2", "PAGE", "ESP_NOW",
        };

        private int _draggingSlotId = -1;
        private bool _loadingWheel;

        public RaceWheelSettingsControl(RaceWheelPlugin plugin)
        {
            _plugin = plugin;
            try
            {
                Content = BuildUi();
                LoadWheel(WheelProfiles.All[0].WheelId);

                _footerTimer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) };
                _footerTimer.Tick += (s, e) => RefreshFooter();
                _footerTimer.Start();
                Unloaded += (s, e) => _footerTimer.Stop();
                RefreshFooter();

                // Faster than the footer timer - a 1s poll would look laggy for live button presses.
                _inputStatusTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(100) };
                _inputStatusTimer.Tick += (s, e) => RefreshInputStatus();
                _inputStatusTimer.Start();
                Unloaded += (s, e) => _inputStatusTimer.Stop();
                RefreshInputStatus();
            }
            catch (Exception ex)
            {
                // SimHub's own "Plugin error" dialog only says "see logs for details" and gives
                // no way to find those logs - show the real exception right here instead.
                SimHub.Logging.Current.Error("[RaceWheel] Fehler beim Aufbau der Einstellungsseite: " + ex);
                Content = new TextBlock
                {
                    Text = "Fehler beim Aufbau der RaceWheel-Config-Seite:\n\n" + ex,
                    Foreground = Brushes.OrangeRed,
                    Margin = new Thickness(20),
                    TextWrapping = TextWrapping.Wrap,
                };
            }
        }

        private UIElement BuildUi()
        {
            var root = new DockPanel { LastChildFill = true };

            // ---- Toolbar ----
            var toolbar = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(12) };
            DockPanel.SetDock(toolbar, Dock.Top);

            _wheelSelect = new ComboBox { Width = 180, Margin = new Thickness(0, 0, 8, 0) };
            foreach (var p in WheelProfiles.All)
            {
                _wheelSelect.Items.Add(new ComboBoxItem { Content = p.Name, Tag = p.WheelId });
            }
            _wheelSelect.SelectionChanged += (s, e) =>
            {
                if (_wheelSelect.SelectedItem is ComboBoxItem item)
                {
                    LoadWheel((string)item.Tag);
                }
            };
            toolbar.Children.Add(_wheelSelect);

            var pickPhotoBtn = new Button { Content = "Foto waehlen", Padding = new Thickness(10, 4, 10, 4), Margin = new Thickness(0, 0, 8, 0) };
            pickPhotoBtn.Click += (s, e) => OnPickPhoto();
            toolbar.Children.Add(pickPhotoBtn);

            _addMarkerBtn = new Button { Content = "+ Marker", Padding = new Thickness(10, 4, 10, 4), Margin = new Thickness(0, 0, 8, 0) };
            _addMarkerBtn.Click += (s, e) => OnAddMarker();
            toolbar.Children.Add(_addMarkerBtn);

            var pushBtn = new Button { Content = "Push to Wheel", Padding = new Thickness(10, 4, 10, 4), Margin = new Thickness(0, 0, 8, 0), FontWeight = FontWeights.Bold };
            pushBtn.Click += (s, e) => OnPush();
            toolbar.Children.Add(pushBtn);

            _statusText = new TextBlock { VerticalAlignment = VerticalAlignment.Center, Foreground = Brushes.Gray };
            toolbar.Children.Add(_statusText);

            DockPanel.SetDock(toolbar, Dock.Top);
            root.Children.Add(toolbar);

            // ---- Serial port bar ----
            var portBar = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(12, 0, 12, 12) };
            portBar.Children.Add(new TextBlock { Text = "Serieller Port:", VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 8, 0) });

            _portSelect = new ComboBox { Width = 140, IsEditable = true, Margin = new Thickness(0, 0, 8, 0) };
            _portSelect.SelectionChanged += (s, e) =>
            {
                // An editable ComboBox raises SelectionChanged not just from a genuine user
                // pick but also from PopulatePortList() setting .Text to a value that happens
                // to match an existing item (e.g. on every page load) - skip the reconnect/
                // footer-refresh when the port hasn't actually changed.
                if (_portSelect.SelectedItem is string port && port != _plugin.ComPort)
                {
                    _plugin.SetComPort(port);
                    RefreshFooter();
                }
            };
            portBar.Children.Add(_portSelect);

            var refreshPortsBtn = new Button { Content = "Aktualisieren", Padding = new Thickness(10, 4, 10, 4) };
            refreshPortsBtn.Click += (s, e) => PopulatePortList();
            portBar.Children.Add(refreshPortsBtn);

            var applyPortBtn = new Button { Content = "Uebernehmen", Padding = new Thickness(10, 4, 10, 4), Margin = new Thickness(8, 0, 0, 0) };
            applyPortBtn.Click += (s, e) =>
            {
                var text = _portSelect.Text;
                if (!string.IsNullOrWhiteSpace(text))
                {
                    _plugin.SetComPort(text.Trim());
                    RefreshFooter();
                }
            };
            portBar.Children.Add(applyPortBtn);

            portBar.Children.Add(new TextBlock { Text = "Telemetrie-Rate (Hz):", VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(24, 0, 8, 0) });
            _hzTextBox = new TextBox { Text = _plugin.TelemetryHz.ToString("0.#"), Width = 50, Margin = new Thickness(0, 0, 8, 0) };
            portBar.Children.Add(_hzTextBox);

            var applyHzBtn = new Button { Content = "Uebernehmen", Padding = new Thickness(10, 4, 10, 4) };
            applyHzBtn.Click += (s, e) =>
            {
                if (double.TryParse(_hzTextBox.Text, out var hz) && hz > 0)
                {
                    _plugin.SetTelemetryHz(hz);
                }
                else
                {
                    _hzTextBox.Text = _plugin.TelemetryHz.ToString("0.#");
                }
            };
            portBar.Children.Add(applyHzBtn);

            DockPanel.SetDock(portBar, Dock.Top);
            root.Children.Add(portBar);

            // ---- Footer (plugin health) ----
            var footer = BuildFooter();
            DockPanel.SetDock(footer, Dock.Bottom);
            root.Children.Add(footer);

            // ---- Main content: photo (left) + slot list (right) ----
            var mainGrid = new Grid { Margin = new Thickness(12, 0, 12, 12) };
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

            var photoBox = new Grid
            {
                Width = PhotoBoxWidth,
                Height = PhotoBoxHeight,
                Background = new SolidColorBrush(Color.FromRgb(0x10, 0x11, 0x14)),
                ClipToBounds = true,
            };

            _photoPlaceholder = new TextBlock
            {
                Text = "Kein Foto ausgewaehlt",
                Foreground = Brushes.Gray,
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center,
            };
            photoBox.Children.Add(_photoPlaceholder);

            _photoImage = new Image { Stretch = Stretch.Uniform, Visibility = Visibility.Collapsed };
            photoBox.Children.Add(_photoImage);

            _markerCanvas = new Canvas { Background = Brushes.Transparent, Width = PhotoBoxWidth, Height = PhotoBoxHeight };
            _markerCanvas.MouseMove += OnCanvasMouseMove;
            _markerCanvas.MouseLeftButtonUp += OnCanvasMouseUp;
            photoBox.Children.Add(_markerCanvas);

            Grid.SetColumn(photoBox, 0);
            mainGrid.Children.Add(photoBox);

            _slotListPanel = new StackPanel { Margin = new Thickness(16, 0, 0, 0) };
            var scroller = new ScrollViewer { Content = _slotListPanel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
            Grid.SetColumn(scroller, 1);
            mainGrid.Children.Add(scroller);

            // ---- Tabs: LED colors / telemetry script / live input status / firmware ----
            var tabs = new TabControl();
            tabs.Items.Add(new TabItem { Header = "LED-Farben", Content = mainGrid });
            tabs.Items.Add(new TabItem { Header = "Telemetrie-Skript", Content = BuildScriptTab() });
            tabs.Items.Add(new TabItem { Header = "Eingabe-Status", Content = BuildInputStatusTab() });
            tabs.Items.Add(new TabItem { Header = "Firmware", Content = new FirmwareTab(_plugin) });
            root.Children.Add(tabs);

            // Runs last, once every field it (and RefreshFooter, via the port
            // SelectionChanged handler) might touch has actually been built.
            PopulatePortList();
            return root;
        }

        private UIElement BuildScriptTab()
        {
            var panel = new DockPanel();

            var buttonBar = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(12) };

            var saveBtn = new Button { Content = "Speichern & Anwenden", Padding = new Thickness(10, 4, 10, 4), Margin = new Thickness(0, 0, 8, 0) };
            saveBtn.Click += (s, e) => OnSaveScript();
            buttonBar.Children.Add(saveBtn);

            var resetBtn = new Button { Content = "Auf Standard zuruecksetzen", Padding = new Thickness(10, 4, 10, 4) };
            resetBtn.Click += (s, e) => OnResetScript();
            buttonBar.Children.Add(resetBtn);

            _scriptStatusText = new TextBlock { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(12, 0, 0, 0), Foreground = Brushes.Gray };
            buttonBar.Children.Add(_scriptStatusText);

            DockPanel.SetDock(buttonBar, Dock.Top);
            panel.Children.Add(buttonBar);

            _scriptTextBox = new TextBox
            {
                Text = _plugin.TelemetryScript,
                AcceptsReturn = true,
                AcceptsTab = true,
                TextWrapping = TextWrapping.NoWrap,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Auto,
                Margin = new Thickness(12, 0, 12, 12),
            };
            panel.Children.Add(_scriptTextBox);

            return panel;
        }

        private void OnSaveScript()
        {
            _plugin.SetTelemetryScript(_scriptTextBox.Text);
            _scriptStatusText.Text = "Gespeichert.";
            _scriptStatusText.Foreground = Brushes.Gray;
        }

        private void OnResetScript()
        {
            _scriptTextBox.Text = TelemetryScriptDefaults.Default;
            _plugin.SetTelemetryScript(_scriptTextBox.Text);
            _scriptStatusText.Text = "Auf Standard zuruckgesetzt.";
            _scriptStatusText.Foreground = Brushes.Gray;
        }

        // Live view of what used to be the Bluetooth gamepad: every raw button 1-64 (pressed =
        // green), plus a decoded readout of the mode-dependent VARI_LEFT/VARI_RIGHT encoders -
        // Windows/games only ever see "Button 11", this is where you see WHICH of the ~60
        // possible paged actions that currently means.
        private UIElement BuildInputStatusTab()
        {
            var panel = new StackPanel { Margin = new Thickness(16) };

            _inputInfoText = new TextBlock { Margin = new Thickness(0, 0, 0, 6), FontWeight = FontWeights.SemiBold };
            panel.Children.Add(_inputInfoText);

            _diagnosticsText = new TextBlock { Margin = new Thickness(0, 0, 0, 12), Foreground = Brushes.Gray, TextWrapping = TextWrapping.Wrap };
            panel.Children.Add(_diagnosticsText);

            _encoderDecodeText = new TextBlock { Margin = new Thickness(0, 0, 0, 16), TextWrapping = TextWrapping.Wrap };
            panel.Children.Add(_encoderDecodeText);

            panel.Children.Add(new TextBlock { Text = "Alle Buttons (1-64):", FontWeight = FontWeights.SemiBold, Margin = new Thickness(0, 0, 0, 6) });

            var grid = new UniformGrid { Columns = 8, Rows = 8, HorizontalAlignment = HorizontalAlignment.Left };
            for (int i = 0; i < 64; i++)
            {
                var border = new Border
                {
                    Width = 36,
                    Height = 28,
                    Margin = new Thickness(2),
                    Background = Brushes.DimGray,
                    BorderBrush = Brushes.Gray,
                    BorderThickness = new Thickness(1),
                    Child = new TextBlock
                    {
                        Text = (i + 1).ToString(),
                        Foreground = Brushes.White,
                        HorizontalAlignment = HorizontalAlignment.Center,
                        VerticalAlignment = VerticalAlignment.Center,
                        FontSize = 11,
                    },
                };
                _buttonIndicators[i] = border;
                grid.Children.Add(border);
            }
            panel.Children.Add(grid);

            return new ScrollViewer { Content = panel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        }

        private void RefreshInputStatus()
        {
            ulong mask = _plugin.ButtonMask;
            for (int i = 0; i < 64; i++)
            {
                bool pressed = (mask & (1UL << i)) != 0;
                _buttonIndicators[i].Background = pressed ? Brushes.LimeGreen : Brushes.DimGray;
            }

            // Keeps the red "pressed" rings on the LED-Farben tab's markers live too - cheap
            // enough to just rebuild every tick (100ms) regardless of which tab is visible.
            RenderMarkers();

            int mode = _plugin.InputMode;
            string modeName = mode >= 0 && mode < ModeNames.Length ? ModeNames[mode] : mode.ToString();

            _inputInfoText.Text = $"Modus: {modeName}  |  Kupplung: {_plugin.InputClutch}  |  ActivePage: {_plugin.InputActivePage}  |  Bitepoint: {_plugin.InputBitepoint}"
                + (_plugin.LastButtonsReceivedAt.HasValue ? $"  |  zuletzt {_plugin.LastButtonsReceivedAt:HH:mm:ss}" : "  |  noch keine Daten empfangen");

            _diagnosticsText.Text =
                $"CAN-Frames vom Dongle (SLCAN): {_plugin.SerialLinesReceived}  |  Davon Tasten-Frames (0x220): {_plugin.ButtonsMessagesReceived}\n"
                + $"Letztes Frame: {_plugin.LastRawSerialLine}";

            string variLeftDesc;
            string variRightDesc;
            if (mode == 6) // eMultiSwitch::PAGE
            {
                variLeftDesc = $"VARI_LEFT: Page-Modus -> steuert ActivePage ({_plugin.InputActivePage})";
                variRightDesc = $"VARI_RIGHT: Page-Modus -> steuert Bitepoint ({_plugin.InputBitepoint})";
            }
            else
            {
                int leftBase = 11 + mode * 2;
                int rightBase = 27 + mode * 2;
                variLeftDesc = $"VARI_LEFT (Modus {modeName}): Button {leftBase}/{leftBase + 1}";
                variRightDesc = $"VARI_RIGHT (Modus {modeName}): Button {rightBase}/{rightBase + 1}";
            }

            _encoderDecodeText.Text =
                "TOP_LEFT: Button 11/12   TOP_RIGHT: Button 27/28   MID_LEFT: Button 5/6   MID_RIGHT: Button 7/8\n"
                + variLeftDesc + "   " + variRightDesc + "\n"
                + "Encoder-Taster: Button 43/44/45 (nur Lenkraeder, deren STM32 sie sendet, z.B. AdvancedGT3)";
        }

        private UIElement BuildFooter()
        {
            var panel = new StackPanel { Margin = new Thickness(12, 6, 12, 6), Orientation = Orientation.Horizontal };

            _serialStatusText = new TextBlock { Margin = new Thickness(0, 0, 24, 0) };
            _simHubDataText = new TextBlock { Margin = new Thickness(0, 0, 24, 0) };
            _telemetryText = new TextBlock { Margin = new Thickness(0, 0, 24, 0) };
            _pushText = new TextBlock();

            panel.Children.Add(_serialStatusText);
            panel.Children.Add(_simHubDataText);
            panel.Children.Add(_telemetryText);
            panel.Children.Add(_pushText);
            return new Border { BorderBrush = Brushes.DimGray, BorderThickness = new Thickness(0, 1, 0, 0), Child = panel };
        }

        // Populates the port dropdown without disturbing the currently-open connection:
        // sets .Text (not .SelectedItem), which does NOT raise SelectionChanged on an
        // editable ComboBox - otherwise every refresh would needlessly close/reopen the port.
        private void PopulatePortList()
        {
            var current = _plugin.ComPort;
            var ports = RaceWheelPlugin.GetAvailablePorts();

            _portSelect.Items.Clear();
            foreach (var p in ports)
            {
                _portSelect.Items.Add(p);
            }
            if (!string.IsNullOrEmpty(current) && !ports.Contains(current))
            {
                _portSelect.Items.Insert(0, current);
            }
            _portSelect.Text = current;
        }

        private void RefreshFooter()
        {
            _serialStatusText.Text = "Serieller Port: " + _plugin.SerialStatusText;
            _simHubDataText.Text = "SimHub-Daten: " + (_plugin.SimHubDataAvailable ? "verfuegbar" : "keine Daten");
            _simHubDataText.Foreground = _plugin.SimHubDataAvailable ? Brushes.LightGreen : Brushes.Gray;
            _telemetryText.Text = "Telemetrie gesendet: " + _plugin.TelemetryMessagesSent
                + (_plugin.LastTelemetrySentAt.HasValue ? $" (zuletzt {_plugin.LastTelemetrySentAt:HH:mm:ss})" : "");
            _pushText.Text = "Config-Pushes: " + _plugin.ConfigPushesSent
                + (_plugin.LastConfigPushAt.HasValue ? $" (zuletzt {_plugin.LastConfigPushAt:HH:mm:ss})" : "");

            if (!string.IsNullOrEmpty(_plugin.LastScriptError))
            {
                _scriptStatusText.Text = "Skript-Fehler: " + _plugin.LastScriptError;
                _scriptStatusText.Foreground = Brushes.OrangeRed;
            }
        }

        // ---------------------------------------------------------------- wheel/project state

        private List<WheelSlot> ActiveSlots()
        {
            return _profile.Freeform ? _project.FreeformSlots : _profile.Slots;
        }

        private void LoadWheel(string wheelId)
        {
            // Setting _wheelSelect.SelectedItem below raises SelectionChanged, whose handler
            // calls LoadWheel again for the same wheelId - this guard makes that a no-op
            // instead of redundantly (and confusingly) rebuilding everything twice.
            if (_loadingWheel) return;
            _loadingWheel = true;
            try
            {
                _profile = WheelProfiles.All.First(p => p.WheelId == wheelId);
                foreach (ComboBoxItem item in _wheelSelect.Items)
                {
                    if ((string)item.Tag == wheelId) _wheelSelect.SelectedItem = item;
                }

                _project = _plugin.LoadProject(wheelId);
                _addMarkerBtn.Visibility = _profile.Freeform ? Visibility.Visible : Visibility.Collapsed;

                LoadPhoto();
                RenderMarkers();
                RenderSlotList();
                SetStatus("", false);
            }
            finally
            {
                _loadingWheel = false;
            }
        }

        private void SaveProject()
        {
            _plugin.SaveProject(_profile.WheelId, _project);
        }

        private void SetStatus(string text, bool isError)
        {
            _statusText.Text = text;
            _statusText.Foreground = isError ? Brushes.OrangeRed : Brushes.Gray;
        }

        // ---------------------------------------------------------------------------- photo

        private void LoadPhoto()
        {
            ImageSource source = null;
            if (!string.IsNullOrEmpty(_project.PhotoPath) && File.Exists(_project.PhotoPath))
            {
                try
                {
                    var bmp = new BitmapImage();
                    bmp.BeginInit();
                    bmp.CacheOption = BitmapCacheOption.OnLoad;
                    bmp.UriSource = new Uri(_project.PhotoPath, UriKind.Absolute);
                    bmp.EndInit();
                    source = bmp;
                }
                catch (Exception ex)
                {
                    SimHub.Logging.Current.Error("[RaceWheel] Konnte Foto nicht laden: " + ex.Message);
                }
            }
            else if (!string.IsNullOrEmpty(_profile.DefaultImageResourceSuffix))
            {
                source = LoadEmbeddedImage(_profile.DefaultImageResourceSuffix);
            }

            _photoImage.Source = source;
            _photoImage.Visibility = source != null ? Visibility.Visible : Visibility.Collapsed;
            _photoPlaceholder.Visibility = source != null ? Visibility.Collapsed : Visibility.Visible;
        }

        private static ImageSource LoadEmbeddedImage(string filenameSuffix)
        {
            var assembly = Assembly.GetExecutingAssembly();
            var resourceName = assembly.GetManifestResourceNames().FirstOrDefault(n => n.EndsWith(filenameSuffix, StringComparison.OrdinalIgnoreCase));
            if (resourceName == null) return null;

            using (var stream = assembly.GetManifestResourceStream(resourceName))
            {
                if (stream == null) return null;
                var bmp = new BitmapImage();
                bmp.BeginInit();
                bmp.CacheOption = BitmapCacheOption.OnLoad;
                bmp.StreamSource = stream;
                bmp.EndInit();
                return bmp;
            }
        }

        private void OnPickPhoto()
        {
            var dialog = new OpenFileDialog
            {
                Title = "Lenkrad-Foto waehlen",
                Filter = "Bilder|*.png;*.jpg;*.jpeg;*.webp;*.bmp",
            };
            if (dialog.ShowDialog() == true)
            {
                _project.PhotoPath = dialog.FileName;
                LoadPhoto();
                SaveProject();
            }
        }

        // -------------------------------------------------------------------------- markers

        private MarkerState GetOrCreateMarker(int slotId, int fallbackIndex)
        {
            if (!_project.Markers.TryGetValue(slotId, out var marker))
            {
                marker = new MarkerState
                {
                    X = 30 + (fallbackIndex % 5) * 90,
                    Y = 30 + (fallbackIndex / 5) * 90,
                };
                _project.Markers[slotId] = marker;
            }
            return marker;
        }

        private void RenderMarkers()
        {
            _markerCanvas.Children.Clear();
            var slots = ActiveSlots();
            for (int i = 0; i < slots.Count; i++)
            {
                var slot = slots[i];
                var marker = GetOrCreateMarker(slot.Id, i);

                // Red "pressed" ring, drawn behind the color marker, only if the user has
                // assigned a button to watch (WatchButtonId > 0) AND that button is currently
                // pressed - see MarkerState.WatchButtonId for why there's no automatic mapping.
                bool isPressed = marker.WatchButtonId > 0
                    && (_plugin.ButtonMask & (1UL << (marker.WatchButtonId - 1))) != 0;
                if (isPressed)
                {
                    var ring = new Ellipse
                    {
                        Width = 34,
                        Height = 34,
                        Stroke = Brushes.Red,
                        StrokeThickness = 3,
                        IsHitTestVisible = false,
                    };
                    Canvas.SetLeft(ring, marker.X - ring.Width / 2);
                    Canvas.SetTop(ring, marker.Y - ring.Height / 2);
                    _markerCanvas.Children.Add(ring);
                }

                var ellipse = new Ellipse
                {
                    Width = 24,
                    Height = 24,
                    Stroke = Brushes.White,
                    StrokeThickness = 2,
                    Fill = marker.HasColor
                        ? new SolidColorBrush(Color.FromRgb(marker.R, marker.G, marker.B))
                        : new SolidColorBrush(Color.FromRgb(0x66, 0x66, 0x66)),
                    Cursor = Cursors.SizeAll,
                    ToolTip = marker.WatchButtonId > 0 ? $"{slot.Label} (Button {marker.WatchButtonId})" : slot.Label,
                };
                Canvas.SetLeft(ellipse, marker.X - ellipse.Width / 2);
                Canvas.SetTop(ellipse, marker.Y - ellipse.Height / 2);

                int slotId = slot.Id;
                ellipse.MouseLeftButtonDown += (s, e) =>
                {
                    _draggingSlotId = slotId;
                    // Capture on the canvas, NOT the ellipse - RenderMarkers() rebuilds every
                    // ellipse from scratch on each MouseMove below, which would destroy the
                    // captured element (and silently end the drag) if capture were on it.
                    _markerCanvas.CaptureMouse();
                    e.Handled = true;
                };
                _markerCanvas.Children.Add(ellipse);

                var label = new TextBlock
                {
                    Text = slot.Id.ToString(),
                    Foreground = Brushes.White,
                    FontSize = 10,
                    FontWeight = FontWeights.Bold,
                    IsHitTestVisible = false,
                };
                Canvas.SetLeft(label, marker.X - 5);
                Canvas.SetTop(label, marker.Y - 7);
                _markerCanvas.Children.Add(label);
            }
        }

        private void OnCanvasMouseMove(object sender, MouseEventArgs e)
        {
            if (_draggingSlotId < 0) return;
            if (!_project.Markers.TryGetValue(_draggingSlotId, out var marker)) return;

            var pos = e.GetPosition(_markerCanvas);
            marker.X = Math.Min(PhotoBoxWidth, Math.Max(0, pos.X));
            marker.Y = Math.Min(PhotoBoxHeight, Math.Max(0, pos.Y));
            RenderMarkers();
        }

        private void OnCanvasMouseUp(object sender, MouseButtonEventArgs e)
        {
            if (_draggingSlotId < 0) return;
            _draggingSlotId = -1;
            _markerCanvas.ReleaseMouseCapture();
            SaveProject();
        }

        private void OnAddMarker()
        {
            int id = _project.NextFreeformId++;
            _project.FreeformSlots.Add(new WheelSlot(id, $"Neuer Marker {id + 1}"));
            _project.Markers[id] = new MarkerState { X = PhotoBoxWidth / 2, Y = PhotoBoxHeight / 2 };
            RenderMarkers();
            RenderSlotList();
            SaveProject();
        }

        private void OnRemoveMarker(int slotId)
        {
            _project.FreeformSlots.RemoveAll(s => s.Id == slotId);
            _project.Markers.Remove(slotId);
            RenderMarkers();
            RenderSlotList();
            SaveProject();
        }

        // ------------------------------------------------------------------------ slot list

        private void RenderSlotList()
        {
            _slotListPanel.Children.Clear();
            var slots = ActiveSlots();
            foreach (var slot in slots)
            {
                var marker = GetOrCreateMarker(slot.Id, 0);

                var row = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 4, 0, 4) };

                var swatch = new Border
                {
                    Width = 22,
                    Height = 22,
                    Margin = new Thickness(0, 0, 8, 0),
                    BorderBrush = Brushes.Gray,
                    BorderThickness = new Thickness(1),
                    Background = marker.HasColor
                        ? new SolidColorBrush(Color.FromRgb(marker.R, marker.G, marker.B))
                        : Brushes.Transparent,
                    Cursor = Cursors.Hand,
                };
                int slotId = slot.Id;
                swatch.MouseLeftButtonDown += (s, e) => OnPickColor(slotId);
                row.Children.Add(swatch);

                if (_profile.Freeform)
                {
                    var textBox = new TextBox { Text = slot.Label, Width = 160, Margin = new Thickness(0, 0, 8, 0) };
                    textBox.LostFocus += (s, e) =>
                    {
                        slot.Label = textBox.Text;
                        RenderMarkers();
                        SaveProject();
                    };
                    row.Children.Add(textBox);

                    var removeBtn = new Button { Content = "x", Padding = new Thickness(6, 0, 6, 0) };
                    removeBtn.Click += (s, e) => OnRemoveMarker(slotId);
                    row.Children.Add(removeBtn);
                }
                else
                {
                    row.Children.Add(new TextBlock
                    {
                        Text = $"{slot.Id} - {slot.Label}",
                        VerticalAlignment = VerticalAlignment.Center,
                        Width = 200,
                    });
                }

                // Which raw gamepad button (if any) this marker should show a red "pressed"
                // ring for - see MarkerState.WatchButtonId. Empty/0 = no ring ever.
                row.Children.Add(new TextBlock { Text = "Button:", VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(8, 0, 4, 0) });
                var watchBox = new TextBox
                {
                    Text = marker.WatchButtonId > 0 ? marker.WatchButtonId.ToString() : "",
                    Width = 36,
                    ToolTip = "Nummer des Gamepad-Buttons (1-60), der bei Druck einen roten Ring um diesen Marker zeigt. Leer = kein Button zugeordnet.",
                };
                watchBox.LostFocus += (s, e) =>
                {
                    if (int.TryParse(watchBox.Text, out var buttonId) && buttonId >= 1 && buttonId <= 60)
                    {
                        marker.WatchButtonId = buttonId;
                    }
                    else
                    {
                        marker.WatchButtonId = 0;
                        watchBox.Text = "";
                    }
                    RenderMarkers();
                    SaveProject();
                };
                row.Children.Add(watchBox);

                _slotListPanel.Children.Add(row);
            }
        }

        private void OnPickColor(int slotId)
        {
            var marker = GetOrCreateMarker(slotId, 0);
            var dialog = new System.Windows.Forms.ColorDialog();
            if (marker.HasColor)
            {
                dialog.Color = System.Drawing.Color.FromArgb(marker.R, marker.G, marker.B);
            }

            if (dialog.ShowDialog() == System.Windows.Forms.DialogResult.OK)
            {
                marker.HasColor = true;
                marker.R = dialog.Color.R;
                marker.G = dialog.Color.G;
                marker.B = dialog.Color.B;
                RenderMarkers();
                RenderSlotList();
                SaveProject();
            }
        }

        // ---------------------------------------------------------------------------- push

        private void OnPush()
        {
            if (_profile.Freeform)
            {
                SetStatus($"{_profile.Name} ist noch nicht an die Firmware angebunden - nur Planung.", true);
                return;
            }

            var slots = _project.Markers
                .Where(kv => kv.Value.HasColor)
                .Select(kv => new LedSlotColor { SlotId = kv.Key, R = kv.Value.R, G = kv.Value.G, B = kv.Value.B })
                .ToList();

            if (slots.Count == 0)
            {
                SetStatus("Keine Farben gesetzt - erst mindestens eine Taste einfaerben.", true);
                return;
            }

            _plugin.PushConfig(slots);
            SetStatus($"{slots.Count} Farbe(n) gesendet.", false);
        }
    }
}
