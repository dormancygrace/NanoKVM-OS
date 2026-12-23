#include "bmc/ipmi_sensors.hpp"

#include "bmc/ipmi_wire.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <strings.h>

namespace nkos::bmc::ipmi {

namespace {

constexpr std::size_t max_sensors = 254;  // number 255 is reserved
constexpr std::size_t max_name = 16;
constexpr std::int64_t read_interval = 1'000'000'000;
constexpr std::uint8_t sdr_version = 0x51, full_record = 0x01;
constexpr std::size_t record_header = 5;
constexpr int min_exponent = -8, max_exponent = 7;

// The agent's kinds: IPMI's sensor type and base unit.
struct Kind {
	std::uint8_t type, unit;
};
const std::map<std::string, Kind> kinds = {
	{"temperature", {0x01, 1}}, {"voltage", {0x02, 4}}, {"current", {0x03, 5}}, {"fan", {0x04, 18}}, {"power", {0x0B, 6}},
};

// Redfish's PhysicalContext: the entity and the start of the name.
struct Entity {
	std::uint8_t id;
	const char *prefix;
};
const std::map<std::string, Entity> entities = {
	{"CPU", {0x03, "CPU"}}, {"GPU", {0x0B, "GPU"}}, {"SystemBoard", {0x07, "MB"}}, {"Memory", {0x20, "RAM"}},
	{"StorageDevice", {0x04, "Disk"}}, {"NetworkingDevice", {0x0B, "Net"}}, {"Fan", {0x1D, "Fan"}},
	{"PowerSupply", {0x0A, "PSU"}}, {"Battery", {0x28, "Bat"}},
};

} // namespace

double Sensors::Sensor::step() const { return (multiplier ? multiplier : 1) * std::pow(10.0, exponent); }

bool Sensors::Sensor::take(double reading)
{
	value = reading;
	const bool flips = reading < 0 && !is_signed;
	const double limit = is_signed || flips ? 127 : 255, size = std::abs(reading);
	if (!flips && (size == 0 || (multiplier && size <= limit * step()))) return false;
	is_signed |= flips;
	// A quarter of room, never finer than before, in steps of 1, 1.2, 1.5 ... 8 and their tens.
	const double need = std::max(size * 1.25 / limit, multiplier ? step() : 0);
	// The record has four signed bits for the exponent: a smaller value reads as 0, a larger one as the largest.
	for (exponent = std::clamp(static_cast<int>(std::floor(std::log10(need))) - 1, min_exponent, max_exponent);; exponent++)
		for (int m : {10, 12, 15, 20, 25, 30, 40, 50, 60, 80})
			if (multiplier = m; step() >= need || (exponent == max_exponent && m == 80)) return true;
}

std::uint8_t Sensors::Sensor::raw() const
{
	const double steps = std::round(value / step());
	if (is_signed) return static_cast<std::uint8_t>(static_cast<std::int8_t>(std::clamp(steps, -128.0, 127.0)));
	return static_cast<std::uint8_t>(std::clamp(steps, 0.0, 255.0));
}

// 16 characters of ASCII that no other sensor has.
std::string Sensors::name_for(const redfish::Reading &reading) const
{
	auto trimmed = [](std::string s) {
		s.erase(s.find_last_not_of(' ') + 1);
		return s.erase(0, std::min(s.find_first_not_of(' '), s.size()));
	};
	// What is left of a name in another script can be blanks alone.
	auto ascii = [&](const std::string &s) {
		std::string out;
		for (char c : s)
			if (c >= 0x20 && c < 0x7F) out += c;
		return trimmed(out);
	};
	std::string name = ascii(reading.label);
	if (name.empty()) name = ascii(reading.name);
	if (auto e = entities.find(reading.context); e != entities.end()) {
		const std::string prefix = e->second.prefix;
		if (::strncasecmp(name.c_str(), prefix.c_str(), prefix.size()) != 0) name = trimmed(prefix + " " + name);
	}
	if (name.size() < 2) name = "Sensor";
	auto taken = [this](const std::string &n) { return std::ranges::any_of(list_, [&](const Sensor &s) { return s.name == n; }); };
	auto cut = [&](std::size_t size) { return trimmed(name.substr(0, size)); };
	std::string result = cut(max_name);
	for (int i = 2; taken(result); i++) {
		const std::string number = " " + std::to_string(i);
		result = cut(max_name - number.size()) + number;
	}
	return result;
}

bool Sensors::on()
{
	if (!source) return false;
	std::vector<redfish::Reading> readings;
	bool fresh = false, enabled = false;
	source->readings(readings, fresh, enabled);
	return enabled;
}

void Sensors::refresh(std::int64_t now)
{
	if (read_at_ && now >= read_at_ && now - read_at_ < read_interval) return;
	read_at_ = now;
	std::vector<redfish::Reading> readings;
	bool fresh = false, enabled = false, changed = !changed_at_;
	if (source) source->readings(readings, fresh, enabled);
	if (!enabled) {
		changed |= !list_.empty();
		list_.clear();
	}
	for (auto &s : list_) s.present = false;
	for (const auto &r : readings) {
		auto kind = kinds.find(r.kind);
		if (kind == kinds.end() || !std::isfinite(r.value)) continue;
		auto s = std::ranges::find(list_, r.id, &Sensor::id);
		if (s == list_.end()) {
			if (list_.size() >= max_sensors) continue;
			auto entity = entities.find(r.context);
			Sensor added{.id = r.id, .name = name_for(r), .type = kind->second.type, .unit = kind->second.unit,
			             .entity = entity == entities.end() ? std::uint8_t{0x07} : entity->second.id};
			// A degree is precise enough, and signed from the start: the scale never has to change.
			if (added.type == 0x01) added.is_signed = true, added.multiplier = 1;
			s = list_.insert(list_.end(), std::move(added));
			changed = true;
		}
		s->present = true;
		changed |= s->take(r.value);
	}
	if (!changed) return;
	changed_at_ = static_cast<std::uint32_t>(now / 1'000'000'000);
	reservation_++;
}

// A full sensor record (section 43.1).
Bytes Sensors::record(std::size_t index) const
{
	const Sensor &s = list_[index];
	Bytes out = le16(index + 1);
	append(out, {sdr_version, full_record, 0});
	append(out, {0x20, 0x00, static_cast<std::uint8_t>(index + 1)});  // this BMC, LUN 0, the sensor's number
	append(out, {s.entity, 0x01, 0x01, 0x43, s.type, 0x01});         // scanned; no thresholds, no events
	append(out, {0, 0, 0, 0, 0, 0});
	append(out, {static_cast<std::uint8_t>(s.is_signed ? 0x80 : 0x00), s.unit, 0x00, 0x00});  // linear
	const int m = s.multiplier ? s.multiplier : 1;
	append(out, {static_cast<std::uint8_t>(m), static_cast<std::uint8_t>(m >> 8 << 6), 0, 0, 0,
	             static_cast<std::uint8_t>((s.exponent & 0x0F) << 4)});
	append(out, {0, 0, 0, 0});  // no nominal value or normal range
	append(out, {static_cast<std::uint8_t>(s.is_signed ? 0x7F : 0xFF), static_cast<std::uint8_t>(s.is_signed ? 0x80 : 0x00)});
	append(out, Bytes(11));     // thresholds, hysteresis, reserved, OEM
	out.push_back(static_cast<std::uint8_t>(0xC0 | s.name.size()));
	out.insert(out.end(), s.name.begin(), s.name.end());
	out[record_header - 1] = static_cast<std::uint8_t>(out.size() - record_header);
	return out;
}

std::pair<std::uint8_t, Bytes> Sensors::repository(std::uint8_t cmd, const Bytes &data)
{
	switch (cmd) {
	case 0x20: { // Get SDR Repository Info
		Bytes out = {sdr_version};
		append(out, le16(list_.size()));
		append(out, {0, 0});  // no free space: the records are made here
		append(out, le32(changed_at_));
		append(out, le32(0));
		out.push_back(0x02);  // Reserve SDR Repository
		return {cc_ok, out};
	}
	case 0x22: // Reserve SDR Repository
		if (!reservation_) reservation_++;
		return {cc_ok, le16(reservation_)};
	case 0x23: { // Get SDR
		if (data.size() < 6) return {cc_request_too_short, {}};
		const std::size_t offset = data[4], wanted = data[5];
		if (offset && (data[0] | data[1] << 8) != reservation_) return {cc_reservation_cancelled, {}};
		std::size_t id = static_cast<std::size_t>(data[2] | data[3] << 8);
		if (id == 0xFFFF) id = list_.size();
		if (id > list_.size() || list_.empty()) return {cc_not_present, {}};
		const std::size_t index = id ? id - 1 : 0;  // 0: the first
		const Bytes whole = record(index);
		if (offset > whole.size()) return {cc_out_of_range, {}};
		Bytes out = le16(index + 1 < list_.size() ? index + 2 : 0xFFFF);
		const auto from = whole.begin() + static_cast<long>(offset);
		out.insert(out.end(), from, from + static_cast<long>(std::min(wanted, whole.size() - offset)));
		return {cc_ok, out};
	}
	}
	return {cc_invalid_command, {}};
}

std::pair<std::uint8_t, Bytes> Sensors::command(std::uint8_t net_fn, std::uint8_t cmd, const Bytes &data, std::int64_t now)
{
	refresh(now);
	if (net_fn == net_fn_storage) return repository(cmd, data);
	if (cmd < 0x23 || cmd > 0x2F) return {cc_invalid_command, {}};
	if (data.empty()) return {cc_request_too_short, {}};
	if (!data[0] || data[0] > list_.size()) return {cc_not_present, {}};
	const Sensor &s = list_[data[0] - 1u];
	switch (cmd) {
	case 0x23: { // Get Sensor Reading Factors
		const Bytes whole = record(data[0] - 1u);
		Bytes out = {0};
		out.insert(out.end(), whole.begin() + 24, whole.begin() + 30);
		return {cc_ok, out};
	}
	case 0x25: return {cc_ok, {0, 0}};                    // Get Sensor Hysteresis
	case 0x27: return {cc_ok, Bytes(7)};                  // Get Sensor Thresholds: none
	case 0x29: return {cc_ok, {0x40}};                    // Get Sensor Event Enable: scanned, no events
	case 0x2D: // Get Sensor Reading
		if (!s.present) return {cc_ok, {0, 0x60, 0xC0}};  // unavailable
		return {cc_ok, {s.raw(), 0x40, 0xC0}};
	case 0x2F: return {cc_ok, {s.type, 0x01}};            // Get Sensor Type
	}
	return {cc_invalid_command, {}};
}

} // namespace nkos::bmc::ipmi
