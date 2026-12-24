#pragma once

#include <cstdio>
#include <cstring>
#include <fnmatch.h>
#include <glob.h>
#include <string>

namespace nanokvm {

// With Wi-Fi off there is no wlan0. Match the same SDIO functions as wifi-driver
// so Settings and the OLED only offer a radio the system can bring up.
inline std::string aic_sdio_alias(const std::string &devices)
{
    if (devices.empty()) return {};
    glob_t files{};
    std::string result;
    if (::glob((devices + "/*/modalias").c_str(), 0, nullptr, &files) == 0) {
        for (size_t i = 0; i < files.gl_pathc && result.empty(); ++i) {
            FILE *file = std::fopen(files.gl_pathv[i], "re");
            if (!file) continue;
            char alias[64]{};
            bool ok = std::fgets(alias, sizeof(alias), file) != nullptr;
            std::fclose(file);
            if (!ok) continue;
            alias[std::strcspn(alias, "\r\n")] = 0;
            for (const char *pattern : {"sdio:c??v5449d014[56]", "sdio:c??v544Ad0146", "sdio:c??vC8A1dC08D",
                                        "sdio:c??vC8A1d0[01]82", "sdio:c??vC8A1d908[1-6]", "sdio:c??vC8A1d2082"}) {
                if (::fnmatch(pattern, alias, 0) == 0) {
                    result = alias;
                    break;
                }
            }
        }
    }
    ::globfree(&files);
    return result;
}

} // namespace nanokvm
