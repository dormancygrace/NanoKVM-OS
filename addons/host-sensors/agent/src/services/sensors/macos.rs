//! What this program reads of a Mac without administrator rights and
//! without private interfaces of macOS: what the computer is, the load, the
//! memory, the disks, the network and the battery. Temperatures and fans have
//! no public interface. The names are those of the script for Linux
//! (addons/host-sensors/linux/nanokvm-sensors.sh).

mod system;

use crate::protocol::SENDER_VERSION;
use serde::Serialize;
use std::{
    collections::HashMap,
    io,
    process::Command,
    sync::mpsc,
    thread,
    time::{Duration, Instant},
};
use system::{Adapter, Disk};

const INTERVAL: Duration = Duration::from_secs(5);
/// The load is the difference of two readings, so the first report comes
/// this long after the first reading.
const FIRST: Duration = Duration::from_secs(1);
/// How often the battery and the adapters' addresses are read again.
const DESCRIBE_INTERVAL: Duration = Duration::from_secs(60);
/// The bounds of the report: the characters of a text, and of the many that
/// a computer can have, the first ones.
const MAX_TEXT: usize = 96;
const MAX_DISKS: usize = 16;
const MAX_ADDRESSES: usize = 8;
const MAX_CORES: usize = 256;
const GIB: f64 = (1u64 << 30) as f64;

#[derive(Serialize)]
struct Reading {
    hw: String,
    #[serde(rename = "type")]
    part: &'static str,
    name: String,
    kind: &'static str,
    value: f64,
}

/// What the computer is. A member without a value is left out.
#[derive(Clone, Default, Serialize)]
struct Description {
    vendor: String,
    model: String,
    #[serde(skip_serializing_if = "String::is_empty")]
    serial: String,
    #[serde(skip_serializing_if = "String::is_empty")]
    bios: String,
    cpu: String,
    arch: String,
    cores: u64,
    threads: u64,
    memory: u64,
    uptime: u64,
    addresses: Vec<String>,
}

/// The report. `sensors` stays the last member: see `super::fitted`.
#[derive(Serialize)]
struct Report<'a> {
    v: u8,
    host: &'a str,
    os: &'a str,
    agent: &'a str,
    interval: u64,
    system: &'a Description,
    sensors: Vec<Reading>,
}

/// The thread that reads. It ends when this is dropped.
pub struct Source {
    _stop: mpsc::Sender<()>,
}

impl Source {
    pub fn start(report: impl Fn(&str) + Send + 'static) -> io::Result<Self> {
        let (stop, stopped) = mpsc::channel::<()>();
        thread::Builder::new()
            .name("sensors".into())
            .spawn(move || {
                let mut computer = Computer::new();
                let mut wait = FIRST;
                while stopped.recv_timeout(wait) == Err(mpsc::RecvTimeoutError::Timeout) {
                    report(&computer.report());
                    wait = INTERVAL;
                }
            })?;
        Ok(Self { _stop: stop })
    }
}

/// The computer, with the counters of the last report.
struct Computer {
    host: String,
    os: String,
    description: Description,
    described: Instant,
    battery: Option<(String, f64)>,
    adapters: Vec<Adapter>,
    ticks: Vec<system::Ticks>,
    traffic: HashMap<String, system::Traffic>,
    counted: Instant,
}

impl Computer {
    fn new() -> Self {
        let adapters = system::adapters();
        Self {
            host: clean(system::text("kern.hostname").trim_end_matches(".local")),
            os: clean(&format!(
                "macOS {} ({})",
                system::text("kern.osproductversion"),
                system::text("kern.osversion")
            )),
            description: Description {
                addresses: addresses(&adapters),
                ..describe(&hardware())
            },
            described: Instant::now(),
            battery: battery(),
            ticks: system::ticks(),
            traffic: system::traffic(&adapters),
            counted: Instant::now(),
            adapters,
        }
    }

    fn report(&mut self) -> String {
        if self.described.elapsed() >= DESCRIBE_INTERVAL {
            self.adapters = system::adapters();
            self.description.addresses = addresses(&self.adapters);
            self.battery = battery();
            self.described = Instant::now();
        }
        self.description.uptime = system::uptime();
        let mut sensors = self.load();
        sensors.extend(self.memory());
        sensors.extend(system::disks().iter().take(MAX_DISKS).flat_map(space));
        sensors.extend(self.network());
        if let Some((name, charge)) = &self.battery {
            sensors.push(reading(name, "battery", "Charge Level", "level", *charge));
        }
        let report = Report {
            v: 1,
            host: &self.host,
            os: &self.os,
            agent: &format!("nanokvm-sensors/{SENDER_VERSION} macos"),
            interval: INTERVAL.as_secs(),
            system: &self.description,
            sensors,
        };
        serde_json::to_string(&report).unwrap_or_default()
    }

    /// The processor's load since the last report, whole and by core, and
    /// the load average.
    fn load(&mut self) -> Vec<Reading> {
        let ticks = system::ticks();
        let mut readings = Vec::new();
        if ticks.len() == self.ticks.len() {
            let since: Vec<_> = ticks
                .iter()
                .zip(&self.ticks)
                .map(|(now, before)| now.since(before))
                .collect();
            let busy = since.iter().map(|ticks| ticks.0).sum();
            let total = since.iter().map(|ticks| ticks.1).sum();
            if let Some(load) = percent(busy, total) {
                readings.push(reading(&self.host, "other", "Processor load", "load", load));
            }
            for (core, (busy, total)) in since.into_iter().enumerate().take(MAX_CORES) {
                if let Some(load) = percent(busy, total) {
                    let name = format!("CPU Core #{}", core + 1);
                    readings.push(reading(&self.description.cpu, "cpu", &name, "load", load));
                }
            }
        }
        self.ticks = ticks;
        for (minutes, average) in [1, 5, 15].into_iter().zip(system::load_average()) {
            let name = format!("Load average, {minutes} min");
            readings.push(reading(&self.host, "other", &name, "factor", average));
        }
        readings
    }

    fn memory(&self) -> Vec<Reading> {
        let mut readings = Vec::new();
        let mut add = |name, kind, value| {
            readings.push(reading(&self.host, "other", name, kind, value));
        };
        let total = self.description.memory;
        if let Some(used) = system::memory_used().map(|used| used.min(total)) {
            if let Some(load) = percent(used, total) {
                add("Memory used", "load", load);
                add("Memory used", "data", used as f64 / GIB);
                add("Memory available", "data", (total - used) as f64 / GIB);
            }
        }
        // macOS makes swap files only when it needs them.
        if let Some((used, total)) = system::swap() {
            if let Some(load) = percent(used, total) {
                add("Swap used", "load", load);
                add("Swap used", "data", used as f64 / GIB);
            }
        }
        readings
    }

    /// The traffic of the adapters since the last report, in bytes a second.
    fn network(&mut self) -> Vec<Reading> {
        let traffic = system::traffic(&self.adapters);
        let seconds = self.counted.elapsed().as_secs_f64();
        self.counted = Instant::now();
        let mut readings = Vec::new();
        for adapter in &self.adapters {
            let name = &adapter.name;
            let (Some(now), Some(before)) = (traffic.get(name), self.traffic.get(name)) else {
                continue;
            };
            for (direction, now, before) in [
                ("Download Speed", now.received, before.received),
                ("Upload Speed", now.sent, before.sent),
            ] {
                // A counter that started again says nothing.
                if let Some(bytes) = now.checked_sub(before) {
                    let speed = (bytes as f64 / seconds).round();
                    readings.push(reading(name, "network", direction, "throughput", speed));
                }
            }
        }
        self.traffic = traffic;
        readings
    }
}

fn reading(hw: &str, part: &'static str, name: &str, kind: &'static str, value: f64) -> Reading {
    Reading {
        hw: clean(hw),
        part,
        name: name.to_owned(),
        kind,
        value: (value * 1000.0).round() / 1000.0,
    }
}

/// A share in percent with one decimal; None of nothing.
fn percent(part: u64, total: u64) -> Option<f64> {
    (total != 0).then(|| (part as f64 * 1000.0 / total as f64).round() / 10.0)
}

/// A text that the KVM accepts: printable ASCII of a limited length.
fn clean(text: &str) -> String {
    let text: String = text.chars().filter(|c| matches!(c, ' '..='~')).collect();
    let text = text.trim();
    text[..text.len().min(MAX_TEXT)].trim_end().to_owned()
}

fn space(disk: &Disk) -> Vec<Reading> {
    let hw = format!("{} ({})", disk.path, disk.device);
    let used = disk.total.saturating_sub(disk.free);
    let Some(load) = percent(used, disk.total) else {
        return Vec::new();
    };
    let add = |name, kind, value| reading(&hw, "storage", name, kind, value);
    vec![
        add("Used Space", "load", load),
        add("Free Space", "data", disk.free as f64 / GIB),
        add("Total Space", "data", disk.total as f64 / GIB),
    ]
}

fn addresses(adapters: &[Adapter]) -> Vec<String> {
    adapters
        .iter()
        .flat_map(|adapter| &adapter.addresses)
        .take(MAX_ADDRESSES)
        .map(ToString::to_string)
        .collect()
}

/// What `system_profiler` says of the hardware. It takes a second or so.
fn hardware() -> serde_json::Value {
    let output = Command::new("/usr/sbin/system_profiler")
        .args(["-json", "SPHardwareDataType"])
        .output();
    output
        .ok()
        .and_then(|output| serde_json::from_slice::<serde_json::Value>(&output.stdout).ok())
        .map(|report| report["SPHardwareDataType"][0].clone())
        .unwrap_or_default()
}

fn describe(hardware: &serde_json::Value) -> Description {
    let field = |name: &str| clean(hardware[name].as_str().unwrap_or_default());
    let (name, model) = (field("machine_name"), clean(&system::text("hw.model")));
    Description {
        vendor: "Apple".into(),
        model: if name.is_empty() {
            model
        } else {
            clean(&format!("{name} ({model})"))
        },
        serial: field("serial_number"),
        bios: field("boot_rom_version"),
        cpu: clean(&system::text("machdep.cpu.brand_string")),
        arch: clean(&system::text("hw.machine")),
        cores: system::number("hw.physicalcpu"),
        threads: system::number("hw.logicalcpu"),
        memory: system::number("hw.memsize"),
        ..Default::default()
    }
}

/// The name and the charge of the computer's own battery.
fn battery() -> Option<(String, f64)> {
    let output = Command::new("/usr/bin/pmset")
        .args(["-g", "batt"])
        .output()
        .ok()?;
    parse_battery(&String::from_utf8_lossy(&output.stdout))
}

/// A battery is a line such as
/// ` -InternalBattery-0 (id=1234)\t85%; discharging; 3:10 remaining`. An
/// uninterruptible power supply on USB has another name.
fn parse_battery(text: &str) -> Option<(String, f64)> {
    let line = text
        .lines()
        .find_map(|line| line.trim_start().strip_prefix("-InternalBattery"))?;
    let charge = line.split('%').next()?.rsplit('\t').next()?;
    Some((
        format!("(InternalBattery{})", line.split(' ').next()?),
        charge.trim().parse().ok()?,
    ))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_the_charge_of_the_battery() {
        let text = "Now drawing from 'Battery Power'\n -InternalBattery-0 (id=21889123)\t85%; discharging; 3:10 remaining present: true\n";
        assert_eq!(
            parse_battery(text),
            Some(("(InternalBattery-0)".into(), 85.0))
        );
        assert_eq!(parse_battery("Now drawing from 'AC Power'\n"), None);
    }

    #[test]
    fn a_text_is_printable_ascii_of_a_limited_length() {
        assert_eq!(clean(" Mac\u{a0}mini\n"), "Macmini");
        assert_eq!(clean(&"x".repeat(200)).len(), MAX_TEXT);
        assert_eq!(clean("Компьютер"), "");
    }

    #[test]
    fn a_report_describes_this_mac() {
        let mut computer = Computer::new();
        // Measure from boot. Back-to-back samples can have identical CPU counters.
        computer.ticks.fill_with(system::Ticks::default);
        let line = computer.report();
        println!("{line}");
        assert!(line.is_ascii() && line.ends_with("]}"));
        let report: serde_json::Value = serde_json::from_str(&line).unwrap();
        assert!(report["os"].as_str().unwrap().starts_with("macOS "));
        for name in ["model", "cpu", "arch"] {
            assert_ne!(report["system"][name], "", "{name}");
        }
        for name in ["cores", "threads", "memory", "uptime"] {
            assert!(report["system"][name].as_u64().unwrap() > 0, "{name}");
        }
        let value = |name: &str, kind: &str| {
            let sensors = report["sensors"].as_array().unwrap();
            let found = sensors
                .iter()
                .find(|sensor| sensor["name"] == name && sensor["kind"] == kind);
            found.unwrap_or_else(|| panic!("no {name}"))["value"]
                .as_f64()
                .unwrap()
        };
        for (name, kind) in [
            ("Processor load", "load"),
            ("CPU Core #1", "load"),
            ("Memory used", "load"),
            ("Used Space", "load"),
        ] {
            assert!((0.0..=100.0).contains(&value(name, kind)), "{name}");
        }
        assert!(value("Memory used", "data") > 0.1);
        assert!(value("Free Space", "data") < value("Total Space", "data"));
        assert!(value("Load average, 1 min", "factor") >= 0.0);
    }
}
