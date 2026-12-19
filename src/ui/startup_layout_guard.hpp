#pragma once

#include <QCryptographicHash>
#include <QDataStream>
#include <QFile>
#include <QLockFile>
#include <QSaveFile>
#include <QSettings>
#include <QUuid>
#include <QVariantMap>

namespace patchy::ui {

// A native failure in Qt's restoreState can terminate the process before it
// returns false. Leave a fingerprint only during startup, never a copy of the
// user's full settings. A concurrent instance must not count as a failed run.
class StartupLayoutGuard {
 public:
  StartupLayoutGuard(QSettings& settings, const QString& preset)
      : marker_(settings.fileName() + ".layout-pending"), lock_(marker_ + ".lock") {
    lock_.setStaleLockTime(0);
    if (!lock_.tryLock(0)) return;
    settings.sync();
    if (settings.status() != QSettings::NoError) return;
    const auto layout = readLayout(settings, preset);
    if (layout.isEmpty()) {
      QFile::remove(marker_);
      return;
    }
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    stream << preset << layout;
    if (stream.status() != QDataStream::Ok) return;
    const auto hash = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
    QFile prior(marker_);
    if (prior.open(QIODevice::ReadOnly) && prior.read(hash.size() + 1) == hash) {
      prior.close();
      if (quarantine(settings, layout)) QFile::remove(marker_);
      return;
    }
    prior.close();
    QSaveFile pending(marker_);
    armed_ = pending.open(QIODevice::WriteOnly) && pending.write(hash) == hash.size() && pending.commit();
  }

  ~StartupLayoutGuard() {
    if (armed_) QFile::remove(marker_);
  }

  static bool quarantine(QSettings& settings, const QVariantMap& layout) {
    if (layout.isEmpty()) return false;
    QSettings backup(settings.fileName() + ".layout-" + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".ini",
                     QSettings::IniFormat);
    for (auto it = layout.cbegin(); it != layout.cend(); ++it) backup.setValue(it.key(), it.value());
    backup.sync();
    if (backup.status() != QSettings::NoError) return false;
    for (auto it = layout.cbegin(); it != layout.cend(); ++it) settings.remove(it.key());
    settings.sync();
    return settings.status() == QSettings::NoError;
  }

  static QVariantMap readLayout(const QSettings& settings, const QString& preset) {
    const auto current = "studio/workspaces/layouts/" + preset;
    QVariantMap result;
    for (const auto& key : settings.allKeys()) {
      if (key == current || key == "studio/dockLayout5" || key == "studio/dockTabOrder" ||
          key.startsWith("studio/fold5/") || key.startsWith("studio/activeTab/") ||
          key == "window/normalGeometry" || key == "window/maximized" || key == "window/panelLayoutVersion" ||
          key == "window/hiddenPanels" || key == "window/collapsedPanels" || key == "window/frontPanel" ||
          key == "window/frontPanels" || key == "window/panelOrder" || key == "window/panelGroups" ||
          key == "window/panelSplitterState" || key == "window/panelColumnWidth")
        result.insert(key, settings.value(key));
    }
    return result;
  }

 private:
  QString marker_;
  QLockFile lock_;
  bool armed_ = false;
};

}  // namespace patchy::ui
