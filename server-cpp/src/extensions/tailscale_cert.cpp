#include "extensions/tailscale_cert.hpp"

#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/oserr.hpp"
#include "http/named_certificate.hpp"

#include <algorithm>
#include <cerrno>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace nkos::extensions::tailscale_cert {

namespace {

namespace tls = system::tls;

constexpr const char *busy_error = "the certificate is already being requested";

std::mutex mu;
std::condition_variable job_done;
bool job_active = false;     // under mu
unsigned removals = 0;       // under mu: a job started before a removal must not bring the certificate back
std::string last_error;      // under mu: why the last request failed

bool stored() { return stat_ok(env().file); }

bool covers(const tls::Certificate &leaf, const std::string &domain)
{
	return std::find(leaf.dns_names.begin(), leaf.dns_names.end(), domain) != leaf.dns_names.end();
}

// Let's Encrypt asks to renew with a third of the lifetime left. Until then tailscaled answers from its store, and
// may renew earlier in the background; from then on it renews before it answers, so that a failure is reported.
std::int64_t validity_to_ask(const tls::Certificate &leaf, std::int64_t now)
{
	const auto third = (leaf.not_after - leaf.not_before) / 3;
	return leaf.not_after - now < third ? third : 0;
}

std::string obtain(const std::string &domain, unsigned started)
{
	auto &e = env();
	const auto old = tls::load_certificate_pair(e.file, e.file);
	const bool same_name = old && covers(old->pair.leaf, domain);
	std::string pem;
	if (auto error = e.fetch(domain, same_name ? validity_to_ask(old->pair.leaf, e.now().sec) : 0, pem); !error.empty()) return error;
	const auto pair = tls::parse_certificate_pair(pem, pem);
	if (!pair) return pair.error();
	if (!covers(pair->pair.leaf, domain)) return "Tailscale returned a certificate for another name";
	if (pair->pair.leaf.not_after <= e.now().sec) return "Tailscale returned an expired certificate";

	std::lock_guard lock(mu);
	if (removals != started || (old && old->pair.leaf.der == pair->pair.leaf.der)) return "";
	if (auto error = write_private(e.file, pair->cert_out + pair->key_out); !error.empty())
		return "the certificate could not be saved: " + error;
	e.serve(&*pair);
	log::info("Tailscale certificate for {} in use until {}", domain, tls::format_date(pair->pair.leaf.not_after));
	return "";
}

// A removal during the name lookup cancels the request as well.
unsigned removal_count()
{
	std::lock_guard lock(mu);
	return removals;
}

std::string begin(unsigned started)
{
	std::lock_guard lock(mu);
	if (removals != started) return "the certificate was removed";
	if (job_active) return busy_error;
	job_active = true;
	return "";
}

// The end of a job begun with begin.
bool finish(const std::string &domain, unsigned started)
{
	auto error = obtain(domain, started);
	if (!error.empty()) log::error("Tailscale certificate for {}: {}", domain, error);
	std::lock_guard lock(mu);
	if (removals == started) last_error = error;
	job_active = false;
	job_done.notify_all();
	return error.empty();
}

// false when it should be tried again soon.
bool renew()
{
	const auto started = removal_count();
	if (!stored()) return true;
	const auto name = env().name();
	// Stopped or signed out, not connected yet, or a tailnet that gives no certificates any more: the page tells.
	if (name.domain.empty()) return false;
	return begin(started).empty() && finish(name.domain, started);
}

std::string status()
{
	const auto name = env().name();
	std::string out = "{\"state\":" + q(name.state) + ",\"domain\":" + q(name.domain);
	std::lock_guard lock(mu);
	const bool have = stored();
	std::string error = last_error;
	if (have) {
		if (auto pair = tls::load_certificate_pair(env().file, env().file)) out += ",\"certificate\":" + tls::describe(pair->pair, env().now());
		else if (error.empty()) error = pair.error();
	}
	out += ",\"stored\":" + json_bool(have) + ",\"running\":" + json_bool(job_active);
	if (!error.empty()) out += ",\"error\":" + q(error);
	return out + "}";
}

} // namespace

Env &env()
{
	static Env e = [] {
		Env v;
		v.serve = [](const tls::Parsed *pair) {
			loop::post([cert = pair ? pair->cert_out : "", key = pair ? pair->key_out : ""] {
				if (cert.empty()) return http::clear_named_certificate();
				if (auto error = http::set_named_certificate(cert, key); !error.empty()) log::error("Tailscale certificate: {}", error);
			});
		};
		return v;
	}();
	return e;
}

Reply get_status() { return ok(status()); }

Reply issue()
{
	const auto started = removal_count();
	const auto name = env().name();
	if (name.state != "running") return fail(-1, "Tailscale is not connected");
	if (name.domain.empty()) return fail(-1, "HTTPS certificates are turned off in the tailnet");
	if (auto error = begin(started); !error.empty()) return fail(-1, error);
	std::thread([domain = name.domain, started] { finish(domain, started); }).detach();
	return ok(status());
}

std::string forget()
{
	std::lock_guard lock(mu);
	if (int e = remove_file(env().file); e && e != ENOENT) return oserr::path_error("remove", env().file, e);
	removals++;
	last_error.clear();
	env().serve(nullptr);
	return "";
}

Reply remove()
{
	if (auto e = forget(); !e.empty()) return fail(-1, e);
	return ok(status());
}

void start()
{
	if (stored()) {
		auto pair = tls::load_certificate_pair(env().file, env().file);
		auto error = pair ? http::set_named_certificate(pair->cert_out, pair->key_out) : pair.error();
		if (!error.empty()) log::error("Tailscale certificate {}: {}", env().file, error);
	}
	std::thread([] {
		// The network, the clock and Tailscale come up first.
		std::this_thread::sleep_for(std::chrono::minutes(5));
		while (true) std::this_thread::sleep_for(renew() ? std::chrono::hours(12) : std::chrono::hours(1));
	}).detach();
}

namespace check {

bool renew() { return tailscale_cert::renew(); }

void wait_job()
{
	std::unique_lock lock(mu);
	job_done.wait(lock, [] { return !job_active; });
}

} // namespace check

} // namespace nkos::extensions::tailscale_cert
