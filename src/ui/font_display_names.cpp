#include <QFile>
#include "ui/font_display_names.hpp"
#include <QMap>

#include "ui/app_settings.hpp"
#include "ui/font_face_name_index.hpp"

#include <QChar>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPointer>
#include <QRawFont>
#include <QSet>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace patchy::ui {

namespace {

constexpr quint16 kPlatformUnicode = 0;
constexpr quint16 kPlatformMacintosh = 1;
constexpr quint16 kPlatformWindows = 3;
constexpr quint16 kWindowsEnglishUs = 0x0409;
constexpr quint16 kWindowsPrimaryLanguageMask = 0x03ff;
constexpr quint16 kWindowsPrimaryEnglish = 0x09;

constexpr quint16 kNameFamily = 1;
constexpr quint16 kNamePostScript = 6;
constexpr quint16 kNameTypographicFamily = 16;

constexpr int kNoRank = 99;

[[nodiscard]] bool is_ascii(const QString& text) {
  return std::all_of(text.cbegin(), text.cend(), [](QChar ch) { return ch.unicode() < 0x80U; });
}

// The ASCII text of a Windows record in a legacy code page (Shift JIS, PRC, Big5, Wansung, Johab;
// GitHub issue 691 follow-up), empty when it holds anything else. ASCII reads the same in all of
// them, and fonts store it two ways: one character per 16-bit unit (0x00XX, what
// decode_name_string's UTF-16 reading already gives) or two bytes packed into each unit.
[[nodiscard]] QString legacy_windows_ascii(const QString& utf16_text) {
  if (is_ascii(utf16_text)) {
    return utf16_text;
  }
  QString packed;
  packed.reserve(utf16_text.size() * 2);
  for (const auto ch : utf16_text) {
    for (const auto byte : {static_cast<char16_t>(ch.unicode() >> 8), static_cast<char16_t>(ch.unicode() & 0xffU)}) {
      if (byte == 0) {
        continue;  // padding of an odd-length string
      }
      if (byte < 0x20U || byte >= 0x7fU) {
        return {};
      }
      packed.append(QChar(byte));
    }
  }
  return packed;
}

struct NameCandidate {
  int rank{kNoRank};  // how well it serves as the English name; lower is better
  QString text;
};

// A record as an English name candidate. Every candidate must be Latin script whatever its
// language says: some fonts file their native name under en-US.
NameCandidate english_name_candidate(const OpenTypeNameRecord& record) {
  NameCandidate candidate;
  candidate.text = record.text;
  switch (record.platform) {
    case kPlatformWindows:
      // Symbol (0) and Unicode BMP (1) strings are UTF-16; the legacy code pages are read for
      // ASCII only.
      if (record.encoding > 1) {
        candidate.text = legacy_windows_ascii(record.text);
      }
      if (record.language == kWindowsEnglishUs) {
        candidate.rank = 0;
      } else {
        candidate.rank = (record.language & kWindowsPrimaryLanguageMask) == kWindowsPrimaryEnglish ? 1 : 4;
      }
      break;
    case kPlatformMacintosh:
      // decode_name_string reads Latin-1; only the ASCII range means the same in Mac Roman and
      // in the other Macintosh encodings (Chinese, Japanese, Korean and the rest).
      if (!is_ascii(record.text)) {
        return {};
      }
      candidate.rank = record.encoding == 0 && record.language == 0 ? 2 : 4;
      break;
    case kPlatformUnicode:
      candidate.rank = 3;
      break;
    default:
      return {};
  }
  candidate.text = candidate.text.simplified();
  if (candidate.text.isEmpty() || !font_name_is_latin(candidate.text)) {
    return {};
  }
  return candidate;
}

struct NameTableAnswer {
  bool lists_family{false};  // some family record (id 1 or 16, any language) is the listed name
  QString english;
};

NameTableAnswer english_name_answer(const QByteArray& name_table, const QString& listed_family) {
  NameTableAnswer answer;
  const auto listed_key = listed_family.simplified().toCaseFolded();
  using Best = NameCandidate;
  Best family;
  Best typographic;
  Best postscript;
  bool listed_is_family = false;
  bool listed_is_typographic = false;
  for (const auto& record : opentype_name_records(name_table)) {
    Best* slot = nullptr;
    switch (record.name_id) {
      case kNameFamily:
        slot = &family;
        listed_is_family = listed_is_family || record.text.simplified().toCaseFolded() == listed_key;
        break;
      case kNameTypographicFamily:
        slot = &typographic;
        listed_is_typographic =
            listed_is_typographic || record.text.simplified().toCaseFolded() == listed_key;
        break;
      case kNamePostScript:
        slot = &postscript;
        break;
      default:
        continue;
    }
    if (auto candidate = english_name_candidate(record); candidate.rank < slot->rank) {
      *slot = std::move(candidate);
    }
  }
  answer.lists_family = listed_is_family || listed_is_typographic;
  // The record kind the database listed the face under answers first.
  const bool gdi_first = listed_is_family && !listed_is_typographic;
  const std::array<const Best*, 3> order{gdi_first ? &family : &typographic, gdi_first ? &typographic : &family,
                                         &postscript};
  for (const auto* candidate : order) {
    if (candidate->rank < kNoRank && candidate->text.toCaseFolded() != listed_key) {
      answer.english = candidate->text;
      break;
    }
  }
  return answer;
}

QRawFont raw_font_for_family(const QString& family) {
  return QRawFont::fromFont(QFontDatabase::font(family, QFontDatabase::styles(family).value(0), 12));
}

// The default lookup: the family's own name table, through whichever font engine the platform
// uses. Families already named in Latin script are never opened.
QString english_name_from_font(const QString& family) {
  if (font_name_is_latin(family)) {
    return {};
  }
  const auto raw = raw_font_for_family(family);
  if (!raw.isValid()) {
    return {};
  }
  const auto answer = english_name_answer(raw.fontTable("name"), family);
  // A family without the default script is answered with a fallback font, whose table would
  // name the fallback: the face must be the family asked for, or carry its name.
  if (!answer.lists_family && raw.familyName().compare(family, Qt::CaseInsensitive) != 0) {
    return {};
  }
  return answer.english;
}

// The default same-face check: both families open a face with the same `name` and `head`
// tables (one file listed twice). Asked only when an English name is another listed family.
bool same_face_from_fonts(const QString& family, const QString& other) {
  const auto raw = raw_font_for_family(family);
  const auto other_raw = raw_font_for_family(other);
  if (!raw.isValid() || !other_raw.isValid()) {
    return false;
  }
  const auto name = raw.fontTable("name");
  const auto head = raw.fontTable("head");
  return !name.isEmpty() && !head.isEmpty() && name == other_raw.fontTable("name") &&
         head == other_raw.fontTable("head");
}

struct DisplayNameState {
  FontDisplayNames table;
  bool valid{false};
  bool connected{false};
  FontDisplayNames::Lookup lookup_override;
  FontDisplayNames::SameFace same_face_override;
  // Lookup answers by family and style list, kept across font database changes so a font added
  // later does not reopen every family. Not used with a test lookup.
  QHash<QString, QString> english_by_family;
};

DisplayNameState& display_name_state() {
  static DisplayNameState state;
  return state;
}

void invalidate_display_names(bool notify) {
  display_name_state().valid = false;
  if (notify) {
    emit FontDisplayNamesNotifier::instance().changed();
  }
}

}  // namespace

bool stored_show_font_names_in_english() {
  return app_settings().value(QLatin1String(kShowFontNamesInEnglishKey), false).toBool();
}

void set_stored_show_font_names_in_english(bool enabled) {
  if (stored_show_font_names_in_english() == enabled) {
    return;
  }
  {
    auto settings = app_settings();
    settings.setValue(QLatin1String(kShowFontNamesInEnglishKey), enabled);
  }
  invalidate_display_names(true);
}

bool font_name_is_latin(const QString& name) {
  const auto code_points = name.toUcs4();
  return std::all_of(code_points.cbegin(), code_points.cend(), [](char32_t code_point) {
    switch (QChar::script(code_point)) {
      case QChar::Script_Latin:
      case QChar::Script_Common:
      case QChar::Script_Inherited:
        return true;
      default:
        return false;
    }
  });
}

QString english_family_name_from_name_table(const QByteArray& name_table, const QString& listed_family) {
  return english_name_answer(name_table, listed_family).english;
}

FontDisplayNames FontDisplayNames::build(const QStringList& families, const Lookup& english_name,
                                         const SameFace& same_face) {
  FontDisplayNames names;
  if (!english_name) {
    return names;
  }
  QSet<QString> taken;
  taken.reserve(families.size());
  QHash<QString, QString> listed;  // case-folded listed name -> listed family
  listed.reserve(families.size());
  for (const auto& family : families) {
    taken.insert(family.toCaseFolded());
    listed.insert(family.toCaseFolded(), family);
  }
  for (const auto& family : families) {
    const auto shown = english_name(family).simplified();
    if (shown.isEmpty() || shown == family) {
      continue;
    }
    const auto key = shown.toCaseFolded();
    if (taken.contains(key)) {
      // Another family is listed or already shown under that name. A listed twin of the same
      // face takes this family in: one row, under the English name.
      const auto other = listed.value(key);
      if (!other.isEmpty() && other != family && !names.twin_.contains(other) && same_face &&
          same_face(family, other)) {
        names.shown_.insert(family, other);
        names.twin_.insert(family, other);
        names.folded_[other].append(family);
      }
      continue;
    }
    taken.insert(key);
    names.shown_.insert(family, shown);
    names.family_.insert(key, family);
  }
  return names;
}

QString FontDisplayNames::display_name(const QString& family) const {
  const auto found = shown_.constFind(family);
  return found == shown_.constEnd() ? family : *found;
}

QString FontDisplayNames::family_for_display_name(const QString& name) const {
  const auto found = family_.constFind(name.simplified().toCaseFolded());
  return found == family_.constEnd() ? name : *found;
}

QString font_search_spellings(const QString& name) {
  static const auto syllables=[] {QFile f(":/patchy/search/pinyin");f.open(QIODevice::ReadOnly);return f.readAll().split('\n');}();
  QString full,initials;
  for (const auto c:name) {
    int index=c.unicode()-0x3400;
    if(index>=0 && index<syllables.size() && !syllables[index].isEmpty()){
      auto syllable=QString::fromLatin1(syllables[index]);full+=syllable;initials+=syllable.front();
    } else full+=c;
  }
  if(name.contains("HarmonyOS",Qt::CaseInsensitive))full+=" hongmeng hm 鸿蒙";
  return full+" "+initials;
}

namespace {
QString font_brand_key(const QString& text) {
  auto key = text.normalized(QString::NormalizationForm_KC).toCaseFolded();
  key.removeIf([](QChar c) { return c.isSpace() || c=='-' || c=='_'; });
  return key;
}
}

const std::vector<FontSearchGroup>& builtin_font_search_groups() {
  using Kind = FontSearchGroupKind;
  static const auto groups = [] {
    std::vector<FontSearchGroup> rows;
    const auto add = [&rows](Kind kind, std::initializer_list<const char*> names,
                             std::initializer_list<const char*> fonts) {
      FontSearchGroup row{kind, {}, {}};
      for (auto* name : names) row.keywords.append(QString::fromUtf8(name));
      for (auto* font : fonts) row.families.append(QString::fromUtf8(font));
      rows.push_back(std::move(row));
    };
    add(Kind::Brand, {"小米", "后来者", "总有机会", "Xiaomi", "米", "猴", "MIUI", "澎湃", "雷军", "小米兰亭", "雷子",
                      "Are you OK", "小爱同学", "小爱", "红米", "Redmi"}, {"MiSans"});
    add(Kind::Brand, {"华为", "遥遥领先", "永远追不上", "Huawei", "鸿蒙", "HarmonyOS", "加油 China", "加油", "China", "加油华为"},
        {"HarmonyOS Sans"});
    add(Kind::Brand, {"vivo", "蓝厂", "iQOO", "田曦薇", "OriginOS"}, {"vivo Sans"});
    add(Kind::Brand, {"OPPO", "绿厂", "黑厂", "真我", "一加", "OnePlus", "realme", "ColorOS"}, {"OPPO Sans"});
    add(Kind::Apple, {"苹果", "apple", "果", "果子", "苹", "平方", "旧金山", "库克", "tim",
                      "iPhone", "iOS", "iPad", "mac", "苹方", "sf", "pf", "苹方SC", "PingFang SC",
                      "SF Pro Text", "SF Pro Display", "mod的苹方+text", "mod的苹方+display"},
        {"mod的苹方+text", "mod的苹方+display", "PingFang SC", "SF Pro Text", "SF Pro Display"});
    add(Kind::Money, {"金额", "钱", "money", "金", "钞票", "张小龙", "腾讯", "阿里", "支付", "宝"},
        {"WeChat Sans Std", "AlibabaSans102 V2 Num_Alipay"});
    add(Kind::App, {"支付宝", "Alipay"}, {"AlibabaSans102 V2 Num_Alipay", "AlipayNumber"});
    add(Kind::App, {"微信", "微信支付", "WeChat", "Weixin"}, {"WeChat Sans Std", "WeChat Sans SS", "WeChatNumber-151125"});
    add(Kind::App, {"美团", "Meituan"}, {"MT New Digital Display", "Meituan Digital Type", "MTfin2.0", "MTfin3.0", "Meituan Type"});
    add(Kind::App, {"京东", "JD", "Jingdong", "狗东", "刘强东", "某东"}, {"京东正黑 V2.3", "JDZhengHei V2.0", "JDZhengHT", "新京东金融数字体", "京东金融数字体"});
    add(Kind::App, {"抖音", "Douyin"}, {"Douyin Sans", "Douyin Number", "Douyin Number ABC", "Byte Number"});
    add(Kind::App, {"拼多多", "PDD", "Pinduoduo"}, {"PDD Sans Std06"});
    add(Kind::App, {"Keep"}, {"KeepSans", "KeepDisplay", "Keep 2.0"});
    add(Kind::App, {"云闪付", "UnionPay"}, {"Unionpay number"});
    add(Kind::App, {"去哪儿", "去哪儿旅行", "Qunar"}, {"QDesign Number", "CtripNumber bold", "20TH bold", "20TH regular"});
    add(Kind::App, {"携程", "携程旅行", "Ctrip", "Trip.com"}, {"Trip Number", "Trip Number TF", "20TH bold", "20TH regular"});
    add(Kind::App, {"同花顺", "THS"}, {"THS JinRongTi", "THS Money font"});
    add(Kind::App, {"Uber", "优步"}, {"Uber Move", "Uber Move Text", "Uber Move Mono"});
    add(Kind::App, {"飞猪", "Fliggy"}, {"Fliggy Sans 102", "Alibaba Sans 102", "Alibaba Sans 102 v1 TaoBao"});
    add(Kind::App, {"淘宝", "Taobao", "某宝"}, {"Alibaba Sans 102 v1 TaoBao", "ALIBABA Font", "AlipayNumber"});
    add(Kind::App, {"高德", "高德地图", "Amap"}, {"AmapNumber", "Alibaba Sans 102", "AlipayNumber"});
    add(Kind::App, {"同程", "同程旅行", "同城旅行", "Tongcheng"}, {"TongChengCurrency"});
    add(Kind::App, {"今日水印相机", "今日水印", "Xhey"}, {"Alimama ShuHeiTi", "BebasDaka", "DIN Alternate-Elvis", "HYQiHeiX2"});
    add(Kind::App, {"马克水印相机", "马克水印", "Marki"}, {"Source Han Sans CN VF", "Akshar Light", "Roboto Slab", "Alimama ShuHeiTi"});
    add(Kind::App, {"元道经纬相机", "元道相机", "元道"}, {"FZLanTingHeiS-DB-GB", "MiSans", "PangMenZhengDao-3", "Source Han Sans CN"});
    add(Kind::App, {"闲鱼", "Xianyu", "Idlefish"}, {"XIANYU beta", "TEMAI", "Alibaba PuHuiTi 2.0 95 ExtraBold"});
    return rows;
  }();
  return groups;
}

namespace {

QMap<QString, QStringList> font_search_index(FontSearchGroupKind kind) {
  QMap<QString, QStringList> index;
  for (const auto& group : builtin_font_search_groups()) {
    if (group.kind != kind) continue;
    for (const auto& keyword : group.keywords) {
      index.insert(kind == FontSearchGroupKind::Money ? keyword.toCaseFolded() : font_brand_key(keyword),
                   group.families);
    }
  }
  return index;
}

}  // namespace

QString font_brand_search_family(const QString& query) {
  static const auto aliases = font_search_index(FontSearchGroupKind::Brand);
  const auto match = aliases.constFind(font_brand_key(query));
  return match == aliases.cend() ? QString() : match->front();
}

bool font_brand_family_matches(const QString& family, const QString& brandFamily) {
  if (brandFamily.isEmpty()) return false;
  const QString key = family.simplified();
  const auto target = font_brand_key(brandFamily);
  if (target==QStringLiteral("pingfangsc") && font_brand_key(key)==QStringLiteral("苹方sc")) return true;
  // Some installed releases join the brand and Sans (for example OPPOSans 2.0).
  for (qsizetype i=1; i<key.size(); ++i) {
    const auto boundary = key[i];
    if ((boundary.isSpace() || boundary=='-' || boundary=='_') && font_brand_key(key.left(i))==target)
      return true;
  }
  return font_brand_key(key)==target;
}

QStringList apple_font_search_families(const QString& query) {
  static const auto aliases = font_search_index(FontSearchGroupKind::Apple);
  return aliases.value(font_brand_key(query));
}

bool money_font_search(const QString& query) {
  static const auto aliases = font_search_index(FontSearchGroupKind::Money);
  return aliases.contains(query.trimmed().toCaseFolded());
}

QStringList builtin_app_search_families(const QString& query) {
  static const auto money_aliases = font_search_index(FontSearchGroupKind::Money);
  if (const auto match = money_aliases.constFind(query.trimmed().toCaseFolded()); match != money_aliases.cend()) {
    return *match;
  }
  if (auto apple = apple_font_search_families(query); !apple.isEmpty()) return apple;
  static const auto aliases = font_search_index(FontSearchGroupKind::App);
  const auto key = font_brand_key(query);
  if (key.isEmpty()) return {};
  if (const auto exact = aliases.constFind(key); exact != aliases.cend()) return exact.value();
  QStringList matches;
  QSet<QString> seen;
  const auto append = [&](const QStringList& families) {
    for (const auto& family : families) {
      if (seen.contains(family)) continue;
      seen.insert(family);
      matches.append(family);
    }
  };
  for (auto it = aliases.lowerBound(key); it != aliases.cend() && it.key().startsWith(key); ++it)
    append(it.value());
  if (key.size()>1) {
    for (auto it = aliases.cbegin(); it != aliases.cend(); ++it)
      if (!it.key().startsWith(key) && it.key().contains(key)) append(it.value());
  }
  return matches;
}

static QVariantMap& stored_keyword_fonts() {
  static QVariantMap rows = app_settings().value("fonts/keywordMappings").toMap();
  return rows;
}

QVariantMap custom_keyword_fonts() { return stored_keyword_fonts(); }

void set_custom_keyword_fonts(const QVariantMap& rows) {
  stored_keyword_fonts() = rows;
  app_settings().setValue("fonts/keywordMappings", rows);
}

QStringList font_app_search_families(const QString& query) {
  auto candidates = builtin_app_search_families(query);
  const auto custom = stored_keyword_fonts().value(query.trimmed().toCaseFolded()).toStringList();
  if (!custom.isEmpty()) {
    candidates.append(custom);
    candidates.removeDuplicates();
  }
  return candidates;
}

bool FontDisplayNames::matches_search(const QString& family, const QString& text) const {
  const auto candidates = font_app_search_families(text);
  for (const auto& candidate : candidates) {
    if (font_brand_family_matches(family, candidate) ||
        font_brand_family_matches(display_name(family), candidate)) return true;
  }
  if (text.trimmed() == QStringLiteral("阿里") || text.trimmed() == QStringLiteral("阿里巴巴") ||
      text.trimmed() == QStringLiteral("普惠体")) {
    if (font_brand_key(family).startsWith(QStringLiteral("alibaba"))) return true;
  }
  const auto brand = font_brand_search_family(text);
  if (font_brand_family_matches(family,brand) || font_brand_family_matches(display_name(family),brand)) return true;
  if (family.contains(text, Qt::CaseInsensitive) || font_search_spellings(display_name(family)).contains(text,Qt::CaseInsensitive)) {
    return true;
  }
  if (const auto found = shown_.constFind(family);
      found != shown_.constEnd() && found->contains(text, Qt::CaseInsensitive)) {
    return true;
  }
  const auto folded = folded_.constFind(family);
  return folded != folded_.constEnd() && std::ranges::any_of(*folded, [&text](const QString& name) {
           return name.contains(text, Qt::CaseInsensitive);
         });
}

QString FontDisplayNames::row_family(const QString& family) const {
  return twin_.value(family, family);
}

QStringList FontDisplayNames::without_twins(const QStringList& families) const {
  if (twin_.isEmpty()) {
    return families;
  }
  QStringList kept;
  kept.reserve(families.size());
  for (const auto& family : families) {
    if (!twin_.contains(family)) {
      kept.append(family);
    }
  }
  return kept;
}

QStringList FontDisplayNames::sorted(const QStringList& families) const {
  if (shown_.isEmpty()) {
    return families;
  }
  std::vector<std::pair<QString, QString>> rows;  // shown name, family
  rows.reserve(static_cast<std::size_t>(families.size()));
  for (const auto& family : families) {
    rows.emplace_back(display_name(family), family);
  }
  std::stable_sort(rows.begin(), rows.end(), [](const auto& lhs, const auto& rhs) {
    const int order = lhs.first.compare(rhs.first, Qt::CaseInsensitive);
    return order != 0 ? order < 0 : lhs.first < rhs.first;
  });
  QStringList ordered;
  ordered.reserve(families.size());
  for (auto& row : rows) {
    ordered.append(std::move(row.second));
  }
  return ordered;
}

const FontDisplayNames& font_display_names() {
  auto& state = display_name_state();
  if (!state.connected && qGuiApp != nullptr) {
    state.connected = true;
    QObject::connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, qGuiApp,
                     [] { invalidate_display_names(false); });
  }
  if (state.valid) {
    return state.table;
  }
  state.valid = true;  // before the lookups: a font load must not start a second build
  state.table = FontDisplayNames();
  if (!stored_show_font_names_in_english()) {
    if (state.lookup_override) return state.table;
    const auto families = font_families_without_foundries(QFontDatabase::families());
    const QSet<QString> chinese = [] {
      const auto list = font_families_without_foundries(QFontDatabase::families(QFontDatabase::SimplifiedChinese));
      return QSet<QString>(list.begin(), list.end());
    }();
    state.table = FontDisplayNames::build(families, [&](const QString& family) -> QString {
      if (!chinese.contains(family) || !font_name_is_latin(family)) return {};
      const auto raw = raw_font_for_family(family);
      const auto records = opentype_name_records(raw.fontTable("name"));
      for (const int id : {kNameTypographicFamily, kNameFamily}) {
        const bool matches = std::any_of(records.begin(), records.end(), [&](const auto& row) {
          return row.name_id == id && !row.text.compare(family, Qt::CaseInsensitive);
        });
        if (!matches) continue;
        for (const int language : {0x0804, 0x1004, 0x0404, 0x0c04}) {
          for (const auto& row : records) {
            if (row.name_id == id && row.platform == kPlatformWindows && row.language == language &&
                !font_name_is_latin(row.text)) return row.text.trimmed();
          }
        }
      }
      return {};
    }, same_face_from_fonts);
    return state.table;
  }
  const auto families = font_families_without_foundries(QFontDatabase::families());
  if (state.lookup_override) {
    state.table = FontDisplayNames::build(families, state.lookup_override, state.same_face_override);
    return state.table;
  }
  state.table = FontDisplayNames::build(families, [&state](const QString& family) {
    if (font_name_is_latin(family)) {
      return QString();
    }
    const auto cache_key = family + QLatin1Char('\n') + QFontDatabase::styles(family).join(QLatin1Char('\n'));
    if (const auto cached = state.english_by_family.constFind(cache_key);
        cached != state.english_by_family.constEnd()) {
      return *cached;
    }
    const auto english = english_name_from_font(family);
    state.english_by_family.insert(cache_key, english);
    return english;
  }, same_face_from_fonts);
  return state.table;
}

FontDisplayNamesNotifier& FontDisplayNamesNotifier::instance() {
  static QPointer<FontDisplayNamesNotifier> notifier;
  if (notifier == nullptr) {
    notifier = new FontDisplayNamesNotifier;
    if (qGuiApp != nullptr) {
      notifier->setParent(qGuiApp);
    }
  }
  return *notifier;
}

ScopedFontDisplayNameLookup::ScopedFontDisplayNameLookup(FontDisplayNames::Lookup lookup,
                                                         FontDisplayNames::SameFace same_face) {
  display_name_state().lookup_override = std::move(lookup);
  display_name_state().same_face_override = std::move(same_face);
  invalidate_display_names(true);
}

ScopedFontDisplayNameLookup::~ScopedFontDisplayNameLookup() {
  display_name_state().lookup_override = nullptr;
  display_name_state().same_face_override = nullptr;
  invalidate_display_names(true);
}

}  // namespace patchy::ui
