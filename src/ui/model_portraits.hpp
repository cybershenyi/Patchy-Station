#pragma once

#include "ui/dealer_card_artwork.hpp"
#include "ui/theme_palette.hpp"
#include <QIcon>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>

namespace patchy::ui {

struct ModelBrand {
  const char* id;
  QRgb accent;
};

inline ModelBrand model_brand(const QString& identity) {
  static const struct {
    const char* marker;
    ModelBrand brand;
  } aliases[] = {
    {"relay", {"relay", 0xFF9985D6}}, {"deepseek", {"deepseek", 0xFF558EDE}}, {"gpt", {"openai", 0xFF559D84}},
    {"openai", {"openai", 0xFF559D84}}, {"qwen", {"qwen", 0xFF8583DF}},
    {"千问", {"qwen", 0xFF8583DF}}, {"seed", {"seed", 0xFF728BE8}},
    {"豆包", {"seed", 0xFF728BE8}}, {"火山方舟", {"seed", 0xFF728BE8}},
    {"hunyuan", {"hunyuan", 0xFF778ED2}}, {"混元", {"hunyuan", 0xFF778ED2}},
    {"gemini", {"gemini", 0xFF9471CF}}, {"claude", {"claude", 0xFFC67F55}},
    {"anthropic", {"claude", 0xFFC67F55}}, {"glm", {"glm", 0xFF8A95A8}},
    {"grok", {"grok", 0xFFBA806D}}, {"kimi", {"kimi", 0xFF9485C6}},
    {"minimax", {"minimax", 0xFFBF78A1}}, {"flux", {"flux", 0xFF62A6BB}},
    {"black-forest-labs", {"flux", 0xFF62A6BB}}, {"hy-image", {"hunyuan", 0xFF778ED2}},
    {"mimo", {"mimo", 0xFFF58427}}, {"xiaomi", {"mimo", 0xFFF58427}}, {"小米", {"mimo", 0xFFF58427}},
    {"ernie", {"baidu", 0xFF557FCF}}, {"baidu", {"baidu", 0xFF557FCF}}, {"百度", {"baidu", 0xFF557FCF}}
  };
  for (const auto& [marker, brand] : aliases)
    if (identity.contains(QString::fromUtf8(marker), Qt::CaseInsensitive)) return brand;
  return {nullptr, 0};
}

inline QString result_layer_name(const QString& model, const QString& prompt, const QString& operation) {
  const auto brand = model_brand(model);
  const QString id = QString::fromLatin1(brand.id ? brand.id : "");
  static const QHash<QString, QString> names{{"openai","GPT"},{"seed","豆包"},{"qwen","千问"},
      {"hunyuan","混元"},{"gemini","Gemini"},{"flux","FLUX"},{"minimax","MiniMax"},{"grok","Grok"}};
  auto words = prompt.simplified();
  if (words.isEmpty()) words = operation;
  return names.value(id, model.isEmpty() ? QStringLiteral("GPT") : model) + "-" + words;
}

inline QColor model_brand_accent(const QString& provider, const QString& model) {
  if (const auto brand = model_brand(model); brand.id) return QColor::fromRgb(brand.accent);
  if (const auto brand = model_brand(provider); brand.id) return QColor::fromRgb(brand.accent);
  const auto hue = int(qHash(provider.toCaseFolded().trimmed(), 0) % 360);
  return QColor::fromHsl(hue, 135, 151);
}

inline QDir model_artwork_directory() {
  const QDir app(QCoreApplication::applicationDirPath());
  for (const auto& prefix : {"../Resources/", "", "../../../", "../share/patchy/"}) {
    QDir directory(app.filePath(QString::fromLatin1(prefix) + QStringLiteral("Model Portraits")));
    if (directory.exists()) return directory;
  }
  return QDir(app.filePath(QStringLiteral("Model Portraits")));
}

inline QPixmap load_model_artwork(const QString& name) {
  const auto dir = model_artwork_directory();
  if (name.endsWith(QStringLiteral(".png"))) {
    const auto compressed = dir.filePath(name.chopped(4) + QStringLiteral(".webp"));
    if (QFileInfo::exists(compressed)) return QPixmap(compressed);
  }
  return QPixmap(dir.filePath(name));
}

inline QString model_avatar_filename(const QString& identity) {
  const auto brand = model_brand(identity);
  return brand.id ? QString::fromLatin1(brand.id) + QStringLiteral(".webp") : QString();
}

inline QString model_icon_filename(const QString& identity) {
  const auto brand = model_brand(identity);
  return brand.id ? QStringLiteral("icon-") + QString::fromLatin1(brand.id) + QStringLiteral(".png") : QString();
}

inline QString model_app_icon_filename(const QString& identity) {
  const auto brand = model_brand(identity);
  return brand.id ? QStringLiteral("appicon-") + QString::fromLatin1(brand.id) + QStringLiteral(".png") : QString();
}

inline QPixmap tinted_icon(const QPixmap& mask, const QColor& color) {
  QPixmap result(mask.size());
  result.fill(Qt::transparent);
  QPainter painter(&result);
  painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
  painter.drawPixmap(result.rect(), mask);
  painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
  painter.fillRect(result.rect(), color);
  return result;
}

inline QIcon model_portrait(const QString& identity) {
  const auto brand = model_brand(identity);
  QPixmap source;
  QPixmap icon;
  if (identity.startsWith("portrait-png:") && identity.size() < 300000) {
    source.loadFromData(QByteArray::fromBase64(identity.mid(13).toLatin1()),"PNG");
  } else if (identity=="avatar-seed" || identity=="seed-C" || identity=="original-seed-C-revised") {
    source = load_model_artwork("appicon-seed.png");
  } else if (identity.startsWith("appicon-") && brand.id) {
    source = load_model_artwork(model_app_icon_filename(identity));
    if (source.isNull()) icon = load_model_artwork(model_icon_filename(identity));
  } else if (brand.id) {
    if (QLatin1String(brand.id) == QLatin1String("relay")) {
      source = load_model_artwork(model_app_icon_filename(identity));
      if (source.isNull()) icon = load_model_artwork(model_icon_filename(identity));
    } else {
      const auto filename = model_avatar_filename(identity);
      source = load_model_artwork(filename);
      if (source.isNull()) source = load_model_artwork(QStringLiteral("avatar-") + filename);
    }
  }
  QPixmap result(96, 96);
  result.fill(Qt::transparent);
  QPainter painter(&result);
  painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
  QPainterPath clip;
  clip.addEllipse(QRectF(1,1,94,94));
  painter.setClipPath(clip);
  if (!source.isNull()) {
    painter.drawPixmap(result.rect(), source);
  } else if (!icon.isNull()) {
    painter.fillRect(result.rect(), theme().tab_selected_bg);
    painter.drawPixmap(QRect(25,25,46,46), tinted_icon(icon, QColor::fromRgb(brand.accent)));
  } else if (brand.id) {
    // An original illustrated mascot for models without a local portrait.
    const auto accent = QColor::fromRgb(brand.accent);
    painter.fillRect(result.rect(), accent.darker(220));
    painter.setPen(QPen(accent.lighter(170), 4, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(QPointF(48,30), QPointF(55,19));
    painter.setPen(Qt::NoPen);
    painter.setBrush(accent.lighter(172));
    painter.drawEllipse(QPointF(56,17), 5, 5);
    painter.setBrush(accent);
    painter.drawRoundedRect(QRectF(16,33,64,47), 19, 19);
    painter.setBrush(accent.lighter(182));
    painter.drawRoundedRect(QRectF(22,38,52,30), 14, 14);
    painter.setBrush(accent.darker(240));
    painter.drawEllipse(QPointF(37,52), 3.5, 5);
    painter.drawEllipse(QPointF(59,52), 3.5, 5);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(accent.darker(240), 2.5, Qt::SolidLine, Qt::RoundCap));
    painter.drawArc(QRectF(43,53,10,9), 210 * 16, 120 * 16);
  } else {
    painter.fillRect(result.rect(),theme().tab_selected_bg);
    painter.setPen(theme().text_primary);
    auto font = painter.font();
    font.setPixelSize(37);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(result.rect(),Qt::AlignCenter,identity.trimmed().left(1).toUpper());
  }
  painter.end();
  return QIcon(result);
}

} // namespace patchy::ui
