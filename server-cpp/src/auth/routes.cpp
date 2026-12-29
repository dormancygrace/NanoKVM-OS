#include "auth/routes.hpp"
#include "notify/notify.hpp"

#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/api_tokens.hpp"
#include "auth/brute_force.hpp"
#include "auth/external.hpp"
#include "auth/jwt.hpp"
#include "auth/password.hpp"
#include "auth/session.hpp"
#include "auth/store.hpp"
#include "auth/totp.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "config/config.hpp"

#include <glaze/glaze.hpp>

#include <chrono>
#include <ctime>
#include <map>
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <cstdio>
#include <memory>
#include <sys/wait.h>
#include <unistd.h>

namespace nkos::auth {

void note_root_password()
{
	if (::access("/etc/init.d/nanokvm-boot-ok", X_OK) != 0) return;
	if (!process::run({"rc-service", "nanokvm-boot-ok", "note"}).ok())
		log::warn("the rescue system keeps the previous root password until the next restart");
}

namespace {

using namespace std::chrono_literals;
using http::Request;
using http::Response;

constexpr auto penalty = 1s;
constexpr const char *return_token_header = "x-nanokvm-return-token";

// What an asynchronous handler keeps of its request: the request object belongs to the connection.
struct Call {
	std::uint64_t id;
	Response response;  // headers prepared on the loop thread
	std::string cookie_name;
	bool secure_cookie;
	bool return_token;
	std::string client;  // login key
	std::string address;  // the client's address (GetClientIP)
	std::string user_agent;
	bool holds_slot = false;  // admitted by begin_login_attempt and not yet released
};

std::shared_ptr<Call> keep(const Request &req)
{
	auto call = std::make_shared<Call>();
	call->id = req.id;
	call->cookie_name = session_cookie_name(req);
	call->secure_cookie = call->cookie_name == cookie_name;
	std::string flag = req.header(return_token_header);
	while (!flag.empty() && flag.back() == ' ') flag.pop_back();
	while (!flag.empty() && flag.front() == ' ') flag.erase(0, 1);
	for (auto &c : flag) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	call->return_token = flag == "true";
	call->address = client_address(req);
	call->client = login_key(call->address);
	call->user_agent = req.header("user-agent");
	return call;
}

std::shared_ptr<Call> start(Request &req, Response &res)
{
	auto call = keep(req);
	call->response.headers = res.headers;  // the security headers set by the middleware
	res.pending = true;
	return call;
}

// The address's login slot is held until the answer is out: the failure is recorded and its delay has passed
// before the next waiter of the same address is admitted.
void release_slot(const std::shared_ptr<Call> &call)
{
	if (!call->holds_slot) return;
	call->holds_slot = false;
	release_login(call->client);
}

void finish(const std::shared_ptr<Call> &call)
{
	http::complete(call->id, std::move(call->response));
	release_slot(call);
}

void finish_after(const std::shared_ptr<Call> &call, std::chrono::milliseconds delay)
{
	loop::after(delay, [call] { finish(call); });
}

void fail(const std::shared_ptr<Call> &call, std::chrono::milliseconds delay, int code, const std::string &msg)
{
	api::err(call->response, code, msg);
	finish_after(call, delay);
}

struct LockedRsp {
	std::int64_t retryAfter;
};

// Answers a refused attempt. A locked client learns in how many seconds, counted from the answer, it may try again.
void refuse(const std::shared_ptr<Call> &call, std::chrono::milliseconds delay, const Refusal &refused)
{
	if (!refused.until) return fail(call, delay, refused.code, refused.message);
	const auto left = std::chrono::ceil<std::chrono::seconds>(*refused.until - std::chrono::steady_clock::now() - delay);
	std::string data;
	(void)glz::write_json(LockedRsp{std::max<std::int64_t>(left.count(), 1)}, data);
	api::send(call->response, refused.code, refused.message, data);
	finish_after(call, delay);
}

// A new sign-in: set_session_cookie with what the call kept, and its entry in the list of sign-ins.
void set_cookie(Call &call, const std::string &token)
{
	auto line = [](const std::string &name, const std::string &value, int max_age, bool secure) {
		std::string l = name + "=" + value + "; Path=/";
		if (max_age > 0) l += "; Max-Age=" + std::to_string(max_age);
		else if (max_age < 0) l += "; Max-Age=0";
		l += "; HttpOnly";
		if (secure) l += "; Secure";
		return l + "; SameSite=Strict";
	};
	if (call.secure_cookie) call.response.add_header("Set-Cookie", line(http_cookie_name, "", -1, true));
	else call.response.add_header("Set-Cookie", line(cookie_name, "", -1, false));
	note_sign_in(token, call.address, call.user_agent);
	call.response.add_header("Set-Cookie", line(call.cookie_name, token,
	                                            static_cast<int>(config::get().jwt.refresh_token_duration), call.secure_cookie));
}

struct LoginRsp {
	std::string token;
};

// The session of a finished sign-in: a token, the cookie and the records of it.
std::optional<std::string> open_session(Call &call, const User &user)
{
	auto token = generate(user.username, user.token_version, sign_in_generation(user.username, user.token_version));
	if (!token) return std::nullopt;
	set_cookie(call, *token);
	log::info("user logged in: {}", user.username);
	nkos::notify::login_succeeded(user.username, call.address);
	return token;
}

// finishLogin: the record of the client cleared, a token, the cookie.
void finish_login(const std::shared_ptr<Call> &call, const User &user)
{
	clear_login_attempt(call->client, user.username);
	if (user.totp) note_second_factor(user.username, call->client);
	auto token = open_session(*call, user);
	if (!token) return fail(call, 0ms, -1, "Failed to sign session token");
	if (call->return_token) api::ok(call->response, LoginRsp{*token});
	else api::ok(call->response);
	finish(call);
}

// Answers a check that ended without a verdict on the password: true when it did.
bool check_unfinished(const std::shared_ptr<Call> &call, const external::Check &check)
{
	if (check.refusal == external::Check::Refusal::unavailable) fail(call, penalty, -12, "the directory does not answer");
	else if (check.refusal == external::Check::Refusal::no_access) fail(call, penalty, -13, "the account has no access to this device");
	else return false;
	return true;
}

// loginFailedFor.
void login_failed(const std::shared_ptr<Call> &call, const std::string &username)
{
	if (auto refused = record_login_failure(call->client, username)) return refuse(call, 2 * penalty, *refused);
	fail(call, 2 * penalty, -2, "invalid username or password");
}

std::optional<std::string> trimmed_field(const api::Params &p, const std::string &name, bool &ok)
{
	return p.string(name, ok);
}

// --- two-factor sign-in -----------------------------------------------------------------------------------------

constexpr const char *totp_issuer = "NanoKVM";
constexpr auto challenge_lifetime = 5min;
constexpr int challenge_attempts = 5;
constexpr size_t max_challenges = 256;
constexpr auto setup_lifetime = 10min;
constexpr const char *clock_error = "the device clock is not set; use a recovery code or set the date and time";

using Clock = std::chrono::system_clock;

struct Challenge {
	std::string username;
	std::uint64_t token_version;
	std::string client;
	Clock::time_point expires;
	int attempts = 0;
};
std::map<std::string, Challenge> challenges;

void prune_challenges(Clock::time_point now)
{
	for (auto it = challenges.begin(); it != challenges.end();)
		it = now >= it->second.expires ? challenges.erase(it) : std::next(it);
}

std::optional<std::string> new_challenge(const User &user, const std::string &client)
{
	unsigned char raw[32];
	if (RAND_bytes(raw, sizeof raw) != 1) return std::nullopt;
	static const char hex[] = "0123456789abcdef";
	std::string id;
	for (unsigned char b : raw) id += hex[b >> 4], id += hex[b & 15];
	auto now = Clock::now();
	prune_challenges(now);
	if (challenges.size() >= max_challenges) {
		auto oldest = challenges.begin();
		for (auto it = challenges.begin(); it != challenges.end(); ++it)
			if (it->second.expires < oldest->second.expires) oldest = it;
		challenges.erase(oldest);
	}
	challenges[id] = Challenge{user.username, user.token_version, client, now + challenge_lifetime, 0};
	return id;
}

// takeChallengeAttempt: a copy of the challenge of id for client, counting the attempt.
std::optional<Challenge> take_challenge(const std::string &id, const std::string &client)
{
	prune_challenges(Clock::now());
	auto it = challenges.find(id);
	if (it == challenges.end() || it->second.client.size() != client.size() ||
	    CRYPTO_memcmp(it->second.client.data(), client.data(), client.size()) != 0)
		return std::nullopt;
	it->second.attempts++;
	Challenge copy = it->second;
	if (it->second.attempts >= challenge_attempts) challenges.erase(it);
	return copy;
}

bool clock_plausible()
{
	std::time_t t = std::time(nullptr);
	std::tm g{};
	gmtime_r(&t, &g);
	return g.tm_year + 1900 >= 2025;
}

// Refuses an app code while the account has had too many wrong ones. Who is signed in from this client already is not
// affected, so that somebody who only knows the password cannot keep the owner out.
bool app_code_refused(const std::shared_ptr<Call> &call, const std::string &username, std::uint64_t token_version, const std::string &otp)
{
	if (!totp::app_code(otp) || !too_many_wrong_app_codes(username) || gave_second_factor(username, call->client) ||
	    signed_in_from(username, token_version, call->client))
		return false;
	fail(call, 2 * penalty, -5, "too many wrong codes for this account; use a recovery code or try again later");
	return true;
}

void second_factor_failed(const std::shared_ptr<Call> &call, const std::string &username, const std::string &otp)
{
	if (totp::app_code(otp)) record_wrong_app_code(username);
	if (auto refused = record_login_failure(call->client, username)) return refuse(call, 2 * penalty, *refused);
	if (!clock_plausible()) return fail(call, 2 * penalty, -7, clock_error);
	fail(call, 2 * penalty, -2, totp::invalid_code);
}

void log_recovery(const std::string &username, bool recovery, int left)
{
	if (recovery) log::warn("user {} signed in with a recovery code; {} left", username, left);
}

struct ChallengeRsp {
	std::string challenge;
};

// requireSecondFactor: with a code, the code; without, a challenge for /api/auth/login/totp.
void require_second_factor(const std::shared_ptr<Call> &call, const User &user, const std::string &otp)
{
	if (!otp.empty()) {
		if (app_code_refused(call, user.username, user.token_version, otp)) return;
		bool recovery = false;
		int left = 0;
		std::string error;
		auto verified = totp::verify(user.username, user.token_version, otp, std::time(nullptr), recovery, left, error);
		if (!verified && error == totp::account_changed) return login_failed(call, user.username);
		if (!verified) return second_factor_failed(call, user.username, otp);
		log_recovery(verified->username, recovery, left);
		return finish_login(call, *verified);
	}
	auto id = new_challenge(user, call->client);
	if (!id) return fail(call, 0ms, -3, "authentication unavailable");
	std::string data;
	(void)glz::write_json(ChallengeRsp{*id}, data);
	api::send(call->response, -6, "authentication code required", data);
	finish(call);
}

void login_totp(Request &req, Response &res)
{
	res.set_header("Cache-Control", "no-store");
	res.set_header("Vary", "X-NanoKVM-Return-Token");
	auto call = start(req, res);
	call->response.headers = res.headers;
	if (auto refused = check_login_attempt(call->client)) return refuse(call, 3 * penalty, *refused);
	bool ok = true;
	auto params = api::Params::bind(req);
	std::optional<std::string> challenge, otp;
	if (params) {
		challenge = params->string("challenge", ok);
		otp = params->string("otp", ok);
	}
	if (!params || !ok || !challenge || challenge->empty() || !otp || otp->empty())
		return fail(call, 3 * penalty, -1, "invalid parameters");
	begin_login_attempt(call->client, [call, id = *challenge, otp = *otp](std::optional<Refusal> refused) {
		if (refused) return refuse(call, 3 * penalty, *refused);
		call->holds_slot = true;
		auto c = take_challenge(id, call->client);
		if (!c) return fail(call, 2 * penalty, -8, "the login expired; sign in again");
		if (app_code_refused(call, c->username, c->token_version, otp)) return;
		bool recovery = false;
		int left = 0;
		std::string error;
		auto user = totp::verify(c->username, c->token_version, otp, std::time(nullptr), recovery, left, error);
		if (!user && error == totp::account_changed) {
			challenges.erase(id);
			return fail(call, 0ms, -8, "the login expired; sign in again");
		}
		if (!user) return second_factor_failed(call, c->username, otp);
		challenges.erase(id);
		log_recovery(user->username, recovery, left);
		finish_login(call, *user);
	});
}

void login(Request &req, Response &res)
{
	res.set_header("Cache-Control", "no-store");
	res.set_header("Vary", "X-NanoKVM-Return-Token");
	if (config::get().authentication == "disable") return api::ok(res);
	auto call = start(req, res);
	call->response.headers = res.headers;
	if (auto refused = check_login_attempt(call->client)) return refuse(call, 3 * penalty, *refused);
	bool ok = true;
	auto params = api::Params::bind(req);
	std::optional<std::string> username, password, encoding, otp;
	if (params) {
		username = trimmed_field(*params, "username", ok);
		password = trimmed_field(*params, "password", ok);
		encoding = trimmed_field(*params, "passwordEncoding", ok);
		otp = trimmed_field(*params, "otp", ok);
	}
	if (!params || !ok || !username || username->empty() || !password || password->empty())
		return fail(call, 3 * penalty, -1, "invalid parameters");
	begin_login_attempt(call->client, [call, username = *username, password = *password, encoding = encoding.value_or(""),
	                                   otp = otp.value_or("")](std::optional<Refusal> refused) {
		if (refused) return refuse(call, 3 * penalty, *refused);
		call->holds_slot = true;
		auto plain = decode_credential(password, encoding);
		if (!plain || plain->empty()) return login_failed(call, "");
		external::check_password(username, *plain, [call, username, otp](const external::Check &check) {
			external::record(check.denial, "LDAP", call->address);
			if (!check.error.empty()) {
				log::error("load account during login: {}", check.error);
				return fail(call, 2 * penalty, -3, "authentication unavailable");
			}
			if (check_unfinished(call, check)) return;
			if (!check.user) return login_failed(call, username);
			if (check.user->totp) return require_second_factor(call, *check.user, otp);
			finish_login(call, *check.user);
		});
	});
}

void logout(Request &req, Response &res)
{
	const auto &conf = config::get();
	if (req.auth && conf.authentication != "disable" && conf.jwt.revoke_tokens_on_logout) {
		std::string error;
		if (!store().revoke(req.auth->username, error)) return api::err(res, -1, "failed to revoke session");
		revoke_user_sessions(req.auth->username);
		log::info("user logged out: {}", req.auth->username);
	}
	clear_session_cookie(req, res);
	api::ok(res);
}

struct AccountRsp {
	std::string username;
	std::string role;
	bool mustChangePassword = false;
	bool totpEnabled = false;
	std::optional<int> recoveryCodesLeft;  // omitempty
	std::optional<std::string> origin;     // "ldap" or "oidc"; absent for an account of the device
};

void account(Request &req, Response &res)
{
	if (!req.auth) return api::err(res, -1, "get account failed");
	AccountRsp data{req.auth->username, req.auth->role, req.auth->must_change_password, false, std::nullopt, std::nullopt};
	std::string error;
	auto user = store().get(req.auth->username, error);
	if (user && user->totp) {
		data.totpEnabled = true;
		if (!user->totp->recovery_hashes.empty()) data.recoveryCodesLeft = static_cast<int>(user->totp->recovery_hashes.size());
	}
	if (user && !user->origin().empty()) data.origin = user->origin();
	api::ok(res, data);
}

struct PasswordUpdatedRsp {
	bool isUpdated = false;
};

void password_updated(Request &req, Response &res)
{
	if (config::get().authentication == "disable") return api::ok(res, PasswordUpdatedRsp{true});
	if (!req.auth) return api::err(res, -1, "invalid session");
	std::string error;
	auto user = store().get(req.auth->username, error);
	if (!user) return api::err(res, -2, "failed to get password state");
	api::ok(res, PasswordUpdatedRsp{!user->must_change_password});
}

// passwd root, the password twice on its input.
std::optional<std::string> change_root_password(const std::string &password)
{
	int in[2];
	if (pipe(in) != 0) return std::string("cannot start passwd");
	pid_t pid = fork();
	if (pid < 0) return std::string("cannot start passwd");
	if (pid == 0) {
		dup2(in[0], 0);
		close(in[0]);
		close(in[1]);
		process::cloexec_inherited();
		execlp("passwd", "passwd", "root", static_cast<char *>(nullptr));
		_exit(127);
	}
	close(in[0]);
	std::string line = password + "\n";
	bool ok = write(in[1], line.data(), line.size()) == static_cast<ssize_t>(line.size());
	usleep(100000);
	ok = ok && write(in[1], line.data(), line.size()) == static_cast<ssize_t>(line.size());
	close(in[1]);
	int status = 0;
	waitpid(pid, &status, 0);
	if (!ok || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		log::error("failed to change root password");
		return std::string("exit status " + std::to_string(WIFEXITED(status) ? WEXITSTATUS(status) : -1));
	}
	return std::nullopt;
}

// changeUserPassword: the device owner's password is root's too. Runs on the worker.
std::optional<User> change_user_password(const std::string &username, const std::string &password,
                                         const std::function<std::optional<std::string>(const User &)> &expect, std::string &error)
{
	if (auto e = validate_password(password)) return error = *e, std::nullopt;
	auto user = store().get(username, error);
	if (!user) return std::nullopt;
	std::function<std::optional<std::string>()> after;
	if (user->system_account && user->role == "admin" && user->enabled) after = [password] { return change_root_password(password); };
	auto changed = store().set_password(username, password, expect, after, error);
	// Outside the store's lock: every request of a session waits for that, on the loop thread.
	if (changed && after) note_root_password();
	return changed;
}

struct ChangePasswordRsp {
	bool signedIn = false;
	std::optional<std::string> token;
};

void change_password(Request &req, Response &res)
{
	bool ok = true;
	auto params = api::Params::bind(req);
	std::optional<std::string> next, current, encoding;
	if (params) {
		next = params->string("password", ok);
		current = params->string("currentPassword", ok);
		encoding = params->string("passwordEncoding", ok);
	}
	if (!params || !ok || !next || next->empty()) return api::err(res, -1, "invalid parameters");
	if (!req.auth) return api::err(res, -2, "invalid session");
	auto call = start(req, res);
	bool forced = req.auth->must_change_password;
	std::string username = req.auth->username;
	std::uint64_t version = req.auth->token_version;
	bool has_token = req.auth->has_token;
	auto decoded = decode_new_password(*next, encoding.value_or(""));

	auto apply = [call, username, forced, version, has_token, decoded] {
		if (!decoded || decoded->empty()) {
			api::err(call->response, -5, "invalid password");
			return finish(call);
		}
		loop::work([call, username, forced, version, has_token, password = *decoded] {
			std::string error;
			std::function<std::optional<std::string>(const User &)> expect;
			if (forced)
				expect = [version, has_token](const User &u) -> std::optional<std::string> {
					if (!has_token || !u.must_change_password || u.token_version != version) return std::string("stale");
					return std::nullopt;
				};
			auto user = change_user_password(username, password, expect, error);
			loop::post([call, username, forced, user, error] {
				if (!user && error == "stale") {
					api::err(call->response, -2, "invalid session");
					return finish(call);
				}
				if (!user) {
					api::err(call->response, -5, error);
					return finish(call);
				}
				revoke_user_sessions(username);
				log::info("password changed for user: {}", username);
				auto clear = [&] {
					bool secure = call->secure_cookie;
					for (const char *name : {cookie_name, http_cookie_name})
						call->response.add_header("Set-Cookie", std::string(name) + "=; Path=/; Max-Age=0; HttpOnly" +
						                                            (secure ? "; Secure" : "") + "; SameSite=Strict");
				};
				if (!forced) {
					clear();
					api::ok(call->response);
					return finish(call);
				}
				auto token = generate(user->username, user->token_version,
				                      sign_in_generation(user->username, user->token_version));
				if (!token) return fail(call, 0ms, -1, "Failed to sign session token");
				call->response.set_header("Cache-Control", "no-store");
				set_cookie(*call, *token);
				ChangePasswordRsp data{true, std::nullopt};
				if (call->return_token) data.token = token;
				api::ok(call->response, data);
				finish(call);
			});
		});
	};

	if (forced) return apply();
	auto plain = decode_credential(current.value_or(""), encoding.value_or(""));
	if (!plain || plain->empty()) {
		api::err(call->response, -3, "current password is required");
		return finish(call);
	}
	begin_login_attempt(call->client, [call, username, current = *plain, apply](std::optional<Refusal> refused) {
		if (refused) return refuse(call, 3 * penalty, *refused);
		call->holds_slot = true;
		external::check_password(username, current, [call, username, apply](const external::Check &check) {
			if (!check.error.empty()) return fail(call, 0ms, -4, "authentication unavailable");
			if (check_unfinished(call, check)) return;
			if (!check.user) {
				if (auto refused = record_login_failure(call->client, username))
					return refuse(call, 2 * penalty, *refused);
				return fail(call, 2 * penalty, -3, "current password is incorrect");
			}
			apply();
		});
	});
}

struct IdleRsp {
	bool available = false;
	int limit = 0;
	int left = 0;
	std::vector<int> limits;
};

IdleRsp idle_answer(const Request &req, bool touch)
{
	auto [limit, left] = idle_status(req, touch);
	return IdleRsp{config::get().authentication != "disable", limit, left, idle_limits};
}

void set_idle(Request &req, Response &res)
{
	bool ok = true;
	auto params = api::Params::bind(req);
	std::optional<long long> limit;
	if (params) limit = params->integer("limit", ok);
	if (!params || !ok || !limit) return api::err(res, -1, "invalid arguments");
	if (auto e = set_idle_limit(static_cast<int>(*limit))) return api::err(res, -2, *e);
	api::ok(res, idle_answer(req, false));
}

struct ApiTokenInfo {
	std::string id, name, username, role;
	std::int64_t created = 0, expires = 0, used = 0;  // seconds; 0: never, not yet
	std::string address;
};
struct ApiTokensRsp {
	std::vector<ApiTokenInfo> tokens;
};
struct NewApiTokenRsp {
	std::string token;
};

void get_api_tokens(Request &req, Response &res)
{
	ApiTokensRsp data;
	for (const auto &t : list_api_tokens(req)) data.tokens.push_back({t.id, t.name, t.username, t.role, t.created, t.expires, t.used, t.address});
	api::ok(res, data);
}

void add_api_token(Request &req, Response &res)
{
	res.set_header("Cache-Control", "no-store");
	bool ok = true;
	auto params = api::Params::bind(req);
	std::optional<std::string> name, role;
	std::optional<long long> days;
	if (params) {
		name = params->string("name", ok);
		role = params->string("role", ok);
		days = params->integer("days", ok);
	}
	if (!params || !ok || !name || !role || days.value_or(0) < 0 || days.value_or(0) > max_api_token_days)
		return api::err(res, -1, "invalid parameters");
	std::string error;
	auto token = create_api_token(req, *name, *role, static_cast<int>(days.value_or(0)), error);
	if (!token) return api::err(res, -2, error);
	api::ok(res, NewApiTokenRsp{*token});
}

void remove_api_token(Request &req, Response &res)
{
	if (auto error = delete_api_token(req, req.param("id"))) return api::err(res, -2, *error);
	api::ok(res);
}

struct SignInsRsp {
	std::vector<SignInInfo> signIns;
};

void end_sign_in_route(Request &req, Response &res)
{
	std::string id = req.param("id");
	if (id.empty()) return api::err(res, -1, "invalid parameters");
	if (auto error = end_sign_in(req, id)) return api::err(res, -2, *error);
	api::ok(res);
}

void end_other_sign_ins_route(Request &req, Response &res)
{
	if (auto error = end_other_sign_ins(req)) return api::err(res, -2, *error);
	api::ok(res);
}

struct UserInfo {
	std::string username;
	std::string role;
	bool enabled = false;
	std::optional<bool> systemAccount;
	std::optional<bool> totpEnabled;
	std::optional<std::string> origin;
	std::optional<std::string> oidcLink;  // the name of the person at the provider the account is linked to
};
struct ListUsersRsp {
	std::vector<UserInfo> users;
};

void list_users(Request &, Response &res)
{
	std::string error;
	auto users = store().list(error);
	if (!users) return api::err(res, -1, "failed to load users");
	ListUsersRsp data;
	for (const auto &u : *users) {
		UserInfo info{u.username, u.role, u.enabled, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
		if (u.system_account) info.systemAccount = true;
		if (u.totp) info.totpEnabled = true;
		if (!u.origin().empty()) info.origin = u.origin();
		if (u.oidc_link) info.oidcLink = u.oidc_link->name;
		data.users.push_back(info);
	}
	api::ok(res, data);
}

void create_user(Request &req, Response &res)
{
	bool ok = true;
	auto params = api::Params::bind(req);
	std::optional<std::string> username, password, encoding, role;
	if (params) {
		username = params->string("username", ok);
		password = params->string("password", ok);
		encoding = params->string("passwordEncoding", ok);
		role = params->string("role", ok);
	}
	if (!params || !ok || !username || username->empty() || !password || password->empty() || !role || role->empty())
		return api::err(res, -1, "invalid parameters");
	auto plain = decode_new_password(*password, encoding.value_or(""));
	if (!plain || plain->empty()) return api::err(res, -2, "invalid password");
	if (auto e = validate_password(*plain)) return api::err(res, -2, *e);
	auto call = start(req, res);
	loop::work([call, username = *username, plain = *plain, role = *role] {
		std::string error;
		bool created = store().create(username, plain, role, error);
		loop::post([call, created, error, username, role] {
			if (!created) api::err(call->response, -3, error);
			else {
				api::ok(call->response);
				log::info("user created: {} ({})", username, role);
			}
			finish(call);
		});
	});
}

void update_user(Request &req, Response &res)
{
	bool ok = true;
	auto params = api::Params::bind(req);
	UserPatch patch;
	if (params) {
		patch.username = params->string("username", ok);
		patch.role = params->string("role", ok);
		patch.enabled = params->boolean("enabled", ok);
	}
	if (!params || !ok || (!patch.username && !patch.role && !patch.enabled)) return api::err(res, -1, "invalid parameters");
	std::string username = req.param("username"), error;
	bool changed = false;
	auto updated = store().update(req.auth ? req.auth->username : "", username, patch, changed, error);
	if (!updated) return api::err(res, -2, error);
	if (updated->username != username) move_api_tokens(username, updated->username);
	if (changed) revoke_user_sessions(username);
	api::ok(res);
	log::info("user updated: {}", updated->username);
}

void delete_user(Request &req, Response &res)
{
	std::string username = req.param("username"), error;
	if (!store().remove(req.auth ? req.auth->username : "", username, error)) return api::err(res, -1, error);
	move_api_tokens(username, "");
	revoke_user_sessions(username);
	api::ok(res);
	log::info("user deleted: {}", username);
}

void change_user_password_route(Request &req, Response &res)
{
	bool ok = true;
	auto params = api::Params::bind(req);
	std::optional<std::string> password, encoding;
	if (params) {
		password = params->string("password", ok);
		encoding = params->string("passwordEncoding", ok);
	}
	if (!params || !ok || !password || password->empty()) return api::err(res, -1, "invalid parameters");
	std::string username = req.param("username"), error;
	auto user = store().get(username, error);
	if (!user) return api::err(res, -2, error);
	if (user->system_account) return api::err(res, -3, "the device owner must change its own password");
	auto plain = decode_new_password(*password, encoding.value_or(""));
	if (!plain || plain->empty()) return api::err(res, -4, "invalid password");
	auto call = start(req, res);
	loop::work([call, username, plain = *plain] {
		std::string error;
		auto changed = change_user_password(username, plain, {}, error);
		loop::post([call, username, changed, error] {
			if (!changed) api::err(call->response, -4, error);
			else {
				revoke_user_sessions(username);
				api::ok(call->response);
				log::info("password reset for user: {}", username);
			}
			finish(call);
		});
	});
}

// --- TOTP setup and checks --------------------------------------------------------------------------------------

struct PendingSetup {
	std::string secret;
	Clock::time_point expires;
};
std::map<std::string, PendingSetup> setups;

struct TotpSetupRsp {
	std::string secret;
	std::string uri;
};
struct RecoveryCodesRsp {
	std::vector<std::string> recoveryCodes;
};

void totp_setup(Request &req, Response &res)
{
	res.set_header("Cache-Control", "no-store");
	std::string error;
	auto user = store().get(req.auth->username, error);
	if (!user) return api::err(res, -1, "invalid session");
	if (user->totp) return api::err(res, -2, totp::already_enabled);
	// The provider asks for its own second factor; a code asked for here would need a password to turn it off.
	if (user->origin() == "oidc") return api::err(res, -5, errors::external_account);
	auto secret = totp::new_secret();
	if (!secret) return api::err(res, -3, "cannot create a secret");
	setups[req.auth->username] = PendingSetup{*secret, Clock::now() + setup_lifetime};
	api::ok(res, TotpSetupRsp{*secret, totp::uri(totp_issuer, req.auth->username, *secret)});
}

void totp_enable(Request &req, Response &res)
{
	res.set_header("Cache-Control", "no-store");
	bool ok = true;
	auto params = api::Params::bind(req);
	std::optional<std::string> otp;
	if (params) otp = params->string("otp", ok);
	if (!params || !ok || !otp || otp->empty()) return api::err(res, -1, "invalid parameters");
	std::string username = req.auth->username;
	auto it = setups.find(username);
	if (it == setups.end() || Clock::now() >= it->second.expires) return api::err(res, -2, "start the setup again");
	auto step = totp::match(it->second.secret, *otp, std::time(nullptr), 0);
	if (step == 0) {
		auto call = start(req, res);
		return fail(call, penalty, clock_plausible() ? -3 : -7, clock_plausible() ? totp::invalid_code : clock_error);
	}
	std::vector<std::string> codes, hashes;
	if (!totp::new_recovery_codes(codes, hashes)) return api::err(res, -4, "cannot create recovery codes");
	std::string error;
	if (!totp::enable(username, it->second.secret, step, hashes, error)) return api::err(res, -4, error);
	setups.erase(username);
	log::info("two-factor authentication enabled for user: {}", username);
	api::ok(res, RecoveryCodesRsp{codes});
}

// checkCredentials: the signed-in account's password and, when required (or the account has TOTP), its second
// factor; then done(call, username). Errors answer the request.
void check_credentials(Request &req, Response &res, bool otp_required, bool require_second_factor,
                       std::function<void(const std::shared_ptr<Call> &, const std::string &)> done)
{
	bool ok = true;
	auto params = api::Params::bind(req);
	std::optional<std::string> password, encoding, otp;
	if (params) {
		password = params->string("password", ok);
		encoding = params->string("passwordEncoding", ok);
		otp = params->string("otp", ok);
	}
	if (!params || !ok || !password || password->empty() || (otp_required && (!otp || otp->empty())))
		return api::err(res, -1, "invalid parameters");
	if (!req.auth) return api::err(res, -1, "invalid session");
	auto plain = decode_credential(*password, encoding.value_or(""));
	if (!plain || plain->empty()) return api::err(res, -1, "invalid parameters");
	auto call = start(req, res);
	std::string username = req.auth->username;
	begin_login_attempt(call->client, [call, username, plain = *plain, code = otp.value_or(""), require_second_factor,
	                                   done](std::optional<Refusal> refused) {
		if (refused) return refuse(call, 3 * penalty, *refused);
		call->holds_slot = true;
		external::check_password(username, plain, [call, username, code, require_second_factor, done](const external::Check &check) {
			const auto &account = check.user;
			if (!check.error.empty()) return fail(call, 0ms, -4, "authentication unavailable");
			if (check_unfinished(call, check)) return;
			if (!account) {
				if (auto r = record_login_failure(call->client, username)) return refuse(call, 2 * penalty, *r);
				return fail(call, 2 * penalty, -3, "current password is incorrect");
			}
			// The checks are over: what follows is the caller's own work.
			if (!require_second_factor && !account->totp) {
				release_slot(call);
				return done(call, username);
			}
			bool recovery = false;
			int left = 0;
			std::string verify_error;
			auto verified = totp::verify(username, account->token_version, code, std::time(nullptr), recovery, left, verify_error);
			if (!verified && verify_error == totp::account_changed) return fail(call, 0ms, -3, "current password is incorrect");
			if (!verified && verify_error == totp::not_enabled) return fail(call, 0ms, -5, totp::not_enabled);
			if (!verified) return second_factor_failed(call, username, code);
			log_recovery(username, recovery, left);
			release_slot(call);
			done(call, username);
		});
	});
}

struct RecheckRsp {
	bool fresh = false;
	bool totp = false;
	std::optional<bool> oidc;  // confirmed at the provider (/api/auth/oidc/start?confirm=1) instead of with a password
};

void recheck_state(Request &req, Response &res)
{
	std::string error;
	auto account = store().get(req.auth->username, error);
	if (!account) return api::err(res, -4, "authentication unavailable");
	RecheckRsp data{recent_auth(req), account->totp.has_value(), std::nullopt};
	if (account->origin() == "oidc") data.oidc = true;
	api::ok(res, data);
}

void reset_user_totp(Request &req, Response &res)
{
	std::string username = req.param("username"), error;
	if (req.auth && username == req.auth->username) return api::err(res, -1, "turn off your own two-factor authentication in your account");
	auto user = store().get(username, error);
	if (!user) return api::err(res, -2, error);
	if (user->system_account) return api::err(res, -3, "the device owner must turn off its own two-factor authentication");
	bool was = false;
	if (!totp::disable(username, was, error)) return api::err(res, -4, error);
	if (was) log::info("two-factor authentication reset for user {} by {}", username, req.auth ? req.auth->username : "");
	api::ok(res);
}

} // namespace

void forget_challenges(const std::string &username)
{
	std::erase_if(challenges, [&](const auto &c) { return c.second.username == username; });
}

std::function<std::optional<std::string>(http::Response &, const User &)> session_opener(const http::Request &req)
{
	return [call = keep(req)](http::Response &response, const User &user) -> std::optional<std::string> {
		if (user.totp) {
			auto id = new_challenge(user, call->client);
			if (!id) return std::nullopt;
			return "/auth/login?challenge=" + *id;
		}
		call->response = std::move(response);
		bool opened = open_session(*call, user).has_value();
		response = std::move(call->response);
		if (!opened) return std::nullopt;
		return "/";
	};
}

void add_routes(http::Router &r)
{
	r.add("POST", "/api/auth/login", login);
	r.add("POST", "/api/auth/login/totp", login_totp);
	r.add("POST", "/api/auth/totp/setup", guarded(totp_setup, Guard{.recent_auth = true, .viewer = true}));
	r.add("POST", "/api/auth/totp/enable", guarded(totp_enable, viewer_guard()));
	r.add("POST", "/api/auth/totp/disable", guarded([](Request &req, Response &res) {
		check_credentials(req, res, true, true, [](const std::shared_ptr<Call> &call, const std::string &username) {
			bool was = false;
			std::string error;
			if (!totp::disable(username, was, error)) return fail(call, 0ms, -6, error);
			log::info("two-factor authentication disabled by user: {}", username);
			api::ok(call->response);
			finish(call);
		});
	}, viewer_guard()));
	r.add("POST", "/api/auth/totp/recovery-codes", guarded([](Request &req, Response &res) {
		res.set_header("Cache-Control", "no-store");
		check_credentials(req, res, true, true, [](const std::shared_ptr<Call> &call, const std::string &username) {
			std::vector<std::string> codes, hashes;
			std::string error = "cannot create recovery codes";
			if (!totp::new_recovery_codes(codes, hashes) || !totp::replace_recovery_codes(username, hashes, error))
				return fail(call, 0ms, -6, error);
			log::info("recovery codes replaced for user: {}", username);
			api::ok(call->response, RecoveryCodesRsp{codes});
			finish(call);
		});
	}, viewer_guard()));
	r.add("GET", "/api/auth/recheck", guarded(recheck_state, viewer_guard()));
	r.add("POST", "/api/auth/recheck", guarded([](Request &req, Response &res) {
		std::string session_key = req.auth ? req.auth->session_key : "";
		bool has_token = req.auth && req.auth->has_token;
		check_credentials(req, res, false, false, [session_key, has_token](const std::shared_ptr<Call> &call, const std::string &) {
			if (has_token) mark_recent_auth_key(session_key);
			api::ok(call->response);
			finish(call);
		});
	}, viewer_guard()));
	r.add("GET", "/api/auth/password", guarded(password_updated, viewer_guard()));
	r.add("GET", "/api/auth/account", guarded(account, viewer_guard()));
	r.add("POST", "/api/auth/password", guarded(change_password, viewer_guard()));
	r.add("POST", "/api/auth/logout", guarded(logout, viewer_guard()));
	r.add("GET", "/api/auth/idle", guarded([](Request &req, Response &res) { api::ok(res, idle_answer(req, false)); }, viewer_guard()));
	r.add("POST", "/api/auth/activity", guarded([](Request &req, Response &res) { api::ok(res, idle_answer(req, true)); }, viewer_guard()));
	r.add("GET", "/api/auth/sign-ins", guarded([](Request &req, Response &res) { api::ok(res, SignInsRsp{list_sign_ins(req)}); }, viewer_guard()));
	r.add("DELETE", "/api/auth/sign-ins/:id", guarded(end_sign_in_route, viewer_guard()));
	r.add("POST", "/api/auth/sign-ins/end-others", guarded(end_other_sign_ins_route, viewer_guard()));

	r.add("GET", "/api/auth/tokens", guarded(get_api_tokens, viewer_guard()));
	r.add("POST", "/api/auth/tokens", guarded(add_api_token, Guard{.recent_auth = true, .viewer = true}));
	r.add("DELETE", "/api/auth/tokens/:id", guarded(remove_api_token, viewer_guard()));

	Guard admin{{"admin"}};
	Guard admin_recent{{"admin"}, true};
	r.add("POST", "/api/auth/idle", guarded(set_idle, admin));
	r.add("GET", "/api/auth/users", guarded(list_users, admin));
	r.add("POST", "/api/auth/users", guarded(create_user, admin_recent));
	r.add("PUT", "/api/auth/users/:username", guarded(update_user, admin_recent));
	r.add("DELETE", "/api/auth/users/:username", guarded(delete_user, admin_recent));
	r.add("POST", "/api/auth/users/:username/password", guarded(change_user_password_route, admin_recent));
	r.add("DELETE", "/api/auth/users/:username/totp", guarded(reset_user_totp, admin_recent));
}

} // namespace nkos::auth
