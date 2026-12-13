#pragma once
#include <QObject>
#include <QString>
class QWidget;
class QFile;
namespace patchy::ui {
class StudioControls : public QObject {
  Q_OBJECT
 public:
  static StudioControls& instance();
  void set_scale(int percent);
 signals:
  void scale_changed(int percent);
};
QString studio_archive_root();
QString studio_today_psd_directory();
bool reserve_studio_file(QFile& file, const QString& directory, const QString& stem, const QString& suffix);
QString studio_export_folder();
QString manual_export_folder();
void set_studio_export_folder(const QString& directory);
bool configure_studio_folders(QWidget* parent);
QWidget* studio_scale_control(QWidget* parent);
void studio_dialog_title(QWidget* dialog);
}  // namespace patchy::ui
