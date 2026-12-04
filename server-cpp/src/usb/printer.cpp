#include "usb/printer.hpp"
#include "usb/print_queue.hpp"
#include "usb/print_receiver.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"

namespace nkos::usb::printer {
namespace {
struct Queue {
	std::vector<Job> jobs;
	std::string problem; // Kept for clients of the legacy queue endpoint.
};
}

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	router.ws("/api/vm/usb/printer/receive", auth::guarded_ws([](http::Request &, http::Response &) {
		return browser_receiver();
	}, admin));
	// Retain access to documents saved by older firmware.
	router.add("GET", "/api/vm/usb/printer/jobs", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			Queue queue;
			if (!list(queue.jobs)) return api::err(out, -1, "cannot read print queue");
			std::ranges::sort(queue.jobs, std::greater{}, &Job::name);
			out.set_header("Cache-Control", "no-store");
			api::ok(out, queue);
		});
	}, admin));
	router.add("GET", "/api/vm/usb/printer/jobs/:name", auth::guarded([](http::Request &req, http::Response &res) {
		auto name = req.param("name");
		struct stat st{};
		if (!job_name(name) || ::lstat(path(name).c_str(), &st) || !S_ISREG(st.st_mode))
			return res.text(404, "print job not found");
		res.set_header("Content-Disposition", "attachment; filename=\"" + name + "\"");
		res.set_header("Cache-Control", "no-store");
		res.set_header("X-Content-Type-Options", "nosniff");
		res.content_type = "application/octet-stream";
		res.file = path(name);
		res.done = true;
	}, admin));
	router.add("DELETE", "/api/vm/usb/printer/jobs/:name", auth::guarded([](http::Request &req, http::Response &res) {
		auto name = req.param("name");
		if (!job_name(name)) return res.text(404, "print job not found");
		if (::unlink(path(name).c_str()) == 0) {
			if (!sync_dir(spool)) return api::err(res, -1, "cannot sync print queue");
		} else if (errno != ENOENT) return api::err(res, -1, "cannot delete print job");
		api::ok(res);
	}, admin));
}

} // namespace nkos::usb::printer
