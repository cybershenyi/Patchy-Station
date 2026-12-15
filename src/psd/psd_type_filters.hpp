#pragma once
#include "psd/psd_smart_objects.hpp"

namespace patchy::psd {
// Unlike portable actions, a type layer can persist geometry-specific meshes.
std::optional<std::vector<std::uint8_t>> encode_type_filters(std::span<const SmartFilterEntry> entries);
std::optional<std::vector<SmartFilterEntry>> decode_type_filters(std::span<const std::uint8_t> payload);
}  // namespace patchy::psd
