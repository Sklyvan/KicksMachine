#include "engine/Roll.h"
namespace km::engine {
Roller::Roller(std::span<const BundledPreset>, std::span<const BundledPreset>) {}
RollResult Roller::roll(std::string_view, std::uint64_t) const { return {}; }
} // namespace km::engine
