#pragma once
#include "ui/zoomable_image_preview.hpp"
#include "ui/theme_qss.hpp"
#include <QCoreApplication>
#include <QDialog>
#include <QLabel>
#include <QIcon>
#include <QScreen>
#include <QShortcut>
#include <QToolButton>

namespace patchy::ui {
inline void show_studio_result(QWidget* owner, const QImage& image, const QIcon& portrait = {}) {
  if (image.isNull()) return;
  auto* viewer = new QDialog(owner, Qt::Dialog | Qt::FramelessWindowHint);
  viewer->setAttribute(Qt::WA_DeleteOnClose);
  viewer->setObjectName("imageStudioQuickLook");
  viewer->setScreen(owner->screen());
  const auto available = owner->screen()->availableGeometry();
  const auto extent = image.size().scaled(available.size() * .94, Qt::KeepAspectRatio).expandedTo({90,90});
  viewer->setFixedSize(extent);
  viewer->move(available.center() - QPoint(extent.width()/2, extent.height()/2));
  auto* picture = new ZoomableImagePreview(viewer);
  picture->setGeometry(viewer->rect());
  picture->set_image(image);
  picture->set_fine_zoom(true);
  if (!portrait.isNull()) {
    auto* badge = new QLabel(viewer);
    badge->setGeometry(10,10,30,30);
    badge->setPixmap(portrait.pixmap(QSize(30,30),viewer->devicePixelRatioF()));
    badge->setAttribute(Qt::WA_TransparentForMouseEvents);
  }
  auto* close = new QToolButton(viewer);
  close->setObjectName("studioResultClose");
  close->setText(QStringLiteral("×"));
  close->setAccessibleName(QCoreApplication::translate("patchy::ui::OpenAiImagesDialog","Close"));
  close->setToolTip(close->accessibleName() + QStringLiteral(" (Esc)"));
  close->setGeometry(extent.width()-44,10,34,34);
  close->setCursor(Qt::PointingHandCursor);
  set_themed_style(*close, QStringLiteral(
      "QToolButton {padding:0;border-radius:17px;font-size:22px;background:@field_bg_large;color:@text_primary;border:1px solid @field_border;}"
      "QToolButton:hover {background:@accent;color:@text_on_accent;}"));
  QObject::connect(close,&QToolButton::clicked,viewer,&QDialog::reject);
  for (auto key : {Qt::Key_Space,Qt::Key_Escape}) {
    auto* shortcut = new QShortcut(QKeySequence(key),viewer);
    shortcut->setAutoRepeat(false);
    QObject::connect(shortcut,&QShortcut::activated,viewer,&QDialog::reject);
  }
  viewer->show();
  viewer->raise();
  viewer->activateWindow();
  picture->setFocus();
}
} // namespace patchy::ui
