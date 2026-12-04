// The saved host profile chooses a keyboard chord or a Consumer Control report for each named action.
#include "check.hpp"
#include "input/media_keys.hpp"

using namespace nkos::input::media;
using namespace std::chrono_literals;

int main()
{
	using Report = std::vector<std::uint8_t>;
	const Report keyboard_up(8, 0), consumer_up{2, 0, 0};
	struct Case {
		HostOs os;
		std::string_view key;
		Report down;
		std::optional<std::chrono::milliseconds> hold = std::nullopt;
	};
	constexpr auto mac = HostOs::macos, win = HostOs::windows, linux_os = HostOs::linux_os;
	const Case cases[] = {
	    {mac, "BrowserBack", {8, 0, 0x2f, 0, 0, 0, 0, 0}},
	    {mac, "BrowserForward", {8, 0, 0x30, 0, 0, 0, 0, 0}},
	    {mac, "BrowserRefresh", {8, 0, 0x15, 0, 0, 0, 0, 0}},
	    {mac, "BrowserStop", {0, 0, 0x29, 0, 0, 0, 0, 0}},
	    {mac, "BrowserHome", {10, 0, 0x0b, 0, 0, 0, 0, 0}},
	    {mac, "BrowserSearch", {8, 0, 0x0f, 0, 0, 0, 0, 0}},
	    {mac, "BrowserFavorites", {12, 0, 5, 0, 0, 0, 0, 0}},
	    {mac, "CapsLock", {0, 0, 0x39, 0, 0, 0, 0, 0}, 145ms},
	    {mac, "Clear", {0, 0, 0x53, 0, 0, 0, 0, 0}},
	    {mac, "ScrollLock", {}},
	    {mac, "MediaStop", {}},
	    {win, "CapsLock", {0, 0, 0x39, 0, 0, 0, 0, 0}},
	    {linux_os, "ScrollLock", {0, 0, 0x47, 0, 0, 0, 0, 0}},
	    {win, "BrowserBack", {2, 0x24, 2}},
	    {linux_os, "BrowserBack", {2, 0x24, 2}},
	    {mac, "AudioVolumeUp", {2, 0xe9, 0}},
	};
	for (const auto &c : cases) {
		auto tap = host_key(c.os, c.key);
		CHECK(tap.has_value() == !c.down.empty(), c.key);
		if (!tap) continue;
		const bool keyboard = c.down.size() == keyboard_up.size();
		CHECK(tap->down == c.down && tap->up == (keyboard ? keyboard_up : consumer_up), c.key);
		CHECK(tap->keyboard == keyboard && tap->default_hold == c.hold, c.key);
	}
	return finish("host_keys");
}
