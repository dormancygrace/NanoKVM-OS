// The receiver's power without viewers (video/hdmi.cpp) on a chip that can cut it. The loop, the device thread and the
// clock are the test's own.

#include "check.hpp"

#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "device/soc.hpp"
#include "system/failsafe.hpp"
#include "system/oled_state.hpp"
#include "system/startpriority.hpp"
#include "video/hdmi.hpp"
#include "video/videogate.hpp"
#include "video/vision.hpp"

#include <chrono>
#include <deque>
#include <functional>
#include <map>

namespace {

std::chrono::steady_clock::time_point now{std::chrono::hours(1)};
std::multimap<std::chrono::steady_clock::time_point, std::function<void()>> timers;
std::deque<std::function<void()>> posted, device;
bool powered = true, capture = false;
int power_ons = 0;

bool switch_receiver(bool on)
{
	power_ons += on && !powered;
	powered = on;
	return true;
}

} // namespace

std::chrono::steady_clock::time_point std::chrono::steady_clock::now() noexcept { return ::now; }

namespace nkos::soc {
constexpr Chip receiver_chip = [] {
	Chip c = chip;
	c.video.idle_timeout = Answer<int>(5);
	c.video.receiver_power = switch_receiver;
	return c;
}();
} // namespace nkos::soc

namespace nkos {
namespace test_loop {
void post(std::function<void()> fn) { ::posted.push_back(std::move(fn)); }
void after(std::chrono::milliseconds delay, std::function<void()> fn) { ::timers.emplace(::now + delay, std::move(fn)); }
void device(std::function<void()> fn) { ::device.push_back(std::move(fn)); }
} // namespace test_loop
namespace system::oled {
void publish_viewers(int) {}
} // namespace system::oled
namespace system::startpriority {
void viewer_connected() {}
} // namespace system::startpriority
namespace video::vision {
void set_hdmi(bool on, std::function<void()> done)
{
	test_loop::device([on, done] {
		CHECK(!on || powered, "the capture came on before the receiver");
		capture = on;
		if (done) test_loop::post(done);
	});
}
void set_capture_parked(bool, std::function<void(bool)> done) { test_loop::post([done] { done(true); }); }
bool capture_reclaim_pending() { return false; }
bool hdmi_signal_active() { return powered; }
} // namespace video::vision
} // namespace nkos

#define chip receiver_chip
#define loop test_loop
#include "../src/video/hdmi.cpp"
#undef loop
#undef chip

namespace {

using namespace std::chrono_literals;
namespace hdmi = nkos::video::hdmi;

void settle()
{
	while (!posted.empty() || !device.empty()) {
		auto &queue = device.empty() ? posted : device;
		auto fn = std::move(queue.front());
		queue.pop_front();
		fn();
	}
}

void pass(std::chrono::seconds time)
{
	auto end = now + time;
	settle();
	while (!timers.empty() && timers.begin()->first <= end) {
		auto fn = std::move(timers.begin()->second);
		now = timers.begin()->first;
		timers.erase(timers.begin());
		fn();
		settle();
	}
	now = end;
}

} // namespace

int main()
{
	hdmi::start();
	pass(4min);
	CHECK(powered && capture && !hdmi::idle_stopped());
	// A page reload starts the wait again.
	hdmi::set_viewers("webrtc", 1);
	pass(10min);
	CHECK(powered && capture);
	hdmi::set_viewers("webrtc", 0);
	pass(4min);
	CHECK(powered);
	hdmi::set_viewers("webrtc", 1);
	hdmi::set_viewers("webrtc", 0);
	pass(4min);
	CHECK(powered && power_ons == 0);
	pass(2min);
	CHECK(!powered && !capture && hdmi::idle_stopped());

	// A viewer: the first picture takes the receiver's start on top of the capture's.
	hdmi::set_viewers("webrtc", 1);
	CHECK(hdmi::receiver_waking() && hdmi::start_wait() > 0s);
	settle();
	CHECK(powered && capture && !hdmi::idle_stopped());
	pass(5s);
	CHECK(!hdmi::receiver_waking() && hdmi::start_wait() == 0s);
	hdmi::set_viewers("webrtc", 0);
	pass(6min);
	CHECK(!powered);
	{
		hdmi::Lease lease;
		CHECK(lease.ready_at() - now > 3s);
		pass(10min);
		CHECK(powered && capture);
	}
	pass(6min);
	CHECK(!powered);

	// An EDID written meanwhile: the computer gets time to read it.
	nkos::test_loop::device([] {
		switch_receiver(true);
		hdmi::receiver_powered();
	});
	pass(5s);
	CHECK(powered && !capture);
	pass(6s);
	CHECK(!powered);
	// The write that a viewer comes after leaves the receiver to them.
	nkos::test_loop::device([] {
		switch_receiver(true);
		hdmi::receiver_powered();
	});
	pass(5s);
	hdmi::set_viewers("webrtc", 1);
	pass(1min);
	CHECK(powered && capture);

	// The screen watch keeps it on.
	static bool watching = true;
	hdmi::add_keep_capture([] { return watching; });
	hdmi::set_viewers("webrtc", 0);
	pass(60min);
	CHECK(powered && capture);
	watching = false;
	pass(6min);
	CHECK(!powered);
	return finish("hdmi_power_test");
}
