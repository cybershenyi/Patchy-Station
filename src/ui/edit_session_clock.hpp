#pragma once

#include "formats/metadata/xmp.hpp"
#include "ui/app_settings.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QObject>
#include <QUuid>
#include <QVariant>
#include <QVector>

#include <algorithm>
#include <limits>
#include <utility>

namespace patchy::ui {
class EditSessionClock final : public QObject {
 public:
  struct Session {
    QDateTime started;
    qint64 duration_ms;
  };
  struct History {
    qint64 total_ms = 0;
    QVector<Session> previous;
  };

  explicit EditSessionClock(QObject* canvas, const QString& path)
      : QObject(canvas), opened(!path.isEmpty()), document_id_(localDocumentId(path)) {
    setObjectName(QStringLiteral("editSessionClock"));
  }
  static EditSessionClock* forCanvas(QObject* canvas) {
    return canvas ? static_cast<EditSessionClock*>(canvas->findChild<QObject*>(
        QStringLiteral("editSessionClock"), Qt::FindDirectChildrenOnly)) : nullptr;
  }
  void setActive(bool active) {
    if (active == interval_.isValid()) return;
    if (active) interval_.start();
    else { accumulated_ += interval_.elapsed(); interval_.invalidate(); }
  }
  qint64 elapsed() const { return accumulated_ + (interval_.isValid() ? interval_.elapsed() : 0); }
  qint64 documentElapsed() const { return elapsed() - segment_offset_; }
  const QDateTime& documentStart() const { return segment_start_; }

  // Kept for the metadata viewer only. Session history never imports or updates this tag.
  static constexpr std::string_view xmp_namespace = "https://github.com/ikun2027/Patchy-Pro/ns/1.0/";
  static constexpr std::string_view xmp_property = "EditingTimeMilliseconds";
  static qint64 read(const metadata::XmpPacket& packet) {
    bool ok = false;
    const auto value = QString::fromStdString(packet.text(xmp_namespace, xmp_property)).toLongLong(&ok);
    return ok ? std::max<qint64>(0, value) : 0;
  }
  static bool isPsd(const QString& path) {
    const auto extension = QFileInfo(path).suffix().toLower();
    return extension == QStringLiteral("psd") || extension == QStringLiteral("psb");
  }
  // The project ledger may still read the aggregate from older versions. New writes go
  // only to the history namespace below; the old key cannot identify individual sessions.
  static QString checkpointKey(const QString& path) {
    const QFileInfo file(path);
    const auto canonical = file.canonicalFilePath();
    return QStringLiteral("studio/editTime/") + digest(canonical.isEmpty() ? file.absoluteFilePath() : canonical);
  }

  // Call these only for an actual open/save/rename path, not a path read from metadata.
  static QString localDocumentId(const QString& path) { return idForVersion(versionId(path)); }
  static void followRename(const QString& old_id, const QString& new_path) {
    if (!old_id.isEmpty()) {
      auto settings = app_settings();
      bindVersion(settings, versionId(new_path), old_id);
    }
  }
  static bool isInPlaceSave(const QString& old_path, const QString& new_path) {
    if (old_path.isEmpty()) return false;
    const QFileInfo old_file(old_path), new_file(new_path);
    if (old_file.absoluteFilePath() == new_file.absoluteFilePath()) return true;
    const auto old_canonical = old_file.canonicalFilePath();
    return !old_canonical.isEmpty() && old_canonical == new_file.canonicalFilePath();
  }
  void savedTo(const QString& path, bool in_place) {
    const auto version = versionId(path);
    auto settings = app_settings();
    if (in_place && !document_id_.isEmpty() && !version.isEmpty()) {
      // The writer atomically replaces the file. Only a known in-place save may carry
      // history across that replacement; Save As is a different document identity.
      bindVersion(settings, version, document_id_);
    } else {
      switchDocument(settings, idForVersion(version));
    }
    writeCheckpoint(settings);
  }
  void reloadedFrom(const QString& path) {
    auto settings = app_settings();
    switchDocument(settings, localDocumentId(path));
  }

  void checkpoint() const {
    if (document_id_.isEmpty()) return;
    auto settings = app_settings();
    writeCheckpoint(settings);
  }
  History history() const {
    History result;
    result.total_ms = documentElapsed();
    if (document_id_.isEmpty()) return result;
    auto settings = app_settings();
    settings.beginGroup(sessionGroup(document_id_));
    for (const auto& key : settings.childKeys()) {
      if (key == session_id_) continue;  // Its latest duration is already counted live.
      const auto value = settings.value(key).toList();
      const auto started = QDateTime::fromString(value.value(0).toString(), Qt::ISODateWithMs);
      bool ok = false;
      const auto duration_ms = value.value(1).toLongLong(&ok);
      if (!started.isValid() || !ok || duration_ms < 0) continue;
      result.previous.append(Session{started.toLocalTime(), duration_ms});
      result.total_ms += std::min(duration_ms, std::numeric_limits<qint64>::max() - result.total_ms);
    }
    std::stable_sort(result.previous.begin(), result.previous.end(), [](const Session& a, const Session& b) {
      return a.started > b.started;
    });
    return result;
  }
  qint64 total() const { return history().total_ms; }
  static QString duration(qint64 ms) {
    const auto s = ms / 1000;
    return QStringLiteral("%1:%2:%3").arg(s/3600).arg(s/60%60,2,10,QChar('0')).arg(s%60,2,10,QChar('0'));
  }
  const QDateTime start = QDateTime::currentDateTime();
  const bool opened;
  QVector<qint64> laps;

 private:
  void writeCheckpoint(QSettings& settings) const {
    if (document_id_.isEmpty()) return;
    settings.setValue(sessionGroup(document_id_) + QLatin1Char('/') + session_id_,
                      QVariantList{segment_start_.toUTC().toString(Qt::ISODateWithMs), documentElapsed()});
  }
  static QString digest(const QString& text) {
    return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex());
  }
  static QString versionId(const QString& path) {
    if (!isPsd(path)) return {};
    const QFileInfo file(path);
    if (!file.isFile()) return {};
    const auto canonical = file.canonicalFilePath();
    const auto modified = file.lastModified();
    const auto born = file.birthTime();
    if (canonical.isEmpty() || !modified.isValid()) return {};
    // Conservative version identity: never infer sameness from a basename, XMP, or
    // path alone. Only Patchy's own saves and renames explicitly link versions.
    return digest(QStringLiteral("%1\n%2\n%3\n%4").arg(file.size())
        .arg(modified.toMSecsSinceEpoch()).arg(born.isValid() ? born.toMSecsSinceEpoch() : 0).arg(canonical));
  }
  static QString aliasKey(const QString& version) {
    return QStringLiteral("studio/editHistory/v1/versions/") + version;
  }
  static QString sessionGroup(const QString& id) { return QStringLiteral("studio/editHistory/v1/sessions/") + id; }
  static QString idForVersion(const QString& version) {
    if (version.isEmpty()) return {};
    auto settings = app_settings();
    return settings.value(aliasKey(version), version).toString();
  }
  static void bindVersion(QSettings& settings, const QString& version, const QString& document_id) {
    if (version.isEmpty() || version == document_id) return;
    // Don't shadow an existing version's history or replace its binding.
    if (settings.contains(aliasKey(version))) return;
    settings.beginGroup(sessionGroup(version));
    const bool already_recorded = !settings.childKeys().isEmpty();
    settings.endGroup();
    if (!already_recorded) settings.setValue(aliasKey(version), document_id);
  }
  void switchDocument(QSettings& settings, QString document_id) {
    if (document_id == document_id_) return;
    if (!document_id_.isEmpty()) {
      writeCheckpoint(settings);
      segment_offset_ = elapsed();
      segment_start_ = QDateTime::currentDateTime();
      session_id_ = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    document_id_ = std::move(document_id);
  }

  QElapsedTimer interval_;
  qint64 accumulated_ = 0;
  QString document_id_;
  qint64 segment_offset_ = 0;
  QDateTime segment_start_ = start;
  QString session_id_ = QUuid::createUuid().toString(QUuid::WithoutBraces);
};
}  // namespace patchy::ui
