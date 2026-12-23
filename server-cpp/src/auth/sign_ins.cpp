#include "auth/sign_ins.hpp"

#include "common/log.hpp"
#include "config/config.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <fstream>
#include <iterator>

namespace nkos::auth {

namespace {

constexpr glz::opts read_opts{.error_on_unknown_keys = false};
constexpr size_t max_user_agent = 256;

struct File {
	std::vector<SignIn> signIns;
	std::map<std::string, std::int64_t> ended;
};

} // namespace

void SignIns::load()
{
	if (loaded_) return;
	loaded_ = true;
	std::ifstream in(path_);
	if (!in) return;
	File file;
	if (glz::read<read_opts>(file, std::string((std::istreambuf_iterator<char>(in)), {}))) {
		log::error("cannot read {}: the list of sign-ins starts empty", path_);
		return;
	}
	for (auto &s : file.signIns) {
		std::string id = s.id;
		sign_ins_[id] = std::move(s);
	}
	ended_ = std::move(file.ended);
}

void SignIns::prune(std::int64_t now)
{
	std::erase_if(sign_ins_, [now](const auto &e) { return e.second.expires <= now; });
	std::erase_if(ended_, [now](const auto &e) { return e.second <= now; });
	while (sign_ins_.size() > max_sign_ins)
		sign_ins_.erase(std::ranges::min_element(sign_ins_, {}, [](const auto &e) { return e.second.seen; }));
}

bool SignIns::used(const Token &token, const std::string &address, const std::function<std::string()> &user_agent, std::int64_t now)
{
	if (token.id.empty()) return false;
	load();
	auto it = sign_ins_.find(token.id);
	if (it != sign_ins_.end()) {
		it->second.seen = now;
		if (it->second.address == address) return false;
		it->second.address = address;
		return true;
	}
	SignIn s{token.id, token.username, token.token_version, token.issued, token.expires, now, address, user_agent()};
	if (s.user_agent.size() > max_user_agent) s.user_agent.resize(max_user_agent);
	// The header is the client's: bytes that are no text would make the file and the answer invalid JSON.
	std::ranges::replace_if(s.user_agent, [](unsigned char c) { return c < 0x20 || c >= 0x7f; }, '?');
	sign_ins_[token.id] = std::move(s);
	prune(now);
	return true;
}

bool SignIns::ended(const Token &token)
{
	load();
	return !token.id.empty() && ended_.contains(token.id);
}

std::optional<SignIn> SignIns::get(const std::string &id)
{
	load();
	auto it = sign_ins_.find(id);
	return it == sign_ins_.end() ? std::nullopt : std::optional(it->second);
}

std::vector<SignIn> SignIns::list()
{
	load();
	std::vector<SignIn> all;
	for (const auto &[id, s] : sign_ins_) all.push_back(s);
	std::ranges::sort(all, [](const SignIn &a, const SignIn &b) { return a.seen != b.seen ? a.seen > b.seen : a.issued > b.issued; });
	return all;
}

bool SignIns::end(const std::vector<std::string> &ids, std::int64_t now)
{
	load();
	for (const auto &id : ids) {
		auto it = sign_ins_.find(id);
		if (it == sign_ins_.end()) continue;
		ended_[id] = it->second.expires;
		sign_ins_.erase(it);
	}
	return save(now);
}

bool SignIns::forget_user(const std::string &username)
{
	load();
	return std::erase_if(sign_ins_, [&](const auto &e) { return e.second.username == username; }) != 0;
}

bool SignIns::save(std::int64_t now)
{
	load();
	prune(now);
	File file{list(), ended_};
	std::string out;
	if (glz::write_json(file, out)) return false;
	return config::atomic_write(path_, out, 0600);
}

} // namespace nkos::auth
