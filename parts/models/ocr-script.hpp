// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace ocr_script {

inline std::u32string utf32(const std::string &s) {
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = s[i];
        const int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        char32_t cp = n == 1 ? c : c & (0x7f >> n);
        for (int k = 1; k < n && i + k < s.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3f);
        out += cp;
        i += n;
    }
    return out;
}

inline std::string utf8(const std::u32string &s) {
    std::string out;
    for (const char32_t cp : s) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xc0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3f));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xe0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (cp & 0x3f));
        } else {
            out += static_cast<char>(0xf0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3f));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (cp & 0x3f));
        }
    }
    return out;
}

// Latin and Cyrillic letters of the same shape.
inline const std::pair<char32_t, char32_t> look_alikes[] = {
    {U'A', U'А'}, {U'B', U'В'}, {U'C', U'С'}, {U'E', U'Е'}, {U'H', U'Н'}, {U'K', U'К'}, {U'M', U'М'},
    {U'O', U'О'}, {U'P', U'Р'}, {U'T', U'Т'}, {U'X', U'Х'}, {U'a', U'а'}, {U'c', U'с'}, {U'e', U'е'},
    {U'o', U'о'}, {U'p', U'р'}, {U'x', U'х'}, {U'y', U'у'}, {U'k', U'к'}, {U'i', U'і'}, {U'I', U'І'},
    {U'j', U'ј'}, {U's', U'ѕ'}, {U'S', U'Ѕ'},
};
// Letters the Cyrillic model reads for one another in words of the other
// script ("пginx", "adтin"), unlike in print.
inline const std::pair<char32_t, char32_t> confusables[] = {{U'n', U'п'}, {U'm', U'т'}, {U'u', U'и'}, {U'r', U'г'}};

enum class Kind { none, latin, cyrillic, other, twin };

template <size_t N>
char32_t partner(const std::pair<char32_t, char32_t> (&pairs)[N], char32_t c) {
    for (const auto &pair : pairs) {
        if (pair.first == c) return pair.second;
        if (pair.second == c) return pair.first;
    }
    return 0;
}

// Letters only: anything else ends a run of letters.
inline Kind kind_of(char32_t c) {
    if ((c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z') ||
        (c >= 0xc0 && c <= 0x24f && c != 0xd7 && c != 0xf7) || (c >= 0x1e00 && c <= 0x1eff)) return Kind::latin;
    if (c >= 0x400 && c <= 0x4ff) return Kind::cyrillic;
    if ((c >= 0x370 && c <= 0x3ff) || (c >= 0x3040 && c <= 0x30ff) || (c >= 0x3400 && c <= 0x9fff) ||
        (c >= 0xac00 && c <= 0xd7af)) return Kind::other;
    return Kind::none;
}

// The script of the nearest Latin or Cyrillic letters before and after i in
// its run of letters: the one both sides agree on, or the only side there is.
inline Kind context(const std::vector<Kind> &kinds, size_t i) {
    auto side = [&](int step) {
        for (long j = static_cast<long>(i) + step; j >= 0 && j < static_cast<long>(kinds.size()); j += step) {
            if (kinds[j] == Kind::none) break;
            if (kinds[j] == Kind::latin || kinds[j] == Kind::cyrillic) return kinds[j];
        }
        return Kind::none;
    };
    const Kind left = side(-1), right = side(1);
    if (left == right || right == Kind::none) return left;
    return left == Kind::none ? right : Kind::none;
}

// The Cyrillic model mixes Latin and Cyrillic letters ("USВ", "Wаrning",
// "пgіnх"), and seldom reads spaces, so words cannot decide. A letter that
// has a twin in the other script takes the script of its unambiguous
// neighbours in the run of letters it is in; when they disagree or there are
// none, it stays as read. The confusable letters go first, against
// unambiguous letters only; then they count as letters of their script.
inline std::string one_script(const std::string &line) {
    std::u32string text = utf32(line);
    std::vector<Kind> kinds(text.size());
    auto settle = [&](auto &pairs) {
        for (size_t i = 0; i < text.size(); ++i) {
            const char32_t other = partner(pairs, text[i]);
            if (!other || kinds[i] != Kind::twin) continue;
            const Kind want = context(kinds, i);
            if (want != Kind::none && kind_of(other) == want) text[i] = other;
        }
    };
    for (size_t i = 0; i < text.size(); ++i)
        kinds[i] = partner(confusables, text[i]) || partner(look_alikes, text[i]) ? Kind::twin : kind_of(text[i]);
    settle(confusables);
    for (size_t i = 0; i < text.size(); ++i)
        kinds[i] = partner(look_alikes, text[i]) ? Kind::twin : kind_of(text[i]);
    // Every look-alike decides against the text as it was before this pass.
    const std::vector<Kind> before = kinds;
    std::u32string out = text;
    for (size_t i = 0; i < text.size(); ++i) {
        const char32_t other = partner(look_alikes, text[i]);
        if (!other) continue;
        const Kind want = context(before, i);
        if (want != Kind::none && kind_of(other) == want) out[i] = other;
    }
    return utf8(out);
}

} // namespace ocr_script
