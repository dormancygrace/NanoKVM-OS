#include "api/multipart.hpp"

#include "http/multipart.hpp"

namespace nkos::api {

std::optional<std::vector<Part>> multipart(const http::Request &request)
{
	return multipart(request.header("content-type"), request.body);
}

std::optional<std::vector<Part>> multipart(std::string_view type, std::string_view body)
{
	std::vector<Part> parts;
	bool keep = false;
	auto stream = http::MultipartStream::make(type, {
	    [&](const std::string &name, const std::optional<std::string> &filename) {
		    keep = !name.empty();
		    if (keep) parts.push_back({name, filename, {}});
		    return true;
	    },
	    {},
	    [&](std::size_t offset, std::size_t length) {
		    if (keep) parts.back().data = body.substr(offset, length);
		    return true;
	    }});
	if (!stream || !stream->feed(body) || !stream->finish()) return std::nullopt;
	return parts;
}

const Part *form_file(const std::vector<Part> &parts, std::string_view field)
{
	for (const auto &part : parts)
		if (part.name == field && part.filename) return &part;
	return nullptr;
}

std::optional<std::string> form_value(const std::vector<Part> &parts, std::string_view field)
{
	for (const auto &part : parts)
		if (part.name == field && !part.filename) return std::string(part.data);
	return std::nullopt;
}

} // namespace nkos::api
