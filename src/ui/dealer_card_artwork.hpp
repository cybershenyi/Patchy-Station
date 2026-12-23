#pragma once

#include "formats/zip_entry_reader.hpp"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStringList>
#include <QStringView>
#include <QUrl>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace patchy::ui::dealer_card {

inline constexpr qint64 max_bytes = 12 * 1024 * 1024;
inline constexpr qint64 max_pack_bytes = 80 * 1024 * 1024;
inline constexpr std::size_t max_pack_entries = 1024;
inline constexpr std::size_t max_path_bytes = 1024;
inline constexpr int max_path_depth = 12;
inline constexpr int max_github_redirects = 1;
inline constexpr int max_edge = 4096;
inline constexpr qint64 max_pixels = 12'000'000;

// These are complete, already framed card backs. The separate front ornaments
// still belong to the controls side of the card.
inline QString default_filename(const QString& model) {
  return model == "seed" ? QStringLiteral("seed-C.webp")
                         : QStringLiteral("dealer-default-") + model + QStringLiteral(".webp");
}

inline QString front_filename(const QString& model) {
  return model == "relay" ? QStringLiteral("front-relay-C.png")
                          : QStringLiteral("front-") + model + QStringLiteral(".png");
}

inline QString candidate_path(const QString& app_data, const QString& model) {
  if (app_data.isEmpty() || model != "seed") return {};
  return QDir(app_data).filePath(QStringLiteral("dealer-card-candidates/seed/original-seed-C-revised.webp"));
}

inline QString custom_path(const QString& app_data, const QString& seat) {
  if (app_data.isEmpty() || seat.isEmpty()) return {};
  const auto key = QCryptographicHash::hash(seat.toUtf8(), QCryptographicHash::Sha256).toHex();
  return QDir(app_data).filePath(QStringLiteral("dealer-card-backs/") + QString::fromLatin1(key) + QStringLiteral(".png"));
}

inline QUrl download_url(const QString& input) {
  if (input.size() > 4096) return {};
  const QUrl url(input.trimmed(), QUrl::StrictMode);
  if (!url.isValid() || url.scheme() != "https" || url.host().isEmpty() ||
      url.authority(QUrl::FullyEncoded).contains(u'@') || url.hasFragment()) return {};
  return url;
}

inline QUrl github_asset_redirect(const QUrl& from, const QUrl& target, int redirects) {
  if (redirects >= max_github_redirects || from.host() != "github.com" || from.port(443) != 443 ||
      from.scheme() != "https" || from.authority(QUrl::FullyEncoded).contains(u'@')) return {};
  static const QRegularExpression release_path(QStringLiteral(
      R"(^/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+/releases/download/[^/]+/[^/]+$)"));
  static const QRegularExpression asset_path(QStringLiteral(
      R"(^/github-production-release-asset(?:-[0-9a-f]{6})?/[0-9]+/[a-fA-F0-9-]+$)"));
  const auto to = download_url(target.toString(QUrl::FullyEncoded));
  if (!release_path.match(from.path(QUrl::FullyEncoded)).hasMatch() ||
      to.host() != "release-assets.githubusercontent.com" || to.port(443) != 443 ||
      !asset_path.match(to.path(QUrl::FullyEncoded)).hasMatch()) return {};
  return to;
}

inline QByteArray raster_format(const QByteArray& bytes) {
  // Select only raster decoders, based on bytes rather than extension or Content-Type.
  if (bytes.startsWith("\x89PNG\r\n\x1a\n")) return "png";
  if (bytes.startsWith("\xff\xd8\xff")) return "jpeg";
  if (bytes.size() >= 12 && bytes.startsWith("RIFF") && bytes.sliced(8, 4) == "WEBP") return "webp";
  if (bytes.startsWith("BM")) return "bmp";
  return {};
}

inline QImage decode_single_image(const QByteArray& bytes) {
  if (bytes.isEmpty() || bytes.size() > max_bytes) return {};
  const auto format = raster_format(bytes);
  if (format.isEmpty()) return {};
  QBuffer buffer;
  buffer.setData(bytes);
  buffer.open(QIODevice::ReadOnly);
  QImageReader reader(&buffer, format);
  reader.setAutoDetectImageFormat(false);
  reader.setAutoTransform(true);
  const auto size = reader.size();
  if (size.isEmpty() || size.width() > max_edge || size.height() > max_edge ||
      qint64(size.width()) * size.height() > max_pixels || reader.imageCount() > 1) return {};
  auto image = reader.read();
  if (image.isNull() || image.width() > max_edge || image.height() > max_edge ||
      qint64(image.width()) * image.height() > max_pixels) return {};
  return image;
}

inline QByteArray read_local_payload(const QString& path, qint64 limit = max_bytes) {
  // Check for regular files before opening (a named pipe can block on open).
  if (path.isEmpty() || !QFileInfo(path).isFile()) return {};
  QFile input(path);
  if (!input.open(QIODevice::ReadOnly) || input.size() > limit) return {};
  const auto bytes = input.read(limit + 1);
  if (input.error() != QFileDevice::NoError || bytes.size() > limit) return {};
  return bytes;
}

inline QImage read_local(const QString& path) {
  return decode_single_image(read_local_payload(path));
}

inline bool zip_payload(const QByteArray& bytes) {
  return bytes.startsWith("PK\x03\x04") || bytes.startsWith("PK\x05\x06");
}

inline QString library_path(const QString& app_data) {
  return app_data.isEmpty() ? QString() : QDir(app_data).filePath(QStringLiteral("dealer-card-library/supplemental.zip"));
}

// Never follow an imported folder, or remove anything except app-owned copies.
inline bool clear_imports(const QString& root) {
  if (root.isEmpty()) return false;
  bool ok = true;
  for (const auto& name : {QStringLiteral("dealer-card-library"), QStringLiteral("dealer-card-backs")}) {
    const QDir dir(QDir(root).filePath(name));
    if (QFileInfo(dir.path()).isSymLink()) { ok = false; continue; }
    if (!dir.exists()) continue;
    if (!dir.isReadable()) { ok = false; continue; }
    static const QRegularExpression seat("^[a-f0-9]{64}[.]png$");
    for (const auto& entry : dir.entryInfoList(QDir::Files | QDir::NoSymLinks)) {
      if (name == "dealer-card-library" ? entry.fileName() != "supplemental.zip" : !seat.match(entry.fileName()).hasMatch()) continue;
      if (!QFile::remove(entry.absoluteFilePath())) ok = false;
    }
  }
  return ok;
}

inline bool save_library(const QString& path, const QByteArray& bytes) {
  if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath())) return false;
  QSaveFile output(path);
  return output.open(QIODevice::WriteOnly) && output.write(bytes) == bytes.size() && output.commit();
}

// Exact groups confirmed in the supplied pack. No number-only, substring or filename matching.
inline constexpr std::pair<const char*, const char*> pack_groups[] = {
      {"01 豆包 Seedream", "seed"}, {"02 GPT", "openai"}, {"03 Grok", "grok"},
      {"04 Claude", "claude"}, {"05 DeepSeek", "deepseek"}, {"06 小米 MiMo", "mimo"},
      {"07 千问 Qwen", "qwen"}, {"08 腾讯混元", "hunyuan"}, {"09 Gemini", "gemini"},
      {"10 Kimi", "kimi"}, {"11 智谱 GLM", "glm"}, {"12 MiniMax", "minimax"},
      {"13 FLUX", "flux"}, {"14 百度文心 ERNIE", "baidu"}, {"15 自定义中转站", "relay"},
  };

inline QString pack_group_model(const QString& name) {
  for (const auto& [group, model] : pack_groups)
    if (name == QString::fromUtf8(group)) return QString::fromLatin1(model);
  return {};
}

inline QString checked_pack_path(std::string_view raw, bool directory) {
  if (raw.size() > max_path_bytes) throw std::runtime_error("Invalid card pack path");
  if (directory && raw.ends_with('/')) raw.remove_suffix(1);
  if (!formats::safe_zip_entry_path(raw)) throw std::runtime_error("Invalid card pack path");
  const auto path = QString::fromUtf8(raw.data(), static_cast<qsizetype>(raw.size()));
  const auto utf8 = path.toUtf8();
  if (std::string_view(utf8.constData(), utf8.size()) != raw) throw std::runtime_error("Invalid card pack UTF-8");
  const auto parts = path.split(u'/');
  if (parts.size() > max_path_depth) throw std::runtime_error("Card pack nested too deeply");
  for (const auto& part : parts) {
    if (part.isEmpty() || part.endsWith(u'.') || part.endsWith(u' ')) throw std::runtime_error("Invalid card pack path");
    for (const auto c : part) {
      if (c.category() == QChar::Other_Control || c.category() == QChar::Other_Format ||
          c.category() == QChar::Separator_Line || c.category() == QChar::Separator_Paragraph ||
          QStringView(u"<>\"|?*").contains(c)) throw std::runtime_error("Invalid card pack path");
    }
  }
  return path;
}

class CardPack {
 public:
  explicit CardPack(QByteArray bytes) : bytes_(std::move(bytes)) {
    if (bytes_.size() > max_pack_bytes || !zip_payload(bytes_)) throw std::runtime_error("Invalid card pack ZIP");
    reader_ = std::make_unique<formats::ZipEntryReader>(
        std::span(reinterpret_cast<const std::uint8_t*>(bytes_.constData()), static_cast<std::size_t>(bytes_.size())),
        formats::ZipReaderMessages{"Invalid card pack ZIP", "Card pack limit exceeded", "Unsupported card pack entry",
                                   "Damaged card pack entry"},
        formats::ZipReaderLimits{max_bytes, max_pack_bytes, max_pack_entries});
    for (const auto& entry : reader_->directory_entries(max_path_bytes)) {
      if (entry.is_unix_special) throw std::runtime_error("Unsupported card pack entry");
      add(checked_pack_path(entry.name, entry.is_directory), entry.is_directory);
    }
    index_cards();
  }

  explicit CardPack(const QString& folder) {
    const QFileInfo root(folder);
    if (!root.isDir() || root.isSymLink() || (root_ = root.canonicalFilePath()).isEmpty())
      throw std::runtime_error("Invalid card pack directory");
    scan_directory({});
    index_cards();
  }

  CardPack(const CardPack&) = delete;
  CardPack& operator=(const CardPack&) = delete;

  QStringList paths_for(const QString& model) const {
    QStringList paths;
    if (!model.isEmpty()) {
      for (const auto& candidate : candidates_)
        if (model == candidate.model) paths.push_back(candidate.path);
    }
    return paths;
  }

  QStringList all_paths() const {
    QStringList paths;
    for (const auto& candidate : candidates_) paths.push_back(candidate.path);
    return paths;
  }

  // Show variant folders and filename without a common wrapper or model group.
  QString candidate_label(const QString& path) const { return path.section(u'/', group_index_ + 1); }

  // Import verifies candidate CRCs and raster signatures, not the unrelated
  // HTML/GIF/etc. Only manually selected candidates are decoded at use time.
  bool verify_zip_cards() {
    if (!reader_ || candidates_.empty()) return false;
    for (const auto& candidate : candidates_)
      if (raster_format(read_candidate(candidate.path)).isEmpty()) return false;
    return true;
  }

  QImage preview(const QString& path) {
    if (std::none_of(candidates_.begin(), candidates_.end(), [&](const auto& candidate) { return candidate.path == path; }))
      return {};
    try {
      return decode_single_image(read_candidate(path));
    } catch (const std::runtime_error&) {
      return {};
    }
  }

 private:
  struct Path { QString name; bool directory; };
  struct Candidate { QString model; QString path; };

  void add(const QString& path, bool directory) {
    if (seen_.contains(path)) throw std::runtime_error("Duplicate card pack path");
    seen_.insert(path);
    paths_.push_back({path, directory});
  }

  void scan_directory(const QString& prefix) {
    const auto dir = prefix.isEmpty() ? root_ : QDir(root_).filePath(prefix);
    if (!prefix.isEmpty() && QFileInfo(dir).canonicalFilePath() != dir)
      throw std::runtime_error("Invalid card pack directory");
    QDirIterator it(dir, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    while (it.hasNext()) {
      it.next();
      if (++directory_entries_ > max_pack_entries) throw std::runtime_error("Card pack limit exceeded");
      const auto file = it.fileInfo();
      if (file.isSymLink() || (!file.isDir() && !file.isFile())) continue;
      const auto name = file.fileName();
      const auto raw = (prefix.isEmpty() ? name : prefix + u'/' + name).toUtf8();
      const auto relative = checked_pack_path(std::string_view(raw.constData(), raw.size()), file.isDir());
      add(relative, file.isDir());
      if (file.isDir()) scan_directory(relative);
    }
  }

  void index_cards() {
    const auto root_note = [](const Path& path) {
      // Bundlers may put credits beside the wrapper; such files are neither
      // considered image candidates nor opened by the importer.
      return !path.directory && (path.name == QStringLiteral("CREDITS.md") ||
          path.name == QStringLiteral("NOTICE.md") || path.name == QStringLiteral("LICENSE.txt"));
    };
    const auto first = std::find_if_not(paths_.begin(), paths_.end(), root_note);
    if (first == paths_.end()) return;
    const auto top = first->name.section(u'/', 0, 0);
    static const QRegularExpression numbered(QStringLiteral(R"(^[0-9]{2} )"));
    const bool wrapped = !numbered.match(top).hasMatch() &&
        std::all_of(paths_.begin(), paths_.end(), [&](const Path& path) {
          return root_note(path) || (path.directory && path.name == top) || path.name.startsWith(top + u'/');
        });
    group_index_ = wrapped ? 1 : 0;
    for (const auto& path : paths_) {
      if (path.directory || path.name.count(u'/') <= group_index_) continue;
      const auto model = pack_group_model(path.name.section(u'/', group_index_, group_index_));
      const auto extension = QFileInfo(path.name).suffix().toLower();
      if (!model.isEmpty() && (extension == "webp" || extension == "png" || extension == "jpeg" ||
                              extension == "jpg" || extension == "bmp")) candidates_.push_back({model, path.name});
    }
    std::sort(candidates_.begin(), candidates_.end(), [](const auto& a, const auto& b) { return a.path < b.path; });
  }

  QByteArray read_candidate(const QString& path) {
    if (reader_) {
      const auto data = reader_->extract(path.toUtf8().toStdString(), max_bytes);
      return data && !data->empty() ? QByteArray(reinterpret_cast<const char*>(data->data()), data->size()) : QByteArray();
    }
    const auto full_path = QDir(root_).filePath(path);
    const QFileInfo file(full_path);
    if (file.isSymLink() || file.canonicalFilePath() != full_path) return {};
    const auto bytes = read_local_payload(full_path, std::min(max_bytes, local_remaining_));
    local_remaining_ -= bytes.size();
    return bytes;
  }

  const QByteArray bytes_;  // must outlive the reader's span
  std::unique_ptr<formats::ZipEntryReader> reader_;
  QString root_;
  QSet<QString> seen_;
  std::vector<Path> paths_;
  std::vector<Candidate> candidates_;
  int group_index_ = 0;
  std::size_t directory_entries_ = 0;
  qint64 local_remaining_ = max_pack_bytes;
};

inline bool restore_custom(const QString& path) {
  return path.isEmpty() || !QFileInfo::exists(path) || QFile::remove(path);
}

inline bool save_custom(const QString& path, const QImage& image) {
  if (path.isEmpty() || image.isNull() || !QDir().mkpath(QFileInfo(path).absolutePath())) return false;
  const auto fitted = image.width() > 1060 || image.height() > 1484
      ? image.scaled(QSize(1060, 1484), Qt::KeepAspectRatio, Qt::SmoothTransformation) : image;
  const auto card = fitted.convertToFormat(QImage::Format_RGBA8888);
  QSaveFile output(path);
  return output.open(QIODevice::WriteOnly) && card.save(&output, "PNG") && output.commit();
}

} // namespace patchy::ui::dealer_card
