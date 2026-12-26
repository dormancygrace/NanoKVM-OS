// The BMC protocols' own authentication: IPMI RMCP+ (RAKP with cipher suites 3 and 17, session integrity,
// confidentiality, replay, privilege, lockout per client and IPv6 /64) and Redfish (Basic, sessions, lockout, forged
// X-Forwarded-For, cross-site writes). Ported from the Go server's internal/ipmi/server_test.go, limits_test.go and
// internal/bmc/redfish/redfish_test.go. The IPMI console is written from the IPMI v2.0 specification on raw OpenSSL
// calls; the buttons are a recording double of bmc::Atx (the interface's purpose).

#include "check.hpp"

#include "bmc/ipmi.hpp"
#include "bmc/redfish.hpp"
#include "bmc/ssdp.hpp"
#include "common/log.hpp"

#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <future>
#include <mutex>
#include <thread>

using namespace nkos;
using Bytes = std::vector<std::uint8_t>;

namespace {

struct Board : bmc::Atx {
	bool led = true, on = true;
	std::mutex mu;
	std::vector<std::string> presses;
	bmc::Error state(bmc::AtxState &s) override { s = {true, true, led, on, false}; return {}; }
	bmc::Error press(const std::string &button, int, const std::string &) override
	{
		std::lock_guard lock(mu);
		presses.push_back(button);
		return {};
	}
};

std::unique_ptr<bmc::Power> power_of(Board &board)
{
	auto p = std::make_unique<bmc::Power>(board, std::chrono::milliseconds(0), "test");
	p->sleep = [](std::chrono::milliseconds) {};
	return p;
}

Bytes operator+(Bytes a, const Bytes &b) { return a.insert(a.end(), b.begin(), b.end()), a; }
Bytes le32(std::uint32_t v) { return {Bytes::value_type(v), Bytes::value_type(v >> 8), Bytes::value_type(v >> 16), Bytes::value_type(v >> 24)}; }
Bytes text(const std::string &s) { return Bytes(s.begin(), s.end()); }
std::uint32_t u32(const Bytes &b, std::size_t at) { return b[at] | b[at + 1] << 8 | b[at + 2] << 16 | std::uint32_t(b[at + 3]) << 24; }
std::uint8_t checksum(const Bytes &b, std::size_t from, std::size_t to)
{
	std::uint8_t sum = 0;
	for (std::size_t i = from; i < to; i++) sum += b[i];
	return std::uint8_t(-sum);
}

struct Suite {
	std::uint8_t id, auth, integrity;
	const EVP_MD *(*md)();
	std::size_t rakp4_len, integ_len;
	Bytes mac(const Bytes &key, const Bytes &data) const
	{
		Bytes out(EVP_MAX_MD_SIZE);
		unsigned len = 0;
		HMAC(md(), key.data(), int(key.size()), data.data(), data.size(), out.data(), &len);
		return out.resize(len), out;
	}
};
const Suite suites[] = {{3, 1, 1, EVP_sha1, 12, 12}, {17, 3, 4, EVP_sha256, 16, 16}};

Bytes rmcp(std::uint8_t ptype, std::uint32_t session, std::uint32_t seq, const Bytes &payload)
{
	return Bytes{0x06, 0, 0xFF, 0x07, 0x06, ptype} + le32(session) + le32(seq) +
	       Bytes{std::uint8_t(payload.size()), std::uint8_t(payload.size() >> 8)} + payload;
}

Bytes aes_cbc(const Bytes &key, const Bytes &iv, const Bytes &in, bool enc)
{
	Bytes out(in.size() + 16);
	int n = 0, m = 0;
	EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
	EVP_CipherInit_ex(c, EVP_aes_128_cbc(), nullptr, key.data(), iv.data(), enc);
	EVP_CIPHER_CTX_set_padding(c, 0);
	EVP_CipherUpdate(c, out.data(), &n, in.data(), int(in.size()));
	EVP_CipherFinal_ex(c, out.data() + n, &m);
	EVP_CIPHER_CTX_free(c);
	return out.resize(std::size_t(n + m)), out;
}

constexpr std::uint8_t status_ok = 0x00, status_unauthorized_name = 0x0D, status_invalid_integrity = 0x0F;

// A minimal RMCP+ console.
struct Console {
	bmc::ipmi::Server &s;
	const Suite &su;
	std::string user, password, addr = "192.0.2.9:40000";
	std::uint32_t id = 0xA0A1A2A3, sid = 0, seq = 0;
	Bytes rm = text("console random.."), rc, k1, k2, last;

	Bytes send(std::uint8_t ptype, const Bytes &payload)
	{
		Bytes r = s.handle(rmcp(ptype, 0, 0, payload), addr);
		return r.size() > 16 ? Bytes(r.begin() + 16, r.end()) : Bytes{0, 0xFF};
	}
	std::uint8_t login()
	{
		Bytes open = Bytes{0x01, 0x04, 0, 0} + le32(id) +
		             Bytes{0, 0, 0, 8, su.auth, 0, 0, 0, 1, 0, 0, 8, su.integrity, 0, 0, 0, 2, 0, 0, 8, 0x01, 0, 0, 0};
		Bytes r = send(0x10, open);
		if (r[1] != status_ok) return r[1];
		sid = u32(r, 8);
		const std::uint8_t role = 0x14;  // administrator, name-only lookup
		Bytes who = Bytes{role, std::uint8_t(user.size())} + text(user);
		r = send(0x12, Bytes{0x02, 0, 0, 0} + le32(sid) + rm + Bytes{role, 0, 0, std::uint8_t(user.size())} + text(user));
		if (r[1] != status_ok) return r[1];
		rc.assign(r.begin() + 8, r.begin() + 24);
		Bytes guid(r.begin() + 24, r.begin() + 40), key = text(password);
		key.resize(20);
		// A wrong password shows here (ipmitool gives up at this point).
		if (Bytes(r.begin() + 40, r.end()) != su.mac(key, le32(id) + le32(sid) + rm + rc + guid + who)) return status_invalid_integrity;
		r = send(0x14, Bytes{0x03, 0, 0, 0} + le32(sid) + su.mac(key, rc + le32(id) + who));
		if (r[1] != status_ok) return r[1];
		Bytes sik = su.mac(key, rm + rc + who);
		Bytes check = su.mac(sik, rm + le32(sid) + guid);
		check.resize(su.rakp4_len);
		CHECK(Bytes(r.begin() + 8, r.end()) == check, "RAKP 4 check value");
		k1 = su.mac(sik, Bytes(20, 1));
		k2 = su.mac(sik, Bytes(20, 2));
		return status_ok;
	}
	// A payload (0: IPMI message, 1: Serial over LAN) encrypted and signed, and one taken apart.
	Bytes seal(std::uint8_t type, Bytes plain)
	{
		std::size_t pad = (16 - (plain.size() + 1) % 16) % 16;
		for (std::size_t i = 1; i <= pad; i++) plain.push_back(std::uint8_t(i));
		plain.push_back(std::uint8_t(pad));
		Bytes iv(16), key16(k2.begin(), k2.begin() + 16);
		RAND_bytes(iv.data(), 16);
		Bytes pkt = rmcp(0xC0 | type, sid, ++seq, iv + aes_cbc(key16, iv, plain, true));
		pkt.erase(pkt.begin(), pkt.begin() + 4);
		std::size_t integrity_pad = (4 - (pkt.size() + 2) % 4) % 4;
		pkt.insert(pkt.end(), integrity_pad, 0xFF);
		pkt = pkt + Bytes{std::uint8_t(integrity_pad), 0x07};
		Bytes icv = su.mac(k1, pkt);
		pkt = pkt + Bytes(icv.begin(), icv.begin() + long(su.integ_len));
		return last = Bytes{0x06, 0, 0xFF, 0x07} + pkt;
	}
	Bytes open(const Bytes &reply, std::uint8_t type = 0)
	{
		if (reply.size() < 4 + 12 + su.integ_len) return {};
		Bytes p(reply.begin() + 4, reply.end()), key16(k2.begin(), k2.begin() + 16);
		Bytes body(p.begin(), p.end() - long(su.integ_len)), mac = su.mac(k1, body);
		CHECK(Bytes(p.end() - long(su.integ_len), p.end()) == Bytes(mac.begin(), mac.begin() + long(su.integ_len)), "reply integrity");
		CHECK(u32(p, 2) == id && p[1] == (0xC0 | type), "reply to this session");
		std::size_t length = p[10] | p[11] << 8;
		Bytes enc(p.begin() + 12, p.begin() + 12 + long(length));
		Bytes out = aes_cbc(key16, Bytes(enc.begin(), enc.begin() + 16), Bytes(enc.begin() + 16, enc.end()), false);
		return out.resize(out.size() - 1 - out.back()), out;
	}
	// The completion code and data of a command in the session; 0xFF when nothing answers.
	std::pair<std::uint8_t, Bytes> command(std::uint8_t net_fn, std::uint8_t cmd, const Bytes &data = {})
	{
		Bytes msg{0x20, std::uint8_t(net_fn << 2), 0};
		msg[2] = checksum(msg, 0, 2);
		msg = msg + Bytes{0x81, 0x04, cmd} + data;
		msg.push_back(checksum(msg, 3, msg.size()));
		Bytes out = open(s.handle(seal(0, msg), addr));
		if (out.empty()) return {0xFF, {}};
		CHECK(checksum(out, 0, 2) == out[2] && checksum(out, 3, out.size() - 1) == out.back(), "reply checksums");
		return {out[6], Bytes(out.begin() + 7, out.end() - 1)};
	}
	// The answer to a packet of Serial over LAN, and what the server sends on its own.
	Bytes sol(const Bytes &packet) { return open(s.handle(seal(1, packet), addr), 1); }
	Bytes due()
	{
		std::chrono::nanoseconds wait{};
		auto packets = s.due(wait);
		return packets.empty() ? Bytes{} : open(packets[0].second, 1);
	}
};

struct Line : bmc::ipmi::SerialConsole {
	std::function<void(std::string_view)> output;
	std::function<void()> ended;
	std::string typed, refusal;
	bool taking = true, is_open = false;
	int breaks = 0;
	std::string open(std::function<void(std::string_view)> o, std::function<void()> e) override
	{
		if (refusal.empty()) output = o, ended = e, is_open = true;
		return refusal;
	}
	bool write(std::string_view data, bool send_break) override { return taking ? typed += data, breaks += send_break, true : false; }
	void close() override { is_open = false; }
};

struct Readings : bmc::redfish::Sensors {
	bool on = true, fresh = true;
	std::vector<bmc::redfish::Reading> list;
	void readings(std::vector<bmc::redfish::Reading> &out, bool &f, bool &o) override { out = fresh ? list : decltype(list){}, f = fresh, o = on; }
};

void ipmi_tests()
{
	auto server = [](Board &board) {
		auto s = std::make_unique<bmc::ipmi::Server>();
		s->username = "admin", s->password = "correct-horse";
		std::memcpy(s->guid.data(), "0123456789abcdef", 16);
		s->power = power_of(board);
		return s;
	};
	for (const Suite &su : suites) {
		Board board;
		auto s = server(board);
		Console c{*s, su, "admin", "correct-horse"};
		std::string name = "suite " + std::to_string(su.id);
		CHECK(c.login() == status_ok, name + " login");
		CHECK(c.command(0x06, 0x3B, {0x04}).first == 0x00, name + " set privilege");
		auto [cc, data] = c.command(0x00, 0x01);
		CHECK(cc == 0x00 && !data.empty() && (data[0] & 1), name + " chassis status");
		CHECK(c.command(0x00, 0x02, {0x00}).first == 0x00, name + " power down");
		s->drain();
		CHECK(board.presses == std::vector<std::string>{"power"}, name + " pressed");
		CHECK(s->handle(c.last, c.addr).empty(), name + " a replayed packet is dropped");
		CHECK(c.command(0x06, 0x3C, le32(c.sid)).first == 0x00, name + " close session");
		CHECK(c.command(0x00, 0x01).first == 0xFF, name + " a closed session still answers");
	}
	Board board;
	auto s = server(board);
	CHECK(Console(*s, suites[1], "admin", "wrong-password").login() == status_invalid_integrity, "wrong password");
	CHECK(Console(*s, suites[1], "nobody", "correct-horse").login() == status_unauthorized_name, "unknown user");
	Console user{*s, suites[0], "admin", "correct-horse"};
	CHECK(user.login() == status_ok && user.command(0x06, 0x3B, {0x02}).first == 0x00, "lower privilege");
	CHECK(user.command(0x00, 0x02, {0x01}).first == 0xD4, "user-level chassis control");
	s->drain();
	CHECK(board.presses.empty(), "a refused command pressed a button");

	// Only the suites with authentication, integrity and confidentiality are offered (Get Channel Cipher Suites).
	Bytes msg{0x20, 0x06 << 2, 0};
	msg[2] = checksum(msg, 0, 2);
	msg = msg + Bytes{0x81, 0x00, 0x54, 0x0E, 0x00, 0x80};
	msg.push_back(checksum(msg, 3, msg.size()));
	Bytes reply = s->handle(Bytes{0x06, 0, 0xFF, 0x07, 0, 0, 0, 0, 0, 0, 0, 0, 0, std::uint8_t(msg.size())} + msg, "192.0.2.9:40000");
	CHECK(reply.size() > 23 && Bytes(reply.begin() + 22, reply.end() - 1) == Bytes({0xC0, 3, 1, 0x41, 0x81, 0xC0, 17, 3, 0x44, 0x81}), "cipher suites");

	// Failed logins lock out the client, an IPv6 client by its /64, for a minute (RAKP 1 hands out a password hash).
	for (int i = 0; i < 20; i++) Console(*s, suites[0], "admin", "guess").login();
	CHECK(Console(*s, suites[0], "admin", "correct-horse").login() == status_unauthorized_name, "locked out client logged in");
	Board b6;
	auto s6 = server(b6);
	std::int64_t now = 1800000000LL * 1000000000;
	s6->now = [&] { return now; };
	auto rakp1 = [&](const std::string &addr) {
		Console c{*s6, suites[0], "admin", "", addr};
		Bytes r = c.send(0x10, Bytes{1, 4, 0, 0} + le32(1234) + Bytes{0, 0, 0, 8, 1, 0, 0, 0, 1, 0, 0, 8, 1, 0, 0, 0, 2, 0, 0, 8, 1, 0, 0, 0});
		if (r[1] != status_ok) return r[1];
		return c.send(0x12, Bytes{2, 0, 0, 0} + le32(u32(r, 8)) + Bytes(16) + Bytes{0x14, 0, 0, 5} + text("admin"))[1];
	};
	for (int i = 0; i < 20; i++) CHECK(rakp1("[2001:db8:1:2::" + std::to_string(i + 1) + "]:40000") == status_ok, "attempt " + std::to_string(i));
	CHECK(rakp1("[2001:db8:1:2::ffff]:40000") == status_unauthorized_name, "same /64 escaped the lockout");
	CHECK(rakp1("[2001:db8:1:3::1]:40000") == status_ok, "another /64 was blocked");
	now += 60LL * 1000000000 + 1;
	CHECK(rakp1("[2001:db8:1:2::ffff]:40000") == status_ok, "the lockout did not expire");

	// Logins that others leave halfway do not end one in progress, and established sessions have places of their own.
	const Bytes request = Bytes{1, 4, 0, 0} + le32(1234) + Bytes{0, 0, 0, 8, 1, 0, 0, 0, 1, 0, 0, 8, 1, 0, 0, 0, 2, 0, 0, 8, 1, 0, 0, 0};
	auto open = [&](const std::string &addr) {
		now += 1000000;
		return Console{*s6, suites[0], "admin", "", addr}.send(0x10, request);
	};
	auto goes_on = [&](const Bytes &opened, const std::string &addr) {
		return Console{*s6, suites[0], "admin", "", addr}.send(0x12, Bytes{2, 0, 0, 0} + le32(u32(opened, 8)) + Bytes(16) + Bytes{0x14, 0, 0, 5} + text("admin"))[1];
	};
	Bytes mine = open("192.0.2.1:1000");
	for (int i = 0; i < 100; i++) open("192.0.2.66:" + std::to_string(1000 + i));
	CHECK(goes_on(mine, "192.0.2.1:1000") == status_ok, "another client's unfinished logins ended this one");
	Bytes first = open("192.0.2.1:1001");
	for (int i = 0; i < 8; i++) mine = open("192.0.2.1:" + std::to_string(1002 + i));
	CHECK(goes_on(first, "192.0.2.1:1001") != status_ok && goes_on(mine, "192.0.2.1:1009") == status_ok, "a client's oldest unfinished login makes room");
	Board b8;
	auto s8 = server(b8);
	for (int i = 0; i < 8; i++)
		CHECK(Console(*s8, suites[0], "admin", "correct-horse", "192.0.2." + std::to_string(i + 1) + ":1").login() == status_ok, "session " + std::to_string(i));
	CHECK(Console(*s8, suites[0], "admin", "correct-horse", "192.0.2.9:1").login() == 0x01, "a ninth session");
	CHECK(s8->stats().sessions == 8, "the sessions stay");
}

// Serial over LAN: every packet confirmed, repeated until then, nothing lost or doubled; one client at a time.
void sol_tests()
{
	Board board;
	bmc::ipmi::Server s;
	auto line = std::make_shared<Line>();
	std::int64_t now = 1800000000LL * 1000000000;
	const std::int64_t ms = 1000000;
	s.username = "admin", s.password = "correct-horse", s.power = power_of(board), s.now = [&] { return now; };
	const Bytes activate{1, 1, 0xC0, 0, 0, 0}, deactivate{1, 1, 0, 0, 0, 0};
	Console c{s, suites[1], "admin", "correct-horse"}, other{s, suites[0], "admin", "correct-horse", "192.0.2.10:40000"};
	CHECK(c.login() == status_ok && other.login() == status_ok, "logins");
	CHECK(c.command(6, 0x48, activate).first == 0x81, "activated while it is off");
	s.console = line;
	c.command(6, 0x3B, {2});
	CHECK(c.command(6, 0x48, activate).first == 0xD4 && !line->is_open, "activated by a user-level session");
	c.command(6, 0x3B, {4});
	CHECK(c.command(6, 0x48, {1, 1, 0, 0, 0, 0}).first == 0x84, "activated without encryption");
	line->refusal = "taken";
	CHECK(c.command(6, 0x48, activate).first == 0xD5 && s.stats().sol_error == "taken", "a port that is taken");
	line->refusal.clear();
	CHECK(c.command(6, 0x48, activate).first == 0 && line->is_open && c.command(6, 0x48, activate).first == 0, "activate, and once more");
	CHECK(other.command(6, 0x48, activate).first == 0x80, "a second client");
	CHECK(other.sol({1, 0, 0, 0, 'x'}).empty() && line->typed.empty(), "keys of a session without the console");

	CHECK(c.due().empty(), "nothing to send");
	line->output("login: ");
	const Bytes prompt = Bytes{1, 0, 0, 0} + text("login: ");
	CHECK(c.due() == prompt && c.due().empty(), "the host's output, once");
	line->output("more");
	now += 500 * ms;
	CHECK(c.due() == prompt, "repeated while it is not confirmed");
	CHECK(c.sol({0, 1, 3, 0}).empty() && c.due() == Bytes({2, 0, 0, 0}) + text("in: more"), "half of it was taken");
	c.sol({0, 1, 8, 0});
	CHECK(c.due().empty(), "a late confirmation of another packet");
	c.sol({0, 2, 0, 0x40});
	CHECK(c.due().empty(), "sent to a client that asked for a pause");
	now += 500 * ms;
	CHECK(c.due() == Bytes({3, 0, 0, 0}) + text("in: more"), "after the pause");
	c.sol({0, 3, 8, 0});
	line->output(std::string(300 << 10, 'z'));
	CHECK(c.due()[3] == 0x08, "lost output is not told");
	c.sol({0, 4, 251, 0});

	CHECK(c.sol(Bytes{5, 0, 0, 0} + text("root\r")) == Bytes({0, 5, 5, 0}), "typed");
	CHECK(c.sol(Bytes{5, 0, 0, 0} + text("root\r")) == Bytes({0, 5, 5, 0}) && line->typed == "root\r", "typed twice");
	line->taking = false;
	CHECK(c.sol({6, 0, 0, 0x10, 'x'}) == Bytes({0, 6, 0, 0x60}), "the host does not read");
	CHECK(c.sol({6, 0, 0, 0x10, 'x'}) == Bytes({0, 6, 0, 0x60}) && !line->breaks, "nor does it get the break");
	line->taking = true;
	CHECK(c.sol({6, 0, 0, 0x10, 'x'}) == Bytes({0, 6, 1, 0}) && line->typed == "root\rx" && line->breaks == 1, "read again, with one break");
	CHECK(c.sol({6, 0, 0, 0x10, 'x'}) == Bytes({0, 6, 1, 0}) && line->breaks == 1, "the same break again");

	CHECK(other.command(6, 0x49, deactivate).first == 0 && !line->is_open, "ended by another client");
	CHECK(c.due() == Bytes({0, 0, 0, 0x10}) && c.command(6, 1).first == 0xFF, "its client hears of it");
	CHECK(other.command(6, 0x49, deactivate).first == 0x80, "ended twice");
	CHECK(other.command(6, 0x48, activate).first == 0 && line->is_open, "the next client");
	now += 61000 * ms;
	std::chrono::nanoseconds wait{};
	s.due(wait);
	CHECK(!line->is_open && wait.count() < 0, "a client that went away keeps the port");
}

// The sensors as ipmitool reads them: the records with their scales, partial reads, a silent agent.
void sensor_tests()
{
	auto source = std::make_shared<Readings>();
	source->list = {{"a", "Ryzen Core (Tctl/Tdie)", "temperature", "CPU", 61.4, "Core (Tctl/Tdie)"},
	                {"b", "Ryzen Core (Tctl/Tdie)", "temperature", "CPU", -8, "Core (Tctl/Tdie)"},
	                {"c", "Board +12V", "voltage", "SystemBoard", 12.1, "+12V"}, {"d", "Board load", "load", "", 5, "load"},
	                {"e", "Board Fan", "fan", "SystemBoard", 1500, "Fan"}};
	bmc::ipmi::Sensors s;
	s.source = source;
	std::int64_t now = 1800000000LL * 1000000000;
	auto next = [&] { return now += 2000000000; };
	auto record = [&](std::uint8_t id) { return s.command(0x0A, 0x23, {0, 0, id, 0, 0, 0xFF}, now).second; };
	auto value = [&](std::uint8_t number) {
		const Bytes r = record(number), reading = s.command(0x04, 0x2D, {number}, now).second;
		const int raw = r[2 + 20] & 0x80 ? std::int8_t(reading[0]) : reading[0], m = r[2 + 24] | (r[2 + 25] & 0xC0) << 2, e = std::int8_t(r[2 + 29]) >> 4;
		return reading[1] == 0x40 ? raw * m * std::pow(10, e) : -1000;
	};
	auto name = [&](std::uint8_t number) { const Bytes r = record(number); return std::string(r.begin() + 2 + 48, r.end()); };
	CHECK(s.command(0x0A, 0x20, {}, now).second[1] == 4, "the number of records");
	CHECK(value(1) == 61 && value(2) == -8 && std::abs(value(3) - 12.1) < 0.05 && std::abs(value(4) - 1500) < 6, "readings");
	CHECK(name(1) == "CPU Core (Tctl/T" && name(2) == "CPU Core (Tctl 2" && name(3) == "MB +12V", name(2));
	CHECK(record(3)[0] == 4 && record(4)[0] == 0xFF && record(4)[1] == 0xFF && s.command(0x0A, 0x23, {0, 0, 5, 0, 0, 0xFF}, now).first == 0xCB, "the chain");
	const Bytes reservation = s.command(0x0A, 0x22, {}, now).second;
	const Bytes part = s.command(0x0A, 0x23, reservation + Bytes{1, 0, 5, 10}, now).second, whole = record(1);
	CHECK(Bytes(part.begin() + 2, part.end()) == Bytes(whole.begin() + 7, whole.begin() + 17), "a part of a record");
	source->list[4].value = 4000;
	next();
	CHECK(std::abs(value(4) - 4000) < 16 && s.command(0x0A, 0x23, reservation + Bytes{1, 0, 5, 10}, now).first == 0xC5, "a wider scale is a new record");
	source->list.erase(source->list.begin());
	next();
	CHECK(value(1) == -1000 && value(2) == -8, "a sensor that is gone keeps its number");
	source->list = {{"x", "Температура блока питания", "current", "", 0.000001, "Температура блока питания"},
	                {"y", "Температура блока питания", "current", "", 1e-12, "   "}, {"z", "Ток", "voltage", "CPU", 1e12, "Ток"}};
	next();
	CHECK(std::abs(value(5) - 0.000001) < 1e-7 && value(6) == 0 && value(7) > 1e10, "values at the ends of the scale");
	CHECK(name(5) == "Sensor" && name(6) == "Sensor 2" && name(7) == "CPU", "names in another script");
	source->fresh = false;
	next();
	CHECK(value(3) == -1000 && !record(3).empty(), "a silent agent");
	source->on = false;
	next();
	CHECK(s.command(0x0A, 0x20, {}, now).second[1] == 0 && s.command(0x04, 0x2D, {1}, now).first == 0xCB, "sensors off");
}

std::string basic(const std::string &credentials)
{
	std::string out(4 * ((credentials.size() + 2) / 3) + 1, '\0');
	out.resize(EVP_EncodeBlock(reinterpret_cast<unsigned char *>(out.data()), reinterpret_cast<const unsigned char *>(credentials.data()), int(credentials.size())));
	return "Basic " + out;
}

std::string header(const bmc::redfish::Response &w, std::string name)
{
	for (auto &[k, v] : w.headers)
		if (strcasecmp(k.c_str(), name.c_str()) == 0) return v;
	return "";
}

void redfish_tests()
{
	using bmc::redfish::Handler;
	const std::string admin = basic("admin:correct-horse"), system = "/redfish/v1/Systems/1",
	                  sessions = "/redfish/v1/SessionService/Sessions", login = R"({"UserName":"admin","Password":"correct-horse"})";
	auto serve = [](Handler &h, std::string method, std::string path, std::map<std::string, std::string> headers = {}, std::string body = "") {
		if (!body.empty()) headers.emplace("content-type", "application/json");
		return h.serve({std::move(method), std::move(path), std::move(body), "192.0.2.7", std::move(headers)});
	};
	Board board;
	Handler h("admin", "correct-horse", {}, power_of(board));
	CHECK(serve(h, "GET", "/redfish/v1/").status == 200, "the service root is open");
	CHECK(serve(h, "GET", system).status == 401, "unauthenticated system");
	CHECK(serve(h, "GET", system, {{"authorization", basic("admin:wrong")}}).status == 401, "wrong password");
	CHECK(serve(h, "GET", system, {{"authorization", admin}}).status == 200, "Basic");
	auto w = serve(h, "POST", sessions, {}, login);
	std::string token = header(w, "X-Auth-Token"), location = header(w, "Location");
	CHECK(w.status == 201 && !token.empty() && location.starts_with(sessions + "/"), "session login");
	CHECK(serve(h, "GET", "/redfish/v1/Managers/1", {{"x-auth-token", token}}).status == 200, "with the token");
	CHECK(serve(h, "GET", "/redfish/v1/Managers/1", {{"x-auth-token", token + "x"}}).status == 401, "another token");
	CHECK(serve(h, "DELETE", location, {{"x-auth-token", token}}).status == 204, "logout");
	CHECK(serve(h, "GET", "/redfish/v1/Managers/1", {{"x-auth-token", token}}).status == 401, "after logout");

	// A cross-site form cannot drive power actions with cached Basic credentials.
	const std::string reset = system + "/Actions/ComputerSystem.Reset", off = R"({"ResetType":"ForceOff"})";
	auto form = [&](std::map<std::string, std::string> headers) {
		headers.emplace("authorization", admin);
		return h.serve({"POST", reset, off, "192.0.2.7", std::move(headers)}).status;
	};
	CHECK(form({{"content-type", "text/plain"}}) == 415, "text/plain POST");
	CHECK(form({{"content-type", "application/json"}, {"sec-fetch-site", "cross-site"}}) == 403, "cross-site POST");
	CHECK(board.presses.empty(), "refused requests pressed buttons");
	CHECK(form({{"content-type", "application/json; charset=utf-8"}}) == 204 && board.presses.size() == 1, "JSON POST");

	// Five failures lock the client out for a minute, whatever X-Forwarded-For says; it is heard of once.
	Handler l("admin", "correct-horse", {}, power_of(board));
	std::vector<std::string> heard;
	l.on_lockout = [&](const std::string &addr, int, std::chrono::seconds) { heard.push_back(addr); };
	l.on_login = [&](const std::string &user, const std::string &addr) { heard.push_back(user + "@" + addr); };
	serve(l, "GET", system, {{"authorization", admin}});
	serve(l, "GET", system, {{"authorization", admin}});
	for (int i = 0; i < 5; i++)
		serve(l, "GET", system, {{"authorization", basic("admin:guess")}, {"x-forwarded-for", "203.0.113." + std::to_string(i)}});
	CHECK((heard == std::vector<std::string>{"admin@192.0.2.7", "192.0.2.7"}), "heard");
	CHECK(serve(l, "GET", system, {{"authorization", admin}, {"x-forwarded-for", "203.0.113.99"}}).status == 429, "locked out client");
	CHECK(serve(l, "POST", sessions, {}, login).status == 429, "locked out session login");

	// An insertion that takes long becomes a task, whose monitor ends with the answer of the action.
	struct Drive : bmc::redfish::Media {
		std::atomic<int> started{0}, allowed{0};
		std::string medium(bmc::redfish::Medium &) override { return {}; }
		bmc::redfish::MediaError insert(const bmc::redfish::MediaRequest &, std::chrono::milliseconds) override
		{
			for (const int n = ++started; allowed < n;) std::this_thread::sleep_for(std::chrono::milliseconds(1));
			return {false, "not found"};
		}
		bmc::redfish::MediaError eject() override { return {}; }
	};
	auto drive = std::make_shared<Drive>();
	Handler t("admin", "correct-horse", {}, power_of(board));
	const auto tasks = bmc::redfish::make_tasks();
	t.media = drive;
	t.use_tasks(tasks);
	const std::map<std::string, std::string> at_once{{"authorization", admin}, {"prefer", "respond-async, wait=1"}};
	const std::string insert = system + "/VirtualMedia/1/Actions/VirtualMedia.InsertMedia", image = R"({"Image":"http://192.0.2.1/a.iso"})";
	w = serve(t, "POST", insert, at_once, image);
	const std::string monitor = header(w, "Location");
	CHECK(w.status == 202 && serve(t, "GET", monitor).status == 401 && serve(t, "GET", monitor, at_once).status == 202, "accepted");
	CHECK(serve(t, "POST", insert, at_once, image).status == 409, "a second one meanwhile");
	// The settings are saved meanwhile: another handler for the same drive.
	Handler saved("admin", "correct-horse", {}, power_of(board));
	saved.media = drive;
	saved.use_tasks(tasks);
	CHECK(serve(saved, "GET", monitor, at_once).status == 202 && serve(saved, "POST", insert, at_once, image).status == 409, "a save");
	drive->allowed++;
	for (int i = 0; i < 500 && serve(t, "GET", monitor, at_once).status == 202; i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
	CHECK(serve(t, "GET", monitor, at_once).status == 400, "the monitor's end");
	CHECK(serve(t, "GET", "/redfish/v1/TaskService/Tasks/1", at_once).body.contains(R"("TaskState":"Exception")"), "the task");
	// Another account sees nothing of them, whether they were a task already or become one after it.
	const std::string monitors = "/redfish/v1/TaskService/TaskMonitors/", list = "/redfish/v1/TaskService/Tasks";
	saved.answer_within = std::chrono::milliseconds(300);
	auto late = std::async(std::launch::async, [&] { return serve(saved, "POST", insert, {{"authorization", admin}}, image); });
	while (drive->started < 2) std::this_thread::sleep_for(std::chrono::milliseconds(1));
	bmc::redfish::retire_tasks(*tasks);
	Handler next("admin", "correct-horse", {}, power_of(board));
	next.media = drive;
	next.use_tasks(tasks);
	CHECK(serve(next, "GET", monitor, at_once).status == 404, "a task from before the change");
	w = late.get();
	CHECK(w.status == 202 && header(w, "Location") == monitors + "2", "answered after the change");
	for (Handler *h : {&next, &saved})
		CHECK(serve(*h, "GET", monitors + "2", at_once).status == 404 && serve(*h, "GET", list, at_once).body.contains(R"("Members":[])"), "listed after the change");
	CHECK(serve(next, "POST", insert, at_once, image).status == 409, "the drive is still busy");
	drive->allowed++;
	for (int i = 0; i < 500 && (w = serve(next, "POST", insert, at_once, image)).status == 409; i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
	CHECK(header(w, "Location") == monitors + "3" && serve(next, "GET", monitors + "3", at_once).status == 202, "the next account's own");
	CHECK(serve(saved, "GET", monitors + "3", at_once).status == 404, "seen by the account before");
	drive->allowed++;

	// Searches: DMTF's own (python-redfish-library), and what is no search for this service.
	auto search = [](const std::string &st, const char *man = "\"ssdp:discover\"") {
		auto a = bmc::ssdp::answer("M-SEARCH * HTTP/1.1\r\nHost: 239.255.255.250:1900\r\nMan: " + std::string(man) + "\r\nST: " + st + "\r\nMX: 3\r\n\r\n",
		                           {"0-1", "1.15.0", "https", 8443}, "192.0.2.5");
		return a ? a->packets : std::vector<std::string>{};
	};
	const auto found = search("urn:dmtf-org:service:redfish-rest:1");
	CHECK(found.size() == 1 && found[0].contains("\r\nAL: https://192.0.2.5:8443/redfish/v1/\r\n") &&
	      found[0].contains("\r\nUSN: uuid:0-1::urn:dmtf-org:service:redfish-rest:1:15\r\n"), "the DMTF client's search");
	CHECK(search("ssdp:all").size() == 2 && search("upnp:rootdevice").size() == 1, "UPnP searches");
	CHECK(search("urn:schemas-upnp-org:device:MediaServer:1").empty() && search("ssdp:all", "x").empty(), "other searches");
}

} // namespace

int main()
{
	log::set_level("error");
	ipmi_tests();
	sol_tests();
	sensor_tests();
	redfish_tests();
	return finish("bmc");
}
