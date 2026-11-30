#ifndef A2B_TRANSLATION_BASIC_BRAILLE_PATTERNS_HPP
#define A2B_TRANSLATION_BASIC_BRAILLE_PATTERNS_HPP

#include <cstdint>

namespace a2b {
namespace detail {

constexpr std::uint8_t dots() {
    return 0;
}

template <typename... Dots>
constexpr std::uint8_t dots(std::uint8_t first, Dots... rest) {
    return static_cast<std::uint8_t>((1u << (first - 1)) | dots(rest...));
}

struct PunctuationPattern {
    char32_t codePoint;
    std::uint8_t pattern;
};

struct SpanishLetterPattern {
    char32_t lowercase;
    char32_t uppercase;
    std::uint8_t pattern;
};

constexpr std::uint8_t kCapitalIndicator = dots(6);
constexpr std::uint8_t kNumberIndicator = dots(3, 4, 5, 6);

constexpr std::uint8_t kLetterPatterns[26] = {
    dots(1),             // a
    dots(1, 2),          // b
    dots(1, 4),          // c
    dots(1, 4, 5),       // d
    dots(1, 5),          // e
    dots(1, 2, 4),       // f
    dots(1, 2, 4, 5),    // g
    dots(1, 2, 5),       // h
    dots(2, 4),          // i
    dots(2, 4, 5),       // j
    dots(1, 3),          // k
    dots(1, 2, 3),       // l
    dots(1, 3, 4),       // m
    dots(1, 3, 4, 5),    // n
    dots(1, 3, 5),       // o
    dots(1, 2, 3, 4),    // p
    dots(1, 2, 3, 4, 5), // q
    dots(1, 2, 3, 5),    // r
    dots(2, 3, 4),       // s
    dots(2, 3, 4, 5),    // t
    dots(1, 3, 6),       // u
    dots(1, 2, 3, 6),    // v
    dots(2, 4, 5, 6),    // w
    dots(1, 3, 4, 6),    // x
    dots(1, 3, 4, 5, 6), // y
    dots(1, 3, 5, 6)     // z
};

constexpr std::uint8_t kDigitPatterns[10] = {
    dots(2, 4, 5),    // 0 (j)
    dots(1),          // 1 (a)
    dots(1, 2),       // 2 (b)
    dots(1, 4),       // 3 (c)
    dots(1, 4, 5),    // 4 (d)
    dots(1, 5),       // 5 (e)
    dots(1, 2, 4),    // 6 (f)
    dots(1, 2, 4, 5), // 7 (g)
    dots(1, 2, 5),    // 8 (h)
    dots(2, 4)        // 9 (i)
};

constexpr PunctuationPattern kPunctuationPatterns[] = {
    {U' ', 0},
    {U',', dots(2)},
    {U';', dots(2, 3)},
    {U':', dots(2, 5)},
    {U'.', dots(2, 5, 6)},
    {U'!', dots(2, 3, 5)},
    {U'?', dots(2, 3, 6)},
    {U'\'', dots(3)},
    {U'-', dots(3, 6)},
    {U'(', dots(2, 3, 5, 6)},
    {U')', dots(2, 3, 5, 6)},
    {U'"', dots(3, 5, 6)},
    {U'/', dots(3, 4)}
};

constexpr SpanishLetterPattern kSpanishLetterPatterns[] = {
    {U'á', U'Á', dots(1, 2, 3, 5, 6)},
    {U'é', U'É', dots(2, 3, 4, 6)},
    {U'í', U'Í', dots(3, 4)},
    {U'ó', U'Ó', dots(3, 4, 6)},
    {U'ú', U'Ú', dots(2, 3, 4, 5, 6)},
    {U'ü', U'Ü', dots(1, 2, 5, 6)},
    {U'ñ', U'Ñ', dots(1, 2, 4, 5, 6)}
};

} // namespace detail
} // namespace a2b

#endif