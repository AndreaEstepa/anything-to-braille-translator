#ifndef A2B_MAIN_BRAILLE_OUTPUT_HPP
#define A2B_MAIN_BRAILLE_OUTPUT_HPP

#include <cstddef>
#include "BraillePresenter.hpp"
#include "pipeline/TextToBraillePipeline.hpp"
#include "serialization/Serializer.hpp"

class BrailleOutput {
public:
    static constexpr std::size_t kMaxTextBytes = 1024;

    BrailleOutput(const a2b::TextToBraillePipeline& pipeline, const a2b::Serializer& serializer, BraillePresenter& presenter);

    void show(const char* text, std::size_t length);

private:
    static constexpr std::size_t kCellCapacity = kMaxTextBytes * 2; // capital/number indicators
    static constexpr std::size_t kJsonCapacity = kCellCapacity * 4 + 2;

    const a2b::TextToBraillePipeline& pipeline_;
    const a2b::Serializer& serializer_;
    BraillePresenter& presenter_;
    char32_t codePoints_[kMaxTextBytes];
    a2b::BrailleCell cells_[kCellCapacity];
    std::size_t cellSources_[kCellCapacity];
    char json_[kJsonCapacity];
};
#endif
