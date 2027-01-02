// The computer's own log for the NanoKVM: the System and the Application log
// of Windows. Nothing is read until the NanoKVM asks. NanoKVM OS Agent of the
// user's session asks over a named pipe; on the USB network this program sends
// by itself. The Security log is never read.
using System;
using System.Collections.Generic;
using System.Diagnostics.Eventing.Reader;
using System.Globalization;
using System.IO;
using System.IO.Pipes;
using System.Linq;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace NanoKvmSensors
{
    internal static partial class Program
    {
        // Answers each question with the events after a place in the logs, the
        // cursor: the numbers of the last event of each, as "S120:A77". While
        // some of what there was at the first question has not been sent yet,
        // it has the numbers at which that ends too: "S120:A77:H500:300".
        private sealed class LogReader
        {
            private static readonly string[] Channels = { "System", "Application" };
            private static readonly Regex CursorForm = new Regex("^S([0-9]{1,18}):A([0-9]{1,18})(?::H([0-9]{1,18}):([0-9]{1,18}))?$", RegexOptions.CultureInvariant);
            // One answer, and its size in the protocol's message of 64 KiB.
            private const int MaxEntries = 200, MaxBytes = 56 << 10;
            private const int MaxText = 8 << 10;
            // What the first question gets of the last day, and what waits for
            // the NanoKVM: of more, the oldest are left out.
            private const int FirstEntries = 500, MaxWaiting = 2000;
            private const string LastDay = "TimeCreated[timediff(@SystemTime) <= 86400000]";

            private sealed class Entry
            {
                public int Channel;
                public long Id;
                public DateTime Time;
                public string Json;
            }

            private readonly object sync = new object();
            private readonly Queue<Entry> waiting = new Queue<Entry>();
            private readonly long[] cursor = new long[Channels.Length];
            // Events up to these were there at the first question.
            private readonly long[] history = new long[Channels.Length];
            private List<EventLogWatcher> watchers;
            private uint skipped;
            private int level;
            // The last answer: the next question follows it, or is the same
            // again when it had nothing.
            private string lastAfter, lastCursor;
            private bool lastEmpty;
            private string said;

            public string Read(int wantedLevel, string after, out bool empty)
            {
                lock (sync)
                {
                    bool follows = watchers != null && wantedLevel == level &&
                                   (after == lastCursor || (lastEmpty && after == lastAfter));
                    string state = "";
                    if (!follows)
                    {
                        try { Start(wantedLevel, after); said = null; }
                        catch (Exception e)
                        {
                            Stop();
                            if (said != e.Message) Log("the event logs: " + e.Message);
                            said = e.Message;
                            state = "unavailable";
                        }
                    }
                    var batch = new List<Entry>();
                    int size = 0;
                    while (waiting.Count > 0 && batch.Count < MaxEntries)
                    {
                        size += Encoding.UTF8.GetByteCount(waiting.Peek().Json) + 1;
                        if (size > MaxBytes && batch.Count > 0) break;
                        Entry next = waiting.Dequeue();
                        cursor[next.Channel] = Math.Max(cursor[next.Channel], next.Id);
                        batch.Add(next);
                    }
                    empty = batch.Count == 0;
                    lastAfter = after;
                    lastEmpty = empty;
                    lastCursor = state.Length > 0 ? after : Place();
                    string text = "{\"after\":" + Quote(after) + ",\"cursor\":" + Quote(lastCursor) + ",\"state\":\"" + state + "\",\"skipped\":" +
                                  (empty ? 0 : skipped) + ",\"entries\":[" + string.Join(",", batch.OrderBy(e => e.Time).Select(e => e.Json)) + "]}";
                    if (!empty) skipped = 0;
                    return text;
                }
            }

            private string Place()
            {
                string place = "S" + cursor[0] + ":A" + cursor[1];
                return cursor[0] < history[0] || cursor[1] < history[1] ? place + ":H" + history[0] + ":" + history[1] : place;
            }

            public void Stop()
            {
                List<EventLogWatcher> old;
                lock (sync)
                {
                    old = watchers;
                    watchers = null;
                    waiting.Clear();
                    skipped = 0;
                }
                if (old == null) return;
                // A watcher's end waits for its event, and that for the lock.
                ThreadPool.QueueUserWorkItem(_ =>
                {
                    foreach (EventLogWatcher w in old) try { w.Dispose(); } catch (Exception) { }
                });
            }

            private static string Query(int level, string also = null)
            {
                // Critical, error, warning, then information (4, and 0 of the
                // programs that give none) and verbose.
                string levels = "Level=1";
                if (level >= 3) levels += " or Level=2";
                if (level >= 4) levels += " or Level=3";
                if (level >= 6) levels += " or Level=4 or Level=0";
                if (level >= 7) levels += " or Level=5";
                return "*[System[(" + levels + ")" + (also != null ? " and " + also : "") + "]]";
            }

            private static EventLogReader Backwards(string channel, string query)
            {
                return new EventLogReader(new EventLogQuery(channel, PathType.LogName, query) { ReverseDirection = true });
            }

            // What there is after the cursor, and then what comes.
            private void Start(int wantedLevel, string after)
            {
                Stop();
                level = wantedLevel;
                Match place = CursorForm.Match(after);
                var found = new List<Entry>();
                var newest = new long[Channels.Length];
                var end = new EventBookmark[Channels.Length];
                int most = place.Success ? MaxWaiting : FirstEntries;
                uint left = 0;
                for (int c = 0; c < Channels.Length; c++)
                {
                    using (EventLogReader reader = Backwards(Channels[c], "*"))
                    using (EventRecord last = reader.ReadEvent())
                    {
                        newest[c] = last != null ? last.RecordId ?? 0 : 0;
                        end[c] = last != null ? last.Bookmark : null;
                    }
                    long from = place.Success ? long.Parse(place.Groups[c + 1].Value, CultureInfo.InvariantCulture) : -1;
                    // Another computer's cursor, or a log that was cleared.
                    if (from > newest[c]) from = -1;
                    Group until = place.Groups[c + 3];
                    history[c] = from < 0 ? newest[c] : until.Success ? long.Parse(until.Value, CultureInfo.InvariantCulture) : 0;
                    string range = (from >= 0 ? "EventRecordID>" + from : LastDay) + " and EventRecordID<=" + newest[c];
                    int count = 0;
                    using (EventLogReader reader = Backwards(Channels[c], Query(level, range)))
                    {
                        for (EventRecord record; (record = reader.ReadEvent()) != null;)
                        {
                            using (record)
                            {
                                if (count++ < most) found.Add(Describe(c, record, (record.RecordId ?? 0) > history[c]));
                                else if (place.Success) left++;
                                else break;
                            }
                        }
                    }
                    cursor[c] = newest[c];
                }
                found = found.OrderByDescending(e => e.Time).ThenByDescending(e => e.Id).ToList();
                if (found.Count > most)
                {
                    if (place.Success) left += (uint)(found.Count - most);
                    found.RemoveRange(most, found.Count - most);
                }
                found.Reverse();
                // The clocks can go back. Within each channel send in record
                // order, so a batch cannot acknowledge an event still waiting.
                // Read orders the events of the batch by time for display.
                var byChannel = found.GroupBy(e => e.Channel).ToDictionary(g => g.Key, g => new Queue<Entry>(g.OrderBy(e => e.Id)));
                foreach (Entry slot in found)
                {
                    Entry e = byChannel[slot.Channel].Dequeue();
                    cursor[e.Channel] = Math.Min(cursor[e.Channel], e.Id - 1);
                    waiting.Enqueue(e);
                }
                skipped = left;
                watchers = new List<EventLogWatcher>();
                for (int c = 0; c < Channels.Length; c++)
                {
                    int channel = c;
                    // What is to come has no number yet that a query could
                    // go by: the place is given as a bookmark. An empty log
                    // has none, and is read from its beginning.
                    var query = new EventLogQuery(Channels[c], PathType.LogName, Query(level));
                    var watcher = new EventLogWatcher(query, end[c], end[c] == null);
                    watcher.EventRecordWritten += (s, e) => Arrived(watcher, channel, e);
                    watchers.Add(watcher);
                    watcher.Enabled = true;
                }
            }

            private void Arrived(EventLogWatcher from, int channel, EventRecordWrittenEventArgs args)
            {
                if (args.EventRecord == null)
                {
                    // The subscription has ended, as when the log is cleared:
                    // the next question starts it again.
                    lock (sync) if (watchers != null && watchers.Contains(from)) Stop();
                    return;
                }
                Entry entry;
                using (args.EventRecord)
                {
                    try { entry = Describe(channel, args.EventRecord, true); }
                    catch (Exception) { return; }
                }
                lock (sync)
                {
                    if (watchers == null || !watchers.Contains(from)) return;
                    if (waiting.Count >= MaxWaiting) { waiting.Dequeue(); skipped++; }
                    waiting.Enqueue(entry);
                }
            }

            // isNew: it was written after the NanoKVM's first question.
            private static Entry Describe(int channel, EventRecord record, bool isNew)
            {
                DateTime time = (record.TimeCreated ?? DateTime.UtcNow).ToUniversalTime();
                int severity;
                switch (record.Level ?? 0)
                {
                    case 1: severity = 2; break;
                    case 2: severity = 3; break;
                    case 3: severity = 4; break;
                    case 5: severity = 7; break;
                    default: severity = 6; break;
                }
                string text = null;
                try { text = record.FormatDescription(); } catch (EventLogException) { }
                // The program that describes the event is not installed any
                // more: what the event itself carries.
                if (string.IsNullOrWhiteSpace(text))
                    text = "(no description) " + string.Join(" | ", record.Properties.Select(p => Convert.ToString(p.Value, CultureInfo.InvariantCulture)));
                bool cut = text.Length > MaxText;
                if (cut) text = text.Substring(0, MaxText);
                // The NanoKVM keeps 8 KiB, and a message has to take it.
                while (Encoding.UTF8.GetByteCount(text) > MaxText) { cut = true; text = text.Substring(0, text.Length * 3 / 4); }
                long ms = (time.Ticks - 621355968000000000L) / TimeSpan.TicksPerMillisecond;
                return new Entry
                {
                    Channel = channel, Id = record.RecordId ?? 0, Time = time,
                    Json = "{\"t\":" + ms + ",\"l\":" + severity + ",\"s\":" + Quote(record.ProviderName) + ",\"h\":" + Quote(record.MachineName) +
                           ",\"c\":\"" + record.Id + "\",\"m\":" + Quote(text) + (cut ? ",\"x\":true" : "") + (isNew ? ",\"n\":true}" : "}")
                };
            }

            // JSON text, with what is no valid Unicode replaced.
            private static string Quote(string text)
            {
                var sb = new StringBuilder("\"");
                text = text ?? "";
                for (int i = 0; i < text.Length; i++)
                {
                    char c = text[i];
                    if (c == '"' || c == '\\') sb.Append('\\').Append(c);
                    else if (c == '\n') sb.Append("\\n");
                    else if (c == '\t') sb.Append("\\t");
                    else if (c < ' ' || c == 0x7f) continue;
                    else if (char.IsHighSurrogate(c) && i + 1 < text.Length && char.IsLowSurrogate(text[i + 1])) sb.Append(c).Append(text[++i]);
                    else sb.Append(char.IsSurrogate(c) ? '\uFFFD' : c);
                }
                return sb.Append('"').ToString();
            }
        }

        // The pipe over which NanoKVM OS Agent asks: a line of JSON with the
        // level and the cursor, one answer, and the end.
        private sealed class LogPipe
        {
            private const string Name = "nanokvm-logs";
            private static readonly Regex Question = new Regex("^\\{\"level\":([0-7]),\"after\":\"([!#-\\[\\]-~]{0,512})\"\\}$", RegexOptions.CultureInvariant);
            private readonly LogReader logs;
            private DateTime asked;

            public LogPipe(LogReader logs) { this.logs = logs; }

            public void Start() { new Thread(Serve) { IsBackground = true, Name = "log pipe" }.Start(); }

            private void Serve()
            {
                string said = null;
                // Nobody asks any more: the logs are not followed for nobody.
                var idle = new Timer(_ => { if (DateTime.UtcNow - asked > TimeSpan.FromMinutes(5)) { asked = DateTime.MaxValue; logs.Stop(); } });
                while (true)
                {
                    try
                    {
                        using (var pipe = new NamedPipeServerStream(Name, PipeDirection.InOut, 1, PipeTransmissionMode.Byte,
                                                                    PipeOptions.Asynchronous, 4096, 1 << 18, Security()))
                        {
                            pipe.WaitForConnection();
                            Match question = Question.Match(ReadLine(pipe));
                            if (!question.Success) continue;
                            asked = DateTime.UtcNow;
                            idle.Change(TimeSpan.FromMinutes(1), TimeSpan.FromMinutes(1));
                            bool empty;
                            byte[] answer = Encoding.UTF8.GetBytes(logs.Read(int.Parse(question.Groups[1].Value, CultureInfo.InvariantCulture),
                                                                             question.Groups[2].Value, out empty));
                            // It fits the buffer, so a reader that stops
                            // reading holds nothing up.
                            pipe.Write(answer, 0, answer.Length);
                        }
                        said = null;
                    }
                    catch (IOException)
                    {
                        Thread.Sleep(200);
                    }
                    catch (Exception e)
                    {
                        if (said != e.Message) Log("the log pipe for NanoKVM OS Agent: " + e.Message);
                        said = e.Message;
                        Thread.Sleep(30000);
                    }
                }
            }

            // The question, which has to come within two seconds.
            private static string ReadLine(Stream pipe)
            {
                var line = new StringBuilder();
                var buffer = new byte[1024];
                DateTime end = DateTime.UtcNow.AddSeconds(2);
                while (line.Length < 1024)
                {
                    IAsyncResult read = pipe.BeginRead(buffer, 0, buffer.Length, null, null);
                    TimeSpan left = end - DateTime.UtcNow;
                    if (left <= TimeSpan.Zero || !read.AsyncWaitHandle.WaitOne(left)) return "";
                    int count = pipe.EndRead(read);
                    if (count == 0) return "";
                    line.Append(Encoding.ASCII.GetString(buffer, 0, count));
                    if (buffer[count - 1] == '\n') return line.ToString(0, line.Length - 1);
                }
                return "";
            }

            // Who is signed in at this computer and its administrators may
            // read these two logs in the Event Viewer too. Nobody else may
            // here, and nobody over the network.
            private static PipeSecurity Security()
            {
                var security = new PipeSecurity();
                security.AddAccessRule(new PipeAccessRule(new SecurityIdentifier(WellKnownSidType.NetworkSid, null),
                                                          PipeAccessRights.FullControl, AccessControlType.Deny));
                security.AddAccessRule(new PipeAccessRule(WindowsIdentity.GetCurrent().User,
                                                          PipeAccessRights.FullControl, AccessControlType.Allow));
                foreach (WellKnownSidType who in new[] { WellKnownSidType.InteractiveSid, WellKnownSidType.BuiltinAdministratorsSid })
                    security.AddAccessRule(new PipeAccessRule(new SecurityIdentifier(who, null),
                                                              PipeAccessRights.ReadWrite | PipeAccessRights.Synchronize, AccessControlType.Allow));
                return security;
            }
        }

        // Sends the log over the USB network for as long as the NanoKVM's
        // answers ask for it ("logs LEVEL CURSOR").
        private sealed class LogSender
        {
            private static readonly TimeSpan Silence = TimeSpan.FromSeconds(60);
            private readonly LogReader logs;
            private readonly object sync = new object();
            private string url;
            private bool found, running, wanted;
            private int level, subscription;
            private string after;

            public LogSender(LogReader logs) { this.logs = logs; }

            public void Follow(string address, bool wasFound, string answer)
            {
                lock (sync)
                {
                    // The log replies carry a newer cursor than a simultaneous sensor report.
                    if (running && wanted && url == address && found == wasFound && answer.StartsWith("logs ", StringComparison.Ordinal)) return;
                    subscription++;
                    url = address;
                    found = wasFound;
                    if (!Take(answer) || running) return;
                    running = true;
                    new Thread(Run) { IsBackground = true, Name = "log sender" }.Start();
                }
            }

            public void Stop() { lock (sync) wanted = false; }

            private bool Take(string answer)
            {
                string[] words = answer.TrimEnd('\n').Split(' ');
                wanted = words.Length == 3 && words[0] == "logs" && int.TryParse(words[1], out level);
                if (wanted) after = words[2];
                return wanted;
            }

            private void Run()
            {
                DateTime sent = DateTime.MinValue;
                while (true)
                {
                    string to, from;
                    bool own;
                    int up, current;
                    lock (sync)
                    {
                        if (!wanted) { logs.Stop(); running = false; return; }
                        current = subscription;
                        to = url; own = found; from = after; up = level;
                    }
                    bool empty;
                    string batch = logs.Read(up, from, out empty);
                    lock (sync) if (!wanted || current != subscription) continue;
                    if (!empty || DateTime.UtcNow - sent > Silence)
                    {
                        string answer;
                        string error = Sender.Request(to, own, "/api/host-logs", batch, out answer);
                        sent = DateTime.UtcNow;
                        lock (sync)
                        {
                            // A late reply cannot restart a stopped or superseded subscription.
                            if (!wanted || current != subscription) continue;
                            if (error != null || !Take(answer)) { wanted = false; continue; }
                        }
                    }
                    Thread.Sleep(1000);
                }
            }
        }
    }
}
