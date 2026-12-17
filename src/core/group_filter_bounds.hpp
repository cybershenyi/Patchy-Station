#pragma once

#include "core/layer.hpp"
#include "core/smart_filter.hpp"

#include <algorithm>

namespace patchy {

// Like a placed layer, a filtered group needs transparent space around its
// children. The shared mask records the filter canvas in document coordinates.
inline Rect group_filter_bounds(const Layer& group, Rect content) noexcept {
  const auto* stack = group.smart_filter_stack();
  if (content.empty() || group.artboard() || !stack || !stack->enabled ||
      stack->support != SmartFilterStackSupport::Supported ||
      std::none_of(stack->entries.begin(), stack->entries.end(),
                   [](const auto& entry) { return entry.enabled; })) return content;
  const auto mask = stack->mask.bounds;
  if (mask.empty()) return content;
  const auto extent = [](int a, int w, int b, int h) {
    return std::max(std::int64_t(a) + w, std::int64_t(b) + h) - std::min(a, b);
  };
  const auto width = extent(content.x, content.width, mask.x, mask.width);
  const auto height = extent(content.y, content.height, mask.y, mask.height);
  // A distant or malformed imported mask must not force a huge allocation.
  if (width > (64LL * 1024 * 1024) / height) return content;
  return {std::min(content.x, mask.x), std::min(content.y, mask.y),
          static_cast<int>(width), static_cast<int>(height)};
}

}  // namespace patchy
