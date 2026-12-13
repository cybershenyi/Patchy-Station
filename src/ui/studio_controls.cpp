#include <QFile>
#include <QFileInfo>
#include <QDate>
#include "ui/studio_controls.hpp"
#include "ui/theme_qss.hpp"
#include <QFrame>
#include "ui/app_settings.hpp"
#include "ui/main_window_shared.hpp"
#include "ui/dialog_utils.hpp"
#include <algorithm>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QStandardPaths>
#include <QSpinBox>
#include <QLabel>
#include <QToolButton>
#include <QPushButton>
#include <QVBoxLayout>
#include <QSignalBlocker>
#ifdef Q_OS_MACOS
#include <QGuiApplication>
#include <QWindow>
#include <QtGui/private/qhighdpiscaling_p.h>
#include <qpa/qplatformwindow.h>
#include <qpa/qwindowsysteminterface.h>
#endif
namespace patchy::ui {
StudioControls& StudioControls::instance() {
  static StudioControls shared;
  return shared;
}
void StudioControls::set_scale(int percent) {
  const auto value = std::clamp(percent, kMinGuiScalePercent, kMaxGuiScalePercent);
  if (value == stored_gui_scale_percent()) return;
  set_stored_gui_scale_percent(value);
#ifdef Q_OS_MACOS
  QHighDpiScaling::setGlobalFactor(value / 100.);
  // Cocoa only reports scale changes caused by moving between displays. Notify Qt
  // about this user-selected factor as well, including the new logical window size.
  for (auto* window : QGuiApplication::allWindows()) {
    if (!window->handle()) continue;
    QWindowSystemInterface::handleWindowDevicePixelRatioChanged<QWindowSystemInterface::SynchronousDelivery>(window);
    QWindowSystemInterface::handleGeometryChange<QWindowSystemInterface::SynchronousDelivery>(
        window, window->handle()->geometry());
  }
#endif
  emit scale_changed(value);
}
static QString desktop() { return QStandardPaths::writableLocation(QStandardPaths::DesktopLocation); }
QString studio_archive_root() { return app_settings().value("studio/archiveRoot", desktop()).toString(); }
QString studio_today_psd_directory() {
  return QDir(studio_archive_root()).filePath(QDate::currentDate().toString("yyyy-MM/yyyy.MM.dd"));
}
bool reserve_studio_file(QFile& file, const QString& directory, const QString& stem, const QString& suffix) {
  for (int n=1; ; ++n) {
    const QString name = n==1 ? stem : stem + QStringLiteral(" (%1)").arg(n);
    file.setFileName(QDir(directory).filePath(name + "." + suffix));
    if (file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) { file.close(); return true; }
    const QFileInfo conflict(file.fileName());
    if (!conflict.exists() && !conflict.isSymLink()) return false;
  }
}
QString studio_export_folder() {
  return app_settings().value("studio/imageExportRoot", QDir(desktop()).filePath("PS导出")).toString();
}
QString manual_export_folder() {
  return app_settings().value("studio/manualExportRoot", studio_export_folder()).toString();
}
void set_studio_export_folder(const QString& directory) {
  app_settings().setValue("studio/imageExportRoot", QDir(directory).absolutePath());
}
bool configure_studio_folders(QWidget* parent) {
  QDialog dlg(parent);
  dlg.setWindowTitle(QObject::tr("Folders"));
  studio_dialog_title(&dlg);
  auto* layout = new QVBoxLayout(&dlg);
  auto* enabled = new QCheckBox(QObject::tr("Archive PSDs by month and day"));
  enabled->setChecked(app_settings().value("studio/archiveDaily", true).toBool());
  layout->addWidget(enabled);
  QString root = studio_archive_root(), output = studio_export_folder();
  const auto path_button = [&](QString& path) {
    auto* button = new QPushButton(QDir::toNativeSeparators(path));
    layout->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, &dlg, [&dlg, &path, button] {
      const auto folder = get_existing_directory(&dlg, dlg.windowTitle(), path);
      if (!folder.isEmpty()) {
        path = folder;
        button->setText(QDir::toNativeSeparators(path));
      }
    });
    return button;
  };
  path_button(root);
  layout->addWidget(new QLabel(QObject::tr("Default export folder")));
  path_button(output);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
  if (dlg.exec() != QDialog::Accepted) return false;
  auto settings = app_settings();
  settings.setValue("studio/archiveDaily", enabled->isChecked());
  settings.setValue("studio/archiveRoot", root);
  set_studio_export_folder(output);
  return true;
}
QWidget* studio_scale_control(QWidget* parent) {
  auto* box = new QFrame(parent);
  box->setObjectName("welcomeScaleGroup");
  box->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  set_themed_style(*box, QStringLiteral(
      "QFrame#welcomeScaleGroup { background:@panel_inset_bg; border:1px solid @field_border; border-radius:8px; }"
      "QFrame#welcomeScaleGroup QLabel { background:transparent; }"
      "QFrame#welcomeScaleGroup QSpinBox:!focus { background:transparent; border:1px solid transparent; }"));
  auto* layout = new QHBoxLayout(box);
  layout->setContentsMargins(10, 2, 4, 2);
  layout->setSpacing(2);
  auto* title = new QLabel(QObject::tr("Interface Scale"));
  bind_translated_text(title, "Interface Scale", "QObject");
  layout->addWidget(title);
  auto* minus = new QToolButton;
  minus->setText("−");
  layout->addWidget(minus);
  auto* field = new QSpinBox(box);
  field->setObjectName("homeInterfaceScale");
  field->setRange(kMinGuiScalePercent, kMaxGuiScalePercent);
  field->setButtonSymbols(QAbstractSpinBox::NoButtons);
  field->setKeyboardTracking(false);
  field->setSuffix("%");
  field->setAlignment(Qt::AlignCenter);
  field->setMinimumWidth(field->fontMetrics().horizontalAdvance("300%") + 18);
  field->setValue(stored_gui_scale_percent());
  field->setAccessibleName(title->text());
  layout->addWidget(field);
  auto* plus = new QToolButton(box);
  plus->setText("+");
  layout->addWidget(plus);
  auto& controls = StudioControls::instance();
  QObject::connect(field, &QSpinBox::valueChanged, &controls, &StudioControls::set_scale);
  QObject::connect(minus, &QToolButton::clicked, box, [field] { field->setValue(field->value() - kGuiScaleStepPercent); });
  QObject::connect(plus, &QToolButton::clicked, box, [field] { field->setValue(field->value() + kGuiScaleStepPercent); });
  QObject::connect(&controls, &StudioControls::scale_changed, box, [field](int percent) {
    QSignalBlocker block(field);
    field->setValue(percent);
  });
  return box;
}
#ifndef Q_OS_MACOS
void studio_dialog_title(QWidget*) {}
#endif
}  // namespace patchy::ui
