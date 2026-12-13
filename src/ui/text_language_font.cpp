#include "ui/text_language_font.hpp"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QHash>
#include <QSet>
#ifdef Q_OS_MACOS
#include <CoreFoundation/CoreFoundation.h>
#include <CoreText/CoreText.h>
#include "ui/font_face_name_index.hpp"
#include <QtEndian>
#endif
#include <QMutex>
#include <QMutexLocker>
#include <QRawFont>

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <mutex>
#include <utility>
#include <vector>

namespace patchy::ui {

namespace {

const QString kLanguageFamilyPrefix = QStringLiteral("PatchyLang ");

quint16 read_u16(const QByteArray& bytes, qsizetype at) {
  return static_cast<quint16>((static_cast<quint8>(bytes[at]) << 8) | static_cast<quint8>(bytes[at + 1]));
}

void write_u16(QByteArray& bytes, qsizetype at, quint16 value) {
  bytes[at] = static_cast<char>(value >> 8);
  bytes[at + 1] = static_cast<char>(value & 0xFFU);
}

void write_u32(QByteArray& bytes, qsizetype at, quint32 value) {
  for (int i = 0; i < 4; ++i) {
    bytes[at + i] = static_cast<char>((value >> (24 - 8 * i)) & 0xFFU);
  }
}

void append_u16(QByteArray& bytes, quint16 value) {
  bytes.append(static_cast<char>(value >> 8));
  bytes.append(static_cast<char>(value & 0xFFU));
}

void append_u32(QByteArray& bytes, quint32 value) {
  for (int i = 0; i < 4; ++i) {
    bytes.append(static_cast<char>((value >> (24 - 8 * i)) & 0xFFU));
  }
}

// The sfnt table checksum: the big-endian uint32 sum of the bytes, zero-padded to four.
quint32 sfnt_checksum(const QByteArray& bytes, qsizetype offset, qsizetype length) {
  quint32 sum = 0;
  for (qsizetype at = 0; at < length; at += 4) {
    quint32 word = 0;
    for (qsizetype i = 0; i < 4; ++i) {
      word <<= 8;
      if (at + i < length) {
        word |= static_cast<quint8>(bytes[offset + at + i]);
      }
    }
    sum += word;
  }
  return sum;
}

// Every table a face can carry that a renderer or shaper reads (OpenType, AAT and Graphite).
// QRawFont answers one tag at a time and cannot list them, so the copy asks for each. DSIG is left
// out: the copy's signature would be wrong.
constexpr std::array<const char*, 61> kFaceTables{
    "BASE", "CBDT", "CBLC", "CFF ", "CFF2", "cmap", "COLR", "CPAL", "cvar", "cvt ", "EBDT", "EBLC", "EBSC",
    "fpgm", "gasp", "GDEF", "glyf", "GPOS", "GSUB", "hdmx", "head", "hhea", "hmtx", "HVAR", "JSTF", "kern",
    "loca", "LTSH", "MATH", "maxp", "MERG", "meta", "MVAR", "name", "OS/2", "PCLT", "post", "prep", "sbix",
    "STAT", "SVG ", "VDMX", "vhea", "vmtx", "VORG", "VVAR", "morx", "mort", "kerx", "feat", "trak", "ankr",
    "just", "opbd", "prop", "bsln", "Silf", "Glat", "Gloc", "Feat", "Sill"};

// A `name` table naming the copy's family and style, on the Macintosh (Roman) and Windows
// (Unicode BMP, English US) platforms, so every font database registers it under `family`.
QByteArray language_copy_name_table(const QString& family, const QString& style) {
  const auto postscript = [](QString text) {
    text.remove(QLatin1Char(' '));
    return text;
  };
  const std::array<std::pair<quint16, QString>, 4> names{{
      {1, family},
      {2, style},
      {4, family + QLatin1Char(' ') + style},
      {6, postscript(family) + QLatin1Char('-') + postscript(style)},
  }};
  struct Record {
    quint16 platform;
    quint16 encoding;
    quint16 language;
    quint16 name_id;
    QByteArray text;
  };
  std::vector<Record> records;
  for (const auto& [id, text] : names) {
    records.push_back(Record{1, 0, 0, id, text.toLatin1()});
  }
  for (const auto& [id, text] : names) {
    QByteArray utf16;
    for (const auto character : text) {
      append_u16(utf16, character.unicode());
    }
    records.push_back(Record{3, 1, 0x0409, id, utf16});
  }
  QByteArray table;
  append_u16(table, 0);
  append_u16(table, static_cast<quint16>(records.size()));
  append_u16(table, static_cast<quint16>(6 + 12 * records.size()));
  QByteArray strings;
  for (const auto& record : records) {
    append_u16(table, record.platform);
    append_u16(table, record.encoding);
    append_u16(table, record.language);
    append_u16(table, record.name_id);
    append_u16(table, static_cast<quint16>(record.text.size()));
    append_u16(table, static_cast<quint16>(strings.size()));
    strings += record.text;
  }
  return table + strings;
}

// An sfnt holding `tables` (tag -> bytes), sorted by tag as the format asks, with every table
// checksum and the head checksum adjustment computed.
QByteArray sfnt_from_tables(const std::map<QByteArray, QByteArray>& tables) {
  const bool cff = tables.contains(QByteArrayLiteral("CFF ")) || tables.contains(QByteArrayLiteral("CFF2"));
  const auto count = static_cast<quint16>(tables.size());
  quint16 entry_selector = 0;
  while ((2U << entry_selector) <= count) {
    ++entry_selector;
  }
  const auto search_range = static_cast<quint16>(16U << entry_selector);
  QByteArray font;
  append_u32(font, cff ? 0x4F54544FU : 0x00010000U);
  append_u16(font, count);
  append_u16(font, search_range);
  append_u16(font, entry_selector);
  append_u16(font, static_cast<quint16>(count * 16U - search_range));
  const qsizetype directory = font.size();
  font.append(QByteArray(16 * count, '\0'));
  qsizetype head_offset = -1;
  qsizetype entry = directory;
  for (const auto& [tag, data] : tables) {
    const qsizetype offset = font.size();
    font += data;
    while (font.size() % 4 != 0) {
      font.append('\0');
    }
    if (tag == QByteArrayLiteral("head")) {
      head_offset = offset;
      write_u32(font, offset + 8, 0);
    }
    std::memcpy(font.data() + entry, tag.constData(), 4);
    write_u32(font, entry + 4, sfnt_checksum(font, offset, data.size()));
    write_u32(font, entry + 8, static_cast<quint32>(offset));
    write_u32(font, entry + 12, static_cast<quint32>(data.size()));
    entry += 16;
  }
  if (head_offset >= 0) {
    write_u32(font, head_offset + 8, 0xB1B0AFBAU - sfnt_checksum(font, 0, font.size()));
  }
  return font;
}

QString ascii_style_name(const QString& style) {
  QString out;
  for (const auto character : style) {
    if (character.unicode() >= 0x20U && character.unicode() < 0x7FU) {
      out += character;
    }
  }
  out = out.simplified();
  return out.isEmpty() ? QStringLiteral("Regular") : out;
}

struct LanguageCopyCache {
  QMutex mutex;
  QHash<QString, QString> families;  // face + tags -> the copy's family, or empty for "none"
  int next_id{1};
};

LanguageCopyCache& language_copy_cache() {
  static LanguageCopyCache cache;
  return cache;
}

// The family of `raw`'s language copy for `tags`, registered on first use; empty when the face
// lists none of them, is a variable font, or will not register.
QString language_copy_family(const QRawFont& raw, const QList<QByteArray>& tags) {
  if (!raw.isValid()) {
    return {};
  }
  const auto head = raw.fontTable("head");
  if (head.size() < 54) {
    return {};
  }
  const auto key = raw.familyName() + QLatin1Char('|') + raw.styleName() + QLatin1Char('|') +
                   QString::number(raw.weight()) + QLatin1Char('|') + QString::number(static_cast<int>(raw.style())) +
                   QLatin1Char('|') + QString::fromLatin1(tags.join(',')) + QLatin1Char('|') +
                   QString::fromLatin1(head.toHex());
  auto& cache = language_copy_cache();
  int id = 0;
  {
    const QMutexLocker lock(&cache.mutex);
    if (const auto found = cache.families.constFind(key); found != cache.families.constEnd()) {
      return *found;
    }
    id = cache.next_id++;
  }
  // Built and registered unlocked: registering emits fontDatabaseChanged, whose handlers may
  // render text and come back here.
  QString family;
  if (raw.fontTable("fvar").isEmpty()) {
    std::map<QByteArray, QByteArray> tables;
    for (const auto* tag : kFaceTables) {
      if (auto data = raw.fontTable(tag); !data.isEmpty()) {
        tables.emplace(QByteArray(tag, 4), std::move(data));
      }
    }
    bool changed = false;
    for (const char* layout : {"GSUB", "GPOS"}) {
      const auto found = tables.find(QByteArray(layout, 4));
      if (found == tables.end()) {
        continue;
      }
      if (auto rewritten = layout_table_for_language(found->second, tags); rewritten.has_value()) {
        found->second = std::move(*rewritten);
        changed = true;
      }
    }
    if (changed && tables.contains(QByteArrayLiteral("cmap")) && tables.contains(QByteArrayLiteral("maxp"))) {
      const auto wanted = kLanguageFamilyPrefix + QString::fromLatin1(tags.front().trimmed()) + QLatin1Char(' ') +
                          QString::number(id);
      tables[QByteArrayLiteral("name")] = language_copy_name_table(wanted, ascii_style_name(raw.styleName()));
      const int registered = QFontDatabase::addApplicationFontFromData(sfnt_from_tables(tables));
      if (registered >= 0) {
        family = QFontDatabase::applicationFontFamilies(registered).value(0);
      }
    }
  }
  const QMutexLocker lock(&cache.mutex);
  // Another thread may have built the same copy meanwhile; both register, the first answer stays.
  return *cache.families.insert(key, cache.families.value(key, family));
}

}  // namespace

// Older GBK TrueType faces can contain only a Windows PRC format-2 cmap.
// Map its original glyph IDs into Unicode, preserving outlines and advances.
#ifdef Q_OS_MACOS
QByteArray unicode_gbk_cmap(const QByteArray& table) {
  if (table.size() < 12 || read_u16(table, 2) != 1 || read_u16(table, 4) != 3 ||
      read_u16(table, 6) != 3) return {};
  const quint32 offset = (quint32(read_u16(table, 8)) << 16) | read_u16(table, 10);
  if (offset > table.size() - 6) return {};
  const auto size = read_u16(table, offset + 2);
  if (read_u16(table, offset) != 2 || size < 526 || size > table.size() - offset) return {};
  const auto sub = table.mid(offset, size);
  std::map<quint32, quint16> glyphs;
  for (int lead = 0; lead < 256; ++lead) {
    const int key = read_u16(sub, 6 + 2 * lead);
    const int header = 518 + key;
    if ((key % 8) || header + 8 > size) return {};
    const int first = read_u16(sub, header);
    const int count = read_u16(sub, header + 2);
    const int delta = read_u16(sub, header + 4);
    const int base = header + 6 + read_u16(sub, header + 6);
    if (first + count > 256 || base + 2 * count > size) return {};
    for (int low = first; low < first + count; ++low) {
      if (key == 0 && low != lead) continue;
      const int rawGlyph = read_u16(sub, base + 2 * (low - first));
      const quint16 glyph = static_cast<quint16>(rawGlyph + delta);
      if (!rawGlyph || !glyph) continue;
      quint32 code = low;
      if (key || low >= 128) {
        const UInt8 bytes[]{static_cast<UInt8>(lead), static_cast<UInt8>(low)};
        auto str = CFStringCreateWithBytes(nullptr, bytes, key ? 2 : 1, kCFStringEncodingGBK_95, false);
        if (!str) continue;
        const auto length = CFStringGetLength(str);
        if (length == 1) code = CFStringGetCharacterAtIndex(str, 0);
        CFRelease(str);
        if (length != 1) continue;
      }
      glyphs.emplace(code, glyph);
    }
  }
  if (glyphs.empty()) return {};
  QByteArray groups;
  for (auto it = glyphs.begin(); it != glyphs.end();) {
    auto start = it++;
    auto last = start;
    while (it != glyphs.end() && it->first == last->first + 1 && it->second == last->second + 1) last = it++;
    append_u32(groups, start->first);
    append_u32(groups, last->first);
    append_u32(groups, start->second);
  }
  QByteArray cmap;
  append_u16(cmap, 0); append_u16(cmap, 1);
  append_u16(cmap, 3); append_u16(cmap, 10); append_u32(cmap, 12);
  append_u16(cmap, 12); append_u16(cmap, 0); append_u32(cmap, 16 + groups.size());
  append_u32(cmap, 0); append_u32(cmap, groups.size() / 12);
  return cmap + groups;
}
#endif

#ifdef Q_OS_MACOS
// CoreText knows each PostScript face even when Qt folds two weights into one slot.
static QString misans_face_path(const QString& style) {
  const QString ps = "MiSans-" + style;
  auto name = ps.toCFString();
  auto font = CTFontCreateWithName(name, 16, nullptr);
  CFRelease(name);
  if (!font) return {};
  auto matched = CTFontCopyPostScriptName(font);
  auto url = static_cast<CFURLRef>(CTFontCopyAttribute(font, kCTFontURLAttribute));
  CFRelease(font);
  QString path;
  if (matched && url && QString::fromCFString(matched) == ps) {
    if (auto value = CFURLCopyFileSystemPath(url, kCFURLPOSIXPathStyle)) {
      path = QString::fromCFString(value);
      CFRelease(value);
    }
  }
  if (matched) CFRelease(matched);
  if (url) CFRelease(url);
  return path;
}

// Qt can collapse two faces with the same weight into one slot (YaHei
// Semilight and Regular). Read the individual face, even inside a collection.
static QByteArray native_face_table(CTFontRef font, const char* tag) {
  auto data = CTFontCopyTable(font, qFromBigEndian<quint32>(tag), kCTFontTableOptionNoOptions);
  if (!data) return {};
  auto bytes = QByteArray::fromCFData(data);
  CFRelease(data);
  return bytes;
}

static QString find_missing_regular(const QString& family) {
  const auto styles = QFontDatabase::styles(family);
  if (styles.isEmpty() || styles.contains("Regular", Qt::CaseInsensitive) ||
      family.startsWith(kLanguageFamilyPrefix) || family.compare("MiSans", Qt::CaseInsensitive) == 0)
    return {};
  const auto base = family.simplified().remove(' ');
  for (const auto& ps : {base, base + "-Regular", base + "Regular"}) {
    auto name = ps.toCFString();
    auto face = CTFontCreateWithName(name, 16, nullptr);
    CFRelease(name);
    if (!face) continue;
    const auto names = parse_opentype_face_names(native_face_table(face, "name"));
    const bool match = names && names->postscript_name.compare(ps, Qt::CaseInsensitive) == 0 &&
        (names->typographic_family.isEmpty() ? names->family : names->typographic_family)
            .compare(family, Qt::CaseInsensitive) == 0 &&
        (names->typographic_subfamily.isEmpty() ? names->subfamily : names->typographic_subfamily)
            .compare("Regular", Qt::CaseInsensitive) == 0 &&
        native_face_table(face, "fvar").isEmpty() && !native_face_table(face, "loca").isEmpty();
    CFRelease(face);
    if (match) return names->postscript_name;
  }
  return {};
}

QString missing_regular_postscript(const QString& family) {
  static QMutex mutex;
  static QHash<QString, QString> cache;
  QMutexLocker guard(&mutex);
  if (!cache.contains(family)) cache.insert(family, find_missing_regular(family));
  return cache.value(family);
}

QString regular_render_family(const QString& family) {
  const auto ps = missing_regular_postscript(family);
  if (ps.isEmpty()) return {};
  static QMutex mutex;
  static QHash<QString, QString> aliases;
  QMutexLocker guard(&mutex);
  if (aliases.contains(ps)) return aliases.value(ps);
  auto name = ps.toCFString();
  auto face = CTFontCreateWithName(name, 16, nullptr);
  CFRelease(name);
  if (!face) return {};
  std::map<QByteArray, QByteArray> tables;
  for (const auto* tag : kFaceTables) {
    auto data = native_face_table(face, tag);
    if (!data.isEmpty()) tables.emplace(QByteArray(tag, 4), std::move(data));
  }
  CFRelease(face);
  if (tables["head"].size() < 54 || !tables.contains("glyf")) return {};
  const auto alias = kLanguageFamilyPrefix + "Regular " + ps;
  tables["name"] = language_copy_name_table(alias, "Regular");
  if (QFontDatabase::addApplicationFontFromData(sfnt_from_tables(tables)) < 0) return {};
  aliases.insert(ps, alias);
  return alias;
}

QStringList installed_misans_styles() {
  QStringList styles;
  for (const auto* style : {"Thin", "ExtraLight", "Light", "Normal", "Regular",
                            "Medium", "Demibold", "Semibold", "Bold", "Heavy"})
    if (!misans_face_path(style).isEmpty()) styles.append(style);
  return styles;
}

QString misans_render_family(const QString& style) {
  static QMutex mutex;
  static QHash<QString, QString> cache;
  QMutexLocker guard(&mutex);
  if (cache.contains(style)) return cache.value(style);
  QFont probe("MiSans");
  probe.setStyleName(style);
  QString family;
  if (QRawFont::fromFont(probe).styleName().compare(style, Qt::CaseInsensitive) != 0) {
    QRawFont raw(misans_face_path(style), 16, QFont::PreferDefaultHinting);
    if (raw.isValid() && raw.familyName().compare("MiSans", Qt::CaseInsensitive) == 0 &&
        raw.styleName().compare(style, Qt::CaseInsensitive) == 0) {
      std::map<QByteArray,QByteArray> tables;
      for (const auto* tag : kFaceTables) {
        auto data = raw.fontTable(tag);
        if (!data.isEmpty()) tables.emplace(QByteArray(tag,4), std::move(data));
      }
      const QString alias = kLanguageFamilyPrefix + "MiSans " + style;
      tables["name"] = language_copy_name_table(alias, style);
      if (QFontDatabase::addApplicationFontFromData(sfnt_from_tables(tables)) >= 0)
        family = alias;
    }
  }
  cache.insert(style, family);
  return family;
}
#endif

void ensure_legacy_gbk_font(const QString& family) {
#ifdef Q_OS_MACOS
  if (family.isEmpty() || !qGuiApp || !QFontDatabase::hasFamily(family)) return;
  static QMutex mutex;
  static QSet<QString> checked;
  {
    const QMutexLocker guard(&mutex);
    if (checked.contains(family)) return;
    checked.insert(family);
  }
  const auto raw = QRawFont::fromFont(QFont(family));
  if (!raw.isValid() || raw.familyName().compare(family, Qt::CaseInsensitive) != 0) return;
  const auto cmap = unicode_gbk_cmap(raw.fontTable("cmap"));
  if (cmap.isEmpty()) return;
  std::map<QByteArray, QByteArray> tables;
  for (const auto* tag : kFaceTables) {
    const auto data = raw.fontTable(tag);
    if (!data.isEmpty()) tables.emplace(QByteArray(tag,4),data);
  }
  if (tables["head"].size() < 54 || !tables.contains("glyf")) return;
  auto& names = tables["name"];
  if (names.size() < 6) return;
  const int count = read_u16(names,2), strings = read_u16(names,4);
  if (6 + count * 12 > strings || strings > names.size()) return;
  // CoreText rejects registration under an existing PostScript name. The public
  // family stays intact; the PSD writer removes the process-only prefix.
  for (int i=0; i<count; ++i) {
    const int record = 6+12*i;
    if (read_u16(names,record+6) != 6) continue;
    const int length = read_u16(names,record+8), at = strings + read_u16(names,record+10);
    if (at+length > names.size()) return;
    QByteArray value;
    for (char ch : QByteArrayLiteral("PatchyGB-")) {
      if (read_u16(names,record) != 1) value.append(char(0));
      value.append(ch);
    }
    value += names.mid(at,length);
    if (names.size()-strings+value.size() > 65535) return;
    write_u16(names,record+8,value.size());
    write_u16(names,record+10,names.size()-strings);
    names += value;
  }
  tables["cmap"] = cmap;
  QFontDatabase::addApplicationFontFromData(sfnt_from_tables(tables));
#else
  Q_UNUSED(family);
#endif
}

QList<QByteArray> opentype_language_tags_for_photoshop_language(int language) {
  // Txt2 /38 numbers (docs/txt2.md, "Languages") to the tags HarfBuzz tries for the language.
  switch (language) {
    case 1: return {QByteArrayLiteral("FIN ")};
    case 2:
    case 3: return {QByteArrayLiteral("FRA ")};
    case 5:
    case 42:
    case 44: return {QByteArrayLiteral("DEU ")};
    case 7: return {QByteArrayLiteral("ITA ")};
    case 8: return {QByteArrayLiteral("NOR ")};
    case 9: return {QByteArrayLiteral("NYN "), QByteArrayLiteral("NOR ")};
    case 10:
    case 11: return {QByteArrayLiteral("PTG ")};
    case 12: return {QByteArrayLiteral("ESP ")};
    case 13: return {QByteArrayLiteral("SVE ")};
    case 16: return {QByteArrayLiteral("DAN ")};
    case 17: return {QByteArrayLiteral("CAT ")};
    case 18: return {QByteArrayLiteral("RUS ")};
    case 20: return {QByteArrayLiteral("BGR ")};
    case 21: return {QByteArrayLiteral("SRB ")};
    case 22: return {QByteArrayLiteral("CSY ")};
    case 23: return {QByteArrayLiteral("PLK ")};
    case 24: return {QByteArrayLiteral("ROM "), QByteArrayLiteral("MOL ")};
    case 25: return {QByteArrayLiteral("ELL ")};
    case 26: return {QByteArrayLiteral("TRK ")};
    case 27: return {QByteArrayLiteral("ISL ")};
    case 28: return {QByteArrayLiteral("HUN ")};
    case 30: return {QByteArrayLiteral("JAN ")};
    case 31: return {QByteArrayLiteral("HRV ")};
    case 32: return {QByteArrayLiteral("IWR ")};
    case 33: return {QByteArrayLiteral("SLV ")};
    case 36: return {QByteArrayLiteral("LTH ")};
    case 37: return {QByteArrayLiteral("LVI ")};
    case 38: return {QByteArrayLiteral("SKY ")};
    case 39: return {QByteArrayLiteral("ARA ")};
    case 40: return {QByteArrayLiteral("ETI ")};
    case 41: return {QByteArrayLiteral("FAR ")};
    case 43: return {QByteArrayLiteral("NLD ")};
    case 46: return {QByteArrayLiteral("THA ")};
    case 47: return {QByteArrayLiteral("VIT ")};
    case 49: return {QByteArrayLiteral("HIN ")};
    case 51: return {QByteArrayLiteral("BEN ")};
    case 62: return {QByteArrayLiteral("IND ")};
    case 63: return {QByteArrayLiteral("KOR ")};
    default: return {};  // English (0, 14, 45), unset, Chinese (29), unknown
  }
}

std::optional<QByteArray> layout_table_for_language(const QByteArray& table, const QList<QByteArray>& tags) {
  if (table.size() < 10 || tags.isEmpty()) {
    return std::nullopt;
  }
  const qsizetype script_list = read_u16(table, 4);
  if (script_list == 0 || script_list + 2 > table.size()) {
    return std::nullopt;
  }
  const int script_count = read_u16(table, script_list);
  if (script_list + 2 + 6 * script_count > table.size()) {
    return std::nullopt;
  }
  QByteArray result = table;
  bool matched = false;
  std::vector<qsizetype> done;
  for (int index = 0; index < script_count; ++index) {
    const qsizetype script = script_list + read_u16(table, script_list + 2 + 6 * index + 4);
    if (std::find(done.begin(), done.end(), script) != done.end()) {
      continue;  // two script records may share one Script table
    }
    done.push_back(script);
    if (script + 4 > table.size()) {
      return std::nullopt;
    }
    const int lang_count = read_u16(table, script + 2);
    if (script + 4 + 6 * lang_count > table.size()) {
      return std::nullopt;
    }
    std::optional<quint16> chosen;
    for (const auto& tag : tags) {
      for (int lang = 0; lang < lang_count && !chosen.has_value(); ++lang) {
        const qsizetype record = script + 4 + 6 * lang;
        if (tag.size() == 4 && std::memcmp(table.constData() + record, tag.constData(), 4) == 0) {
          chosen = read_u16(table, record + 4);
        }
      }
      if (chosen.has_value()) {
        break;
      }
    }
    if (chosen.has_value() && *chosen != 0) {
      write_u16(result, script, *chosen);  // the LangSys offset is relative to the Script table too
      matched = true;
    }
    write_u16(result, script + 2, 0);
  }
  if (!matched) {
    return std::nullopt;
  }
  return result;
}

bool text_language_keeps_contextual_alternates(int language) {
  return language == 39 || language == 41;
}

bool is_text_language_font_family(const QString& family) {
  return family.startsWith(kLanguageFamilyPrefix);
}

QStringList text_language_font_families(const QFont& font, int language) {
  const auto tags = opentype_language_tags_for_photoshop_language(language);
  if (tags.isEmpty()) {
    return {};
  }
  // Every layout of a tagged run asks (the caret layout on each keystroke), so the answer is kept
  // per request until the font database changes.
  static QMutex answers_mutex;
  static QHash<QString, QStringList> answers;
  static std::once_flag invalidation_connected;
  if (qGuiApp != nullptr) {
    std::call_once(invalidation_connected, [] {
      QObject::connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, qGuiApp, [] {
        const QMutexLocker lock(&answers_mutex);
        answers.clear();
      });
    });
  }
  const auto key = font.families().join(QLatin1Char(',')) +QLatin1Char('|') + font.family() + QLatin1Char('|') +
                   font.styleName() + QLatin1Char('|') + QString::number(font.weight()) + QLatin1Char('|') +
                   QString::number(static_cast<int>(font.style())) + QLatin1Char('|') +
                   QString::number(static_cast<int>(font.stretch())) + QLatin1Char('|') + QString::number(language);
  {
    const QMutexLocker lock(&answers_mutex);
    if (const auto found = answers.constFind(key); found != answers.constEnd()) {
      return *found;
    }
  }
  auto families = font.families();
  if (families.isEmpty()) {
    families = QStringList{font.family()};
  }
  bool replaced = false;
  for (auto& family : families) {
    if (family.isEmpty() || is_text_language_font_family(family) || !QFontDatabase::hasFamily(family)) {
      continue;
    }
    auto single = font;
    single.setFamilies(QStringList{family});
    const auto copy = language_copy_family(QRawFont::fromFont(single), tags);
    if (!copy.isEmpty()) {
      family = copy;
      replaced = true;
    }
  }
  if (!replaced) {
    families.clear();
  }
  const QMutexLocker lock(&answers_mutex);
  answers.insert(key, families);
  return families;
}

}  // namespace patchy::ui
