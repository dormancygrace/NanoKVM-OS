#pragma once

// Error texts of system calls and commands, as the server writes them into API answers, status files and logs:
// an errno in lower case ("no such file or directory"), a failed file operation ("open /path: no such file or
// directory"), how a command ended ("exit status 1", "signal: killed") and a program that could not be started
// ("fork/exec /usr/sbin/x: no such file or directory"). The wording is the one the settings pages have always shown.

#include <string>
#include <string_view>

namespace nkos::oserr {

// The text of an errno ("errno N" for one the table does not name).
std::string errno_text(int e);
// A failed operation on a path: "op path: errno text".
std::string path_error(std::string_view op, std::string_view path, int e);
// The name of a signal ("killed", "terminated"; "signal N" beyond 31).
std::string signal_text(int sig);
// How a command ended: "exit status N", or "signal: NAME" when a signal ended it.
std::string exit_text(int exit_code, int signal);
// A program that could not be started: "fork/exec PATH: errno text".
std::string start_error(std::string_view path, int e);

} // namespace nkos::oserr
