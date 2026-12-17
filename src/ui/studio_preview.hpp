#pragma once

#include <QCoreApplication>

namespace patchy::ui {

// Studio test builds carry a fourth version component. Keep their appearance
// choices separate so opening a preview does not change the stable workspace.
inline bool studio_preview_build() {
  return QCoreApplication::applicationVersion().count('.') == 3;
}

inline QString studio_layout_key(const QString& setting) {
  return (studio_preview_build() ? QStringLiteral("studio/preview/")
                                 : QStringLiteral("studio/")) + setting;
}

}  // namespace patchy::ui
