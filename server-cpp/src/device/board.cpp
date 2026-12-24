#include "device/board.hpp"

#include "device/soc.hpp"

#include <atomic>

namespace nkos::device {

namespace {

constexpr Board boards[] = {
#include "boards.inc"
};

constexpr const Board *find(std::string_view id)
{
	for (const auto &b : boards)
		if (b.id == id) return &b;
	return nullptr;
}

constexpr std::string_view unidentified = soc::chip.system.unidentified_board;
static_assert(unidentified.empty() || find(unidentified), "no device has the chip's unidentified_board");

const Board *identified()
{
	static std::atomic<const Board *> known;
	const Board *b = known.load();
	if (!b && (b = find(soc::board_id()))) known = b;
	return b;
}

} // namespace

const Board *board()
{
	const Board *b = identified();
	return b ? b : find(unidentified);
}

std::string model()
{
	const Board *b = identified();
	return b ? std::string(b->model) : "";
}

} // namespace nkos::device
