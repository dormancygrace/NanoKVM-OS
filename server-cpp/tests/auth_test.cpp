// Authentication and authorization of the web API: session tokens, TOTP, password hashes, the account store, the
// login lockout, the request checks behind proxies and the origin protections without authentication. Ported from
// the Go server's middleware/jwt_test.go, client_address_test.go, session_cookie_test.go, origin_test.go, authn/totp_test.go, authn/store_test.go,
// service/auth/brute_force_test.go and credential_format_test.go. Known answers: RFC 6238 appendix B; the Argon2id and
// bcrypt hashes were made by golang.org/x/crypto (argon2.IDKey, bcrypt.GenerateFromPassword).

#include "check.hpp"

#include "auth/api_tokens.hpp"
#include "auth/brute_force.hpp"
#include "auth/jwt.hpp"
#include "auth/password.hpp"
#include "auth/session.hpp"
#include "auth/sign_ins.hpp"
#include "auth/store.hpp"
#include "auth/totp.hpp"
#include "common/log.hpp"
#include "config/config.hpp"

#include <openssl/evp.h>
#include <openssl/hmac.h>

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace nkos;

// brute_force reports a lockout to the notification service, which is not linked here.
namespace nkos::notify {
void login_locked_out(const std::string &, int, int) {}
}

namespace {

config::Config &conf() { return const_cast<config::Config &>(config::get()); }

std::string b64url(const std::string &s)
{
	std::string out(4 * ((s.size() + 2) / 3) + 1, '\0');
	out.resize(EVP_EncodeBlock(reinterpret_cast<unsigned char *>(out.data()), reinterpret_cast<const unsigned char *>(s.data()), static_cast<int>(s.size())));
	while (!out.empty() && out.back() == '=') out.pop_back();
	for (char &c : out) c = c == '+' ? '-' : c == '/' ? '_' : c;
	return out;
}

// A token signed with md and the configured secret.
std::string token(const std::string &header, const std::string &payload, const EVP_MD *md = EVP_sha256(),
                  const std::string &secret = conf().jwt.secret_key)
{
	std::string signing = b64url(header) + "." + b64url(payload);
	unsigned char mac[64];
	unsigned len = 0;
	HMAC(md, secret.data(), static_cast<int>(secret.size()), reinterpret_cast<const unsigned char *>(signing.data()), signing.size(), mac, &len);
	return signing + "." + b64url(std::string(reinterpret_cast<char *>(mac), len));
}

void jwt_tests()
{
	const std::string hs256 = R"({"alg":"HS256","typ":"JWT"})";
	auto claims = [](const std::string &user, const std::string &sub, int version, long exp, const std::string &extra = "") {
		return "{\"username\":\"" + user + "\",\"tokenVersion\":" + std::to_string(version) + ",\"sub\":\"" + sub +
		       "\",\"exp\":" + std::to_string(std::time(nullptr) + exp) + extra + "}";
	};
	auto jwt = auth::generate("admin", 7, 3);
	auto own = jwt ? auth::parse(*jwt) : std::nullopt;
	CHECK(own && own->username == "admin" && own->token_version == 7 && own->generation == 3);
	CHECK(auth::parse(token(hs256, claims("admin", "admin", 1, 3600))), "control: a well-formed token");
	struct Case {
		const char *name;
		std::string jwt;
	} rejected[] = {
	    {"HS384", token(R"({"alg":"HS384","typ":"JWT"})", claims("admin", "admin", 1, 3600), EVP_sha384())},
	    {"HS384 header, HS256 MAC", token(R"({"alg":"HS384","typ":"JWT"})", claims("admin", "admin", 1, 3600))},
	    {"alg none", b64url(R"({"alg":"none"})") + "." + b64url(claims("admin", "admin", 1, 3600)) + "."},
	    {"expired", token(hs256, claims("admin", "admin", 1, -60))},
	    {"no exp", token(hs256, R"({"username":"admin","tokenVersion":1,"sub":"admin"})")},
	    {"not yet valid", token(hs256, claims("admin", "admin", 1, 3600, ",\"nbf\":" + std::to_string(std::time(nullptr) + 600)))},
	    {"sub differs", token(hs256, claims("admin", "alice", 1, 3600))},
	    {"empty username", token(hs256, claims("", "", 1, 3600))},
	    {"token version 0", token(hs256, claims("admin", "admin", 0, 3600))},
	    {"other secret", token(hs256, claims("admin", "admin", 1, 3600), EVP_sha256(), "other-secret")},
	    {"payload swapped", [&] {
		     std::string t = token(hs256, claims("alice", "alice", 1, 3600));
		     auto a = t.find('.'), b = t.rfind('.');
		     return t.substr(0, a + 1) + b64url(claims("admin", "admin", 1, 3600)) + t.substr(b);
	     }()},
	    {"four parts", token(hs256, claims("admin", "admin", 1, 3600)) + ".x"},
	};
	for (auto &c : rejected) CHECK(!auth::parse(c.jwt), c.name);
}

void totp_tests()
{
	// RFC 6238 appendix B, SHA-1, the last six of the eight digits.
	const std::string secret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";
	struct {
		std::time_t t;
		const char *code;
	} rfc[] = {{59, "287082"}, {1111111109, "081804"}, {1111111111, "050471"}, {1234567890, "005924"}, {2000000000, "279037"}, {20000000000, "353130"}};
	for (auto &v : rfc) CHECK(auth::totp::match(secret, v.code, v.t, 0) == v.t / 30, v.code);
	// 1111111109 and 1111111111 are adjacent steps: one step of skew either way, not two; a used step never again.
	CHECK(auth::totp::match(secret, "081804", 1111111111, 0) == 1111111109 / 30);
	CHECK(auth::totp::match(secret, "050471", 1111111109, 0) == 1111111111 / 30);
	CHECK(auth::totp::match(secret, "081804", 1111111111 + 60, 0) == 0);
	CHECK(auth::totp::match(secret, "050471", 1111111109 - 60, 0) == 0);
	CHECK(auth::totp::match(secret, "050471", 1111111111, 1111111111 / 30) == 0);
	CHECK(auth::totp::match(secret, " 050 471", 1111111111, 0) == 1111111111 / 30);
	for (const char *bad : {"", "05047", "0504711", "abcdef"}) CHECK(auth::totp::match(secret, bad, 1111111111, 0) == 0, bad);
}

void password_tests()
{
	const std::string argon = "$argon2id$v=19$m=19456,t=2,p=1$MDEyMzQ1Njc4OWFiY2RlZg$rk2Mi3E4dgRMg0fHaYaptWVZRKqs//6b6k3/nntqGJk";
	const std::string bcrypt = "$2a$04$.v.Q4NP88dVUhJbZBnRcme5oboDXaw1i.kUQadi4pZtkTQoa73dYW";
	CHECK(auth::verify_password(argon, "correct horse") && !auth::verify_password(argon, "correct horsf"));
	CHECK(auth::verify_password(bcrypt, "correct horse") && !auth::verify_password(bcrypt, "correct horsf"));
	CHECK(auth::hash_is_current(argon) && !auth::hash_is_current(bcrypt));
	for (const char *bad : {"", "correct horse", "$argon2id$v=19$m=19456,t=2,p=1$$", "$argon2i$v=19$m=19456,t=2,p=1$MDEyMzQ1Njc4OWFiY2RlZg$rk2Mi3E4dgRMg0fHaYaptWVZRKqs//6b6k3/nntqGJk"})
		CHECK(!auth::verify_password(bad, "correct horse"), bad);
	auto fresh = auth::hash_password("new password");
	CHECK(fresh && auth::verify_password(*fresh, "new password") && !auth::verify_password(*fresh, "new passwore"));
	// Passwords travel as entered: any other encoding is refused, not guessed at.
	const char *raw = "U2FsdGVkX18zLUxaLNGy7jL96oMO4tq6wDYwVzUMO3XfTY2Zy/ipO4LDEqtBT+fx";
	for (const char *enc : {"", "plain"})
		CHECK(auth::decode_credential(raw, enc) == raw && auth::decode_credential("p%41ss", enc) == "p%41ss", enc);
	for (const char *enc : {"cryptojs", "aes", "base64", "PLAIN"}) CHECK(!auth::decode_credential(raw, enc), enc);
	// A new password needs the field: a request without it changes nothing, with it the text is the password as sent.
	std::string stored = *fresh;
	for (const char *enc : {"", "cryptojs", "plain"})
		if (auto next = auth::decode_new_password(raw, enc)) stored = *auth::hash_password(*next);
		else CHECK(auth::verify_password(stored, "new password"), enc);
	CHECK(auth::verify_password(stored, raw) && !auth::verify_password(stored, "new password"));
}

void store_tests(const std::string &dir)
{
	std::string e;
	{
		std::ofstream(dir + "/corrupt") << "not json";
		auth::Store s(dir + "/corrupt");
		auto u = s.authenticate("admin", "admin", e);
		CHECK(!u && !e.empty(), "a corrupt account file fails closed");
	}
	auth::Store s(dir + "/pwd");
	auto owner = s.authenticate("admin", "admin", e);
	CHECK(owner && owner->system_account, "default login: " + e);
	struct stat st{};
	CHECK(::stat((dir + "/pwd").c_str(), &st) == 0 && (st.st_mode & 0777) == 0600, "account file mode");

	CHECK(s.create("alice", "correct-horse", "user", e), e);
	e.clear();
	CHECK(!s.authenticate("alice", "wrong-password", e) && e.empty(), "a wrong password is a refusal, not an error");
	auto cpu = [&](const char *name) {
		std::clock_t begun = std::clock();
		s.authenticate(name, "wrong-password", e);
		return std::clock() - begun;
	};
	CHECK(cpu("nobody") > cpu("alice") / 4, "an unknown name is refused as slowly as a wrong password");
	e.clear();
	auto alice = s.get("alice", e);
	CHECK(alice && s.validate_token("alice", alice->token_version, e));
	CHECK(s.set_password("alice", "new-password", {}, {}, e), e);
	CHECK(!s.validate_token("alice", alice->token_version, e), "old token after a password change");
	CHECK(s.authenticate("alice", "new-password", e));
	bool changed = false;
	CHECK(s.update("admin", "alice", {.enabled = false}, changed, e));
	CHECK(!s.authenticate("alice", "new-password", e), "disabled account");
	CHECK(s.remove("admin", "alice", e) && !s.get("alice", e) && e == auth::errors::user_not_found);

	// The last admin and the device owner.
	CHECK(!s.update("admin", "admin", {.role = "user"}, changed, e) && e == auth::errors::self_modification);
	CHECK(!s.remove("admin", "admin", e) && e == auth::errors::self_delete);
	CHECK(s.create("second", "second-password", "admin", e), e);
	CHECK(!s.update("second", "admin", {.enabled = false}, changed, e) && e == auth::errors::system_account);
	CHECK(!s.update("second", "admin", {.role = "user"}, changed, e) && e == auth::errors::system_account);
	CHECK(!s.remove("second", "admin", e) && e == auth::errors::system_account);
	auto second = s.get("second", e);
	CHECK(!s.update("second", "admin", {.username = "owner"}, changed, e) && e == auth::errors::system_account_rename);
	CHECK(s.validate_token("admin", owner->token_version, e) && s.validate_token("second", second->token_version, e),
	      "a refused rename changes no session");

	// The owner's rename revokes its sessions and keeps it the owner.
	auto renamed = s.update("admin", "admin", {.username = "owner"}, changed, e);
	CHECK(renamed && changed && renamed->system_account && renamed->token_version != owner->token_version, e);
	CHECK(!s.validate_token("admin", owner->token_version, e) && !s.validate_token("owner", owner->token_version, e));
	CHECK(s.authenticate("owner", "admin", e));
	CHECK(!s.update("owner", "owner", {.role = "user"}, changed, e) && e == auth::errors::self_modification);
	CHECK(!s.update("second", "second", {.enabled = false}, changed, e) && e == auth::errors::self_modification);
	CHECK(s.remove("owner", "second", e), e);

	// Roles: a viewer account is stored like the others; an unknown role is refused.
	CHECK(s.create("watcher", "watcher-password", "viewer", e), e);
	CHECK(!s.create("intruder", "intruder-password", "operator", e) && e == "invalid role");
	auto watcher = s.get("watcher", e);
	auto promoted = s.update("owner", "watcher", {.role = "user"}, changed, e);
	CHECK(promoted && promoted->role == "user" && promoted->token_version != watcher->token_version,
	      "a role change revokes the sessions: " + e);
	CHECK(!s.update("owner", "watcher", {.role = "root"}, changed, e) && e == "invalid role");
	CHECK(s.remove("owner", "watcher", e), e);
}

// A route is closed to viewers unless its guard says so; role lists are exact.
void role_tests()
{
	const auth::Guard any{}, viewers = auth::viewer_guard(), admin{{"admin"}}, stream{{}, false, true};
	for (const char *role : {"admin", "user"}) CHECK(auth::role_passes(any, role) && auth::role_passes(viewers, role), role);
	CHECK(!auth::role_passes(any, "viewer") && !auth::role_passes(stream, "viewer"), "unmarked routes refuse viewers");
	CHECK(auth::role_passes(viewers, "viewer"), "marked routes admit viewers");
	CHECK(auth::role_passes(admin, "admin") && !auth::role_passes(admin, "user") && !auth::role_passes(admin, "viewer"));
	CHECK(!auth::role_passes(auth::Guard{{"admin"}, false, false, true}, "viewer"), "a role list wins over viewer");
}

void lockout_tests()
{
	// Defaults: 5 failures, 300 s lockout.
	auto locked = [](const std::string &key) { auto r = auth::check_login_attempt(key); return r && r->code == -5; };
	auto fail = [](const std::string &key, const std::string &user, int n) {
		for (int i = 0; i < n; i++) auth::record_login_failure(key, user);
	};
	const std::string ip = "192.0.2.10";
	const auto before = std::chrono::steady_clock::now();
	for (int i = 0; i < 5; i++) {
		CHECK(!locked(ip), "before the threshold");
		auth::record_login_failure(ip, "");
	}
	const auto after = std::chrono::steady_clock::now();
	const auto refusal = auth::check_login_attempt(ip);
	CHECK(refusal && refusal->code == -5, "the threshold locks the client");
	constexpr auto duration = std::chrono::seconds(300);
	CHECK(refusal && refusal->until && *refusal->until >= before + duration && *refusal->until <= after + duration,
	      "the lockout deadline");
	// A login clears only failures that were all its own account's.
	fail("192.0.2.20", "admin", 2), auth::clear_login_attempt("192.0.2.20", "viewer"), fail("192.0.2.20", "admin", 3);
	CHECK(locked("192.0.2.20"), "another account's login cleared the failures at admin");
	fail("192.0.2.21", "admin", 2), auth::clear_login_attempt("192.0.2.21", "admin"), fail("192.0.2.21", "admin", 4);
	CHECK(!locked("192.0.2.21"), "admin's own login did not clear its failures");
	fail("192.0.2.22", "viewer", 1), fail("192.0.2.22", "", 1), auth::clear_login_attempt("192.0.2.22", "viewer");
	fail("192.0.2.22", "viewer", 3);
	CHECK(locked("192.0.2.22"), "mixed failures were cleared");
	// An IPv6 client is its /64.
	CHECK(auth::login_key("2001:db8:1:2::5") == "2001:db8:1:2::/64" && auth::login_key("2001:db8:1:2:ffff::1") == "2001:db8:1:2::/64");
	CHECK(auth::login_key("192.0.2.1") == "192.0.2.1" && auth::login_key("::ffff:192.0.2.1") == "::ffff:192.0.2.1");
	// Wrong app codes count for the account, from wherever they come.
	for (int i = 0; i < 9; i++) auth::record_wrong_app_code("admin");
	CHECK(!auth::too_many_wrong_app_codes("admin"));
	auth::record_wrong_app_code("admin");
	CHECK(auth::too_many_wrong_app_codes("admin") && !auth::too_many_wrong_app_codes("ann"));
	// Where a second factor was given stays known, for the last 16 clients.
	for (int i = 0; i < 17; i++) auth::note_second_factor("admin", std::to_string(i));
	CHECK(!auth::gave_second_factor("admin", "0") && auth::gave_second_factor("admin", "1") && !auth::gave_second_factor("ann", "1"));
	CHECK(auth::totp::app_code(" 123 456") && !auth::totp::app_code("abcd-efgh-2345"));
	// A table full of active lockouts refuses new clients and keeps every lockout (unlocked records are evicted).
	for (int i = 0; i < 3000; i++) fail("locked-" + std::to_string(i), "", 5);
	auto refused = auth::check_login_attempt("192.0.2.200");
	CHECK(refused && refused->code == -5 && !refused->until, "a new client at saturation");
	CHECK(auth::record_login_failure("192.0.2.201", ""), "a new failure at saturation");
	CHECK(locked(ip) && locked("192.0.2.20") && locked("locked-0"), "lockouts kept at saturation");
}

http::Request request(std::string peer, std::vector<std::pair<std::string, std::string>> headers, bool tls = false)
{
	http::Request r;
	r.peer = std::move(peer);
	r.header_copy = std::move(headers);
	r.tls = tls;
	return r;
}

void request_tests()
{
	auto &sec = conf().security;
	sec.trusted_proxies = {"127.0.0.1/32", "::1/128", "10.0.0.5"};
	struct {
		const char *name, *peer;
		std::vector<std::string> forwarded;
		const char *want;
	} addresses[] = {
	    {"direct peer, forwarded ignored", "192.0.2.7", {"198.51.100.1"}, "192.0.2.7"},
	    {"proxy, its client", "127.0.0.1", {"100.64.0.9"}, "100.64.0.9"},
	    {"client-supplied entries to the left are skipped", "127.0.0.1", {"6.6.6.6, 100.64.0.9"}, "100.64.0.9"},
	    {"chained trusted proxies", "127.0.0.1", {"100.64.0.9", "10.0.0.5"}, "100.64.0.9"},
	    {"IPv6 client", "::1", {"2001:db8::7"}, "2001:db8::7"},
	    {"mapped IPv4", "127.0.0.1", {"::ffff:100.64.0.9"}, "100.64.0.9"},
	    {"malformed entry: the proxy", "127.0.0.1", {"100.64.0.9, nonsense"}, "127.0.0.1"},
	    {"no header: the proxy", "127.0.0.1", {}, "127.0.0.1"},
	};
	for (auto &c : addresses) {
		std::vector<std::pair<std::string, std::string>> h;
		for (auto &f : c.forwarded) h.emplace_back("X-Forwarded-For", f);
		CHECK(auth::client_address(request(c.peer, h)) == c.want, c.name);
	}

	conf().proto = "http";
	sec.trusted_proxies.clear();
	sec.allowed_origins.clear();
	struct {
		const char *origin, *host;
		bool want;
	} origins[] = {{"", "kvm.local", true}, {"http://kvm.local", "kvm.local", true}, {"http://KVM.local", "kvm.local", true},
	               {"http://kvm.local:8080", "kvm.local:8080", true}, {"http://kvm.local:8081", "kvm.local:8080", false},
	               {"https://kvm.local:80", "kvm.local:80", false}, {"http://evil.example", "kvm.local", false}};
	for (auto &c : origins) {
		std::vector<std::pair<std::string, std::string>> h{{"Host", c.host}};
		if (*c.origin) h.emplace_back("Origin", c.origin);
		CHECK(auth::check_websocket_origin(request("192.0.2.1", h)) == c.want, std::string(c.origin) + " on " + c.host);
	}
	sec.trusted_proxies = {"10.0.0.0/8"};
	std::vector<std::pair<std::string, std::string>> proxied{{"Host", "upstream:8080"}, {"Origin", "https://kvm.example"},
	                                                         {"X-Forwarded-Host", "kvm.example"}, {"X-Forwarded-Proto", "https"}};
	CHECK(auth::check_websocket_origin(request("10.1.2.3", proxied)), "trusted proxy");
	CHECK(!auth::check_websocket_origin(request("192.0.2.10", proxied)), "untrusted peer spoofing forwarded headers");
	sec.trusted_proxies = {"::1/128"};
	proxied = {{"Host", "upstream:8080"}, {"Origin", "https://[2001:db8::1]:8443"}, {"X-Forwarded-Host", "[2001:db8::1]:8443"}, {"X-Forwarded-Proto", "https"}};
	CHECK(auth::check_websocket_origin(request("::1", proxied)), "trusted IPv6 proxy, non-default port");
	proxied[2].second = "[2001:db8::1]:8443, attacker.example", proxied[3].second = "https, http";
	CHECK(!auth::check_websocket_origin(request("::1", proxied)), "several forwarded values");
	sec.trusted_proxies.clear();
	sec.allowed_origins = {"https://kvm.example:8443"};
	auto from = [](const char *origin) { return auth::check_websocket_origin(request("192.0.2.1", {{"Host", "upstream:8080"}, {"Origin", origin}})); };
	CHECK(from("https://kvm.example:8443") && !from("https://kvm.example") && !from("https://evil.example"), "allowed origins");
	sec.allowed_origins.clear();

	// The session cookie of a request: HTTPS keeps the original name; only a trusted proxy may say which scheme.
	sec.trusted_proxies = {"127.0.0.1/32"};
	const std::string http_name = auth::http_cookie_name, https_name = auth::cookie_name;
	struct {
		const char *name, *proto, *peer, *forwarded;
		bool tls;
		const std::string &want;
	} cookies[] = {
	    {"HTTP", "http", "192.0.2.1", "", false, http_name},
	    {"configured HTTPS", "https", "192.0.2.1", "", false, https_name},
	    {"actual TLS", "http", "192.0.2.1", "", true, https_name},
	    {"trusted TLS termination", "http", "127.0.0.1", "https", false, https_name},
	    {"untrusted peer cannot select HTTPS", "http", "192.0.2.1", "https", false, http_name},
	    {"trusted HTTP forwarding overrides configured HTTPS", "https", "127.0.0.1", "http", false, http_name},
	};
	for (auto &c : cookies) {
		conf().proto = c.proto;
		std::vector<std::pair<std::string, std::string>> h;
		if (*c.forwarded) h.emplace_back("X-Forwarded-Proto", c.forwarded);
		CHECK(auth::session_cookie_name(request(c.peer, h, c.tls)) == c.want, c.name);
	}
}

// Without authentication (middleware/origin_test.go): other sites may not write, or read the API, and plain HTTP
// answers only the device's own names.
void origin_tests()
{
	auto &sec = conf().security;
	conf().proto = "http";
	sec.trusted_proxies = {"10.0.0.9"};
	sec.allowed_origins = {"http://dashboard.local", "http://dashboard.example:3001"};
	http::Router router;
	auth::add_unauthenticated_protections(router);
	for (const char *m : {"GET", "POST"}) router.add(m, "/api/x", [](http::Request &, http::Response &res) { res.status = 200; });
	router.add("GET", "/", [](http::Request &, http::Response &res) { res.status = 200; });
	auto serve = [&](const char *method, const char *path, std::vector<std::pair<std::string, std::string>> headers,
	                 const char *peer = "192.168.1.5", bool tls = false) {
		http::Request req = request(peer, std::move(headers), tls);
		req.method = method, req.path = path;
		http::Response res;
		router.dispatch(req, res);
		return res;
	};
	struct {
		const char *method, *origin, *site;
		int want;
	} writes[] = {
	    {"POST", "http://192.0.2.21", "same-origin", 200}, {"POST", "", "", 200},  // curl, automation
	    {"POST", "http://dashboard.local", "cross-site", 200}, {"POST", "http://evil.example", "cross-site", 403},
	    {"POST", "null", "cross-site", 403}, {"POST", "", "cross-site", 403},
	    // Some GET routes act: an image tag on another site must not call them.
	    {"GET", "http://evil.example", "cross-site", 403}, {"GET", "", "cross-site", 403},
	    {"GET", "http://dashboard.local", "cross-site", 200}, {"GET", "", "same-origin", 200},
	};
	for (auto &c : writes) {
		std::vector<std::pair<std::string, std::string>> h{{"Host", "192.0.2.21"}};
		if (*c.origin) h.emplace_back("Origin", c.origin);
		if (*c.site) h.emplace_back("Sec-Fetch-Site", c.site);
		CHECK(serve(c.method, "/api/x", h).status == c.want, std::string(c.method) + " from " + c.origin + " (" + c.site + ")");
	}
	CHECK(serve("GET", "/", {{"Host", "192.0.2.21"}, {"Sec-Fetch-Site", "cross-site"}}).status == 200, "cross-site navigation");
	auto allow_origin = [](const http::Response &res) {
		for (auto &[k, v] : res.headers)
			if (strcasecmp(k.c_str(), "Access-Control-Allow-Origin") == 0) return v;
		return std::string();
	};
	for (const char *origin : {"http://dashboard.local", "http://evil.example"})
		CHECK(allow_origin(serve("GET", "/api/x", {{"Host", "192.0.2.21"}, {"Origin", origin}})) ==
		          (std::string(origin) == "http://evil.example" ? "" : origin), std::string("CORS read from ") + origin);

	char name[256] = {};
	::gethostname(name, sizeof name - 1);
	std::string own = name, upper = own;
	for (char &ch : upper) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
	struct {
		std::string host;
		const char *peer;
		int want;
	} hosts[] = {
	    {"192.0.2.21", "192.168.1.5", 200}, {"192.0.2.21:8080", "192.168.1.5", 200}, {"[fe80::1]", "192.168.1.5", 200},
	    {"localhost:80", "127.0.0.1", 200}, {own, "192.168.1.5", 200}, {upper + ".local.", "192.168.1.5", 200},
	    {"dashboard.example", "192.168.1.5", 200}, {"evil.example", "192.168.1.5", 421},
	    {own + ".evil.example", "192.168.1.5", 421}, {"192.0.2.21.nip.io", "192.168.1.5", 421},
	    {"kvm.example", "10.0.0.9", 200},  // trusted proxy
	};
	for (auto &c : hosts) CHECK(serve("POST", "/api/x", {{"Host", c.host}}, c.peer).status == c.want, "Host " + c.host);
	CHECK(serve("POST", "/api/x", {{"Host", "kvm.example.com"}}, "192.168.1.5", true).status == 200, "HTTPS with a custom name");
	sec.trusted_proxies.clear(), sec.allowed_origins.clear();
}


void sign_in_tests(const std::string &dir)
{
	const std::string path = dir + "/sign-ins.json";
	const std::int64_t now = 1'800'000'000;
	auto agent = [] { return std::string("Firefox/1\n\xff"); };
	auth::Token first{"admin", 7, "a1", now - 10, now + 1000}, second{"admin", 7, "b2", now - 5, now + 2000},
	    other{"ann", 3, "c3", now - 5, now + 2000};
	{
		auth::SignIns s(path);
		CHECK(s.used(first, "192.0.2.1", agent, now) && s.used(second, "192.0.2.2", agent, now + 1), "new sign-ins");
		CHECK(s.used(other, "192.0.2.3", agent, now + 2) && !s.used(other, "192.0.2.3", agent, now + 3), "a used one is not new");
		CHECK(s.used(first, "192.0.2.9", agent, now + 4), "another address");
		CHECK(!s.used(auth::Token{"admin", 7, "", now, now + 1000}, "192.0.2.1", agent, now), "a token without an id");
		auto all = s.list();
		CHECK(all.size() == 3 && all[0].id == "a1" && all[0].address == "192.0.2.9" && all[0].seen == now + 4, "latest used first");
		CHECK(all[0].user_agent == "Firefox/1??", "the client's header as text");
		CHECK(!s.ended(second) && s.end({"b2", "unknown"}, now + 5) && s.ended(second) && !s.ended(first), "ending one");
		CHECK(!s.get("b2") && s.get("c3"), "an ended one is not listed");
		struct stat st{};
		CHECK(::stat(path.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600, "file mode");
	}
	{
		auth::SignIns s(path);
		CHECK(s.ended(second) && s.list().size() == 2, "an ended sign-in stays ended after a restart");
		CHECK(s.forget_user("ann") && !s.forget_user("ann") && s.list().size() == 1, "revoked account");
		CHECK(s.save(now + 1500) && s.list().empty() && s.ended(second), "expired ones leave the list");
		CHECK(s.save(now + 2500) && !s.ended(second), "an ended token is forgotten once it has expired");
		for (size_t i = 0; i < auth::max_sign_ins + 5; ++i)
			s.used(auth::Token{"admin", 7, "n" + std::to_string(i), now, now + 9000}, "192.0.2.1", agent, now + 3000 + static_cast<long>(i));
		CHECK(s.list().size() == auth::max_sign_ins && !s.get("n4") && s.get("n5"), "the longest unused leave a full list");
	}
	// All others: the list holds 128 of 200 sign-ins, and one from before the list has not been used since.
	std::filesystem::remove(path);
	auto numbered = [now](int i, std::uint64_t generation = 0) {
		return auth::Token{"admin", 7, "m" + std::to_string(i), now, now + 9000, generation};
	};
	const auth::Token kept = numbered(0), before{"admin", 7, "old", now - 900, now + 9000}, no_id{"admin", 7, "", now, now + 9000};
	{
		auth::SignIns s(path);
		CHECK(s.generation("admin", 7) == 0 && !s.ended(before) && !s.ended(no_id), "nothing ended yet");
		for (int i = 0; i < 200; ++i) s.used(numbered(i), "192.0.2.1", agent, now + i);
		s.used(other, "192.0.2.3", agent, now + 300);
		CHECK(!s.get("m0") && s.list().size() == auth::max_sign_ins, "the list is full, the oldest have left it");
		s.used(kept, "192.0.2.1", agent, now + 400);
		CHECK(s.end_others(kept, now + 401) && s.generation("admin", 7) == 1, "ending all others");
	}
	{
		auth::SignIns s(path);
		int valid = 0;
		for (int i = 0; i < 200; ++i) valid += !s.ended(numbered(i));
		CHECK(valid == 1 && !s.ended(kept), "after a restart only the kept one is valid, listed or not");
		CHECK(s.ended(before) && s.ended(no_id), "one from before the list, and one without an id");
		CHECK(!s.ended(other) && s.list().size() == 2, "another account is not touched");
		auth::Token fresh = numbered(500, s.generation("admin", 7));
		CHECK(!s.ended(fresh) && !s.ended(auth::Token{"admin", 8, "v8", now, now + 9000}), "new sign-ins are valid");
		CHECK(s.end_others(fresh, now + 500) && s.ended(kept) && !s.ended(fresh), "again, from a newer one");
		CHECK(s.ended(numbered(501, 1)) && !s.ended(numbered(502, s.generation("admin", 7))), "the generation goes on");
		CHECK(s.forget_user("admin") && s.generation("admin", 7) == 0, "the account's own revocation takes over");
	}
	{
		auth::SignIns s(path);
		int writes = 0;
		for (int i = 0; i < 7200; i += 5)
			if (s.used(kept, i % 2 ? "192.0.2.1" : "2001:db8::1", agent, now + i)) writes++, s.save_later(now + i);
		CHECK(writes == 2 && auth::SignIns(path).get("m0"), "two addresses in turn are written hourly");
	}
	std::ofstream(path) << "{broken";
	CHECK(auth::SignIns(path).list().empty(), "a damaged file");
}

void api_token_tests(const std::string &dir)
{
	const std::string path = dir + "/api-tokens.json";
	const std::int64_t now = 1'800'000'000;
	std::string error, text, id;
	{
		auth::ApiTokens t(path);
		text = t.create("admin", "panel", "viewer", 30, now, error).value_or("");
		CHECK(text.size() == 47 && text.starts_with("nkt_"), "a token");
		CHECK(!t.create("admin", "panel", "viewer", 0, now, error), "the same name twice");
		CHECK(t.create("ann", "panel", "user", 0, now, error).has_value(), "the same name of another account");
		CHECK(!t.create("admin", "", "viewer", 0, now, error) && !t.create("admin", "a\nb", "viewer", 0, now, error) &&
		      !t.create("admin", "x", "root", 0, now, error) && !t.create("admin", "x", "user", 4000, now, error), "refused");
		auto found = t.find(text, now);
		CHECK(found && found->name == "panel" && found->role == "viewer" && found->expires == now + 30 * 86400, "found by its text");
		id = found ? found->id : "";
		std::string other = text;
		other.back() = other.back() == 'A' ? 'B' : 'A';
		CHECK(!t.find(other, now) && !t.find(text.substr(0, 46), now) && !t.find("", now) && !t.find(found->hash, now), "another text");
		CHECK(!t.find(text, now + 30 * 86400) && !t.get(id, now + 30 * 86400), "past its last day");
		CHECK(t.used(id, "192.0.2.1", now + 5) && !t.used(id, "192.0.2.1", now + 10) && t.used(id, "192.0.2.1", now + 3700), "the use is written hourly");
		CHECK(!t.used(id, "192.0.2.2", now + 3705) && t.get(id, now)->address == "192.0.2.2", "another address waits for it");
		struct stat st{};
		CHECK(::stat(path.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600, "file mode");
		std::ifstream in(path);
		std::string file((std::istreambuf_iterator<char>(in)), {});
		CHECK(file.find(text) == std::string::npos && file.find(text.substr(4)) == std::string::npos, "the file has no token");
	}
	{
		auth::ApiTokens t(path);
		CHECK(t.find(text, now).has_value() && t.list().size() == 2, "after a restart");
		CHECK(t.rename_user("admin", "root") && t.find(text, now)->username == "root", "a renamed account");
		CHECK(t.remove_user("ann") && t.list().size() == 1, "a deleted account");
		CHECK(!t.remove("nope", error) && t.remove(id, error) && !t.find(text, now), "deleted");
	}
	CHECK(auth::ApiTokens(path).list().empty(), "and after a restart");
	CHECK(auth::lower_role("admin", "user") == "user" && auth::lower_role("viewer", "admin") == "viewer" && auth::lower_role("admin", "admin") == "admin" &&
	      auth::lower_role("admin", "x") == "viewer", "the lower role");
}

} // namespace

int main()
{
	std::string dir = std::filesystem::temp_directory_path() / "nkos-auth-XXXXXX";
	if (!::mkdtemp(dir.data())) return 2;
	log::set_level("error");
	jwt_tests();
	totp_tests();
	password_tests();
	store_tests(dir);
	role_tests();
	lockout_tests();
	request_tests();
	sign_in_tests(dir);
	api_token_tests(dir);
	origin_tests();
	std::filesystem::remove_all(dir);
	return finish("auth");
}
