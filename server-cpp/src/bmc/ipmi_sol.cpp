// Serial over LAN (IPMI v2.0, sections 15 and 24, 26): `ipmitool sol activate`, ipmiconsole, conman.
//
// One console at a time, always encrypted. The protocol confirms every packet before the next one goes out, in both
// directions apart: what the host sends in the meantime waits in Output, and the oldest of it is lost, with the
// overrun flag set, when a client cannot keep up. Sending needs a clock: due() tells the caller when to come back.

#include "bmc/ipmi.hpp"

#include "bmc/ipmi_wire.hpp"

#include <algorithm>

namespace nkos::bmc::ipmi {

namespace {

constexpr std::uint8_t payload_sol = 0x01;
// Completion codes of Activate and Deactivate Payload, and of Set SOL Configuration Parameters.
constexpr std::uint8_t cc_already_active = 0x80, cc_already_inactive = 0x80, cc_payload_disabled = 0x81,
                       cc_encryption_required = 0x84, cc_no_parameter = 0x80, cc_read_only = 0x82;
// The status byte: to the client, and from it (the operation byte).
constexpr std::uint8_t status_nack = 0x40, status_unavailable = 0x20, status_ended = 0x10, status_overrun = 0x08;
constexpr std::uint8_t operation_nack = 0x40, operation_break = 0x10;

constexpr std::size_t header_size = 4;
// Payloads both ways: the count of a confirmation is one byte.
constexpr std::size_t payload_size = 255;
constexpr std::size_t max_waiting = 256 << 10;
constexpr std::int64_t millisecond = 1'000'000;
constexpr std::int64_t retry_interval = 500 * millisecond;  // in units of 10 ms on the wire
constexpr std::int64_t second = 1000 * millisecond;
constexpr std::int64_t slow_interval = second;
constexpr int retries = 7;

// The bit rates of Get SOL Configuration Parameters.
std::uint8_t bit_rate(int baud)
{
	switch (baud) {
	case 9600: return 0x06;
	case 19200: return 0x07;
	case 38400: return 0x08;
	case 57600: return 0x09;
	default: return 0x0A;  // 115200
	}
}

} // namespace

struct Server::Output {
	std::mutex mu;
	std::string waiting;
	bool overrun = false, ended = false;
	std::function<void()> wake;

	void add(std::string_view data)
	{
		std::lock_guard lock(mu);
		waiting.append(data);
		if (waiting.size() > max_waiting) {
			waiting.erase(0, waiting.size() - max_waiting);
			overrun = true;
		}
		if (wake) wake();
	}
	void end()
	{
		std::lock_guard lock(mu);
		ended = true;
		if (wake) wake();
	}
	void reset()
	{
		std::lock_guard lock(mu);
		waiting.clear();
		overrun = ended = false;
	}
};

std::shared_ptr<Server::Output> Server::new_output() { return std::make_shared<Output>(); }

void Server::on_wake(std::function<void()> wake)
{
	std::lock_guard lock(output_->mu);
	output_->wake = std::move(wake);
}

// The payload commands (App 48h-4Fh) and the SOL configuration (Transport 21h, 22h).
Bytes Server::payload_command(Session &se, const Request &req)
{
	const auto &d = req.data;
	if (req.net_fn == net_fn_transport) {
		if (req.cmd == 0x22) return sol_parameter(req);
		if (req.cmd != 0x21) return req.reply(cc_invalid_command);
		if (d.size() < 3) return req.reply(cc_request_too_short);
		// "Set in progress" brackets the changes of a client; the settings themselves are made on the BMC page.
		return req.reply((d[1] & 0x7F) == 0 ? cc_ok : cc_read_only);
	}
	// All but the channel's commands name a payload type first.
	const std::size_t least = req.cmd == 0x4B || req.cmd == 0x4F || req.cmd == 0x4D ? 2 : req.cmd <= 0x49 ? 6 : 1;
	if (d.size() < least) return req.reply(cc_request_too_short);
	const bool active = sol_.session != 0;
	switch (req.cmd) {
	case 0x48: return activate_sol(se, req);
	case 0x49: // Deactivate Payload
		if (se.priv < priv_operator) return req.reply(cc_insufficient_priv);
		if (d[0] != payload_sol || d[1] != 1) return req.reply(cc_invalid_field);
		if (!active) return req.reply(cc_already_inactive);
		end_sol(sol_.session != se.managed_id);
		return req.reply(cc_ok);
	case 0x4A: // Get Payload Activation Status: one instance
		if (d[0] != payload_sol) return req.reply(cc_invalid_field);
		return req.reply(cc_ok, {0x01, static_cast<std::uint8_t>(active), 0x00});
	case 0x4B: { // Get Payload Instance Info
		if (d[0] != payload_sol) return req.reply(cc_invalid_field);
		Bytes info = le32(d[1] == 1 ? sol_.session : 0);
		append(info, {static_cast<std::uint8_t>(active), 0, 0, 0, 0, 0, 0, 0});
		return req.reply(cc_ok, info);
	}
	case 0x4D: // Get User Payload Access
		return req.reply(cc_ok, {static_cast<std::uint8_t>(console ? 0x02 : 0x00), 0, 0, 0});
	case 0x4E: // Get Channel Payload Support: IPMI messages, SOL, the session setup payloads
		return req.reply(cc_ok, {static_cast<std::uint8_t>(console ? 0x03 : 0x01), 0, 0x3F, 0, 0, 0, 0, 0});
	case 0x4F: // Get Channel Payload Version: 1.0
		if (d[1] > 0x01 && (d[1] < 0x10 || d[1] > 0x15)) return req.reply(cc_payload_disabled - 1);
		return req.reply(cc_ok, {0x10});
	}
	return req.reply(cc_invalid_command);
}

Bytes Server::sol_parameter(const Request &req) const
{
	if (req.data.size() < 4) return req.reply(cc_request_too_short);
	Bytes out = {0x11};  // the parameters' revision
	if (req.data[0] & 0x80) return req.reply(cc_ok, out);
	switch (req.data[1]) {
	case 0: out.push_back(0x00); break;                               // no change in progress
	case 1: out.push_back(console ? 0x01 : 0x00); break;              // enabled
	case 2: out.push_back(0xC0 | priv_operator); break;               // encryption and authentication are forced
	case 3: append(out, {0x01, 0x01}); break;                         // sent at the first character
	case 4: append(out, {retries, retry_interval / (10 * millisecond)}); break;
	case 5:
	case 6: out.push_back(bit_rate(baud)); break;                     // non-volatile and volatile
	case 7: out.push_back(req.data[0] & 0x0F); break;                 // the channel
	case 8: append(out, le16(port)); break;
	default: return req.reply(cc_no_parameter);
	}
	return req.reply(cc_ok, out);
}

Bytes Server::activate_sol(Session &se, const Request &req)
{
	const auto &d = req.data;
	if (se.priv < priv_operator) return req.reply(cc_insufficient_priv);
	if (d[0] != payload_sol || d[1] != 1) return req.reply(cc_invalid_field);
	if (!console) return req.reply(cc_payload_disabled);
	if (!(d[2] & 0x80)) return req.reply(cc_encryption_required);
	if (sol_.session && sol_.session != se.managed_id) return req.reply(cc_already_active);
	if (!sol_.session) {  // else its first answer was lost
		output_->reset();
		sol_error_ = console->open([output = output_](std::string_view data) { output->add(data); }, [output = output_] { output->end(); });
		if (!sol_error_.empty()) {
			logf("IPMI Serial over LAN: " + sol_error_);
			return req.reply(cc_not_in_this_state);
		}
		sol_ = {};
		sol_.session = se.managed_id;
	}
	Bytes out = {0, 0, 0, 0};
	append(out, le16(payload_size));
	append(out, le16(payload_size));
	append(out, le16(port));
	append(out, {0xFF, 0xFF});  // no VLAN
	return req.reply(cc_ok, out);
}

// tell: the client did not ask for it. Its session ends too: ipmitool does not heed the message and would sit in front
// of a dead console for as long as its keepalive commands are answered.
void Server::end_sol(bool tell)
{
	if (!sol_.session) return;
	console->close();
	if (auto it = sessions_.find(sol_.session); tell && it != sessions_.end()) {
		farewell_.emplace_back(it->second.addr, sealed(it->second, {0, 0, 0, status_ended}, payload_sol));
		sessions_.erase(it);
	}
	sol_ = {};
	output_->reset();
}

// A packet of the client: [its number][the number it confirms][how much of that it took][operation][data].
Bytes Server::sol_packet(Session &se, const Bytes &p)
{
	if (p.size() < header_size || se.managed_id != sol_.session) return {};
	se.last_used = now();
	const std::uint8_t number = p[0] & 0x0F, confirmed = p[1] & 0x0F, operation = p[3];
	if (confirmed && sol_.tries && confirmed == sol_.seq) {
		// What it did not take goes out again as a new packet, at once or, when it asks for a pause, later.
		sol_.sent.erase(0, std::min<std::size_t>(p[2], sol_.sent.size()));
		sol_.tries = 0;
		if (operation & operation_nack) sol_.held_until = now() + retry_interval;
	}
	if (!number) return {};
	std::uint8_t status = 0;
	if (number != sol_.seen) {
		const std::string_view data(reinterpret_cast<const char *>(p.data()) + header_size, p.size() - header_size);
		const bool send_break = operation & operation_break;
		if ((data.empty() && !send_break) || console->write(data, send_break)) {
			sol_.seen = number;
			sol_.taken = static_cast<std::uint8_t>(std::min<std::size_t>(data.size(), 0xFF));
		} else {
			// The host does not read: the client repeats the packet, which counts as new then.
			return sealed(se, {0, number, 0, status_nack | status_unavailable}, payload_sol);
		}
	}
	return sealed(se, {0, number, sol_.taken, status}, payload_sol);
}

std::vector<std::pair<std::string, Bytes>> Server::due(std::chrono::nanoseconds &wait)
{
	std::lock_guard lock(mu_);
	wait = std::chrono::nanoseconds(-1);
	expire_every(second);
	auto it = sessions_.find(sol_.session);
	bool ended = false;
	{
		std::lock_guard output(output_->mu);
		ended = output_->ended;
	}
	if (sol_.session && it != sessions_.end() && !ended) {
		Session &se = it->second;
		const std::int64_t t = now();
		std::int64_t next = 0;
		Bytes packet;
		if (sol_.tries) {
			next = sol_.sent_at + (sol_.tries <= retries ? retry_interval : slow_interval);
		} else {
			std::lock_guard output(output_->mu);
			auto &waiting = output_->waiting;
			const std::size_t more = std::min(payload_size - header_size - sol_.sent.size(), waiting.size());
			sol_.sent.append(waiting, 0, more);
			waiting.erase(0, more);
			if (!sol_.sent.empty()) {
				next = std::max(sol_.held_until, std::int64_t{1});
				if (next <= t) {
					sol_.seq = static_cast<std::uint8_t>(sol_.seq % 15 + 1);
					sol_.sent_status = std::exchange(output_->overrun, false) ? status_overrun : 0;
				}
			}
		}
		if (next && next <= t) {
			sol_.sent_at = t;
			next = t + (++sol_.tries <= retries ? retry_interval : slow_interval);
			packet = {sol_.seq, 0, 0, sol_.sent_status};
			packet.insert(packet.end(), sol_.sent.begin(), sol_.sent.end());
			farewell_.emplace_back(se.addr, sealed(se, packet, payload_sol));
		}
		// The session's own end is looked at every second.
		wait = std::chrono::nanoseconds(next ? std::clamp<std::int64_t>(next - t, millisecond, second) : second);
	} else if (sol_.session) {
		end_sol(true);
	}
	return std::exchange(farewell_, {});
}

} // namespace nkos::bmc::ipmi
