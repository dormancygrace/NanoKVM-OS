// The setup as a menu in the console, for a Windows that shows no windows of
// this kind: Windows Server without Desktop Experience, and a session over
// SSH. The same choices, texts and work as in SetupWindow.cs.
using Microsoft.Win32;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;

namespace NanoKvmSensors
{
    internal static partial class Program
    {
        // The exit code for nanokvm-agent.exe: ask in another way.
        private const int NotShown = 3;

        // Whether the setup's window can be shown to somebody.
        private static bool HasDesktop()
        {
            if (!Environment.UserInteractive) return false;
            using (RegistryKey key = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Microsoft\Windows NT\CurrentVersion"))
            {
                string type = key == null ? null : key.GetValue("InstallationType") as string;
                return type != "Server Core" && type != "Nano Server";
            }
        }

        private static int SetupInConsole()
        {
            Texts.Use(Texts.OfWindows());
            // Started for the administrator rights, it may have no console.
            bool own = GetConsoleWindow() == IntPtr.Zero && Environment.UserInteractive && AllocConsole();
            if (Console.IsInputRedirected || Console.IsOutputRedirected)
            {
                Console.WriteLine(Usage);
                return 2;
            }
            if (!IsElevated())
            {
                try
                {
                    if (Environment.UserInteractive)
                    {
                        Process.Start(new ProcessStartInfo(OwnPath(), "setup --console") { UseShellExecute = true, Verb = "runas" });
                        return 0;
                    }
                }
                catch (System.ComponentModel.Win32Exception)
                {
                    // The user said no.
                }
                Console.WriteLine(Texts.Get("rights"));
                return 1;
            }
            own |= GetConsoleProcessList(new uint[2], 2) <= 1;
            Encoding encoding = Console.OutputEncoding;
            try
            {
                Console.OutputEncoding = new UTF8Encoding(false);
                Console.Title = "NanoKVM OS Agent";
                int code = new ConsoleMenu(Installed.Now()).Run();
                if (own && code != ConsoleMenu.Closed)
                {
                    Console.WriteLine();
                    Console.Write("  " + Texts.Get("anyKey"));
                    Console.ReadKey(true);
                }
                return code == ConsoleMenu.Closed ? 0 : code;
            }
            finally
            {
                Console.ResetColor();
                Console.CursorVisible = true;
                Console.OutputEncoding = encoding;
            }
        }

        private sealed class ConsoleMenu
        {
            public const int Closed = -1;

            private sealed class Entry
            {
                public string Name;   // of its text; buttons have no Text
                public string Text;
                public bool Button, On;
            }

            private readonly Installed installed;
            private readonly List<Entry> entries = new List<Entry>();
            private readonly TextWriter console = Console.Out;
            private int at, width;

            public ConsoleMenu(Installed installed)
            {
                this.installed = installed;
                Version agent = installed.Agent;
                if (installed.CarriesUser) entries.Add(new Entry { Name = "user", Text = "userText", On = installed.User });
                entries.Add(new Entry { Name = "sensors", Text = "sensorsText", On = installed.Sensors });
                if (installed.DriverNeeded) entries.Add(new Entry { Name = "driver", Text = "driverText", On = true });
                entries.Add(new Entry { Name = agent == null ? "install" : Own > agent ? "update" : "again", Button = true });
                if (agent != null) entries.Add(new Entry { Name = "remove", Button = true });
                entries.Add(new Entry { Name = "close", Button = true });
            }

            // Run shows the menu until something is chosen and does it.
            public int Run()
            {
                Console.CursorVisible = false;
                Console.Clear();
                while (true)
                {
                    Draw();
                    ConsoleKeyInfo key = Console.ReadKey(true);
                    switch (key.Key)
                    {
                        case ConsoleKey.UpArrow: case ConsoleKey.LeftArrow: Move(-1); break;
                        case ConsoleKey.DownArrow: case ConsoleKey.RightArrow: Move(1); break;
                        case ConsoleKey.Tab: Move((key.Modifiers & ConsoleModifiers.Shift) != 0 ? -1 : 1); break;
                        case ConsoleKey.Escape: case ConsoleKey.Q: Leave(); return Closed;
                        case ConsoleKey.Spacebar: case ConsoleKey.Enter:
                            Entry entry = entries[at];
                            if (!entry.Button) { entry.On = !entry.On; break; }
                            if (entry.Name == "close") { Leave(); return Closed; }
                            if (entry.Name != "remove" && !On("user") && !On("sensors")) break;
                            Leave();
                            return entry.Name == "remove" ? Remove() : Install();
                    }
                }
            }

            private bool On(string name) { return entries.Any(e => e.Name == name && e.On); }

            private void Move(int by) { at = (at + by + entries.Count) % entries.Count; }

            private int Install()
            {
                bool user = On("user"), sensors = On("sensors"), driver = sensors && On("driver");
                return Work("installed", "installedText", () =>
                {
                    if (driver)
                    {
                        Say("stepDriver");
                        InstallDriver(true);
                    }
                    int status = InstallAgent(new List<string>(), true, sensors, user, Say);
                    if (status != 0) throw new InvalidOperationException(Texts.Get("taskFailed", status));
                });
            }

            private int Remove()
            {
                return Work("removed", "removedText", () =>
                {
                    Say("stepRemove");
                    if (UninstallAgent() != 0) throw new InvalidOperationException(Texts.Get("removeFailed", UserAgentPath()));
                });
            }

            private int Work(string doneHeading, string doneText, Action work)
            {
                string error = null;
                Console.SetOut(TextWriter.Null); // the steps speak for it
                try { work(); }
                catch (Exception e) { error = e.Message; }
                finally { Console.SetOut(console); }
                Console.WriteLine();
                Console.ForegroundColor = error == null ? ConsoleColor.Green : ConsoleColor.Red;
                Console.WriteLine("  " + Texts.Get(error == null ? doneHeading : "failed"));
                Console.ResetColor();
                foreach (string line in Wrap(error ?? Texts.Get(doneText), 2)) Console.WriteLine(line);
                return error == null ? 0 : 1;
            }

            private void Say(string step) { console.WriteLine("  " + Texts.Get(step)); }

            // ---- the screen ----------------------------------------------

            private void Draw()
            {
                // The last column stays free: a full line would go on in the
                // next one.
                int columns = Math.Max(20, Console.WindowWidth - 1), rows = Console.WindowHeight;
                if (columns != width) Console.Clear();
                width = columns;
                var lines = new List<Action>();
                Version agent = installed.Agent;
                Action<string> line = text => lines.Add(() => Put(text));
                line("");
                lines.Add(() => { Console.ForegroundColor = ConsoleColor.Green; Put("  NanoKVM OS Agent"); });
                line("  " + (agent == null ? Texts.Get("version", AgentVersion)
                             : Own > agent ? Texts.Get("versionOlder", agent.ToString(3), AgentVersion)
                             : Own == agent ? Texts.Get("versionSame", AgentVersion)
                             : Texts.Get("versionNewer", agent.ToString(3), AgentVersion)));
                line("");
                foreach (string text in Wrap(Texts.Get("about"), 2)) line(text);
                line("");
                // A low window has no room for the explanations.
                bool explain = rows >= 26;
                foreach (Entry entry in entries.Where(e => !e.Button))
                {
                    Entry it = entry;
                    lines.Add(() =>
                    {
                        if (entries[at] == it) Console.ForegroundColor = ConsoleColor.White;
                        Put((entries[at] == it ? "> " : "  ") + (it.On ? "[x] " : "[ ] ") + Texts.Get(it.Name));
                    });
                    if (!explain) continue;
                    foreach (string text in Wrap(Texts.Get(it.Text), 6)) lines.Add(() => { Console.ForegroundColor = ConsoleColor.DarkGray; Put(text); });
                }
                if (!installed.DriverNeeded) line("      " + Texts.Get("driverHave", installed.Driver));
                line("");
                lines.Add(PutButtons);
                line("");
                foreach (string text in Wrap(Texts.Get("keys"), 2)) line(text);

                Console.SetCursorPosition(0, 0);
                foreach (Action draw in lines)
                {
                    draw();
                    Console.ResetColor();
                    Console.WriteLine();
                }
            }

            private void Put(string text)
            {
                Console.Write(text.Length > width ? text.Substring(0, width) : text.PadRight(width));
            }

            private void PutButtons()
            {
                int used = 2;
                Console.Write("  ");
                foreach (Entry entry in entries.Where(e => e.Button))
                {
                    string text = "[ " + Texts.Get(entry.Name) + " ]";
                    if (used + text.Length + 2 > width) break;
                    if (entries[at] == entry) { Console.BackgroundColor = ConsoleColor.Green; Console.ForegroundColor = ConsoleColor.Black; }
                    Console.Write(text);
                    Console.ResetColor();
                    Console.Write("  ");
                    used += text.Length + 2;
                }
                Console.Write(new string(' ', width - used));
            }

            private void Leave()
            {
                Console.Clear();
                Console.CursorVisible = true;
            }

            private IEnumerable<string> Wrap(string text, int indent)
            {
                int most = Math.Min(width == 0 ? 78 : width, 78);
                var line = new StringBuilder();
                foreach (string word in text.Split(' '))
                {
                    if (line.Length > 0 && indent + line.Length + 1 + word.Length > most)
                    {
                        yield return new string(' ', indent) + line;
                        line.Clear();
                    }
                    if (line.Length > 0) line.Append(' ');
                    line.Append(word);
                }
                yield return new string(' ', indent) + line;
            }
        }

        [DllImport("kernel32.dll")]
        private static extern IntPtr GetConsoleWindow();
        [DllImport("kernel32.dll")]
        private static extern bool AllocConsole();
    }
}
