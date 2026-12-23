// The Redfish task service (DSP0266, "Asynchronous operations").
#include "bmc/redfish_parts.hpp"

#include <ctime>
#include <exception>
#include <thread>

namespace nkos::bmc::redfish {

namespace {

const std::string tasks_path = "/redfish/v1/TaskService/Tasks";
const std::string monitors_path = "/redfish/v1/TaskService/TaskMonitors";
constexpr std::size_t max_tasks = 16;
constexpr const char *retry_after = "2";  // seconds

} // namespace

std::string utc_time(std::chrono::system_clock::time_point t)
{
	const std::time_t seconds = std::chrono::system_clock::to_time_t(t);
	std::tm tm{};
	::gmtime_r(&seconds, &tm);
	char text[32];
	return {text, std::strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%SZ", &tm)};
}

std::shared_ptr<Tasks> make_tasks() { return std::make_shared<Tasks>(); }
void retire_tasks(Tasks &tasks) { tasks.retire(); }

void Tasks::retire()
{
	std::lock_guard lock(mu_);
	generation_++;
	tasks_.clear();
}

std::uint64_t Tasks::generation()
{
	std::lock_guard lock(mu_);
	return generation_;
}

void Handler::use_tasks(std::shared_ptr<Tasks> tasks)
{
	tasks_ = std::move(tasks);
	generation_ = tasks_->generation();
}

MediaError Tasks::run(std::uint64_t generation, const std::string &name, std::chrono::milliseconds wait,
                      std::function<MediaError()> action, std::string &id)
{
	auto task = std::make_shared<Task>();
	task->name = name;
	task->started = std::chrono::system_clock::now();
	std::unique_lock lock(mu_);
	if (running_) return {true, "another task is changing the virtual drive"};
	running_ = task;
	std::thread([self = shared_from_this(), task, action = std::move(action)] {
		MediaError result;
		try {
			result = action();
		} catch (const std::exception &e) {
			result = {false, e.what()};
		}
		std::lock_guard lock(self->mu_);
		task->result = std::move(result);
		task->ended = std::chrono::system_clock::now();
		task->done = true;
		self->running_ = nullptr;
		self->finished_.notify_all();
	}).detach();
	if (finished_.wait_for(lock, wait, [&] { return task->done; })) return task->result;
	id = task->id = std::to_string(++last_);
	if (generation != generation_) return {};  // retired during the wait: its monitor is unknown, as if it had been listed
	tasks_.push_back(task);
	if (tasks_.size() > max_tasks) tasks_.pop_front();
	return {};
}

std::shared_ptr<Tasks::Task> Tasks::find(std::uint64_t generation, const std::string &id) const
{
	if (generation != generation_) return nullptr;
	for (const auto &t : tasks_)
		if (t->id == id) return t;
	return nullptr;
}

Json Tasks::resource(const Task &task) const
{
	Json out = Json::object({
		{"@odata.id", tasks_path + "/" + task.id},
		{"@odata.type", "#Task.v1_7_2.Task"},
		{"Id", task.id},
		{"Name", task.name},
		{"TaskState", !task.done ? "Running" : task.result ? "Exception" : "Completed"},
		{"StartTime", utc_time(task.started)},
		{"TaskMonitor", monitors_path + "/" + task.id},
		{"HidePayload", true},  // it can hold a password
		{"Messages", Json::array()},
	});
	if (!task.done) return out;
	out["EndTime"] = utc_time(task.ended);
	out["TaskStatus"] = task.result ? "Critical" : "OK";
	out["PercentComplete"] = 100;
	out["Messages"].items.push_back(Json::object({
		{"@odata.type", "#Message.v1_1_1.Message"},
		{"MessageId", task.result ? "Base.1.15.GeneralError" : "Base.1.15.Success"},
		{"Message", task.result ? task.result.text : "The request completed successfully."},
		{"Severity", task.result ? "Critical" : "OK"},
	}));
	return out;
}

void Tasks::accepted(std::uint64_t generation, Response &w, const std::string &id)
{
	std::lock_guard lock(mu_);
	auto task = find(generation, id);
	write_json(w, 202, task ? resource(*task).str() : "{}");  // none: retired in the meantime
	w.set("Location", monitors_path + "/" + id);
	w.set("Retry-After", retry_after);
}

bool Tasks::get(std::uint64_t generation, Response &w, const std::string &at)
{
	if (at == task_service_path) {
		write_json(w, 200, Json::object({{"@odata.id", task_service_path},
		                                 {"@odata.type", "#TaskService.v1_2_1.TaskService"},
		                                 {"Id", "TaskService"},
		                                 {"Name", "Task Service"},
		                                 {"ServiceEnabled", true},
		                                 {"CompletedTaskOverWritePolicy", "Oldest"},
		                                 {"LifeCycleEventOnTaskStateChange", false},
		                                 {"DateTime", utc_time(std::chrono::system_clock::now())},
		                                 {"Status", Json::object({{"State", "Enabled"}, {"Health", "OK"}})},
		                                 {"Tasks", link(tasks_path)}}).str());
		return true;
	}
	std::lock_guard lock(mu_);
	if (at == tasks_path) {
		std::vector<std::string> members;
		if (generation == generation_)
			for (const auto &t : tasks_) members.push_back(tasks_path + "/" + t->id);
		write_json(w, 200, collection(tasks_path, "#TaskCollection.TaskCollection", "Task Collection", members).str());
		return true;
	}
	const auto slash = at.rfind('/');
	const std::string parent = at.substr(0, slash);
	auto task = parent == tasks_path || parent == monitors_path ? find(generation, at.substr(slash + 1)) : nullptr;
	if (!task) return false;
	if (parent == tasks_path) {
		write_json(w, 200, resource(*task).str());
	} else if (task->done) {
		// The monitor answers as the action itself would have.
		write_media_result(w, task->result);
	} else {
		write_json(w, 202, resource(*task).str());
		w.set("Location", at);
		w.set("Retry-After", retry_after);
	}
	return true;
}

bool Handler::task_route(const Request &r, Response &w, const std::string &at)
{
	Response found;
	if ((at != task_service_path && !at.starts_with(task_service_path + "/")) || !tasks_->get(generation_, found, at)) return false;
	get(r, w, [] { return std::string(); });
	if (w.status == 200) w = std::move(found);
	return true;
}

} // namespace nkos::bmc::redfish
