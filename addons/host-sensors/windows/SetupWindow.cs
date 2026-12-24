// The window of NanoKVM OS Agent (setup.xaml): a double click on the setup, and
// what nanokvm-agent.exe shows with this program: the question whether to allow
// a NanoKVM, and that it runs when the user opens it. In the language of Windows and in its light or dark colours.
using Microsoft.Win32;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace NanoKvmSensors
{
    internal static partial class Program
    {
        // Setup shows what is installed and offers what fits: install, update
        // an older agent, remove. It needs administrator rights and asks
        // Windows for them.
        private static int Setup()
        {
            if (!HasDesktop()) return SetupInConsole();
            FreeOwnConsole();
            if (!IsElevated())
            {
                try
                {
                    Process.Start(new ProcessStartInfo(OwnPath(), "setup") { UseShellExecute = true, Verb = "runas" });
                    return 0;
                }
                catch (System.ComponentModel.Win32Exception)
                {
                    return OnWindow(window => { window.ShowResult(false, "failed", Texts.Get("rights")); return window.Run(false); });
                }
            }
            return OnWindow(window =>
            {
                window.ShowChoice(Installed.Now());
                return window.Run(false);
            });
        }

        // Approve asks whether to allow the NanoKVM with this fingerprint;
        // the exit code is 0 only when the user presses Allow.
        // another: the user allowed a different one before.
        private static int Approve(string fingerprint, bool another)
        {
            if (!Regex.IsMatch(fingerprint, "^[0-9A-F]{2}(:[0-9A-F]{2}){7}$")) throw new ArgumentException("not a fingerprint: " + fingerprint);
            if (!HasDesktop()) return NotShown;
            FreeOwnConsole();
            return OnWindow(window =>
            {
                window.ShowQuestion(fingerprint, another);
                return window.Run(true);
            });
        }

        // The exit code of AskRemoval when the user does not remove it.
        private const int Declined = 4;

        // AskRemoval shows that somebody asked for the removal on the page of
        // the NanoKVM, and removes the agent with the rights that Windows asks
        // for. A program in the background that asked for them itself would get
        // a blinking button in the taskbar, not the question. The exit code is
        // 0 when the removal has started.
        private static int AskRemoval()
        {
            if (!HasDesktop()) return NotShown;
            FreeOwnConsole();
            return OnWindow(window =>
            {
                window.ShowRemoval();
                return window.Run(true) == 0 ? 0 : Declined;
            });
        }

        // Opened says whether nanokvm-agent.exe, which the user opened, runs.
        // The exit code says that the window was shown, not whether it runs.
        private static int Opened(string error)
        {
            if (!HasDesktop()) return NotShown;
            FreeOwnConsole();
            return OnWindow(window =>
            {
                window.ShowOpened(error);
                return window.Run(false);
            });
        }

        // A console window of our own (a double click on a Windows without
        // consoleAllocationPolicy) has no use here.
        private static void FreeOwnConsole()
        {
            if (GetConsoleProcessList(new uint[2], 2) <= 1) FreeConsole();
        }

        // Windows of WPF need a thread of this kind.
        private static int OnWindow(Func<SetupWindow, int> show)
        {
            int code = 1;
            Exception error = null;
            var thread = new Thread(() =>
            {
                try { code = show(new SetupWindow(Texts.OfWindows(), Colours.OfWindows())); }
                catch (Exception e) { error = e; }
            });
            thread.SetApartmentState(ApartmentState.STA);
            thread.Start();
            thread.Join();
            if (error != null) throw new InvalidOperationException(error.Message, error);
            return code;
        }

        // Pictures draws every page of the window in both colours and all
        // languages into a directory. Nothing is asked or changed.
        private static int Pictures(string directory)
        {
            Directory.CreateDirectory(directory);
            var pages = new Dictionary<string, Action<SetupWindow>>
            {
                ["install"] = w => w.ShowChoice(new Installed { CarriesUser = true, User = true, Sensors = true }),
                ["update"] = w => w.ShowChoice(new Installed { CarriesUser = true, User = true, Sensors = true, Agent = new Version(1, 1, 0), Driver = new Version(2, 2, 0, 0) }),
                ["again"] = w => w.ShowChoice(new Installed { CarriesUser = true, User = true, Sensors = false, Agent = Own, Driver = new Version(2, 2, 0, 0) }),
                ["work"] = w => w.ShowWork("stepUser"),
                ["done"] = w => w.ShowResult(true, "installed", Texts.Get("installedText")),
                ["opened"] = w => w.ShowOpened(null),
                ["failed"] = w => w.ShowResult(false, "failed", "schtasks: 1"),
                ["allow"] = w => w.ShowQuestion("34:75:0F:98:BD:59:FC:FC", false),
                ["another"] = w => w.ShowQuestion("34:75:0F:98:BD:59:FC:FC", true),
                ["remove"] = w => w.ShowRemoval(),
            };
            return OnWindow(unused =>
            {
                foreach (string language in Texts.Languages)
                    foreach (bool dark in new[] { false, true })
                        foreach (var page in pages)
                        {
                            var window = new SetupWindow(language, Colours.Of(dark));
                            page.Value(window);
                            window.Save(Path.Combine(directory, page.Key + "-" + language + (dark ? "-dark" : "-light") + ".png"));
                        }
                return 0;
            });
        }

        // What this computer has.
        private sealed class Installed
        {
            public Version Agent, Driver;            // null: not installed
            public bool CarriesUser, User, Sensors;  // User, Sensors: what the switches show

            public bool DriverNeeded { get { return Driver == null || Driver < new Version(2, 0, 0, 0); } }

            public static Installed Now()
            {
                Version agent = InstalledVersion();
                bool carries = CarriesUserAgent();
                return new Installed
                {
                    Agent = agent, Driver = PawnIoVersion(), CarriesUser = carries,
                    // An agent from before the part of the user gets it with the update.
                    User = carries && (agent == null || File.Exists(UserAgentPath()) || Own > agent),
                    Sensors = agent == null || Schtasks("/Query /TN \"" + TaskName + "\"", true) == 0,
                };
            }
        }

        private sealed class SetupWindow
        {
            private readonly Window window;
            private bool busy, allowed;
            private int code;

            public SetupWindow(string language, Dictionary<string, Color> colours)
            {
                Texts.Use(language);
                using (Stream xaml = Assembly.GetExecutingAssembly().GetManifestResourceStream("setup.xaml")) window = (Window)XamlReader.Load(xaml);
                foreach (var colour in colours)
                {
                    var brush = new SolidColorBrush(colour.Value);
                    brush.Freeze();
                    window.Resources[colour.Key] = brush;
                }
                using (Stream icon = Assembly.GetExecutingAssembly().GetManifestResourceStream("nanokvm.ico"))
                    window.Icon = BitmapFrame.Create(icon, BitmapCreateOptions.None, BitmapCacheOption.OnLoad);
                window.SourceInitialized += (sender, e) => Frame(colours["Page"], colours["Text"]);
                window.DpiChanged += (sender, e) => Sharpen(e.NewDpi.DpiScaleX);
                window.Closing += (sender, e) => e.Cancel = busy;
                Button("Close").Click += (sender, e) => window.Close();
                Button("Close").IsCancel = true;
            }

            // Run shows the window until it is closed and returns the exit
            // code. question: in front of the other windows, and the code
            // says whether the user allowed it.
            public int Run(bool question)
            {
                if (question)
                {
                    window.Topmost = true;
                    window.ShowInTaskbar = true;
                }
                window.Loaded += (sender, e) => window.Activate();
                window.ShowDialog();
                return question ? (allowed ? 0 : 1) : code;
            }

            // ---- the pages ----------------------------------------------

            public void ShowChoice(Installed installed)
            {
                Version agent = installed.Agent;
                Page("ChoosePage", "NanoKVM OS Agent",
                     agent == null ? Texts.Get("version", AgentVersion)
                     : Own > agent ? Texts.Get("versionOlder", agent.ToString(3), AgentVersion)
                     : Own == agent ? Texts.Get("versionSame", AgentVersion)
                     : Texts.Get("versionNewer", agent.ToString(3), AgentVersion));
                Text("About").Text = Texts.Get("about");
                CheckBox user = Switch("WithUser", "user", installed.User), sensors = Switch("WithSensors", "sensors", installed.Sensors),
                         driver = Switch("WithDriver", "driver", installed.DriverNeeded);
                user.IsEnabled = installed.CarriesUser;
                driver.Visibility = installed.DriverNeeded ? Visibility.Visible : Visibility.Collapsed;
                Text("Driver").Visibility = installed.DriverNeeded ? Visibility.Collapsed : Visibility.Visible;
                Text("Driver").Text = Texts.Get("driverHave", installed.Driver);

                Button main = Button("Main"), remove = Button("Remove");
                main.Content = Texts.Get(agent == null ? "install" : Own > agent ? "update" : "again");
                RoutedEventHandler changed = (sender, e) =>
                {
                    driver.IsEnabled = sensors.IsChecked == true;
                    main.IsEnabled = user.IsChecked == true || sensors.IsChecked == true;
                };
                foreach (CheckBox box in new[] { user, sensors }) { box.Checked += changed; box.Unchecked += changed; }
                changed(null, null);
                main.Click += (sender, e) =>
                {
                    bool withUser = user.IsChecked == true, withSensors = sensors.IsChecked == true;
                    bool withDriver = installed.DriverNeeded && withSensors && driver.IsChecked == true;
                    Work("installed", "installedText", () =>
                    {
                        if (withDriver)
                        {
                            Say("stepDriver");
                            InstallDriver(true);
                        }
                        int status = InstallAgent(new List<string>(), true, withSensors, withUser, Say);
                        if (status != 0) throw new InvalidOperationException(Texts.Get("taskFailed", status));
                    });
                };
                remove.Content = Texts.Get("remove");
                remove.Click += (sender, e) => Work("removed", "removedText", () =>
                {
                    Say("stepRemove");
                    if (UninstallAgent() != 0) throw new InvalidOperationException(Texts.Get("removeFailed", UserAgentPath()));
                });
                Buttons(main: true, remove: agent != null, close: "close");
                main.IsDefault = true;
                main.Focus();
            }

            public void ShowWork(string step)
            {
                Page("WorkPage", "NanoKVM OS Agent", Texts.Get("version", AgentVersion));
                Text("Step").Text = Texts.Get(step);
                Buttons(false, false, "close");
                Button("Close").IsEnabled = false;
            }

            public void ShowResult(bool good, string heading, string text)
            {
                Page("ResultPage", Texts.Get(heading), "NanoKVM OS Agent " + AgentVersion);
                Text("Result").Text = text;
                ((System.Windows.Shapes.Path)window.FindName("Mark")).Data = Geometry.Parse(good ? "M8.5 14.5 L12.5 18.5 L20 10.5" : "M10 10 L18 18 M18 10 L10 18");
                if (!good) ((System.Windows.Shapes.Ellipse)window.FindName("Badge")).SetResourceReference(System.Windows.Shapes.Shape.FillProperty, "Danger");
                if (!good) code = 1;
                Buttons(false, false, "close");
                Button("Close").IsEnabled = true;
                Button("Close").Focus();
            }

            // ShowOpened answers a double click on the installed agent:
            // whether it runs. error: why it does not, or null.
            public void ShowOpened(string error)
            {
                ShowResult(error == null, error == null ? "opened" : "openFailed", error ?? Texts.Get("openedText"));
                code = 0; // of this window, not of the agent
            }

            public void ShowQuestion(string fingerprint, bool another)
            {
                Page("AllowPage", Texts.Get("allowHeading"), Texts.Get("allowWho"));
                ((FrameworkElement)window.FindName("Another")).Visibility = another ? Visibility.Visible : Visibility.Collapsed;
                Text("AnotherText").Text = Texts.Get("another");
                Text("AllowText").Text = Texts.Get("allowText");
                Text("FingerprintName").Text = Texts.Get("fingerprint");
                Text("Fingerprint").Text = fingerprint;
                Text("AllowHint").Text = Texts.Get("allowHint");
                Button("Main").Content = Texts.Get("allow");
                Button("Main").Click += (sender, e) => { allowed = true; window.Close(); };
                Buttons(true, false, "deny");
                // Enter alone allows nothing.
                Button("Close").IsDefault = true;
                Button("Close").Focus();
            }

            public void ShowRemoval()
            {
                Page("AllowPage", Texts.Get("removeHeading"), Texts.Get("removeWho"));
                foreach (string name in new[] { "Another", "FingerprintCard" })
                    ((FrameworkElement)window.FindName(name)).Visibility = Visibility.Collapsed;
                Text("AllowText").Text = Texts.Get("removeText");
                Text("AllowHint").Text = Texts.Get("removeHint");
                Button("Main").Content = Texts.Get("remove");
                Button("Main").Click += (sender, e) =>
                {
                    try
                    {
                        Process.Start(new ProcessStartInfo(OwnPath(), "uninstall") { UseShellExecute = true, Verb = "runas", WindowStyle = ProcessWindowStyle.Hidden });
                    }
                    catch (System.ComponentModel.Win32Exception)
                    {
                        return; // no rights: the question stays
                    }
                    allowed = true;
                    window.Close();
                };
                Buttons(true, false, "cancel");
                Button("Main").IsDefault = true;
                Button("Main").Focus();
            }

            // Save draws the page at twice its size.
            public void Save(string file)
            {
                window.WindowStartupLocation = WindowStartupLocation.Manual;
                window.Left = window.Top = -4000;
                window.ShowInTaskbar = window.ShowActivated = false;
                window.Show();
                Sharpen(2);
                // Half a turn of the bar of the page at work.
                var wait = new DispatcherFrame();
                new DispatcherTimer(TimeSpan.FromMilliseconds(700), DispatcherPriority.Background, (sender, e) => wait.Continue = false, window.Dispatcher).Start();
                Dispatcher.PushFrame(wait);
                var root = (FrameworkElement)window.FindName("Root");
                var picture = new RenderTargetBitmap((int)(root.ActualWidth * 2), (int)(root.ActualHeight * 2), 192, 192, PixelFormats.Pbgra32);
                picture.Render(root);
                var png = new PngBitmapEncoder();
                png.Frames.Add(BitmapFrame.Create(picture));
                using (Stream output = File.Create(file)) png.Save(output);
                window.Close();
            }

            // ---- its parts ----------------------------------------------

            // Work does something that takes a while and shows how it ended.
            private void Work(string doneHeading, string doneText, Action work)
            {
                busy = true;
                ShowWork("stepStart");
                var thread = new Thread(() =>
                {
                    string error = null;
                    try { work(); }
                    catch (Exception e) { error = e.Message; }
                    window.Dispatcher.Invoke(() =>
                    {
                        busy = false;
                        ShowResult(error == null, error == null ? doneHeading : "failed", error ?? Texts.Get(doneText));
                    });
                }) { IsBackground = true };
                thread.Start();
            }

            private void Say(string step)
            {
                window.Dispatcher.Invoke(() => Text("Step").Text = Texts.Get(step));
            }

            private void Page(string page, string heading, string subheading)
            {
                foreach (string name in new[] { "ChoosePage", "WorkPage", "ResultPage", "AllowPage" })
                    ((FrameworkElement)window.FindName(name)).Visibility = name == page ? Visibility.Visible : Visibility.Collapsed;
                Text("Heading").Text = heading;
                Text("Subheading").Text = subheading;
            }

            private void Buttons(bool main, bool remove, string close)
            {
                Button("Main").Visibility = main ? Visibility.Visible : Visibility.Collapsed;
                Button("Remove").Visibility = remove ? Visibility.Visible : Visibility.Collapsed;
                Button("Close").Content = Texts.Get(close);
            }

            private Button Button(string name) { return (Button)window.FindName(name); }
            private TextBlock Text(string name) { return (TextBlock)window.FindName(name); }

            private CheckBox Switch(string name, string text, bool on)
            {
                var box = (CheckBox)window.FindName(name);
                box.Content = Texts.Get(text);
                box.Tag = Texts.Get(text + "Text");
                box.IsChecked = on;
                AutomationProperties.SetName(box, Texts.Get(text));
                AutomationProperties.SetHelpText(box, Texts.Get(text + "Text"));
                return box;
            }

            // The title bar in the window's colours, where Windows knows how
            // (the colours of the bar from Windows 11).
            private void Frame(Color page, Color text)
            {
                IntPtr handle = new WindowInteropHelper(window).Handle;
                Action<int, int> set = (attribute, value) => DwmSetWindowAttribute(handle, attribute, ref value, 4);
                Func<Color, int> number = c => c.R | c.G << 8 | c.B << 16;
                set(20, page.R < 128 ? 1 : 0); // DWMWA_USE_IMMERSIVE_DARK_MODE
                set(33, 2);                    // DWMWA_WINDOW_CORNER_PREFERENCE: round
                set(35, number(page));         // DWMWA_CAPTION_COLOR
                set(36, number(text));         // DWMWA_TEXT_COLOR
                Sharpen(VisualTreeHelper.GetDpi(window).DpiScaleX);
            }

            // Small letters on a screen without scaling fall between its
            // points and look blurred, unless they are fitted to them.
            private void Sharpen(double scale)
            {
                TextOptions.SetTextFormattingMode(window, scale < 1.25 ? TextFormattingMode.Display : TextFormattingMode.Ideal);
            }

            [DllImport("dwmapi.dll")]
            private static extern int DwmSetWindowAttribute(IntPtr window, int attribute, ref int value, int size);
        }

        // The colours of the NanoKVM's pages; those of Windows where the user
        // chose a high contrast.
        private static class Colours
        {
            private static readonly string[] Names = { "Page", "Panel", "Footer", "Control", "Line", "Text", "Muted", "Accent", "OnAccent", "Warning", "Danger" };
            private static readonly string[] Light = { "#F5F5F5", "#FFFFFF", "#ECECEC", "#FFFFFF", "#D9D9D9", "#171717", "#555555", "#047857", "#FFFFFF", "#B45309", "#DC2626" };
            private static readonly string[] Dark = { "#161618", "#202023", "#111113", "#2B2B2F", "#38383D", "#F2F2F2", "#ABABB0", "#45E9A0", "#06281A", "#FBBF24", "#F87171" };

            public static Dictionary<string, Color> Of(bool dark)
            {
                string[] colours = dark ? Dark : Light;
                return Names.Select((name, i) => new { name, colour = (Color)ColorConverter.ConvertFromString(colours[i]) }).ToDictionary(c => c.name, c => c.colour);
            }

            public static Dictionary<string, Color> OfWindows()
            {
                if (SystemParameters.HighContrast)
                {
                    Color page = SystemColors.WindowColor, text = SystemColors.WindowTextColor, accent = SystemColors.HighlightColor, on = SystemColors.HighlightTextColor;
                    var colours = new[] { page, page, page, page, text, text, text, accent, on, text, text };
                    return Names.Select((name, i) => new { name, colour = colours[i] }).ToDictionary(c => c.name, c => c.colour);
                }
                using (RegistryKey key = Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize"))
                    return Of(key != null && key.GetValue("AppsUseLightTheme") is int light && light == 0);
            }
        }

        private static class Texts
        {
            public static readonly string[] Languages = { "en", "ru", "cs" };
            private static int column;

            public static string OfWindows() { return CultureInfo.CurrentUICulture.TwoLetterISOLanguageName; }

            public static void Use(string language) { column = Math.Max(0, Array.IndexOf(Languages, language)); }

            public static string Get(string key, params object[] values) { return string.Format(CultureInfo.CurrentCulture, All[key][column], values); }

            private static readonly Dictionary<string, string[]> All = new Dictionary<string, string[]>
            {
                ["version"] = new[] { "Version {0}", "Версия {0}", "Verze {0}" },
                ["versionOlder"] = new[] { "Installed: {0}. This setup brings {1}", "Установлена версия {0}, здесь новая {1}", "Nainstalována verze {0}, zde je nová {1}" },
                ["versionSame"] = new[] { "Version {0}, installed", "Версия {0}, установлена", "Verze {0}, nainstalována" },
                ["versionNewer"] = new[] { "Installed: {0}, newer than this setup ({1})", "Установлена версия {0}, она новее этой ({1})", "Nainstalována verze {0}, novější než tato ({1})" },
                ["about"] = new[]
                {
                    "Connects this computer with the NanoKVM plugged into it over USB. Choose what to install:",
                    "Связывает этот компьютер с NanoKVM, подключённым к нему по USB. Выберите, что установить:",
                    "Propojí tento počítač s NanoKVM, který je k němu připojen přes USB. Zvolte, co nainstalovat:",
                },
                ["user"] = new[] { "Clipboard, files and terminal", "Буфер обмена, файлы и терминал", "Schránka, soubory a terminál" },
                ["userText"] = new[]
                {
                    "Starts when a user signs in. Each NanoKVM has to be allowed once on this computer.",
                    "Запускается при входе пользователя. Каждый NanoKVM нужно один раз разрешить на этом компьютере.",
                    "Spouští se při přihlášení uživatele. Každý NanoKVM je třeba na tomto počítači jednou povolit.",
                },
                ["sensors"] = new[] { "Computer sensors", "Датчики компьютера", "Senzory počítače" },
                ["sensorsText"] = new[]
                {
                    "Temperatures, voltages, fans and load. Works from the start of Windows, before anyone signs in.",
                    "Температуры, напряжения, вентиляторы и загрузка. Работают с запуска Windows, ещё до входа пользователя.",
                    "Teploty, napětí, ventilátory a zatížení. Fungují od startu Windows, ještě před přihlášením.",
                },
                ["driver"] = new[] { "PawnIO driver", "Драйвер PawnIO", "Ovladač PawnIO" },
                ["driverText"] = new[]
                {
                    "Needed for the sensors of the processor and the board. Signed, open source.",
                    "Нужен датчикам процессора и платы. Подписан, с открытым кодом.",
                    "Potřebují ho senzory procesoru a desky. Podepsaný, s otevřeným kódem.",
                },
                ["driverHave"] = new[] { "PawnIO driver {0} is installed.", "Драйвер PawnIO {0} установлен.", "Ovladač PawnIO {0} je nainstalován." },
                ["install"] = new[] { "Install", "Установить", "Nainstalovat" },
                ["update"] = new[] { "Update", "Обновить", "Aktualizovat" },
                ["again"] = new[] { "Install again", "Установить заново", "Nainstalovat znovu" },
                ["remove"] = new[] { "Remove", "Удалить", "Odebrat" },
                ["removeHeading"] = new[] { "Remove NanoKVM OS Agent?", "Удалить NanoKVM OS Agent?", "Odebrat NanoKVM OS Agent?" },
                ["removeWho"] = new[] { "Asked for on the page of the NanoKVM", "Об этом попросили на странице NanoKVM", "Požádáno na stránce NanoKVM" },
                ["removeText"] = new[]
                {
                    "The clipboard, files, terminal and sensors of this computer will no longer reach the NanoKVM, for any user of the computer. The picture, keyboard and mouse stay.",
                    "Буфер обмена, файлы, терминал и датчики этого компьютера больше не будут доступны NanoKVM ни у одного пользователя. Изображение, клавиатура и мышь останутся.",
                    "Schránka, soubory, terminál a senzory tohoto počítače už nebudou pro NanoKVM dostupné u žádného uživatele. Obraz, klávesnice a myš zůstanou.",
                },
                ["removeHint"] = new[]
                {
                    "Windows asks for administrator rights next. The PawnIO driver stays.",
                    "Затем Windows запросит права администратора. Драйвер PawnIO останется.",
                    "Windows si pak vyžádá práva správce. Ovladač PawnIO zůstane.",
                },
                ["cancel"] = new[] { "Cancel", "Отмена", "Zrušit" },
                ["close"] = new[] { "Close", "Закрыть", "Zavřít" },
                ["keys"] = new[]
                {
                    "Arrows: move   Space: on or off   Enter: choose   Esc: close",
                    "Стрелки: переход   Пробел: вкл/выкл   Enter: выбрать   Esc: закрыть",
                    "Šipky: pohyb   Mezerník: zap/vyp   Enter: vybrat   Esc: zavřít",
                },
                ["anyKey"] = new[] { "Press any key to close.", "Чтобы закрыть, нажмите любую клавишу.", "Zavřete stiskem libovolné klávesy." },
                ["stepStart"] = new[] { "Preparing…", "Подготовка…", "Příprava…" },
                ["stepDriver"] = new[] { "Installing the PawnIO driver…", "Установка драйвера PawnIO…", "Instalace ovladače PawnIO…" },
                ["stepSensors"] = new[] { "Installing the sensors…", "Установка датчиков…", "Instalace senzorů…" },
                ["stepUser"] = new[] { "Installing the clipboard, files and terminal…", "Установка буфера обмена, файлов и терминала…", "Instalace schránky, souborů a terminálu…" },
                ["stepRemove"] = new[] { "Removing…", "Удаление…", "Odebírání…" },
                ["installed"] = new[] { "Installed and running", "Установлено и работает", "Nainstalováno a běží" },
                ["installedText"] = new[]
                {
                    "In the NanoKVM, open Settings > Computer > NanoKVM OS Agent. When the NanoKVM connects, this computer asks whether to allow it.",
                    "На странице NanoKVM откройте Настройки > Компьютер > NanoKVM OS Agent. Когда NanoKVM подключится, этот компьютер спросит, разрешить ли ему доступ.",
                    "Na stránce NanoKVM otevřete Nastavení > Počítač > NanoKVM OS Agent. Až se NanoKVM připojí, tento počítač se zeptá, zda mu povolit přístup.",
                },
                ["opened"] = new[] { "The agent is running", "Агент работает", "Agent běží" },
                ["openedText"] = new[]
                {
                    "It starts by itself each time you sign in. What the NanoKVM may use is chosen on its page, in Settings > Computer > NanoKVM OS Agent.",
                    "Он сам запускается при каждом входе в Windows. Что доступно NanoKVM, выбирают на его странице: Настройки > Компьютер > NanoKVM OS Agent.",
                    "Spouští se sám při každém přihlášení. Co smí NanoKVM používat, se volí na jeho stránce: Nastavení > Počítač > NanoKVM OS Agent.",
                },
                ["openFailed"] = new[] { "The agent did not start", "Агент не запустился", "Agent se nespustil" },
                ["removed"] = new[] { "Removed", "Удалено", "Odebráno" },
                ["removedText"] = new[]
                {
                    "The PawnIO driver stays. If nothing else uses it, remove it in the installed apps of Windows.",
                    "Драйвер PawnIO остался. Если он больше ничему не нужен, удалите его в списке установленных приложений Windows.",
                    "Ovladač PawnIO zůstal. Pokud ho nic jiného nepoužívá, odeberte ho v nainstalovaných aplikacích Windows.",
                },
                ["failed"] = new[] { "Something went wrong", "Не получилось", "Nepodařilo se" },
                ["rights"] = new[]
                {
                    "Installing or removing the agent needs administrator rights. Start the setup again and allow it.",
                    "Чтобы установить или удалить агента, нужны права администратора. Запустите установщик ещё раз и разрешите их.",
                    "K instalaci nebo odebrání agenta jsou potřeba práva správce. Spusťte instalátor znovu a povolte je.",
                },
                ["taskFailed"] = new[] { "Windows did not accept the scheduled task (code {0}).", "Windows не приняла запланированную задачу (код {0}).", "Windows nepřijaly naplánovanou úlohu (kód {0})." },
                ["removeFailed"] = new[] { "This file is still in use: {0}", "Этот файл ещё занят: {0}", "Tento soubor se stále používá: {0}" },
                ["allowHeading"] = new[] { "Allow this NanoKVM?", "Разрешить этот NanoKVM?", "Povolit tento NanoKVM?" },
                ["allowWho"] = new[] { "It is plugged into this computer over USB", "Он подключён к этому компьютеру по USB", "Je připojen k tomuto počítači přes USB" },
                ["allowText"] = new[]
                {
                    "It will be able to use your clipboard, save files, open a terminal with your rights and read the sensors. What it uses is chosen in its settings.",
                    "Он сможет пользоваться вашим буфером обмена, сохранять файлы, открывать терминал с вашими правами и читать датчики. Что из этого включено, выбирают в его настройках.",
                    "Bude moci používat vaši schránku, ukládat soubory, otevřít terminál s vašimi právy a číst senzory. Co z toho používá, se volí v jeho nastavení.",
                },
                ["fingerprint"] = new[] { "Fingerprint", "Отпечаток", "Otisk" },
                ["allowHint"] = new[]
                {
                    "Allow it only if Settings > Computer > NanoKVM OS Agent on its page shows the same fingerprint.",
                    "Разрешайте, только если на его странице в разделе Настройки > Компьютер > NanoKVM OS Agent показан такой же отпечаток.",
                    "Povolte ho, jen pokud jeho stránka v Nastavení > Počítač > NanoKVM OS Agent ukazuje stejný otisk.",
                },
                ["another"] = new[] { "This is not the NanoKVM you allowed before.", "Это не тот NanoKVM, который вы разрешили раньше.", "Toto není NanoKVM, který jste povolili dříve." },
                ["allow"] = new[] { "Allow", "Разрешить", "Povolit" },
                ["deny"] = new[] { "Don't allow", "Не разрешать", "Nepovolit" },
            };
        }
    }
}
