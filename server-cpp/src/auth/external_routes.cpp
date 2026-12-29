#include "auth/routes.hpp"

#include "api/response.hpp"
#include "auth/external.hpp"
#include "auth/jwt.hpp"
#include "auth/session.hpp"
#include "common/http_client.hpp"
#include "common/json_read.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/text.hpp"
#include "config/config.hpp"
#include "system/journal.hpp"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <map>
#include <memory>
#include <mutex>

namespace nkos::auth {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using http::Request;
using http::Response;

constexpr const char *attempt_cookie = "nano-kvm-oidc";
constexpr const char *openid_connect = "OpenID Connect";  // in the event log
constexpr const char *oidc_path = "/api/auth/oidc";
constexpr auto attempt_lifetime = 10min;
constexpr std::size_t max_attempts = 256;
constexpr int max_running = 8;  // browsers whose sign-in is waiting for the provider's answers at one time
constexpr auto provider_lifetime = 10min;
constexpr auto request_timeout = 10s;
// A confirmation is a sign-in at the provider this short before its token.
constexpr std::int64_t confirm_window = 300;
constexpr auto candidate_lifetime = 5min;
constexpr const char *link_state = "link.";  // begins the state of an attempt to link

// --- the provider's documents --------------------------------------------------------------------------------------

struct Documents {
	oidc::Provider provider;
	std::string keys;
	Clock::time_point read;
};
std::mutex documents_mutex;
std::map<std::string, Documents> documents;  // by issuer and certificate

std::string document_key(const oidc::Settings &s) { return s.issuer + "\n" + s.ca; }

// The provider's answer; refusal: the word it refused with (RFC 6749, 5.2), or "HTTP" and the status without one.
std::optional<std::string> fetch(const oidc::Settings &s, http_client::Request request, std::string &error, std::string *refusal = nullptr)
{
	request.timeout = request_timeout;
	request.connect_timeout = 5s;
	request.max_body = 1u << 20;
	request.ca = s.ca;
	// A redirect would take a code or a token to another address.
	request.follow_redirects = false;
	auto answer = http_client::perform(request);
	const std::string where = http_client::redacted(request.url);
	if (!answer.error.empty()) return error = where + ": " + answer.error, std::nullopt;
	if (answer.status != 200) {
		struct Problem {
			std::optional<std::string> error, error_description;
		} problem;
		error = where + ": HTTP " + std::to_string(answer.status);
		if (json::read_bounded(problem, answer.body))
			for (const auto &text : {problem.error, problem.error_description})
				if (text) error += ", " + text->substr(0, 200);
		if (refusal) *refusal = problem.error.value_or("HTTP " + std::to_string(answer.status));
		return std::nullopt;
	}
	return answer.body;
}

std::optional<std::string> get(const oidc::Settings &s, const std::string &url, std::string &error)
{
	http_client::Request request;
	request.url = url;
	request.headers = {{"Accept", "application/json"}};
	return fetch(s, std::move(request), error);
}

// The provider's description and keys, kept for a while. Blocking.
std::optional<Documents> provider_documents(const oidc::Settings &s, bool fresh, std::string &error)
{
	const std::string key = document_key(s);
	if (!fresh) {
		std::lock_guard lock(documents_mutex);
		auto it = documents.find(key);
		if (it != documents.end() && Clock::now() - it->second.read < provider_lifetime) return it->second;
	}
	auto description = get(s, oidc::discovery_url(s.issuer), error);
	if (!description) return std::nullopt;
	auto provider = oidc::parse_provider(*description, s.issuer, error);
	if (!provider) return std::nullopt;
	auto keys = get(s, provider->keys, error);
	if (!keys) return std::nullopt;
	Documents out{*provider, *keys, Clock::now()};
	std::lock_guard lock(documents_mutex);
	documents.clear();
	documents[key] = out;
	return out;
}

// --- the browser's way ---------------------------------------------------------------------------------------------

// What the person goes to the provider for: a new session, a confirmation in the one they have, or to link their account
// of the device to the one there.
enum class Purpose { sign_in, confirm, link };

struct Attempt {
	oidc::Attempt oidc;
	Purpose purpose = Purpose::sign_in;
	std::string browser;  // the cookie that ties the answer to the browser that asked
	Clock::time_point expires;
	// Of a confirmation and a link: whose, and in which session.
	std::string username, session_key;
};
// Loop thread.
std::map<std::string, Attempt> attempts;  // by state
int running = 0;

// Who signed in at the provider for a link. The browser may have been signed in there as somebody else, so the link is
// made only when the person has seen the name and says yes, in the session that asked.
struct Candidate {
	std::string id, username;
	OidcLink link;
	Clock::time_point expires;
};
std::map<std::string, Candidate> candidates;  // by session key; loop thread

std::string random_text()
{
	unsigned char raw[32];
	return RAND_bytes(raw, sizeof raw) == 1 ? base64url(raw, sizeof raw) : "";
}

// Leads the browser to a page of the interface. A page of the device itself does it, not a redirect: the session
// cookie is SameSite=Strict, and a browser that came here from the provider would not send it along.
void lead_to(Response &res, const std::string &place)
{
	res.set_header("Cache-Control", "no-store");
	res.set_header("Referrer-Policy", "no-referrer");
	res.text(200, "<!doctype html><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" content=\"0;url=/#" + place +
	                  "\"><title>NanoKVM OS</title><a href=\"/#" + place + "\">NanoKVM OS</a>\n",
	         "text/html; charset=utf-8");
}

// reason: a key of the sign-in page's texts (auth.external.*).
void turned_away(Response &res, Purpose purpose, const std::string &reason)
{
	lead_to(res, (purpose == Purpose::confirm ? "/auth/confirmed?sso=" : purpose == Purpose::link ? "/auth/linked?sso=" : "/auth/login?sso=") + reason);
}

std::string attempt_cookie_line(const std::string &value, int max_age, bool secure)
{
	return std::string(attempt_cookie) + "=" + value + "; Path=" + oidc_path + "; Max-Age=" + std::to_string(max_age) + "; HttpOnly" +
	       (secure ? "; Secure" : "") + "; SameSite=Lax";
}

std::string redirect_uri(const Request &req)
{
	auto [host, scheme] = external_address(req);
	return scheme + "://" + host + oidc_path + "/callback";
}

// Google refuses prompt=login and has nothing in its place.
bool asks_to_sign_in(const external::OidcSettings &conf) { return !conf.provider.issuer.starts_with("https://accounts.google.com"); }

// Begins an attempt; its purpose, person and session are set. go gets the address of the provider, or an empty one and the
// reason why not (as in turned_away), with the response that the request then gets.
void begin(Request &req, Response &res, const external::OidcSettings &conf, Attempt attempt,
           std::function<void(Response &, const std::string &url, const std::string &reason)> go)
{
	const bool secure = external_address(req).second == "https";
	auto &o = attempt.oidc;
	// Of an attempt that is over, the state still says which page the browser came from.
	o.state = random_text(), o.nonce = random_text(), o.verifier = random_text(), o.redirect_uri = redirect_uri(req);
	attempt.browser = random_text();
	if (o.state.empty() || o.nonce.empty() || o.verifier.empty() || attempt.browser.empty()) return go(res, "", "failed");
	if (attempt.purpose == Purpose::link) o.state = link_state + o.state;
	if (running >= max_running) return go(res, "", "busy");
	running++;
	res.pending = true;
	loop::blocking([id = req.id, headers = res.headers, conf, attempt = std::move(attempt), secure, go = std::move(go), address = client_address(req)]() mutable {
		std::string error;
		auto known = provider_documents(conf.provider, false, error);
		loop::post([id, headers, conf, attempt = std::move(attempt), secure, go, address, known, error]() mutable {
			running--;
			Response out;
			out.headers = headers;
			if (!known) {
				log::error("OpenID Connect sign-in: {}", error);
				if (attempt.purpose != Purpose::confirm) external::record(external::sign_in_failed(error), openid_connect, address);
				go(out, "", "provider");
				return http::complete(id, std::move(out));
			}
			auto now = Clock::now();
			std::erase_if(attempts, [&](const auto &a) { return now >= a.second.expires; });
			if (attempts.size() >= max_attempts) {
				auto oldest = attempts.begin();
				for (auto it = attempts.begin(); it != attempts.end(); ++it)
					if (it->second.expires < oldest->second.expires) oldest = it;
				attempts.erase(oldest);
			}
			attempt.expires = now + attempt_lifetime;
			out.add_header("Set-Cookie", attempt_cookie_line(attempt.browser, static_cast<int>(std::chrono::seconds(attempt_lifetime).count()), secure));
			out.set_header("Cache-Control", "no-store");
			go(out, oidc::authorize_url(known->provider, conf.provider, attempt.oidc), "");
			attempts[attempt.oidc.state] = std::move(attempt);
			http::complete(id, std::move(out));
		});
	});
}

void oidc_start(Request &req, Response &res)
{
	Attempt attempt;
	if (req.query_value("confirm") == "1") attempt.purpose = Purpose::confirm;
	const Purpose purpose = attempt.purpose;
	const auto conf = external::settings().oidc;
	if (!conf.enabled || config::get().authentication == "disable") return turned_away(res, purpose, "off");
	if (purpose == Purpose::confirm) {
		bool over = false;
		std::string error;
		auto user = authenticate(req, over) ? store().get(req.auth->username, error) : std::nullopt;
		// An account of the device confirms with its password, also when it is linked to a person at the provider.
		if (!user || user->origin() != "oidc" || !req.auth->has_token) return turned_away(res, purpose, "failed");
		if (!asks_to_sign_in(conf)) return turned_away(res, purpose, "again");
		attempt.oidc.ask = oidc::Attempt::Ask::sign_in;
		attempt.username = user->username;
		attempt.session_key = req.auth->session_key;
	}
	begin(req, res, conf, std::move(attempt), [purpose](Response &out, const std::string &url, const std::string &reason) {
		if (url.empty()) turned_away(out, purpose, reason);
		else out.redirect(302, url);
	});
}

struct Outcome {
	std::optional<User> user;
	std::optional<OidcLink> link;  // of an attempt to link: who it was, and no user
	bool role_changed = false;
	std::string reason;  // why not, as in turned_away
	external::Denial denial;
};

struct TokenAnswer {
	std::optional<std::string> id_token, access_token;
};

std::string identity_mark(const std::string &issuer, const std::string &subject)
{
	unsigned char hash[EVP_MAX_MD_SIZE];
	unsigned size = 0;
	const std::string identity = issuer + "\n" + subject;
	EVP_Digest(identity.data(), identity.size(), hash, &size, EVP_sha256(), nullptr);
	return oidc_mark + base64url(hash, size);
}

// Exchanges the code, checks who it is and finds their account. Blocking.
Outcome redeem(const external::OidcSettings &conf, const Attempt &attempt, const std::string &code)
{
	Outcome out;
	auto failed = [&](const std::string &reason, const std::string &why) {
		log::warn("OpenID Connect sign-in refused: {}", why);
		out.reason = reason;
		if (out.denial.message.empty()) out.denial = external::sign_in_failed(why);
		return out;
	};
	const auto &s = conf.provider;
	std::string error;
	auto known = provider_documents(s, false, error);
	if (!known) return failed("provider", error);
	auto exchange = oidc::token_request(known->provider, s, attempt.oidc, code);
	http_client::Request request;
	request.method = "POST";
	request.url = known->provider.token;
	request.headers = exchange.headers;
	request.body = exchange.body;
	std::string refusal;
	auto body = fetch(s, std::move(request), error, &refusal);
	if (!body) {
		failed("provider", error);
		// Anyone can bring a code that is wrong: only what says that the settings or the provider are is for the event log.
		static constexpr std::string_view known[] = {"invalid_client", "unauthorized_client", "invalid_scope", "unsupported_grant_type"};
		if (std::ranges::find(known, refusal) != std::end(known) || refusal.starts_with("HTTP 5"))
			out.denial = external::sign_in_failed("the provider answered " + refusal);
		else if (!refusal.empty()) out.denial = {};
		return out;
	}
	TokenAnswer tokens;
	if (!json::read_bounded(tokens, *body) || !tokens.id_token) return failed("provider", "the provider gave no ID token");

	oidc::TokenProblem problem{};
	auto claims = oidc::verify_id_token(*tokens.id_token, known->keys, known->provider, s, attempt.oidc.nonce, std::time(nullptr), problem, error);
	if (!claims && problem == oidc::TokenProblem::unknown_key) {
		// The provider signs with a newer key than those kept.
		std::string read_error;
		known = provider_documents(s, true, read_error);
		if (!known) return failed("provider", read_error);
		claims = oidc::verify_id_token(*tokens.id_token, known->keys, known->provider, s, attempt.oidc.nonce, std::time(nullptr), problem, error);
	}
	if (!claims) return failed(problem == oidc::TokenProblem::clock ? "clock" : "provider", error);
	const std::string subject = oidc::claim(*claims, "sub").front(), mark = identity_mark(known->provider.issuer, subject);

	if (attempt.purpose == Purpose::confirm) {
		auto user = store().get(attempt.username, error);
		if (!user || !user->enabled || user->password_hash != mark) return failed("person", "another person confirmed for " + attempt.username);
		// A provider that took notice of max_age says when the sign-in was (OpenID Connect Core, 3.1.2.1). Without that
		// an open session at the provider would confirm by itself.
		auto at = oidc::number_claim(*claims, "auth_time"), issued = oidc::number_claim(*claims, "iat");
		if (!at || !issued || *issued - *at > confirm_window) return failed("again", "the provider did not ask " + attempt.username + " to sign in again");
		out.user = user;
		return out;
	}

	std::vector<std::string> names = oidc::claim(*claims, s.usernameClaim), groups = oidc::claim(*claims, s.groupsClaim);
	// What the ID token leaves out may be in the user information.
	if ((names.empty() || groups.empty()) && !known->provider.userinfo.empty() && tokens.access_token) {
		http_client::Request question;
		question.url = known->provider.userinfo;
		question.headers = {{"Accept", "application/json"}, {"Authorization", "Bearer " + *tokens.access_token}};
		std::string info_error;
		oidc::Claims info;
		auto answer = fetch(s, std::move(question), info_error);
		if (answer && json::read_bounded(info, *answer) && oidc::claim(info, "sub") == std::vector{subject}) {
			if (names.empty()) names = oidc::claim(info, s.usernameClaim);
			if (groups.empty()) groups = oidc::claim(info, s.groupsClaim);
		} else {
			if (answer) info_error = "the answer cannot be read or is about somebody else";
			// Unknown groups are not the same as none: those would take the role away.
			const bool wanted = !conf.roles.admin.empty() || !conf.roles.user.empty() || !conf.roles.viewer.empty();
			if (names.empty() || (groups.empty() && wanted)) return failed("provider", "user information: " + info_error);
			log::warn("OpenID Connect user information: {}", info_error);
		}
	}
	auto no_role = [&](const std::string &who) {
		auto denial = external::denied(groups.empty() ? "no-groups" : "no-role", who, groups);
		if (groups.empty()) denial.vars.insert({{"claim", s.groupsClaim}, {"scopes", s.scopes}});
		return denial;
	};
	std::string role = external::role_of(conf.roles, groups);
	if (attempt.purpose == Purpose::link) {
		// Nothing changes here, neither the account nor one that this person has already.
		std::string name = names.empty() ? subject : names.front();
		if (name.empty()) name = subject;
		if (!text::valid_utf8(name) || name.size() > 200) name = text::quote(name.substr(0, 60));
		if (role.empty()) {
			out.denial = no_role(name);
			return failed("role", "none of the " + std::to_string(groups.size()) + " groups of " + name + " gives a role");
		}
		out.link = OidcLink{mark, name};
		return out;
	}
	// Who has an account already, or is linked to one, needs no name.
	const auto named = names.empty() ? std::nullopt : oidc::account_name(names.front());
	const std::string username = named.value_or("");
	if (role.empty()) {
		// Their account may have an older name than the provider gives now.
		if (auto users = store().list(error))
			for (const auto &u : *users) {
				if (u.password_hash == mark) external::lost_access(u.username, mark);
				else if (u.oidc_link && u.oidc_link->mark == mark) external::link_lost_access(u.username, mark);
			}
		const std::string who = named.value_or(text::quote(subject.substr(0, 60)));
		out.denial = no_role(who);
		return failed("role", "none of the " + std::to_string(groups.size()) + " groups of " + who + " gives a role");
	}
	out.user = store().sign_in_external(username, mark, role, out.role_changed, error);
	if (out.user) return out;
	if (!named && error == validate_username(username)) return failed("name", "no account name in the claim " + s.usernameClaim);
	const std::string who = named.value_or(text::quote(subject.substr(0, 60)));
	if (error == errors::name_taken) out.denial = external::denied("name-taken", who);
	if (error == errors::account_disabled) out.denial = external::denied("account-disabled", who);
	return failed(error == errors::name_taken ? "taken" : error == errors::account_disabled ? "disabled" : "failed", who + ": " + error);
}

void oidc_callback(Request &req, Response &res)
{
	const bool secure = external_address(req).second == "https";
	res.add_header("Set-Cookie", attempt_cookie_line("", 0, secure));
	const std::string state = req.query_value("state");
	auto it = attempts.find(state);
	auto browser = request_cookie(req, attempt_cookie);
	if (it == attempts.end() || Clock::now() >= it->second.expires || !browser || browser->size() != it->second.browser.size() ||
	    CRYPTO_memcmp(browser->data(), it->second.browser.data(), browser->size()) != 0)
		return turned_away(res, state.starts_with(link_state) ? Purpose::link : Purpose::sign_in, "expired");
	Attempt attempt = std::move(it->second);
	attempts.erase(it);
	const Purpose purpose = attempt.purpose;
	const auto conf = external::settings().oidc;
	if (!conf.enabled || config::get().authentication == "disable") return turned_away(res, purpose, "off");
	std::string code = req.query_value("code");
	if (code.empty()) {
		std::string error = req.query_value("error");
		log::warn("OpenID Connect sign-in: the provider answered {}: {}", error.substr(0, 100), req.query_value("error_description").substr(0, 300));
		// The browser brings this answer, so only the words the standard has for it go into the event log.
		static constexpr std::string_view known[] = {"invalid_request", "unauthorized_client", "unsupported_response_type",
		                                             "invalid_scope", "server_error", "temporarily_unavailable"};
		if (purpose != Purpose::confirm && std::ranges::find(known, error) != std::end(known))
			external::record(external::sign_in_failed("the provider answered " + error, "browser"), openid_connect, client_address(req));
		return turned_away(res, purpose, error == "access_denied" ? "cancelled" : "provider");
	}
	if (running >= max_running) return turned_away(res, purpose, "busy");
	running++;
	res.pending = true;
	loop::blocking([id = req.id, headers = res.headers, conf, attempt = std::move(attempt), code, purpose, address = client_address(req),
	                open = session_opener(req)] {
		auto outcome = redeem(conf, attempt, code);
		loop::post([id, headers, attempt, purpose, address, open, outcome] {
			running--;
			Response out;
			out.headers = headers;
			if (outcome.link) {
				const auto now = Clock::now();
				std::erase_if(candidates, [&](const auto &c) { return now >= c.second.expires; });
				candidates[attempt.session_key] = {random_text(), attempt.username, *outcome.link, now + candidate_lifetime};
				lead_to(out, "/auth/linked");
			} else if (!outcome.user) {
				if (purpose != Purpose::confirm) external::record(outcome.denial, openid_connect, address);
				turned_away(out, purpose, outcome.reason);
			} else if (purpose == Purpose::confirm) {
				mark_recent_auth_key(attempt.session_key);
				lead_to(out, "/auth/confirmed");
			} else {
				if (outcome.role_changed) {
					log::info("role of {} from the provider: {}", outcome.user->username, outcome.user->role);
					revoke_user_sessions(outcome.user->username);
				}
				if (auto place = open(out, *outcome.user)) lead_to(out, *place);
				else turned_away(out, purpose, "failed");
			}
			http::complete(id, std::move(out));
		});
	});
}

// --- links ---------------------------------------------------------------------------------------------------------

struct LinkRsp {
	struct Person {
		std::string id, name;
	};
	std::optional<std::string> provider;  // the name on the sign-in button; absent: nobody can be linked now
	std::optional<std::string> linked;    // the name at the provider
	std::optional<Person> candidate;      // who signed in there and waits for the yes
};

// The candidate of the request's session, if there is one yet.
Candidate *candidate_of(const Request &req)
{
	auto it = candidates.find(req.auth->session_key);
	return it == candidates.end() || Clock::now() >= it->second.expires || it->second.username != req.auth->username ? nullptr : &it->second;
}

// In the event log: what user did with the link of the account username to the person name.
void record_link(const Request &req, const std::string &what, const std::string &username, const std::string &name)
{
	log::info("account {} {} by {}: {}", username, what, req.auth->username, name);
	system::journal::Entry entry;
	entry.kind = "security";
	entry.severity = "info";
	entry.message = "security.account-" + what;
	entry.vars = {{"user", username}, {"name", name}, {"via", openid_connect}, {"actor", req.auth->username}, {"address", client_address(req)}};
	loop::blocking([entry = std::move(entry)] { system::journal::add(entry); });
}

void get_link(Request &req, Response &res)
{
	res.set_header("Cache-Control", "no-store");
	LinkRsp data;
	std::string error;
	auto user = req.auth->has_token ? store().get(req.auth->username, error) : std::nullopt;
	if (user && user->origin().empty()) {
		const auto conf = external::settings().oidc;
		if (conf.enabled) data.provider = conf.name.empty() ? openid_connect : conf.name;
		if (user->oidc_link) data.linked = user->oidc_link->name;
		else if (auto *c = candidate_of(req); c && conf.enabled) data.candidate = {c->id, c->link.name};
	}
	api::ok(res, data);
}

struct LinkStartRsp {
	std::string url;
};

// The refusals of the two below: the message is a word as in turned_away.
void start_link(Request &req, Response &res)
{
	res.set_header("Cache-Control", "no-store");
	const auto conf = external::settings().oidc;
	if (!conf.enabled) return api::err(res, -2, "off");
	std::string error;
	auto user = req.auth->has_token ? store().get(req.auth->username, error) : std::nullopt;
	if (!user || !user->origin().empty() || user->oidc_link) return api::err(res, -2, "failed");
	candidates.erase(req.auth->session_key);
	Attempt attempt;
	attempt.purpose = Purpose::link;
	attempt.oidc.ask = asks_to_sign_in(conf) ? oidc::Attempt::Ask::sign_in : oidc::Attempt::Ask::account;
	attempt.username = user->username;
	attempt.session_key = req.auth->session_key;
	begin(req, res, conf, std::move(attempt), [](Response &out, const std::string &url, const std::string &reason) {
		if (url.empty()) api::err(out, -2, reason);
		else api::ok(out, LinkStartRsp{url});
	});
}

struct LinkConfirm {
	std::string id;
};

void confirm_link(Request &req, Response &res)
{
	LinkConfirm body;
	if (!json::read_bounded(body, req.body) || body.id.empty()) return api::err(res, -1, "invalid parameters");
	auto *found = req.auth->has_token ? candidate_of(req) : nullptr;
	// The id: the yes was to this person, not to one who signed in at the provider meanwhile.
	if (!found || found->id != body.id) return api::err(res, -2, "expired");
	const Candidate candidate = *found;
	candidates.erase(req.auth->session_key);
	if (!external::settings().oidc.enabled) return api::err(res, -2, "off");
	std::string error;
	if (!store().link_oidc(candidate.username, req.auth->token_version, candidate.link, error)) {
		log::warn("account {} not linked: {}", candidate.username, error);
		return api::err(res, -2, error == errors::identity_used ? "used" : "failed");
	}
	record_link(req, "linked", candidate.username, candidate.link.name);
	api::ok(res);
}

// Takes the link of username away; its name, or nullopt: there was none, or error. end: its sessions end.
std::optional<std::string> take_link(const std::string &username, bool end, std::string &error)
{
	std::optional<std::string> name;
	auto user = store().modify(username, [&](User &u, bool &save) -> std::optional<std::string> {
		if (!u.oidc_link) return std::nullopt;
		name = u.oidc_link->name;
		u.oidc_link.reset();
		if (end) u.token_version++;
		save = true;
		return std::nullopt;
	}, error);
	return user ? name : std::nullopt;
}

void remove_link(Request &req, Response &res)
{
	// Without it the other sign-ins cannot be told from this one.
	if (req.auth->has_token && req.auth->sign_in_id.empty()) return api::err(res, -3, "this sign-in is too old: sign in again first");
	std::string error;
	auto name = take_link(req.auth->username, false, error);
	if (!error.empty()) return api::err(res, -2, error);
	if (!name) return api::ok(res);
	record_link(req, "unlinked", req.auth->username, *name);
	// They may have been made through the provider.
	forget_challenges(req.auth->username);
	if (auto e = end_other_sign_ins(req)) return api::err(res, -3, *e);
	api::ok(res);
}

void remove_user_link(Request &req, Response &res)
{
	std::string username = req.param("username"), error;
	if (username == req.auth->username) return api::err(res, -1, "remove your own link in your account");
	auto user = store().get(username, error);
	if (!user) return api::err(res, -2, error);
	if (user->system_account) return api::err(res, -3, "the device owner must remove its own link");
	auto name = take_link(username, true, error);
	if (!error.empty()) return api::err(res, -4, error);
	if (name) {
		revoke_user_sessions(username);
		record_link(req, "unlinked", username, *name);
	}
	api::ok(res);
}

// --- settings ------------------------------------------------------------------------------------------------------

struct MethodsRsp {
	std::optional<std::string> oidc;  // the name on the button
};

void methods(Request &, Response &res)
{
	MethodsRsp data;
	const auto conf = external::settings().oidc;
	if (conf.enabled && config::get().authentication != "disable") data.oidc = conf.name.empty() ? "OpenID Connect" : conf.name;
	res.set_header("Cache-Control", "no-store");
	api::ok(res, data);
}

// The settings as the page has them: passwords go in and never out.
struct LdapForm {
	bool enabled = false;
	std::string server;
	int port = 636;
	std::string security, ca;
	bool skipVerify = false;
	std::string bindDn;
	std::optional<std::string> bindPassword;  // absent: as it is
	std::optional<bool> bindPasswordSet;
	std::string baseDn, userFilter, groupAttribute, groupBase, groupFilter;
	external::Roles roles;
};
struct OidcForm {
	bool enabled = false;
	std::string name, issuer, clientId;
	std::optional<std::string> clientSecret;  // absent: as it is
	std::optional<bool> clientSecretSet;
	std::string ca, scopes, usernameClaim, groupsClaim;
	external::Roles roles;
};
struct SettingsRsp {
	LdapForm ldap;
	OidcForm oidc;
	std::string redirectUri;  // to register at the provider, for the address this page is open at
};

LdapForm form_of(const external::LdapSettings &s)
{
	const auto &d = s.directory;
	return {s.enabled, d.server, d.port, d.security, d.ca, d.skipVerify, d.bindDn, std::nullopt, !d.bindPassword.empty(),
	        d.baseDn, d.userFilter, d.groupAttribute, d.groupBase, d.groupFilter, s.roles};
}

OidcForm form_of(const external::OidcSettings &s)
{
	const auto &p = s.provider;
	return {s.enabled, s.name, p.issuer, p.clientId, std::nullopt, !p.clientSecret.empty(), p.ca, p.scopes, p.usernameClaim, p.groupsClaim, s.roles};
}

// A password that was kept goes only to the server, and for the account, it was entered for.
external::LdapSettings settings_of(const LdapForm &f, const external::LdapSettings &old)
{
	const bool same = f.server == old.directory.server && f.bindDn == old.directory.bindDn;
	return {f.enabled,
	        {f.server, f.port, f.security, f.ca, f.skipVerify, f.bindDn, f.bindPassword.value_or(same ? old.directory.bindPassword : ""), f.baseDn, f.userFilter,
	         f.groupAttribute, f.groupBase, f.groupFilter},
	        f.roles};
}

external::OidcSettings settings_of(const OidcForm &f, const external::OidcSettings &old)
{
	const bool same = f.issuer == old.provider.issuer && f.clientId == old.provider.clientId;
	return {f.enabled,
	        f.name,
	        {f.issuer, f.clientId, f.clientSecret.value_or(same ? old.provider.clientSecret : ""), f.ca, f.scopes, f.usernameClaim, f.groupsClaim},
	        f.roles};
}

void answer_settings(const Request &req, Response &res)
{
	const auto s = external::settings();
	res.set_header("Cache-Control", "no-store");
	api::ok(res, SettingsRsp{form_of(s.ldap), form_of(s.oidc), redirect_uri(req)});
}

// Reads the form in req over the settings there are; nullopt: refused, and answered.
template <class Form, class Settings>
std::optional<Settings> read_form(const Request &req, Response &res, const Settings &old)
{
	Form form = form_of(old);
	if (!json::read_bounded(form, req.body)) return api::err(res, -1, "invalid parameters"), std::nullopt;
	return settings_of(form, old);
}

// Ends the sessions of everyone from an origin that is switched off, and of the accounts linked to it: which of theirs
// were made there is not known. Of the account that does it the session of req stays, which has just confirmed the password.
void end_origin(const std::string &origin, const Request &req)
{
	std::string error;
	auto users = store().list(error);
	if (!users) return;
	for (const auto &u : *users) {
		if (u.origin() == origin) external::lost_access(u.username, u.password_hash);
		else if (origin == "oidc" && u.oidc_link && req.auth && u.username == req.auth->username) {
			forget_challenges(u.username);
			// One too old to be told from the others ends with them.
			if (end_other_sign_ins(req)) external::link_lost_access(u.username, u.oidc_link->mark);
		} else if (origin == "oidc" && u.oidc_link) external::link_lost_access(u.username, u.oidc_link->mark);
	}
}

template <class Form, auto part>
void set_settings(Request &req, Response &res)
{
	auto all = external::settings();
	auto next = read_form<Form>(req, res, all.*part);
	if (!next) return;
	if (next->enabled)
		if (auto e = external::problem(*next)) return api::err(res, -2, *e);
	const bool off = (all.*part).enabled && !next->enabled;
	all.*part = *next;
	if (!external::save(all)) {
		log::error("cannot write {}", external::settings_file);
		return api::err(res, -3, "the settings could not be saved");
	}
	constexpr bool ldap = std::is_same_v<Form, LdapForm>;
	log::info("sign-in through {} {} by {}", ldap ? "LDAP" : "OpenID Connect", next->enabled ? "set" : "switched off", req.auth ? req.auth->username : "");
	if (off) end_origin(ldap ? "ldap" : "oidc", req);
	answer_settings(req, res);
}

struct LdapTest {
	std::string username, password;
	std::optional<glz::raw_json> settings;
};
struct LdapTestRsp {
	std::string result;  // "ok", "wrong", "failed"
	std::string detail, dn, role;
	std::vector<std::string> groups;
};

void test_ldap(Request &req, Response &res)
{
	LdapTest test;
	if (!json::read_bounded(test, req.body) || test.username.empty() || test.password.empty() || !test.settings)
		return api::err(res, -1, "invalid parameters");
	const auto old = external::settings().ldap;
	LdapForm form = form_of(old);
	if (!json::read_bounded(form, test.settings->str)) return api::err(res, -1, "invalid parameters");
	auto conf = settings_of(form, old);
	if (auto e = external::problem(conf)) return api::err(res, -2, *e);
	if (auto e = validate_username(test.username)) return api::err(res, -2, *e);
	http::defer(req, res, [conf, test](Response &out) {
		auto answer = ldap::check(conf.directory, test.username, test.password);
		using Kind = ldap::Answer::Kind;
		LdapTestRsp data{answer.kind == Kind::ok ? "ok" : answer.kind == Kind::wrong ? "wrong" : "failed", answer.detail, answer.dn, "", answer.groups};
		if (answer.kind == Kind::ok) data.role = external::role_of(conf.roles, answer.groups);
		api::ok(out, data);
	});
}

void test_oidc(Request &req, Response &res)
{
	auto conf = read_form<OidcForm>(req, res, external::settings().oidc);
	if (!conf) return;
	if (auto e = external::problem(*conf)) return api::err(res, -2, *e);
	http::defer(req, res, [conf = *conf](Response &out) {
		std::string error;
		if (!provider_documents(conf.provider, true, error)) return api::err(out, -4, error);
		api::ok(out);
	});
}

} // namespace

void external::record(Denial denial, const std::string &via, const std::string &address)
{
	if (denial.message.empty()) return;
	static std::map<std::string, Clock::time_point> held;  // until when
	const auto now = Clock::now();
	std::erase_if(held, [&](const auto &h) { return now >= h.second; });
	const auto user = denial.vars.find("user");
	const bool person = user != denial.vars.end();
	if (!held.emplace(denial.message + "\n" + via + "\n" + (person ? user->second : denial.cause), now + (person ? 10min : 60min)).second) return;
	denial.vars.insert({{"via", via}, {"address", address}});
	system::journal::Entry entry;
	entry.kind = "security";
	entry.severity = "warning";
	entry.message = std::move(denial.message);
	entry.vars = std::move(denial.vars);
	loop::blocking([entry = std::move(entry)] { system::journal::add(entry); });
}

void add_external_routes(http::Router &r)
{
	const Guard admin{{"admin"}}, admin_recent{{"admin"}, true};
	r.add("GET", "/api/auth/methods", methods);
	r.add("GET", "/api/auth/oidc/start", oidc_start);
	r.add("GET", "/api/auth/oidc/callback", oidc_callback);
	r.add("GET", "/api/auth/oidc/link", guarded(get_link, viewer_guard()));
	r.add("POST", "/api/auth/oidc/link", guarded(start_link, Guard{.recent_auth = true, .viewer = true}));
	r.add("POST", "/api/auth/oidc/link/confirm", guarded(confirm_link, Guard{.recent_auth = true, .viewer = true}));
	r.add("DELETE", "/api/auth/oidc/link", guarded(remove_link, Guard{.recent_auth = true, .viewer = true}));
	r.add("DELETE", "/api/auth/users/:username/oidc", guarded(remove_user_link, admin_recent));
	r.add("GET", "/api/auth/external", guarded([](Request &req, Response &res) { answer_settings(req, res); }, admin));
	r.add("POST", "/api/auth/external/ldap", guarded(set_settings<LdapForm, &external::Settings::ldap>, admin_recent));
	r.add("POST", "/api/auth/external/oidc", guarded(set_settings<OidcForm, &external::Settings::oidc>, admin_recent));
	r.add("POST", "/api/auth/external/ldap/test", guarded(test_ldap, admin_recent));
	r.add("POST", "/api/auth/external/oidc/test", guarded(test_oidc, admin_recent));
}

} // namespace nkos::auth
