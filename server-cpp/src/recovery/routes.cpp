#include "recovery/routes.hpp"

#include "api/multipart.hpp"
#include "auth/external.hpp"
#include "auth/session.hpp"
#include "common/base64.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "http/accept.hpp"
#include "network/util.hpp"
#include "osupdate/osupdate.hpp"
#include "osupdate/reply.hpp"
#include "recovery/internal.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

namespace nkos::recovery {

namespace {

using osupdate::reply;

// One KDF or decoded archive at a time on a memory-constrained device.
std::atomic<bool> busy{false};

// What of the request's headers the work needs, on its thread.
struct Form {
	std::string content_type, accept;
};

// The request: JSON, with the archive as base64 in it, or multipart/form-data with the JSON in the part "request"
// and the archive as its bytes in the file part "archive".
bool read_request(const Form &form, const std::string &body, Request &req)
{
	auto parts = api::multipart(form.content_type, body);
	if (!parts) return decode_request(body, req);
	auto fields = api::form_value(*parts, "request");
	if (!fields || !decode_request(*fields, req)) return false;
	if (const api::Part *file = api::form_file(*parts, "archive")) req.archive = std::string(file->data);
	return true;
}

// Once the password is confirmed.
void handle(const std::string &action, const Form &form, const Request &req, http::Response &out)
{
	std::string error;
	if (action == "reboot" && live().pending()) return reply(out, "", reboot());
	auto lock = osupdate::lock(error);
	if (!lock) return reply(out, "", error);
	Engine e = live();
	if (action == "export") {
		auto a = e.snapshot(error);
		if (!a) return reply(out, "", error);
		auto data = req.unencrypted ? seal_plain(*a, error) : seal(*a, req.archive_password, error);
		if (!data) return reply(out, "", error);
		if (http::prefers_over_json(form.accept, "application/octet-stream")) {
			// The file as it is, for a caller that would rather have it than JSON (the Accept header's quality
			// values say so: a caller that refuses it, or names no preference, gets JSON); an error above is
			// JSON either way.
			out.status = 200;
			out.content_type = "application/octet-stream";
			out.body = std::move(*data);
			return;
		}
		return reply(out, "{\"archive\":" + gojson::quote(base64::encode(*data)) + "}", "");
	}
	if (!available()) return reply(out, "", "update nanokvm-base before restoring or resetting settings");
	std::optional<Archive> archive;
	if (req.options.action == "restore") {
		archive = open(req.archive.value_or(""), req.archive_password, error);
		if (!archive) return reply(out, "", error);
	}
	Plan plan;
	Preview preview;
	if (!e.prepare(archive ? &*archive : nullptr, req.options, plan, preview, error)) return reply(out, "", error);
	if (action == "preview") return reply(out, to_json(preview), "");
	if (action == "apply") {
		if (req.token.empty() || req.token != preview.token) return reply(out, "", "settings or selection changed; preview again");
		Error err = e.stage(plan);
		if (err.empty()) err = reboot();
		return reply(out, "{\"status\":" + to_json(e.status()) + "}", err);
	}
	out.status = 404;
	out.body.clear();
}

// Once the system runs: starts and stops the services a restore or reset changed at boot, and deletes the settings from
// before it.
void settle()
{
	Engine e = live();
	process::Options options;
	options.timeout = std::chrono::minutes(1);
	options.capture = false;
	for (const auto &[service, on] : e.changed_services())
		if (auto r = process::run(network::unprotected("rc-service", {service, on ? "start" : "stop"}), options); !r.ok())
			log::warn("settings: could not {} {}", on ? "start" : "stop", service);
	if (e.pending()) return;
	if (auto err = remove_tree(e.root + e.store + ".old"); !err.empty()) log::warn("the settings from before the reset: {}", err);
}

} // namespace

void add_routes(http::Router &router)
{
	std::thread([] {
		std::this_thread::sleep_for(std::chrono::minutes(1));
		settle();
	}).detach();
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/system/recovery", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			// archiveFile: this server takes the archive as a file part of a form and gives it as bytes. A page
			// that does not see it sends and expects base64 in JSON, which stays.
			reply(out, "{\"available\":" + std::string(available() ? "true" : "false") + ",\"archiveFile\":true,\"status\":" + to_json(live().status()) + "}", "");
		});
	}, admin));
	router.add("POST", "/api/system/recovery/:action", auth::guarded([](http::Request &req, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		bool expected = false;
		if (!busy.compare_exchange_strong(expected, true)) return reply(res, "", "another recovery request is running");
		res.pending = true;
		auto finish = [id = req.id, headers = res.headers](http::Response &out) {
			out.headers.insert(out.headers.begin(), headers.begin(), headers.end());
			busy.store(false);
			http::complete(id, std::move(out));
		};
		std::thread([finish, action = req.param("action"), username = req.auth ? req.auth->username : "",
		             client = auth::login_key(auth::client_address(req)), form = Form{req.header("content-type"), req.header("accept")},
		             body = std::move(req.body)] {
			// http.MaxBytesReader: the base64 of the largest archive plus room for the rest of the request.
			constexpr std::size_t body_limit = max_archive * 4 / 3 + (64 << 10);
			auto request = std::make_shared<Request>();
			if (body.size() > body_limit || !read_request(form, body, *request)) {
				http::Response out;
				reply(out, "", "invalid or excessive recovery request");
				return finish(out);
			}
			loop::post([=] {
				auth::external::confirm_password(username, client, request->password, [=](std::optional<auth::Refusal> refused) {
					if (refused) {
						http::Response out;
						reply(out, "", refused->code == -3 ? "current administrator password is required" : refused->message);
						return finish(out);
					}
					std::thread([=] {
						http::Response out;
						handle(action, form, *request, out);
						finish(out);
					}).detach();
				});
			});
		}).detach();
	}, auth::Guard{.roles = {"admin"}, .no_api_token = true}));
}

} // namespace nkos::recovery
