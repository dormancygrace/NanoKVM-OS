//! The readings from the kernel of macOS: sysctl, the Mach host, the mounted
//! file systems and the network interfaces.

use std::{
    collections::HashMap,
    ffi::{CStr, CString},
    mem, net,
    ptr::{self, addr_of},
    time::{SystemTime, UNIX_EPOCH},
};

/// The start of the hardware address of the KVM's own USB network adapter.
const KVM_ADAPTER: [u8; 4] = [0x48, 0xda, 0x35, 0x6d];

/// The value of a sysctl by its name; None when this Mac does not have it or
/// it has another size.
fn sysctl<T>(name: &str) -> Option<T> {
    let name = CString::new(name).ok()?;
    let mut value = mem::MaybeUninit::<T>::zeroed();
    let mut size = mem::size_of::<T>();
    // SAFETY: the kernel writes at most `size` bytes, the size of the value.
    // The types that this file reads allow every content.
    unsafe {
        let status = libc::sysctlbyname(
            name.as_ptr(),
            value.as_mut_ptr().cast(),
            &mut size,
            ptr::null_mut(),
            0,
        );
        (status == 0 && size == mem::size_of::<T>()).then(|| value.assume_init())
    }
}

/// A whole number, which the kernel keeps in 32 or in 64 bits; 0 when this
/// Mac does not have it.
pub fn number(name: &str) -> u64 {
    sysctl::<u64>(name)
        .or_else(|| sysctl::<u32>(name).map(u64::from))
        .unwrap_or(0)
}

/// A text; empty when this Mac does not have it.
pub fn text(name: &str) -> String {
    let Ok(name) = CString::new(name) else {
        return String::new();
    };
    let mut value = [0u8; 256];
    let mut size = value.len();
    // SAFETY: the kernel writes at most `size` bytes, the size of the buffer.
    let status = unsafe {
        libc::sysctlbyname(
            name.as_ptr(),
            value.as_mut_ptr().cast(),
            &mut size,
            ptr::null_mut(),
            0,
        )
    };
    if status != 0 {
        return String::new();
    }
    CStr::from_bytes_until_nul(&value)
        .map(|text| text.to_string_lossy().into_owned())
        .unwrap_or_default()
}

/// The seconds since the system started.
pub fn uptime() -> u64 {
    let now = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map_or(0, |since| since.as_secs());
    sysctl::<libc::timeval>("kern.boottime")
        .map_or(0, |start| now.saturating_sub(start.tv_sec as u64))
}

pub fn load_average() -> Vec<f64> {
    let mut averages = [0.0; 3];
    // SAFETY: the array has room for three numbers.
    let count = unsafe { libc::getloadavg(averages.as_mut_ptr(), 3) };
    averages[..count.clamp(0, 3) as usize].to_vec()
}

/// The port of the Mach host. The kernel counts each call of
/// `mach_host_self` as a reference to give back, so there is one.
fn host() -> libc::mach_port_t {
    static HOST: std::sync::OnceLock<libc::mach_port_t> = std::sync::OnceLock::new();
    // SAFETY: the call has no conditions.
    #[allow(deprecated)] // libc names another crate for the same function.
    *HOST.get_or_init(|| unsafe { libc::mach_host_self() })
}

/// The ticks that a core has spent in each state since the start.
#[cfg_attr(test, derive(Default))]
pub struct Ticks([u32; libc::CPU_STATE_MAX as usize]);

impl Ticks {
    /// The busy ticks and all ticks since `before`. The counters start again
    /// at zero after 32 bits.
    pub fn since(&self, before: &Self) -> (u64, u64) {
        let state = |state: usize| u64::from(self.0[state].wrapping_sub(before.0[state]));
        let total = (0..self.0.len()).map(state).sum();
        (total - state(libc::CPU_STATE_IDLE as usize), total)
    }
}

/// The ticks of each core.
pub fn ticks() -> Vec<Ticks> {
    let (mut cores, mut info, mut size) = (0, ptr::null_mut(), 0);
    // SAFETY: on success the kernel gives a new block of memory with one
    // `processor_cpu_load_info` a core, which this function gives back.
    unsafe {
        let status = libc::host_processor_info(
            host(),
            libc::PROCESSOR_CPU_LOAD_INFO,
            &mut cores,
            &mut info,
            &mut size,
        );
        if status != libc::KERN_SUCCESS || info.is_null() {
            return Vec::new();
        }
        let loads = info.cast::<libc::processor_cpu_load_info>();
        let ticks = (0..cores as usize)
            .map(|core| Ticks((*loads.add(core)).cpu_ticks))
            .collect();
        #[allow(deprecated)]
        libc::vm_deallocate(
            libc::mach_task_self(),
            info as libc::vm_address_t,
            size as usize * mem::size_of::<libc::integer_t>(),
        );
        ticks
    }
}

/// The memory in use in bytes, as Activity Monitor counts it: the memory of
/// programs, of the kernel, and what is compressed. The rest holds copies of
/// files, which macOS gives up when a program needs memory.
pub fn memory_used() -> Option<u64> {
    let mut size =
        (mem::size_of::<libc::vm_statistics64>() / mem::size_of::<libc::integer_t>()) as u32;
    let mut memory = mem::MaybeUninit::<libc::vm_statistics64>::zeroed();
    // SAFETY: the kernel writes at most `size` numbers, the size of the
    // structure, and an older kernel fewer.
    let memory = unsafe {
        let status = libc::host_statistics64(
            host(),
            libc::HOST_VM_INFO64,
            memory.as_mut_ptr().cast(),
            &mut size,
        );
        if status != libc::KERN_SUCCESS {
            return None;
        }
        memory.assume_init()
    };
    let programs =
        u64::from(memory.internal_page_count).saturating_sub(u64::from(memory.purgeable_count));
    let pages = programs + u64::from(memory.wire_count) + u64::from(memory.compressor_page_count);
    Some(pages * number("hw.pagesize"))
}

/// The used and the whole swap in bytes.
pub fn swap() -> Option<(u64, u64)> {
    sysctl::<libc::xsw_usage>("vm.swapusage").map(|swap| (swap.xsu_used, swap.xsu_total))
}

/// The space of a file system in bytes.
pub struct Disk {
    pub path: String,
    pub device: String,
    pub total: u64,
    pub free: u64,
}

/// The mounted file systems of this computer's disks, each disk one time.
/// The volumes of one APFS container share its space, so the container
/// counts as the disk. Left out: network mounts, the system's hidden volumes,
/// and what cannot be written to, such as disk images and the KVM's helper
/// disk. The root is such a volume too, but it stands for the system's disk.
pub fn disks() -> Vec<Disk> {
    let mut disks: Vec<Disk> = Vec::new();
    for mount in mounts() {
        // SAFETY: the kernel ends each of these texts with a zero.
        let text = |text: &[libc::c_char]| unsafe {
            CStr::from_ptr(text.as_ptr()).to_string_lossy().into_owned()
        };
        let path = text(&mount.f_mntonname);
        let source = text(&mount.f_mntfromname);
        let has = |flag: libc::c_int| mount.f_flags & flag as u32 != 0;
        let hidden = has(libc::MNT_DONTBROWSE) || has(libc::MNT_RDONLY);
        let Some(device) = source.strip_prefix("/dev/") else {
            continue;
        };
        if !has(libc::MNT_LOCAL) || (path != "/" && hidden) {
            continue;
        }
        let device = if text(&mount.f_fstypename) == "apfs" {
            container(device)
        } else {
            device
        };
        if disks.iter().any(|disk| disk.device == device) {
            continue;
        }
        let block = u64::from(mount.f_bsize);
        disks.push(Disk {
            path,
            device: device.to_owned(),
            total: mount.f_blocks.saturating_mul(block),
            free: mount.f_bavail.saturating_mul(block),
        });
    }
    disks
}

/// `disk3` of `disk3s1s1`.
fn container(device: &str) -> &str {
    let number = device.strip_prefix("disk").unwrap_or_default();
    let digits = number.bytes().take_while(u8::is_ascii_digit).count();
    if digits == 0 {
        return device;
    }
    &device[.."disk".len() + digits]
}

/// Every mount, as the kernel last knew it: a server that does not answer is
/// not asked.
fn mounts() -> Vec<libc::statfs> {
    // SAFETY: without a buffer the call gives the number of mounts. Then it
    // writes at most the size of the buffer, and `statfs` allows every
    // content.
    unsafe {
        let count = libc::getfsstat(ptr::null_mut(), 0, libc::MNT_NOWAIT);
        // Room for a disk that is mounted meanwhile.
        let mut mounts = vec![mem::zeroed::<libc::statfs>(); count.max(0) as usize + 4];
        let size = mem::size_of_val(mounts.as_slice()) as libc::c_int;
        let count = libc::getfsstat(mounts.as_mut_ptr(), size, libc::MNT_NOWAIT);
        mounts.truncate(count.max(0) as usize);
        mounts
    }
}

/// A network adapter of the computer with the addresses that others reach.
pub struct Adapter {
    pub name: String,
    pub addresses: Vec<net::IpAddr>,
}

/// The computer's own adapters that have an address, by name. macOS names
/// Ethernet and Wi-Fi adapters `en` and a number, and tunnels, bridges and
/// its internal interfaces otherwise. The KVM's adapter is left out.
pub fn adapters() -> Vec<Adapter> {
    let mut list = ptr::null_mut();
    // SAFETY: on success the call gives a list that `freeifaddrs` takes back.
    if unsafe { libc::getifaddrs(&mut list) } != 0 {
        return Vec::new();
    }
    let mut adapters: Vec<Adapter> = Vec::new();
    let mut kvm = Vec::new();
    let mut next = list;
    // SAFETY: the list ends with a null pointer, and its names are texts.
    while let Some(entry) = unsafe { next.as_ref() } {
        next = entry.ifa_next;
        let name = unsafe { CStr::from_ptr(entry.ifa_name) }.to_string_lossy();
        let own = name
            .strip_prefix("en")
            .is_some_and(|number| number.bytes().all(|byte| byte.is_ascii_digit()));
        if !own || entry.ifa_flags & libc::IFF_UP as u32 == 0 || entry.ifa_addr.is_null() {
            continue;
        }
        // SAFETY: the family of an address says which structure it is.
        if unsafe { is_kvm(entry.ifa_addr) } {
            kvm.push(name.into_owned());
        } else if let Some(address) = unsafe { address(entry.ifa_addr) } {
            match adapters.iter_mut().find(|adapter| adapter.name == name) {
                Some(adapter) => adapter.addresses.push(address),
                None => adapters.push(Adapter {
                    name: name.into_owned(),
                    addresses: vec![address],
                }),
            }
        }
    }
    // SAFETY: nothing refers to the list any more.
    unsafe { libc::freeifaddrs(list) };
    adapters.retain(|adapter| !kvm.contains(&adapter.name));
    adapters
}

/// Whether this is the hardware address of the KVM's USB network adapter.
///
/// # Safety
/// `address` is an address of `getifaddrs`.
unsafe fn is_kvm(address: *const libc::sockaddr) -> bool {
    if libc::c_int::from((*address).sa_family) != libc::AF_LINK {
        return false;
    }
    let link = address.cast::<libc::sockaddr_dl>();
    // The hardware address follows the name in `sdl_data`, which can be
    // longer than the structure says.
    if usize::from((*link).sdl_alen) < KVM_ADAPTER.len() {
        return false;
    }
    let start = addr_of!((*link).sdl_data)
        .cast::<u8>()
        .add(usize::from((*link).sdl_nlen));
    ptr::read_unaligned(start.cast::<[u8; 4]>()) == KVM_ADAPTER
}

/// An address that is not of the link alone.
///
/// # Safety
/// `address` is an address of `getifaddrs`.
unsafe fn address(address: *const libc::sockaddr) -> Option<net::IpAddr> {
    match libc::c_int::from((*address).sa_family) {
        libc::AF_INET => {
            let address = ptr::read_unaligned(address.cast::<libc::sockaddr_in>());
            let address = net::Ipv4Addr::from(u32::from_be(address.sin_addr.s_addr));
            (!address.is_link_local()).then_some(address.into())
        }
        libc::AF_INET6 => {
            let address = ptr::read_unaligned(address.cast::<libc::sockaddr_in6>());
            let address = net::Ipv6Addr::from(address.sin6_addr.s6_addr);
            (!address.is_unicast_link_local()).then_some(address.into())
        }
        _ => None,
    }
}

/// The bytes that an adapter has carried.
#[derive(Clone, Copy)]
pub struct Traffic {
    pub received: u64,
    pub sent: u64,
}

/// The traffic of each of `adapters` by name.
pub fn traffic(adapters: &[Adapter]) -> HashMap<String, Traffic> {
    let counters = counters();
    adapters
        .iter()
        .filter_map(|adapter| Some((adapter.name.clone(), *counters.get(&adapter.name)?)))
        .collect()
}

/// The traffic of every interface by name, from the kernel's list with the
/// counters of 64 bits.
fn counters() -> HashMap<String, Traffic> {
    let list = interface_list();
    let mut counters = HashMap::new();
    let mut rest = list.as_slice();
    // Each message starts with its length in two bytes, a version and a type.
    while let [low, high, _, kind, ..] = *rest {
        let length = usize::from(u16::from_ne_bytes([low, high]));
        let Some(message) = rest.get(..length).filter(|_| length != 0) else {
            break;
        };
        if libc::c_int::from(kind) == libc::RTM_IFINFO2
            && length >= mem::size_of::<libc::if_msghdr2>()
        {
            // SAFETY: the message is as long as the structure, which allows
            // every content.
            let header: libc::if_msghdr2 = unsafe { ptr::read_unaligned(message.as_ptr().cast()) };
            if let Some(name) = interface_name(header.ifm_index) {
                let traffic = Traffic {
                    received: header.ifm_data.ifi_ibytes,
                    sent: header.ifm_data.ifi_obytes,
                };
                counters.insert(name, traffic);
            }
        }
        rest = &rest[length..];
    }
    counters
}

fn interface_list() -> Vec<u8> {
    let mut name = [libc::CTL_NET, libc::PF_ROUTE, 0, 0, libc::NET_RT_IFLIST2, 0];
    let mut size = 0;
    // SAFETY: without a buffer the call gives the size of the list. Then it
    // writes at most the size of the buffer.
    unsafe {
        let mut ask = |buffer: *mut libc::c_void, size: &mut usize| {
            libc::sysctl(
                name.as_mut_ptr(),
                name.len() as u32,
                buffer,
                size,
                ptr::null_mut(),
                0,
            )
        };
        if ask(ptr::null_mut(), &mut size) != 0 {
            return Vec::new();
        }
        let mut list = vec![0; size];
        if ask(list.as_mut_ptr().cast(), &mut size) != 0 {
            return Vec::new();
        }
        list.truncate(size);
        list
    }
}

fn interface_name(index: u16) -> Option<String> {
    let mut name = [0; libc::IF_NAMESIZE];
    // SAFETY: the buffer has the size that the call needs, and the call ends
    // the name with a zero.
    unsafe {
        if libc::if_indextoname(index.into(), name.as_mut_ptr()).is_null() {
            return None;
        }
        Some(CStr::from_ptr(name.as_ptr()).to_string_lossy().into_owned())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_volumes_of_a_container_are_one_disk() {
        assert_eq!(container("disk3s1s1"), "disk3");
        assert_eq!(container("disk12s5"), "disk12");
        assert_eq!(container("other"), "other");
    }

    #[test]
    fn the_root_is_a_disk() {
        let disks = disks();
        assert!(disks.iter().any(|disk| disk.path == "/" && disk.total > 0));
    }

    #[test]
    fn counts_the_traffic_of_the_loopback() {
        let received = || counters()["lo0"].received;
        let before = received();
        let to = net::UdpSocket::bind("127.0.0.1:0").unwrap();
        let from = net::UdpSocket::bind("127.0.0.1:0").unwrap();
        for _ in 0..8 {
            from.send_to(&[0; 4096], to.local_addr().unwrap()).unwrap();
        }
        assert!(received() - before >= 8 * 4096);
    }
}
