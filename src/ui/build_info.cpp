#include "ui/build_info.hpp"

#include "patchy_build_stamp.hpp"

namespace patchy::ui {

QString build_timestamp_text() {
  // PATCHY_BUILD_STAMP is "yyyy-MM-dd HH:mm" in the build machine's local
  // wall clock, written into a generated header that the patchy_build_stamp
  // rule refreshes after source/build inputs change or packaging requests it.
  // Unchanged builds reuse the binary and its date.
  return QStringLiteral(PATCHY_BUILD_STAMP);
}

}  // namespace patchy::ui
