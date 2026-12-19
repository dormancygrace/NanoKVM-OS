#include "system/tls.hpp"

#include "api/multipart.hpp"
#include "api/request.hpp"
#include "auth/session.hpp"
#include "common/arch.hpp"
#include "common/fs.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "http/server.hpp"
#include "network/internal.hpp"

#include <openssl/rand.h>
#include <openssl/ssl.h>

#include <array>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <format>
#include <future>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace nkos::system::tls {

namespace {

// A certificate chain and a key fit in a few KiB.
constexpr size_t max_certificate_upload = 256 * 1024;

std::string dir_of(const std::string &path)
{
	auto slash = path.rfind('/');
	if (slash == std::string::npos) return ".";
	return slash == 0 ? "/" : path.substr(0, slash);
}
std::string base_of(const std::string &path) { return path.substr(path.rfind('/') + 1); }

// atomicfile.SyncDir.
std::string sync_dir(const std::string &dir)
{
	int fd = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd < 0) return path_error("open", dir, errno);
	std::string err;
	if (::fsync(fd) != 0) err = path_error("sync", dir, errno);
	::close(fd);
	return err;
}

using fs::mkdir_all;

bool after(Instant t, std::int64_t unix) { return t.sec > unix || (t.sec == unix && t.nsec > 0); }

std::string ensure_generated(const std::string &crt, const std::string &key, Instant at)
{
	if (auto pair = load_certificate_pair(crt, key)) {
		// A pair made while the clock still stood in 1970 expired long ago: browsers refuse it with a date error.
		if (!after(at, pair->pair.leaf.not_after)) return "";
		log::warn("the generated HTTPS certificate expired on {}; generating a new one", format_date(pair->pair.leaf.not_after));
		// Without the old certificate, a power cut while the new pair is written leaves the state of an
		// interrupted first boot, repaired at the next start.
		if (::unlink(crt.c_str()) != 0) return path_error("remove", crt, errno);
		if (auto e = sync_dir(dir_of(crt)); !e.empty()) return e;
		return generate_certificate_files(crt, key, at);
	}
	// Only a complete pair counts as existing: generation publishes the key first, so a lone key is an
	// interrupted first boot and is regenerated.
	struct stat st{};
	bool crt_missing = ::stat(crt.c_str(), &st) != 0 && errno == ENOENT;
	bool key_missing = ::stat(key.c_str(), &st) != 0 && errno == ENOENT;
	if (!crt_missing && !key_missing) return "existing TLS certificate cannot be loaded";
	if (auto e = mkdir_all(dir_of(crt), 0755); !e.empty()) return e;
	return generate_certificate_files(crt, key, at);
}

// prepareCustomTLSFile: a complete, synced replacement beside the target.
std::string stage_file(const std::string &path, const std::string &data, mode_t mode, std::string &name)
{
	name = dir_of(path) + "/." + base_of(path) + ".pending-XXXXXX";
	int fd = ::mkstemp(name.data());
	if (fd < 0) {
		std::string e = path_error("open", name, errno);
		name.clear();
		return e;
	}
	std::string err;
	if (::fchmod(fd, mode) != 0) err = path_error("chmod", name, errno);
	for (size_t done = 0; err.empty() && done < data.size();) {
		ssize_t n = ::write(fd, data.data() + done, data.size() - done);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) err = path_error("write", name, errno);
		else done += static_cast<size_t>(n);
	}
	if (err.empty() && ::fsync(fd) != 0) err = path_error("sync", name, errno);
	if (::close(fd) != 0 && err.empty()) err = path_error("close", name, errno);
	if (!err.empty()) {
		::unlink(name.c_str());
		name.clear();
	}
	return err;
}

// storeCustomPair: both files staged and synced before either is replaced, so a full file system never leaves an
// old certificate with a new key. restore puts the previous files back when a later step fails.
std::string store_custom_pair(const Paths &paths, const std::string &cert_pem, const std::string &key_pem,
                              std::function<std::string()> &restore)
{
	if (auto e = mkdir_all(dir_of(paths.custom_key), 0700); !e.empty()) return e;
	struct File {
		std::string path, data;
		mode_t mode;
		std::string staged, previous;
		bool existed = false;
	};
	auto files = std::make_shared<std::vector<File>>(std::vector<File>{{paths.custom_key, key_pem, 0600}, {paths.custom_crt, cert_pem, 0644}});
	auto cleanup = [files] {
		for (auto &f : *files)
			if (!f.staged.empty()) ::unlink(f.staged.c_str());
	};
	for (auto &f : *files) {
		std::string error;
		if (auto old = read_file(f.path, error)) {
			f.previous = std::move(*old);
			f.existed = true;
		} else if (errno != ENOENT) {
			return "read previous TLS file " + f.path + ": " + error;
		}
	}
	auto restore_up_to = [files](size_t last) {
		std::string errs;
		for (size_t j = last + 1; j-- > 0;) {
			const File &old = (*files)[j];
			std::string e;
			if (old.existed) {
				if (!config::atomic_write(old.path, old.previous, old.mode)) e = errno_text(errno);
			} else if (::unlink(old.path.c_str()) != 0 && errno != ENOENT) {
				e = errno_text(errno);
			}
			if (!e.empty()) errs += (errs.empty() ? "" : "\n") + ("restore previous TLS file " + old.path + ": " + e);
		}
		return errs;
	};
	for (auto &f : *files) {
		if (auto e = stage_file(f.path, f.data, f.mode, f.staged); !e.empty()) {
			cleanup();
			return "stage TLS file " + f.path + ": " + e;
		}
	}
	for (size_t i = 0; i < files->size(); i++) {
		File &f = (*files)[i];
		std::string e;
		if (::rename(f.staged.c_str(), f.path.c_str()) != 0) e = path_error("rename", f.staged, errno);
		else {
			f.staged.clear();
			e = sync_dir(dir_of(f.path));
		}
		if (!e.empty()) {
			// A directory-sync failure may come after the rename: restore this file and every earlier one.
			cleanup();
			std::string r = restore_up_to(i);
			return "write TLS file " + f.path + ": " + e + (r.empty() ? "" : "\n" + r);
		}
	}
	cleanup();
	restore = [restore_up_to, n = files->size()] { return restore_up_to(n - 1); };
	return "";
}

std::string status_json(const config::TlsSettings &conf, Env &e)
{
	config::Cert cert = conf.cert.with_defaults();
	const bool enabled = conf.proto == "https";
	const bool custom = cert.crt != e.paths.default_crt || cert.key != e.paths.default_key;
	const char *source = !custom ? "generated" : cert.crt == e.paths.acme_crt && cert.key == e.paths.acme_key ? "acme" : "custom";
	std::string error, certificate, served, certificate_fp, served_fp;
	Instant at = now();
	if (auto pair = load_certificate_pair(cert.crt, cert.key)) {
		certificate = describe(pair->pair, at);
		certificate_fp = pair->pair.fingerprint;
	} else {
		error = pair.error();
	}
	bool pending = false;
	if (enabled) {
		Served s = e.store->current();
		if (s.pair) {
			served = describe(s.pair->pair, at);
			served_fp = s.pair->pair.fingerprint;
		}
		if (!s.fallback.empty() && error.empty()) error = s.fallback;
		// The configured pair is not the served one: a reload (or a restart) is due, or the generated pair stands
		// in for a broken custom one.
		pending = !certificate.empty() && (served.empty() || served_fp != certificate_fp);
	}
	std::string out = std::string("{\"enabled\":") + (enabled ? "true" : "false") + ",\"custom\":" + (custom ? "true" : "false") +
	                  ",\"source\":\"" + source + "\",\"certFile\":" + gojson::quote(cert.crt) +
	                  ",\"keyFile\":" + gojson::quote(cert.key);
	if (!certificate.empty()) out += ",\"certificate\":" + certificate;
	if (!served.empty()) out += ",\"served\":" + served;
	out += std::string(",\"pending\":") + (pending ? "true" : "false");
	if (!error.empty()) out += ",\"error\":" + gojson::quote(error);
	return out + "}";
}

Answer fail(int code, std::string msg) { return Answer{code, std::move(msg), {}}; }

// Runs fn on the worker (one thread, in order: the service's lock) and answers the request with its result.
void answer_later(http::Request &req, http::Response &res, std::function<Answer()> fn, std::function<void()> after_answer = {})
{
	res.pending = true;
	loop::work([id = req.id, headers = res.headers, fn = std::move(fn), after_answer = std::move(after_answer)] {
		Answer a = fn();
		http::Response out;
		out.headers = headers;
		out.json(200, answer_json(a));
		http::complete(id, std::move(out));
		if (after_answer && a.code == 0) after_answer();
	});
}

// The served pair goes to the listener on the loop thread; the worker waits for it.
bool serve_on_loop(const Parsed &pair)
{
	auto done = std::make_shared<std::promise<bool>>();
	auto result = done->get_future();
	loop::post([done, cert = pair.cert_out, key = pair.key_out] { done->set_value(http::serve_certificate(cert, key)); });
	return result.wait_for(std::chrono::seconds(10)) == std::future_status::ready && result.get();
}

// The pair of the store goes to the listener at once (it could not be started with the files).
bool serve_pending = false;

// OpenSSL loads the pair from the files as the listener will.
bool listener_loads(const std::string &crt, const std::string &key)
{
	std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> ctx(SSL_CTX_new(TLS_server_method()), SSL_CTX_free);
	return ctx && SSL_CTX_use_certificate_chain_file(ctx.get(), crt.c_str()) == 1 &&
	       SSL_CTX_use_PrivateKey_file(ctx.get(), key.c_str(), SSL_FILETYPE_PEM) == 1 &&
	       SSL_CTX_check_private_key(ctx.get()) == 1;
}

// Restart the application service in a separate session without inheriting listeners.
void restart_service()
{
	pid_t pid = ::fork();
	if (pid < 0) {
		log::error("failed to restart the service: {}", std::strerror(errno));
		return;
	}
	if (pid == 0) {
		::setsid();
		if (::fork() != 0) ::_exit(0);
		int null = ::open("/dev/null", O_RDWR);
		if (null >= 0) {
			::dup2(null, 0);
			::dup2(null, 1);
			::dup2(null, 2);
		}
		process::cloexec_inherited();
		constexpr const char *service = std::string_view(alpine_arch) == "aarch64" ? "nkos-server" : "nanokvm-app";
		::execl("/sbin/rc-service", "rc-service", service, "restart", static_cast<char *>(nullptr));
		::_exit(127);
	}
	int status = 0;
	::waitpid(pid, &status, 0);
}

void schedule_restart()
{
	loop::post([] { loop::after(std::chrono::seconds(1), [] { loop::blocking(restart_service); }); });
}

constexpr auto port_trial_duration = std::chrono::seconds(45);
struct WebPortTrial {
	config::Port ports;
	std::string challenge, proof, user, session;
	bool saving = false;
};
std::optional<WebPortTrial> web_port_trial;  // event loop only
constexpr auto protocol_trial_duration = std::chrono::seconds(120);
struct ProtocolTrial {
	bool enabled, ready = false, saving = false;
	std::string token, peer, user, session;
};
std::optional<ProtocolTrial> protocol_trial;  // event loop only

std::string port_nonce()
{
	std::array<unsigned char, 16> bytes{};
	if (RAND_bytes(bytes.data(), bytes.size()) != 1) return {};
	std::string out;
	constexpr char digits[] = "0123456789abcdef";
	for (auto byte : bytes) {
		out += digits[byte >> 4];
		out += digits[byte & 15];
	}
	return out;
}

void expire_web_port_trial(const std::string &challenge)
{
	if (!web_port_trial || web_port_trial->challenge != challenge || web_port_trial->saving) return;
	http::discard_web_port_probe();
	web_port_trial.reset();
}

bool https_port_free(int port)
{
	const auto listeners = process::run({"ss", "-H", "-lnt", "sport = :" + std::to_string(port)},
	                                    {.timeout = std::chrono::seconds(1)});
	return listeners.ok() && listeners.output.empty();
}

void save_web_ports(http::Request &req, http::Response &res, config::Port ports)
{
	if (web_port_trial) web_port_trial->saving = true;
	const bool https = config::get().proto == "https";
	http::defer(req, res, [ports, https](http::Response &out) {
		auto err = network::without_trial([&]() -> network::Error {
			if (!https && ports.https != config::get().port.https && !https_port_free(ports.https))
				return network::make_error("The HTTPS port is already in use or could not be checked.");
			std::string error;
			if (!config::update_web_ports(ports, https, error)) return network::make_error(error);
			return {};
		});
		if (err) {
			log::error("cannot save web ports: {}", err.text);
			loop::post([] {
				http::discard_web_port_probe();
				web_port_trial.reset();
			});
			out.json(200, answer_json(fail(-3, err.text)));
			return;
		}
		out.json(200, answer_json(Answer{0, "success", R"({"restart":true})"}));
		schedule_restart();
	});
}

void add_port_routes(http::Router &router, const auth::Guard &admin, const auth::Guard &admin_recent)
{
	router.add("GET", "/api/vm/web-ports", auth::guarded([](http::Request &, http::Response &res) {
		const auto &current = config::get();
		res.json(200, answer_json(Answer{0, "success",
		    std::format(R"({{"http":{},"https":{},"tls":{}}})", current.port.http, current.port.https,
		                current.proto == "https")}));
	}, admin));
	router.add("POST", "/api/vm/web-ports", auth::guarded([](http::Request &req, http::Response &res) {
		if (web_port_trial || protocol_trial) return res.json(200, answer_json(fail(-2, "A web port change is in progress.")));
		auto params = api::Params::bind(req);
		bool ok = true;
		auto http = params ? params->integer("http", ok) : std::nullopt;
		auto https = ok && params ? params->integer("https", ok) : std::nullopt;
		if (!ok || !http || !https || *http < 1 || *http > 65535 || *https < 1 || *https > 65535 || http == https)
			return res.json(200, answer_json(fail(-1, "Use different HTTP and HTTPS ports from 1 to 65535.")));
		const auto &current = config::get();
		const config::Port ports{static_cast<int>(*http), static_cast<int>(*https)};
		if (ports.http == current.port.http && ports.https == current.port.https)
			return res.json(200, answer_json(Answer{}));

		const bool tls = current.proto == "https";
		const int active_port = tls ? ports.https : ports.http;
		const bool must_probe = active_port != (tls ? current.port.https : current.port.http);
		auto challenge = port_nonce();
		auto proof = must_probe ? port_nonce() : std::string{};
		if (challenge.empty() || (must_probe && proof.empty()))
			return res.json(200, answer_json(fail(-3, "Could not start the port check.")));
		if (auto err = http::stage_web_port_probe(ports, challenge, proof, req.peer); !err.empty())
			return res.json(200, answer_json(fail(-4, err)));
		web_port_trial = WebPortTrial{ports, challenge, proof, req.auth->username, req.auth->session_key};
		if (!must_probe) return save_web_ports(req, res, ports);

		loop::after(port_trial_duration, [challenge] { expire_web_port_trial(challenge); });
		res.set_header("Cache-Control", "no-store");
		res.json(200, answer_json(Answer{0, "success", std::format(R"({{"port":{},"challenge":{}}})",
		                                                       active_port, gojson::quote(challenge))}));
	}, admin_recent));
	router.add("POST", "/api/vm/web-ports/confirm", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		auto proof = params ? params->string("proof", ok) : std::nullopt;
		const auto &trial = web_port_trial;
		if (!ok || !proof || !trial || trial->saving || trial->proof.empty() ||
		    trial->user != req.auth->username || trial->session != req.auth->session_key ||
		    proof->size() != trial->proof.size() || CRYPTO_memcmp(proof->data(), trial->proof.data(), proof->size()) != 0)
			return res.json(200, answer_json(fail(-5, "The web port check could not be confirmed.")));
		save_web_ports(req, res, trial->ports);
	}, admin));
}

// A top-level navigation works in either direction, including HTTPS to HTTP. The secret
// stays in the fragment until the user confirms on the new listener, and is never in URLs
// sent to the device. The current configuration is still on disk while this page is open.
constexpr std::string_view protocol_check_page = R"PAGE(<!doctype html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>NanoKVM OS</title>
<style>
:root{color-scheme:light dark} body{font:1rem system-ui;margin:4rem auto;padding:0 1rem;max-width:32rem}
button{font:inherit;padding:.55rem 1rem} h1{font-size:1.4rem}
</style>
<h1></h1>
<p role="status"></p>
<button type="button"></button>
<script>
const ru = new URLSearchParams(location.search).get('lang') === 'ru';
const token = location.hash.slice(1);
history.replaceState(null, '', location.pathname + location.search);
const heading = document.querySelector('h1');
const status = document.querySelector('p');
const button = document.querySelector('button');
const protocol = location.protocol.slice(0, -1).toUpperCase();
heading.textContent = ru ? 'Подтвердите переход на ' + protocol : 'Confirm switching to ' + protocol;
button.textContent = ru ? 'Применить' : 'Apply';
const expired = ru ? 'Проверка истекла. Вернитесь к прежнему адресу.' : 'The check expired. Return to the previous address.';
if (!/^[a-f0-9]{32}$/.test(token)) {
  status.textContent = expired;
  button.hidden = true;
}
async function waitForListener() {
  button.disabled = true;
  status.textContent = ru ? 'NanoKVM перезапускается…' : 'NanoKVM is restarting…';
  for (let i = 0; i < 40; i++) {
    await new Promise(resolve => setTimeout(resolve, 750));
    try {
      const ready = await fetch('/api/network/trial/probe', {
        cache: 'no-store', redirect: 'error', signal: AbortSignal.timeout(1000)
      });
      if (ready.ok && !ready.redirected && (await ready.json()).code === 0) {
        location.replace('/#/settings/system-security');
        return;
      }
    } catch {}
  }
  status.textContent = ru ? 'NanoKVM пока не отвечает по этому адресу.' : 'NanoKVM is not responding at this address yet.';
  button.textContent = ru ? 'Проверить ещё раз' : 'Try again';
  button.onclick = waitForListener;
  button.disabled = false;
}
button.onclick = async () => {
  button.disabled = true;
  let confirmed = false;
  try {
    const reply = await fetch('/api/vm/tls/check', {
      method: 'POST', credentials: 'omit',
      headers: {'Content-Type': 'text/plain'}, body: token
    });
    const value = await reply.json();
    if (reply.ok && value.code === 0) confirmed = true;
    else status.textContent = value.msg || expired;
  } catch {
    status.textContent = expired;
  }
  if (confirmed) await waitForListener();
};
</script>
)PAGE";

void discard_protocol_trial()
{
	http::discard_web_port_probe();
	protocol_trial.reset();
}

void begin_protocol_trial(http::Request &req, http::Response &res, bool enabled)
{
	const auto token = port_nonce();
	if (token.empty()) return res.json(200, answer_json(fail(-3, "Could not start the protocol check.")));
	const auto &current = config::get();
	const int port = enabled ? current.port.https : current.port.http;
	protocol_trial = ProtocolTrial{enabled, false, false, token, req.peer, req.auth->username, req.auth->session_key};

	res.pending = true;
	loop::work([id = req.id, headers = res.headers, enabled, token, port] {
		config::Cert files;
		std::shared_ptr<const Parsed> fallback;
		std::string error;
		if (enabled) {
			auto &e = env();
			auto conf = e.read_config();
			if (!conf) {
				error = "cannot read the configuration";
			} else {
				files = conf->cert.with_defaults();
				Store candidate;
				error = ensure_server_certificate(files.crt, files.key, e.paths, now());
				if (error.empty()) error = candidate.load(files.crt, files.key);
				if (error.empty() && !listener_loads(files.crt, files.key)) {
					error = ensure_generated(e.paths.default_crt, e.paths.default_key, now());
					if (error.empty()) {
						fallback = candidate.current().pair;
						files = {e.paths.default_crt, e.paths.default_key};
					}
				}
			}
		}
		loop::post([id, headers, enabled, token, port, files = std::move(files), fallback = std::move(fallback),
		            error = std::move(error)] {
			http::Response out;
			out.headers = headers;
			out.set_header("Cache-Control", "no-store");
			if (!protocol_trial || protocol_trial->token != token) {
				out.json(200, answer_json(fail(-2, "The protocol check expired.")));
			} else if (!error.empty() ||
			           !http::stage_web_protocol_probe(enabled, files, fallback ? fallback->cert_out : std::string{},
			                                          fallback ? fallback->key_out : std::string{})) {
				discard_protocol_trial();
				out.json(200, answer_json(fail(-4, error.empty() ? "Could not bind the new HTTPS listener." : error)));
			} else {
				protocol_trial->ready = true;
				loop::after(protocol_trial_duration, [token] {
					if (protocol_trial && protocol_trial->token == token && !protocol_trial->saving) discard_protocol_trial();
				});
				out.json(200, answer_json(Answer{0, "success", std::format(
				    R"({{"port":{},"token":{},"expiresIn":{}}})", port, gojson::quote(token), protocol_trial_duration.count())}));
			}
			http::complete(id, std::move(out));
		});
	});
}

void add_protocol_routes(http::Router &router, const auth::Guard &admin, const auth::Guard &admin_recent)
{
	router.add("POST", "/api/vm/tls", auth::guarded([](http::Request &req, http::Response &res) {
		if (web_port_trial || protocol_trial)
			return res.json(200, answer_json(fail(-2, "A web listener change is in progress.")));
		auto params = api::Params::bind(req);
		bool ok = true;
		std::optional<bool> enabled;
		for (const char *name : {"enabled", "Enabled", "ENABLED"}) {
			if (!params || enabled || !ok) break;
			enabled = params->boolean(name, ok);
		}
		if (!ok || !enabled) return res.json(200, answer_json(fail(-1, "Specify whether HTTPS should be enabled.")));
		if (*enabled == (config::get().proto == "https")) return res.json(200, answer_json(Answer{}));
		begin_protocol_trial(req, res, *enabled);
	}, admin_recent));

	router.add("POST", "/api/vm/tls/cancel", auth::guarded([](http::Request &req, http::Response &res) {
		if (protocol_trial && !protocol_trial->saving && protocol_trial->user == req.auth->username &&
		    protocol_trial->session == req.auth->session_key)
			discard_protocol_trial();
		res.json(200, answer_json(Answer{}));
	}, admin));

	auto available = [](const http::Request &req) {
		return req.protocol_probe && protocol_trial && protocol_trial->ready && !protocol_trial->saving &&
		       req.peer == protocol_trial->peer;
	};
	router.add("GET", "/web-protocol-check", [available](http::Request &req, http::Response &res) {
		if (!available(req)) return res.text(404, "Not found");
		res.set_header("Cache-Control", "no-store");
		res.set_header("Content-Security-Policy",
		               "default-src 'none'; connect-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; "
		               "frame-ancestors 'none'; base-uri 'none'; form-action 'none'");
		res.text(200, std::string(protocol_check_page));
		res.content_type = "text/html; charset=utf-8";
	});
	router.add("POST", "/api/vm/tls/check", [available](http::Request &req, http::Response &res) {
		if (!available(req) || !auth::check_websocket_origin(req) || req.body.size() != protocol_trial->token.size() ||
		    CRYPTO_memcmp(req.body.data(), protocol_trial->token.data(), req.body.size()) != 0)
			return res.json(403, answer_json(fail(-5, "The protocol check expired or could not be confirmed.")));
		protocol_trial->saving = true;
		answer_later(req, res, [enabled = protocol_trial->enabled] {
			auto error = network::without_trial([&]() -> network::Error {
				auto reason = set_tls(env(), enabled);
				return reason.empty() ? network::Error{} : network::make_error(reason);
			});
			if (error) {
				loop::post(discard_protocol_trial);
				return fail(-3, error.text);
			}
			return Answer{};
		}, schedule_restart);
	});
}

} // namespace

std::string answer_json(const Answer &a)
{
	return "{\"code\":" + std::to_string(a.code) + ",\"msg\":" + gojson::quote(a.msg) + ",\"data\":" +
	       (a.data.empty() ? "null" : a.data) + "}";
}

std::string Store::load(const std::string &crt, const std::string &key)
{
	auto pair = load_certificate_pair(crt, key);
	if (pair && serve && !serve(*pair)) {
		std::lock_guard lock(mutex_);
		served_.error = "the HTTPS listener cannot use the certificate";
		return served_.error;
	}
	std::lock_guard lock(mutex_);
	if (!pair) {
		served_.error = pair.error();
		return pair.error();
	}
	served_.pair = std::make_shared<const Parsed>(std::move(*pair));
	served_.crt = crt;
	served_.key = key;
	served_.error.clear();
	served_.fallback.clear();
	return "";
}

void Store::mark_fallback(std::string why)
{
	std::lock_guard lock(mutex_);
	served_.fallback = std::move(why);
}

Served Store::current() const
{
	std::lock_guard lock(mutex_);
	return served_;
}

Store &server_certificate()
{
	static Store store;
	return store;
}

std::string ensure_server_certificate(const std::string &crt, const std::string &key, const Paths &paths, Instant at)
{
	if (crt == paths.default_crt && key == paths.default_key) return ensure_generated(crt, key, at);
	if (!load_certificate_pair(crt, key)) return "custom TLS certificate is missing or invalid";
	return "";
}

std::string prepare_server_certificate(const std::string &crt, const std::string &key, Store &store, const Paths &paths, Instant at)
{
	if (crt == paths.default_crt && key == paths.default_key) {
		if (auto e = ensure_generated(crt, key, at); !e.empty()) return e;
		return store.load(crt, key);
	}
	std::string custom_error = store.load(crt, key);
	if (custom_error.empty()) return "";
	log::error("the configured HTTPS certificate {} cannot be used ({}); serving the generated certificate instead", crt, custom_error);
	if (auto e = ensure_generated(paths.default_crt, paths.default_key, at); !e.empty()) return e;
	if (auto e = store.load(paths.default_crt, paths.default_key); !e.empty()) return e;
	store.mark_fallback(crt + " cannot be used (" + custom_error + "); the generated certificate is served");
	return "";
}

Env &env()
{
	static Env e = [] {
		Env v;
		v.read_config = [] { return config::read_tls(); };
		v.update_config = [](const std::string &proto, const config::Cert &cert) {
			std::string error;
			if (!config::update_tls(proto, cert, error)) {
				log::error("failed to update the TLS configuration: {}", error);
				return false;
			}
			return true;
		};
		v.store = &server_certificate();
		v.clock = [] { return now(); };
		v.ensure_generated = [] {
			const Paths &p = env().paths;
			return ensure_server_certificate(p.default_crt, p.default_key, p, now());
		};
		return v;
	}();
	return e;
}

Answer get_status(Env &e)
{
	auto conf = e.read_config();
	if (!conf) return fail(-1, "cannot read the configuration");
	return Answer{0, "success", status_json(*conf, e)};
}

Answer upload(Env &e, std::string_view cert_pem, std::string_view key_pem)
{
	auto parsed = parse_certificate_pair(cert_pem, key_pem);
	if (!parsed) return fail(-1, parsed.error());
	const Certificate &leaf = parsed->pair.leaf;
	Instant t = e.clock();
	if (after(t, leaf.not_after)) return fail(-1, "the certificate expired on " + format_date(leaf.not_after));
	if (t.sec < leaf.not_before) return fail(-1, "the certificate is not valid before " + format_date(leaf.not_before));

	auto conf = e.read_config();
	if (!conf) return fail(-2, "cannot read the configuration");
	std::function<std::string()> restore;
	if (auto err = store_custom_pair(e.paths, parsed->cert_out, parsed->key_out, restore); !err.empty()) {
		log::error("failed to store the custom TLS certificate: {}", err);
		return fail(-2, "cannot store the certificate");
	}
	config::Cert next{e.paths.custom_crt, e.paths.custom_key};
	if (!e.update_config(conf->proto, next)) {
		// A directory-sync error can follow a committed configuration rename: restore the previous selection
		// before restoring the pair.
		std::string err = "update failed";
		if (!e.update_config(conf->proto, conf->cert)) err += "\nrestore previous TLS configuration failed";
		if (auto r = restore(); !r.empty()) err += "\n" + r;
		log::error("failed to point the configuration at the custom TLS certificate: {}", err);
		return fail(-2, "cannot update the configuration");
	}
	conf->cert = next;
	if (conf->proto == "https") {
		if (auto err = e.store->load(e.paths.custom_crt, e.paths.custom_key); !err.empty()) {
			log::error("failed to activate the custom TLS certificate: {}", err);
			return fail(-3, "the certificate is stored but could not be activated: " + err);
		}
	}
	log::info("custom TLS certificate installed: {}", leaf.subject_cn);
	return Answer{0, "success", status_json(*conf, e)};
}

Answer remove(Env &e)
{
	auto conf = e.read_config();
	if (!conf) return fail(-2, "cannot read the configuration");
	if (conf->proto == "https") {
		if (auto err = e.ensure_generated(); !err.empty()) {
			log::error("failed to prepare the generated TLS certificate: {}", err);
			return fail(-2, "cannot prepare the generated certificate");
		}
		if (auto err = e.store->load(e.paths.default_crt, e.paths.default_key); !err.empty()) {
			log::error("failed to activate the generated TLS certificate: {}", err);
			return fail(-2, "cannot activate the generated certificate");
		}
	}
	conf->cert = config::Cert{e.paths.default_crt, e.paths.default_key};
	if (!e.update_config(conf->proto, conf->cert)) {
		log::error("failed to point the configuration at the generated TLS certificate");
		return fail(-2, "cannot update the configuration");
	}
	for (const std::string &path : {e.paths.custom_key, e.paths.custom_crt})
		if (::unlink(path.c_str()) != 0 && errno != ENOENT) log::error("failed to remove {}: {}", path, path_error("remove", path, errno));
	log::info("custom TLS certificate removed; the generated one is in use");
	return Answer{0, "success", status_json(*conf, e)};
}

Answer reload(Env &e)
{
	auto conf = e.read_config();
	if (!conf) return fail(-2, "cannot read the configuration");
	if (conf->proto != "https") return fail(-1, "HTTPS is off");
	config::Cert cert = conf->cert.with_defaults();
	if (auto err = e.store->load(cert.crt, cert.key); !err.empty()) {
		log::error("failed to reload the TLS certificate: {}", err);
		return fail(-3, err);
	}
	return Answer{0, "success", status_json(*conf, e)};
}

std::string set_tls(Env &e, bool enabled)
{
	auto conf = e.read_config();
	if (!conf) return "cannot read the configuration";
	if (enabled) {
		conf->cert = conf->cert.with_defaults();
		if (auto err = ensure_server_certificate(conf->cert.crt, conf->cert.key, e.paths, now()); !err.empty()) return err;
		conf->proto = "https";
	} else {
		conf->proto = "http";
	}
	if (!e.update_config(conf->proto, conf->cert)) return "cannot update the configuration";
	return "";
}

std::optional<std::string> prepare(const config::Config &conf)
{
	if (conf.proto != "https") return std::nullopt;
	Env &e = env();
	const config::Cert cert = conf.cert.with_defaults();
	if (auto err = prepare_server_certificate(cert.crt, cert.key, *e.store, e.paths, now()); !err.empty()) return err;
	Served s = e.store->current();
	if (listener_loads(s.crt, s.key)) {
		http::use_certificate_files(s.crt, s.key);
		return std::nullopt;
	}
	// A pair the Go rules accept but OpenSSL does not read from its files (an unusual PEM label): the listener
	// starts with the generated pair and is handed the served pair from memory once it runs.
	if (auto err = ensure_generated(e.paths.default_crt, e.paths.default_key, now()); !err.empty()) return err;
	http::use_certificate_files(e.paths.default_crt, e.paths.default_key);
	serve_pending = !(s.crt == e.paths.default_crt && s.key == e.paths.default_key);
	return std::nullopt;
}

void start()
{
	Store &store = *env().store;
	if (serve_pending) {
		serve_pending = false;
		Served s = store.current();
		if (!s.pair || !http::serve_certificate(s.pair->cert_out, s.pair->key_out))
			log::error("the HTTPS listener cannot use the certificate {}; the generated certificate is served", s.crt);
	}
	store.serve = serve_on_loop;
}

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	const auth::Guard admin_recent{{"admin"}, true};
	add_port_routes(router, admin, admin_recent);

	add_protocol_routes(router, admin, admin_recent);

	router.add("GET", "/api/vm/tls", auth::guarded([](http::Request &req, http::Response &res) {
		answer_later(req, res, [] { return get_status(env()); });
	}, admin));

	router.add("POST", "/api/vm/tls/certificate", auth::guarded([](http::Request &req, http::Response &res) {
		// Form fields "cert" (PEM: the chain, leaf first, may include the key) and "key" (optional when "cert" has it).
		auto parts = req.body.size() <= max_certificate_upload ? api::multipart(req) : std::nullopt;
		const api::Part *cert = parts ? api::form_file(*parts, "cert") : nullptr;
		if (!cert) return res.json(200, answer_json(fail(-1, "upload the certificate file (PEM)")));
		const api::Part *key = api::form_file(*parts, "key");
		std::string cert_pem(cert->data), key_pem(key ? key->data : cert->data);
		answer_later(req, res, [cert_pem = std::move(cert_pem), key_pem = std::move(key_pem)] {
			return upload(env(), cert_pem, key_pem);
		});
	}, admin_recent));

	router.add("POST", "/api/vm/tls/certificate/delete", auth::guarded([](http::Request &req, http::Response &res) {
		answer_later(req, res, [] { return remove(env()); });
	}, admin_recent));

	router.add("POST", "/api/vm/tls/reload", auth::guarded([](http::Request &req, http::Response &res) {
		answer_later(req, res, [] { return reload(env()); });
	}, admin));
}

} // namespace nkos::system::tls
