#include "osupdate/routes.hpp"

#include "auth/session.hpp"
#include "common/loop.hpp"
#include "http/upload.hpp"
#include "osupdate/osupdate.hpp"
#include "osupdate/reply.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <fcntl.h>
#include <sys/statvfs.h>

namespace nkos::osupdate {
namespace {

struct Stage {
	std::optional<UpdateLock> lock;
	std::shared_ptr<http::FileWriter> writer;
	std::uint64_t capacity = 0;
	bool handed_off = false;

	Error open(std::optional<std::uint64_t> length) {
		Error error;
		lock = osupdate::lock(error);
		if (!lock) return error;
		if (auto e = prepare_offline_upload(*lock); !e.empty()) return e;
		struct statvfs space{};
		if (statvfs(offline_directory().c_str(), &space) != 0) return "Cannot determine the free space for the update";
		const std::uint64_t free = static_cast<std::uint64_t>(space.f_bavail) * space.f_frsize;
		constexpr std::uint64_t reserve = 16ULL << 20;
		capacity = std::min<std::uint64_t>(max_offline_bytes, free > reserve ? free - reserve : 0);
		if (!capacity || (length && *length > capacity)) return "Not enough free space for the update bundle";
		writer = http::FileWriter::open(offline_bundle(), O_CREAT | O_EXCL | O_NOFOLLOW, 0600, error);
		return error;
	}

	~Stage() {
		writer.reset();
		if (lock && !handed_off) discard_offline_upload(*lock);
	}
};

class OfflineUpload final : public http::BodySink, public std::enable_shared_from_this<OfflineUpload> {
public:
	OfflineUpload(const http::Request &req, const http::Response &res, std::optional<std::uint64_t> length)
	    : id_(req.id), headers_(res.headers), length_(length) {}

	void open() {
		auto self = shared_from_this();
		loop::blocking([self] {
			auto stage = std::make_shared<Stage>();
			auto error = stage->open(self->length_);
			loop::post([self, stage = std::move(stage), error]() mutable { self->opened(std::move(stage), error); });
		});
	}

	void data(std::string_view chunk) override {
		if (done_) return;
		last_input_ = Clock::now();
		received_ += chunk.size();
		if (!stage_) {
			// Even with receive flow paused, one initial HTTP/2 window may arrive.
			if (received_ > (1U << 20)) return fail("Too much data received before the upload was ready");
			prefix_.append(chunk);
			return;
		}
		append(chunk);
	}

	void end(http::Request &) override {
		ended_ = true;
		if (!done_ && stage_) finish();
	}

	void aborted() override {
		if (done_) return;
		done_ = true;
		drop();
	}

private:
	using Clock = std::chrono::steady_clock;
	std::uint64_t id_, received_ = 0;
	decltype(http::Response::headers) headers_;
	std::optional<std::uint64_t> length_;
	Clock::time_point last_input_ = Clock::now();
	std::shared_ptr<Stage> stage_;
	std::string prefix_;
	bool done_ = false, ended_ = false;

	void opened(std::shared_ptr<Stage> stage, const Error &error) {
		stage_ = std::move(stage);
		if (done_) return drop();
		if (!error.empty()) return fail(error);
		stage_->writer->feeds(id_, [weak = weak_from_this()] {
			if (auto self = weak.lock(); self && !self->done_ && !self->stage_->writer->resume())
				self->fail("Could not resume the update upload");
		});
		append(prefix_);
		std::string().swap(prefix_);
		if (done_) return;
		if (!http::pause_request_body(id_, false)) return fail("Could not resume the update upload");
		if (ended_) return finish();
		check_stall();
	}

	void append(std::string_view chunk) {
		if (received_ > stage_->capacity) return fail("Update bundle exceeds the available upload space");
		if (auto error = stage_->writer->write(chunk)) fail(error.message);
	}

	void check_stall() {
		loop::after(std::chrono::seconds(30), [weak = weak_from_this()] {
			auto self = weak.lock();
			if (!self || self->done_) return;
			if (self->stage_->writer->holding()) self->last_input_ = Clock::now();
			if (Clock::now() - self->last_input_ >= std::chrono::seconds(60)) self->fail("Update upload timed out");
			else self->check_stall();
		});
	}

	void drop() {
		if (!stage_) return;
		if (stage_->writer) stage_->writer->abort();
		loop::blocking([stage = std::move(stage_)] {});
	}

	void respond(const Error &error) const {
		http::Response res;
		res.headers = headers_;
		reply(res, "", error);
		http::complete(id_, std::move(res));
	}

	void fail(const Error &error) {
		aborted();
		respond(error);
	}

	void finish() {
		if (!received_ || (length_ && *length_ != received_)) return fail("Incomplete update bundle");
		done_ = true;
		auto self = shared_from_this();
		stage_->writer->finish([self](const http::WriteError &write_error) {
			loop::blocking([self, stage = std::move(self->stage_), write_error] {
				stage->writer.reset();
				Error error = write_error ? write_error.message : start_offline(*stage->lock);
				stage->handed_off = error.empty();
				self->respond(error);
			});
		});
	}
};

} // namespace

void add_offline_route(http::Router &router)
{
	constexpr auto path = "/api/os/update/offline";
	auth::Guard admin{{"admin"}};
	router.upload("POST", path, auth::guarded_upload([](http::Request &req, http::Response &res) -> std::shared_ptr<http::BodySink> {
		auto refuse = [&](const char *why) { reply(res, "", why); return nullptr; };
		if (req.header("content-type") != "application/octet-stream") return refuse("Expected an offline update file");
		std::optional<std::uint64_t> length;
		auto h = req.header("content-length");
		if (!h.empty()) {
			std::uint64_t n = 0;
			auto [end, ec] = std::from_chars(h.data(), h.data() + h.size(), n);
			if (ec != std::errc{} || end != h.data() + h.size() || !n || n > max_offline_bytes)
				return refuse("Invalid update bundle size");
			length = n;
		}
		if (!http::pause_request_body(req.id, true)) return refuse("Could not start the update upload");
		auto sink = std::make_shared<OfflineUpload>(req, res, length);
		sink->open();
		return sink;
	}, admin));
	router.add("POST", path, auth::guarded([](http::Request &, http::Response &res) {
		reply(res, "", "An update bundle is required");
	}, admin));
}

} // namespace nkos::osupdate
