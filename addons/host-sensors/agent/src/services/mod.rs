//! The services: the shared clipboard, the shells for the KVM's terminal
//! panel, file reception, what the KVM takes from the clipboard, and the
//! computer's sensors and log.

pub mod clipboard;
mod credit;
pub mod exchange;
pub mod file_transfer;
pub mod logs;
pub mod received;
pub mod sensors;
pub mod terminal;
