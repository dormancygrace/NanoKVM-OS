#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace nkos::http {

// Streams just the part data and bounds per-part headers independently of the body limit.
class MultipartStream {
public:
	struct Callbacks {
		std::function<bool(const std::string &name, const std::optional<std::string> &filename)> begin;
		std::function<bool(std::string_view data)> data;
		// The completed part's data range relative to the beginning of the stream.
		std::function<bool(std::size_t offset, std::size_t length)> end;
	};

	static std::optional<MultipartStream> make(std::string_view content_type, Callbacks callbacks);
	MultipartStream(MultipartStream &&) noexcept;
	MultipartStream &operator=(MultipartStream &&) noexcept;
	~MultipartStream();
	bool feed(std::string_view chunk);
	bool finish() const;

private:
	struct State;
	explicit MultipartStream(std::unique_ptr<State> state);
	std::unique_ptr<State> state_;
};

} // namespace nkos::http
