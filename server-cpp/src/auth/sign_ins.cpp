#include "auth/sign_ins.hpp"

#include "common/log.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <fstream>
#include <iterator>

namespace nkos::auth {

namespace {

constexpr glz::opts read_opts{.error_on_unknown_keys = false};
constexpr size_t max_user_agent = 256;
constexpr std::int64_t address_interval = 3600;

struct File {
	std::vector<SignIn> signIns;
	std::map<std::string, std::int64_t> ended;
	std::map<std::string, OthersEnded> othersEnded;
};

} // namespace

void SignIns::load()
{
	if (loaded_) return;
	loaded_ = true;
	std::ifstream in(file_.path());
	if (!in) return;
	File file;
	if (glz::read<read_opts>(file, std::string((std::istreambuf_iterator<char>(in)), {}))) {
		log::error("cannot read {}: the list of sign-ins starts empty", file_.path());
		return;
	}
	for (auto &s : file.signIns) {
		std::string id = s.id;
		sign_ins_[id] = std::move(s);
	}
	ended_ = std::move(file.ended);
	others_ended_ = std::move(file.othersEnded);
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
		if (it->second.address != address) {
			it->second.address = address;
			moved_ = true;
		}
		// A program with two ways to the device changes its address with every request.
		return moved_ && (now < written_ || now - written_ >= address_interval);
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
	if (!token.id.empty() && ended_.contains(token.id)) return true;
	return token.generation < generation(token.username, token.token_version) &&
	       (token.id.empty() || token.id != others_ended_[token.username].kept);
}

std::uint64_t SignIns::generation(const std::string &username, std::uint64_t token_version)
{
	load();
	auto it = others_ended_.find(username);
	return it != others_ended_.end() && it->second.token_version == token_version ? it->second.generation : 0;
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

bool SignIns::end_others(const Token &current, std::int64_t now)
{
	std::uint64_t next = generation(current.username, current.token_version) + 1;
	others_ended_[current.username] = {current.token_version, next, current.id};
	std::erase_if(sign_ins_, [&](const auto &e) { return e.second.username == current.username && e.first != current.id; });
	return save(now);
}

bool SignIns::forget_user(const std::string &username)
{
	load();
	auto listed = std::erase_if(sign_ins_, [&](const auto &e) { return e.second.username == username; });
	return others_ended_.erase(username) + listed != 0;
}

std::optional<std::string> SignIns::text(std::int64_t now)
{
	load();
	prune(now);
	File file{list(), ended_, others_ended_};
	std::string out;
	if (glz::write_json(file, out)) return std::nullopt;
	moved_ = false;
	written_ = now;
	return out;
}

bool SignIns::save(std::int64_t now)
{
	auto out = text(now);
	return out && file_.write(*out);
}

void SignIns::save_later(std::int64_t now)
{
	if (auto out = text(now)) file_.write_later(std::move(*out));
}

} // namespace nkos::auth
