#include "kvmswitch/kvmswitch.hpp"

#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "system/serial_ports.hpp"

#include <algorithm>
#include <format>

namespace nkos::kvmswitch {

namespace {

// Runs fn off the loop and answers with its error (or the status) when it returns.
template <typename F>
void respond_later(http::Request &req, http::Response &res, F fn)
{
	res.pending = true;
	loop::blocking([id = req.id, fn = std::move(fn)]() mutable {
		std::string extra;
		std::string error = fn(extra);
		std::string status = status_json();
		loop::post([id, error, status, extra] {
			http::Response out;
			// -4: a refusal the person can act on (the text says what).
			if (!error.empty()) api::err(out, -4, error);
			else if (!extra.empty()) {
				std::string body = status;
				body.pop_back();
				api::send(out, 0, "success", body + "," + extra + "}");
			} else api::send(out, 0, "success", status);
			http::complete(id, std::move(out));
		});
	});
}

} // namespace

void add_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	// The switch's state, for every signed-in account (the page shows the channels and switches). A viewer is told whose
	// screen it is, as the kvm-switch event tells every page, without the device's serial ports.
	router.add("GET", "/api/kvm-switch", auth::guarded([](http::Request &req, http::Response &res) {
		std::string status = status_json();
		if (req.auth && req.auth->role == "viewer") return api::send(res, 0, "success", status);
		status.pop_back();
		// The board's outputs a switch's button can be on, and why one cannot be used now.
		std::string outputs;
		if (hooks.press_output && hooks.output_refused)
			for (const char *output : {"power", "reset"})
				outputs += std::format(R"({}{{"output":"{}","refused":{}}})", outputs.empty() ? "" : ",", output, api::quote(hooks.output_refused(output)));
		api::send(res, 0, "success", status + ",\"ports\":" + system::serial_ports::list_json() + ",\"outputs\":[" + outputs + "]}");
	}, auth::viewer_guard()));
	router.add("POST", "/api/kvm-switch/select", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		if (!params) return api::err(res, -1, "invalid arguments");
		auto channel = params->integer("channel", ok);
		bool force = params->boolean("force", ok).value_or(false);
		if (!ok || !channel || *channel < 1 || *channel > max_channels) return api::err(res, -1, "invalid arguments");
		std::string user = req.auth ? req.auth->username : std::string();
		respond_later(req, res, [channel = static_cast<int>(*channel), force, user](std::string &extra) {
			Outcome outcome;
			std::string error = select(channel, force, &outcome);
			if (error.empty()) log::info("KVM switch set to channel {} by {}", channel, user);
			extra = std::string("\"result\":{\"switched\":") + (outcome.switched ? "true" : "false") + ",\"confirmed\":" +
			        (outcome.confirmed ? "true" : "false") + ",\"usbReady\":" + (outcome.usb_ready ? "true" : "false") + ",\"needsConfirmation\":" +
			        (outcome.needs_confirmation ? "true" : "false") + "}";
			return error;
		});
	}));
	// A person says which computer the screen shows, when the switch could not say it.
	router.add("POST", "/api/kvm-switch/confirm", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		if (!params) return api::err(res, -1, "invalid arguments");
		auto channel = params->integer("channel", ok);
		auto id = params->integer("id", ok);
		if (!ok || !channel || !id || *id < 0 || *channel < 1 || *channel > max_channels) return api::err(res, -1, "invalid arguments");
		std::string user = req.auth ? req.auth->username : std::string();
		respond_later(req, res, [channel = static_cast<int>(*channel), id = static_cast<std::uint64_t>(*id), user](std::string &) {
			std::string error = confirm(channel, id);
			if (error.empty()) log::info("KVM switch: channel {} confirmed as connected by {}", channel, user);
			return error;
		});
	}));
	router.add("POST", "/api/kvm-switch/settings", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		if (!params) return api::err(res, -1, "invalid arguments");
		Config next = current();
		if (auto v = params->boolean("enabled", ok)) next.enabled = *v;
		if (auto v = params->string("device", ok)) next.device.device = *v;
		if (auto v = params->integer("variant", ok)) next.device.variant = static_cast<int>(*v);
		if (auto v = params->integer("baud", ok)) next.device.baud = static_cast<int>(*v);
		if (auto v = params->integer("confirmTimeoutMs", ok)) next.device.confirm_timeout_ms = static_cast<int>(*v);
		if (auto v = params->string("kind", ok)) {
			auto kind = kind_named(*v);
			if (!kind) return api::err(res, -1, "unknown kind of KVM switch");
			next.kind = *kind;
		}
		if (auto v = params->string("address", ok)) next.network.address = *v;
		if (auto v = params->integer("addressPort", ok)) next.network.port = static_cast<int>(std::clamp(*v, 0LL, 65536LL));
		if (auto v = params->integer("keyHoldMs", ok)) next.keys.hold_ms = static_cast<int>(*v);
		if (auto v = params->integer("keyPauseMs", ok)) next.keys.pause_ms = static_cast<int>(*v);
		if (auto v = params->boolean("buttonNext", ok)) next.button.next = *v;
		if (auto v = params->string("buttonOutput", ok)) next.button.output = *v;
		if (auto v = params->integer("buttonPressMs", ok)) next.button.press_ms = static_cast<int>(*v);
		if (auto v = params->integer("buttonPauseMs", ok)) next.button.pause_ms = static_cast<int>(*v);
		if (auto v = params->boolean("trusted", ok)) next.trusted = *v;
		if (auto v = params->integer("settleMinMs", ok)) next.settle_min_ms = static_cast<int>(*v);
		if (auto v = params->integer("settleTimeoutMs", ok)) next.settle_timeout_ms = static_cast<int>(*v);
		if (auto v = params->integer("channels", ok)) next.device.channels = static_cast<int>(*v);
		for (int i = 0; i < max_channels; i++) {
			auto at = static_cast<std::size_t>(i);
			if (auto v = params->string("name" + std::to_string(i + 1), ok)) next.names[at] = *v;
			if (auto v = params->boolean("enabled" + std::to_string(i + 1), ok)) next.channel_enabled[at] = *v;
			if (auto v = params->string("color" + std::to_string(i + 1), ok)) next.colors[at] = *v;
			if (auto v = params->string("keys" + std::to_string(i + 1), ok)) next.keys.keys[at] = *v;
			if (auto v = params->string("button" + std::to_string(i + 1), ok)) next.button.outputs[at] = *v;
		}
		if (!ok) return api::err(res, -1, "invalid arguments");
		if (auto e = validate(next); !e.empty()) return api::err(res, -1, e);
		std::string user = req.auth ? req.auth->username : std::string();
		respond_later(req, res, [next, user](std::string &) {
			std::string error = apply(next);
			if (error.empty()) log::info("KVM switch setting changed by {}", user);
			return error;
		});
	}, admin));
}

} // namespace nkos::kvmswitch
