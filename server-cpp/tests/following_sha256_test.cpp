// The SHA-256 of a file that another thread is still writing, against the one of its content.
#include "check.hpp"
#include "storage/internal.hpp"

#include <cstdio>
#include <unistd.h>

using namespace nkos::storage;

int main(int, char **argv)
{
	const std::string path = std::string(argv[1]) + "/growing";
	for (const std::size_t size : {0uz, 1uz, 256uz << 10, (3uz << 20) + 777}) {
		std::FILE *f = std::fopen(path.c_str(), "w+");
		std::string content(size, '\0'), got;
		for (std::size_t i = 0; i < size; ++i) content[i] = static_cast<char>(i * 2654435761u >> 24);
		const std::size_t before = size / 3;  // what an interrupted download left
		CHECK(::pwrite(::fileno(f), content.data(), before, 0) == static_cast<ssize_t>(before));
		FollowingSha256 follower(::fileno(f));
		for (std::size_t at = before; at < size; at += 100000)
			CHECK(::pwrite(::fileno(f), content.data() + at, std::min(100000uz, size - at), static_cast<off_t>(at)) > 0);
		Sha256 whole;
		whole.update(content);
		CHECK(!follower.digest([] { return false; }, got) && got == whole.digest(), std::to_string(size));
		FollowingSha256 abandoned(::fileno(f));
		std::fclose(f);
	}
	return finish("following_sha256_test");
}
