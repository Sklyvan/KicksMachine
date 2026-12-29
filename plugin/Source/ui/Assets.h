#pragma once
// The files of plugin/Resources as bytes. The definitions are written by cmake/EmbedAssets.cmake.

#include <span>

namespace km::ui::assets {

[[nodiscard]] std::span<const unsigned char> archivoBlackRegular() noexcept;
[[nodiscard]] std::span<const unsigned char> interRegular() noexcept;
[[nodiscard]] std::span<const unsigned char> interSemiBold() noexcept;
[[nodiscard]] std::span<const unsigned char> mascot() noexcept;

} // namespace km::ui::assets
