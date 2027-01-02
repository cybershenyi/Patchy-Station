#include <QSettings>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QUuid>
#include "ui/openai_images.hpp"
#include "ui/localization.hpp"
#include "ui/app_settings.hpp"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <QJsonArray>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QThread>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <limits>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wincred.h>
#elif defined(Q_OS_MACOS)
#include <Security/Security.h>
#endif

namespace patchy::ui::openai {
namespace {

// Messages here are shown in the dialog, so they use its translation context, spelled as a
// literal at each call so lupdate extracts them (docs/localization.md).

constexpr int kReferenceMaxEdge = kMaxRequestEdge;
constexpr int kTransferTimeoutMs = 6 * 60 * 1000;  // high quality at large sizes can take minutes

QString fixture_key_directory;

std::function<std::unique_ptr<KeyStore>()>& key_store_factory() {
  static std::function<std::unique_ptr<KeyStore>()> factory;
  return factory;
}

#if defined(Q_OS_WIN)
// Persisted identifier: the Credential Manager entry a remembered key lives in.
constexpr wchar_t kCredentialTarget[] = L"com.rtsoft.patchy.openai";
constexpr wchar_t kCredentialUser[] = L"api-key";

class WindowsKeyStore final : public KeyStore {
  std::wstring target_;
 public:
  explicit WindowsKeyStore(std::wstring target = kCredentialTarget) : target_(std::move(target)) {}
  [[nodiscard]] bool available() const override { return true; }
  [[nodiscard]] QString load() const override {
    PCREDENTIALW credential = nullptr;
    if (CredReadW(target_.c_str(), CRED_TYPE_GENERIC, 0, &credential) == FALSE || credential == nullptr) {
      return {};
    }
    const auto key = QString::fromUtf8(reinterpret_cast<const char*>(credential->CredentialBlob),
                                       static_cast<qsizetype>(credential->CredentialBlobSize));
    CredFree(credential);
    return key.trimmed();
  }
  bool save(const QString& key) override {
    QByteArray blob = key.trimmed().toUtf8();
    CREDENTIALW credential{};
    credential.Type = CRED_TYPE_GENERIC;
    credential.TargetName = target_.data();
    credential.UserName = const_cast<LPWSTR>(kCredentialUser);
    credential.CredentialBlobSize = static_cast<DWORD>(blob.size());
    credential.CredentialBlob = reinterpret_cast<LPBYTE>(blob.data());
    credential.Persist = CRED_PERSIST_LOCAL_MACHINE;
    const bool saved = CredWriteW(&credential, 0) != FALSE;
    std::fill(blob.begin(), blob.end(), '\0');
    return saved;
  }
  bool clear() override {
    return CredDeleteW(target_.c_str(), CRED_TYPE_GENERIC, 0) != FALSE || GetLastError() == ERROR_NOT_FOUND;
  }
};
#elif defined(Q_OS_MACOS)
// Persisted identifiers: the keychain generic item a remembered key lives in.
CFMutableDictionaryRef keychain_query(CFStringRef service) {
  auto* query = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
  CFDictionarySetValue(query, kSecAttrService, service);
  CFDictionarySetValue(query, kSecAttrAccount, CFSTR("api-key"));
  return query;
}

class MacKeyStore final : public KeyStore {
  CFStringRef service_;
  mutable QString read_error_;
 public:
  explicit MacKeyStore(CFStringRef service = CFSTR("com.rtsoft.patchy.openai")) : service_(service) { CFRetain(service_); }
  ~MacKeyStore() override { CFRelease(service_); }
  [[nodiscard]] bool available() const override { return true; }
  QString last_read_error() const override { return read_error_; }
  [[nodiscard]] QString load() const override {
    auto* query = keychain_query(service_);
    CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitOne);
    CFTypeRef result = nullptr;
    const auto status = SecItemCopyMatching(query, &result);
    CFRelease(query);
    read_error_.clear();
    if (status != errSecSuccess && status != errSecItemNotFound) {
      if (auto detail = SecCopyErrorMessageString(status, nullptr)) {
        read_error_ = QString::fromCFString(detail);
        CFRelease(detail);
      } else {
        read_error_ = QString::number(status);
      }
    }
    if (status != errSecSuccess || result == nullptr) {
      return {};
    }
    const auto data = static_cast<CFDataRef>(result);
    const auto key = QString::fromUtf8(reinterpret_cast<const char*>(CFDataGetBytePtr(data)),
                                       static_cast<qsizetype>(CFDataGetLength(data)));
    CFRelease(result);
    return key.trimmed();
  }
  bool save(const QString& key) override {
    const auto bytes = key.trimmed().toUtf8();
    auto* query = keychain_query(service_);
    auto* data = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(bytes.constData()), bytes.size());
    const void* keys[] = {kSecValueData};
    const void* values[] = {data};
    auto* changes = CFDictionaryCreate(nullptr,keys,values,1,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    auto status = SecItemUpdate(query,changes);
    if (status == errSecItemNotFound) {
      CFDictionarySetValue(query,kSecValueData,data);
      status = SecItemAdd(query,nullptr);
    }
    CFRelease(changes);
    CFRelease(data);
    CFRelease(query);
    return status == errSecSuccess;
  }
  bool clear() override {
    auto* query = keychain_query(service_);
    const auto status = SecItemDelete(query);
    CFRelease(query);
    return status == errSecSuccess || status == errSecItemNotFound;
  }
};
#endif

// A plain file only the user's account can open (Linux and the Flatpak, and tests).
class FileKeyStore final : public KeyStore {
 public:
  explicit FileKeyStore(QString path) : path_(std::move(path)) {}
  [[nodiscard]] bool available() const override { return !path_.isEmpty(); }
  [[nodiscard]] bool unencrypted_file() const override { return true; }
  [[nodiscard]] QString load() const override {
    QFile file(path_);
    if (!file.open(QIODevice::ReadOnly)) {
      return {};
    }
    return QString::fromUtf8(file.read(4096)).trimmed();
  }
  bool save(const QString& key) override {
    if (!QDir().mkpath(QFileInfo(path_).absolutePath())) {
      return false;
    }
    constexpr auto kOwnerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
    QSaveFile file(path_);
    if (!file.open(QIODevice::WriteOnly)) {
      return false;
    }
    // Owner-only before any byte of the key is written, so it is never readable by others.
    (void)file.setPermissions(kOwnerOnly);
    if (file.write(key.trimmed().toUtf8()) < 0 || !file.commit()) {
      return false;
    }
    return QFile::setPermissions(path_, kOwnerOnly);
  }
  bool clear() override { return !QFile::exists(path_) || QFile::remove(path_); }

 private:
  QString path_;
};

QByteArray form_field(const QByteArray& boundary, const char* name, const QByteArray& value) {
  QByteArray part;
  part += "--" + boundary + "\r\n";
  part += "Content-Disposition: form-data; name=\"" + QByteArray(name) + "\"\r\n\r\n";
  part += value + "\r\n";
  return part;
}

}  // namespace

QString default_model() { return QStringLiteral("gpt-image-2.6-sunburst"); }

QStringList image_model_choices() {
  return {default_model(), QStringLiteral("gpt-image-2.6-flare"),
          QStringLiteral("gpt-image-2.5-sunburst"), QStringLiteral("gpt-image-2.5-flare"),
          QStringLiteral("gpt-image-2.5-sunburst-2026-09-08"), QStringLiteral("gpt-image-2.5-flare-2026-09-08"),
          QStringLiteral("gpt-image-2"), QStringLiteral("gpt-image-2-2026-04-21")};
}

bool supports_extended_image_quality(const QString& model) {
  return model.startsWith(QLatin1String("gpt-image-2.5-")) ||
         model.startsWith(QLatin1String("gpt-image-2.6-"));
}

QUrl default_base_url() { return QUrl(QStringLiteral("https://api.openai.com/v1")); }

QSize fit_request_size(QSize canvas) { return fit_request_size(canvas, kMatchCanvasMinPixels, kMaxRequestPixels); }

QSize fit_request_size(QSize canvas, std::int64_t min_pixels, std::int64_t max_pixels) {
  if (canvas.width() <= 0 || canvas.height() <= 0) {
    return {1024, 1024};
  }
  const double aspect = std::clamp(static_cast<double>(canvas.width()) / canvas.height(), 1.0 / 3.0, 3.0);
  const auto canvas_pixels = static_cast<std::int64_t>(canvas.width()) * canvas.height();
  const auto area = static_cast<double>(std::clamp(canvas_pixels, std::max(min_pixels, kMinRequestPixels),
                                                   std::min(max_pixels, kMaxRequestPixels)));
  const auto snap = [](double value) {
    return std::max(kRequestSizeStep, static_cast<int>(std::lround(value / kRequestSizeStep)) * kRequestSizeStep);
  };
  const double height = std::sqrt(area / aspect);
  const double scale = std::min(1.0, kMaxRequestEdge / (height * std::max(1.0, aspect)));
  int width_px = snap(height * aspect * scale);
  int height_px = snap(height * scale);
  // Quantizing both edges can push an otherwise legal request above its area limit.
  while (static_cast<std::int64_t>(width_px) * height_px > max_pixels) {
    if (width_px / static_cast<double>(height_px) >= aspect) width_px -= kRequestSizeStep;
    else height_px -= kRequestSizeStep;
  }
  // Rounding must not leave the 1:3..3:1 range.
  while (width_px > 3 * height_px) {
    width_px -= kRequestSizeStep;
  }
  while (height_px > 3 * width_px) {
    height_px -= kRequestSizeStep;
  }
  // Grow the shorter edge until the request meets the pixel floor (which also moves the
  // aspect toward square, so the range check above still holds).
  while (static_cast<std::int64_t>(width_px) * height_px < kMinRequestPixels) {
    if (width_px <= height_px) {
      width_px += kRequestSizeStep;
    } else {
      height_px += kRequestSizeStep;
    }
  }
  return {width_px, height_px};
}

int seam_band(QSize selection_size) {
  const int longer = std::max(selection_size.width(), selection_size.height());
  return std::clamp(static_cast<int>(std::lround(longer * 0.04)), 4, 32);
}

namespace {

// One pass of a sliding max (van Herk / Gil-Werman) over `count` values `stride` apart: the
// line is padded with `radius` zeros at both ends, so a window clipped at an edge never reads
// a block that reaches past it.
void sliding_max(const std::uint8_t* in, std::uint8_t* out, int count, int stride, int radius,
                 std::vector<std::uint8_t>& forward, std::vector<std::uint8_t>& backward) {
  const int window = 2 * radius + 1;
  const int padded = count + 2 * radius;
  const auto value_at = [&](int p) -> std::uint8_t {
    const int i = p - radius;
    return (i < 0 || i >= count) ? std::uint8_t{0} : in[static_cast<std::ptrdiff_t>(i) * stride];
  };
  forward.assign(static_cast<std::size_t>(padded), 0);
  backward.assign(static_cast<std::size_t>(padded), 0);
  for (int p = 0; p < padded; ++p) {
    forward[p] = (p % window == 0) ? value_at(p) : std::max(forward[p - 1], value_at(p));
  }
  for (int p = padded - 1; p >= 0; --p) {
    backward[p] = (p == padded - 1 || (p + 1) % window == 0) ? value_at(p) : std::max(backward[p + 1], value_at(p));
  }
  // The window of value i is padded [i, i + 2r].
  for (int i = 0; i < count; ++i) {
    out[static_cast<std::ptrdiff_t>(i) * stride] = std::max(backward[i], forward[i + 2 * radius]);
  }
}

void box_blur_pass(const std::uint8_t* in, std::uint8_t* out, int count, int stride, int radius) {
  long long sum = 0;
  const auto at = [&](int i) { return in[static_cast<std::ptrdiff_t>(std::clamp(i, 0, count - 1)) * stride]; };
  for (int i = -radius; i <= radius; ++i) {
    sum += at(i);
  }
  const int window = 2 * radius + 1;
  for (int i = 0; i < count; ++i) {
    out[static_cast<std::ptrdiff_t>(i) * stride] = static_cast<std::uint8_t>((sum + window / 2) / window);
    sum += at(i + radius + 1) - at(i - radius);
  }
}

}  // namespace

QImage dilate_coverage(const QImage& coverage, int radius) {
  return dilate_coverage(coverage, QSize(radius, radius));
}

QImage dilate_coverage(const QImage& coverage, QSize radii) {
  auto source = coverage.convertToFormat(QImage::Format_Grayscale8);
  if (!radii.isValid() || radii.isNull() || source.isNull()) {
    return source;
  }
  QImage rows(source.size(), QImage::Format_Grayscale8);
  std::vector<std::uint8_t> forward;
  std::vector<std::uint8_t> backward;
  for (int y = 0; y < source.height(); ++y) {
    sliding_max(source.constScanLine(y), rows.scanLine(y), source.width(), 1, radii.width(), forward, backward);
  }
  QImage result(source.size(), QImage::Format_Grayscale8);
  const auto stride = static_cast<int>(rows.bytesPerLine());
  for (int x = 0; x < source.width(); ++x) {
    sliding_max(rows.constBits() + x, result.bits() + x, source.height(), stride, radii.height(), forward, backward);
  }
  return result;
}

QImage feather_coverage(const QImage& coverage, double sigma) {
  auto plane = coverage.convertToFormat(QImage::Format_Grayscale8);
  if (sigma <= 0.0 || plane.isNull()) {
    return plane;
  }
  // Three box passes approximate a gaussian; each box of radius r has variance r(r+1)/3.
  const int radius = std::max(1, static_cast<int>(std::lround(std::sqrt(sigma * sigma + 0.25) - 0.5)));
  QImage scratch(plane.size(), QImage::Format_Grayscale8);
  for (int pass = 0; pass < 3; ++pass) {
    for (int y = 0; y < plane.height(); ++y) {
      box_blur_pass(plane.constScanLine(y), scratch.scanLine(y), plane.width(), 1, radius);
    }
    const auto stride = static_cast<int>(plane.bytesPerLine());
    for (int x = 0; x < plane.width(); ++x) {
      box_blur_pass(scratch.constBits() + x, plane.bits() + x, plane.height(), stride, radius);
    }
  }
  return plane;
}

QImage edge_coverage(const QImage& selection, int band, double amount) {
  return dilate_coverage(selection, static_cast<int>(std::lround(2.0 * band * std::clamp(amount, 0.0, 1.0))));
}

double edge_feather(int band, double amount) { return band * std::clamp(amount, 0.0, 1.0); }

QImage inward_edge_coverage(const QImage& selection, int band, double amount) {
  const auto sigma = edge_feather(band, amount);
  if (selection.isNull() || sigma <= 0) return selection;
  const int pad = static_cast<int>(std::ceil(3 * sigma));
  const auto padded = selection.copy(selection.rect().adjusted(-pad, -pad, pad, pad));
  auto mask = feather_coverage(padded, sigma).copy(QRect(QPoint(pad, pad), selection.size()));
  for (int y = 0; y < mask.height(); ++y) {
    auto* out = mask.scanLine(y);
    const auto* in = selection.constScanLine(y);
    for (int x = 0; x < mask.width(); ++x) out[x] = std::min(out[x], in[x]);
  }
  return mask;
}

QImage deep_blend_coverage(const QImage& coverage, int percent) {
  if (percent <= 0 || coverage.isNull()) {
    return coverage;
  }
  auto result = coverage.convertToFormat(QImage::Format_Grayscale8);
  const int width = result.width();
  const int height = result.height();
  const std::size_t stride = static_cast<std::size_t>(width) + 2;
  // Chamfer distances use three units per pixel. A zero border also feathers full-canvas results.
  std::vector<int> distance(stride * (static_cast<std::size_t>(height) + 2));
  constexpr int unvisited_depth = std::numeric_limits<int>::max() / 2;
  for (int y = 0; y < height; ++y) {
    const auto* alpha = result.constScanLine(y);
    auto* row = distance.data() + (y + 1) * stride + 1;
    for (int x = 0; x < width; ++x) {
      row[x] = alpha[x] ? unvisited_depth : 0;
    }
  }
  for (int y = 0; y < height; ++y) {
    auto* row = distance.data() + (y + 1) * stride + 1;
    const auto* above = row - stride;
    for (int x = 0; x < width; ++x) {
      row[x] = std::min({row[x], row[x - 1] + 3, above[x] + 3, above[x - 1] + 4, above[x + 1] + 4});
    }
  }
  std::vector<std::uint64_t> histogram(static_cast<std::size_t>(std::min(width, height) / 2 + 1) * 3 + 1);
  std::uint64_t total = 0;
  int maximum = 0;
  for (int y = height - 1; y >= 0; --y) {
    auto* row = distance.data() + (y + 1) * stride + 1;
    const auto* below = row + stride;
    const auto* alpha = result.constScanLine(y);
    for (int x = width - 1; x >= 0; --x) {
      row[x] = std::min({row[x], row[x + 1] + 3, below[x] + 3, below[x - 1] + 4, below[x + 1] + 4});
      histogram[row[x]] += alpha[x];
      total += alpha[x];
      maximum = std::max(maximum, row[x]);
    }
  }
  if (total == 0) {
    return result;
  }

  // Target an opacity-weighted area so irregular selections and their holes can fade evenly.
  const double removed = 0.08 + 0.42 * (std::clamp(percent, 1, 100) - 1) / 99.0;
  const double target = total * (1.0 - removed);
  const double fade = std::max(3.0, maximum * 0.28);
  const auto opacity = [fade](double depth, double start) {
    const double t = std::clamp((depth - start) / fade, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
  };
  double low = -fade;
  double high = maximum;
  for (int iteration = 0; iteration < 18; ++iteration) {
    const double start = (low + high) / 2.0;
    double remaining = 0.0;
    for (int depth = 1; depth <= maximum; ++depth) {
      remaining += histogram[depth] * opacity(depth, start);
    }
    if (remaining > target) {
      low = start;
    } else {
      high = start;
    }
  }
  // The same remapping is shared by pixels at the same distance from the boundary.
  std::vector<double> weights(static_cast<std::size_t>(maximum) + 1);
  for (int depth = 1; depth <= maximum; ++depth) {
    weights[depth] = opacity(depth, (low + high) / 2.0);
  }
  for (int y = 0; y < height; ++y) {
    auto* alpha = result.scanLine(y);
    const auto* row = distance.data() + (y + 1) * stride + 1;
    for (int x = 0; x < width; ++x) {
      alpha[x] = static_cast<uchar>(qRound(alpha[x] * weights[row[x]]));
    }
  }
  return result;
}

QImage tone_ring(const QImage& coverage, int band) {
  const auto inner = dilate_coverage(coverage, 3 * band);
  auto ring = dilate_coverage(coverage, 3 * band + std::max(8, band));
  for (int y = 0; y < ring.height(); ++y) {
    const auto* inner_row = inner.constScanLine(y);
    auto* ring_row = ring.scanLine(y);
    for (int x = 0; x < ring.width(); ++x) {
      ring_row[x] = (ring_row[x] != 0 && inner_row[x] == 0) ? 255 : 0;
    }
  }
  return ring;
}

QImage match_tone(const QImage& result, const QImage& original, const QImage& ring) {
  auto matched = result.convertToFormat(QImage::Format_RGBA8888);
  if (original.size() != result.size() || ring.size() != result.size()) {
    return matched;
  }
  const auto source = original.convertToFormat(QImage::Format_RGBA8888);
  const auto marks = ring.convertToFormat(QImage::Format_Grayscale8);
  long long sums[3] = {0, 0, 0};
  long long count = 0;
  for (int y = 0; y < matched.height(); ++y) {
    const auto* a = source.constScanLine(y);
    const auto* b = matched.constScanLine(y);
    const auto* m = marks.constScanLine(y);
    for (int x = 0; x < matched.width(); ++x) {
      if (m[x] == 0 || a[x * 4 + 3] < 255 || b[x * 4 + 3] < 255) {
        continue;
      }
      for (int c = 0; c < 3; ++c) {
        sums[c] += static_cast<int>(a[x * 4 + c]) - static_cast<int>(b[x * 4 + c]);
      }
      ++count;
    }
  }
  if (count == 0) {
    return matched;
  }
  int offsets[3];
  for (int c = 0; c < 3; ++c) {
    offsets[c] = static_cast<int>(std::llround(static_cast<double>(sums[c]) / static_cast<double>(count)));
  }
  for (int y = 0; y < matched.height(); ++y) {
    auto* row = matched.scanLine(y);
    for (int x = 0; x < matched.width(); ++x) {
      for (int c = 0; c < 3; ++c) {
        row[x * 4 + c] = static_cast<std::uint8_t>(std::clamp(row[x * 4 + c] + offsets[c], 0, 255));
      }
    }
  }
  return matched;
}

namespace {
// The deepest a pixel of the original can lie from an edge that meets new area.
int expand_max_depth(QSize original, QMargins margins) {
  const int across = margins.left() > 0 && margins.right() > 0 ? original.width() / 2
                     : margins.left() > 0 || margins.right() > 0 ? original.width()
                                                                  : std::numeric_limits<int>::max();
  const int down = margins.top() > 0 && margins.bottom() > 0 ? original.height() / 2
                   : margins.top() > 0 || margins.bottom() > 0 ? original.height()
                                                                : std::numeric_limits<int>::max();
  const int depth = std::min(across, down);
  return depth == std::numeric_limits<int>::max() ? 0 : std::max(1, depth);
}
}  // namespace

int expand_fade_width(QSize original, QMargins margins) {
  return std::max(8, static_cast<int>(std::lround(0.06 * expand_max_depth(original, margins))));
}

QImage expand_layer_image(const QImage& image, const QImage& visible, QMargins margins, double amount) {
  const QSize canvas = visible.size();
  const QSize grown(canvas.width() + margins.left() + margins.right(), canvas.height() + margins.top() + margins.bottom());
  auto out = image.convertToFormat(QImage::Format_RGBA8888);
  if (out.size() != grown) {
    out = out.convertToFormat(QImage::Format_RGBA8888_Premultiplied)
              .scaled(grown, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
              .convertToFormat(QImage::Format_RGBA8888);
  }
  const int solid = static_cast<int>(std::lround(std::clamp(amount, 0.0, 1.0) * expand_max_depth(canvas, margins)));
  const int fade = expand_fade_width(canvas, margins);
  const QRect original(QPoint(margins.left(), margins.top()), canvas);
  // How deep a pixel of the original lies from the nearest edge that meets new area.
  const auto depth = [&](int x, int y) {
    int d = std::numeric_limits<int>::max();
    if (margins.left() > 0) {
      d = std::min(d, x - original.left());
    }
    if (margins.right() > 0) {
      d = std::min(d, original.right() - x);
    }
    if (margins.top() > 0) {
      d = std::min(d, y - original.top());
    }
    if (margins.bottom() > 0) {
      d = std::min(d, original.bottom() - y);
    }
    return d;
  };
  // Tone: the result's mean shifted to the original's across the fade (match_tone).
  QImage context(grown, QImage::Format_RGBA8888);
  context.fill(Qt::transparent);
  QImage ring(grown, QImage::Format_Grayscale8);
  ring.fill(0);
  const auto source = visible.convertToFormat(QImage::Format_RGBA8888);
  for (int y = 0; y < canvas.height(); ++y) {
    std::memcpy(context.scanLine(y + original.top()) + static_cast<std::ptrdiff_t>(original.left()) * 4,
                source.constScanLine(y), static_cast<std::size_t>(canvas.width()) * 4U);
    auto* marks = ring.scanLine(y + original.top());
    for (int x = 0; x < canvas.width(); ++x) {
      const int d = depth(x + original.left(), y + original.top());
      if (d >= solid && d < solid + fade) {
        marks[x + original.left()] = 255;
      }
    }
  }
  out = match_tone(out, context, ring);
  // Alpha: opaque in the new area and to `solid` px into the original, fading over `fade`,
  // clear deeper in.
  for (int y = original.top(); y <= original.bottom() && y < out.height(); ++y) {
    auto* row = out.scanLine(y);
    for (int x = original.left(); x <= original.right() && x < out.width(); ++x) {
      const int d = depth(x, y);
      const int weight = d < solid          ? 255
                         : d >= solid + fade ? 0
                                             : (255 * (solid + fade - d) + fade / 2) / fade;
      row[x * 4 + 3] = static_cast<std::uint8_t>((row[x * 4 + 3] * weight + 127) / 255);
    }
  }
  return out;
}

QRect coverage_bounds(const QImage& coverage) {
  const auto plane = coverage.convertToFormat(QImage::Format_Grayscale8);
  int left = plane.width();
  int top = plane.height();
  int right = -1;
  int bottom = -1;
  for (int y = 0; y < plane.height(); ++y) {
    const auto* row = plane.constScanLine(y);
    for (int x = 0; x < plane.width(); ++x) {
      if (row[x] != 0) {
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
      }
    }
  }
  return right < left ? QRect() : QRect(QPoint(left, top), QPoint(right, bottom));
}

QImage blend_with_weight(const QImage& base, const QImage& top, const QImage& weight) {
  auto out = base.convertToFormat(QImage::Format_ARGB32_Premultiplied);
  if (top.size() != base.size() || weight.size() != base.size()) {
    return out.convertToFormat(QImage::Format_RGBA8888);
  }
  auto layer = top.convertToFormat(QImage::Format_RGBA8888);
  const auto w = weight.convertToFormat(QImage::Format_Grayscale8);
  for (int y = 0; y < layer.height(); ++y) {
    auto* row = layer.scanLine(y);
    const auto* weights = w.constScanLine(y);
    for (int x = 0; x < layer.width(); ++x) {
      row[x * 4 + 3] = static_cast<std::uint8_t>((row[x * 4 + 3] * weights[x] + 127) / 255);
    }
  }
  {
    QPainter painter(&out);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.drawImage(QPoint(0, 0), layer);
  }
  return out.convertToFormat(QImage::Format_RGBA8888);
}

QString animation_prompt(const QString& motion, int frames, bool from_image, int references) {
  QString text;
  if (from_image && references > 0) {
    text += QStringLiteral(
        "Animate the first provided image. Keep its subject, composition, colors, lighting and style exactly as they "
        "are in every frame. The other provided images are references for how things should look, not frames. ");
  } else if (from_image) {
    text += QStringLiteral(
        "Animate the provided image. Keep its subject, composition, colors, lighting and style exactly as they are "
        "in every frame. ");
  } else if (references > 0) {
    text += QStringLiteral("Use the provided images as references for how things should look. ");
  }
  text += QStringLiteral(
              "Create a single animation sprite sheet for a seamless looping GIF with exactly %1 sequential frames. "
              "Every panel has identical dimensions, a fixed camera and the same subject, background and lighting; "
              "only the motion described below changes, in small even steps, and the last frame leads smoothly back "
              "into the first. No borders, no gutters, no panel labels, no added text. Motion: ")
              .arg(std::clamp(frames, kMinGifFrames, kMaxGifFrames));
  text += motion;
  return text;
}

SheetLayout sheet_layout(int frames) {
  frames = std::clamp(frames, kMinGifFrames, kMaxGifFrames);
  SheetLayout best{frames, 1};
  int best_spare = std::numeric_limits<int>::max();
  for (int rows = 1; rows <= frames; ++rows) {
    const int columns = (frames + rows - 1) / rows;
    if (columns < rows || columns > 3 * rows) {
      continue;
    }
    const int spare = columns * rows - frames;
    // Fewer spare cells first, then the squarer grid.
    if (spare < best_spare || (spare == best_spare && columns - rows < best.columns - best.rows)) {
      best = {columns, rows};
      best_spare = spare;
    }
  }
  return best;
}

QString sheet_animation_prompt(const QString& motion, SheetLayout layout, bool from_image, int references) {
  QString text;
  if (from_image && references > 0) {
    text += QStringLiteral(
        "Animate the first provided image. Keep its subject, composition, colors, lighting and style exactly as they "
        "are in every frame. The other provided images are references for how things should look, not frames. ");
  } else if (from_image) {
    text += QStringLiteral(
        "Animate the provided image. Keep its subject, composition, colors, lighting and style exactly as they are "
        "in every frame. ");
  } else if (references > 0) {
    text += QStringLiteral("Use the provided images as references for how things should look. ");
  }
  text += QStringLiteral(
              "Create a single animation sprite sheet for a seamless looping animation with exactly %1 sequential "
              "frames, arranged in a grid of %2 columns and %3 rows, read left to right then top to bottom. The panels "
              "fill the whole image edge to edge with no gaps, all the same size. Every panel has a fixed camera and "
              "the same subject, background and lighting; only the motion described below changes, in small even "
              "steps, and the last frame leads smoothly back into the first. No borders, no gutters, no panel labels, "
              "no added text. Motion: ")
              .arg(layout.frames())
              .arg(layout.columns)
              .arg(layout.rows);
  text += motion;
  return text;
}

QSize sheet_request_size(SheetLayout layout, int edge) {
  const QSize grid(layout.columns * edge, layout.rows * edge);
  if (static_cast<std::int64_t>(grid.width()) * grid.height() >= kMinRequestPixels) {
    return grid;
  }
  return fit_request_size(grid, kMinRequestPixels, kMaxRequestPixels);
}

std::vector<GifFrame> sheet_frames(const QImage& sheet, SheetLayout layout, int delay_ms, QSize frame) {
  std::vector<GifFrame> frames;
  if (sheet.isNull() || layout.columns <= 0 || layout.rows <= 0) {
    return frames;
  }
  const auto source = sheet.convertToFormat(QImage::Format_RGBA8888);
  const int width = source.width() / layout.columns;
  const int height = source.height() / layout.rows;
  if (width <= 0 || height <= 0) {
    return frames;
  }
  for (int row = 0; row < layout.rows; ++row) {
    for (int column = 0; column < layout.columns; ++column) {
      auto panel = source.copy(column * width, row * height, width, height);
      if (frame.isValid() && panel.size() != frame) {
        panel = panel.convertToFormat(QImage::Format_RGBA8888_Premultiplied)
                    .scaled(frame, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                    .convertToFormat(QImage::Format_RGBA8888);
      }
      frames.push_back({std::move(panel), delay_ms});
    }
  }
  return frames;
}

QRect surrounding_region(QRect bounds, QSize canvas, int scope) {
  const QRect image(QPoint(),canvas);
  if (scope>=2 || bounds.isEmpty()) return image;
  if (scope<0) return bounds.intersected(image);
  // Solve (width + 2m)(height + 2m) for a uniform border of the requested area.
  const double sum=double(bounds.width())+bounds.height();
  const double extra=double(bounds.width())*bounds.height()*(scope==0 ? .5 : 1.0);
  const int margin=std::max(1,qRound(extra/(sum+std::sqrt(sum*sum+4*extra))));
  return bounds.adjusted(-margin,-margin,margin,margin).intersected(image);
}

QSize selection_expansion_pixels(QSize bounds, int mode) {
  if (bounds.isEmpty() || mode == 0) return {0, 0};
  const double fraction = mode == 2 ? 0.12 : 0.07;
  return {qRound(bounds.width() * fraction), qRound(bounds.height() * fraction)};
}

QRect context_region(QRect selection_bounds, QSize canvas, bool tight) {
  const QRect canvas_rect(QPoint(0, 0), canvas);
  const auto bounds = selection_bounds.intersected(canvas_rect);
  if (bounds.isEmpty()) {
    return {};
  }
  const auto canvas_pixels = static_cast<std::int64_t>(canvas.width()) * canvas.height();
  if (!tight && canvas_pixels <= kMaskedMaxPixels) {
    return canvas_rect;
  }
  const int longer = std::max(bounds.width(), bounds.height());
  const int margin = tight ? std::max(160, longer)
                           : std::max({32, longer, std::max(canvas.width(), canvas.height()) / 4});
  auto region = bounds.adjusted(-margin, -margin, margin, margin).intersected(canvas_rect);
  if (2 * static_cast<std::int64_t>(region.width()) * region.height() >= canvas_pixels) {
    return canvas_rect;
  }
  // Grow the short side toward 1:3, centered, sliding back inside the canvas at its edges.
  const auto grow = [&](bool vertical) {
    const int length = vertical ? region.height() : region.width();
    const int wanted = ((vertical ? region.width() : region.height()) + 2) / 3;
    const int limit = vertical ? canvas.height() : canvas.width();
    const int target = std::min(wanted, limit);
    if (target <= length) {
      return;
    }
    const int start = vertical ? region.top() : region.left();
    int new_start = start - (target - length) / 2;
    new_start = std::clamp(new_start, 0, limit - target);
    if (vertical) {
      region.setTop(new_start);
      region.setHeight(target);
    } else {
      region.setLeft(new_start);
      region.setWidth(target);
    }
  };
  if (region.width() > 3 * region.height()) {
    grow(true);
  } else if (region.height() > 3 * region.width()) {
    grow(false);
  }
  return region;
}

ExpandFrame expand_frame(const QImage& visible, QMargins margins, bool high_detail) {
  ExpandFrame frame;
  if (visible.isNull() || margins.left() < 0 || margins.top() < 0 || margins.right() < 0 || margins.bottom() < 0) {
    return frame;
  }
  const double grown_width = visible.width() + margins.left() + margins.right();
  const double grown_height = visible.height() + margins.top() + margins.bottom();
  const double scale = std::min(1.0, std::sqrt(static_cast<double>(high_detail ? kMaxRequestPixels : kExpandFramePixels) / (grown_width * grown_height)));
  const QSize size(std::max(1, static_cast<int>(std::lround(grown_width * scale))),
                   std::max(1, static_cast<int>(std::lround(grown_height * scale))));
  // The original's place in the scaled frame, rounded inward so the new area is never
  // reported as original.
  const QRect original(static_cast<int>(std::ceil(margins.left() * scale)),
                       static_cast<int>(std::ceil(margins.top() * scale)),
                       std::max(0, static_cast<int>(std::floor(visible.width() * scale)) - 1),
                       std::max(0, static_cast<int>(std::floor(visible.height() * scale)) - 1));
  frame.context = QImage(size, QImage::Format_RGBA8888);
  frame.context.fill(Qt::transparent);
  {
    QPainter painter(&frame.context);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRectF(margins.left() * scale, margins.top() * scale, visible.width() * scale,
                             visible.height() * scale),
                      visible.convertToFormat(QImage::Format_RGBA8888_Premultiplied));
  }
  frame.coverage = QImage(size, QImage::Format_Grayscale8);
  frame.coverage.fill(255);
  for (int y = original.top(); y <= original.bottom() && y < size.height(); ++y) {
    std::memset(frame.coverage.scanLine(y) + original.left(), 0,
                static_cast<std::size_t>(std::min(original.width(), size.width() - original.left())));
  }
  return frame;
}

int markup_edge_pad(QSize context) {
  return std::max(8, static_cast<int>(std::lround(0.02 * std::max(context.width(), context.height()))));
}

bool coverage_is_full(const QImage& coverage) {
  const auto plane = coverage.convertToFormat(QImage::Format_Grayscale8);
  if (plane.isNull()) {
    return false;
  }
  for (int y = 0; y < plane.height(); ++y) {
    const auto* row = plane.constScanLine(y);
    for (int x = 0; x < plane.width(); ++x) {
      if (row[x] != 255) {
        return false;
      }
    }
  }
  return true;
}

MaskedEditImages masked_edit_images(const QImage& context, const QImage& coverage, int edge_pad, bool high_detail, bool align_pixels) {
  MaskedEditImages sent;
  const int width = context.width();
  const int height = context.height();
  if (width <= 0 || height <= 0 || coverage.size() != context.size()) {
    return sent;
  }
  // Padding on the sides the selection reaches, for Edit's ring (see the header).
  QMargins pad;
  if (edge_pad > 0) {
    const auto plane = coverage.convertToFormat(QImage::Format_Grayscale8);
    bool left = false;
    bool right = false;
    bool top = false;
    bool bottom = false;
    for (int y = 0; y < height; ++y) {
      left = left || plane.constScanLine(y)[0] != 0;
      right = right || plane.constScanLine(y)[width - 1] != 0;
    }
    for (int x = 0; x < width; ++x) {
      top = top || plane.constScanLine(0)[x] != 0;
      bottom = bottom || plane.constScanLine(height - 1)[x] != 0;
    }
    pad = QMargins(left ? edge_pad : 0, top ? edge_pad : 0, right ? edge_pad : 0, bottom ? edge_pad : 0);
  }
  const int inner_width = width + pad.left() + pad.right();
  const int inner_height = height + pad.top() + pad.bottom();
  auto align_edge = [align_pixels](int n) {
    return align_pixels ? ((n + kRequestSizeStep - 1) / kRequestSizeStep) * kRequestSizeStep : n;
  };
  const int padded_width = align_edge(std::max(inner_width, (inner_height + 2) / 3));
  const int padded_height = align_edge(std::max(inner_height, (inner_width + 2) / 3));
  sent.padded_size = QSize(padded_width, padded_height);
  sent.content_rect = QRect((padded_width - inner_width) / 2 + pad.left(), (padded_height - inner_height) / 2 + pad.top(),
                            width, height);
  QImage padded(sent.padded_size, QImage::Format_RGBA8888);
  padded.fill(Qt::transparent);
  QImage mask(sent.padded_size, QImage::Format_RGBA8888);
  mask.fill(Qt::black);  // color-literal-ok: API mask data, opaque means keep
  const auto source = context.convertToFormat(QImage::Format_RGBA8888);
  const auto cover = coverage.convertToFormat(QImage::Format_Grayscale8);
  for (int y = 0; y < height; ++y) {
    std::memcpy(padded.scanLine(y + sent.content_rect.y()) + sent.content_rect.x() * 4, source.constScanLine(y),
                static_cast<std::size_t>(width) * 4U);
    const auto* cover_row = cover.constScanLine(y);
    auto* mask_row = mask.scanLine(y + sent.content_rect.y()) + sent.content_rect.x() * 4;
    for (int x = 0; x < width; ++x) {
      if (cover_row[x] != 0) {
        mask_row[x * 4 + 3] = 0;  // transparent: edit
      }
    }
  }
  const auto max_pixels = high_detail ? kMaxRequestPixels : kMaskedMaxPixels;
  auto request = fit_request_size(sent.padded_size, kMatchCanvasMinPixels, max_pixels);
  bool integer_scale = false;
  if (align_pixels) {
    const auto pixels = static_cast<std::int64_t>(padded_width) * padded_height;
    const int factor = std::max(1, static_cast<int>(std::ceil(std::sqrt(double(kMatchCanvasMinPixels) / pixels))));
    if (pixels * factor * factor <= max_pixels && std::max(padded_width, padded_height) * factor <= kMaxRequestEdge) {
      // Replicate native pixels exactly. Resizing the reply back then has no
      // fractional offset, and an unmodified input survives this round trip.
      request = QSize(padded_width * factor, padded_height * factor);
      integer_scale = true;
    }
  }
  sent.image = integer_scale ? padded.scaled(request, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                             : padded.convertToFormat(QImage::Format_RGBA8888_Premultiplied)
                                   .scaled(request, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                   .convertToFormat(QImage::Format_RGBA8888);
  // Smooth scaling softens the mask's edge; any pixel the selection reaches stays editable.
  auto scaled_mask = mask.scaled(request, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                         .convertToFormat(QImage::Format_RGBA8888);
  for (int y = 0; y < scaled_mask.height(); ++y) {
    auto* row = scaled_mask.scanLine(y);
    for (int x = 0; x < scaled_mask.width(); ++x) {
      row[x * 4 + 0] = 0;
      row[x * 4 + 1] = 0;
      row[x * 4 + 2] = 0;
      row[x * 4 + 3] = row[x * 4 + 3] == 255 ? 255 : 0;
    }
  }
  sent.mask = scaled_mask;
  return sent;
}

QImage markup_overlay(const QImage& coverage, const MaskedEditImages& sent) {
  if (sent.image.isNull() || sent.padded_size.isEmpty() || coverage.size() != sent.content_rect.size()) {
    return {};
  }
  // The selection at the request size (any part of a pixel counts), so the ring is drawn
  // solid at the resolution the model sees: about 1/250 of the longer edge wide, just outside.
  QImage padded(sent.padded_size, QImage::Format_Grayscale8);
  padded.fill(0);
  const auto cover = coverage.convertToFormat(QImage::Format_Grayscale8);
  for (int y = 0; y < cover.height(); ++y) {
    std::memcpy(padded.scanLine(y + sent.content_rect.y()) + sent.content_rect.x(), cover.constScanLine(y),
                static_cast<std::size_t>(cover.width()));
  }
  auto scaled = padded.scaled(sent.image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
  for (int y = 0; y < scaled.height(); ++y) {
    auto* row = scaled.scanLine(y);
    for (int x = 0; x < scaled.width(); ++x) {
      row[x] = row[x] != 0 ? 255 : 0;
    }
  }
  const int width = std::max(4, std::max(sent.image.width(), sent.image.height()) / 250);
  const int gap = std::max(2, width / 2);
  const auto inner = dilate_coverage(scaled, gap);
  const auto outer = dilate_coverage(scaled, gap + width);
  QImage overlay(sent.image.size(), QImage::Format_RGBA8888);
  overlay.fill(Qt::transparent);
  for (int y = 0; y < overlay.height(); ++y) {
    const auto* inner_row = inner.constScanLine(y);
    const auto* outer_row = outer.constScanLine(y);
    auto* row = overlay.scanLine(y);
    for (int x = 0; x < overlay.width(); ++x) {
      if (outer_row[x] != 0 && inner_row[x] == 0) {
        row[x * 4 + 0] = 255;  // color-literal-ok: the markup's red outline (API data)
        row[x * 4 + 3] = 255;
      }
    }
  }
  return overlay;
}

QImage result_for_region(const QImage& result, const MaskedEditImages& sent) {
  if (result.isNull() || sent.padded_size.isEmpty()) {
    return {};
  }
  const auto full = result.convertToFormat(QImage::Format_RGBA8888_Premultiplied)
                        .scaled(sent.padded_size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                        .convertToFormat(QImage::Format_RGBA8888);
  return full.copy(sent.content_rect);
}

QString size_parameter(QSize size) {
  if (size.isEmpty()) {
    return QStringLiteral("auto");
  }
  return QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
}

QJsonObject describe_request_json(const QImage& image, const QString& model) {
  auto sent = image.convertToFormat(QImage::Format_RGBA8888);
  if (std::max(sent.width(), sent.height()) > kDescribeMaxEdge) {
    sent = sent.convertToFormat(QImage::Format_RGBA8888_Premultiplied)
               .scaled(kDescribeMaxEdge, kDescribeMaxEdge, Qt::KeepAspectRatio, Qt::SmoothTransformation)
               .convertToFormat(QImage::Format_RGBA8888);
  }
  const auto url = QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png_bytes(sent).toBase64());
  const QJsonArray content{
      QJsonObject{{QStringLiteral("type"), QStringLiteral("input_text")},
                  {QStringLiteral("text"), QString::fromLatin1(kDescribeInstructions)}},
      QJsonObject{{QStringLiteral("type"), QStringLiteral("input_image")},
                  {QStringLiteral("image_url"), url},
                  {QStringLiteral("detail"), QStringLiteral("high")}}};
  return QJsonObject{
      {QStringLiteral("model"), model},
      {QStringLiteral("store"), false},
      {QStringLiteral("input"),
       QJsonArray{QJsonObject{{QStringLiteral("role"), QStringLiteral("user")}, {QStringLiteral("content"), content}}}}};
}

DescribeResult parse_describe_response(const QByteArray& body, QString* error) {
  DescribeResult result;
  const auto document = QJsonDocument::fromJson(body);
  if (!document.isObject()) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI sent a reply Patchy could not read.");
    }
    return result;
  }
  const auto root = document.object();
  QStringList parts;
  QString refusal;
  for (const auto& entry : root.value(QStringLiteral("output")).toArray()) {
    const auto item = entry.toObject();
    if (item.value(QStringLiteral("type")).toString() != QLatin1String("message")) {
      continue;
    }
    for (const auto& part_value : item.value(QStringLiteral("content")).toArray()) {
      const auto part = part_value.toObject();
      const auto type = part.value(QStringLiteral("type")).toString();
      if (type == QLatin1String("output_text")) {
        parts.push_back(part.value(QStringLiteral("text")).toString().trimmed());
      } else if (type == QLatin1String("refusal")) {
        refusal = part.value(QStringLiteral("refusal")).toString().trimmed();
      }
    }
  }
  result.text = parts.join(QStringLiteral("\n\n")).trimmed();
  const auto usage = root.value("usage").toObject();
  result.input = usage.value("input_tokens").toInteger(-1);
  result.output = usage.value("output_tokens").toInteger(-1);
  result.total_tokens = usage.value("total_tokens").toInteger(std::max<qint64>(0, result.input + result.output));
  if (result.text.isEmpty() && error != nullptr) {
    *error = refusal.isEmpty()
                 ? QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI sent no description.")
                 : QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI declined to describe the image: %1")
                       .arg(refusal);
  }
  return result;
}

QJsonObject generation_request_json(const GenerateRequest& request) {
  QJsonObject body;
  body.insert(QStringLiteral("model"), request.model);
  body.insert(QStringLiteral("prompt"), request.prompt);
  body.insert(QStringLiteral("n"), std::clamp(request.count, 1, kMaxImagesPerRequest));
  body.insert(QStringLiteral("size"), size_parameter(request.size));
  body.insert(QStringLiteral("quality"), request.quality);
  body.insert(QStringLiteral("background"), request.background);
  body.insert(QStringLiteral("moderation"), QString::fromLatin1(kModeration));
  if (request.animated_gif) {
    body.insert(QStringLiteral("output_format"), QStringLiteral("gif"));
    body.insert(QStringLiteral("frame_count"), std::clamp(request.frame_count, kMinGifFrames, kMaxGifFrames));
    body.insert(QStringLiteral("frame_duration_ms"),
                std::clamp(request.frame_duration_ms, kMinGifFrameMs, kMaxGifFrameMs));
  } else {
    body.insert(QStringLiteral("output_format"), QStringLiteral("png"));
  }
  return body;
}

QByteArray edits_multipart_body(const GenerateRequest& request, const QByteArray& boundary, bool optimize) {
  QByteArray body;
  const auto append_image = [&](const QImage& image, const QByteArray& stem, bool allow_jpeg) {
    auto bytes = png_bytes(image);
    bool jpeg = false;
    if (optimize && allow_jpeg && bytes.size() >= 1024 * 1024) {
      const auto src = image.convertToFormat(QImage::Format_ARGB32);
      bool opaque = !src.isNull();
      for (int y = 0; opaque && y < src.height(); ++y) {
        const auto* row = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        opaque = std::all_of(row, row + src.width(), [](QRgb pixel) { return qAlpha(pixel) == 255; });
      }
      if (opaque) {
        // Copy only pixels. Do not upload source metadata.
        const QImage clean(src.constBits(), src.width(), src.height(), src.bytesPerLine(), src.format());
        QByteArray compressed;
        QBuffer buffer(&compressed);
        if (buffer.open(QIODevice::WriteOnly) && clean.save(&buffer, "JPEG", 95)
            && !compressed.isEmpty() && compressed.size() < bytes.size()) {
          bytes = std::move(compressed);
          jpeg = true;
        }
      }
    }
    body += "--" + boundary + "\r\nContent-Disposition: form-data; name=\"image[]\"; filename=\"" + stem;
    body += jpeg ? ".jpg\"\r\nContent-Type: image/jpeg\r\n\r\n" : ".png\"\r\nContent-Type: image/png\r\n\r\n";
    body += bytes;
    body += "\r\n";
  };
  body += form_field(boundary, "model", request.model.toUtf8());
  body += form_field(boundary, "prompt", request.prompt.toUtf8());
  body += form_field(boundary, "n", QByteArray::number(std::clamp(request.count, 1, kMaxImagesPerRequest)));
  body += form_field(boundary, "size", size_parameter(request.size).toUtf8());
  if (!request.compatible_fields) {
    body += form_field(boundary, "quality", request.quality.toUtf8());
  body += form_field(boundary, "background", request.background.toUtf8());
  body += form_field(boundary, "moderation", QByteArray(kModeration));
  } else {
    body += form_field(boundary, "response_format", QByteArrayLiteral("b64_json"));
  }
  if (!request.compatible_fields && !request.complexity.isEmpty()) {
    body += form_field(boundary, "complexity", request.complexity.toUtf8());
  }
  if (request.animated_gif) {
    // GIF edits take no mask: an animation starts from the reference images only.
    Q_ASSERT(request.edit_image.isNull());
    body += form_field(boundary, "output_format", QByteArrayLiteral("gif"));
    body += form_field(boundary, "frame_count",
                       QByteArray::number(std::clamp(request.frame_count, kMinGifFrames, kMaxGifFrames)));
    body += form_field(boundary, "frame_duration_ms",
                       QByteArray::number(std::clamp(request.frame_duration_ms, kMinGifFrameMs, kMaxGifFrameMs)));
  } else if (!request.compatible_fields) {
    body += form_field(boundary, "output_format", QByteArrayLiteral("png"));
  }
  if (!request.edit_image.isNull() && !request.animated_gif) {
    // A selection edit (Edit, Remove): the edit image and its markup or its mask (the API
    // refuses both together). Reference images follow the edit image only with markup (Edit,
    // Seth's decision 2026-11-06), never with a mask (docs/legal-constraints.md,
    // "Prompt-driven image generation").
    Q_ASSERT(request.edit_markup.isNull() || request.edit_mask.isNull());
    Q_ASSERT(request.references.empty() || request.edit_mask.isNull());
    append_image(request.edit_image, "image", request.edit_mask.isNull());
    if (request.edit_mask.isNull()) {
      const auto extra = std::min<std::size_t>(request.references.size(), kMaxReferenceImages - 1);
      for (std::size_t index = 0; index < extra; ++index) {
        append_image(request.references[index], "reference-" + QByteArray::number(static_cast<qulonglong>(index + 1)), true);
      }
    }
    // Expand sends neither: the frame alone, its new area transparent.
    if (!request.edit_markup.isNull() || !request.edit_mask.isNull()) {
      const bool markup = !request.edit_markup.isNull();
      body += "--" + boundary + "\r\n";
      body += markup ? "Content-Disposition: form-data; name=\"markup\"; filename=\"markup.png\"\r\n"
                     : "Content-Disposition: form-data; name=\"mask\"; filename=\"mask.png\"\r\n";
      body += "Content-Type: image/png\r\n\r\n";
      body += png_bytes(markup ? request.edit_markup : request.edit_mask);
      body += "\r\n";
    }
    body += "--" + boundary + "--\r\n";
    return body;
  }
  // References: no "mask" part goes with them (an open decision in docs/legal-constraints.md).
  const auto count = std::min<std::size_t>(request.references.size(), kMaxReferenceImages);
  for (std::size_t index = 0; index < count; ++index) {
    append_image(request.references[index], "reference-" + QByteArray::number(static_cast<qulonglong>(index + 1)), true);
  }
  body += "--" + boundary + "--\r\n";
  return body;
}

GenerateResult parse_images_response(const QByteArray& body, QString* error) {
  GenerateResult result;
  QJsonParseError parse_error{};
  const auto document = QJsonDocument::fromJson(body, &parse_error);
  if (parse_error.error != QJsonParseError::NoError || !document.isObject()) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI sent a reply Patchy could not read.");
    }
    return result;
  }
  const auto root = document.object();
  auto entries=root.value(QStringLiteral("data")).toArray();
  if(root.value("object").toString()=="interaction")
    for(const auto& step:root.value("steps").toArray())
      if(step.toObject()["type"]=="model_output")
        for(const auto& item:step.toObject()["content"].toArray())
          if(item.toObject()["type"]=="image")entries.append(QJsonObject{{"b64_json",item.toObject()["data"]}});
  for (const auto& entry : entries) {
    const auto encoded = entry.toObject().value(QStringLiteral("b64_json")).toString().toLatin1();
    if (encoded.isEmpty()) {
      continue;
    }
    auto bytes = QByteArray::fromBase64(encoded);
    auto image = QImage::fromData(bytes);
    if (image.isNull()) {
      continue;
    }
    result.images.push_back(image.convertToFormat(QImage::Format_RGBA8888));
    result.encoded.push_back(std::move(bytes));
  }
  const auto usage = root.value(QStringLiteral("usage")).toObject();
  result.input_tokens = usage.value(QStringLiteral("input_tokens")).toInteger();
  result.output_tokens = usage.value(QStringLiteral("output_tokens")).toInteger();
  result.total_tokens = usage.value(QStringLiteral("total_tokens")).toInteger(result.input_tokens + result.output_tokens);
  result.billed_cost = usage.value(QStringLiteral("cost")).toDouble(-1);
  result.billed_currency = usage.value(QStringLiteral("currency")).toString().toUpper();
  const auto details = usage.value("input_tokens_details").toObject();
  result.text_input = details.value("text_tokens").toInteger(-1);
  result.image_input = details.value("image_tokens").toInteger(-1);
  if (result.images.empty() && error != nullptr) {
    *error = QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI's reply held no image.");
  }
  return result;
}

namespace {

struct ApiError {
  QString message;
  QString code;
  QString type;
};

ApiError parse_api_error(const QByteArray& body) {
  const auto error = QJsonDocument::fromJson(body).object().value(QStringLiteral("error")).toObject();
  return {error.value(QStringLiteral("message")).toString().trimmed(), error.value(QStringLiteral("code")).toString(),
          error.value(QStringLiteral("type")).toString()};
}

bool out_of_credit(const ApiError& error) {
  return error.code == QLatin1String("insufficient_quota") || error.type == QLatin1String("insufficient_quota");
}

bool needs_verification(const ApiError& error, int http_status) {
  return http_status == 403 && error.message.contains(QStringLiteral("verif"), Qt::CaseInsensitive);
}

}  // namespace

QString api_error_message(const QByteArray& body, int http_status) {
  const auto error = parse_api_error(body);
  if (http_status == 401 || error.code == QLatin1String("invalid_api_key")) {
    return QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI did not accept this API key. Check that it was copied whole, or create a new one.");
  }
  if (out_of_credit(error)) {
    return QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Your OpenAI account is out of credit, so nothing was generated. Add credit to keep going.");
  }
  if (error.code == QLatin1String("billing_hard_limit_reached")) {
    return QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Your OpenAI account has reached its spending limit, so nothing was generated. Raise the limit "
                "to keep going.");
  }
  if (http_status == 429) {
    return QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI is limiting requests from this key right now. Wait a moment and try again.");
  }
  if (error.code == QLatin1String("moderation_blocked") ||
      error.message.contains(QStringLiteral("safety system"), Qt::CaseInsensitive)) {
    return QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI's safety system declined this request. Try rewording the prompt or using other images.");
  }
  if (needs_verification(error, http_status)) {
    return QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "This model needs a verified OpenAI organization. Verify it, then try again.");
  }
  if (http_status == 404 || error.code == QLatin1String("model_not_found")) {
    return QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "This API key cannot use the chosen model. Pick the other model, or check the key's project "
                "permissions.");
  }
  if (http_status >= 500) {
    return QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI had a problem on its side (HTTP %1). Try again in a moment.").arg(http_status);
  }
  if (!error.message.isEmpty()) {
    return error.message;
  }
  return QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI returned HTTP status %1.").arg(http_status);
}

ErrorHelp api_error_help(const QByteArray& body, int http_status) {
  const auto error = parse_api_error(body);
  if (http_status == 401 || error.code == QLatin1String("invalid_api_key")) {
    return {QStringLiteral("https://platform.openai.com/api-keys"), QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Manage API keys")};
  }
  if (out_of_credit(error)) {
    return {QStringLiteral("https://platform.openai.com/settings/organization/billing/overview"), QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Add credit")};
  }
  if (error.code == QLatin1String("billing_hard_limit_reached")) {
    return {QStringLiteral("https://platform.openai.com/settings/organization/limits"), QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Open spending limits")};
  }
  if (needs_verification(error, http_status)) {
    return {QStringLiteral("https://platform.openai.com/settings/organization/general"), QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Verify organization")};
  }
  return {};
}

QStringList image_model_ids(const QByteArray& models_body, QString* error) {
  QStringList ids;
  const auto document = QJsonDocument::fromJson(models_body);
  const auto root = document.object();
  const auto paths = root["paths"].toObject();
  if (!paths.isEmpty()) {
    for (auto it=paths.begin(); it!=paths.end(); ++it) {
      const auto id=it.key().mid(4);
      if (it.key().startsWith("/v1/flux-") && it.value().toObject()["post"].isObject() &&
          !id.contains("video") && !id.contains('/') && !id.contains("finetuned") &&
          !id.endsWith("-fill") && !id.endsWith("-expand")) ids.append(id);
    }
    return ids;
  }
  const QJsonValue dash = root["output"].toObject()["models"];
  const auto rows = dash.isArray() ? dash : root["data"].isArray() ? root["data"] :
                    document.isArray() ? QJsonValue(document.array()) : root["models"];
  if (!rows.isArray()) {
    if (error) *error = QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Invalid model list.");
    return ids;
  }
  for (const auto& entry : rows.toArray()) {
    const auto row = entry.toObject();
    auto id = entry.toString(row["model"].toString(row["id"].toString(row["name"].toString()))).trimmed();
    if (id.startsWith("models/")) id.remove(0,7);
    if (id.isEmpty() || id.size()>255 || id.contains(QRegularExpression(R"(\s)"))) continue;
    const auto lower = id.toLower();
    const auto modalities = row["architecture"].toObject()["output_modalities"].toArray();
    if (dash.isArray() ? lower.startsWith("qwen-image") :
        (modalities.contains("image") || row["outputModalities"].toArray().contains("IMAGE") || lower.contains("image") || lower.contains("banana") ||
         lower.contains("seedream") || lower.contains("flux") || lower.contains("imagen")) && !lower.contains("video"))
      ids.append(id);
  }
  ids.removeDuplicates();
  std::sort(ids.begin(), ids.end(), [](const QString& a, const QString& b) { return a > b; });
  return ids;
}

std::vector<GifFrame> gif_frames(const QByteArray& gif, QString* error) {
  std::vector<GifFrame> frames;
  QBuffer buffer;
  buffer.setData(gif);
  buffer.open(QIODevice::ReadOnly);
  QImageReader reader(&buffer, "gif");
  // qgif returns fully composited full-canvas frames; nextImageDelay() is the frame just read
  // (the GIF import's own reading, main_window_files.cpp).
  while (true) {
    auto frame = reader.read();
    if (frame.isNull()) {
      break;
    }
    frames.push_back({frame.convertToFormat(QImage::Format_RGBA8888), reader.nextImageDelay()});
    if (!reader.canRead()) {
      break;
    }
  }
  if (frames.size() < 2 && error != nullptr) {
    *error = QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI's reply held no animation.");
  }
  if (frames.size() < 2) {
    frames.clear();
  }
  return frames;
}

QByteArray png_bytes(const QImage& image) {
  // A fresh image from the pixel rows only, so no text chunk or other metadata from the
  // source travels with the request.
  const auto source = image.convertToFormat(QImage::Format_RGBA8888);
  QImage clean(source.width(), source.height(), QImage::Format_RGBA8888);
  for (int y = 0; y < source.height(); ++y) {
    std::memcpy(clean.scanLine(y), source.constScanLine(y), static_cast<std::size_t>(source.width()) * 4U);
  }
  QByteArray bytes;
  QBuffer buffer(&bytes);
  buffer.open(QIODevice::WriteOnly);
  QImageWriter writer(&buffer, "png");
  (void)writer.write(clean);
  return bytes;
}

QImage placed_image(const QImage& image, QSize canvas, bool fit_to_canvas, QPoint* origin) {
  auto source = image.convertToFormat(QImage::Format_RGBA8888);
  if (fit_to_canvas && canvas.isValid() && source.size() != canvas) {
    source = source.convertToFormat(QImage::Format_RGBA8888_Premultiplied)
                 .scaled(canvas, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                 .convertToFormat(QImage::Format_RGBA8888);
  }
  if (origin != nullptr) {
    *origin = QPoint(static_cast<int>(std::floor((canvas.width() - source.width()) / 2.0)),
                     static_cast<int>(std::floor((canvas.height() - source.height()) / 2.0)));
  }
  return source;
}

QImage prepare_reference_image(const QImage& image) {
  if (image.isNull()) {
    return {};
  }
  auto prepared = image.convertToFormat(QImage::Format_RGBA8888);
  if (std::max(prepared.width(), prepared.height()) > kReferenceMaxEdge) {
    prepared = prepared.convertToFormat(QImage::Format_RGBA8888_Premultiplied)
                   .scaled(kReferenceMaxEdge, kReferenceMaxEdge, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_RGBA8888);
  }
  return prepared;
}

QImage load_reference_image_file(const QString& path, QString* error) {
  QImageReader reader(path);
  reader.setAutoTransform(true);
  const auto image = reader.read();
  if (image.isNull()) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Could not read %1: %2").arg(QFileInfo(path).fileName(), reader.errorString());
    }
    return {};
  }
  return prepare_reference_image(image);
}

std::unique_ptr<KeyStore> make_system_key_store([[maybe_unused]] const QString& name, [[maybe_unused]] const QString& path) {
#if defined(Q_OS_WIN)
  return std::make_unique<WindowsKeyStore>(name.toStdWString());
#elif defined(Q_OS_MACOS)
  auto service = name.toCFString();
  auto store = std::make_unique<MacKeyStore>(service);
  CFRelease(service);
  return store;
#else
  return std::make_unique<FileKeyStore>(path);
#endif
}

std::unique_ptr<KeyStore> make_system_key_store() {
#if defined(Q_OS_WIN)
  return std::make_unique<WindowsKeyStore>();
#elif defined(Q_OS_MACOS)
  return std::make_unique<MacKeyStore>();
#else
  return std::make_unique<FileKeyStore>(key_file_path());
#endif
}

QString key_file_path() {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/openai-api-key");
}

std::unique_ptr<KeyStore> make_file_key_store(const QString& path) { return std::make_unique<FileKeyStore>(path); }

void isolate_key_stores_for_testing(const QString& directory) {
  fixture_key_directory = directory;
}

void set_key_store_factory_for_testing(std::function<std::unique_ptr<KeyStore>()> factory) {
  key_store_factory() = std::move(factory);
}

std::unique_ptr<KeyStore> make_key_store() {
  if (key_store_factory()) {
    return key_store_factory()();
  }
  if (!fixture_key_directory.isEmpty()) return make_file_key_store(QDir(fixture_key_directory).filePath("openai"));
  return make_system_key_store();
}

std::unique_ptr<KeyStore> make_seedream_key_store() {
  if (!fixture_key_directory.isEmpty()) return make_file_key_store(QDir(fixture_key_directory).filePath("seedream"));
#if defined(Q_OS_MACOS)
  if (!key_store_factory()) return std::make_unique<MacKeyStore>(CFSTR("com.rtsoft.patchy.seedream"));
#elif defined(Q_OS_WIN)
  if (!key_store_factory()) return std::make_unique<WindowsKeyStore>(L"com.rtsoft.patchy.seedream");
#endif
  return {};
}

std::unique_ptr<KeyStore> make_account_key_store(const QString& id) {
  const QUuid uuid(id);
  if (uuid.isNull()) return {};
  const auto name=QStringLiteral("com.rtsoft.patchy.image-account.")+uuid.toString(QUuid::WithoutBraces);
  if (!fixture_key_directory.isEmpty()) return make_file_key_store(QDir(fixture_key_directory).filePath(name));
  if (key_store_factory()) return {};
#if defined(Q_OS_MACOS)
  const auto service=name.toCFString();
  auto store=std::make_unique<MacKeyStore>(service);
  CFRelease(service);
  return store;
#elif defined(Q_OS_WIN)
  return std::make_unique<WindowsKeyStore>(name.toStdWString());
#else
  return {};
#endif
}

QString environment_api_key() {
  return QProcessEnvironment::systemEnvironment().value(QStringLiteral("OPENAI_API_KEY")).trimmed();
}

Client::Client(QObject* owner, QNetworkAccessManager* network) : owner_(owner), manager_(network ? network : new QNetworkAccessManager(owner)), base_url_(default_base_url()) {
  const auto override_url = QProcessEnvironment::systemEnvironment().value(QStringLiteral("PATCHY_OPENAI_BASE_URL"));
  if (!override_url.isEmpty()) {
    base_url_ = QUrl(override_url);
  }
}

Client::~Client() { cancel(); }

bool Client::busy() const { return submission_timer_.isActive() || preparing_ || !reply_.isNull(); }

QNetworkRequest Client::make_request(const QString& path) const {
  QUrl url(image_base(base_url_.toString()));
  auto base_path = url.path();
  while (base_path.endsWith(QLatin1Char('/'))) {
    base_path.chop(1);
  }
  if (base_path=="/compatible-mode/v1" && url.host()=="dashscope.aliyuncs.com" && (path.startsWith("/services/aigc/") || path=="/models"))
    base_path="/api/v1";
  url.setPath(base_path + path);
  QNetworkRequest request(url);
  if (url.host()=="generativelanguage.googleapis.com") request.setRawHeader("x-goog-api-key",api_key_.toUtf8());
  else request.setRawHeader("Authorization", "Bearer " + api_key_.toUtf8());
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
  request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
  request.setTransferTimeout(kTransferTimeoutMs);
  return request;
}

void Client::watch(QNetworkReply* reply, std::function<void(const QByteArray&)> done,
                   std::function<void(QString)> failed) {
  reply_ = reply;
  last_help_ = {};
  QObject::connect(reply, &QNetworkReply::finished, owner_,
                   [this, reply, done = std::move(done), failed = std::move(failed)] {
                     reply->deleteLater();
                     if (reply->property("patchyCancelled").toBool()) {
                       return;
                     }
                     if (reply_ == reply) {
                       reply_ = nullptr;
                     }
                     const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                     const auto body = reply->readAll();
                     if (payment_uncertain_ && reply->operation() == QNetworkAccessManager::PostOperation && (status == 400 || status == 401 || status == 403 || status == 404 ||
                                                status == 413 || status == 415 || status == 422 || status == 429))
                       payment_uncertain_ = false;
                     if (payment_uncertain_ && reply->operation() == QNetworkAccessManager::PostOperation && (status < 200 || status >= 300 || reply->error() != QNetworkReply::NoError)) {
                       const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
                       const QString stage = status >= 200 && status < 300 ? (zh ? "读取返图" : "Reading result") : (zh ? "提交或等待响应" : "Submitting or awaiting response");
                       failed(stage + (zh ? "失败，可能已计费，请核对用量 · " : " failed. Check usage before resubmitting. ") +
                              (status ? QStringLiteral("HTTP %1 · ").arg(status) : QString()) + reply->errorString());
                       return;
                     }
                     if (status==400 && reply->property("arkPlanProbe").toBool()) {
                       const auto error=QJsonDocument::fromJson(body).object()["error"].toObject();
                       if (error["code"]=="MissingParameter" && error["message"].toString().contains("model")) {
                         done(body);
                         return;
                       }
                     }
                     if (status >= 200 && status < 300 && reply->error() == QNetworkReply::NoError) {
                       done(body);
                     } else if (status > 0) {
                       if (provider_ != Provider::OpenAI) {
                         const auto message = QJsonDocument::fromJson(body).object()["error"].toObject()["message"].toString();
                         if (provider_ == Provider::Seedream && status == 429 &&
                             message.contains("Safe Experience Mode", Qt::CaseInsensitive)) {
                           const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
                           failed(zh ? QStringLiteral("HTTP 429 · 当前模型已达到安全体验模式的用量上限。请到火山方舟控制台调整该模型的限额或关闭安全体验模式，再重新生成。")
                                     : QStringLiteral("HTTP 429 · Model usage limit reached. Adjust the limit or disable Safe Experience Mode in Ark Model Activation, then try again."));
                           return;
                         }
                         const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
                         QString hint;
                         if (status==401) hint=zh?"请重新复制此网关的完整密钥并保存。":"Copy the complete key from this gateway and save it.";
                         if (status==403) hint=zh?"请检查密钥的模型权限。":"Check the model permissions for this key.";
                         if (status==404) hint=zh?"核对基础地址、版本路径及模型 ID。":"Check the base URL, version path and exact model ID.";
                         if (status==413) hint=zh?"上传内容过大，请减小参考图尺寸或减少张数。":"Reduce reference image dimensions or count.";
                         failed(QStringLiteral("HTTP %1 · %2").arg(status).arg(message.isEmpty() ? reply->errorString() : message)+" "+hint);
                         return;
                       }
                       last_help_ = api_error_help(body, status);
                       failed(api_error_message(body, status));
                     } else if (provider_ != Provider::OpenAI) {
                       failed(reply->errorString());
                     } else if (reply->error() == QNetworkReply::OperationCanceledError) {
                       failed(QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "OpenAI did not answer in time."));
                     } else {
                       failed(QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Could not reach OpenAI: %1").arg(reply->errorString()));
                     }
                   });
}

void Client::post_prepared(const QString& path, const QByteArray& content_type, std::function<QByteArray()> build_body,
                           std::function<void(const QByteArray&)> done, std::function<void(QString)> failed) {
  cancel();
  last_path_ = path;
  preparing_ = true;
  const auto generation = ++generation_;
  auto body = std::make_shared<QByteArray>();
  // The worker owns copies of everything it reads; it deletes itself when done, whatever
  // happened to the request or the dialog meanwhile.
  auto* worker = QThread::create([body, build = std::move(build_body)] { *body = build(); });
  QObject::connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  QObject::connect(worker, &QThread::finished, owner_,
                   [this, generation, body, path, content_type, done = std::move(done), failed = std::move(failed)] {
                     if (generation != generation_) {
                       return;  // cancelled or replaced while the body was being built
                     }
                     preparing_ = false;
                     auto network_request = make_request(path);
                     network_request.setHeader(QNetworkRequest::ContentTypeHeader, QString::fromLatin1(content_type));
                     if (network_request.url().host() == "api.openai.com" && path == "/images/edits") {
                       if (body->size() > 48 * 1024 * 1024) {
                         failed(QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Upload exceeds 48 MiB. Reduce references. Request not sent."));
                         return;
                       }
                       network_request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
                       payment_uncertain_ = true;
                     }
                     if (!submitted_at_.isValid()) submitted_at_ = QDateTime::currentDateTimeUtc();
                     watch(manager_->post(network_request, *body), done, failed);
                   });
  worker->start();
}

void Client::list_models(std::function<void(QStringList)> done, std::function<void(QString)> failed,
                         bool openrouter_key_check) {
  cancel();
  if (image_base(base_url_.toString())==kArkPlan) {
    last_path_="/images/generations";
    auto request=make_request(last_path_);
    request.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    auto* reply=manager_->post(request,QByteArrayLiteral("{}"));
    reply->setProperty("arkPlanProbe",true);
    watch(reply,[done,failed](const QByteArray& raw) {
      if (QJsonDocument::fromJson(raw).object()["error"].toObject()["code"]=="MissingParameter") done(ark_plan_models());
      else failed(QStringLiteral("Agent Plan · Unexpected response"));
    },failed);
    return;
  }
  last_path_ = openrouter_key_check ? QStringLiteral("/key") : QStringLiteral("/models");
  const auto base = QUrl(image_base(base_url_.toString()));
  if (base.toString()=="https://api.bfl.ai/v1" && !openrouter_key_check) {
    QNetworkRequest catalog(QUrl(QStringLiteral("https://api.bfl.ai/openapi.json")));
    catalog.setTransferTimeout(kTransferTimeoutMs);
    watch(manager_->get(catalog), [done,failed](const QByteArray& body) {
      QString error;
      auto ids=image_model_ids(body,&error);
      if (error.isEmpty()) done(std::move(ids)); else failed(error);
    },failed);
    return;
  }
  const bool dash = !openrouter_key_check && qwen_catalog(base.toString());
  const bool google = !openrouter_key_check && base.host()=="generativelanguage.googleapis.com";
  const auto fetch = [this, done, failed, dash, google, openrouter_key_check]
      (auto self, int page, QString token, QStringList ids) -> void {
    auto request = make_request(last_path_);
    auto url = request.url();
    QUrlQuery query;
    if (dash) {
      query.addQueryItem("name","qwen-image");
      query.addQueryItem("page_size","100");
      query.addQueryItem("page_no",QString::number(page));
    } else if (google) {
      query.addQueryItem("pageSize","100");
      if (!token.isEmpty()) query.addQueryItem("pageToken",token);
    }
    url.setQuery(query);
    request.setUrl(url);
    watch(manager_->get(request), [=](const QByteArray& body) mutable {
      const auto root = QJsonDocument::fromJson(body).object();
      QString error;
      if (!openrouter_key_check) ids.append(image_model_ids(body,&error));
      else if (!root["data"].isObject()) error = QStringLiteral("Invalid account response");
      if (!error.isEmpty()) { failed(error); return; }
      const auto output = root["output"].toObject();
      const auto next = root["nextPageToken"].toString();
      const auto size = output["page_size"].toInt(100);
      if ((google && !next.isEmpty()) || (dash && size>0 && qint64(page)*size < output["total"].toInt())) {
        if (page>=64 || (google && token==next) || (dash && output["page_no"].toInt(page)!=page)) {
          failed(QStringLiteral("Invalid model pagination")); return;
        }
        self(self,page+1,next,std::move(ids));
        return;
      }
      ids.removeDuplicates();
      done(std::move(ids));
    }, failed);
  };
  fetch(fetch,1,{},{});

}

int Client::countdown_seconds() const {
  return submission_timer_.isActive() ? std::max(1,(submission_timer_.remainingTime()+999)/1000) : 0;
}

void Client::schedule_submission(std::function<void()> send) {
  cancel();
  submitted_at_ = {};
  payment_uncertain_ = false;
  send();
}

void Client::generate(const GenerateRequest& request, std::function<void(GenerateResult)> done,
                      std::function<void(QString)> failed) {
  schedule_submission([this, request, done=std::move(done), failed=std::move(failed)]() mutable {
    generate_now(request,std::move(done),std::move(failed));
  });
}

static QString gateway_key(const QUrl& endpoint) {
  return "imageServices/protocol/" + QCryptographicHash::hash(image_base(endpoint.toString()).toUtf8(), QCryptographicHash::Sha256).toHex();
}
QString gateway_mode(const QUrl& endpoint) {
  return app_settings().value(gateway_key(endpoint),"auto").toString();
}
void set_gateway_mode(const QUrl& endpoint, const QString& mode) {
  app_settings().setValue(gateway_key(endpoint), mode);
}
bool uses_tasks(const QUrl& endpoint) {
  const auto mode = gateway_mode(endpoint);
  return mode=="tasks" || (mode=="auto" && (endpoint.host()=="api.hiapi.sh" || endpoint.host()=="api.hiapi.ai"));
}

void Client::generate_now(const GenerateRequest& request, std::function<void(GenerateResult)> done,
                      std::function<void(QString)> failed) {
  if (provider_==Provider::Compatible && uses_tasks(base_url_)) {
    const bool multiple = request.model != "grok-imagine-image-2.0/image-to-image";
    const bool edit = request.model.endsWith("/image-to-image") ||
        (!request.model.endsWith("/text-to-image") && (!request.references.empty() || !request.edit_image.isNull() || !request.hiapi_reference_url.isEmpty()));
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    if (request.count!=1 || request.animated_gif || !request.edit_mask.isNull()) {
      failed(zh ? "该接口每次生成一张静态图。请将数量设为 1，并使用普通生图模式。" : "Choose one still image without a mask."); return;
    }
    const int refs = int(request.references.size()) + !request.edit_image.isNull();
    const bool useLink = !request.hiapi_reference_url.isEmpty();
    const QUrl direct(request.hiapi_reference_url, QUrl::StrictMode);
    if (useLink && (!edit || !direct.isValid() || direct.scheme() != "https" || direct.host().isEmpty() || !direct.userInfo().isEmpty())) {
      failed(zh ? "请输入无需登录即可访问的 HTTPS 图片直链。" : "Enter a publicly accessible HTTPS image URL.");
      return;
    }
    if (edit && !multiple && !useLink && refs > 1) {
      failed(zh ? "Grok Image 2.0 只接收一张输入图。画布和参考图一起使用时，请为此席位选择 grok-imagine/image-to-image。"
                : "Grok Image 2.0 accepts one input image. To use the canvas with references, select grok-imagine/image-to-image for this seat.");
      return;
    }
    if (multiple && !useLink && refs > 3) {
      failed(zh ? "此模型最多接收三张输入图，包含画布选区。" : "This model accepts up to three inputs, including the canvas selection.");
      return;
    }
    if ((!useLink && ((!edit && refs) || (edit && !refs))) || !request.edit_markup.isNull()) {
      failed(zh ? "图生图请添加一张参考图；无参考图时请选择文生图模型。" :
                  "Choose one reference for image editing, or the text-to-image model for an empty input.");
      return;
    }
    const auto submitTask = [this,request,done,failed,multiple](const QJsonArray& urls) {
    QJsonObject input{{"prompt",request.prompt}};
    if (multiple && !urls.isEmpty()) input.insert("image_urls",urls);
    else if (!urls.isEmpty()) input.insert("image",urls.first());
    if (base_url_.path().isEmpty() || base_url_.path()=="/") last_path_="/v1/tasks";
    else last_path_="/tasks";
    submitted_at_=QDateTime::currentDateTimeUtc();
    auto network=make_request(last_path_);
    network.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    const auto body=QJsonDocument(QJsonObject{{"model",request.model},{"input",input}}).toJson(QJsonDocument::Compact);
    watch(manager_->post(network,body),[this,done,failed](const QByteArray& bytes) {
      const auto root=QJsonDocument::fromJson(bytes).object();
      const auto task=root["data"].toObject()["taskId"].toString();
      if (!QRegularExpression("^[a-zA-Z0-9_-]{1,160}$").match(task).hasMatch()) { failed("HiAPI: "+root["message"].toString("Missing task ID")); return; }
      poll_hiapi(task,0,done,failed);
    },failed);
    };
    if (!edit || useLink) {
      submitTask(useLink ? QJsonArray{request.hiapi_reference_url} : QJsonArray{});
      return;
    }
    auto images = request.references;
    if (!request.edit_image.isNull()) images.insert(images.begin(), request.edit_image);
    const auto upload = [this, images, submitTask, failed](auto self, size_t index, QJsonArray urls) -> void {
      const auto png = png_bytes(images[index]);
      if (png.isEmpty() || png.size()>10000000) {
        failed(QStringLiteral("无法上传图片，请检查图片并将每张限制在 10 MB 内。")); return;
      }
      const auto boundary = QByteArray("----PatchyStationUpload");
      auto net = make_request(base_url_.path().isEmpty() || base_url_.path()=="/" ? "/v1/uploads" : "/uploads");
      net.setHeader(QNetworkRequest::ContentTypeHeader, "multipart/form-data; boundary=" + boundary);
      const auto body = "--"+boundary+"\r\nContent-Disposition: form-data; name=\"file\"; filename=\"input.png\"\r\nContent-Type: image/png\r\n\r\n"+png+"\r\n--"+boundary+"--\r\n";
      watch(manager_->post(net,body), [self,index,urls,images,submitTask,failed](const QByteArray& bytes) mutable {
        const auto obj=QJsonDocument::fromJson(bytes).object();
        const QUrl url(obj["url"].toString(obj["data"].toObject()["url"].toString()),QUrl::StrictMode);
        if (!url.isValid() || url.scheme()!="https" || url.host().isEmpty() || !url.userInfo().isEmpty()) {
          failed(QStringLiteral("上传未返回有效临时链接")); return;
        }
        urls.append(url.toString());
        if (index+1==images.size()) submitTask(urls);
        else self(self,index+1,urls);
      },failed);
    };
    upload(upload,0,{});
    return;
  }
  const bool router=provider_==Provider::Compatible && gateway_mode(base_url_)=="auto" && base_url_.host()=="openrouter.ai";
  const bool google=provider_==Provider::Compatible && gateway_mode(base_url_)=="auto" && base_url_.host()=="generativelanguage.googleapis.com";
  if((router || google) && (request.animated_gif || !request.edit_mask.isNull())){
    failed(QStringLiteral("此生图接口支持图片生成与参考图编辑。动画和蒙版移除请使用对应模型。"));return;
  }
  const auto root=image_base(base_url_.toString());
  if ((root=="https://api.minimax.cn/v1" || root=="https://api.minimax.io/v1") && request.model=="image-01") {
    if (!request.edit_image.isNull() || !request.references.empty()) {
      failed(QStringLiteral("MiniMax image-01 · 此预设仅支持文生图"));return;
    }
    cancel();
    const QJsonObject payload{{"model",request.model},{"prompt",request.prompt},{"response_format","url"},{"n",1}};
    generate_series("/image_generation",QJsonDocument(payload).toJson(QJsonDocument::Compact),
                    std::clamp(request.count,1,kMaxImagesPerRequest),{},done,failed);
    return;
  }
  const bool ark=root==kArkPlan || root==kArkBaseUrl;
  const bool nativeQwen=root==kQwenPlan || root==kQwenNative || root.endsWith(".maas.aliyuncs.com/api/v1") ||
      (root=="https://dashscope.aliyuncs.com/compatible-mode/v1" && request.model.startsWith("qwen-image"));
  if (root==kArkBaseUrl && ark_plan_models().contains(image_model(root,request.model))) {
    failed(QStringLiteral("Doubao API · 请重新选择普通 API 模型，套餐模型需要 Agent Plan 接口。")); return;
  }
  if (root==kArkPlan && !ark_plan_models().contains(image_model(root,request.model))) {
    failed(QStringLiteral("Agent Plan · 请选择 5.5、5.0 Pro 或 5.0 Flash")); return;
  }
  if (provider_ == Provider::Seedream || ark || nativeQwen || router || google) {
    if ((provider_ == Provider::Seedream || ark) && request.references.size() + !request.edit_image.isNull() > 10) {
      failed(QCoreApplication::translate("patchy::ui::OpenAiImagesDialog", "Seedream accepts up to 10 input images."));
      return;
    }
    cancel();
    preparing_ = true;
    const auto generation = generation_;
    auto bytes = std::make_shared<QByteArray>();
    auto* worker = QThread::create([request, bytes, router, google, root, nativeQwen] {
      if(google) {
        QJsonArray input{QJsonObject{{"type","text"},{"text",request.prompt}}};
        const auto add=[&](const QImage& image){
          if(!image.isNull())input.append(QJsonObject{{"type","image"},{"mime_type","image/png"},
              {"data",QString::fromLatin1(png_bytes(image).toBase64())}});
        };
        add(request.edit_image);
        for(const auto& ref:request.references)add(ref);
        add(request.edit_markup);
        *bytes=QJsonDocument(QJsonObject{{"model",request.model},{"input",input}}).toJson(QJsonDocument::Compact);
        return;
      }
      auto size = request.size;
      QString dimensions = QStringLiteral("2K");
      if (size.isValid() && !size.isEmpty()) {
        const auto pixels = double(size.width()) * size.height();
        const auto factor = std::sqrt(std::clamp(pixels, 1024.*1024., 2880.*2880.) / pixels);
        dimensions = QStringLiteral("%1x%2").arg(qRound(size.width()*factor)).arg(qRound(size.height()*factor));
      }
      QJsonObject object{{"model", request.model}, {"prompt", request.prompt}, {"size", dimensions},
                         {"response_format", "b64_json"}, {"output_format", "png"}, {"watermark", false}};
      if(router) object={{"model",request.model},{"prompt",request.prompt},{"response_format","b64_json"}};
      if (!router && request.background == "transparent") object.insert("background", "transparent");
      QJsonArray images;
      auto append = [&images](const QImage& image) {
        images.append(QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png_bytes(image).toBase64()));
      };
      if (!request.edit_image.isNull()) append(request.edit_image);
      for (const auto& ref : request.references) append(ref);
      if(router && !request.edit_markup.isNull()) append(request.edit_markup);
      if (nativeQwen) {
        QJsonArray content;
        for (const auto& image:images) content.append(QJsonObject{{"image",image}});
        content.append(QJsonObject{{"text",request.prompt}});
        const QJsonArray messages{QJsonObject{{"role","user"},{"content",content}}};
        object={{"model",request.model},{"input",QJsonObject{{"messages",messages}}},
                {"parameters",QJsonObject{{"n",1},{"watermark",false}}}};
      } else if(router && !images.isEmpty()){
        QJsonArray inputs;
        for(const auto& image:images) inputs.append(QJsonObject{{"type","image_url"},{"image_url",QJsonObject{{"url",image}}}});
        object.insert("input_references",inputs);
      } else if (!images.isEmpty()) object.insert("image", images.size()==1 ? images.at(0) : QJsonValue(images));
      if (root==kArkPlan || root==kArkBaseUrl) object["model"]=image_model(root,request.model);
      if (root==kArkPlan) object["size"]="2K";
      *bytes = QJsonDocument(object).toJson(QJsonDocument::Compact);
    });
    QObject::connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    QObject::connect(worker, &QThread::finished, owner_, [this, bytes, generation, count=request.count, done, failed, router, google, nativeQwen] {
      if (generation != generation_) return;
      preparing_ = false;
      generate_series(nativeQwen?QStringLiteral("/services/aigc/multimodal-generation/generation"):google?QStringLiteral("/interactions"):router?QStringLiteral("/images"):QStringLiteral("/images/generations"), *bytes, std::clamp(count, 1, kMaxImagesPerRequest), {}, done, failed);
    });
    worker->start();
    return;
  }
  const bool qwen=provider_==Provider::Compatible && request.model.startsWith("qwen-image-") &&
      (base_url_.host()=="dashscope.aliyuncs.com" || base_url_.host().endsWith(".maas.aliyuncs.com") || base_url_.host()=="dashscope-intl.aliyuncs.com");
  const bool json = qwen || (request.references.empty() && request.edit_image.isNull());
  const auto boundary = "patchy-" + QUuid::createUuid().toByteArray(QUuid::Id128);
  post_prepared(json ? QStringLiteral("/images/generations") : QStringLiteral("/images/edits"),
                json ? QByteArrayLiteral("application/json") : "multipart/form-data; boundary=" + boundary,
                [request, boundary, json, qwen, optimize = base_url_.host() == "api.openai.com" && request.model.startsWith("gpt-image")] {
                  if(qwen){
                    QJsonObject object{{"model",request.model},{"prompt",request.prompt},{"n",request.count},{"response_format","b64_json"}};
                    QJsonArray images;
                    const auto add=[&](const QImage& image){if(!image.isNull())images.append("data:image/png;base64,"+QString::fromLatin1(png_bytes(image).toBase64()));};
                    add(request.edit_image);
                    for(const auto& ref:request.references)add(ref);
                    if(!images.isEmpty())object.insert("image",images);
                    return QJsonDocument(object).toJson(QJsonDocument::Compact);
                  }
                  if (json && request.compatible_fields) {
                    QJsonObject object{{"model", request.model}, {"prompt", request.prompt}, {"n", request.count},
                                       {"response_format", "b64_json"}};
                    if (request.size.isValid()) object.insert("size",size_parameter(request.size));
                    return QJsonDocument(object).toJson(QJsonDocument::Compact);
                  }
                  return json ? QJsonDocument(generation_request_json(request)).toJson(QJsonDocument::Compact)
                              : edits_multipart_body(request, boundary, optimize);
                },
        [this, done = std::move(done), failed](const QByteArray& body) {
          QString error;
          auto result = parse_images_response(body, &error);
          if (result.images.empty()) {
            failed(error);
            return;
          }
          payment_uncertain_ = false;
          done(std::move(result));
        },
        failed);
}

void Client::poll_hiapi(QString task, int attempts, std::function<void(GenerateResult)> done, std::function<void(QString)> failed) {
  if (attempts>=300) { failed(QStringLiteral("HiAPI · Poll timed out. Check task %1 in your dashboard before retrying.").arg(task)); return; }
  preparing_=true;
  QTimer::singleShot(2000,&submission_timer_,[this,task,attempts,done,failed,generation=generation_] {
    if (generation!=generation_) return;
    preparing_=false;
    watch(manager_->get(make_request(last_path_+"/"+task)),[this,task,attempts,done,failed](const QByteArray& bytes) {
      const auto root=QJsonDocument::fromJson(bytes).object();
      const auto data=root["data"].toObject();
      const auto status=data["status"].toString();
      if (status=="fail" || status=="failed" || status=="cancelled" || status.isEmpty()) {
        failed("HiAPI · "+data["error"].toObject()["message"].toString(root["message"].toString(status))); return;
      }
      if (status!="success") { poll_hiapi(task,attempts+1,done,failed); return; }
      const auto output=data["output"].toArray();
      const QUrl url(output.isEmpty()?QString():output.first().toObject()["url"].toString());
      if (!url.isValid() || url.scheme()!="https" || url.host().isEmpty() || !url.userInfo().isEmpty()) { failed("HiAPI · Invalid result URL"); return; }
      const bool hiapi = base_url_.host()=="api.hiapi.sh" || base_url_.host()=="api.hiapi.ai";
      if (url.host()!=base_url_.host() && !(hiapi && (url.host().endsWith(".hiapi.ai") || url.host().endsWith(".hiapi.sh")))) {
        failed(QStringLiteral("返图域名与服务商不匹配")); return;
      }
      QNetworkRequest download(url);
      download.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
      download.setTransferTimeout(kTransferTimeoutMs);
      watch(manager_->get(download),[done,failed](const QByteArray& imageData) {
        auto image=QImage::fromData(imageData);
        if (image.isNull()) { failed("HiAPI · Could not decode the result image"); return; }
        GenerateResult result;
        result.images.push_back(std::move(image));
        done(std::move(result));
      },failed);
    },failed);
  });
}

void Client::generate_series(QString path, QByteArray body, int remaining, GenerateResult collected,
                               std::function<void(GenerateResult)> done, std::function<void(QString)> failed) {
  last_path_ = path;
  auto network = make_request(last_path_);
  network.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  auto fail = [collected, done, failed](const QString& error) mutable {
    if (collected.images.empty()) { failed(error); return; }
    collected.partial_error = error;
    done(std::move(collected));
  };
  if (!submitted_at_.isValid()) submitted_at_ = QDateTime::currentDateTimeUtc();
  watch(manager_->post(network, body), [this, path, body, remaining, collected, done, failed, fail](const QByteArray& reply) mutable {
    if (path.startsWith("/services/aigc/") || path=="/image_generation") {
      const auto root=QJsonDocument::fromJson(reply).object();
      const auto choices=root["output"].toObject()["choices"].toArray();
      const auto content=choices.at(0).toObject()["message"].toObject()["content"].toArray();
      QUrl imageUrl;
      if (path=="/image_generation") {
        const auto status=root["base_resp"].toObject();
        if (status["status_code"].toInt()!=0) {fail("MiniMax · "+status["status_msg"].toString());return;}
        imageUrl=QUrl(root["data"].toObject()["image_urls"].toArray().at(0).toString());
      }
      for (const auto& part:content) if (part.toObject()["image"].isString()) {
        imageUrl=QUrl(part.toObject()["image"].toString()); break;
      }
      if (imageUrl.scheme()!="https" || imageUrl.host().isEmpty() || !imageUrl.userInfo().isEmpty()) {
        fail(QStringLiteral("Invalid result URL")); return;
      }
      QNetworkRequest download(imageUrl);
      download.setTransferTimeout(kTransferTimeoutMs);
      watch(manager_->get(download),[this,path,body,remaining,collected,done,failed,fail](const QByteArray& data) mutable {
        auto result=QImage::fromData(data);
        if (result.isNull()) {fail(QStringLiteral("Invalid image"));return;}
        collected.images.push_back(std::move(result));
        if (remaining>1) generate_series(path,body,remaining-1,std::move(collected),done,failed);
        else done(std::move(collected));
      },fail);
      return;
    }
    QString error;
    auto result = parse_images_response(reply, &error);
    if (result.images.empty()) { fail(error); return; }
    collected.images.push_back(std::move(result.images.front()));
    if(!result.encoded.empty()) collected.encoded.push_back(std::move(result.encoded.front()));
    collected.total_tokens += result.total_tokens;
    if (collected.images.size()==1) {
      collected.billed_cost=result.billed_cost;
      collected.billed_currency=result.billed_currency;
    } else if (collected.billed_cost>=0 && result.billed_cost>=0 && collected.billed_currency==result.billed_currency) {
      collected.billed_cost+=result.billed_cost;
    } else {
      collected.billed_cost=-1;
      collected.billed_currency.clear();
    }
    if (remaining > 1) generate_series(path,body, remaining - 1, std::move(collected), done, failed);
    else done(std::move(collected));
  }, fail);
}

void Client::describe(const QImage& image, std::function<void(DescribeResult)> done,
                      std::function<void(QString)> failed) {
  schedule_submission([this, image, done=std::move(done), failed=std::move(failed)]() mutable {
    describe_now(image,std::move(done),std::move(failed));
  });
}

void Client::describe_now(const QImage& image, std::function<void(DescribeResult)> done,
                      std::function<void(QString)> failed) {
  post_prepared(QStringLiteral("/responses"), QByteArrayLiteral("application/json"),
                [image] {
                  return QJsonDocument(describe_request_json(image, QString::fromLatin1(kDescribeModel)))
                      .toJson(QJsonDocument::Compact);
                },
        [done = std::move(done), failed](const QByteArray& body) {
          QString error;
          auto result = parse_describe_response(body, &error);
          if (!error.isEmpty()) {
            failed(error);
            return;
          }
          done(std::move(result));
        },
        failed);
}

void Client::cancel() {
  submission_timer_.stop();
  QObject::disconnect(&submission_timer_, nullptr, &submission_timer_, nullptr);
  ++generation_;  // a body still being built is dropped when it finishes
  preparing_ = false;
  if (reply_.isNull()) {
    return;
  }
  QNetworkReply* reply = reply_;
  reply_ = nullptr;
  reply->setProperty("patchyCancelled", true);
  reply->abort();
}

}  // namespace patchy::ui::openai
