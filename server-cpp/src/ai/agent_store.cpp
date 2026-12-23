// The agent's files: the model settings (/etc/nkos/zeroclaw.json), the configuration and instructions ZeroClaw
// reads from a chat's directory, and the chats the web page lists (chat.json).

#include "ai/agent_internal.hpp"

#include "ai/files.hpp"
#include "common/log.hpp"
#include "storage/go.hpp"

#include <algorithm>
#include <cerrno>
#include <dirent.h>
#include <filesystem>
#include <mutex>
#include <set>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <thread>
#include <unistd.h>

namespace nkos::ai::agent {

using json::Value;

namespace {

std::mutex chats_mu;  // chat.json read-modify-write
// Chats deleted while their agent still ran: its last messages do not bring them back.
std::set<std::string> deleted_chats;

std::string text_of(const Value *v) { return v && v->is_string() ? v->str : std::string(); }

long long ms_of(WallClock::time_point t) { return std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count(); }
WallClock::time_point time_of(const Value *v)
{
	if (!v || !v->is_number()) return {};
	return WallClock::time_point(std::chrono::milliseconds(static_cast<long long>(v->num)));
}

// ZeroClaw's provider families (crates/zeroclaw-config/src/providers.rs); any other provider is an
// OpenAI-compatible server at its API base ("custom").
const std::set<std::string> &families()
{
	static const std::set<std::string> f = {
	    "anthropic", "moonshot", "qwen", "glm", "minimax", "zai", "doubao", "yi", "hunyuan", "qianfan", "baichuan", "openrouter",
	    "ollama", "gemini", "bedrock", "telnyx", "together", "fireworks", "groq", "mistral", "deepseek", "cohere", "perplexity", "xai",
	    "cerebras", "sambanova", "hyperbolic", "deepinfra", "huggingface", "nvidia", "cloudflare", "lmstudio", "llamacpp", "sglang",
	    "vllm", "litellm", "openai", "github_models", "venice", "novita", "siliconflow", "nebius"};
	return f;
}

// A TOML basic string.
std::string toml(const std::string &s)
{
	std::string out = "\"";
	for (unsigned char c : s) {
		switch (c) {
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\t': out += "\\t"; break;
		case '\r': out += "\\r"; break;
		default:
			if (c < 0x20 || c == 0x7f) {
				char buf[8];
				std::snprintf(buf, sizeof buf, "\\u%04x", c);
				out += buf;
			} else {
				out += static_cast<char>(c);
			}
		}
	}
	return out + "\"";
}

bool has_control(const std::string &s)
{
	return std::any_of(s.begin(), s.end(), [](unsigned char c) { return c < 0x20 || c == 0x7f; });
}

std::string read_text(const std::string &path)
{
	std::string data;
	return read_file(path, data) == 0 ? data : std::string();
}

// Writes path when its content differs. "" or the error.
std::string put(const std::string &path, const std::string &data)
{
	std::string current;
	if (read_file(path, current) == 0 && current == data) return {};
	return save_file(path, data, ".agent-", path);
}

std::string mkdirs(const std::string &dir)
{
	std::error_code ec;
	std::filesystem::create_directories(dir, ec);
	if (ec) return "create " + dir + ": " + ec.message();
	::chmod(dir.c_str(), 0700);
	return {};
}

// The agent's instructions: the NanoKVM's text (shipped with the server), its name.
constexpr const char *instructions_file = "/kvmapp/zeroclaw/instructions.md";
constexpr const char *identity_md =
    "# IDENTITY.md\n\nI am the NanoKVM's AI agent. I operate the computer connected to this NanoKVM through its screen, "
    "keyboard and mouse.\n";
constexpr const char *soul_md =
    "# SOUL.md\n\n- Be practical, accurate and brief.\n- Ask before an action that cannot be undone (deleting data, "
    "shutting down, payments).\n- Never type passwords or secrets unless the user gave them for that purpose.\n";

} // namespace

// --- Model settings ---

Settings load_settings(std::string &error)
{
	Settings s;
	std::string data;
	int e = read_file(settings_file, data);
	if (e == ENOENT) return s;
	if (e != 0) {
		error = "open " + settings_file + ": " + errno_text(e);
		return s;
	}
	Value v;
	if (json::parse(data, v) || !v.is_object()) {
		error = settings_file + " is not valid JSON";
		return s;
	}
	s.model = text_of(v.get("model"));
	s.api_base = text_of(v.get("api_base"));
	s.api_key = text_of(v.get("api_key"));
	return s;
}

std::string save_settings(const Settings &s)
{
	Value v = Value::object();
	v.set("model", Value::string(s.model));
	v.set("api_base", Value::string(s.api_base));
	v.set("api_key", Value::string(s.api_key));
	return save_file(settings_file, json::marshal_indent(v) + "\n", ".zeroclaw-", "agent settings");
}

bool keyless_provider(const std::string &provider)
{
	static const std::set<std::string> local = {"ollama", "lmstudio", "vllm", "llamacpp", "sglang"};
	return local.count(json::to_lower(json::trim_space(provider))) > 0;
}

std::optional<Provider> provider_of(const Settings &s, std::string &error)
{
	std::string model = json::trim_space(s.model);
	auto slash = model.find('/');
	if (slash == std::string::npos || slash == 0 || slash + 1 == model.size()) {
		error = "model must be provider/model";
		return std::nullopt;
	}
	std::string provider = json::to_lower(json::trim_space(model.substr(0, slash)));
	std::replace(provider.begin(), provider.end(), '-', '_');
	if (provider.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos) {
		error = "invalid provider: " + provider;
		return std::nullopt;
	}
	// Families that need more than a model, a URI and a key (Azure: resource and deployment; Bedrock: a region and
	// AWS credentials): the form cannot configure them.
	if (provider == "azure" || provider == "azure_openai" || provider == "bedrock") {
		error = "provider " + provider + " needs settings this form does not offer (use an OpenAI-compatible endpoint)";
		return std::nullopt;
	}
	Provider p;
	p.model = json::trim_space(model.substr(slash + 1));
	std::string base = json::trim_space(s.api_base);
	if (has_control(p.model) || has_control(base)) {
		error = "model and API base must not contain control characters";
		return std::nullopt;
	}
	if (!base.empty() && url_origin(base).empty()) {
		error = "API base must be an http or https URL";
		return std::nullopt;
	}
	if (families().count(provider)) {
		p.family = provider;
	} else {
		if (base.empty()) {
			error = "provider " + provider + " needs an API base (an OpenAI-compatible server)";
			return std::nullopt;
		}
		p.family = "custom";
	}
	while (!base.empty() && base.back() == '/') base.pop_back();
	// ZeroClaw's Anthropic provider appends /v1/messages itself.
	if (p.family == "anthropic" && base.size() >= 3 && base.compare(base.size() - 3, 3, "/v1") == 0) base.resize(base.size() - 3);
	p.uri = base;
	return p;
}

bool model_configured(const Settings &s)
{
	std::string error;
	auto p = provider_of(s, error);
	if (!p) return false;
	std::string provider = s.model.substr(0, s.model.find('/'));
	return !json::trim_space(s.api_key).empty() || keyless_provider(provider);
}

std::string url_origin(const std::string &raw)
{
	auto u = storage::go::parse_url(json::trim_space(raw));
	if (!u) return {};
	std::string scheme = json::to_lower(u->scheme), host = json::to_lower(u->hostname()), port = u->port();
	if ((scheme != "http" && scheme != "https") || host.empty()) return {};
	if (port.empty()) port = scheme == "https" ? "443" : "80";
	return scheme + "://" + host + ":" + port;
}

// --- The agent's files of a chat ---

bool valid_chat_id(const std::string &id)
{
	if (id.size() < 8 || id.size() > 64) return false;
	return id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") == std::string::npos;
}

std::string chat_dir(const std::string &id) { return chats_dir + "/" + id; }

std::string prepare_agent(const std::string &chat_id, const Settings &s, std::vector<std::string> &env)
{
	if (!valid_chat_id(chat_id)) return "invalid chat id";
	std::string error;
	auto p = provider_of(s, error);
	if (!p) return error;
	std::string token;
	if (!internal_token(token, error)) return error;
	std::string dir = chat_dir(chat_id);
	if (auto e = mkdirs(dir); !e.empty()) return e;
	// Every tool of the catalogue, by ZeroClaw's name for it. Which of them the agent may use is the server's to
	// say, per call (ai/tools.hpp): this list only keeps ZeroClaw from asking about tools of ours.
	std::string names = "[";
	for (const auto &info : tools::catalogue()) names += std::string(names.size() > 1 ? ", " : "") + "\"nanokvm__" + info.name + "\"";
	names += "]";
	std::string config = "schema_version = 4\n\n[tools]\noptional = []\n\n";
	config += "[[mcp.servers]]\nname = \"nanokvm\"\ntransport = \"http\"\nurl = " +
	          toml("http://127.0.0.1:" + std::to_string(platform().http_port) + "/api/agent/mcp") + "\nheaders = { " +
	          toml(session_header) + " = " + toml(chat_id) + ", " + toml(internal_token_header) + " = " + toml(token) + " }\n\n";
	config += "[mcp_bundles.kvm]\nservers = [\"nanokvm\"]\n\n";
	config += "[runtime_profiles.kvm]\nagentic = true\nmax_tool_iterations = 50\nmax_actions_per_hour = 100000\n\n";
	config += "[risk_profiles.nanokvm]\nlevel = \"supervised\"\nallowed_tools = " + names + "\nauto_approve = " + names +
	          "\nallowed_commands = []\nworkspace_only = true\nblock_high_risk_commands = true\n\n";
	config += "[agents.kvm]\nenabled = true\nmodel_provider = " + toml(p->family + ".main") +
	          "\nrisk_profile = \"nanokvm\"\nruntime_profile = \"kvm\"\nmcp_bundles = [\"kvm\"]\nacp_enable_mcp = true\n\n";
	config += "[providers.models." + p->family + ".main]\nmodel = " + toml(p->model) + "\n";
	if (!p->uri.empty()) config += "uri = " + toml(p->uri) + "\n";
	// OpenAI's own API through Responses: its current models refuse function tools with a reasoning effort on
	// Chat Completions, which ZeroClaw uses unless told otherwise. Another server under the openai name may only
	// speak Chat Completions.
	if (p->family == "openai" && p->uri.empty()) config += "wire_api = \"responses\"\n";
	if (auto e = put(dir + "/config.toml", config); !e.empty()) return e;
	// The agent's instructions in its workspace (ZeroClaw's agents/<alias>/workspace).
	std::string workspace = dir + "/agents/kvm/workspace";
	if (auto e = mkdirs(workspace); !e.empty()) return e;
	std::string agents = read_text(instructions_file);
	if (auto e = put(workspace + "/AGENTS.md", agents); !e.empty()) return e;
	if (auto e = put(workspace + "/IDENTITY.md", identity_md); !e.empty()) return e;
	if (auto e = put(workspace + "/SOUL.md", soul_md); !e.empty()) return e;
	env.clear();
	env.push_back("ZEROCLAW_CONFIG_DIR=" + dir);
	env.push_back("HOME=" + dir);
	// The key only in the environment: ZeroClaw never writes an environment override back to config.toml.
	if (!json::trim_space(s.api_key).empty())
		env.push_back("ZEROCLAW_providers__models__" + p->family + "__main__api_key=" + json::trim_space(s.api_key));
	return {};
}

void unprepare_agent(const std::string &chat_id)
{
	if (!valid_chat_id(chat_id)) return;
	std::error_code ec;
	if (chat_deleted(chat_id)) {
		std::filesystem::remove_all(chat_dir(chat_id), ec);
		return;
	}
	::unlink((chat_dir(chat_id) + "/config.toml").c_str());
	// ZeroClaw keeps each picture an MCP tool returned (the screenshots, about 70 KB each).
	std::filesystem::remove_all(chat_dir(chat_id) + "/agents/kvm/workspace/uploads", ec);
}

// --- Chats ---

namespace {

std::optional<Chat> load_chat_locked(const std::string &id, std::string &error)
{
	if (!valid_chat_id(id)) {
		error = "invalid chat id";
		return std::nullopt;
	}
	std::string data;
	int e = read_file(chat_dir(id) + "/chat.json", data);
	if (e == ENOENT) return std::nullopt;
	if (e != 0) {
		error = "open chat " + id + ": " + errno_text(e);
		return std::nullopt;
	}
	Value v;
	if (json::parse(data, v) || !v.is_object()) {
		error = "chat " + id + " is not valid JSON";
		return std::nullopt;
	}
	Chat c;
	c.id = id;
	c.title = text_of(v.get("title"));
	c.acp_session = text_of(v.get("acp_session"));
	c.created = time_of(v.get("created"));
	c.updated = time_of(v.get("updated"));
	if (const Value *list = v.get("messages"); list && list->is_array())
		for (const auto &m : list->arr)
			if (m.is_object()) c.messages.push_back({text_of(m.get("role")), text_of(m.get("content"))});
	return c;
}

std::string save_chat_locked(const Chat &c)
{
	if (!valid_chat_id(c.id)) return "invalid chat id";
	if (auto e = mkdirs(chat_dir(c.id)); !e.empty()) return e;
	Value v = Value::object();
	v.set("title", Value::string(c.title));
	v.set("acp_session", Value::string(c.acp_session));
	v.set("created", Value::number(static_cast<double>(ms_of(c.created))));
	v.set("updated", Value::number(static_cast<double>(ms_of(c.updated))));
	Value list = Value::array();
	for (const auto &m : c.messages) {
		Value item = Value::object();
		item.set("role", Value::string(m.role));
		item.set("content", Value::string(m.content));
		list.arr.push_back(item);
	}
	v.set("messages", list);
	return save_file(chat_dir(c.id) + "/chat.json", json::marshal(v, false), ".chat-", "chat");
}

std::string title_of(const std::string &text)
{
	std::string t = json::trim_space(text);
	if (auto nl = t.find('\n'); nl != std::string::npos) t.resize(nl);
	auto runes = json::runes(t);
	if (runes.size() > 60) {
		runes.resize(60);
		return json::utf8(runes) + "…";
	}
	return t;
}

Chat new_chat(const std::string &id)
{
	Chat c;
	c.id = id;
	c.created = c.updated = WallClock::now();
	return c;
}

} // namespace

std::optional<Chat> load_chat(const std::string &id, std::string &error)
{
	std::lock_guard lock(chats_mu);
	return load_chat_locked(id, error);
}

std::string save_chat(const Chat &c)
{
	std::lock_guard lock(chats_mu);
	return save_chat_locked(c);
}

ChatAppend chat_append(const std::string &id, const std::string &role, const std::string &content, std::string *failure)
{
	if (json::trim_space(content).empty()) return ChatAppend::skipped;
	std::lock_guard lock(chats_mu);
	if (deleted_chats.count(id)) return ChatAppend::skipped;
	std::string error;
	auto c = load_chat_locked(id, error);
	if (!error.empty()) {
		log::warn("agent chat {}: {}", id, error);
		return ChatAppend::skipped;
	}
	bool created = !c;
	if (!c) c = new_chat(id);
	if (c->title.empty() && role == "user") c->title = title_of(content);
	c->messages.push_back({role, content});
	c->updated = WallClock::now();
	if (auto e = save_chat_locked(*c); !e.empty()) {
		log::warn("agent chat {}: {}", id, e);
		if (!created) return ChatAppend::appended;
		// Nothing of a chat that was never saved stays; a directory with the agent's files in it does.
		std::error_code ec;
		std::filesystem::remove(chat_dir(id), ec);
		if (failure) *failure = e;
		return ChatAppend::failed;
	}
	return created ? ChatAppend::created : ChatAppend::appended;
}

void chat_set_acp_session(const std::string &id, const std::string &acp_session)
{
	std::lock_guard lock(chats_mu);
	if (deleted_chats.count(id)) return;
	std::string error;
	auto c = load_chat_locked(id, error);
	if (!error.empty()) return;
	if (!c) c = new_chat(id);
	c->acp_session = acp_session;
	if (auto e = save_chat_locked(*c); !e.empty()) log::warn("agent chat {}: {}", id, e);
}

std::vector<ChatSummary> list_chats(std::string &error)
{
	std::vector<ChatSummary> out;
	DIR *d = ::opendir(chats_dir.c_str());
	if (!d) {
		if (errno != ENOENT) error = "open " + chats_dir + ": " + errno_text(errno);
		return out;
	}
	std::vector<std::string> ids;
	while (struct dirent *ent = ::readdir(d))
		if (valid_chat_id(ent->d_name)) ids.push_back(ent->d_name);
	::closedir(d);
	for (const auto &id : ids) {
		std::string e;
		std::optional<Chat> c;
		{
			std::lock_guard lock(chats_mu);
			if (deleted_chats.count(id)) continue;
			c = load_chat_locked(id, e);
		}
		if (!c || c->messages.empty()) continue;
		// One chat's messages at a time: only its summary stays.
		ChatSummary sum{c->id, c->title, {}, c->messages.size(), c->created, c->updated};
		for (auto it = c->messages.rbegin(); it != c->messages.rend() && sum.preview.empty(); ++it) sum.preview = json::trim_space(it->content);
		auto runes = json::runes(sum.preview);
		if (runes.size() > 120) {
			runes.resize(120);
			sum.preview = json::utf8(runes) + "…";
		}
		out.push_back(std::move(sum));
	}
	std::sort(out.begin(), out.end(), [](const ChatSummary &a, const ChatSummary &b) { return a.updated > b.updated; });
	return out;
}

std::vector<std::string> chats_over_limits(const std::function<bool(const std::string &)> &in_use)
{
	struct Entry {
		std::string id;
		WallClock::time_point used{};
		std::uint64_t bytes = 0;
		bool chat = false;
	};
	std::vector<Entry> all;
	DIR *d = ::opendir(chats_dir.c_str());
	if (!d) return {};
	std::vector<std::string> ids;
	while (struct dirent *ent = ::readdir(d))
		if (valid_chat_id(ent->d_name)) ids.push_back(ent->d_name);
	::closedir(d);
	for (const auto &id : ids) {
		Entry entry{id};
		{
			std::lock_guard lock(chats_mu);
			if (deleted_chats.count(id)) continue;
			std::string e;
			if (auto c = load_chat_locked(id, e)) entry.used = c->updated, entry.chat = true;
		}
		std::error_code ec;
		// A directory without a readable chat (the agent's files only): as old as its last change.
		if (!entry.chat) {
			struct stat st{};
			if (::stat(chat_dir(id).c_str(), &st) == 0) entry.used = WallClock::from_time_t(st.st_mtime);
		}
		for (std::filesystem::recursive_directory_iterator it(chat_dir(id), std::filesystem::directory_options::skip_permission_denied, ec), end;
		     !ec && it != end; it.increment(ec)) {
			std::error_code file_error;
			if (it->is_regular_file(file_error) && !file_error) {
				auto size = it->file_size(file_error);
				if (!file_error) entry.bytes += size;
			}
		}
		all.push_back(std::move(entry));
	}
	if (all.empty()) return {};
	std::sort(all.begin(), all.end(), [](const Entry &a, const Entry &b) { return a.used < b.used; });
	std::size_t count = 0;
	std::uint64_t bytes = 0;
	for (const auto &entry : all) count += entry.chat, bytes += entry.bytes;
	std::vector<std::string> out;
	auto now = WallClock::now();
	// The last one is the newest: it stays.
	for (std::size_t i = 0; i + 1 < all.size(); i++) {
		const Entry &entry = all[i];
		bool over = count > chat_limits.count || bytes > chat_limits.bytes || now - entry.used > chat_limits.age;
		if (!over || in_use(entry.id)) continue;
		out.push_back(entry.id);
		count -= entry.chat;
		bytes -= entry.bytes;
	}
	return out;
}

std::string chat_space_error()
{
	struct statvfs space{};
	std::error_code ec;
	std::filesystem::create_directories(chats_dir, ec);
	if (::statvfs(chats_dir.c_str(), &space) != 0) return {};
	std::uint64_t free_bytes = static_cast<std::uint64_t>(space.f_bavail) * space.f_frsize;
	if (free_bytes >= chat_limits.reserve) return {};
	return "the device is short of storage space: delete old chats or other files before starting a new chat";
}

void mark_chat_deleted(const std::string &id)
{
	std::lock_guard lock(chats_mu);
	deleted_chats.insert(id);
}

bool chat_deleted(const std::string &id)
{
	std::lock_guard lock(chats_mu);
	return deleted_chats.count(id) > 0;
}

std::string remove_chat(const std::string &id)
{
	if (!valid_chat_id(id)) return "invalid chat id";
	std::lock_guard lock(chats_mu);
	deleted_chats.insert(id);
	std::error_code ec;
	std::filesystem::remove_all(chat_dir(id), ec);
	if (ec) return "remove chat " + id + ": " + ec.message();
	return {};
}

} // namespace nkos::ai::agent
