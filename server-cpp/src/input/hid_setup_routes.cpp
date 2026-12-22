#include "input/hid_setup.hpp"

#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "system/serial_ports.hpp"

namespace nkos::input::hid_setup {

void add_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	// The transport, its state and the serial ports with their owners (for the choice of a port).
	router.add("GET", "/api/hid/backend", auth::guarded([](http::Request &, http::Response &res) {
		std::string status = status_json();
		status.pop_back();
		api::send(res, 0, "success", status + ",\"ports\":" + system::serial_ports::list_json() + "}");
	}, admin));
	router.add("POST", "/api/hid/backend", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		if (!params) return api::err(res, -1, "invalid arguments");
		Config next = current();
		if (auto v = params->string("backend", ok)) next.backend = *v;
		if (auto v = params->string("device", ok)) next.ch9329.device = *v;
		if (auto v = params->integer("baud", ok)) next.ch9329.baud = static_cast<int>(*v);
		auto address = params->integer("address", ok);
		if (auto v = params->integer("keyboardMaxUsage", ok)) next.ch9329.keyboard_max_usage = static_cast<int>(*v);
		if (auto v = params->integer("responseTimeoutMs", ok)) next.ch9329.response_timeout_ms = static_cast<int>(*v);
		bool force = params->boolean("force", ok).value_or(false);
		if (!ok || (address && (*address < 0 || *address > 255))) return api::err(res, -1, "invalid arguments");
		if (address) next.ch9329.address = static_cast<std::uint8_t>(*address);
		if (auto e = validate(next); !e.empty()) return api::err(res, -1, e);
		res.pending = true;
		// The change waits for the writers and for the releases on the old transport: not on the loop.
		loop::blocking([id = req.id, next, force, user = req.auth ? req.auth->username : std::string()] {
			std::string error = apply(next, force);
			if (error.empty()) log::info("HID backend set to {} by {}", next.backend, user);
			// With the ports, as the read gives them: who has which changed with the transport.
			std::string status = status_json();
			status.pop_back();
			status += ",\"ports\":" + system::serial_ports::list_json() + "}";
			loop::post([id, error, status] {
				http::Response out;
				// -4: a conflict or a refusal the administrator can act on (the text says what).
				if (!error.empty()) api::err(out, -4, error);
				else api::send(out, 0, "success", status);
				http::complete(id, std::move(out));
			});
		});
	}, admin));
}

} // namespace nkos::input::hid_setup
