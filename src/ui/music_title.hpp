#pragma once

#include <QLabel>
#include <QLayout>
#include <QMenu>
#include <QScreen>
#include <QTextLayout>
#include <QWidgetAction>

namespace patchy::ui {

// Use explicit lines because QMenu caches QWidgetAction sizes and does not
// negotiate height-for-width when playback supplies a new title.
inline QString wrapped_track_name(const QString& title, const QFont& font, int width) {
  QTextLayout layout(title, font);
  QTextOption option;
  option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
  layout.setTextOption(option);
  QStringList lines;
  layout.beginLayout();
  for (;;) {
    auto line = layout.createLine();
    if (!line.isValid()) break;
    line.setLineWidth(std::max(1, width));
    lines.append(title.mid(line.textStart(), line.textLength()));
  }
  layout.endLayout();
  return lines.join(QLatin1Char('\n'));
}

inline void update_track_name(QLabel* heading, QWidgetAction* action, const QString& title) {
  auto* player = heading->parentWidget();
  auto* menu = qobject_cast<QMenu*>(action->parent());
  const int width = std::max(280, heading->fontMetrics().horizontalAdvance(QLatin1Char('M')) * 24);
  heading->setTextFormat(Qt::PlainText);
  heading->setText(wrapped_track_name(title, heading->font(), width - 4));
  heading->setToolTip(title);
  heading->setAccessibleName(title);
  heading->setMinimumWidth(width);
  heading->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  player->layout()->activate();
  player->updateGeometry();
  const int bottom = menu->geometry().bottom();
  action->setData(title);
  if (menu->isVisible()) {
    menu->resize(menu->sizeHint());
    const auto room = menu->screen()->availableGeometry();
    menu->move(menu->x(), std::max(room.top(), bottom + 1 - menu->height()));
  }
}

}  // namespace patchy::ui
