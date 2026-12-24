// Characters typed by their code: the exact keyboard states of each method, and what each refuses.

#include "check.hpp"
#include "input/code_input.hpp"

#include <format>

using namespace nkos::input;

namespace {

// "4:5a" is a state: modifiers and key, both hexadecimal; releases between keys are left out.
std::string keys(CodeInput method, const std::string &lang, char32_t r)
{
	auto states = code_input_keys(method, lang, r);
	if (!states) return "none";
	std::string out;
	for (auto s : *states)
		if (s.code) out += (out.empty() ? "" : " ") + std::format("{:x}:{:x}", s.modifiers, s.code);
	if (states->empty() || states->back().code || states->back().modifiers) return "not released";
	for (std::size_t i = 1; i < states->size(); i++)
		if ((*states)[i].code && (*states)[i - 1].code) return "no release between keys";
	return out;
}

} // namespace

int main()
{
	using enum CodeInput;
	CHECK(parse_code_input("") == off && parse_code_input("alt-hex") == alt_hex && !parse_code_input("x"), "names");
	CHECK(keys(off, "en", 0x20ac) == "none", "off");

	// Alt+0128, 0151, 0233 of code page 1252; Alt+0192, 0065, 0185 of 1251.
	CHECK(keys(alt, "en", 0x20ac) == "4:62 4:59 4:5a 4:60", "the euro sign");
	CHECK(keys(alt, "de", 0x2014) == "4:62 4:59 4:5d 4:59", "an em dash");
	CHECK(keys(alt, "", 0xe9) == "4:62 4:5a 4:5b 4:5b", "Latin-1");
	CHECK(keys(alt, "ru", 0x0410) == "4:62 4:59 4:61 4:5a", "Cyrillic");
	CHECK(keys(alt, "ru", U'A') == "4:62 4:62 4:5e 4:5d", "a Latin letter on the Russian layout");
	CHECK(keys(alt, "ru", 0x2116) == "4:62 4:59 4:60 4:5d", "the numero sign");
	CHECK(keys(alt, "en", 0x0410) == "none" && keys(alt, "ru", 0xe9) == "none" && keys(alt, "ja", 0xe9) == "none", "not in the code page");
	CHECK(keys(alt, "en", 0) == "none" && keys(alt, "ru", 0) == "none" && keys(alt, "en", 0x81) == "none" && keys(alt, "en", 0x1f) == "none", "holes and controls");

	CHECK(keys(alt_hex, "en", 0x20ac) == keys(alt, "en", 0x20ac), "the code page first");
	CHECK(keys(alt_hex, "en", 0x041f) == "4:57 4:5c 4:59 4:9", "Alt, plus, 41f");
	CHECK(keys(alt_hex, "fr", 0x03a9) == "4:57 4:5b 4:14 4:61", "the letter where the French layout has it");
	CHECK(keys(alt_hex, "ru", 0x1f600) == "4:57 4:59 4:9 4:5e 4:62 4:62", "a Cyrillic layout, beyond 16 bits");

	CHECK(keys(linux_hex, "en", 0x2014) == "3:18 0:1f 0:27 0:1e 0:21 0:2c", "Ctrl+Shift+U, 2014, Space");
	CHECK(keys(linux_hex, "fr", 0xe9) == "3:18 0:8 2:26 0:2c", "digits of the French layout");
	CHECK(keys(linux_hex, "ru", 0x2014) == "none", "no Latin letters");

	CHECK(keys(mac_hex, "en", 0xe9) == "4:27 4:27 4:8 4:26", "Option, 00e9");
	CHECK(keys(mac_hex, "en", 0x1f600) == "4:7 4:25 4:20 4:7 4:7 4:8 4:27 4:27", "a surrogate pair");
	CHECK(keys(mac_hex, "de", 0xe9) == "none", "another layout");
	for (auto method : {alt, alt_hex, linux_hex, mac_hex}) CHECK(keys(method, "en", 0xfffd) == "none", "a broken byte");
	return finish("code_input");
}
