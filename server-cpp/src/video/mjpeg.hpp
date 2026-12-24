#pragma once

// MJPEG, as the Go server's service/stream/mjpeg: one capture loop for every viewer at the screen's rate (30 fps at
// most beside an H.26x stream). Classic viewers get a multipart/x-mixed-replace stream of whole JPEGs; tiled viewers
// get, over a WebSocket, messages of the tiles that changed (the first and every 5 s a whole picture). Identical
// pictures are not sent again (except every 5 s); a slow viewer gets only the newest picture; the JPEG quality
// steps down while viewers fall behind and climbs back while they keep up. MJPEG is refused while the HDMI input is
// 3840x2160. Loop thread.

#include "http/router.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace nkos::video::mjpeg {

// GET /api/stream/mjpeg, GET /api/stream/mjpeg/tiles (WebSocket), POST /api/stream/mjpeg/detect (admin),
// POST /api/stream/mjpeg/detect/stop.
void add_routes(http::Router &router);

// The picture size from a JPEG's start-of-frame segment (fill bytes between its markers allowed); false without one
// or with a size of zero.
bool jpeg_size(const unsigned char *jpeg, std::size_t size, int &width, int &height);

// A viewer inside this process (the VNC server), served as the tiled viewers are. Loop thread.
struct Sink {
	virtual ~Sink() = default;
	// Will take a picture now.
	virtual bool due() const = 0;
	// Its connection still carries an earlier picture (rather than waiting to be asked): the quality steps down.
	virtual bool behind() const = 0;
	// A tile message (docs/VIDEO.md): the changed tiles, or the whole picture. false: no room, the next one must be
	// whole.
	virtual bool picture(const std::shared_ptr<std::vector<unsigned char>> &storage, const unsigned char *message,
	                     std::size_t size, bool whole) = 0;
};
// false while there is no MJPEG (the input is too large for it, or the video is off).
bool add_sink(std::shared_ptr<Sink> sink);
void remove_sink(const Sink *sink);
// The next picture for it is a whole one.
void refresh_sink(const Sink *sink);

} // namespace nkos::video::mjpeg
