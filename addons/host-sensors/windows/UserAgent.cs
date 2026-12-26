// The part of NanoKVM OS Agent that runs in the signed-in user's session: the
// program nanokvm-agent.exe (addons/host-sensors/agent), which this setup
// carries, installs and starts. It owns the USB link to the NanoKVM, and it
// takes the sensor reports from this program over a named pipe.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Pipes;
using System.Linq;
using System.Reflection;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Text;
using System.Threading;

namespace NanoKvmSensors
{
    internal static partial class Program
    {
        private const string UserTaskName = "NanoKVM OS Agent";
        // The task of the builds before the program had this name.
        private const string FormerUserTaskName = "NanoKVM Agent";
        private const string UserAgentName = "nanokvm-agent";

        // The pipe with the last report. Each connection gets that report
        // and its end, so a reader that stops reading holds nothing up.
        private sealed class ReportPipe
        {
            private const string Name = "nanokvm-sensors";
            // The user's agent asks every 5 seconds.
            private static readonly TimeSpan Recent = TimeSpan.FromSeconds(20);
            private readonly object sync = new object();
            private byte[] report;
            private DateTime read = DateTime.MinValue;
            private bool started;

            public void Publish(string text)
            {
                lock (sync) report = Encoding.ASCII.GetBytes(text + "\n");
                if (started) return;
                started = true;
                new Thread(Serve) { IsBackground = true, Name = "report pipe" }.Start();
            }

            // Whether the user's agent takes the reports: then they reach the
            // NanoKVM that way and no other is tried.
            public bool HasReader
            {
                get { lock (sync) return DateTime.UtcNow - read < Recent; }
            }

            private void Serve()
            {
                string said = null;
                while (true)
                {
                    try
                    {
                        // The whole report fits the buffer: the write does
                        // not wait for the reader, and what it has not read
                        // yet stays for it after the close.
                        using (var pipe = new NamedPipeServerStream(Name, PipeDirection.Out, 1, PipeTransmissionMode.Byte,
                                                                    PipeOptions.None, 0, 1 << 18, Security()))
                        {
                            pipe.WaitForConnection();
                            byte[] data;
                            lock (sync) { data = report; read = DateTime.UtcNow; }
                            pipe.Write(data, 0, data.Length);
                        }
                        said = null;
                    }
                    catch (IOException)
                    {
                        // The reader left before it had the report.
                        Thread.Sleep(200);
                    }
                    catch (Exception e)
                    {
                        // Another program has a pipe of this name.
                        if (said != e.Message) Log("the pipe for NanoKVM OS Agent: " + e.Message);
                        said = e.Message;
                        Thread.Sleep(30000);
                    }
                }
            }

            // Every user of this computer may read the sensors, nobody over
            // the network, and only this program may offer the pipe.
            private static PipeSecurity Security()
            {
                var security = new PipeSecurity();
                security.AddAccessRule(new PipeAccessRule(new SecurityIdentifier(WellKnownSidType.NetworkSid, null),
                                                          PipeAccessRights.FullControl, AccessControlType.Deny));
                security.AddAccessRule(new PipeAccessRule(WindowsIdentity.GetCurrent().User,
                                                          PipeAccessRights.FullControl, AccessControlType.Allow));
                security.AddAccessRule(new PipeAccessRule(new SecurityIdentifier(WellKnownSidType.AuthenticatedUserSid, null),
                                                          PipeAccessRights.Read | PipeAccessRights.Synchronize, AccessControlType.Allow));
                return security;
            }
        }

        private static string UserAgentPath()
        {
            return Path.Combine(Path.GetDirectoryName(InstalledCopy()), UserAgentName + ".exe");
        }

        private static bool CarriesUserAgent()
        {
            return Assembly.GetExecutingAssembly().GetManifestResourceInfo("agent/nanokvm-agent.exe") != null;
        }

        // InstallUserAgent puts the program in Program Files and registers a
        // task that starts it for each user who signs in, with that user's
        // rights and no more, and starts it now.
        private static int InstallUserAgent()
        {
            string exe = UserAgentPath();
            Directory.CreateDirectory(Path.GetDirectoryName(exe));
            using (Stream agent = Assembly.GetExecutingAssembly().GetManifestResourceStream("agent/nanokvm-agent.exe"))
            {
                if (agent == null) throw new InvalidOperationException("this build does not carry nanokvm-agent.exe");
                Retry(() =>
                {
                    agent.Position = 0;
                    using (FileStream file = new FileStream(exe, FileMode.Create, FileAccess.Write, FileShare.None)) agent.CopyTo(file);
                });
            }
            int code = CreateTask(UserTaskName, UserTaskXml.Replace("{exe}", System.Security.SecurityElement.Escape(exe)));
            // Nobody may be signed in at the desktop; the task then starts
            // at the next sign-in.
            if (code == 0) Schtasks("/Run /TN \"" + UserTaskName + "\"", true);
            return code;
        }

        private static void RemoveUserAgent(int caller = 0)
        {
            StopUserAgent(caller);
            Schtasks("/Delete /F /TN \"" + UserTaskName + "\"", true);
            string exe = UserAgentPath();
            try { Retry(() => File.Delete(exe)); } catch (Exception) { }
        }

        // Ends the program for every user. The task's end asks it to close
        // its session with the NanoKVM; what is left after that is ended.
        private static void StopUserAgent(int caller = 0)
        {
            if (File.Exists(UserAgentPath()))
            {
                Schtasks("/End /TN \"" + UserTaskName + "\"", true);
                Schtasks("/End /TN \"" + FormerUserTaskName + "\"", true);
            }
            Schtasks("/Delete /F /TN \"" + FormerUserTaskName + "\"", true);
            EndPrograms(UserAgentName, UserAgentPath());
            // Its question whether to allow a NanoKVM is this program's
            // window. The sensors, the same program, are ended before.
            EndPrograms(Path.GetFileNameWithoutExtension(InstalledCopy()), InstalledCopy(), caller);
        }

        // EndPrograms gives the running copies of a program 5 seconds to end,
        // then ends them.
        private static void EndPrograms(string name, string exe, int caller = 0)
        {
            int self = Process.GetCurrentProcess().Id;
            for (int attempt = 0; attempt < 20; attempt++)
            {
                List<Process> left = Process.GetProcessesByName(name).Where(p => p.Id != self && p.Id != caller && RunsFrom(p, exe)).ToList();
                if (left.Count == 0) return;
                if (attempt >= 10) foreach (Process p in left) { try { p.Kill(); } catch (Exception) { } }
                Thread.Sleep(500);
            }
        }

        private static bool RunsFrom(Process p, string exe)
        {
            try { return string.Equals(p.MainModule.FileName, exe, StringComparison.OrdinalIgnoreCase); }
            catch (Exception) { return false; } // it has just ended
        }

        // Retry repeats a change of a file whose program is still ending.
        private static void Retry(Action change)
        {
            for (int attempt = 0; ; attempt++)
            {
                try { change(); return; }
                catch (Exception e) when (attempt < 10 && (e is IOException || e is UnauthorizedAccessException)) { Thread.Sleep(500); }
            }
        }

        // The task: at the sign-in of any user, as that user, without
        // administrator rights, one for each user who is signed in.
        private const string UserTaskXml =
@"<?xml version=""1.0"" encoding=""UTF-16""?>
<Task version=""1.2"" xmlns=""http://schemas.microsoft.com/windows/2004/02/mit/task"">
  <RegistrationInfo>
    <Description>The clipboard, files and a terminal of this computer for the NanoKVM plugged into it (NanoKVM OS, nanokvm-agent).</Description>
  </RegistrationInfo>
  <Triggers>
    <LogonTrigger>
      <Enabled>true</Enabled>
    </LogonTrigger>
  </Triggers>
  <Principals>
    <Principal id=""Author"">
      <GroupId>S-1-5-32-545</GroupId>
      <RunLevel>LeastPrivilege</RunLevel>
    </Principal>
  </Principals>
  <Settings>
    <MultipleInstancesPolicy>Parallel</MultipleInstancesPolicy>
    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>
    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>
    <AllowHardTerminate>true</AllowHardTerminate>
    <StartWhenAvailable>true</StartWhenAvailable>
    <AllowStartOnDemand>true</AllowStartOnDemand>
    <Enabled>true</Enabled>
    <Hidden>false</Hidden>
    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>
    <Priority>7</Priority>
  </Settings>
  <Actions Context=""Author"">
    <Exec>
      <Command>{exe}</Command>
      <Arguments>--run</Arguments>
    </Exec>
  </Actions>
</Task>";
    }
}
