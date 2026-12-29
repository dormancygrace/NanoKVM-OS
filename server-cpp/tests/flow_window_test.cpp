// How many pictures may be on their way to a Direct viewer (video/flow_window).

#include "check.hpp"
#include "video/flow_window.hpp"

using namespace nkos::video;
using namespace std::chrono_literals;

int main()
{
	CHECK(flow_window(4ms, 16667us) == 8 && flow_window(4ms, 33333us) == 8);  // a near connection
	CHECK(flow_window(200ms, 16667us) == 30 && flow_window(200ms, 33333us) == 16);
	CHECK(flow_window(3s, 16667us) == most_flow_window);
	CHECK(flow_window(200ms, 0us) == 8);
	CHECK(key_frame_delay(4ms) == 20ms && key_frame_delay(150ms) == 750ms && key_frame_delay(3s) == 1s);
	return finish("flow window");
}
