// The setup and the sensors part of NanoKVM Agent for Windows. The program
// nanokvm-agent.exe, which it installs, serves the clipboard, files and a
// terminal in the user's session: see UserAgent.cs. This program reads this computer's sensors (temperatures,
// voltages, fan speeds and the like, the load of its disks and networks)
// with LibreHardwareMonitorLib and what the computer is (model, firmware,
// processor, addresses) from Windows, and sends a report every few seconds
// to the NanoKVM plugged into it: through nanokvm-agent.exe, or over the
// NanoKVM's USB serial port or its USB network. The NanoKVM's overview and dashboard show the last report.
// The report format is in server-cpp/src/usb/host_sensors_core.cpp.
//
// Most processor and board sensors need administrator rights and the PawnIO
// driver (https://pawnio.eu), which this program neither carries nor
// installs; without them it sends what it can read and says so ("limited").
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Management;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Text;
using System.Windows.Forms;
using System.Threading;
using LibreHardwareMonitor.Hardware;
using Microsoft.Win32;
using Microsoft.Win32.SafeHandles;

namespace NanoKvmSensors
{
    internal static partial class Program
    {
        // The version is the add-on's (the build sets it): it goes into every
        // report, and setup compares it with the installed agent's.
        private static readonly Version Own = Assembly.GetExecutingAssembly().GetName().Version;
        private static string AgentVersion { get { return Own.ToString(3); } }
        private const string Title = "NanoKVM Agent";
        private const string TaskName = "NanoKVM Sensors";
        // The report format's bounds (server-cpp/src/usb/host_sensors_core.cpp).
        private const int MaxSensors = 1024;
        private const int MaxText = 96;
        private const int MaxAddresses = 8;

        private static int Main(string[] args)
        {
            // The libraries are inside the exe: one file to copy.
            AppDomain.CurrentDomain.AssemblyResolve += LoadEmbedded;
            try
            {
                // A double click: no arguments. The window installs, updates
                // or removes the agent.
                if (args.Length == 0 || (args.Length == 1 && args[0] == "setup")) return Setup(null);
                if (args.Length == 3 && args[0] == "setup" && args[1] == "--preview") return Setup(args[2]);
                return Run(args);
            }
            catch (Exception e)
            {
                Console.Error.WriteLine("nanokvm-sensors: " + e.Message);
                return 1;
            }
        }

        private static Assembly LoadEmbedded(object sender, ResolveEventArgs e)
        {
            string name = "lib/" + new AssemblyName(e.Name).Name + ".dll";
            using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
            {
                if (s == null) return null;
                byte[] data = new byte[s.Length];
                int done = 0;
                while (done < data.Length) done += s.Read(data, done, data.Length - done);
                return Assembly.Load(data);
            }
        }

        private sealed class Options
        {
            public string Transport = "auto"; // auto, serial, network
            public string Port;               // COMn, or found by the USB IDs
            public string Url;                // https://address, or found by the adapter
            public string UsbId = "3346:1009";
            public int Interval = 5;
            public bool Once;
            public string LogFile;            // state changes go here too
            public bool Yes;      // install: do not ask before installing the driver
            public bool NoDriver; // install: leave the driver alone
            public bool NoSensors; // install: the user's part alone
            public bool NoUser;   // install: the sensors alone
        }

        private const string Usage =
@"NanoKVM Agent: setup, and the part that sends this computer's sensors to the
NanoKVM plugged into it.

On the NanoKVM's helper disk this program is NanoKVM-Agent-Setup-Windows.exe.

  (no arguments, a double click)  a window that installs the agent, updates an
                                older installed one, or removes it
  nanokvm-sensors install       the same without the window: copy the programs
                                to Program Files\NanoKVM and register two
                                scheduled tasks: the sensors as SYSTEM, from
                                the start of Windows, and the clipboard, files
                                and terminal for each user who signs in
                                (--no-sensors, --no-user: without that part).
                                Needs an administrator's console. Offers to install
                                the PawnIO driver first when it is missing or
                                older than 2.0 (--yes: without asking,
                                --no-driver: not at all). The options below
                                become the installed agent's
  nanokvm-sensors uninstall     stop and remove the agent (the driver stays)
  nanokvm-sensors run [options] the agent itself, until stopped (Ctrl+C)
  nanokvm-sensors --once        print one report and exit
  nanokvm-sensors --version     print the version

Options:
  --serial [COMn]     USB serial only; the port is found by the USB IDs
  --network [URL]     USB network only; URL such as https://10.1.2.1
  --usb-id VID:PID    the NanoKVM's USB IDs when changed (default 3346:1009)
  --interval SECONDS  period, 1 to 3600 (default 5)
  --log FILE          also write what happens (state changes only) to FILE;
                      the installed task logs to
                      %ProgramData%\NanoKVM\nanokvm-sensors.log

Without --serial or --network each report goes through the user's part when
that is connected to the NanoKVM, to the serial port when the NanoKVM has one,
and to the USB network otherwise. The NanoKVM takes one of the three:
Settings > Computer > NanoKVM Agent.

Processor and board sensors need administrator rights and the PawnIO driver
(https://pawnio.eu, GPL-2.0; its installer is inside this program). Without
them the report is marked as limited.";

        private static int Run(string[] args)
        {
            var o = new Options();
            string command = null;
            for (int i = 0; i < args.Length; i++)
            {
                string a = args[i];
                Func<bool> hasValue = () => i + 1 < args.Length && !args[i + 1].StartsWith("-");
                switch (a)
                {
                    case "install": case "uninstall": case "run": command = a; break;
                    case "--version":
                        Console.WriteLine(AgentVersion);
                        return 0;
                    case "--once": o.Once = true; break;
                    case "--yes": o.Yes = true; break;
                    case "--no-driver": o.NoDriver = true; break;
                    case "--no-sensors": o.NoSensors = true; break;
                    case "--no-user": o.NoUser = true; break;
                    case "--serial": o.Transport = "serial"; if (hasValue()) o.Port = args[++i]; break;
                    case "--network": o.Transport = "network"; if (hasValue()) o.Url = args[++i]; break;
                    case "--log":
                        if (!hasValue()) throw new ArgumentException("--log needs a file");
                        o.LogFile = args[++i];
                        break;
                    case "--usb-id":
                        if (!hasValue()) throw new ArgumentException("--usb-id needs VID:PID");
                        o.UsbId = args[++i];
                        break;
                    case "--interval":
                        if (!hasValue() || !int.TryParse(args[++i], out o.Interval) || o.Interval < 1 || o.Interval > 3600)
                            throw new ArgumentException("--interval needs 1 to 3600 seconds");
                        break;
                    case "-h": case "--help": case "/?":
                        Console.WriteLine(Usage);
                        return 0;
                    default:
                        throw new ArgumentException("unknown argument " + a + " (see --help)");
                }
            }
            string[] id = o.UsbId.Split(':');
            if (id.Length != 2 || !IsHex4(id[0]) || !IsHex4(id[1])) throw new ArgumentException("--usb-id needs VID:PID, four hex digits each");
            if (o.Url != null)
            {
                Uri u;
                if (!Uri.TryCreate(o.Url, UriKind.Absolute, out u) || (u.Scheme != "https" && u.Scheme != "http"))
                    throw new ArgumentException("--network needs a URL such as https://10.1.2.1");
            }
            if (command == "install")
            {
                if (!IsElevated()) throw new InvalidOperationException("install needs an administrator's console");
                if (!o.NoDriver && !o.NoSensors) InstallDriver(o.Yes);
                string[] own = { "install", "run", "--yes", "--no-driver", "--no-sensors", "--no-user" };
                return InstallAgent(args.Where(a => !own.Contains(a)).ToList(), o.LogFile == null, !o.NoSensors, !o.NoUser && CarriesUserAgent());
            }
            if (command == "uninstall")
            {
                if (!IsElevated()) throw new InvalidOperationException("uninstall needs an administrator's console");
                return UninstallAgent();
            }

            if (o.LogFile != null)
            {
                logFile = Path.GetFullPath(o.LogFile);
                try { Directory.CreateDirectory(Path.GetDirectoryName(logFile)); } catch (Exception) { }
            }
            bool limited = !IsElevated() || !PawnIoInstalled();
            bool driver = !limited;
            var computer = new Computer
            {
                IsCpuEnabled = true, IsGpuEnabled = true, IsMemoryEnabled = true, IsMotherboardEnabled = true,
                IsStorageEnabled = true, IsControllerEnabled = true, IsPsuEnabled = true, IsBatteryEnabled = true,
                IsNetworkEnabled = true
            };
            computer.Open();
            try
            {
                if (o.Once)
                {
                    Console.WriteLine(Report(computer, o.Interval, limited, driver));
                    return 0;
                }
                var stop = new ManualResetEvent(false);
                Console.CancelKeyPress += (s, e) => { e.Cancel = true; stop.Set(); };
                Log("started" + (limited ? " (limited: no administrator rights or no PawnIO driver)" : ""));
                var sender = new Sender(o);
                do
                {
                    sender.Send(Report(computer, o.Interval, limited, driver));
                } while (!stop.WaitOne(TimeSpan.FromSeconds(o.Interval)));
                sender.Close();
                return 0;
            }
            finally
            {
                computer.Close();
            }
        }

        private static bool IsHex4(string s)
        {
            return s.Length == 4 && s.All(Uri.IsHexDigit);
        }

        private static string logFile;

        // Log: state changes only, so the file stays small; it starts anew
        // once it has grown past 256 KiB.
        private static void Log(string text)
        {
            Console.Error.WriteLine(DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture) + " " + text);
            if (logFile == null) return;
            try
            {
                var info = new FileInfo(logFile);
                if (info.Exists && info.Length > 256 << 10) info.Delete();
                File.AppendAllText(logFile, DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture) + " " + text + "\r\n");
            }
            catch (Exception)
            {
                // A log that cannot be written must not stop the agent.
            }
        }

        private static bool IsElevated()
        {
            using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
                return new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator);
        }

        // What LibreHardwareMonitorLib itself looks for: the installer's
        // entry in the registry. null: not installed.
        private static Version PawnIoVersion()
        {
            foreach (RegistryView view in new[] { RegistryView.Registry64, RegistryView.Registry32 })
            {
                using (RegistryKey root = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, view))
                using (RegistryKey key = root.OpenSubKey(@"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\PawnIO"))
                {
                    if (key == null) continue;
                    Version version;
                    return Version.TryParse(Convert.ToString(key.GetValue("DisplayVersion")), out version) ? version : new Version(0, 0);
                }
            }
            return null;
        }

        private static bool PawnIoInstalled()
        {
            return PawnIoVersion() != null;
        }

        // ---- the report -------------------------------------------------

        private static string Kind(SensorType type, ref float value)
        {
            switch (type.ToString())
            {
                case "Temperature": return "temperature";
                case "Voltage": return "voltage";
                case "Current": return "current";
                case "Power": return "power";
                case "Fan": return "fan";
                case "Control": return "control";
                case "Load": return "load";
                case "Level": return "level";
                case "Clock": return "clock";
                case "Frequency": return "frequency";
                case "Data": return "data";
                case "SmallData": return "smalldata";
                case "Throughput": return "throughput";
                case "Energy": return "energy";
                case "Humidity": return "humidity";
                case "Flow": return "flow";
                case "Noise": return "noise";
                case "Factor": return "factor";
                default: return null; // a kind the report format does not have
            }
        }

        private static string HardwareClass(HardwareType type)
        {
            string name = type.ToString();
            if (name == "Cpu") return "cpu";
            if (name.StartsWith("Gpu")) return "gpu";
            if (name == "Motherboard" || name == "SuperIO" || name == "EmbeddedController") return "motherboard";
            if (name == "Memory") return "memory";
            if (name == "Storage") return "storage";
            if (name == "Network") return "network";
            if (name == "Cooler") return "cooler";
            if (name == "Psu") return "psu";
            if (name == "Battery") return "battery";
            return "other";
        }

        // Refresh before reading the name and children. Keep the library's order for numbering.
        private static IEnumerable<IHardware> ReadParts(IHardware hardware)
        {
            hardware.Update();
            yield return hardware;
            foreach (IHardware sub in hardware.SubHardware)
                foreach (IHardware part in ReadParts(sub)) yield return part;
        }

        // Without the PawnIO driver, or without the rights to open it, the
        // library reads no processor or board register and reports zeros and
        // defaults for them (0 W, 0 degrees, 1.55 V): of those parts only the
        // load, which Windows itself counts, is real. driver: it can be used.
        private static void Collect(IHardware hardware, List<string> sensors, bool driver, string hw)
        {
            string type = HardwareClass(hardware.HardwareType);
            bool loadOnly = !driver && (type == "cpu" || type == "motherboard");
            foreach (ISensor sensor in hardware.Sensors)
            {
                if (sensors.Count >= MaxSensors) return;
                if (!sensor.Value.HasValue) continue;
                float value = sensor.Value.Value;
                if (float.IsNaN(value) || float.IsInfinity(value)) continue;
                string kind = Kind(sensor.SensorType, ref value);
                string name = Json(sensor.Name);
                if (kind == null || name == "\"\"") continue;
                if (loadOnly && kind != "load") continue;
                sensors.Add("{\"hw\":" + hw + ",\"type\":\"" + type + "\",\"name\":" + name + ",\"kind\":\"" + kind +
                            "\",\"value\":" + value.ToString("0.####", CultureInfo.InvariantCulture) + "}");
            }
        }

        // Two parts of one name (two drives of a model, two cards of a kind)
        // are told apart: the second is "NAME #2", in the library's order.
        // Reserve the original report labels first so a real "NAME #2" keeps its saved readings.
        private static string PartName(string type, string name, Dictionary<string, int> parts)
        {
            string label = Json(name);
            string key = type + "\n" + label;
            int count = parts[key];
            if (count == 0)
            {
                parts[key] = 1;
                return label;
            }

            string numbered;
            do
            {
                string suffix = " #" + (++count).ToString(CultureInfo.InvariantCulture);
                numbered = Json(name, suffix);
            } while (parts.ContainsKey(type + "\n" + numbered));
            parts[key] = count;
            parts[type + "\n" + numbered] = 1;
            return numbered;
        }

        private static string Report(Computer computer, int interval, bool limited, bool driver)
        {
            var sensors = new List<string>();
            var parts = new Dictionary<string, int>();
            SystemInfo.Refresh();
            // Of the network adapters only the computer's hardware ones that
            // are up: not a VPN's, a tunnel's or a virtual switch's, and not
            // the NanoKVM's own USB network.
            var hardware = computer.Hardware.SelectMany(ReadParts)
                .Where(part => part.HardwareType.ToString() != "Network" || SystemInfo.IsOwnAdapter(part.Name))
                .ToList();
            foreach (IHardware part in hardware) parts[part.HardwareType + "\n" + Json(part.Name)] = 0;
            foreach (IHardware part in hardware)
                Collect(part, sensors, driver, PartName(part.HardwareType.ToString(), part.Name, parts));
            var sb = new StringBuilder(64 * sensors.Count + 256);
            sb.Append("{\"v\":1,\"host\":").Append(Json(Environment.MachineName))
              .Append(",\"os\":").Append(Json(OsName()))
              .Append(",\"agent\":").Append(Json("nanokvm-sensors/" + AgentVersion + " windows"))
              .Append(",\"interval\":").Append(interval.ToString(CultureInfo.InvariantCulture));
            if (limited) sb.Append(",\"limited\":true");
            string system = SystemInfo.Json();
            if (system != "") sb.Append(",\"system\":{").Append(system).Append('}');
            sb.Append(",\"sensors\":[").Append(string.Join(",", sensors)).Append("]}");
            return sb.ToString();
        }

        // What this computer is: its model, firmware, processor, memory,
        // addresses and the time since Windows started. The parts that do
        // not change are read once; the addresses once a minute.
        private static class SystemInfo
        {
            private static string fixedPart;
            private static string addresses = "";
            private static DateTime addressesAt = DateTime.MinValue;
            // Report network readings only after a successful enumeration.
            private static HashSet<string> ownAdapters = new HashSet<string>();

            // IsOwnAdapter: the readings of this adapter go into the report.
            public static bool IsOwnAdapter(string name)
            {
                return ownAdapters.Contains(name);
            }

            public static void Refresh()
            {
                if (fixedPart == null) fixedPart = ReadFixed();
                if ((DateTime.UtcNow - addressesAt).Duration() < TimeSpan.FromSeconds(60)) return;
                addressesAt = DateTime.UtcNow;
                try { ReadAdapters(); } catch (Exception) { }
            }

            // The members of the report's "system", without the braces.
            public static string Json()
            {
                var sb = new StringBuilder(fixedPart ?? "");
                var memory = new MemoryStatus { Length = (uint)Marshal.SizeOf(typeof(MemoryStatus)) };
                try
                {
                    if (GlobalMemoryStatusEx(ref memory) && memory.TotalPhysical > 0)
                        sb.Append(",\"memory\":").Append(memory.TotalPhysical.ToString(CultureInfo.InvariantCulture));
                    sb.Append(",\"uptime\":").Append((GetTickCount64() / 1000).ToString(CultureInfo.InvariantCulture));
                }
                catch (Exception) { }
                if (addresses != "") sb.Append(",\"addresses\":[").Append(addresses).Append(']');
                return sb.ToString().TrimStart(',');
            }

            // Texts a board maker left in place of a name or a number.
            private static readonly HashSet<string> Placeholders = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
            {
                "To Be Filled By O.E.M.", "System Product Name", "System manufacturer", "System Version",
                "System Serial Number", "Default string", "Not Specified", "Not Applicable", "Not Available", "None",
                "N/A", "Unknown", "OEM", "O.E.M.", "0", "00000000", "0123456789", "123456789", "1234567890",
                "Type1ProductConfigId", "INVALID", "empty"
            };

            private static string Clean(object value)
            {
                string text = (Convert.ToString(value, CultureInfo.InvariantCulture) ?? "").Trim();
                return Placeholders.Contains(text) ? "" : text;
            }

            private static string ReadFixed()
            {
                string vendor = "", model = "", boardVendor = "", boardName = "", bios = "", biosDate = "", cpu = "";
                try
                {
                    using (RegistryKey key = Registry.LocalMachine.OpenSubKey(@"HARDWARE\DESCRIPTION\System\BIOS"))
                    {
                        if (key != null)
                        {
                            vendor = Clean(key.GetValue("SystemManufacturer"));
                            model = Clean(key.GetValue("SystemProductName"));
                            boardVendor = Clean(key.GetValue("BaseBoardManufacturer"));
                            boardName = Clean(key.GetValue("BaseBoardProduct"));
                            bios = Clean(key.GetValue("BIOSVersion"));
                            biosDate = Clean(key.GetValue("BIOSReleaseDate"));
                        }
                    }
                    using (RegistryKey key = Registry.LocalMachine.OpenSubKey(@"HARDWARE\DESCRIPTION\System\CentralProcessor\0"))
                        if (key != null) cpu = Clean(key.GetValue("ProcessorNameString"));
                }
                catch (Exception) { }
                string board = "";
                if (model == "")
                {
                    // A computer put together from parts names only its board.
                    vendor = boardVendor;
                    model = boardName;
                }
                else if (boardName != "" && boardName != model)
                {
                    board = (boardVendor + " " + boardName).Trim();
                }
                if (bios != "" && biosDate != "") bios += " (" + biosDate + ")";

                string serial = "";
                long cores = 0, threads = 0;
                try
                {
                    using (var search = new ManagementObjectSearcher("SELECT SerialNumber FROM Win32_BIOS"))
                        foreach (ManagementBaseObject o in search.Get()) serial = Clean(o["SerialNumber"]);
                    using (var search = new ManagementObjectSearcher("SELECT NumberOfCores, NumberOfLogicalProcessors FROM Win32_Processor"))
                    {
                        foreach (ManagementBaseObject o in search.Get())
                        {
                            cores += Convert.ToInt64(o["NumberOfCores"], CultureInfo.InvariantCulture);
                            threads += Convert.ToInt64(o["NumberOfLogicalProcessors"], CultureInfo.InvariantCulture);
                        }
                    }
                }
                catch (Exception) { }
                if (threads <= 0) threads = Environment.ProcessorCount;
                string arch = Environment.GetEnvironmentVariable("PROCESSOR_ARCHITECTURE") ?? "";
                if (arch.Equals("AMD64", StringComparison.OrdinalIgnoreCase)) arch = "x86_64";
                else if (arch.Equals("ARM64", StringComparison.OrdinalIgnoreCase)) arch = "aarch64";

                var sb = new StringBuilder();
                Action<string, string> text = (name, value) =>
                {
                    if (value != "") sb.Append(",\"").Append(name).Append("\":").Append(Program.Json(value));
                };
                text("vendor", vendor);
                text("model", model);
                text("board", board);
                text("serial", serial);
                text("bios", bios);
                text("cpu", cpu);
                text("arch", arch);
                if (cores > 0 && cores <= 65536) sb.Append(",\"cores\":").Append(cores.ToString(CultureInfo.InvariantCulture));
                if (threads > 0 && threads <= 65536) sb.Append(",\"threads\":").Append(threads.ToString(CultureInfo.InvariantCulture));
                return sb.ToString();
            }

            // The adapters Windows itself calls physical (what
            // Get-NetAdapter -Physical lists), by interface id; null where
            // it cannot say (before Windows 8).
            private static HashSet<string> PhysicalAdapters()
            {
                try
                {
                    var ids = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                    using (var search = new ManagementObjectSearcher(@"root\StandardCimv2", "SELECT InterfaceGuid, ConnectorPresent FROM MSFT_NetAdapter"))
                    using (ManagementObjectCollection found = search.Get())
                    {
                        foreach (ManagementBaseObject adapter in found)
                        {
                            string id = adapter["InterfaceGuid"] as string;
                            object present = adapter["ConnectorPresent"];
                            if (id != null && present is bool && (bool)present) ids.Add(id);
                        }
                    }
                    // A successful query can find only virtual adapters.
                    return ids;
                }
                catch (Exception) { return null; }
            }

            // Without that list: an Ethernet or Wi-Fi adapter whose
            // description does not name it as something else.
            private static readonly string[] NotHardware = { "Virtual", "VPN", "TAP-", "Tunnel", "Wintun", "WireGuard", "Loopback" };

            private static bool LooksPhysical(NetworkInterface nic)
            {
                switch (nic.NetworkInterfaceType)
                {
                    case NetworkInterfaceType.Ethernet:
                    case NetworkInterfaceType.Ethernet3Megabit:
                    case NetworkInterfaceType.FastEthernetT:
                    case NetworkInterfaceType.FastEthernetFx:
                    case NetworkInterfaceType.GigabitEthernet:
                    case NetworkInterfaceType.Wireless80211:
                        break;
                    default:
                        return false;
                }
                string description = nic.Description ?? "";
                return !NotHardware.Any(word => description.IndexOf(word, StringComparison.OrdinalIgnoreCase) >= 0);
            }

            // The computer's hardware adapters that are up and their addresses,
            // excluding the NanoKVM's USB adapter. A VPN's adapter, a
            // tunnel and a virtual switch are not the computer's hardware,
            // with one exception for the addresses: the adapter Hyper-V
            // gives the computer on a switch bridged to a hardware adapter
            // carries that adapter's address, and it is the one that leads
            // out (it has the gateway).
            private static void ReadAdapters()
            {
                var up = new HashSet<string>();
                var v4 = new List<string>();
                var v6 = new List<string>();
                HashSet<string> physical = PhysicalAdapters();
                foreach (NetworkInterface nic in NetworkInterface.GetAllNetworkInterfaces())
                {
                    byte[] mac = nic.GetPhysicalAddress().GetAddressBytes();
                    if (mac.Length == 6 && mac[0] == 0x48 && mac[1] == 0xda && mac[2] == 0x35 && mac[3] == 0x6d)
                        continue;
                    if (nic.OperationalStatus != OperationalStatus.Up) continue;
                    if (nic.NetworkInterfaceType == NetworkInterfaceType.Loopback || nic.NetworkInterfaceType == NetworkInterfaceType.Tunnel) continue;
                    bool hardware = physical != null ? physical.Contains(nic.Id) : LooksPhysical(nic);
                    if (hardware) up.Add(nic.Name);
                    IPInterfaceProperties ip = nic.GetIPProperties();
                    if (!hardware)
                    {
                        bool leadsOut = ip.GatewayAddresses.Any(g => g.Address != null && !g.Address.Equals(IPAddress.Any) && !g.Address.Equals(IPAddress.IPv6Any));
                        bool bridged = leadsOut && (nic.Description ?? "").StartsWith("Hyper-V Virtual Ethernet Adapter", StringComparison.OrdinalIgnoreCase);
                        if (!bridged) continue;
                    }
                    foreach (UnicastIPAddressInformation unicast in ip.UnicastAddresses)
                    {
                        IPAddress a = unicast.Address;
                        if (a.AddressFamily == AddressFamily.InterNetwork)
                        {
                            byte[] b = a.GetAddressBytes();
                            if (b[0] == 169 && b[1] == 254) continue;
                            v4.Add(a.ToString());
                        }
                        else if (a.AddressFamily == AddressFamily.InterNetworkV6)
                        {
                            if (a.IsIPv6LinkLocal || a.IsIPv6SiteLocal || a.IsIPv6Teredo || a.IsIPv6Multicast) continue;
                            // (without the zone a link's address would carry)
                            v6.Add(new IPAddress(a.GetAddressBytes()).ToString());
                        }
                    }
                }
                ownAdapters = up;
                addresses = string.Join(",", v4.Concat(v6).Distinct().Take(MaxAddresses).Select(a => Program.Json(a)));
            }

            [StructLayout(LayoutKind.Sequential)]
            private struct MemoryStatus
            {
                public uint Length;
                public uint MemoryLoad;
                public ulong TotalPhysical;
                public ulong AvailablePhysical;
                public ulong TotalPageFile;
                public ulong AvailablePageFile;
                public ulong TotalVirtual;
                public ulong AvailableVirtual;
                public ulong AvailableExtendedVirtual;
            }

            [DllImport("kernel32.dll", SetLastError = true)]
            [return: MarshalAs(UnmanagedType.Bool)]
            private static extern bool GlobalMemoryStatusEx(ref MemoryStatus status);

            [DllImport("kernel32.dll")]
            private static extern ulong GetTickCount64();
        }

        private static string osName;

        private static string OsName()
        {
            if (osName != null) return osName;
            try
            {
                using (RegistryKey key = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Microsoft\Windows NT\CurrentVersion"))
                {
                    string product = Convert.ToString(key.GetValue("ProductName"));
                    string build = Convert.ToString(key.GetValue("CurrentBuildNumber"));
                    int number;
                    // The registry still says "Windows 10" on Windows 11.
                    if (int.TryParse(build, out number) && number >= 22000) product = product.Replace("Windows 10", "Windows 11");
                    osName = (product + " " + build).Trim();
                }
            }
            catch (Exception)
            {
                osName = Environment.OSVersion.VersionString;
            }
            return osName;
        }

        // Json writes a text as a JSON string the NanoKVM accepts: printable
        // characters only, at most MaxText of them.
        private static string Json(string text, string suffix = "")
        {
            var sb = new StringBuilder("\"");
            int count = 0;
            foreach (char c in (text ?? "").Trim())
            {
                if (count >= MaxText - suffix.Length) break;
                if (char.IsControl(c) || char.IsSurrogate(c) || c == (char)0x2028 || c == (char)0x2029) continue;
                if (c == '"' || c == '\\') sb.Append('\\').Append(c);
                else if (c < 0x7f) sb.Append(c);
                else sb.Append("\\u").Append(((int)c).ToString("x4", CultureInfo.InvariantCulture));
                count++;
            }
            return sb.Append(suffix).Append('"').ToString();
        }

        // ---- the transports ---------------------------------------------

        private sealed class Sender
        {
            private readonly Options o;
            private SerialLink port;
            private string state = "";
            private readonly ReportPipe pipe = new ReportPipe();

            public Sender(Options o)
            {
                this.o = o;
                // The NanoKVM's own certificate is self-signed; see Post.
                ServicePointManager.SecurityProtocol |= (SecurityProtocolType)3072 | (SecurityProtocolType)12288;
                ServicePointManager.Expect100Continue = false;
            }

            private void State(string text)
            {
                if (text == state) return;
                state = text;
                Log(text);
            }

            public void Send(string report)
            {
                string serialError = null;
                if (o.Transport == "auto")
                {
                    pipe.Publish(report);
                    if (pipe.HasReader)
                    {
                        Close();
                        State("NanoKVM Agent takes the reports");
                        return;
                    }
                }
                if (o.Transport != "network")
                {
                    serialError = Serial(report);
                    if (serialError == null) return;
                    if (o.Transport == "serial") { State(serialError); return; }
                }
                string networkError = Post(report);
                if (networkError == null) return;
                State(o.Transport == "network" ? networkError : serialError + "; " + networkError);
            }

            public void Close()
            {
                if (port != null) { port.Dispose(); port = null; }
            }

            private string Serial(string report)
            {
                string name = port != null ? port.Name : o.Port;
                try
                {
                    if (port == null)
                    {
                        if (name == null) name = FindPort(o.UsbId);
                        if (name == null) return "no NanoKVM serial port (USB serial is not in its USB composition)";
                        port = new SerialLink(name);
                    }
                    // Nothing is written while nobody reads the port there:
                    // the NanoKVM's side raises the modem lines when it opens
                    // the port (the sensors set to USB serial).
                    if (!port.Ready())
                        return port.Name + ": the NanoKVM does not have the port open (its sensors are not set to USB serial)";
                    // A line of its own, whatever a write that was cut short
                    // left on the wire: the NanoKVM skips empty lines.
                    if (!port.Write(Encoding.ASCII.GetBytes("\n" + report + "\n"), 3000))
                        return port.Name + ": the NanoKVM did not take the report in time";
                    State("sending to " + port.Name);
                    return null;
                }
                catch (Exception e)
                {
                    // The port goes with every change of the NanoKVM's USB
                    // composition; it is found again at the next report.
                    bool opening = port == null;
                    Close();
                    // Windows gives a serial port to one program at a time.
                    var denied = e as System.ComponentModel.Win32Exception;
                    if (opening && denied != null && denied.NativeErrorCode == 5 /* access denied */)
                        return name + ": another program holds the port (an agent already running on this computer?)";
                    return (name ?? "serial port") + ": " + e.Message;
                }
            }

            // FindPort: the COM port of the USB device with the NanoKVM's IDs.
            private static string FindPort(string usbId)
            {
                string[] id = usbId.ToUpperInvariant().Split(':');
                string pattern = "USB\\\\VID_" + id[0] + "&PID_" + id[1] + "%";
                using (var search = new ManagementObjectSearcher(
                    "SELECT Name FROM Win32_PnPEntity WHERE PNPDeviceID LIKE '" + pattern + "' AND Name LIKE '%(COM%'"))
                {
                    foreach (ManagementBaseObject device in search.Get())
                    {
                        string name = Convert.ToString(device["Name"]);
                        int open = name.LastIndexOf("(COM", StringComparison.Ordinal), close = name.LastIndexOf(')');
                        if (open >= 0 && close > open) return name.Substring(open + 1, close - open - 1);
                    }
                }
                return null;
            }

            // The NanoKVM's address on its USB network: the adapter is known
            // by the first four bytes of its address (usb-gadget sets
            // 48:da:35:6d on the computer's side), the NanoKVM is its DHCP
            // server, or .1 of the adapter's network.
            private static string FindAddress()
            {
                foreach (NetworkInterface nic in NetworkInterface.GetAllNetworkInterfaces())
                {
                    byte[] mac = nic.GetPhysicalAddress().GetAddressBytes();
                    if (mac.Length != 6 || mac[0] != 0x48 || mac[1] != 0xda || mac[2] != 0x35 || mac[3] != 0x6d) continue;
                    if (nic.OperationalStatus != OperationalStatus.Up) continue;
                    IPInterfaceProperties ip = nic.GetIPProperties();
                    foreach (IPAddress dhcp in ip.DhcpServerAddresses)
                        if (dhcp.AddressFamily == AddressFamily.InterNetwork) return dhcp.ToString();
                    foreach (UnicastIPAddressInformation own in ip.UnicastAddresses)
                    {
                        if (own.Address.AddressFamily != AddressFamily.InterNetwork) continue;
                        byte[] b = own.Address.GetAddressBytes();
                        if (b[0] == 169 && b[1] == 254) continue; // no DHCP answer yet
                        b[3] = 1;
                        return new IPAddress(b).ToString();
                    }
                }
                return null;
            }

            private string Post(string report)
            {
                string url = o.Url;
                bool found = url == null;
                if (found)
                {
                    string address = FindAddress();
                    if (address == null) return "no NanoKVM USB network (it is not in its USB composition, or has no address yet)";
                    url = "https://" + address;
                }
                try
                {
                    var request = (HttpWebRequest)WebRequest.Create(url.TrimEnd('/') + "/api/host-sensors");
                    request.Method = "POST";
                    request.ContentType = "application/json";
                    request.Timeout = 5000;
                    request.ReadWriteTimeout = 5000;
                    request.Proxy = null; // the USB link is direct; a system proxy must not see the report
                    request.AllowAutoRedirect = false;
                    // The NanoKVM presents a certificate it made itself, for
                    // names this address is not among. On the USB link the
                    // peer is the device at the other end of the cable, and
                    // the report holds nothing secret, so for an address
                    // found on that adapter the certificate is not checked.
                    // A URL given with --network is checked as usual.
                    if (found) request.ServerCertificateValidationCallback = (s, c, ch, e) => true;
                    byte[] body = Encoding.UTF8.GetBytes(report);
                    request.ContentLength = body.Length;
                    using (Stream stream = request.GetRequestStream()) stream.Write(body, 0, body.Length);
                    using (var response = (HttpWebResponse)request.GetResponse())
                    {
                        if ((int)response.StatusCode >= 300) return url + ": " + (int)response.StatusCode;
                    }
                    State("sending to " + url);
                    return null;
                }
                catch (WebException e)
                {
                    var response = e.Response as HttpWebResponse;
                    if (response == null) return url + ": " + e.Message;
                    string text = "";
                    try
                    {
                        using (var reader = new StreamReader(response.GetResponseStream(), Encoding.UTF8))
                        {
                            var buffer = new char[200];
                            text = new string(buffer, 0, reader.Read(buffer, 0, buffer.Length));
                        }
                    }
                    catch (Exception) { }
                    return url + ": " + (int)response.StatusCode + " " + text.Trim();
                }
                catch (Exception e)
                {
                    return url + ": " + e.Message;
                }
            }
        }

        // SerialLink is the NanoKVM's COM port, written with overlapped I/O:
        // a write the NanoKVM does not take (nothing reads the port there) is
        // cancelled after its time and the port stays usable. System.IO.Ports
        // blocks in that case, in the write or in the close after it, until
        // the device is unplugged.
        private sealed class SerialLink : IDisposable
        {
            public readonly string Name;
            private readonly SafeFileHandle handle;

            public SerialLink(string name)
            {
                Name = name;
                handle = CreateFile(@"\\.\" + name, 0xC0000000 /* read, write */, 0, IntPtr.Zero, 3 /* existing */,
                                    0x40000000 /* overlapped */, IntPtr.Zero);
                if (handle.IsInvalid) throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
                // The line settings are nominal (a USB byte stream); DTR tells
                // the NanoKVM's side that somebody is there.
                EscapeCommFunction(handle, 5 /* SETDTR */);
            }

            // Ready: the device's side has the port open. A CDC ACM device
            // reports that as DSR and carrier (the Linux gadget raises both
            // when its tty is opened and drops them when it is closed).
            public bool Ready()
            {
                uint status;
                if (!GetCommModemStatus(handle, out status)) throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
                return (status & (0x20 /* DSR */ | 0x80 /* carrier */)) != 0;
            }

            // Write: true when all of data went out within the time, false
            // when the NanoKVM did not take it. Throws when the port is gone.
            public bool Write(byte[] data, int milliseconds)
            {
                PurgeComm(handle, 0x0008 /* what the NanoKVM sent: nothing is expected */);
                var done = new ManualResetEvent(false);
                var overlapped = new NativeOverlapped { EventHandle = done.SafeWaitHandle.DangerousGetHandle() };
                GCHandle pinned = GCHandle.Alloc(data, GCHandleType.Pinned);
                IntPtr ov = Marshal.AllocHGlobal(Marshal.SizeOf(typeof(NativeOverlapped)));
                Marshal.StructureToPtr(overlapped, ov, false);
                bool finished = true;
                try
                {
                    int written;
                    if (WriteFile(handle, pinned.AddrOfPinnedObject(), data.Length, out written, ov)) return written == data.Length;
                    int error = Marshal.GetLastWin32Error();
                    if (error != 997 /* pending */) throw new System.ComponentModel.Win32Exception(error);
                    if (done.WaitOne(milliseconds))
                    {
                        if (!GetOverlappedResult(handle, ov, out written, false))
                            throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
                        return written == data.Length;
                    }
                    CancelIoEx(handle, ov);
                    PurgeComm(handle, 0x0001 | 0x0004 /* abort and drop what waits to go out */);
                    // The cancelled write must end before its memory goes.
                    finished = done.WaitOne(5000);
                    if (!finished) throw new IOException("the port does not cancel a write");
                    return false;
                }
                finally
                {
                    // A write that never ended still owns the buffers: they
                    // are left to it (the port is closed and found again).
                    if (finished)
                    {
                        Marshal.FreeHGlobal(ov);
                        pinned.Free();
                        done.Dispose();
                    }
                }
            }

            public void Dispose()
            {
                handle.Dispose();
            }

            [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
            private static extern SafeFileHandle CreateFile(string name, uint access, uint share, IntPtr security, uint disposition, uint flags, IntPtr template);

            [DllImport("kernel32.dll", SetLastError = true)]
            private static extern bool WriteFile(SafeFileHandle handle, IntPtr data, int count, out int written, IntPtr overlapped);

            [DllImport("kernel32.dll", SetLastError = true)]
            private static extern bool GetOverlappedResult(SafeFileHandle handle, IntPtr overlapped, out int transferred, bool wait);

            [DllImport("kernel32.dll", SetLastError = true)]
            private static extern bool CancelIoEx(SafeFileHandle handle, IntPtr overlapped);

            [DllImport("kernel32.dll", SetLastError = true)]
            private static extern bool PurgeComm(SafeFileHandle handle, uint flags);

            [DllImport("kernel32.dll", SetLastError = true)]
            private static extern bool GetCommModemStatus(SafeFileHandle handle, out uint status);

            [DllImport("kernel32.dll", SetLastError = true)]
            private static extern bool EscapeCommFunction(SafeFileHandle handle, uint function);
        }

        // ---- start with Windows -----------------------------------------

        // UninstallAgent ends and deletes both tasks and removes the copies
        // in Program Files (unless this is that copy running).
        private static int UninstallAgent()
        {
            RemoveUserAgent();
            RemoveSensorsTask();
            string copy = InstalledCopy();
            if (!string.Equals(OwnPath(), copy, StringComparison.OrdinalIgnoreCase))
            {
                try { Retry(() => File.Delete(copy)); } catch (Exception) { }
            }
            return File.Exists(UserAgentPath()) ? 1 : 0;
        }

        private static void RemoveSensorsTask()
        {
            // Deleting a task leaves its running program: end it first.
            Schtasks("/End /TN \"" + TaskName + "\"", true);
            Schtasks("/Delete /F /TN \"" + TaskName + "\"", true);
        }

        private static string OwnPath()
        {
            return Path.GetFullPath(Process.GetCurrentProcess().MainModule.FileName);
        }

        // InstallAgent copies this program to Program Files and installs the
        // parts asked for; a part that is not is removed. options are those
        // of the sensors' task.
        private static int InstallAgent(List<string> options, bool addLog, bool sensors, bool user)
        {
            // The tasks run copies in Program Files: this exe is usually on
            // the NanoKVM's helper disk, which is read-only and goes away
            // with the USB composition.
            string exe = InstalledCopy();
            // An agent of an earlier install keeps the serial port, and the
            // copy it runs from cannot be replaced while it runs: end it.
            Schtasks("/End /TN \"" + TaskName + "\"", true);
            string self = OwnPath();
            if (!string.Equals(self, exe, StringComparison.OrdinalIgnoreCase))
            {
                Directory.CreateDirectory(Path.GetDirectoryName(exe));
                Retry(() => File.Copy(self, exe, true));
            }
            int code = 0;
            if (sensors) code = InstallSensorsTask(exe, options, addLog);
            else RemoveSensorsTask();
            if (code != 0) return code;
            if (user) return InstallUserAgent();
            RemoveUserAgent();
            return 0;
        }

        // InstallSensorsTask registers a task that runs the sensors part as
        // SYSTEM at every start of Windows, with the given options, and
        // starts it.
        private static int InstallSensorsTask(string exe, List<string> options, bool addLog)
        {
            options = options.Select(a => a.Contains(" ") ? "\"" + a + "\"" : a).ToList();
            if (addLog)
            {
                options.Add("--log");
                options.Add("\"" + Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData), "NanoKVM", "nanokvm-sensors.log") + "\"");
            }
            options.Insert(0, "run");
            int code = CreateTask(TaskName, TaskXml.Replace("{exe}", System.Security.SecurityElement.Escape(exe))
                                                   .Replace("{args}", System.Security.SecurityElement.Escape(string.Join(" ", options))));
            return code != 0 ? code : Schtasks("/Run /TN \"" + TaskName + "\"", true);
        }

        private static int CreateTask(string name, string xml)
        {
            using (Staging staging = new Staging(Path.GetDirectoryName(InstalledCopy())))
            {
                byte[] bytes = Encoding.Unicode.GetPreamble().Concat(Encoding.Unicode.GetBytes(xml)).ToArray();
                string file = staging.Add("task.xml", stream => stream.Write(bytes, 0, bytes.Length));
                return Schtasks("/Create /F /TN \"" + name + "\" /XML \"" + file + "\"", true);
            }
        }

        // Staging holds the files an elevated step hands to another program:
        // the task's definition for schtasks, the driver's installer to run.
        // The task runs as SYSTEM and the installer runs elevated, so nobody
        // without administrator rights may write them or put others in their
        // place. They do not go to the temporary directory, which the user's
        // programs write: a new directory under the agent's own in Program
        // Files (its parents are the administrators'), with a name nobody can
        // guess, open to SYSTEM and the administrators alone and inheriting
        // nothing. A file is created new, never over an existing one, and the
        // directory goes after the program that read it has ended.
        private sealed class Staging : IDisposable
        {
            private readonly string dir;

            public Staging(string root)
            {
                Directory.CreateDirectory(root);
                dir = Path.Combine(root, "staging-" + Guid.NewGuid().ToString("N"));
                if (Directory.Exists(dir) || File.Exists(dir)) throw new IOException(dir + " already exists");
                DirectorySecurity security = new DirectorySecurity();
                security.SetAccessRuleProtection(true, false);
                foreach (WellKnownSidType who in new[] { WellKnownSidType.LocalSystemSid, WellKnownSidType.BuiltinAdministratorsSid })
                {
                    security.AddAccessRule(new FileSystemAccessRule(new SecurityIdentifier(who, null), FileSystemRights.FullControl,
                        InheritanceFlags.ContainerInherit | InheritanceFlags.ObjectInherit, PropagationFlags.None, AccessControlType.Allow));
                }
                Directory.CreateDirectory(dir, security);
                if ((File.GetAttributes(dir) & FileAttributes.ReparsePoint) != 0) throw new IOException(dir + " is a link");
            }

            // Add writes a new file and returns its path.
            public string Add(string name, Action<Stream> write)
            {
                string path = Path.Combine(dir, name);
                using (FileStream file = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None)) write(file);
                return path;
            }

            public void Dispose()
            {
                try { Directory.Delete(dir, true); } catch (Exception) { }
            }
        }

        // ---- setup: the window of a double click ------------------------

        [DllImport("kernel32.dll")]
        private static extern uint GetConsoleProcessList(uint[] list, uint count);

        [DllImport("kernel32.dll")]
        private static extern bool FreeConsole();

        // The version of the installed agent, null when there is none.
        private static Version InstalledVersion()
        {
            string copy = InstalledCopy();
            if (!File.Exists(copy)) return null;
            Version version;
            return Version.TryParse(FileVersionInfo.GetVersionInfo(copy).FileVersion, out version) ? version : new Version(0, 0);
        }

        // Setup shows what is installed and offers what fits: install, update
        // an older agent, remove. It needs administrator rights and asks
        // Windows for them.
        // preview: a file to draw the window into instead of showing it for
        // a choice (setup --preview FILE.png); nothing is asked or changed.
        private static int Setup(string preview)
        {
            // A console window of our own (a double click) has no use here.
            bool ownConsole = GetConsoleProcessList(new uint[2], 2) <= 1;
            if (preview == null && !IsElevated())
            {
                try
                {
                    Process.Start(new ProcessStartInfo(Process.GetCurrentProcess().MainModule.FileName, "setup") { UseShellExecute = true, Verb = "runas" });
                    return 0;
                }
                catch (System.ComponentModel.Win32Exception)
                {
                    if (ownConsole) FreeConsole();
                    MessageBox.Show("Installing or removing the agent needs administrator rights.", Title, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return 1;
                }
            }
            if (ownConsole && preview == null) FreeConsole();
            Application.EnableVisualStyles();

            Version installed = InstalledVersion(), driver = PawnIoVersion();
            bool driverNeeded = driver == null || driver < new Version(2, 0, 0, 0);
            bool newer = installed != null && Own > installed;
            string action = null;
            CheckBox withUser, withSensors, withDriver;
            using (var form = new Form())
            {
                form.Text = Title;
                form.Font = System.Drawing.SystemFonts.MessageBoxFont;
                form.FormBorderStyle = FormBorderStyle.FixedDialog;
                form.MaximizeBox = form.MinimizeBox = false;
                form.StartPosition = FormStartPosition.CenterScreen;
                form.ShowIcon = false;
                form.AutoScaleMode = AutoScaleMode.Font;
                var layout = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 1, AutoSize = true, Padding = new Padding(16) };
                form.Controls.Add(layout);
                layout.Controls.Add(new Label
                {
                    AutoSize = true, MaximumSize = new System.Drawing.Size(460, 0), Margin = new Padding(0, 0, 0, 12),
                    Text = "NanoKVM Agent connects this computer with the NanoKVM plugged into it. It runs in the background. " +
                           "What the NanoKVM may use is chosen in its settings, and the clipboard, files and terminal also need your consent on this computer.\r\n\r\n" +
                           "This program: version " + AgentVersion + "\r\n" +
                           "Installed agent: " + (installed == null ? "none" : "version " + installed.ToString(3) +
                               (newer ? " (older)" : Own == installed ? " (the same)" : " (newer than this program)")) + "\r\n" +
                           "PawnIO driver: " + (driver == null ? "not installed" : "version " + driver)
                });
                Func<string, bool, int, CheckBox> box = (text, on, indent) =>
                {
                    var c = new CheckBox { AutoSize = true, Checked = on, Margin = new Padding(indent, 0, 0, 6), Text = text };
                    layout.Controls.Add(c);
                    return c;
                };
                // What an installed agent has is what the boxes show.
                bool carries = CarriesUserAgent();
                withUser = box("Clipboard, files and terminal, for each user who signs in", carries && (installed == null || File.Exists(UserAgentPath()) || newer), 0);
                withUser.Enabled = carries;
                withSensors = box("Sensors: temperatures, voltages, fans, load, from the start of Windows",
                                  installed == null || Schtasks("/Query /TN \"" + TaskName + "\"", true) == 0, 0);
                withDriver = box("Install the PawnIO driver (processor and board sensors need it)", driverNeeded, 20);
                withDriver.Visible = driverNeeded;
                withDriver.Enabled = withSensors.Checked;
                withSensors.CheckedChanged += (sender, e) => withDriver.Enabled = withSensors.Checked;
                var buttons = new FlowLayoutPanel { FlowDirection = FlowDirection.RightToLeft, AutoSize = true, Dock = DockStyle.Fill, Margin = new Padding(0, 6, 0, 0) };
                layout.Controls.Add(buttons);
                Func<string, string, Button> button = (text, name) =>
                {
                    var b = new Button { Text = text, AutoSize = true, MinimumSize = new System.Drawing.Size(96, 28), Margin = new Padding(8, 0, 0, 0) };
                    b.Click += (sender, e) => { action = name; form.Close(); };
                    buttons.Controls.Add(b);
                    return b;
                };
                form.CancelButton = button("Close", null);
                if (installed != null) button("Remove", "remove");
                form.AcceptButton = button(installed == null ? "Install" : newer ? "Update to " + AgentVersion : "Install again", "install");
                form.AutoSize = true;
                form.AutoSizeMode = AutoSizeMode.GrowAndShrink;
                if (preview != null)
                {
                    form.Shown += (sender, e) =>
                    {
                        using (var picture = new System.Drawing.Bitmap(form.Width, form.Height))
                        {
                            form.DrawToBitmap(picture, new System.Drawing.Rectangle(0, 0, form.Width, form.Height));
                            picture.Save(preview, System.Drawing.Imaging.ImageFormat.Png);
                        }
                        form.Close();
                    };
                }
                Application.Run(form);
                if (preview != null) return 0;
                if (!withSensors.Checked || !withDriver.Checked) driverNeeded = false;
                if (action == "install" && !withUser.Checked && !withSensors.Checked) action = installed == null ? null : "remove";
            }
            if (action == null) return 0;
            try
            {
                Cursor.Current = Cursors.WaitCursor;
                if (action == "remove")
                {
                    UninstallAgent();
                    MessageBox.Show("The agent is removed. The PawnIO driver stays: remove it in Windows' installed apps if nothing else uses it.",
                                    Title, MessageBoxButtons.OK, MessageBoxIcon.Information);
                    return 0;
                }
                if (driverNeeded) InstallDriver(true);
                int code = InstallAgent(new List<string>(), true, withSensors.Checked, withUser.Checked);
                if (code != 0) throw new InvalidOperationException("a task could not be registered (schtasks ended with " + code + ")");
                MessageBox.Show("NanoKVM Agent " + AgentVersion + " is installed and running.\r\n\r\n" +
                                "To use it: NanoKVM > Settings > Computer > NanoKVM Agent.", Title, MessageBoxButtons.OK, MessageBoxIcon.Information);
                return 0;
            }
            catch (Exception e)
            {
                MessageBox.Show(e.Message, Title, MessageBoxButtons.OK, MessageBoxIcon.Error);
                return 1;
            }
        }

        // Where the installed agent lives.
        private static string InstalledCopy()
        {
            return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "NanoKVM", "nanokvm-sensors.exe");
        }

        // InstallDriver runs the PawnIO installer this program carries, as
        // LibreHardwareMonitor does, when the driver is missing or too old
        // for the library. The driver is a system component: asked first.
        private static void InstallDriver(bool yes)
        {
            Version have = PawnIoVersion();
            if (have != null && have >= new Version(2, 0, 0, 0)) return;
            using (Stream setup = Assembly.GetExecutingAssembly().GetManifestResourceStream("pawnio/PawnIO_setup.exe"))
            {
                if (setup == null)
                {
                    Console.WriteLine("The PawnIO driver is " + (have == null ? "not installed" : "older than 2.0") +
                                      " and this build carries no installer: get it from https://pawnio.eu");
                    return;
                }
                if (!yes)
                {
                    Console.Write("The PawnIO driver (processor and board sensors) is " +
                                  (have == null ? "not installed" : "version " + have + ", older than 2.0") + ". Install it now? [Y/n] ");
                    string answer = (Console.ReadLine() ?? "n").Trim().ToLowerInvariant();
                    if (answer != "" && answer != "y" && answer != "yes") return;
                }
                using (Staging staging = new Staging(Path.GetDirectoryName(InstalledCopy())))
                {
                    string path = staging.Add("PawnIO_setup.exe", setup.CopyTo);
                    using (Process p = Process.Start(new ProcessStartInfo(path, "-install") { UseShellExecute = false }))
                    {
                        p.WaitForExit();
                        if (p.ExitCode != 0) throw new InvalidOperationException("the PawnIO installer ended with code " + p.ExitCode);
                        Console.WriteLine("PawnIO installed.");
                    }
                }
            }
        }

        // The task: at every start of Windows, as SYSTEM, without a time
        // limit, on battery too, started again a minute after a failure.
        private const string TaskXml =
@"<?xml version=""1.0"" encoding=""UTF-16""?>
<Task version=""1.2"" xmlns=""http://schemas.microsoft.com/windows/2004/02/mit/task"">
  <RegistrationInfo>
    <Description>Sends this computer's sensors to the NanoKVM plugged into it (NanoKVM OS, nanokvm-sensors).</Description>
  </RegistrationInfo>
  <Triggers>
    <BootTrigger>
      <Enabled>true</Enabled>
    </BootTrigger>
  </Triggers>
  <Principals>
    <Principal id=""Author"">
      <UserId>S-1-5-18</UserId>
      <RunLevel>HighestAvailable</RunLevel>
    </Principal>
  </Principals>
  <Settings>
    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>
    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>
    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>
    <AllowHardTerminate>true</AllowHardTerminate>
    <StartWhenAvailable>true</StartWhenAvailable>
    <AllowStartOnDemand>true</AllowStartOnDemand>
    <Enabled>true</Enabled>
    <Hidden>false</Hidden>
    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>
    <Priority>7</Priority>
    <RestartOnFailure>
      <Interval>PT1M</Interval>
      <Count>999</Count>
    </RestartOnFailure>
  </Settings>
  <Actions Context=""Author"">
    <Exec>
      <Command>{exe}</Command>
      <Arguments>{args}</Arguments>
    </Exec>
  </Actions>
</Task>";

        private static int Schtasks(string arguments, bool quiet = false)
        {
            var info = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory, "schtasks.exe"), arguments)
            {
                UseShellExecute = false, RedirectStandardOutput = quiet, RedirectStandardError = quiet
            };
            using (Process p = Process.Start(info))
            {
                if (quiet)
                {
                    p.StandardOutput.ReadToEnd();
                    p.StandardError.ReadToEnd();
                }
                p.WaitForExit();
                return p.ExitCode;
            }
        }
    }
}
