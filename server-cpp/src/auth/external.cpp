#include "auth/external.hpp"

#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/text.hpp"
#include "config/config.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <mutex>
#include <sstream>

namespace nkos::auth::external {

namespace {

std::mutex mutex;
std::optional<Settings> loaded;

struct WriteOptions : glz::opts {
	bool prettify = true;
};

std::string lower(std::string s)
{
	for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return s;
}

bool plain_text(const std::string &s, std::size_t limit)
{
	return s.size() <= limit && std::none_of(s.begin(), s.end(), [](unsigned char c) { return c < 0x20 || c == 0x7f; });
}

std::optional<std::string> roles_problem(const Roles &roles)
{
	std::size_t count = 0;
	for (const auto *list : {&roles.admin, &roles.user, &roles.viewer})
		for (const auto &group : *list) {
			if (!plain_text(group, 1024) || ++count > 100) return "invalid groups";
		}
	if (!roles.otherwise.empty() && roles.otherwise != "user" && roles.otherwise != "viewer") return "invalid role";
	if (count == 0 && roles.otherwise.empty()) return "nobody could sign in: name a group or give everyone a role";
	return std::nullopt;
}

// Whether the directory is the one to ask about username.
bool ask_directory(const std::string &username)
{
	if (!settings().ldap.enabled) return false;
	std::string error;
	if (auto user = store().get(username, error)) return user->origin() == "ldap";
	if (error != errors::user_not_found) return false;  // no account file yet: the default account is the device's
	auto user = store().get(lower(username), error);
	return !user || user->origin() == "ldap";
}

Check check_directory(const std::string &typed, const std::string &password)
{
	Check out;
	const auto conf = settings().ldap;
	// Directories do not tell letter case in names apart, the account store does.
	const std::string username = lower(typed);
	if (validate_username(username)) return out;
	auto answer = ldap::check(conf.directory, username, password);
	if (answer.kind == ldap::Answer::Kind::failed) {
		log::error("LDAP sign-in of {}: {}", username, answer.detail);
		out.refusal = Check::Refusal::unavailable;
		out.denial = sign_in_failed(answer.detail);
		return out;
	}
	if (answer.kind == ldap::Answer::Kind::wrong) {
		log::info("LDAP sign-in of {} refused: {}", username, answer.detail);
		return out;
	}
	std::string role = role_of(conf.roles, answer.groups), error;
	if (role.empty()) {
		log::warn("LDAP sign-in of {} refused: none of the {} groups of {} gives a role", username, answer.groups.size(), answer.dn);
		lost_access(username, ldap_mark);
		out.refusal = Check::Refusal::no_access;
		out.denial = denied("no-role", username, answer.groups);
		return out;
	}
	bool role_changed = false;
	out.user = store().sign_in_external(username, ldap_mark, role, role_changed, error);
	if (role_changed) {
		log::info("role of {} from the directory: {}", username, role);
		end_sessions(username);
	}
	if (out.user) return out;
	if (error == errors::name_taken || error == errors::account_disabled) {
		log::warn("LDAP sign-in of {} refused: {}", username, error);
		out.refusal = Check::Refusal::no_access;
		out.denial = denied(error == errors::name_taken ? "name-taken" : "account-disabled", username);
	} else {
		out.error = error;
	}
	return out;
}

} // namespace

Settings settings()
{
	std::lock_guard lock(mutex);
	if (loaded) return *loaded;
	Settings s;
	if (std::ifstream in(settings_file, std::ios::binary); in) {
		std::ostringstream text;
		text << in.rdbuf();
		if (glz::read<glz::opts{.error_on_unknown_keys = false}>(s, text.str())) {
			log::error("{} cannot be read; sign-in through LDAP and OpenID Connect is off", settings_file);
			s = {};
		}
	}
	loaded = s;
	return s;
}

bool save(const Settings &s)
{
	std::string text;
	if (glz::write<WriteOptions{}>(s, text)) return false;
	text += '\n';
	std::lock_guard lock(mutex);
	if (!config::atomic_write(settings_file, text, 0600)) return false;
	loaded = s;
	return true;
}

std::optional<std::string> problem(const LdapSettings &s)
{
	const auto &d = s.directory;
	if (d.security != "ldaps" && d.security != "starttls" && d.security != "none") return "invalid security";
	if (d.port < 1 || d.port > 65535) return "invalid port";
	if (d.server.empty() || d.server.size() > 253 || d.server.find_first_of("/ \t\r\n") != std::string::npos) return "the server is a name or an address";
	if (d.baseDn.empty() || !plain_text(d.baseDn, 1024)) return "the base for the search is missing";
	if (!plain_text(d.bindDn, 1024) || !plain_text(d.groupBase, 1024) || !plain_text(d.groupAttribute, 128) || d.bindPassword.size() > 1024) return "invalid value";
	if (d.ca.size() > 65536 || (!d.ca.empty() && d.ca.find("-----BEGIN CERTIFICATE-----") == std::string::npos)) return "the certificate is not in PEM form";
	if (d.userFilter.find("{username}") == std::string::npos) return "the filter for the person must have {username} in it";
	auto valid = [](std::string filter) {
		for (std::string_view name : {"{username}", "{dn}"})
			for (std::size_t at; (at = filter.find(name)) != std::string::npos;) filter.replace(at, name.size(), "x");
		return filter.size() <= 4096 && ldap::encode_filter(filter);
	};
	if (!valid(d.userFilter)) return "the filter for the person is not valid";
	if (!d.groupFilter.empty() && !valid(d.groupFilter)) return "the filter for groups is not valid";
	return roles_problem(s.roles);
}

std::optional<std::string> problem(const OidcSettings &s)
{
	const auto &p = s.provider;
	if (!p.issuer.starts_with("https://") && !p.issuer.starts_with("http://")) return "the provider's address must begin with https://";
	if (!plain_text(p.issuer, 1024) || p.issuer.find_first_of("?# ") != std::string::npos) return "invalid provider address";
	if (p.clientId.empty() || !plain_text(p.clientId, 1024) || !plain_text(p.clientSecret, 4096)) return "the client ID is missing";
	if (!plain_text(s.name, 64) || !plain_text(p.scopes, 1024) || !plain_text(p.usernameClaim, 256) || !plain_text(p.groupsClaim, 256)) return "invalid value";
	if ((" " + p.scopes + " ").find(" openid ") == std::string::npos) return "the scopes must have openid among them";
	if (p.usernameClaim.empty()) return "the claim with the name is missing";
	if (p.ca.size() > 65536 || (!p.ca.empty() && p.ca.find("-----BEGIN CERTIFICATE-----") == std::string::npos)) return "the certificate is not in PEM form";
	return roles_problem(s.roles);
}

std::string role_of(const Roles &roles, const std::vector<std::string> &groups)
{
	auto in = [&](const std::vector<std::string> &wanted) {
		return std::any_of(wanted.begin(), wanted.end(), [&](const auto &w) {
			return std::any_of(groups.begin(), groups.end(), [&](const auto &g) { return ldap::same_group(g, w); });
		});
	};
	if (in(roles.admin)) return "admin";
	if (in(roles.user)) return "user";
	if (in(roles.viewer)) return "viewer";
	return roles.otherwise;
}

Denial denied(const std::string &what, const std::string &username, const std::vector<std::string> &groups)
{
	Denial out{"security.sign-in-" + what, {{"user", username}}, ""};
	if (what != "no-role") return out;
	// Whole names, as many as a line of the log takes.
	std::string list;
	for (const auto &group : groups) {
		const std::string name = text::valid_utf8(group) ? group : text::quote(group);
		if (list.size() + name.size() > 500) {
			list += list.empty() ? "…" : ", …";
			break;
		}
		list += (list.empty() ? "" : ", ") + name;
	}
	out.vars["groups"] = list.empty() ? "–" : list;
	return out;
}

Denial sign_in_failed(const std::string &why, const std::string &cause) { return {"security.sign-in-failed", {{"error", why}}, cause}; }

Check check_password(const std::string &username, const std::string &password)
{
	if (ask_directory(username)) return check_directory(username, password);
	Check out;
	out.user = store().authenticate(username, password, out.error);
	return out;
}

void check_password(const std::string &username, const std::string &password, std::function<void(Check)> done)
{
	auto job = [username, password, done = std::move(done)] {
		loop::post([done, check = check_password(username, password)] { done(check); });
	};
	// The worker hashes passwords one at a time; a directory that does not answer must not hold up the others.
	if (ask_directory(username)) loop::blocking(std::move(job));
	else loop::work(std::move(job));
}

void confirm_password(const std::string &username, const std::string &client, const std::string &password,
                      std::function<void(std::optional<Refusal>)> done)
{
	const Refusal wrong{-3, "current password is incorrect"};
	if (password.empty()) return done(wrong);
	begin_login_attempt(client, [=, done = std::move(done)](std::optional<Refusal> refused) {
		if (refused) return loop::after(std::chrono::seconds(3), [done, refused] { done(refused); });
		check_password(username, password, [=](const Check &check) {
			if (check.user && check.user->role == "admin") {
				release_login(client);
				return done(std::nullopt);
			}
			Refusal refusal = wrong;
			if (!check.error.empty()) refusal = {-2, "authentication unavailable"};
			else if (check.refusal == Check::Refusal::unavailable) refusal = {-12, "the directory does not answer"};
			else if (check.user || check.refusal == Check::Refusal::no_access) refusal = {-13, "the account has no access to this device"};
			else if (auto full = record_login_failure(client, username)) refusal = *full;
			loop::after(std::chrono::seconds(2), [client, done, refusal] {
				done(refusal);
				release_login(client);
			});
		});
	});
}

void lost_access(const std::string &username, const std::string &mark)
{
	std::string error;
	bool ended = false;
	store().modify(username, [&](User &u, bool &save) -> std::optional<std::string> {
		if (u.password_hash != mark) return std::nullopt;
		u.token_version++;
		save = ended = true;
		return std::nullopt;
	}, error);
	if (!ended) return;
	// An API token asks neither the directory nor the provider, so it would outlive the access it was made with.
	loop::post([username] { move_api_tokens(username, ""); });
	end_sessions(username);
}

void link_lost_access(const std::string &username, const std::string &mark)
{
	std::string error;
	bool ended = false;
	store().modify(username, [&](User &u, bool &save) -> std::optional<std::string> {
		if (!u.oidc_link || u.oidc_link->mark != mark) return std::nullopt;
		u.token_version++;
		save = ended = true;
		return std::nullopt;
	}, error);
	if (ended) end_sessions(username);
}

void end_sessions(const std::string &username)
{
	loop::post([username] { revoke_user_sessions(username); });
}

} // namespace nkos::auth::external
