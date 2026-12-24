#include "system/serial_profiles.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/fs.hpp"
#include "common/json_read.hpp"
#include "common/loop.hpp"
#include "common/text.hpp"
#include "config/config.hpp"
#include "http/server.hpp"
#include "system/serial_terminal.hpp"

#include <openssl/rand.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <string>
#include <vector>

namespace nkos::system::serial_profiles {

namespace {

constexpr auto profile_file = "/etc/nkos/serial-profiles.json";
constexpr std::size_t max_profiles = 64;
constexpr std::size_t max_request = 4096;

struct Profile {
	std::string id;
	std::string name;
	std::string query;
};

struct Profiles {
	std::vector<Profile> profiles;
	std::string selectedId;
};

std::string new_id()
{
	std::array<unsigned char, 16> bytes;
	if (RAND_bytes(bytes.data(), bytes.size()) != 1) return {};
	constexpr char hex[] = "0123456789abcdef";
	std::string id;
	for (auto byte : bytes) {
		id += hex[byte >> 4];
		id += hex[byte & 15];
	}
	return id;
}

bool normalize(Profile &profile)
{
	profile.name = text::trim_space(profile.name);
	if (profile.name.empty() || !text::valid_utf8(profile.name) || text::rune_count(profile.name) > 100 ||
	    std::ranges::any_of(profile.name, [](unsigned char c) { return c < 32 || c == 127; }))
		return false;

	http::Request req;
	req.query = profile.query;
	std::string error;
	auto settings = serial_terminal::settings_from_query(req, error);
	if (!settings || (settings->device != "/dev/ttyS1" && settings->device != "/dev/ttyS2")) return false;

	profile.query = "port=%2Fdev%2F" + settings->device.substr(5) + "&baud=" + std::to_string(settings->baud) +
	                "&parity=" + settings->parity + "&flowControl=" + settings->flow +
	                "&dataBits=" + std::to_string(settings->data_bits) + "&stopBits=" + std::to_string(settings->stop_bits);
	return true;
}

bool write(const std::vector<Profile> &profiles)
{
	std::string data;
	return !glz::write_json(profiles, data) && fs::mkdir_all("/etc/nkos", 0755).empty() &&
	       config::atomic_write(profile_file, data, 0600);
}

// The single worker serializes reads and read-modify-write operations on the profile file.
template <typename Update> void with_profiles(http::Request &req, http::Response &res, Update update)
{
	res.pending = true;
	loop::work([id = req.id, update = std::move(update)]() mutable {
		http::Response out;
		Profiles result;
		std::string data;
		int error = fs::read_file(profile_file, data);
		if (error != ENOENT && (error || !json::read_bounded(result.profiles, data))) {
			api::err(out, -1, "Could not read serial profiles");
		} else if (auto message = update(result)) {
			api::err(out, -1, message);
		} else {
			api::ok(out, result);
		}
		loop::post([id, out = std::move(out)]() mutable { http::complete(id, std::move(out)); });
	});
}

} // namespace

void add_routes(http::Router &router)
{
	constexpr auto path = "/api/vm/terminal/serial-profiles";
	auth::Guard admin{{"admin"}};
	router.add("GET", path, auth::guarded([](http::Request &req, http::Response &res) {
		with_profiles(req, res, [](Profiles &) -> const char * { return nullptr; });
	}, admin));
	router.add("POST", path, auth::guarded([](http::Request &req, http::Response &res) {
		Profile profile;
		if (req.body_over_limit || req.body.size() > max_request || !json::read_bounded(profile, req.body) || !normalize(profile))
			return api::err(res, -1, "Invalid serial profile");
		with_profiles(req, res, [profile = std::move(profile)](Profiles &result) mutable -> const char * {
			auto find_id = [&](const Profile &other) { return other.id == profile.id; };
			if (profile.id.empty()) {
				if (result.profiles.size() >= max_profiles) return "Serial profile limit reached";
				profile.id = new_id();
				if (profile.id.empty() || std::ranges::any_of(result.profiles, find_id))
					return "Could not assign a serial profile ID";
				result.profiles.push_back(profile);
			} else {
				auto existing = std::ranges::find_if(result.profiles, find_id);
				if (existing == result.profiles.end()) return "Serial profile not found";
				*existing = profile;
			}
			result.selectedId = profile.id;
			return write(result.profiles) ? nullptr : "Could not save serial profiles";
		});
	}, admin));
	router.add("DELETE", "/api/vm/terminal/serial-profiles/:id", auth::guarded([](http::Request &req, http::Response &res) {
		with_profiles(req, res, [id = req.param("id")](Profiles &result) -> const char * {
			if (!std::erase_if(result.profiles, [&](const Profile &profile) { return profile.id == id; })) return nullptr;
			return write(result.profiles) ? nullptr : "Could not save serial profiles";
		});
	}, admin));
}

} // namespace nkos::system::serial_profiles
