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
#include <QPushButton>
#include <QButtonGroup>
#include <QBoxLayout>
#include <QMenu>
#include <functional>

namespace patchy::ui {
inline void show_studio_result(QWidget* owner, const QImage& image, const QIcon& portrait, const QImage& reference,
    const QString& singleLabel,const QString& compareLabel,const QString& details,
    const QList<QPushButton*>& actions,std::function<void()> select) {
  if (image.isNull()) return;
  auto* viewer = new QDialog(owner, Qt::Dialog | Qt::FramelessWindowHint);
  viewer->setAttribute(Qt::WA_DeleteOnClose);
  viewer->setObjectName("imageStudioQuickLook");
  viewer->setScreen(owner->screen());
  const auto available = owner->screen()->availableGeometry();
  auto* layout=new QVBoxLayout(viewer);
  layout->setContentsMargins(6,4,6,4);
  auto* header=new QHBoxLayout;
  layout->addLayout(header);
  auto* badge=new QLabel(viewer);
  badge->setPixmap(portrait.pixmap(QSize(26,26),viewer->devicePixelRatioF()));
  auto* left=new QWidget(viewer);
  auto* leading=new QHBoxLayout(left);
  leading->setContentsMargins(0,0,0,0);
  leading->addWidget(badge);
  leading->addStretch();
  header->addWidget(left);
  header->addStretch();
  auto* group=new QButtonGroup(viewer);
  auto* single=new QPushButton(singleLabel,viewer);
  auto* compare=new QPushButton(compareLabel,viewer);
  for (auto* button:{single,compare}) {
    button->setCheckable(true);
    button->setAutoDefault(false);
    group->addButton(button);
    header->addWidget(button);
  }
  single->setChecked(true);
  compare->setEnabled(!reference.isNull());
  auto* images=new QHBoxLayout;
  layout->addLayout(images,1);
  auto* original=new ZoomableImagePreview(viewer);
  auto* picture=new ZoomableImagePreview(viewer);
  for (auto* v:{original,picture}) {
    images->addWidget(v,1);
    v->set_fine_zoom(true);
  }
  original->hide();
  if (!reference.isNull()) original->set_image(reference);
  picture->set_image(image);
  auto fit=[=](bool both){
    original->setVisible(both);
    auto bounds=available.size()*.94;
    bounds.setHeight(std::max(100,bounds.height()-84));
    auto size=image.size().scaled(bounds,Qt::KeepAspectRatio);
    if (both) size=bounds;
    size.setWidth(std::max(size.width(),std::min(580,bounds.width())));
    size.rheight()+=84;
    viewer->resize(size);
    viewer->move(available.center()-viewer->rect().center());
  };
  QObject::connect(compare,&QPushButton::toggled,viewer,fit);
  auto* footer=new QHBoxLayout;
  layout->addLayout(footer);
  auto* info=new QLabel(details,viewer);
  info->setTextFormat(Qt::PlainText);
  info->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
  info->setToolTip(details);
  footer->addWidget(info,1);
  auto* right=new QWidget(viewer);
  auto* trailing=new QHBoxLayout(right);
  trailing->setContentsMargins(0,0,0,0);
  trailing->addStretch();
  header->addStretch();
  header->addWidget(right);
  auto* menu=new QMenu(picture);
  for (auto* action:actions) {
    const auto trigger=[=]{
      select();
      if (action==actions.first() || action==actions.last()) viewer->hide();
      action->click();
      if (!viewer->isVisible()) viewer->close();
    };
    auto* entry=menu->addAction(action->text(),viewer,trigger);
    entry->setEnabled(action->isEnabled());
    if (action==actions.last()) continue;
    auto* b=new QPushButton(action->text(),viewer);
    b->setAutoDefault(false);
    b->setEnabled(action->isEnabled());
    if (action==actions.first()) leading->insertWidget(1,b);
    else trailing->addWidget(b);
    QObject::connect(b,&QPushButton::clicked,viewer,trigger);
  }
  picture->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(picture,&QWidget::customContextMenuRequested,viewer,[=](QPoint pos){menu->popup(picture->mapToGlobal(pos));});
  auto* close = new QToolButton(viewer);
  close->setObjectName("studioResultClose");
  close->setText(QStringLiteral("×"));
  close->setAccessibleName(QCoreApplication::translate("patchy::ui::OpenAiImagesDialog","Close"));
  close->setToolTip(close->accessibleName() + QStringLiteral(" (Esc)"));
  close->setFixedSize(34,34);
  trailing->addWidget(close);
  left->setFixedWidth(right->sizeHint().expandedTo(left->sizeHint()).width());
  right->setFixedWidth(left->width());
  fit(false);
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
