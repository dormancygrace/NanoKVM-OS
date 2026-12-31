#pragma once

// The logs of the administrator's log viewer: the system log (syslogd's), the kernel's and the application log (the
// server's own messages and the native libraries' stderr). This boot's are kept in RAM, at most 2 MiB in all, on tmpfs
// (system/log_store), and shown sanitized (system/log_sanitize). With the setting they are also saved to the card, those
// of the last three saved boots (system/log_archive): every so many minutes, or once so much is new.

#include "http/router.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace nkos::system::logs {

// The server's log lines go into the application log from now on, after those of earlier starts in this boot. Before
// the server runs.
void init();
// File descriptor 2 into the application log (at most 20 lines a second; a full pipe drops, never blocks).
void capture_native_stderr();
// Descriptor 2 back as the service started it (before an exec: the pipe's reader does not survive it).
void restore_native_stderr();
// Copies the other logs once a minute, and saves when it is time (loop thread, after the server runs).
void start();
// What is new of all three logs to dir on the memory card with this sequence number, in the same way: those of the
// last three boots. reserve: what stays free on the card. made: set when anything was written. "" or a reason for the
// page: "space", "logFolder" (something else is where the logs go), "io". Blocking.
std::string copy_to_card(const std::string &dir, std::uint64_t card, std::uint64_t reserve, bool &made);
// The last copy, and save, at shutdown.
void flush();

// GET /api/vm/logs, GET /api/vm/logs/boots, GET and POST /api/vm/logs/saving (admin).
void add_routes(http::Router &router);

} // namespace nkos::system::logs
