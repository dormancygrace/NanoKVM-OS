#include "http/multipart.hpp"

#include "common/path.hpp"

#include <multipart_parser.h>

#include <algorithm>
#include <cctype>
#include <utility>

namespace nkos::http {
namespace {

std::string_view trim(std::string_view value)
{
	while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.remove_prefix(1);
	while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.remove_suffix(1);
	return value;
}

bool iequal(std::string_view a, std::string_view b)
{
	return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

std::optional<std::string> parameter(std::string_view value, std::string_view key)
{
	auto next = value.find(';');
	while (next != std::string_view::npos) {
		value = trim(value.substr(next + 1));
		auto stop = value.find_first_of("=;");
		if (stop == std::string_view::npos) break;
		if (value[stop] != '=') {
			next = stop;
			continue;
		}
		auto name = trim(value.substr(0, stop));
		value = trim(value.substr(stop + 1));
		std::string out;
		if (value.starts_with('"')) {
			std::size_t i = 1;
			for (; i < value.size() && value[i] != '"'; ++i) {
				if (value[i] == '\\' && i + 1 < value.size()) ++i;
				out += value[i];
			}
			if (i == value.size()) return std::nullopt;
			next = value.find(';', i + 1);
		} else {
			next = value.find(';');
			out = trim(value.substr(0, next));
		}
		if (iequal(name, key)) return out;
	}
	return std::nullopt;
}

} // namespace

struct MultipartStream::State {
	static constexpr std::size_t max_buffered_part_data = 64 << 10;
	std::unique_ptr<multipart_parser, decltype(&multipart_parser_free)> parser{nullptr, multipart_parser_free};
	Callbacks callbacks;
	std::string boundary, leading, field, value, disposition, pending;
	bool beginning = true, started = false, ended = false, failed = false, saw_value = false;

	static State &get(multipart_parser *p) { return *static_cast<State *>(multipart_parser_get_data(p)); }

	bool header()
	{
		if (iequal(field, "Content-Disposition")) {
			if (!disposition.empty()) return false;
			disposition = std::move(value);
		}
		field.clear();
		value.clear();
		saw_value = false;
		return true;
	}

	// The C parser can report a piece at every carriage return. Coalesce its
	// pieces before the image upload queues disk writes.
	bool flush()
	{
		if (pending.empty()) return true;
		bool ok = callbacks.data(pending);
		pending.clear();
		return ok;
	}

	bool data(std::string_view bytes)
	{
		if (!callbacks.data || bytes.empty()) return true;
		if (bytes.size() >= max_buffered_part_data) return flush() && callbacks.data(bytes);
		if (pending.size() + bytes.size() > max_buffered_part_data && !flush()) return false;
		pending.append(bytes);
		return true;
	}

	static const multipart_parser_settings settings;
};

const multipart_parser_settings MultipartStream::State::settings{
    .on_header_field = [](multipart_parser *p, const char *data, std::size_t length) {
	    auto &s = get(p);
	    if (s.saw_value && !s.header()) return 1;
	    s.field.append(data, length);
	    return 0;
    },
    .on_header_value = [](multipart_parser *p, const char *data, std::size_t length) {
	    auto &s = get(p);
	    s.saw_value = true;
	    s.value.append(data, length);
	    return 0;
    },
    .on_part_data = [](multipart_parser *p, const char *data, std::size_t length) {
	    return get(p).data(std::string_view(data, length)) ? 0 : 1;
    },
    .on_part_data_begin = [](multipart_parser *p) {
	    get(p).disposition.clear();
	    return 0;
    },
    .on_headers_complete = [](multipart_parser *p) {
	    auto &s = get(p);
	    if (!s.header()) return 1;
	    if (!s.callbacks.begin) return 0;
	    std::string_view disposition = s.disposition;
	    std::string name;
	    std::optional<std::string> filename;
	    if (iequal(trim(disposition.substr(0, disposition.find(';'))), "form-data")) {
		    name = parameter(disposition, "name").value_or("");
		    filename = parameter(disposition, "filename");
		    if (filename) *filename = path::base(*filename);
	    }
	    return s.callbacks.begin(name, filename) ? 0 : 1;
    },
    .on_part_data_end = [](multipart_parser *p) {
	    auto &s = get(p);
	    return s.flush() && (!s.callbacks.end || s.callbacks.end()) ? 0 : 1;
    },
    .on_body_end = [](multipart_parser *p) {
	    get(p).ended = true;
	    return 0;
    },
};

MultipartStream::MultipartStream(std::unique_ptr<State> state) : state_(std::move(state)) {}
MultipartStream::MultipartStream(MultipartStream &&) noexcept = default;
MultipartStream &MultipartStream::operator=(MultipartStream &&) noexcept = default;
MultipartStream::~MultipartStream() = default;

std::optional<MultipartStream> MultipartStream::make(std::string_view type, Callbacks callbacks)
{
	if (!iequal(trim(type.substr(0, type.find(';'))), "multipart/form-data")) return std::nullopt;
	auto boundary = parameter(type, "boundary");
	if (!boundary || boundary->empty() || boundary->size() > 200 ||
	    std::any_of(boundary->begin(), boundary->end(), [](unsigned char c) { return c < ' ' || c > '~'; }))
		return std::nullopt;
	auto state = std::make_unique<State>();
	state->boundary = "--" + *boundary;
	state->callbacks = std::move(callbacks);
	state->parser.reset(multipart_parser_init(state->boundary.c_str(), &State::settings));
	if (!state->parser) return std::nullopt;
	multipart_parser_set_data(state->parser.get(), state.get());
	return MultipartStream(std::move(state));
}

bool MultipartStream::feed(std::string_view chunk)
{
	auto &s = *state_;
	if (s.failed) return false;
	if (s.ended) return true;
	std::string first;
	if (!s.started) {
		s.leading.append(chunk);
		const std::string marker = "\r\n" + s.boundary;
		std::size_t at = s.beginning && s.leading.starts_with(s.boundary) ? 0 : std::string::npos;
		std::size_t search = 0;
		for (;;) {
			if (at == std::string::npos) {
				auto line = s.leading.find(marker, search);
				if (line == std::string::npos) {
					if (s.leading.size() > marker.size()) {
						s.leading.erase(0, s.leading.size() - marker.size());
						s.beginning = false;
					}
					return true;
				}
				at = line + 2;
			}
			std::size_t end = at + s.boundary.size();
			std::size_t tail = end;
			while (tail < s.leading.size() && (s.leading[tail] == ' ' || s.leading[tail] == '\t')) ++tail;
			if (tail - end > 256) {
				s.failed = true;
				return false;
			}
			if (s.leading.size() - tail < 2) {
				s.leading.erase(0, at);
				s.beginning = true;
				return true;
			}
			auto suffix = std::string_view(s.leading).substr(tail, 2);
			if (suffix == "--" && tail == end) {
				s.ended = true;
				return true;
			}
			if (suffix == "\r\n") {
				s.leading.erase(end, tail - end);
				s.leading.erase(0, at);
				first.swap(s.leading);
				chunk = first;
				s.started = true;
				break;
			}
			search = at + s.boundary.size();
			at = std::string::npos;
		}
	}
	s.failed = multipart_parser_execute(s.parser.get(), chunk.data(), chunk.size()) != chunk.size() || !s.flush();
	return !s.failed;
}

bool MultipartStream::finish() const { return state_->ended && !state_->failed; }

} // namespace nkos::http
