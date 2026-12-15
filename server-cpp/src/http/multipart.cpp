#include "http/multipart.hpp"

#include "common/path.hpp"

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
	enum class Phase { preamble, headers, body, done, failed };
	Phase phase = Phase::preamble;
	Callbacks callbacks;
	std::size_t offset = 0, part_start = 0, header_bytes = 0;
	std::string marker, candidate = "\r\n";  // also match the opening delimiter at byte zero
	std::string line, pending;
	std::optional<std::string> disposition;
	bool have_header = false, in_disposition = false;

	bool header_line(std::string_view text)
	{
		if (text.empty()) {
			phase = Phase::body;
			part_start = offset;
			if (!callbacks.begin) return true;
			std::string_view value;
			if (disposition) value = *disposition;
			std::string name;
			std::optional<std::string> filename;
			if (iequal(trim(value.substr(0, value.find(';'))), "form-data")) {
				name = parameter(value, "name").value_or("");
				filename = parameter(value, "filename");
				if (filename) *filename = path::base(*filename);
			}
			return callbacks.begin(name, filename);
		}
		if (text.front() == ' ' || text.front() == '\t') {
			if (in_disposition) disposition->append(text);
			return have_header;
		}

		auto colon = text.find(':');
		if (colon == 0 || colon == text.npos) return false;
		auto field = text.substr(0, colon);
		for (unsigned char c : field) {
			constexpr std::string_view punctuation = "!#$%&'*+-.^_`|~";
			if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9') &&
			    punctuation.find(static_cast<char>(c)) == punctuation.npos)
				return false;
		}
		have_header = true;
		if (iequal(field, "Content-Disposition")) {
			if (disposition) return false;
			in_disposition = true;
			disposition = text.substr(colon + 1);
		} else {
			in_disposition = false;
		}
		return true;
	}

	bool header_byte(char c)
	{
		if (++header_bytes > 16384) return false;
		if (!line.empty() && line.back() == '\r') {
			if (c != '\n') return false;
			line.pop_back();
			bool ok = header_line(line);
			line.clear();
			return ok;
		}
		if (c == '\n') return false;
		line += c;
		return true;
	}

	bool flush()
	{
		if (pending.empty()) return true;
		if (!callbacks.data(pending)) return false;
		pending.clear();
		return true;
	}

	// Coalesce false delimiters so even a file full of near matches cannot
	// enqueue a disk write per fragment. Forward ordinary chunks directly.
	bool emit(std::string_view bytes, bool last = false)
	{
		if (phase != Phase::body || !callbacks.data || bytes.empty()) return true;
		constexpr std::size_t limit = 64 << 10;
		if (bytes.size() >= limit || (last && pending.empty())) return flush() && callbacks.data(bytes);
		if (pending.size() + bytes.size() > limit && !flush()) return false;
		pending.append(bytes);
		return true;
	}

	bool delimiter(bool closing)
	{
		if (!flush()) return false;
		if (phase == Phase::body && callbacks.end && !callbacks.end(part_start, offset - candidate.size() - part_start))
			return false;
		candidate.clear();
		phase = closing ? Phase::done : Phase::headers;
		header_bytes = 0;
		have_header = in_disposition = false;
		disposition.reset();
		return true;
	}

	// Keep only the possible delimiter across chunks. A mismatching byte can
	// itself start a delimiter, so leave it in the input for the next scan.
	bool extend(std::string_view &input)
	{
		while (!input.empty()) {
			char c = input.front();
			if (candidate.size() < marker.size()) {
				if (c != marker[candidate.size()]) break;
			} else if (candidate.size() > marker.size() && (candidate.back() == '\r' || candidate.back() == '-')) {
				bool closing = candidate.back() == '-';
				if (c != (closing ? '-' : '\n')) break;
				input.remove_prefix(1);
				++offset;
				candidate += c;
				return delimiter(closing);
			} else if (c == ' ' || c == '\t') {
				if (candidate.size() - marker.size() >= 256) return false;
			} else if (c != '\r' && !(c == '-' && candidate.size() == marker.size())) {
				break;
			}
			candidate += c;
			input.remove_prefix(1);
			++offset;
		}
		if (input.empty()) return true;
		if (!emit(candidate)) return false;
		candidate.clear();
		return true;
	}

	bool consume(std::string_view input)
	{
		while (!input.empty() && phase != Phase::done) {
			if (phase == Phase::headers) {
				++offset;
				if (!header_byte(input.front())) return false;
				input.remove_prefix(1);
			} else if (!candidate.empty()) {
				if (!extend(input)) return false;
			} else {
				// Pass contiguous file data straight to the writer. Ordinary CRs
				// in a binary image must not each queue a separate disk write.
				auto pos = input.find('\r');
				while (pos != input.npos && !marker.starts_with(input.substr(pos, marker.size())))
					pos = input.find('\r', pos + 1);
				auto bytes = input.substr(0, pos);
				if (!emit(bytes, pos == input.npos)) return false;
				offset += bytes.size();
				if (pos == input.npos) return true;
				auto n = std::min(input.size() - pos, marker.size());
				candidate.assign(input.substr(pos, n));
				offset += n;
				input.remove_prefix(pos + n);
			}
		}
		return true;
	}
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
	state->marker = "\r\n--" + *boundary;
	state->callbacks = std::move(callbacks);
	return MultipartStream(std::move(state));
}

bool MultipartStream::feed(std::string_view chunk)
{
	if (state_->phase == State::Phase::failed) return false;
	if (state_->consume(chunk) && state_->flush()) return true;
	state_->phase = State::Phase::failed;
	return false;
}

bool MultipartStream::finish() const { return state_->phase == State::Phase::done; }

} // namespace nkos::http
