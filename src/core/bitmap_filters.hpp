#pragma once

#include "core/layer_metadata.hpp"
#include "core/smart_object.hpp"
#include "core/vector_shape.hpp"
#include "core/layer.hpp"

namespace patchy {
// A bitmap always owns the paintable source. Text and placed layers already
// carry a rendered preview and must never pass through this path twice.
inline bool bitmap_filter_target(const Layer& layer) {
  return layer.kind() == LayerKind::Pixel && !layer.pixels().empty() &&
         (layer.pixels().format() == PixelFormat::rgba8() || layer.pixels().format() == PixelFormat::rgb8()) &&
         !layer_is_smart_object(layer) && !layer_is_text(layer) && !layer_is_vector_shape(layer);
}

inline bool group_filter_target(const Layer& layer) {
  return layer.kind() == LayerKind::Group && !layer.artboard();
}

inline bool live_filter_target(const Layer& layer) {
  return bitmap_filter_target(layer) || group_filter_target(layer);
}

// Imported JPEGs can use three channels. Expand only the working copy.
inline PixelBuffer bitmap_filter_input(const Layer& layer) {
  const auto& source = layer.pixels();
  if (source.format() != PixelFormat::rgb8()) return source;
  PixelBuffer out(source.width(), source.height(), PixelFormat::rgba8());
  for (int y = 0; y < source.height(); ++y) {
    const auto in = source.row(y);
    auto row = out.row(y);
    for (int x = 0; x < source.width(); ++x) {
      row[4*x] = in[3*x];
      row[4*x+1] = in[3*x+1];
      row[4*x+2] = in[3*x+2];
      row[4*x+3] = 255;
    }
  }
  return out;
}
}  // namespace patchy
