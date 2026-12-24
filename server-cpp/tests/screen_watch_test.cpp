// The crash watch (video/screen_watch_core) with a made-up screen, classifier and OCR: when a crash is reported, and
// when the incident recorder is told to save it.

#include "check.hpp"
#include "common/image.hpp"
#include "video/screen_watch_core.hpp"

using namespace nkos;
using namespace nkos::video;
using namespace nkos::video::screen_watch;

// Links without the JPEG library: the watch only passes the picture on.
namespace nkos::image {
std::optional<std::string> encode_jpeg(const unsigned char *, int, int, int, Pixels, int, bool) { return "jpeg"; }
} // namespace nkos::image

namespace {

struct Screen {
	int shade = 10;
	Verdict verdict{"normal", 0.99, 1};
	std::string text;
	int viewers = 0;
	bool video = false;  // streams to a page nobody looks at
	Clock::time_point now{std::chrono::hours(1)};
	std::vector<notify::Event> events;
	std::vector<std::pair<std::string, Clock::time_point>> saves;
	Watch watch{hooks()};

	Planes planes(int width, int height) const { return Planes(static_cast<std::size_t>(width * height * 3), static_cast<unsigned char>(shade)); }

	Hooks hooks()
	{
		Hooks h;
		h.wants = [](std::string_view) { return true; };
		h.available = [] { return true; };
		h.emit = [this](notify::Event e) { events.push_back(std::move(e)); };
		h.save = [this](std::string_view message, Clock::time_point since) {
			saves.emplace_back(message, since);
			return "saved-" + std::to_string(saves.size());
		};
		h.thumb = [this](auto done) { done(planes(thumb_width, thumb_height)); };
		h.classify = [this](const Planes &, auto done) { done(verdict, ""); };
		h.viewers = [this] { return viewers; };
		h.begin = [this] { return video ? nullptr : std::make_shared<videogate::Work>(); };
		h.shot = [](const Planes &, auto done) { done("jpeg"); };
		h.read = [this](const auto &, auto done) { done(ReadOutcome{0, "", text, planes(thumb_width, thumb_height), thumb_width, thumb_height}); };
		h.now = [this] { return now; };
		h.offload = [](auto work, auto then) {
			work();
			then();
		};
		return h;
	}

	void look(int times = 1)
	{
		for (; times > 0; times--) {
			now += interval;
			watch.step([] {});
		}
	}
	void show(int new_shade, std::string cls, double score, std::string new_text = {})
	{
		shade = new_shade;
		verdict = {std::move(cls), score, 1};
		text = std::move(new_text);
	}
};

void panic_is_saved_once()
{
	Screen s;
	s.look(3);
	s.show(60, "console", 0.9, "Kernel panic - not syncing: Fatal exception");
	s.look();
	auto changed = s.now;
	s.look(30);
	CHECK(s.events.size() == 1 && s.saves.size() == 1);
	CHECK(s.saves.at(0).first == "screen.panic" && s.saves.at(0).second == changed);
	CHECK(s.events.at(0).message == "screen.panic" && s.events.at(0).recording == "saved-1");
	// Back to a desktop, then the next crash.
	s.show(120, "normal", 0.99);
	s.look(3);
	s.show(60, "console", 0.9, "Oops: general protection fault");
	s.look(3);
	CHECK(s.saves.size() == 2 && s.events.size() == 2);
}

void console_without_crash_is_not_saved()
{
	Screen s;
	s.show(60, "console", 0.99, "login:");
	s.look(20);
	CHECK(s.events.empty() && s.saves.empty());
}

// Somebody watches: nothing is reported, but a sure stop screen is saved, once.
void watched_stop_screen()
{
	Screen s;
	s.viewers = 1;
	s.show(60, "bsod", 0.95, "Your PC ran into a problem");
	s.look(5);
	CHECK(s.saves.size() == 1 && s.events.empty());
	// The viewer leaves: it is reported with the recording made before.
	s.viewers = 0;
	s.look(3);
	CHECK(s.saves.size() == 1 && s.events.size() == 1);
	CHECK(s.events.at(0).recording == "saved-1");
}

// A page nobody looks at holds the encoder: a console waits for its text, and is saved by the time it changed.
void unread_screens()
{
	Screen s;
	s.video = true;
	s.show(60, "bsod", 0.8);
	s.look(5);
	CHECK(s.saves.empty() && s.events.empty());
	s.show(90, "bsod", 0.95);
	s.look(5);
	CHECK(s.saves.size() == 1 && s.events.size() == 1);

	Screen panic;
	panic.video = true;
	panic.show(60, "console", 0.95, "Kernel panic - not syncing");
	panic.look();
	auto changed = panic.now;
	panic.look(30);
	CHECK(panic.saves.empty());
	panic.video = false;
	panic.look(3);
	CHECK(panic.saves.size() == 1 && panic.saves.at(0).second == changed);
}

} // namespace

int main()
{
	panic_is_saved_once();
	console_without_crash_is_not_saved();
	watched_stop_screen();
	unread_screens();
	return finish("screen_watch_test");
}
