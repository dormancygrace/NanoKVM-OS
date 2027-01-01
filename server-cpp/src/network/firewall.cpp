#include "network/internal.hpp"
#include "network/firewall_services.hpp"

#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "http/router.hpp"
#include "system/computer_log.hpp"

#include <glaze/glaze.hpp>
#include <net/if.h>

namespace nkos::network {
namespace {

constexpr char recovery_marker[] = "/boot/firewall.disable";
constexpr size_t max_config = 64 * 1024;
constexpr size_t max_rules = 128;

struct FilterRule {
	std::string chain, action, protocol, source, destination, interface;
	int port = 0;
	bool enabled = true;
};

struct Filter {
	bool enabled = false;
	std::vector<FilterRule> rules;
	std::vector<std::string> serviceSources;
};

constexpr auto service_interval = std::chrono::seconds(3);
constexpr auto service_lease = std::chrono::seconds(10);
using Clock = std::chrono::steady_clock;
std::mutex services_mu;
bool live = false;
std::vector<std::string> live_sources;
std::vector<FirewallListener> installed_services;
Clock::time_point service_expiry;
bool service_error = false;

// Render only canonical addresses and a fixed vocabulary. User input never
// becomes an nftables statement, expression or glob.
bool address(std::string &rule, const std::string &value, const char *field, int &family)
{
	if (value.empty()) return true;
	std::string canonical;
	int kind;
	if (auto prefix = parse_prefix(value)) {
		kind = prefix->addr.kind;
		canonical = prefix->masked().str();
	} else if (auto addr = parse_addr(value); addr && addr->zone.empty()) {
		kind = addr->kind;
		canonical = addr->str();
	} else {
		return false;
	}
	if (family && family != kind) return false;
	family = kind;
	rule += (family == 4 ? "ip " : "ip6 ") + std::string(field) + " " + canonical + " ";
	return true;
}

std::optional<std::string> render(const Filter &config, std::string &error)
{
	if (config.serviceSources.size() > 16) {
		error = "At most 16 automatic service source addresses are supported.";
		return std::nullopt;
	}
	for (const auto &source : config.serviceSources) {
		std::string term;
		int family = 0;
		if (source.empty() || !address(term, source, "saddr", family)) {
			error = "Invalid automatic service source address or CIDR.";
			return std::nullopt;
		}
	}
	if (config.rules.size() > max_rules) {
		error = "At most 128 filter rules are supported.";
		return std::nullopt;
	}
	std::string input, output, forward;
	for (size_t i = 0; i < config.rules.size(); ++i) {
		const auto &rule = config.rules[i];
		std::string *chain = rule.chain == "input" ? &input : rule.chain == "forward" ? &forward :
		                     rule.chain == "output" ? &output : nullptr;
		int family = 0;
		std::string match;
		if (!rule.interface.empty()) {
			if (rule.interface.size() >= IFNAMSIZ ||
			    rule.interface.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-") !=
			        std::string::npos) {
				error = "Invalid interface name in rule " + std::to_string(i + 1) + ".";
				return std::nullopt;
			}
			match = (chain == &output ? "oifname \"" : "iifname \"") + rule.interface + "\" ";
		}
		if (!chain || (rule.action != "accept" && rule.action != "drop") ||
		    (rule.protocol != "any" && rule.protocol != "tcp" && rule.protocol != "udp") ||
		    rule.port < 0 || rule.port > 65535 || (rule.port && rule.protocol == "any") ||
		    !address(match, rule.source, "saddr", family) || !address(match, rule.destination, "daddr", family)) {
			error = "Invalid fields in filter rule " + std::to_string(i + 1) + ".";
			return std::nullopt;
		}
		if (rule.port) match += rule.protocol + " dport " + std::to_string(rule.port) + " ";
		else if (rule.protocol != "any") match += "meta l4proto " + rule.protocol + " ";
		if (rule.enabled) *chain += match + "counter " + rule.action + "\n";
	}

	std::string script = "add table inet nkos_fw\ndelete table inet nkos_fw\n";
	if (!config.enabled) return script;
	// Filter original-direction packets even on pooled browser connections.
	// The trial probe must traverse the same user rules as a fresh connection.
	const std::string state = "ct state invalid drop\nct state related accept\nct state established ct direction reply accept\n";
	const std::string icmp =
	    "icmp type { destination-unreachable, time-exceeded, parameter-problem } accept\n"
	    "icmpv6 type { destination-unreachable, packet-too-big, time-exceeded, parameter-problem } accept\n"
	    "ip6 hoplimit 255 icmpv6 type { nd-router-solicit, nd-router-advert, nd-neighbor-solicit, nd-neighbor-advert } accept\n";
	const std::string dhcp =
	    "meta nfproto ipv4 udp sport 67 udp dport 68 accept\n"
	    "meta nfproto ipv4 udp sport 68 udp dport 67 accept\n"
	    "meta nfproto ipv6 udp sport 547 udp dport 546 accept\n"
	    "meta nfproto ipv6 udp sport 546 udp dport 547 accept\n";
	return script + "table inet nkos_fw {\n"
	       "set service_ports { type inet_proto . inet_service; flags timeout; }\n"
	       "chain services {}\n"
	       "chain input {\ntype filter hook input priority 0; policy drop;\niifname \"lo\" accept\n" +
	       state + icmp + dhcp + input + "jump services\n}\n"
	       "chain forward {\ntype filter hook forward priority 0; policy drop;\n" +
	       state + forward + "}\n"
	       "chain output {\ntype filter hook output priority 0; policy accept;\noifname \"lo\" accept\n" +
	       state + icmp + dhcp + output + "}\n}\n";
}

Error nft(const std::string &commands, bool check_only)
{
	std::vector<std::string> args{"/usr/sbin/nft"};
	if (check_only) args.emplace_back("-c");
	args.insert(args.end(), {"-f", "-"});
	auto result = process::run(args, {.timeout = std::chrono::seconds(5), .input = commands});
	if (result.ok()) return {};
	log::error("firewall nftables {} failed: {} {}", check_only ? "check" : "load", result.error, result.output);
	return make_error(check_only ? "nftables rejected the filter. See the system log." :
	                               "nftables could not load the filter. See the system log.");
}

Error install_filter(const Filter &config, const std::string &commands)
{
	std::lock_guard lock(services_mu);
	if (auto err = nft(commands, false)) return err;
	live = config.enabled;
	live_sources = config.enabled ? config.serviceSources : std::vector<std::string>{};
	installed_services.clear();
	service_expiry = {};
	service_error = false;
	return {};
}

void refresh_services()
{
	std::lock_guard lock(services_mu);
	if (!live || (live_sources.empty() && installed_services.empty() && system::computer_log::access().port == 0)) return;
	auto discovered = firewall_listeners();

	std::string rules = "flush chain inet nkos_fw services\n";
	std::set<std::pair<std::string, int>> allowed_ports;
	std::vector<FirewallListener> applied;
	for (const auto &entry : discovered.value_or(std::vector<FirewallListener>{})) {
		bool allowed = false;
		for (const auto &source : entry.sources.empty() ? live_sources : entry.sources) {
			std::string match;
			int family = 0;
			if (source == "usb0") match = "iifname \"usb0\" meta nfproto ipv4 ", family = 4;
			else if (!address(match, source, "saddr", family)) continue;
			if (family != entry.family || !address(match, entry.destination, "daddr", family)) continue;
			rules += "add rule inet nkos_fw services " + match + entry.protocol + " dport " +
			            std::to_string(entry.port) + " meta l4proto . th dport @service_ports counter accept comment " +
			            quote(entry.service) + "\n";
			allowed = true;
		}
		if (allowed) {
			allowed_ports.emplace(entry.protocol, entry.port);
			applied.push_back(entry);
		}
	}
	std::string commands = "flush set inet nkos_fw service_ports\n";
	for (const auto &[protocol, port] : allowed_ports)
		commands += "add element inet nkos_fw service_ports { " + protocol + " . " +
		            std::to_string(port) + " timeout " + std::to_string(service_lease.count()) + "s }\n";

	if (applied.empty() && installed_services.empty()) {
		service_error = !discovered;
		return;
	}
	if (applied != installed_services) commands += rules;
	auto err = nft(commands, false);
	service_error = !!err || !discovered;
	if (!err) {
		installed_services = std::move(applied);
		service_expiry = Clock::now() + service_lease;
	}
}

std::optional<Filter> load(Error &err)
{
	auto saved = read_file(paths.firewall_file, &err);
	if (err.not_exist()) {
		err = {};
		return Filter{};
	}
	if (!saved) return std::nullopt;
	Filter config;
	if (saved->size() > max_config || glz::read_json(config, *saved)) {
		err = make_error("Invalid saved firewall configuration.");
		return std::nullopt;
	}
	return config;
}

void reply(http::Response &out, int code, const std::string &message, const std::string &data = "null")
{
	out.json(200, "{\"code\":" + std::to_string(code) + ",\"msg\":" + quote(message) + ",\"data\":" + data + "}");
}

} // namespace

Error reload_firewall()
{
	Error error;
	const bool disabled = exists(recovery_marker);
	auto config = disabled ? std::optional<Filter>(Filter{}) : load(error);
	if (!config) return error;
	std::string reason;
	auto commands = render(*config, reason);
	if (!commands) return make_error(reason);
	if (auto err = nft(*commands, true)) return err;
	return install_filter(*config, *commands);
}

void start_firewall()
{
	if (!exists(paths.firewall_file) && !exists(recovery_marker)) return;
	if (auto err = reload_firewall()) log::error("firewall startup failed: {}", err.text);
}

void watch_firewall_services()
{
	loop::blocking([] {
		refresh_services();
		loop::post([] {
			if (!loop::stopping()) loop::after(service_interval, watch_firewall_services);
		});
	});
}

void add_firewall_routes(http::Router &router)
{
	router.add("GET", "/api/network/firewall/services", auth::guarded([](http::Request &req, http::Response &out) {
		http::defer(req, out, [](http::Response &res) {
			std::lock_guard lock(services_mu);
			std::string rules;
			if (Clock::now() < service_expiry && glz::write_json(installed_services, rules))
				return reply(res, -1, "Cannot read automatic rules.");
			reply(res, 0, "", "{\"rules\":" + (rules.empty() ? "[]" : rules) +
			      ",\"sources\":" + json_strings(live_sources, false) +
			      ",\"failed\":" + (service_error ? "true}" : "false}"));
		});
	}, auth::Guard{{"admin"}}));

	router.add("GET", "/api/network/firewall/active", auth::guarded([](http::Request &req, http::Response &out) {
		http::defer(req, out, [](http::Response &res) {
			constexpr auto timeout = std::chrono::seconds(2);
			auto rules = process::run({"/usr/sbin/nft", "-n", "list", "table", "inet", "nkos_fw"}, {.timeout = timeout});
			if (rules.ok() && rules.output.size() <= max_config)
				return reply(res, 0, "", "{\"rules\":" + quote(rules.output) + "}");

			// Distinguish an unloaded filter from nftables failing to answer.
			if (!rules.ok() && !rules.timed_out) {
				auto tables = process::run({"/usr/sbin/nft", "-n", "list", "tables", "inet"}, {.timeout = timeout});
				if (tables.ok() && ("\n" + tables.output + "\n").find("\ntable inet nkos_fw\n") == std::string::npos)
					return reply(res, 0, "", R"({"rules":null})");
			}
			reply(res, -1, "Cannot read active firewall rules.");
		});
	}, auth::Guard{{"admin"}}));

	router.add("GET", "/api/network/firewall", auth::guarded([](http::Request &req, http::Response &out) {
		http::defer(req, out, [peer = req.peer, port = local_port(req)](http::Response &res) {
			Error err;
			auto config = load(err);
			if (!config) return reply(res, -1, err.text);
			std::string json;
			if (glz::write_json(*config, json)) return reply(res, -1, "Cannot read the firewall settings.");
			std::string management = "null";
			auto addr = parse_addr(peer);
			if (addr && port && !addr->unmap().loopback() && !addr->unspecified() && addr->zone.empty()) {
				management = "{\"source\":" + quote(addr->unmap().str()) + ",\"port\":" + std::to_string(port) + "}";
			}
			reply(res, 0, "", "{\"config\":" + json + ",\"peer\":" + quote(peer) + ",\"management\":" + management +
			      ",\"recovery\":" + (exists(recovery_marker) ? "true}" : "false}"));
		});
	}, auth::Guard{{"admin"}}));

	router.add("POST", "/api/network/firewall", auth::guarded([](http::Request &req, http::Response &out) {
		Filter config;
		if (req.body.size() > max_config || glz::read_json(config, req.body))
			return reply(out, -1, "Invalid firewall configuration.");
		http::defer(req, out, [config = std::move(config)](http::Response &res) {
			if (exists(recovery_marker)) return reply(res, -1, "Remove /boot/firewall.disable before applying rules.");
			std::string reason;
			auto commands = render(config, reason);
			if (!commands) return reply(res, -1, reason);
			if (auto err = nft(*commands, true)) return reply(res, -1, err.text);
			std::string saved;
			if (glz::write_json(config, saved)) return reply(res, -1, "Cannot save the firewall settings.");
			Error err;
			auto trial = begin_trial("firewall", {paths.firewall_file}, err,
			    [config = std::move(config), commands = std::move(*commands), saved = std::move(saved)] {
				    if (exists(recovery_marker)) return make_error("Firewall disabled by /boot/firewall.disable.");
				    if (auto err = atomicfile_write(paths.firewall_file, saved, 0600)) return err;
				    return install_filter(config, commands);
			    });
			if (!trial) return reply(res, -1, err.text);
			trial_start(trial);
			reply(res, 0, "", "{\"trial\":" + trial_info_json(trial, {}) + "}");
		});
	}, auth::Guard{{"admin"}, true}));

	// The browser receives the trial token before any packet can be dropped.
	router.add("POST", "/api/network/firewall/apply", auth::guarded([](http::Request &req, http::Response &out) {
		if (req.body.size() != 32)
			return reply(out, -1, "Invalid firewall trial token.");
		http::defer(req, out, [token = req.body](http::Response &res) {
			auto err = apply_firewall_trial(token);
			reply(res, err ? -1 : 0, err.text);
		});
	}, auth::Guard{{"admin"}, true}));
}

} // namespace nkos::network
