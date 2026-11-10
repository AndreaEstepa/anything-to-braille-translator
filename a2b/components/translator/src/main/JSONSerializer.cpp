#include "JSONSerializer.hpp"

namespace a2b {
namespace {

std::size_t decimalLength(std::uint8_t value) {
    if (value >= 100)
        return 3;
    if (value >= 10)
        return 2;
    return 1;
}

void appendDecimal(std::uint8_t value, char* output, std::size_t& offset) {
    if (value >= 100)
        output[offset++] = static_cast<char>('0' + value / 100);
    if (value >= 10)
        output[offset++] = static_cast<char>('0' + (value / 10) % 10);
    output[offset++] = static_cast<char>('0' + value % 10);
}
}

SerializeResult JSONSerializer::serialize(
    const BrailleCell* cells,
    std::size_t cellCount,
    char* output,
    std::size_t outputCapacity) const {
    if ((cellCount != 0 && cells == nullptr) ||
        (outputCapacity != 0 && output == nullptr))
        return {SerializeStatus::InvalidArgument, 0, 0};

    std::size_t requiredCapacity = 3;
    for (std::size_t index = 0; index < cellCount; ++index) {
        const std::size_t addition =
            decimalLength(cells[index].pattern()) + (index == 0 ? 0 : 1);
        if (requiredCapacity > static_cast<std::size_t>(-1) - addition)
            return {SerializeStatus::SizeOverflow, 0, 0};
        requiredCapacity += addition;
    }

    if (outputCapacity < requiredCapacity)
        return {SerializeStatus::OutputTooSmall, 0, requiredCapacity};

    std::size_t outputOffset = 0;
    output[outputOffset++] = '[';
    for (std::size_t index = 0; index < cellCount; ++index) {
        if (index != 0)
            output[outputOffset++] = ',';
        appendDecimal(cells[index].pattern(), output, outputOffset);
    }
    output[outputOffset++] = ']';
    output[outputOffset] = '\0';

    return {SerializeStatus::Success, outputOffset, requiredCapacity};
}
}