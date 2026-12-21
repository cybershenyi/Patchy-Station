#pragma once
#include "core/pixel_tools.hpp"

namespace patchy {
// Resolve the live mask per dab. An offset layer mask may grow as the pen moves.
using MaskTipTarget = std::function<std::pair<PixelBuffer*, Rect>(Rect)>;
Rect paint_mask_tip_segment(Document&, double, double, double, double, const EditOptions&,
                            BrushTipStrokeState&, const MaskTipTarget&);
}
