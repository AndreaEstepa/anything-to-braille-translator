#ifndef A2B_CORE_BRAILLE_CELL_HPP
#define A2B_CORE_BRAILLE_CELL_HPP

#include <cstdint>
namespace a2b {
class BrailleCell {
public:
    constexpr BrailleCell() : pattern_(0) {}
    constexpr explicit BrailleCell(std::uint8_t pattern) : pattern_(pattern) {}
    constexpr std::uint8_t pattern() const {return pattern_;}
    constexpr bool dotIsRaised(std::uint8_t dot) const {return dot >= 1 && dot <= 8 &&(pattern_ & static_cast<std::uint8_t>(1u << (dot - 1))) != 0;}
private:
    std::uint8_t pattern_;
};
}
#endif