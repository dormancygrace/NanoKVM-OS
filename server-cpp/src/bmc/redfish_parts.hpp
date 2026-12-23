#pragma once

// What the parts of the Redfish service share: the paths, the answers and the tasks.

#include "bmc/json.hpp"
#include "bmc/redfish.hpp"

#include <condition_variable>
#include <deque>

namespace nkos::bmc::redfish {

// Written out, not put together from each other: on the device, a path built from an inline variable of this header while
// the variables are initialized came out without its beginning.
inline const std::string root_s = "/redfish/v1";
inline const std::string manager_path = "/redfish/v1/Managers/1";
inline const std::string ethernet_path = "/redfish/v1/Managers/1/EthernetInterfaces";
inline const std::string protocol_path = "/redfish/v1/Managers/1/NetworkProtocol";
inline const std::string serial_path = "/redfish/v1/Managers/1/SerialInterfaces";
inline const std::string task_service_path = "/redfish/v1/TaskService";

inline Json link(const std::string &path) { return Json::object({{"@odata.id", path}}); }
void write_json(Response &w, int status, const std::string &json);
void write_error(Response &w, int status, const std::string &id, const std::string &message);
void write_media_result(Response &w, const MediaError &error);
Json collection(const std::string &path, const std::string &type, const std::string &name, const std::vector<std::string> &members);
// "2026-12-23T00:12:34Z".
std::string utc_time(std::chrono::system_clock::time_point t);

// The actions that take longer than a client waits: one at a time, on a thread of its own, which holds everything it
// needs and may outlive the handler. A finished task stays to be asked about until newer ones take its place.
class Tasks : public std::enable_shared_from_this<Tasks> {
public:
	// The generation of now: retire() begins the next. A handler sees the tasks of its own alone.
	std::uint64_t generation();
	// Runs action, and returns its result when it ends within wait; else id names the task it has become.
	MediaError run(std::uint64_t generation, const std::string &name, std::chrono::milliseconds wait, std::function<MediaError()> action, std::string &id);
	// 202 with the monitor of the task.
	void accepted(std::uint64_t generation, Response &w, const std::string &id);
	// The task service's resources below task_service_path (GET); false when there is no such resource.
	bool get(std::uint64_t generation, Response &w, const std::string &at);
	void retire();

private:
	struct Task {
		std::string id, name;  // no id: answered in time, not a task
		std::chrono::system_clock::time_point started, ended;
		bool done = false;
		MediaError result;
	};
	Json resource(const Task &task) const;
	std::shared_ptr<Task> find(std::uint64_t generation, const std::string &id) const;

	std::mutex mu_;
	std::condition_variable finished_;
	std::shared_ptr<Task> running_;
	std::uint64_t generation_ = 0;
	std::deque<std::shared_ptr<Task>> tasks_;  // of generation_
	int last_ = 0;
};

} // namespace nkos::bmc::redfish
