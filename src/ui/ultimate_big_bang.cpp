#include <QProcess>
#include <QTemporaryFile>
#include <QProcessEnvironment>
#include <mutex>
#include <QCoreApplication>
#include <QFileInfo>
#include "ui/studio_text_segments.hpp"
#include "ui/ultimate_big_bang.hpp"
#include "ui/quick_training.hpp"
#include "ui/big_bang_burst.hpp"
#include "ui/canvas_widget.hpp"
#include "ui/ocr_recognition.hpp"
#include "ui/localization.hpp"
#include <QMouseEvent>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QPainter>
#include <QVariantAnimation>
#include <QLinearGradient>
#include <QThread>
#include <QPointer>
#include <QSet>
#include "ui/studio_layout.hpp"
#include "core/layer_metadata.hpp"
#include "core/rect_utils.hpp"
#include "ui/image_document_io.hpp"
#include <QDate>
#include <QFontDatabase>
#include <QFontMetrics>
#include <numbers>
#include <cmath>

namespace patchy::ui {
#ifdef Q_OS_MACOS
// The local Vision helper also reports the visible ink in document pixels.
static ocr::Result stationFields(const QImage& image, QString* error, QJsonArray& hints, QPoint offset = {}) {
  const auto fallback = [&]{return mac_ocr_fields(image,error);};
  QProcess helper;
  const auto path=QCoreApplication::applicationDirPath()+"/station-recognize";
  if(!QFileInfo(path).isExecutable())return fallback();
  // The Mac helper runs outside Qt and cannot resolve the embedded resource.
  // Share the same field definitions with it for the lifetime of this scan.
  std::unique_ptr<QTemporaryFile> index(QTemporaryFile::createNativeFile(QStringLiteral(":/patchy/training/fields.json")));
  if (index) {
    auto env = QProcessEnvironment::systemEnvironment();
    if (!env.contains("PCS_OCR_FIELDS")) {
      env.insert("PCS_OCR_FIELDS",index->fileName());
      helper.setProcessEnvironment(env);
    }
  }
  helper.start(path,QStringList{});
  if(!helper.waitForStarted() || !image.save(&helper,"PNG"))return fallback();
  helper.closeWriteChannel();
  if(!helper.waitForFinished(90000) || helper.exitCode()!=0)return fallback();
  ocr::Result result;
  for(const auto& value:QJsonDocument::fromJson(helper.readAllStandardOutput()).array()){
    const auto item=value.toObject(),style=item["style"].toObject();
    const auto ink=style["ink"].toArray(),rgb=style["rgb"].toArray();
    const double w=image.width(),h=image.height();
    QRectF box(w*item["x"].toDouble(),h*(item["y"].toDouble()-item["height"].toDouble()),
               w*item["width"].toDouble(),h*item["height"].toDouble());
    if(ink.size()==4)box=QRectF(ink[0].toDouble(),ink[1].toDouble(),ink[2].toDouble(),ink[3].toDouble());
    box=box.intersected(QRectF(image.rect()));
    ocr::Line line;
    line.text=item["text"].toString().toStdString();
    if(box.isEmpty() || line.text.empty())continue;
    line.box={box.x(),box.y(),box.width(),box.height()};
    line.quad=ocr::quad_from_box(line.box);
    result.lines.push_back(line);
    if(ink.size()!=4)continue;
    QJsonObject hint{{"x",box.x()+offset.x()},{"y",box.y()+offset.y()},{"w",box.width()},{"h",box.height()},
                     {"visionFont",style["font"]},{"weight",style["weight"]},{"visionSize",style["px"]}};
    if(rgb.size()==3)hint["color"]=QColor(rgb[0].toInt(),rgb[1].toInt(),rgb[2].toInt()).name();
    if(style["align"].isString())hint["defaultAlign"]=style["align"];
    hints.append(hint);
  }
  return result.lines.empty()?fallback():result;
}
// Bind one cache to the canvas on the GUI thread. Workers only capture its data.
StationScan quick_recognizer(QWidget* owner) {
  const auto cached=owner->property("stationQuickCache");
  if(cached.isValid())return cached.value<StationScan>();
  struct Entry {
    std::mutex lock;
    QSize size;
    QByteArray key;
    ocr::Result result;
    QJsonArray hints;
  };
  StationScan scan=[entry=std::make_shared<Entry>()](const QImage& src,QString* error,QJsonArray& hints){
    QImage paper=src;
    if(src.hasAlphaChannel()){
      paper=QImage(src.size(),QImage::Format_RGB32);
      if(paper.isNull())return stationFields(src,error,hints);
      paper.fill(Qt::white); // color-literal-ok: OCR paper
      QPainter painter(&paper);
      painter.drawImage(0,0,src);
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArray::number(int(paper.format())));
    hash.addData(QByteArrayView(reinterpret_cast<const char*>(paper.constBits()),paper.sizeInBytes()));
    const auto key=hash.result();
    std::lock_guard guard(entry->lock);
    if(entry->size==paper.size() && entry->key==key){
      hints=entry->hints;
      return entry->result;
    }
    auto result=stationFields(paper,error,hints);
    if(error->isEmpty() && !result.lines.empty()){
      entry->size=paper.size();
      entry->result=result;
      entry->hints=hints;
      entry->key=key;
    }
    return result;
  };
  owner->setProperty("stationQuickCache",QVariant::fromValue(scan));
  return scan;
}
#endif

namespace {
QString layer_story(const Layer& l) {
  const auto i=l.metadata().find(kLayerMetadataText);
  return i==l.metadata().end() ? QString() : QString::fromStdString(i->second);
}
double rgb_distance(QRgb a, QRgb b) {
  return std::max({std::abs(qRed(a)-qRed(b)),std::abs(qGreen(a)-qGreen(b)),std::abs(qBlue(a)-qBlue(b))});
}
const QRegularExpression& amount_pattern() {
  static const QRegularExpression pattern(QStringLiteral(R"(^[+−–\-￥¥$€£]?\s*[￥¥$€£]?\d[\d,]*(?:\.\d{1,2})?$)"));
  return pattern;
}
QRgb local_background(const QImage& image,const QRect& box) {
  QHash<QRgb,int> counts;
  QRgb winner=image.pixel(box.topLeft());
  int best=0;
  const auto vote=[&](int x,int y) {
    const auto rgb=image.pixel(x,y);
    const int count=++counts[rgb];
    if(count>best){best=count;winner=rgb;}
  };
  for(int x=box.left();x<=box.right();++x){vote(x,box.top());vote(x,box.bottom());}
  for(int y=box.top();y<=box.bottom();++y){vote(box.left(),y);vote(box.right(),y);}
  return winner;
}
QRect mask_bounds(const QImage& mask) {
  int l=mask.width(),t=mask.height(),r=-1,b=-1;
  for(int y=0;y<mask.height();++y) for(int x=0;x<mask.width();++x)
    if(qGray(mask.pixel(x,y))>65) {l=std::min(l,x);r=std::max(r,x);t=std::min(y,t);b=std::max(b,y);}
  return QRect(QPoint(l,t),QPoint(r,b));
}
// Compare the two dots to the neighbouring digits, independent of the OCR baseline.
bool has_centered_time_colons(const QImage& source, const ocr::Line& line, const QString& story) {
  static const QRegularExpression time(QStringLiteral(R"((\d{1,2}[:：]\d{2}(?:[:：]\d{2})?)\s*$)"));
  const auto match = time.match(story);
  if (!match.hasMatch() || source.isNull()) return false;
  const auto& b = line.box;
  auto area = QRectF(b.x,b.y,b.width,b.height).toAlignedRect().intersected(source.rect());
  if (area.isEmpty()) return false;
  auto crop = source.copy(area);
  const auto bg = local_background(crop,crop.rect());
  int peak = 0;
  for (int y=0;y<crop.height();++y) for(int x=0;x<crop.width();++x)
    peak = std::max(peak,int(rgb_distance(crop.pixel(x,y),bg)));
  if (peak < 16) return false;
  auto ink = [&](int x,int y){return rgb_distance(crop.pixel(x,y),bg)>peak*.45;};
  QList<QRect> spans;
  QRect span;
  for (int x=0;x<=crop.width();++x) {
    QRect column;
    if (x<crop.width()) for(int y=0;y<crop.height();++y)
      if (ink(x,y)) column |= QRect(x,y,1,1);
    if (!column.isEmpty()) span |= column;
    else if (!span.isEmpty()) { spans.append(span); span={}; }
  }
  const auto digits = match.captured(1);
  const int start = spans.size()-digits.size();
  if (start<0) return false;
  for (int i=1;i+1<digits.size();++i) {
    if (digits[i].isDigit()) continue;
    const auto colon=spans[start+i];
    const auto neighbours=spans[start+i-1].united(spans[start+i+1]);
    int bands=0;
    bool previous=false;
    for(int y=colon.top();y<=colon.bottom();++y) {
      bool filled=false;
      for(int x=colon.left();x<=colon.right();++x) filled |= ink(x,y);
      if(filled && !previous) ++bands;
      previous=filled;
    }
    if (bands!=2 || neighbours.height()<8 || colon.width()>neighbours.height()*.4 ||
        std::abs(QRectF(colon).center().y()-QRectF(neighbours).center().y()) >
            std::max(1.0,neighbours.height()*.065)) return false;
  }
  return true;
}
// Individual digit widths survive changes in tracking. Only use the cue if each
// visible character maps to exactly one isolated ink segment in the crop.
std::optional<double> zero_aspect(const QImage& mask, QString digits) {
  digits.remove(QRegularExpression(QStringLiteral(R"(\s+)")));
  if (!digits.contains('0') || !QRegularExpression(QStringLiteral(R"(^[0-9/-]+$)")).match(digits).hasMatch())
    return std::nullopt;
  QList<QRect> spans;
  QRect span;
  for (int x = 0; x <= mask.width(); ++x) {
    QRect column;
    if (x < mask.width()) for (int y = 0; y < mask.height(); ++y)
      if (qGray(mask.pixel(x,y)) >= 112) column = column.united(QRect(x,y,1,1));
    if (column.isEmpty()) {
      if (!span.isEmpty()) spans.append(span);
      span = {};
    } else span = span.united(column);
  }
  if (spans.size() != digits.size()) return std::nullopt;
  QList<double> ratios;
  for (int i = 0; i < digits.size(); ++i)
    if (digits[i] == '0' && spans[i].height() >= 8) ratios << double(spans[i].width()) / spans[i].height();
  if (ratios.isEmpty()) return std::nullopt;
  std::sort(ratios.begin(), ratios.end());
  return ratios[ratios.size()/2];
}

}
const QRegularExpression& bigbang_runs() {
  static const QRegularExpression runs(QStringLiteral(R"([0-9]+(?:[.,][0-9]+)*|[A-Za-z]+(?:['’-][A-Za-z]+)*|[年月日时分秒]|[零〇一二三四五六七八九十]+|(?:(?![年月日时分秒零〇一二三四五六七八九十])\p{Han})+|[^\s])"));
  return runs;
}
ocr::Result bigbang_text_runs(const ocr::Line& line,const OcrLayerStyle& style,const QImage& image) {
  const auto story=QString::fromStdString(line.text);
  ocr::Result result;
  if(line.vertical || std::abs(line.angle_degrees)>4){result.lines.push_back(line);return result;}
  Q_UNUSED(style);
  {
    auto part=line;
    part.words.clear();
    QRect cell=QRectF(part.box.x,part.box.y,part.box.width,part.box.height).toAlignedRect().intersected(image.rect());
    if(!cell.isEmpty()){
      QRect ink;
      const auto bg=local_background(image,cell);
      for(int y=cell.top();y<=cell.bottom();++y){
        for(int x=cell.left();x<=cell.right();++x)
          if(rgb_distance(image.pixel(x,y),bg)>38)ink=ink.united(QRect(x,y,1,1));
      }
      if(!ink.isEmpty())part.box={double(ink.x()),double(ink.y()),double(ink.width()),double(ink.height())};
    }
    part.quad=ocr::quad_from_box(part.box);result.lines.push_back(std::move(part));
  }
  return result;
}
QString bigbang_date(const QString& text) {
  static const QRegularExpression pattern(QStringLiteral(R"((?<!\d)(\d{4})\s*[年./-]\s*(\d{1,2}|[一二三四五六七八九十]+)\s*[月./-]\s*(\d{1,2}|[一二三四五六七八九十]+)(?!\d))"));
  const auto m=pattern.match(text);
  auto number=[](QString s)->int{
    bool ok=false;int value=s.toInt(&ok);if(ok)return value;
    const QString digits=QStringLiteral("零一二三四五六七八九");
    const int ten=s.indexOf(QStringLiteral("十"));
    if(ten<0) return int(digits.indexOf(s));
    const int first=ten ? digits.indexOf(s.front()) : 1;
    return first*10+(ten+1<s.size()?digits.indexOf(s.back()):0);
  };
  return QDate(m.captured(1).toInt(),number(m.captured(2)),number(m.captured(3))).toString("yyyyMMdd");
}

BigBangView bigbang_view(const Document& doc) {
  for (const auto& layer:doc.layers()) {
    const auto cfg=studio_layer_settings(layer,"paut");
    if (cfg["asset"]=="paper" || cfg["asset"]=="avatar") return static_cast<BigBangView>(cfg["view"].toInt(1));
  }
  return BigBangView::Overlay;
}
void set_bigbang_view(Document& doc,BigBangView view) {
  auto visit=[&](auto&& self,Layer& l)->void {
    const auto cfg=studio_layer_settings(l,"paut");
    if(cfg["asset"]=="paper") {
      auto next=cfg;next["view"]=int(view);set_studio_layer_settings(l,"paut",next);
      l.set_visible(view==BigBangView::Edit);
    } else if(cfg["asset"]=="avatar") {
      auto next=cfg;next["view"]=int(view);set_studio_layer_settings(l,"paut",next);l.set_visible(view!=BigBangView::Original);
    }
    else if(cfg["asset"]=="text" || cfg["asset"]=="recognizedGroup") {
      l.set_visible(view!=BigBangView::Original);
      if(!std::as_const(l).layer_style().color_overlays.empty())
        l.layer_style().color_overlays.front().enabled=view==BigBangView::Overlay;
    } else if(l.kind()==LayerKind::Group) for(auto& child:l.children()) self(self,child);
  };
  for(auto& l:doc.layers())visit(visit,l);
}
void merge_bigbang_paper(Document& doc,const QImage& patch,QPoint origin) {
  auto& stack=doc.layers();
  auto pos=std::find_if(stack.begin(),stack.end(),[](const Layer& l){return studio_layer_settings(l,"paut")["asset"]=="paper";});
  const auto added=pixels_from_image_at_depth(patch,doc.color_state().bit_depth);
  const Rect patchBox{origin.x(),origin.y(),patch.width(),patch.height()};
  if(pos==stack.end()) {
    Layer layer(doc.allocate_layer_id(),QObject::tr("Paper").toStdString(),LayerKind::Pixel);
    layer.set_pixels(added);layer.set_bounds(patchBox);layer.set_visible(false);
    const auto mode=bigbang_view(doc);set_studio_layer_settings(layer,"paut",{{"asset","paper"},{"view",int(mode)}});
    layer.set_visible(mode==BigBangView::Edit);doc.add_layer(std::move(layer));return;
  }
  const auto old=pos->bounds(),area=unite_rect(old,patchBox);
  PixelBuffer merged(area.width,area.height,added.format());
  const int bpp=bytes_per_pixel(added.format());
  auto blit=[&](const PixelBuffer& image,Rect bounds){
    for(int y=0;y<std::min(image.height(),bounds.height);++y){
      auto out=merged.row(bounds.y-area.y+y);
      auto in=image.row(y);
      std::copy_n(in.begin(),std::min(bounds.width,image.width())*bpp,out.begin()+(bounds.x-area.x)*bpp);
    }
  };
  blit(std::as_const(*pos).pixels(),old);blit(added,patchBox);
  pos->set_pixels(std::move(merged));pos->set_bounds(area);
}
OcrLayerStyle match_bigbang_face(OcrLayerStyle style,const ocr::Line& line,const QImage& source,const QJsonObject& hint) {
  if(hint.contains("defaultAlign")){
    if(hint["defaultAlign"]=="left")style.alignment=ocr::Alignment::Start;
    if(hint["defaultAlign"]=="right")style.alignment=ocr::Alignment::End;
    if(hint["defaultAlign"]=="center")style.alignment=ocr::Alignment::Center;
  }
  const QString story = QString::fromStdString(line.text);
  style.contextual_alternates = has_centered_time_colons(source,line,story);
  const QString alias = hint["font"].toString().toLower();
  const bool ios = hint["system"].toString().compare("iOS", Qt::CaseInsensitive) == 0;
  const auto manual = hint["western"].toString();
  const bool wechatAmount = hint["app"].toString().contains(QStringLiteral("微信")) &&
      amount_pattern().match(story.trimmed()).hasMatch() && story.contains('.');
  const bool mixed = story.contains(QRegularExpression(QStringLiteral(R"(\p{Han})"))) &&
      story.contains(QRegularExpression("[A-Za-z0-9]"));
  const bool alipay = hint["app"].toString().contains(QStringLiteral("支付宝"));
  const QString field = hint["key"].toString();
  const bool alipayAmount = alipay && amount_pattern().match(story.trimmed()).hasMatch() &&
      (field == "amount" || story.contains('.') || alias.startsWith("ali"));
  const bool specific = alias.startsWith("wc") || alias.startsWith("ali") || wechatAmount || alipayAmount;
  const bool iosBody = ios && !specific && (mixed || !bigbang_date(story).isEmpty() ||
      alias.isEmpty() || alias == "pf" || alias == "sftext" || alias == "sfdisplay" ||
      alias == "modpftextregular" || alias == "modpfdisplayregular");
  const auto textFamily = QStringLiteral("mod的苹方+text");
  const auto displayFamily = QStringLiteral("mod的苹方+display");
  const bool western = story.contains(QRegularExpression("[A-Za-z0-9]"));
  if (iosBody && !western) {
    style.family = alias.contains("display") ? displayFamily : textFamily;
    style.face = QStringLiteral("Regular");
    return style;
  }
  const auto b=line.box;
  auto sample=source.copy(QRectF(b.x,b.y,b.width,b.height).toAlignedRect().intersected(source.rect()));
  if(sample.isNull())return style;
  sample=sample.scaled(QSize(260,60),Qt::KeepAspectRatio,Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
  const auto bg=hint.contains("bg") ? QColor(hint["bg"].toString()).rgb() : local_background(sample,sample.rect());
  int peak=1;
  for(int y=0;y<sample.height();++y)for(int x=0;x<sample.width();++x)peak=std::max(peak,int(rgb_distance(sample.pixel(x,y),bg)));
  for(int y=0;y<sample.height();++y)for(int x=0;x<sample.width();++x){
    const auto v=qRound(255*rgb_distance(sample.pixel(x,y),bg)/peak);sample.setPixel(x,y,qRgb(v,v,v));
  }
  const auto bounds=mask_bounds(sample);
  if(bounds.isEmpty())return style;
  const auto sourceZero = iosBody ? zero_aspect(sample,story) : std::nullopt;
  const auto wanted=sample.copy(bounds).scaled(100,28,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
  QStringList families;
  if(alias.startsWith("pf"))families<<"PingFang SC";
  if(alias.startsWith("sf"))families<<"SF Pro Text"<<"SF Pro Display";
  if(alias.startsWith("wc"))families<<"WeChat Sans";
  if(alias.contains("harmony"))families<<"HarmonyOS Sans SC";
  if(alias.contains("mi"))families<<"MiSans";
  if(story.contains(QRegularExpression(QStringLiteral(R"(\p{Han})"))))families<<"PingFang SC"<<"MiSans"<<"Hiragino Sans GB";
  else families<<"SF Pro Text"<<"SF Pro Display"<<"Helvetica Neue"<<"Arial";
  families<<style.family;
  const auto installed=QFontDatabase::families();
  const bool numeric=amount_pattern().match(story.trimmed()).hasMatch();
  if(numeric || alias.startsWith("wc") || alias.startsWith("ali")) {
    for(const auto& family:installed) {
      QString name=family.toLower();
      name.remove(' ').remove('-');
      if(name=="wechatmedium" || name=="wechatbold" || name=="wechatlight" ||
         (name.contains("alibaba") && name.contains("alipay")) || name.startsWith("wechatsans") || name.startsWith("alipaynumber") ||
         name.startsWith("wechatnum") || name=="dinalternate")
        families << family;
    }
  }
  QStringList preferred;
  if(numeric && (alias.startsWith("wc") || hint["app"].toString().contains(QStringLiteral("微信")))) {
    for (const auto& family : installed) {
      const auto name = family.simplified();
      if (name.startsWith("WeChat Sans",Qt::CaseInsensitive) || name.startsWith("WeChatSans",Qt::CaseInsensitive) ||
          name.startsWith("WeChatNum",Qt::CaseInsensitive) || name=="WeChat Medium") preferred << family;
    }
  }
  if (alipayAmount) {
    for (const QString& family : installed)
      if (family.contains("Alipay", Qt::CaseInsensitive)) preferred << family;
    if (preferred.isEmpty()) style.missingFont = QStringLiteral("AlipayNumber");
  }
  const QString system = hint["system"].toString();
  if (system == "Android" || system == "HarmonyOS") {
    QStringList names;
    if (alias.startsWith("packmi")) names << "MiSans";
    else if (alias.startsWith("packharmony")) names << "HarmonyOS Sans SC" << QStringLiteral("鸿蒙黑体");
    else if (alias.startsWith("oppo")) names << "OPPO Sans 4.0" << "OPPOSans 4.0";
    else if (alias.startsWith("packhy50")) names << QStringLiteral("汉仪vivo定制黑体 50S") << "Hanyi-vivo 50S" << "Hanyi-vivo" << QStringLiteral("汉仪vivo定制黑体");
    else if (alias == "taxroboto") names << "Roboto";
    else if (alias == "taxsourcehan") names << "Source Han Sans SC" << QStringLiteral("思源黑体");
    if (!names.isEmpty()) {
      for (const QString& family : installed) {
        if (names.contains(family, Qt::CaseInsensitive)) preferred << family;
      }
      if (preferred.isEmpty()) style.missingFont = names.front();
    }
  }
  if (iosBody) preferred = {"SF Pro Text","SF Pro Display",textFamily,displayFamily};
  if (western && !manual.isEmpty()) {
    if (installed.contains(manual)) preferred = {manual};
    else style.missingFont=manual;
  }
  // Compare the whole line with a shared baseline. A gap is measured in
  // hundredths of an em, independently of tracking within each segment.
  if (mixed && !line.vertical && story.size()<=120) {
    const auto parts=studio_segments(story);
    const bool hasGap=std::any_of(parts.begin(),parts.end(),[](auto p){return p.addGap;});
    const QString han=preferred.size()==1 && manual.isEmpty() && !ios ? preferred.front() :
        installed.contains("PingFang SC") ? QStringLiteral("PingFang SC") : style.family;
    QStringList choices{han};
    if (ios || system.isEmpty()) choices << "SF Pro Text" << "SF Pro Display";
    if (installed.contains(manual)) choices={manual};
    double lowest=1e20;
    for(const auto& latin:choices) {
      if(!installed.contains(latin))continue;
      for(const auto& weight: {QStringLiteral("Regular"),QStringLiteral("Medium")}) {
        QFont cn=QFontDatabase::font(han,weight,36),en=QFontDatabase::font(latin,weight,36);
        cn.setPixelSize(40);en.setPixelSize(40);
        for(int gap=0; gap<=(hasGap?100:0);gap+=5) {
          QImage mask(40+int(story.size())*(40+gap*40/100+4),84,QImage::Format_RGB32);
          mask.fill(Qt::black); // color-literal-ok: binary glyph mask
          QPainter painter(&mask);
          painter.setPen(Qt::white); // color-literal-ok: binary glyph mask
          double x=6;
          for(auto part:parts) {
            if(part.addGap)x+=gap*.4;
            const auto value=story.mid(part.start,part.length);
            const auto& font=part.western?en:cn;
            painter.setFont(font);
            painter.drawText(QPointF(x,59),value);
            x+=QFontMetricsF(font).horizontalAdvance(value);
          }
          painter.end();
          const auto ink=mask_bounds(mask);
          if(ink.isEmpty())continue;
          auto model=mask.copy(ink).scaled(wanted.size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
          double cost=48.*wanted.width()*wanted.height()*std::abs(std::log(
              double(ink.width())*bounds.height()/(ink.height()*bounds.width())));
          for(int y=0;y<wanted.height();++y)for(int u=0;u<wanted.width();++u)
            cost+=std::abs(qGray(wanted.pixel(u,y))-qGray(model.pixel(u,y)));
          if(cost<lowest) {
            lowest=cost;
            style.family=han;style.face=weight;
            style.westernFamily=latin;style.westernFace=weight;
            style.mixedSpacingPercent=gap;
          }
        }
      }
    }
    if(!style.westernFamily.isEmpty())return style;
  }
  if(!preferred.isEmpty())families=preferred;
  families.removeDuplicates();
  double best=1e20;
  for(const auto& family:families) {
    if(!installed.contains(family,Qt::CaseInsensitive))continue;
    for(const auto& face:QFontDatabase::styles(family)){
      if (iosBody && face.compare("Regular",Qt::CaseInsensitive) != 0) continue;
      if(face.contains("Italic",Qt::CaseInsensitive)||face.contains("Condensed",Qt::CaseInsensitive))continue;
      QFont font=QFontDatabase::font(family,face,36);font.setPixelSize(40);
      auto rect=QFontMetrics(font).tightBoundingRect(story);
      if(rect.isEmpty()||rect.width()>6200)continue;
      QImage model(rect.size()+QSize(6,6),QImage::Format_RGB32);model.fill(Qt::black);  // color-literal-ok: binary glyph mask for matching
      {QPainter p(&model);p.setPen(Qt::white);p.setFont(font);p.drawText(QPoint(3,3)-rect.topLeft(),story);}  // color-literal-ok: binary glyph mask for matching
      auto ink=mask_bounds(model);if(ink.isEmpty())continue;
      auto normalized=model.copy(ink).scaled(wanted.size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
      double error=0;
      for(int y=0;y<wanted.height();++y) for(int x=0;x<wanted.width();++x)
        error+=std::abs(qGray(wanted.pixel(x,y))-qGray(normalized.pixel(x,y)));
      if (sourceZero) {
        if (const auto candidateZero = zero_aspect(model,story))
          error += wanted.width()*wanted.height()*100.0*std::abs(std::log(*candidateZero / *sourceZero));
      }
      if(numeric || iosBody){
        const double aspectRatio=(double(ink.width())/ink.height())/(double(bounds.width())/bounds.height());
        error+=wanted.width()*wanted.height()*48.*std::abs(std::log(aspectRatio));
      }
      if(error<best){best=error;style.family=family;style.face=face;}
    }
  }
  return style;
}

QRect bigbang_avatar(const QImage& image) {
  if(image.width()<80 || image.height()<100) return {};
  // Sample the two usual avatar columns and score the clean ring outside the face.
  const double scale=std::min(1.,300./image.width());
  const int top=std::min(image.height(),qRound(image.width()*.9));
  const auto sample=image.copy(0,0,image.width(),top).scaledToWidth(qRound(image.width()*scale),Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
  const int w=sample.width(),h=sample.height();
  std::array<QPointF,32> ray;
  for(int i=0;i<32;++i)ray[i]={std::cos(i*std::numbers::pi/16),std::sin(i*std::numbers::pi/16)};
  double best=0;QRect result;
  for(double column:{.11,.5})for(int x=qRound((column-.035)*w);x<=(column+.035)*w;x+=2)
    for(int r=std::max(7,int(w*.032));r<=w*.086;r+=2)
      for(int y=qRound(w*.13)+r;y<h-r-4;y+=2){
        if(x-r<4||x+r>=w-4)continue;
        const auto bg=sample.pixel(x-r-3,y);
        int clean=0,hits=0;double score=0;
        for(auto a:ray){
          auto at=[&](double radius){return sample.pixel(x+qRound(a.x()*radius),y+qRound(a.y()*radius));};
          const auto outer=at(r+2);
          if(rgb_distance(outer,bg)>26)continue;
          ++clean;auto diff=rgb_distance(at(r-1.5),outer);
          if(diff>=23){++hits;score+=std::min(90.,diff);}
        }
        score=hits+score/2880.;
        if(clean>=27 && hits>=19 && score>best){best=score;result=QRect(qRound((x-r)/scale),qRound((y-r)/scale),qRound(2*r/scale),qRound(2*r/scale));}
      }
  return result;
}
void sync_bigbang_dates(Document& doc,LayerId edited,const std::function<bool(Layer&,const QString&)>& replace) {
  if(auto* layer=doc.find_layer(edited)){
    auto config=studio_layer_settings(*layer,"paut");
    if(config.contains("linkDay")){
      const auto old=config["linkDay"].toString(),next=bigbang_date(layer_story(*layer));
      if(!next.isEmpty() && old!=next){
        for(auto& collection:doc.layers())if(studio_layer_settings(collection,"paut")["asset"]=="recognizedGroup"){
          for(auto& peer:collection.children()){
            if(studio_layer_settings(peer,"paut")["orderFor"]!=config["sourceKey"])continue;
            auto value=layer_story(peer);if(value.count(old)==1)replace(peer,value.replace(old,next));
          }
        }
        config["linkDay"]=next;set_studio_layer_settings(*layer,"paut",config);
      }
      return;
    }
  }
  const Layer* dateRow=nullptr;QJsonObject cfg;
  auto findDate=[&](auto&& self,auto& layers)->void {
    for(auto& l:layers) {
      if(l.kind()!=LayerKind::Group)continue;
      const auto c=studio_layer_settings(l,"paut");
      if(c.contains("linkDay") && std::ranges::any_of(std::as_const(l).children(),[&](const Layer& ch){return ch.id()==edited;})){
        dateRow=&l;cfg=c;return;
      }
      self(self,l.children());if(dateRow)return;
    }
  };
  findDate(findDate,std::as_const(doc).layers());if(!dateRow)return;
  QString story;
  for(const auto& l:std::as_const(*dateRow).children())story+=layer_story(l);
  const auto next=bigbang_date(story),old=cfg["linkDay"].toString();
  if(next.isEmpty()||next==old)return;
  auto update=[&](auto&& self,auto& layers)->void{
    for(auto& l:layers){
      if(l.kind()!=LayerKind::Group)continue;
      const auto c=studio_layer_settings(l,"paut");
      if(c.contains("orderFor") && c["orderFor"]==cfg["sourceKey"]){
        for(auto& part:l.children()){
          auto value=layer_story(part);
          const int at=value.indexOf(old);
          if(at>=0 && value.lastIndexOf(old)==at){value.replace(at,8,next);replace(part,value);}
        }
        reflow_studio_group(doc,l);
      }else self(self,l.children());
    }
  };
  update(update,doc.layers());cfg["linkDay"]=next;set_studio_layer_settings(*doc.find_layer(dateRow->id()),"paut",cfg);
}

namespace {
QString message(const char* english, const char* chinese) {
  return QString::fromUtf8(LocalizationManager::instance().current_language().startsWith("zh") ? chinese : english);
}

class FieldGuides final : public QWidget {
public:
  FieldGuides(CanvasWidget* canvas, QImage pixels, RecognizedFieldEdit edit, std::function<void(QRect)> avatar)
      : QWidget(canvas), canvas_(canvas), pixels_(std::move(pixels)), edit_(std::move(edit)), avatar_(std::move(avatar)) {
    setObjectName("ultimateBigBangGuides");
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setGeometry(canvas->rect());
    canvas->installEventFilter(this);
    // Guides decorate the canvas surface. All floating controls and inline editors sit above them.
    connect(&scan,&QVariantAnimation::valueChanged,this,[this]{update();});
    lower();
    show();
  }
  QVariantAnimation scan;
  QRect revealArea;
  bool redScan{};
  void reveal(QRect bounds, bool overlay) {
    scan.stop();
    revealArea=bounds;
    redScan=overlay;
    scan.setDuration(overlay ? 1250 : 880);
    scan.setStartValue(0.);
    scan.setEndValue(1.);
    scan.start();
  }
  ocr::Result fields;
  QJsonArray hints;
  QRect avatarBox;
  std::function<void(QJsonArray)> pick;
  std::optional<QPoint> drag;
  QRect cover;
  bool boxesVisible=true;
  QSet<int> checked;
  std::function<void(int)> toggle;
  QString contextApp,contextSystem;
  static QString sourceKey(const ocr::Line& l) {
    return QString::number(qRound(l.box.x))+"-"+QString::number(qRound(l.box.y))+"-"+QString::fromStdString(l.text);
  }
  QHash<QString,QString> orderDate;
  void linkDates() {
    for(const auto& order:fields.lines) {
      const auto number=QString::fromStdString(order.text);
      if(!number.contains(QRegularExpression(QStringLiteral(R"([0-9]{12,})")))) continue;
      QString source;
      for(const auto& date:fields.lines) {
        const auto day=bigbang_date(QString::fromStdString(date.text));
        if(day.isEmpty() || number.count(day)!=1) continue;
        if(!source.isEmpty()){source.clear();break;}
        source=sourceKey(date);
      }
      if(!source.isEmpty()) orderDate.insert(sourceKey(order),source);
    }
  }
protected:
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(105, 214, 151, 210),1.5));  // color-literal-ok: recognition overlay over document pixels
    const bool animating = scan.state()==QAbstractAnimation::Running && !revealArea.isEmpty();
    const qreal t = animating ? scan.currentValue().toReal() : 1.;
    const auto target = animating ? QRectF(canvas_->widget_position_f(revealArea.topLeft()),
        canvas_->widget_position_f(revealArea.topLeft() + QPoint(revealArea.width(),revealArea.height()))).normalized() : QRectF{};
    const bool bursting = animating && !redScan && !target.isEmpty();
    if (bursting) {
      painter.setClipRect(canvas_->view_content_rect());
      paint_big_bang_burst(painter,target,t);
    } else if (animating && redScan) {
      painter.save();painter.setClipRect(target);
      const qreal x=target.left()+target.width()*t;
      painter.setOpacity(1.-t);
      painter.drawImage(target,pixels_,revealArea);
      painter.setOpacity(1.);
      QLinearGradient beam(x-18,0,x+3,0);
      beam.setColorAt(0,Qt::transparent);beam.setColorAt(.85,QColor(255,85,105,qRound(95*std::sin(t*3.14159))));  // color-literal-ok: recognition overlay over document pixels
      beam.setColorAt(1,Qt::transparent);
      painter.fillRect(QRectF(x-18,target.top(),21,target.height()),beam);
      painter.restore();
    }
    if (!previewInk.isNull()) {
      const auto start=canvas_->widget_position_f(QPointF(previewAt));
      const auto end=canvas_->widget_position_f(QPointF(previewAt)+QPointF(previewInk.width(),previewInk.height()));
      painter.save();
      painter.setRenderHint(QPainter::SmoothPixmapTransform);
      painter.drawImage(QRectF(start,end),previewInk);
      painter.restore();
    }
    if(!cover.isEmpty()){
      const auto pos=canvas_->widget_position_f(QPointF(cover.topLeft()));
      const auto end=canvas_->widget_position_f(QPointF(cover.x()+cover.width(),cover.y()+cover.height()));
      painter.save();painter.setPen(QPen(palette().highlight(),1.5,Qt::DashLine));
      painter.drawRect(QRectF(pos,end).normalized());painter.restore();
    }
    if(!boxesVisible)return;
    if(!avatarBox.isEmpty()) {
      const QRectF r(canvas_->widget_position_f(avatarBox.topLeft()),canvas_->widget_position_f(avatarBox.bottomRight()));
      painter.drawEllipse(r);
    }
    for (const auto& line : fields.lines) {
      if(toggle){
        const auto& b=line.box;
        QRectF area(canvas_->widget_position_f({b.x,b.y}),canvas_->widget_position_f({b.x+b.width,b.y+b.height}));
        const bool on=checked.contains(int(&line-fields.lines.data()));
        painter.save();
        painter.setPen(QPen(on?QColor("#007aff"):QColor("#409cff"),1.4));  // color-literal-ok: recognition marks drawn over the source image for comparison
        if(on)painter.setBrush(QColor(0,122,255,35));  // color-literal-ok: recognition marks drawn over the source image for comparison
        painter.drawRoundedRect(area.normalized().adjusted(-2,-2,2,2),4,4);
        painter.restore();
        continue;
      }
      const auto& a=line.quad[3];
      const auto& b=line.quad[2];
      QPointF start = canvas_->widget_position_f({a.x,a.y});
      QPointF end = canvas_->widget_position_f({b.x,b.y});
      if (bursting) {
        const auto center = (start + end) / 2.;
        const auto delta = center - target.center();
        const qreal radius = std::hypot(delta.x()/target.width(), delta.y()/target.height());
        const qreal phase = std::clamp((t - .67*radius)/.43,0.,1.);
        const qreal settle = std::pow(1.-phase,3.);
        painter.save();
        painter.setOpacity(phase);
        painter.translate((-delta * .30 + QPointF(0.,-8.)) * settle);
        if (phase<1.) {
          auto ink = QColor(124,223,255);  // color-literal-ok: recognition overlay over document pixels
          painter.setPen(QPen(ink,1.5+2.*settle,Qt::SolidLine,Qt::RoundCap));
        }
        painter.drawLine(start,end);
        painter.restore();
      } else {
        painter.drawLine(start,end);
      }
    }
  }
  bool eventFilter(QObject* object,QEvent* event) override {
    if (object != canvas_) return false;
    if (event->type()==QEvent::Resize) setGeometry(canvas_->rect());
    if(pick && (event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseMove || event->type()==QEvent::MouseButtonRelease)){
      const auto* mouse=static_cast<QMouseEvent*>(event);
      auto point=canvas_->document_point_for_widget_position(mouse->position()).toPoint();
      if(event->type()==QEvent::MouseButtonPress && mouse->button()==Qt::LeftButton)drag=point;
      if(drag){
        cover=QRect(*drag,point).normalized().intersected(pixels_.rect());
        if(event->type()==QEvent::MouseButtonRelease){
          drag.reset();
          if(cover.width()>1 && cover.height()>1){
            auto done=std::move(pick);pick={};
            done({cover.x(),cover.y(),cover.width(),cover.height()});
          }
        }
        update();return true;
      }
    }
    if(toggle && (event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseButtonDblClick)){
      auto* mouse=static_cast<QMouseEvent*>(event);
      if(mouse->button()==Qt::LeftButton && press(mouse->position(),event->type()==QEvent::MouseButtonPress))return true;
    }
    if (event->type()==QEvent::Paint) {
      const auto origin=canvas_->widget_position_f({0,0});
      const auto axis=canvas_->widget_position_f({10,0});
      if (origin!=origin_ || axis!=axis_) { origin_=origin; axis_=axis; update(); }
    }
    return false;
  }
public:
  bool press(QPointF position, bool edit = true) {
    const auto point = canvas_->document_point_for_widget_position(position);
    if (!toggle && avatarBox.contains(point.toPoint())) { if (edit) avatar_(avatarBox); return true; }
    for (const auto& line : fields.lines) {
      const auto& b = line.box;
      if (QRectF(b.x,b.y,b.width,b.height).adjusted(-1,-1,1,1).contains(point)) {
        if (!edit) return true;
        if(toggle){toggle(int(&line-fields.lines.data()));return true;}
        const auto hint=fieldHint(line);
        auto fitted=line;
        if (hint["calibratedBounds"].toBool()) {
          fitted.box={hint["x"].toDouble(),hint["y"].toDouble(),hint["w"].toDouble(),hint["h"].toDouble()};
          fitted.quad=ocr::quad_from_box(fitted.box);
          fitted.angle_degrees=0.;
          fitted.words.clear();
        }
        if(edit_(fitted,pixels_,hint))
          reveal(QRectF(b.x,b.y,b.width,b.height).toAlignedRect().adjusted(-3,-3,3,3),true);
        return true;
      }
    }
    return false;
  }
  FieldReview review(bool limited) {
    FieldReview r;
    r.limited=limited;
    r.system=contextSystem;
    r.page=contextApp;
    if(!hints.isEmpty()){
      auto profile=hints.first().toObject();
      r.device=profile["device"].toString();
      if(!profile["layout"].toString().isEmpty())r.page=profile["layout"].toString();
    }
    if(r.device.isEmpty())r.device=r.system=="iOS"?"iPhone":r.system;
    for(const auto& line:fields.lines){r.labels<<QString::fromStdString(line.text);r.alignments<<fieldHint(line)["defaultAlign"].toString("left");}
    QPointer<FieldGuides> safe(this);
    r.pick=[safe](std::function<void(QJsonArray)> callback){
      if(safe){safe->pick=std::move(callback);safe->drag.reset();safe->cover={};safe->update();}
    };
    r.boxes=[safe](bool show){if(safe){safe->boxesVisible=show;safe->update();}};
    r.highlight=[safe](int index,bool on){
      if(!safe)return;
      if(on)safe->checked.insert(index);else safe->checked.remove(index);
      safe->update();
    };
    r.apply=[safe](int i,const QJsonObject& options){
      if(!safe||i<0||i>=int(safe->fields.lines.size()))return false;
      auto line=safe->fields.lines[i];
      auto hint=safe->fieldHint(line);
      for(auto it=options.begin();it!=options.end();++it)hint[it.key()]=it.value();
      if(hint["calibratedBounds"].toBool()&&!options["limited"].toBool()){
        line.box={hint["x"].toDouble(),hint["y"].toDouble(),hint["w"].toDouble(),hint["h"].toDouble()};
        line.quad=ocr::quad_from_box(line.box);line.angle_degrees=0.;line.words.clear();
      }
      return safe->edit_(line,safe->pixels_,hint);
    };
    r.preview=[safe,apply=r.apply,limited](int i,QJsonObject options) -> QJsonObject {
      if(!safe)return {};
      safe->previewInk={};
      safe->update();
      if(i<0)return {};
      options["preview"]=true;
      options["batch"]=true;
      options["limited"]=limited;
      if(!apply(i,options)||!safe)return {};
      auto* canvas=safe->canvas_;
      safe->previewInk=canvas->property("bangInk").value<QImage>();
      safe->previewAt=canvas->property("bangAt").toPoint();
      canvas->setProperty("bangInk",QVariant());
      return canvas->property("bangStyle").toJsonObject();
    };
    return r;
  }
  QJsonObject fieldHint(const ocr::Line& line) const {
    const auto& b = line.box;
    QJsonObject hint;
    double best=0;
    const QRectF box(b.x,b.y,b.width,b.height);
    for (const auto& candidate:hints) {
      const auto f=candidate.toObject();
      const QRectF trained(f["x"].toDouble(),f["y"].toDouble(),f["w"].toDouble(),f["h"].toDouble());
      const auto match=trained.intersected(box);
      const double score=match.width()*match.height()/std::max(1.,std::max(trained.width()*trained.height(),box.width()*box.height()));
      if (score>.35 && (score>best || (hint.contains("visionSize") && !f.contains("visionSize") && score>.80))) { hint=f;best=score; }
    }
    if (!hint.contains("defaultAlign") && amount_pattern().match(QString::fromStdString(line.text)).hasMatch()) {
      if (std::abs(box.center().x()-pixels_.width()*.5)<pixels_.width()*.07) hint["defaultAlign"]="center";
      else if (box.right()>pixels_.width()*.88 && box.center().x()>pixels_.width()*.65) hint["defaultAlign"]="right";
    }
    if(!hint.contains("system") && !hints.isEmpty()) {
      hint["system"]=hints.first().toObject()["system"];hint["app"]=hints.first().toObject()["app"];
    }
    if(hint["system"].toString().isEmpty()){
      const auto w=pixels_.width(),h=pixels_.height();
      const bool iphone=(w==1170&&h==2532)||(w==1179&&h==2556)||(w==1206&&h==2622)||(w==1290&&h==2796)||(w==1320&&h==2868)||(w==1284&&h==2778)||(w==1125&&h==2436)||(w==828&&h==1792);
      if(iphone)hint["system"]="iOS";
    }
    if(hint["app"].toString().isEmpty())for(const auto& line:fields.lines){
      const auto t=QString::fromStdString(line.text);
      if(t.contains(QStringLiteral("微信")) || t.contains(QStringLiteral("扫二维码付款")) || t.contains(QStringLiteral("财付通")) ||
         t.contains(QStringLiteral("零钱充值")) || t.contains(QStringLiteral("每月支出对比"))){hint["app"]=QStringLiteral("微信");break;}
    }
    if (hint["app"].toString().isEmpty()) {
      for (const auto& candidate : fields.lines) {
        const auto text = QString::fromStdString(candidate.text);
        if (text.contains(QStringLiteral("我的消费图鉴")) || text.contains(QStringLiteral("余额明细详情"))) {
          hint["app"] = QStringLiteral("支付宝");
          break;
        }
      }
    }
    if (hint["app"].toString().contains(QStringLiteral("支付宝")) &&
        QString::fromStdString(line.text).contains(QRegularExpression("[0-9]"))) {
      for (const auto& candidate : fields.lines) {
        if (!QString::fromStdString(candidate.text).simplified().remove(' ').contains(QStringLiteral("创建时间"))) continue;
        const auto& label = candidate.box;
        if (box.right() >= label.x && std::abs(box.center().y() - (label.y + label.height / 2)) <=
            std::max(box.height(), double(label.height)) / 2) {
          hint["creationTime"] = true;
          break;
        }
      }
    }
    if(hint["app"].toString().isEmpty())hint["app"]=contextApp;
    if(hint["system"].toString().isEmpty())hint["system"]=contextSystem;
    const auto key=sourceKey(line);
    hint["sourceKey"]=key;
    if(orderDate.contains(key))hint["orderFor"]=orderDate.value(key);
    return hint;
  }
  CanvasWidget* canvas_;
  QImage previewInk;
  QPoint previewAt;
  QImage pixels_;
  RecognizedFieldEdit edit_;
  std::function<void(QRect)> avatar_;
  QPointF origin_,axis_;
};
}
QJsonArray assistant_recognized_fields(CanvasWidget* canvas) {
  QJsonArray rows;
  auto* g=dynamic_cast<FieldGuides*>(canvas->findChild<QWidget*>("ultimateBigBangGuides"));
  if(g) for(const auto& l:g->fields.lines) rows.append(QJsonObject{{"key",FieldGuides::sourceKey(l)},
    {"value",QString::fromStdString(l.text)},{"x",l.box.x},{"y",l.box.y}});
  return rows;
}
bool pick_assistant_field(CanvasWidget* canvas,const QString& key) {
  auto* g=dynamic_cast<FieldGuides*>(canvas->findChild<QWidget*>("ultimateBigBangGuides"));
  if(g) for(const auto& l:g->fields.lines) if(FieldGuides::sourceKey(l)==key)
    return g->press(canvas->widget_position_f({l.box.x+l.box.width/2,l.box.y+l.box.height/2}));
  return false;
}
bool press_bigbang_field(CanvasWidget* canvas, QPointF position, bool edit) {
  auto* guides = dynamic_cast<FieldGuides*>(canvas->findChild<QWidget*>("ultimateBigBangGuides", Qt::FindDirectChildrenOnly));
  return guides && guides->press(position, edit);
}
void scan_editable_fields(CanvasWidget* canvas,QImage image,const QString& path,RecognizedFieldEdit edit,
                          std::function<void(QString)> status, std::function<void(QRect)> avatar, ReviewReady ready,std::function<void(int)> toggle) {
  if (auto* prior=canvas->findChild<QWidget*>("ultimateBigBangGuides")) delete prior;
  auto* guides=new FieldGuides(canvas,image,std::move(edit),std::move(avatar));
  guides->toggle=std::move(toggle);
  const bool limited=ready && canvas->has_selection();
  const QRect region=limited?canvas->selected_document_rect().value_or(QRect()).intersected(image.rect()):image.rect();
  // Vision drops alpha on some inputs. Flatten the recognition copy only,
  // keeping original pixels for document comparison and editing.
  auto onPaper=[](const QImage& src){
    if(!src.hasAlphaChannel())return src;
    QImage paper(src.size(),QImage::Format_RGB32);
    paper.fill(Qt::white); // color-literal-ok: OCR paper
    QPainter p(&paper);
    p.drawImage(0,0,src);
    p.end();
    return paper;
  };
  QImage crop;
  if(limited && !region.isEmpty()){
    crop=onPaper(image.copy(region)).convertToFormat(QImage::Format_RGB32);
    const auto mask=canvas->selection_coverage_buffer(region);
    if(!mask.empty()){
      for(int y=0;y<region.height();++y){
        auto* dst=reinterpret_cast<QRgb*>(crop.scanLine(y));
        for(int x=0;x<region.width();++x)if(!mask.row(y)[x])dst[x]=qRgb(255,255,255);
      }
    }
  }
  struct Scan { ocr::Result subset,result; QString error; QJsonArray hints; QRect avatar; };
  auto scan=std::make_shared<Scan>();
#ifndef Q_OS_MACOS
  auto choice=resolve_ocr_choice({}, {}, &scan->error);
  if (!choice.engine) { status(scan->error); delete guides; return; }
#endif
#ifdef Q_OS_MACOS
  const auto recognize=quick_recognizer(canvas);
#endif
  status(message("Recognizing editable text…","正在识别可编辑文字…"));
  auto* worker=QThread::create([=] {
    try {
      scan->avatar=bigbang_avatar(image);
#ifdef Q_OS_MACOS
      scan->result=recognize(image,&scan->error,scan->hints);
      if(!crop.isNull()){
        scan->hints=QJsonArray{};
        scan->error.clear();
        scan->subset=recognition_in_document(stationFields(crop,&scan->error,scan->hints,region.topLeft()),region.topLeft());
      }
#else
      ocr::Cancel cancel;
      scan->result=recognize_on_worker(choice.engine,choice.language,image,cancel,[]{});
      if(!crop.isNull())scan->subset=recognition_in_document(recognize_on_worker(choice.engine,choice.language,crop,cancel,[]{}),region.topLeft());
#endif
      QFile profiles(":/patchy/training/fields.json");
      QFile original(path);
      if (!path.isEmpty() && original.open(QIODevice::ReadOnly) && original.size()<64*1024*1024) {
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (hash.addData(&original)) {
          const auto key=QString::fromLatin1(hash.result().toHex());
          QFile imported(quickTrainingFile());
          for(auto *source:{&imported,&profiles}) if(source->open(QIODevice::ReadOnly)){
            const auto rows=QJsonDocument::fromJson(source->readAll()).object().value(key).toArray();
            for(const auto& row:rows)scan->hints.append(row);
          }
        }
      }

    } catch (const std::exception& ex) { scan->error=QString::fromUtf8(ex.what()); }
  });
  QObject::connect(worker,&QThread::finished,guides,[=] {
    guides->fields=std::move(scan->result);
    guides->hints=std::move(scan->hints);
    if(!guides->fields.lines.empty()){
      auto meta=guides->fieldHint(guides->fields.lines.front());
      guides->contextApp=meta["app"].toString();
      guides->contextSystem=meta["system"].toString();
      for(const auto& line:guides->fields.lines){
        const auto label=QString::fromStdString(line.text);
        if(label.contains("通话记录")||label.contains("通话详情"))guides->contextApp="通话记录";
        if(label.contains("账单详情"))guides->contextApp="账单详情";
      }
    }
    if(limited)guides->fields=std::move(scan->subset);
    if(!scan->error.isEmpty())guides->fields.lines.clear();
    if (scan->error.isEmpty() && !guides->fields.lines.empty()) guides->reveal(region,false);
    if(!limited)guides->avatarBox=scan->avatar;
    guides->linkDates();
    guides->update();
    if(ready)ready(guides->review(limited));
    if (!scan->error.isEmpty()) status(scan->error);
    else if (guides->fields.lines.empty()) status(message("No text found","没有识别到文字"));
    else if(ready)status(message("%1 suggestions · select text to create layers","%1 项建议 · 点选文字后生成图层").arg(guides->fields.lines.size()));
    else status(message("%1 fields · double-click underlined text to edit","识别到 %1 处文字 · 双击浅绿色下划线编辑").arg(guides->fields.lines.size()));
  });
  QObject::connect(worker,&QThread::finished,worker,&QObject::deleteLater);
  worker->start();
}
}
