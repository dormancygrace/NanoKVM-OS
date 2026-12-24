#include "device/identity.hpp"

#include "common/fs.hpp"
#include "common/text.hpp"

#include <map>
#include <mutex>

namespace nkos::soc {

std::string identity_value(const char *path, std::initializer_list<const char *> known)
{
	static std::map<std::string, std::string> cache;
	static std::mutex mutex;  // the device thread reads it too
	std::lock_guard lock(mutex);
	if (auto it = cache.find(path); it != cache.end()) return it->second;
	std::string v = text::trim_space(fs::read_file(path).value_or(""));
	for (auto *k : known)
		if (v == k) cache[path] = v;
	return v;
}

} // namespace nkos::soc
