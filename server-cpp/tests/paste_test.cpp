// POST /api/hid/paste on an emulated CH9329: the key reports of a text with characters typed by their code, and Num
// Lock back as it was however the paste ends: done, input control gone to another session, the page closed.
#include "ch9329_emulator.hpp"
#include "check.hpp"
#include "auth/session.hpp"
#include "common/loop.hpp"
#include "http/router.hpp"
#include "input/hid.hpp"
#include "input/hid_setup.hpp"
#include "input/keyboard_routes.hpp"
#include "input/ws.hpp"

#include <libwebsockets.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <future>

using namespace nkos;
using namespace nkos::input;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

std::atomic<bool> owner{true}, page_open{true};
std::promise<std::string> *answer = nullptr;

} // namespace

// What a paste asks the rest of the server.
namespace nkos::storage {
std::mutex &gadget_mutex()
{
	static std::mutex m;
	return m;
}
} // namespace nkos::storage
namespace nkos::auth {
http::CheckedHandler guarded(http::Handler handler, Guard) { return {std::move(handler), nullptr}; }
} // namespace nkos::auth
namespace nkos::input::ws {
bool allows_input_lease(const std::string &, bool) { return owner; }
} // namespace nkos::input::ws
namespace nkos::http {
bool request_open(std::uint64_t) { return page_open; }
void complete(std::uint64_t, Response response) { answer->set_value(response.body); }
} // namespace nkos::http

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	const std::string root = std::string(argv[1]) + "/paste";
	fs::remove_all(root);
	fs::create_directories(root + "/flags");
	for (int d = 0; d < 3; d++) std::ofstream(root + "/hidg" + std::to_string(d));
	hid::device_prefix = root + "/hidg";
	hid::flags_dir = root + "/flags";
	hid::gadget_dir = root + "/gadget";
	hid_setup::config_file = root + "/hid-backend.json";
	control::mode_file = root + "/ai-control.mode";

	// The loop of the server without its listeners: the pauses between keys are its timers.
	lws_set_log_level(LLL_ERR, nullptr);
	lws_context_creation_info info{};
	info.port = CONTEXT_PORT_NO_LISTEN;
	lws_context *context = lws_create_context(&info);
	if (!context) return 2;
	std::atomic<bool> stop{false};
	std::thread loop_thread([&] {
		loop::attach(context);
		while (!stop) {
			loop::drain();
			lws_service(context, 0);
		}
	});
	hid::start();
	hid_setup::start();
	auto chip = std::make_unique<Ch9329Emulator>(root + "/ttyCH");
	hid_setup::Config conf;
	conf.backend = "ch9329";
	conf.ch9329.device = root + "/ttyCH";
	conf.ch9329.response_timeout_ms = 120;
	CHECK(hid_setup::apply(conf).empty() && hid_setup::link()->wait_ready(5s));

	http::Router router;
	add_keyboard_routes(router);
	constexpr std::uint8_t num_lock = 0x53, key_a = 0x04;
	auto pressed_keys = [&] {
		std::vector<std::uint8_t> keys;
		for (const auto &command : chip->history)
			if (command[0] == 0x02 && command[3]) keys.push_back(command[3]);
		return keys;
	};
	// The keys pressed, one after the other; during is called when the first a comes.
	auto paste = [&](const std::string &method, std::uint8_t leds, std::function<void()> during = {}) {
		chip->with([&] {
			chip->leds = leds;
			chip->history.clear();
		});
		hid_setup::link()->poll_now();
		auto known = [leds] {
			std::promise<bool> p;
			loop::post([&] {
				auto s = hid::led_status();
				p.set_value(s.known && s.num_lock == (leds == 1));
			});
			return p.get_future().get();
		};
		for (int i = 0; i < 500 && !known(); i++) std::this_thread::sleep_for(10ms);
		CHECK(known(), "the lock lights");
		owner = page_open = true;
		std::promise<std::string> done;
		auto body = done.get_future();
		loop::post([&] {
			answer = &done;
			http::Request req;
			req.method = "POST";
			req.path = "/api/hid/paste";
			req.header_copy = {{"content-type", "application/json"}};
			req.body = R"({"content":"a\u20aca","langue":"en","codeInput":")" + method + "\"}";
			http::Response res;
			router.dispatch(req, res);
			if (!res.pending) done.set_value(res.body);
		});
		if (during) {
			CHECK(chip->until([&] { return std::ranges::contains(pressed_keys(), key_a); }));
			chip->with(during);
		}
		if (body.wait_for(10s) != std::future_status::ready) {
			std::fputs("a paste was not answered\n", stderr);
			::_exit(1);
		}
		CHECK(chip->keys_up());
		return std::pair(body.get(), chip->with(pressed_keys));
	};
	using Keys = std::vector<std::uint8_t>;
	const Keys euro{0x62, 0x59, 0x5a, 0x60};  // Alt+0128
	auto with = [&](std::uint8_t first, std::uint8_t last) {
		Keys all{key_a};
		all.insert(all.end(), euro.begin(), euro.end());
		all.push_back(key_a);
		if (first) all.insert(all.begin(), first);
		if (last) all.push_back(last);
		return all;
	};

	{
		auto [body, pressed] = paste("alt", 0);
		CHECK(body.find("\"code\":0") != std::string::npos && pressed == with(num_lock, num_lock), body);
	}
	{
		auto [body, pressed] = paste("alt", 1);
		CHECK(body.find("\"code\":0") != std::string::npos && pressed == with(0, 0), "Num Lock is on");
	}
	{
		auto [body, pressed] = paste("alt", 0, [] { owner = false; });
		CHECK(body.find("\"code\":-4") != std::string::npos && pressed == Keys({num_lock, key_a, num_lock}), body);
	}
	{
		auto [body, pressed] = paste("alt", 0, [] { page_open = false; });
		CHECK(body.find("\"code\":-3") != std::string::npos && pressed == Keys({num_lock, key_a, num_lock}), body);
	}
	{
		auto [body, pressed] = paste("alt", 1, [] { owner = false; });
		CHECK(body.find("\"code\":-4") != std::string::npos && pressed == Keys({key_a}), "nothing to put back");
	}

	stop = true;
	lws_cancel_service(context);
	loop_thread.join();
	int status = finish("paste");
	std::fflush(nullptr);
	::_exit(status);  // the writers' threads are left as they are
}
