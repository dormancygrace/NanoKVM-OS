#include "usb/print_queue.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cups/raster-private.h>
#include <arpa/inet.h>
#include <memory>
#include <stdexcept>
#include <sys/file.h>
#include <zlib.h>

namespace
{
using namespace nkos::usb::printer;

void require(bool value, const char *message)
{
	if (!value)
		throw std::runtime_error(message);
}

// PDF stream lengths are indirect objects so raster pages can be compressed one row at a time.
struct Pdf {
	FILE *f;
	std::vector<long> offsets{0, 0, 0};
	std::vector<unsigned> pages;

	void raw(const void *buf, size_t len)
	{
		require(fwrite(buf, 1, len, f) == len && ftell(f) <= static_cast<long>(max_bytes),
		        "PDF exceeds spool limit or storage is full");
	}
	void put(const std::string &s) { raw(s.data(), s.size()); }
	unsigned object()
	{
		auto id = offsets.size();
		offsets.push_back(ftell(f));
		put(std::to_string(id) + " 0 obj\n");
		return id;
	}
	void page(unsigned w, unsigned h, unsigned dx, unsigned dy, bool rgb, unsigned bits, bool inverse,
	          const char *filter, auto write_image)
	{
		require(w && h && dx && dy && pages.size() < 256, "invalid page dimensions or too many pages");
		auto img = object();
		fprintf(f,
		        "<< /Type /XObject /Subtype /Image /Width %u /Height %u /ColorSpace /Device%s "
		        "/BitsPerComponent %u /Filter /%s /Length %u 0 R %s >>\nstream\n",
		        w, h, rgb ? "RGB" : "Gray", bits, filter, img + 1, inverse ? "/Decode [1 0]" : "");
		long start = ftell(f);
		write_image();
		long length = ftell(f) - start;
		put("\nendstream\nendobj\n");
		object();
		put(std::to_string(length) + "\nendobj\n");
		double width = 72.0 * w / dx, height = 72.0 * h / dy;
		char ops[160];
		snprintf(ops, sizeof ops, "q %.4f 0 0 %.4f 0 0 cm /I Do Q\n", width, height);
		auto content = object();
		fprintf(f, "<< /Length %zu >>\nstream\n%sendstream\nendobj\n", strlen(ops), ops);
		pages.push_back(object());
		fprintf(f,
		        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.4f %.4f] "
		        "/Resources << /XObject << /I %u 0 R >> >> /Contents %u 0 R >>\nendobj\n",
		        width, height, img, content);
	}
	void finish()
	{
		require(!pages.empty(), "empty raster job");
		offsets[1] = ftell(f);
		put("1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
		offsets[2] = ftell(f);
		fprintf(f, "2 0 obj\n<< /Type /Pages /Count %zu /Kids [", pages.size());
		for (auto id : pages)
			fprintf(f, "%u 0 R ", id);
		put("] >>\nendobj\n");
		long xref = ftell(f);
		fprintf(f, "xref\n0 %zu\n0000000000 65535 f \n", offsets.size());
		for (size_t n = 1; n < offsets.size(); ++n)
			fprintf(f, "%010ld 00000 n \n", offsets[n]);
		fprintf(f, "trailer\n<< /Size %zu /Root 1 0 R >>\nstartxref\n%ld\n%%%%EOF\n", offsets.size(), xref);
	}
};

struct Deflater {
	z_stream z{};
	Deflater() { require(deflateInit(&z, Z_BEST_SPEED) == Z_OK, "cannot initialize compressor"); }
	~Deflater() { deflateEnd(&z); }
	void write(Pdf &pdf, unsigned char *data, unsigned len, bool last)
	{
		z.next_in = data;
		z.avail_in = len;
		std::array<unsigned char, 16384> out;
		do {
			z.next_out = out.data();
			z.avail_out = out.size();
			int status = deflate(&z, last ? Z_FINISH : Z_NO_FLUSH);
			require(status == Z_OK || status == Z_STREAM_END, "raster compression failed");
			pdf.raw(out.data(), out.size() - z.avail_out);
			if (status == Z_STREAM_END)
				break;
		} while (last || z.avail_in);
	}
};

void raster(FILE *input, Pdf &pdf, bool apple)
{
	std::unique_ptr<cups_raster_t, decltype(&cupsRasterClose)> r(
	    cupsRasterOpen(fileno(input), CUPS_RASTER_READ), cupsRasterClose);
	require(bool(r), "invalid raster");
	cups_page_header2_t h{};
	uint64_t pixels = 0;
	unsigned declared = 0;
	int fd = fileno(input);
	struct stat file{};
	require(fstat(fd, &file) == 0, "cannot stat raster");
	if (apple) {
		uint32_t count;
		require(pread(fd, &count, sizeof count, 8) == sizeof count, "missing Apple Raster page count");
		declared = ntohl(count);
	}
	for (;;) {
		// libcups can prefetch the next page. Only EOF at a page boundary ends a job.
		off_t pos = lseek(fd, 0, SEEK_CUR);
		require(pos >= 0, "cannot locate raster page");
		if (r->bufptr == r->bufend && pos == file.st_size)
			break;
		require(cupsRasterReadHeader2(r.get(), &h), "truncated or invalid raster page header");
		unsigned count = h.cupsInteger[CUPS_RASTER_PWG_TotalPageCount];
		if (count && !apple) {
			require(!declared || declared == count, "inconsistent raster page counts");
			declared = count;
		}
		require(!declared || pdf.pages.size() < declared, "extra raster page");
		bool rgb = h.cupsColorSpace == CUPS_CSPACE_SRGB || h.cupsColorSpace == CUPS_CSPACE_RGB;
		bool black = h.cupsColorSpace == CUPS_CSPACE_K;
		require(rgb || black || h.cupsColorSpace == CUPS_CSPACE_SW || h.cupsColorSpace == CUPS_CSPACE_W,
		        "unsupported raster colorspace");
		auto bits = h.cupsBitsPerColor;
		require((bits == 8 || (!rgb && bits == 1)) && h.cupsColorOrder == CUPS_ORDER_CHUNKED &&
		            h.cupsBitsPerPixel == bits * (rgb ? 3 : 1) && h.cupsWidth <= 16384 &&
		            h.cupsHeight <= 16384 && h.cupsBytesPerLine == (h.cupsWidth * h.cupsBitsPerPixel + 7) / 8,
		        "unsupported raster layout");
		pixels += uint64_t(h.cupsWidth) * h.cupsHeight;
		require(pixels <= 256ULL * 1024 * 1024, "raster pixel limit exceeded");
		pdf.page(h.cupsWidth, h.cupsHeight, h.HWResolution[0], h.HWResolution[1], rgb, bits, black,
		         "FlateDecode", [&] {
			         std::vector<unsigned char> row(h.cupsBytesPerLine);
			         Deflater zip;
			         for (unsigned y = 0; y < h.cupsHeight; ++y) {
				         require(cupsRasterReadPixels(r.get(), row.data(), row.size()) == row.size(),
				                 "truncated raster page");
				         zip.write(pdf, row.data(), row.size(), y + 1 == h.cupsHeight);
			         }
		         });
	}
	require(!declared || declared == pdf.pages.size(), "missing raster pages");
	pdf.finish();
}

void copy(FILE *input, Pdf &pdf)
{
	std::array<char, 16384> b;
	while (size_t n = fread(b.data(), 1, b.size(), input))
		pdf.raw(b.data(), n);
	require(!ferror(input), "cannot read document");
}

// IPP Everywhere's color image format is JPEG JFIF. Embed its compressed data
// unchanged. Only its frame dimensions, sample count and precision are needed.
void jpeg(FILE *input, Pdf &pdf)
{
	auto byte = [&] {
		int v = fgetc(input);
		require(v != EOF, "truncated JPEG");
		return unsigned(v);
	};
	auto word = [&] {
		unsigned first = byte();
		return (first << 8) | byte();
	};
	require(word() == 0xffd8, "invalid JPEG signature");
	for (;;) {
		require(byte() == 0xff, "invalid JPEG segment");
		unsigned marker;
		do {
			marker = byte();
		} while (marker == 0xff);
		require(marker != 0xda && marker != 0xd9, "missing JPEG frame");
		unsigned length = word();
		require(length >= 2, "invalid JPEG segment size");
		if (marker == 0xc0 || marker == 0xc1 || marker == 0xc2) {
			require(length >= 11 && byte() == 8, "unsupported JPEG precision");
			unsigned h = word(), w = word(), channels = byte();
			require((channels == 1 || channels == 3) && length == 8 + 3 * channels && w <= 16384 &&
			            h <= 16384,
			        "unsupported JPEG frame");
			require(fseek(input, -2, SEEK_END) == 0 && word() == 0xffd9, "truncated JPEG");
			rewind(input);
			pdf.page(w, h, 300, 300, channels == 3, 8, false, "DCTDecode", [&] { copy(input, pdf); });
			pdf.finish();
			return;
		}
		require(fseek(input, length - 2, SEEK_CUR) == 0, "invalid JPEG segment");
	}
}

void convert(FILE *input, FILE *out, std::string_view mime)
{
	Pdf pdf{out};
	if (mime == "application/pdf") {
		char sig[5];
		require(fread(sig, 1, sizeof sig, input) == sizeof sig && !memcmp(sig, "%PDF-", 5),
		        "invalid PDF signature");
		require(fseek(input, 0, SEEK_END) == 0, "cannot seek PDF");
		long end = ftell(input);
		char tail[1024];
		long n = std::min(end, long(sizeof tail));
		require(n > 0 && fseek(input, -n, SEEK_END) == 0 && fread(tail, 1, n, input) == size_t(n) &&
		            std::string_view(tail, n).find("%%EOF") != std::string_view::npos,
		        "missing PDF trailer");
		rewind(input);
		copy(input, pdf);
	} else if (mime == "image/jpeg") {
		pdf.put("%PDF-1.4\n");
		jpeg(input, pdf);
	} else {
		require(mime == "image/urf" || mime == "image/pwg-raster", "unsupported document format");
		pdf.put("%PDF-1.4\n");
		raster(input, pdf, mime == "image/urf");
	}
}
} // namespace

int stage_capture(const char *file, const char *format)
{
	using namespace nkos::usb::printer;
	try {
		require(format, "missing document format");
		std::unique_ptr<FILE, decltype(&fclose)> in(fopen(file, "rb"), fclose);
		struct stat st{};
		require(in && fstat(fileno(in.get()), &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0 &&
		            st.st_size <= static_cast<off_t>(max_bytes),
		        "invalid input size");
		require(mkdir(spool, 0700) == 0 || errno == EEXIST, "cannot create print queue");
		require(sync_dir("/var/lib/nanokvm"), "cannot sync queue parent");
		int dir = open(spool, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		require(dir >= 0 && flock(dir, LOCK_EX) == 0, "cannot lock print queue");
		// The print command is a single-use child. The engine serializes the commit after conversion.
		std::vector<Job> jobs;
		require(list(jobs) && jobs.size() < max_jobs, "print queue full or unavailable");
		const auto tmp = path(".incoming");
		struct Cleanup {
			const char *p;
			~Cleanup()
			{
				if (p)
					unlink(p);
			}
		} cleanup{tmp.c_str()};
		int fd = open(tmp.c_str(), O_CREAT | O_TRUNC | O_NOFOLLOW | O_RDWR | O_CLOEXEC, 0600);
		require(fd >= 0, "cannot create print job");
		std::unique_ptr<FILE, decltype(&fclose)> output(fdopen(fd, "w+b"), fclose);
		require(bool(output), "cannot open print job");
		convert(in.get(), output.get(), format);
		require(ftell(output.get()) <= static_cast<long>(max_bytes) && !ferror(output.get()) &&
		            fflush(output.get()) == 0 && fsync(fd) == 0,
		        "cannot save print job");
		cleanup.p = nullptr;
		close(dir);
		return 0;
	} catch (const std::exception &e) {
		fprintf(stderr, "ERROR: %s\n", e.what());
		return 1;
	}
}

int publish_capture()
{
	using namespace nkos::usb::printer;
	try {
		int dir = open(spool, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		require(dir >= 0 && flock(dir, LOCK_EX) == 0, "cannot lock print queue");
		std::vector<Job> jobs;
		require(list(jobs) && jobs.size() < max_jobs, "print queue full or unavailable");
		const auto tmp = path(".incoming");
		auto id = std::chrono::duration_cast<std::chrono::microseconds>(
		              std::chrono::system_clock::now().time_since_epoch())
		              .count();
		while (link(tmp.c_str(), path("print-" + std::to_string(id++) + ".pdf").c_str()) < 0)
			require(errno == EEXIST, "cannot publish print job");
		if (unlink(tmp.c_str()) != 0 || fsync(dir) != 0) {
			unlink(path("print-" + std::to_string(id - 1) + ".pdf").c_str());
			fsync(dir);
			throw std::runtime_error("cannot sync print queue");
		}
		close(dir);
		return 0;
	} catch (const std::exception &e) {
		fprintf(stderr, "ERROR: %s\n", e.what());
		return 1;
	}
}
