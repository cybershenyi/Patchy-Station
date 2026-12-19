#pragma once

#include <array>
#include <functional>

class QWidget;
class QSpinBox;

namespace patchy::ui {

// Shared by the Levels dialog and channel cutout. Gamma uses hundredths.
struct LevelsInputControl {
  QWidget* graph;
  QSpinBox* gamma;
  std::function<void(const std::array<int, 256>&)> set_histogram;
  std::function<void(int, int, int)> set_levels;
};

LevelsInputControl make_levels_input_control(QWidget* parent, QSpinBox* blackPoint, QSpinBox* whitePoint);

}  // namespace patchy::ui
