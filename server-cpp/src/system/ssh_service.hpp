#pragma once

#include <mutex>

namespace nkos::system {

// Serializes changes to sshd settings and its OpenRC service. Take this before
// acquiring an authorized_keys directory lock when both are needed.
inline std::mutex ssh_service_mutex;

} // namespace nkos::system
