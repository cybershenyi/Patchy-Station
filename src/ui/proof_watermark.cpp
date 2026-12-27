#include "ui/studio_controls.hpp"
#include "ui/proof_watermark.hpp"
#include "core/document.hpp"
#include "ui/app_settings.hpp"
#include "ui/image_document_io.hpp"
#include <QBuffer>
#include <QComboBox>
#include <QListWidget>
#include <QToolButton>
#include <QCheckBox>
#include <QScrollArea>
#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QImageReader>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSaveFile>
#include <QScreen>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace patchy::ui {
namespace {
struct Design {
  const char *id;
  const char *name;
  const char *chinese_name;
  const char *title;
  const char *line;
  const char *english_title;
  const char *english_line;
};
const Design designs[] = {
    {"review", QT_TRANSLATE_NOOP("QObject", "Original proof strip"), "原版审稿条",
     "定稿去水印", "", "WATERMARK REMOVED ON APPROVAL", ""},
    {"type", QT_TRANSLATE_NOOP("QObject", "Minimal type"), "极简文字",
     "水印", "", "WATERMARK", ""},
    {"moon", QT_TRANSLATE_NOOP("QObject", "Moon and stars"), "月亮与星星",
     "审稿样片", "仅供确认 · 定稿后去水印", "PROOF COPY", "FOR REVIEW ONLY"},
    {"wave", QT_TRANSLATE_NOOP("QObject", "Ripple lines"), "水波线条",
     "定稿后去水印", "CLIENT PROOF", "WATERMARK REMOVED ON APPROVAL", "CLIENT PROOF"},
    {"ticket", QT_TRANSLATE_NOOP("QObject", "Delivery ticket"), "交付票据",
     "定稿结账后发原图", "", "ORIGINAL DELIVERED AFTER PAYMENT", ""},
    {"frame", QT_TRANSLATE_NOOP("QObject", "Crop marks"), "裁切标记",
     "客户审阅稿", "请确认版式与文案 · 定稿后交付原图", "CLIENT PROOF", "PLEASE CONFIRM LAYOUT AND COPY"},
    {"orbit", QT_TRANSLATE_NOOP("QObject", "Orbital seal"), "轨道印记",
     "仅供预览", "REVIEW EDITION", "PREVIEW ONLY", "REVIEW EDITION"},
    {"corner", QT_TRANSLATE_NOOP("QObject", "Teaching sample"), "教学样本",
     "无效样本", "仅作为教学模拟", "INVALID SAMPLE", "FOR TRAINING ONLY"}};

QString preset_title(const Design& design, bool english) {
  return QString::fromUtf8(english ? design.english_title : design.title);
}

QString preset_line(const Design& design, bool english) {
  return QString::fromUtf8(english ? design.english_line : design.line);
}

const QColor inks[] = {Qt::black, QColor("#16784f"), QColor("#2664bb"), QColor("#c83b32"), Qt::white};  // color-literal-ok: User-selectable inks in the exported watermark.
int design_inks(const QString& id) {
  if(id=="ticket" || id=="review") return 8;
  if(id=="moon" || id=="orbit") return 4;
  if(id=="wave") return 2;
  return 1;
}
QString asset_dir() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
      .filePath("proof-watermarks");
}
const Design &style(const QString &key) {
  for (const auto &d : designs)
    if (key == QLatin1String(d.id))
      return d;
  return designs[1];
}
void star(QPainter &p, QPointF c, double r) {
  QPainterPath path;
  path.moveTo(c.x(), c.y() - r);
  path.quadTo(c, c + QPointF(r, 0));
  path.quadTo(c, c + QPointF(0, r));
  path.quadTo(c, c - QPointF(r, 0));
  path.quadTo(c, c - QPointF(0, r));
  p.fillPath(path, p.pen().color());
}
class Sample final : public QWidget {
public:
  ProofWatermark mark;
  QImage tile;
  explicit Sample(QWidget* parent) : QWidget(parent) {
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    setMinimumSize(240,160);
  }
  int heightForWidth(int width) const override { return width * 2 / 3; }
  QSize sizeHint() const override { return {540,360}; }
  void resizeEvent(QResizeEvent* event) override {
    QWidget::resizeEvent(event);
    const auto desired=heightForWidth(width());
    if (minimumHeight()!=desired) setMinimumHeight(desired);
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    static const QImage beach(":/patchy/proofs/beach.jpg");
    const QSize fit = QSize(3*1000,2*1000).scaled(size(),Qt::KeepAspectRatio);
    const QRect target(QPoint((width()-fit.width())/2,(height()-fit.height())/2),fit);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(target,beach);
    p.setClipRect(target);
    p.translate(target.topLeft());
    draw_proof_watermark(p, fit, mark, tile);
  }
};
} // namespace
QJsonObject ProofWatermark::json() const {
  return {{"on", enabled},  {"design", design}, {"text", text},
          {"scale", scale}, {"angle", angle},   {"opacity", opacity}, {"inks", inks}, {"corner",corner}, {"englishPreset", english_preset}};
}
ProofWatermark ProofWatermark::from_json(const QJsonObject &v) {
  return {v.value("on").toBool(),
          v.value("design").toString("review"),
          v.value("text").toString(),
          std::clamp(v.value("scale").toInt(100), 10, 400),
          std::clamp(v.value("angle").toInt(-30), -180, 180),
          std::clamp(v.value("opacity").toInt(30), 0, 100), std::clamp(v.value("inks").toInt(v.isEmpty()?1:design_inks(v.value("design").toString())),1,31), std::clamp(v.value("corner").toInt(3),0,3),
          v.value("englishPreset").toBool()};
}
static QImage base_tile(const ProofWatermark &m) {
  if (m.design.startsWith("image:")) {
    const auto id = m.design.mid(6);
    if (id.size() != 64 || id.contains('/') || id.contains('\\'))
      return {};
    return QImage(QDir(asset_dir()).filePath(id + ".png"));
  }
  if (m.design == "review" && !m.english_preset)
    return QImage(":/patchy/proofs/review.png");
  const auto &d = style(m.design);
  QImage image(540, 170, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  QPainter p(&image);
  p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
  const QColor ink = m.design == "ticket" ? QColor("#a83d32")  // color-literal-ok: Ticket design ink.
                     : m.design == "moon" ? QColor("#8066a2")  // color-literal-ok: Moon design ink.
                     : m.design == "wave" ? QColor("#326e7c")  // color-literal-ok: Wave design ink.
                                          : QColor("#656978");  // color-literal-ok: Default proof ink.
  p.setPen(QPen(ink, 2));
  if (m.design == "corner") {
    const auto title = m.text.isEmpty() ? preset_title(d, m.english_preset) : m.text;
    QFont face = p.font();
    face.setWeight(QFont::Black);
    face.setPixelSize(59);
    const auto align = m.corner % 2 ? Qt::AlignRight : Qt::AlignLeft;
    while (face.pixelSize() > 8 && QFontMetrics(face).horizontalAdvance(title) > 528)
      face.setPixelSize(face.pixelSize() - 1);
    p.setFont(face);
    p.drawText(QRect(6, 13, 528, 77), align | Qt::AlignVCenter,
               QFontMetrics(face).elidedText(title, Qt::ElideRight, 528));
    face.setWeight(QFont::DemiBold);
    face.setPixelSize(35);
    p.setFont(face);
    p.drawText(QRect(6, 90, 528, 55), align | Qt::AlignVCenter, preset_line(d, m.english_preset));
    return image;
  }
  QRect box(42, 28, 455, 72);
  if (m.design == "moon") {
    QPainterPath disc, cut;
    disc.addEllipse(24, 37, 54, 54);
    cut.addEllipse(44, 24, 54, 54);
    p.fillPath(disc.subtracted(cut), ink);
    star(p, {90, 41}, 13);
    star(p, {465, 85}, 10);
    box.adjust(55, 0, -20, 0);
  } else if (m.design == "wave") {
    for (int j = 0; j < 3; ++j) {
      QPainterPath wave;
      for (int x = 26; x <= 513; ++x) {
        const double y = 136 + j * 6 + 5 * std::sin(x * .054);
        if (x == 26)
          wave.moveTo(x, y);
        else
          wave.lineTo(x, y);
      }
      p.drawPath(wave);
    }
  } else if (m.design == "ticket") {
    p.drawRoundedRect(QRectF(15, 17, 508, 126), 12, 12);
    p.setPen(QPen(ink, 2, Qt::DashLine));
    p.drawLine(105, 18, 105, 142);
    p.setPen(QPen(ink, 2));
    QFont tag = p.font();
    tag.setPixelSize(16);
    tag.setBold(true);
    p.setFont(tag);
    p.drawText(QRect(16, 30, 90, 95), Qt::AlignCenter, "PROOF");
    box.adjust(77, 0, 0, 0);
  } else if (m.design == "frame") {
    for (int x : {22, 515})
      for (int y : {20, 145}) {
        p.drawLine(x, y, x + (x == 22 ? 32 : -32), y);
        p.drawLine(x, y, x, y + (y == 20 ? 20 : -20));
      }
  } else if (m.design == "orbit") {
    p.drawEllipse(QRectF(21, 35, 88, 70));
    p.drawEllipse(QRectF(12, 56, 106, 29));
    star(p, {89, 42}, 12);
    box.adjust(78, 0, 0, 0);
  }
  QFont font;
  font.setPixelSize(m.design == "type" ? 58 : 43);
  font.setBold(true);
  const QString title = m.text.isEmpty() ? preset_title(d, m.english_preset) : m.text;
  while (font.pixelSize() > 8 &&
         QFontMetrics(font).horizontalAdvance(title) > box.width())
    font.setPixelSize(font.pixelSize() - 1);
  p.setFont(font);
  if (m.design == "type")
    box.setHeight(112);
  p.drawText(box, Qt::AlignCenter,
             QFontMetrics(font).elidedText(title, Qt::ElideRight, box.width()));
  font.setPixelSize(18);
  font.setBold(false);
  font.setLetterSpacing(QFont::AbsoluteSpacing, 2);
  p.setFont(font);
  p.drawText(QRect(box.x(), 99, box.width(), 28), Qt::AlignCenter,
             preset_line(d, m.english_preset));
  return image;
}
QImage proof_watermark_tile(const ProofWatermark& m) {
  auto tile=base_tile(m).convertToFormat(QImage::Format_ARGB32_Premultiplied);
  if(tile.isNull())return {};
  QList<QColor> selected;
  for(int i=0;i<5;++i) if(m.inks & (1<<i)) selected<<inks[i];
  if(selected.isEmpty())selected<<Qt::black;  // color-literal-ok: Default black ink when no user colors are selected.
  const int n=m.design=="corner" ? 1 : selected.size();
  const bool corner=m.design=="corner";
  QImage result(tile.width(),tile.height()*(corner?1:n),QImage::Format_ARGB32_Premultiplied);
  result.fill(Qt::transparent);QPainter painter(&result);
  for(int i=0;i<n;++i) {
    auto colored=tile.copy();QPainter tint(&colored);
    tint.setCompositionMode(QPainter::CompositionMode_SourceIn);tint.fillRect(colored.rect(),selected[i]);tint.end();
    painter.save();
    if(corner)painter.setClipRect(i*tile.width()/n,0,(i+1)*tile.width()/n-i*tile.width()/n,tile.height());
    painter.drawImage(0,corner?0:i*tile.height(),colored);painter.restore();
  }
  return result;
}
void draw_proof_watermark(QPainter &p, QSize size, const ProofWatermark &m,
                          const QImage &tile) {
  if (!m.enabled || tile.isNull() || size.isEmpty() || !m.opacity)
    return;
  const double factor = std::max(1, std::min(size.width(), size.height())) *
                        .42 * m.scale / 100.0 / tile.width();
  if(m.design=="corner") {
    const double margin=std::max(2.,std::min(size.width(),size.height())*.012);
    const QSizeF stamp=QSizeF(tile.size())*std::min({factor,std::max(1.,size.width()-2*margin)/tile.width(),std::max(1.,size.height()-2*margin)/tile.height()});
    p.save();p.setRenderHint(QPainter::SmoothPixmapTransform);p.setOpacity(m.opacity/100.);
    p.drawImage(QRectF({m.corner%2?size.width()-margin-stamp.width():margin,
                       m.corner/2?size.height()-margin-stamp.height():margin},stamp),tile);
    p.restore();return;
  }
  QBrush brush(tile);
  QTransform matrix;
  matrix.translate(size.width() * .5, size.height() * .5);
  matrix.rotate(m.angle);
  matrix.scale(factor, factor);
  matrix.translate(-tile.width() * .5, -tile.height() * .5);
  brush.setTransform(matrix);
  p.save();
  p.setOpacity(m.opacity / 100.);
  p.setRenderHint(QPainter::SmoothPixmapTransform);
  p.fillRect(QRect(QPoint(), size), brush);
  p.restore();
}
void add_proof_watermark(Document &doc, const ProofWatermark &m,
                         const QImage &tile, bool animated) {
  if (!m.enabled)
    return;
  if (tile.isNull())
    throw std::runtime_error("Watermark image is unavailable");
  QImage overlay(doc.width(), doc.height(),
                 QImage::Format_ARGB32_Premultiplied);
  if (overlay.isNull())
    throw std::bad_alloc();
  overlay.fill(Qt::transparent);
  {
    QPainter p(&overlay);
    draw_proof_watermark(p, overlay.size(), m, tile);
  }
  doc.add_pixel_layer(animated ? "all" : "Watermark",
                      pixels_from_image_rgba(overlay));
}
ProofWatermarks &ProofWatermarks::instance() {
  static ProofWatermarks store;
  return store;
}
ProofWatermarks::ProofWatermarks() {
  current_ = ProofWatermark::from_json(
      QJsonDocument::fromJson(
          app_settings().value("exportProof/default").toByteArray())
          .object());
  current_.enabled = false;
  tile_ = proof_watermark_tile(current_);
}
void ProofWatermarks::apply(ProofWatermark mark) {
  if (mark == current_)
    return;
  if (mark.text != current_.text || mark.design != current_.design || mark.inks != current_.inks ||
      mark.english_preset != current_.english_preset)
    tile_ = proof_watermark_tile(mark);
  current_ = mark;
  app_settings().setValue(
      "exportProof/default",
      QJsonDocument(mark.json()).toJson(QJsonDocument::Compact));
  emit changed();
}
bool edit_proof_watermark(QWidget *parent, ProofWatermark &mark) {
  QDialog dialog(parent);
  studio_dialog_title(&dialog);
  dialog.setWindowTitle(QObject::tr("Watermark settings"));
  auto *root = new QVBoxLayout(&dialog);
  auto *scroll = new QScrollArea(&dialog);scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
  auto *content=new QWidget;auto* layout=new QVBoxLayout(content);layout->setContentsMargins(0,0,4,0);
  scroll->setWidget(content);root->addWidget(scroll,1);
  auto *sample = new Sample(&dialog);
  sample->setObjectName("watermarkPhotoPreview");
  layout->addWidget(sample);
  auto *form = new QFormLayout;
  layout->addLayout(form);
  auto *templates = new QComboBox;
  templates->setParent(&dialog); templates->hide();
  auto* gallery=new QListWidget(&dialog);gallery->setViewMode(QListView::IconMode);
  gallery->setMovement(QListView::Static);gallery->setResizeMode(QListView::Adjust);gallery->setWrapping(true);
  gallery->setSpacing(2);gallery->setIconSize(QSize(90,27));gallery->setGridSize(QSize(110,52));
  gallery->setFixedHeight(116);gallery->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* preset_language = new QPushButton;
  preset_language->setObjectName(QStringLiteral("proofPresetLanguage"));
  form->addRow(QObject::tr("Template"), preset_language);
  form->addRow(gallery);
  const auto update_language_button = [&](bool english) {
    preset_language->setText(english ? QStringLiteral("简体中文") : QStringLiteral("English"));
  };
  bool english_presets = app_settings().value("exportProof/englishPresets", mark.english_preset).toBool();
  update_language_button(english_presets);
  for (const auto &d : designs) {
    ProofWatermark preset;
    preset.design = d.id; preset.inks=design_inks(preset.design);
    preset.english_preset = english_presets;
    templates->addItem(english_presets ? QString::fromUtf8(d.name) : QString::fromUtf8(d.chinese_name),
                       preset.json().toVariantMap());
  }
  auto saved = app_settings().value("exportProof/templates").toMap();
  for (auto it = saved.begin(); it != saved.end(); ++it)
    templates->addItem(it.key(), it.value());
  auto *title = new QLineEdit;
  title->setMaxLength(96);
  form->addRow(QObject::tr("Watermark text:"), title);
  const auto spin = [&](const QString &label, int low, int high,
                        const QString &suffix) {
    auto *s = new QSpinBox;
    s->setRange(low, high);
    s->setSuffix(suffix);
    form->addRow(label, s);
    return s;
  };
  auto *scale = spin(QObject::tr("Scale"), 10, 400, "%");
  auto *angle = spin(QObject::tr("Rotation"), -180, 180, "°");
  auto *opacity = spin(QObject::tr("Opacity"), 0, 100, "%");
  QList<QPushButton*> presetButtons;
  const auto shortcuts=[&](QSpinBox* spin,std::initializer_list<int> values){
    auto* row=new QHBoxLayout;
    for(int value:values) {
      auto* button=new QPushButton(QString::number(value)+spin->suffix());
      button->setAutoDefault(false);button->setCheckable(true);button->setMinimumWidth(43);
      button->setProperty("presetValue",value);button->setProperty("isAngle",spin==angle);presetButtons<<button;
      button->setChecked(spin->value()==value);
      QObject::connect(spin,&QSpinBox::valueChanged,button,[button,value](int current){button->setChecked(current==value);});
      row->addWidget(button);QObject::connect(button,&QPushButton::clicked,&dialog,[spin,value,button]{spin->setValue(value);button->setChecked(true);});
    }
    row->addStretch();
    int index;QFormLayout::ItemRole role;form->getWidgetPosition(spin,&index,&role);
    form->insertRow(index+1,QString(),row);
  };
  shortcuts(angle,{0,-30,-45,-60});shortcuts(opacity,{10,20,30,40,60});
  auto* colors=new QHBoxLayout;QList<QToolButton*> inkButtons;
  const QStringList labels{QObject::tr("Black"),QObject::tr("Green"),QObject::tr("Blue"),QObject::tr("Red"),QObject::tr("White")};
  for(int i=0;i<5;++i) {
    auto* b=new QToolButton;b->setCheckable(true);b->setToolTip(labels[i]);b->setAccessibleName(labels[i]);
    QPixmap sw(18,18);sw.fill(inks[i]);b->setIcon(QIcon(sw));colors->addWidget(b);inkButtons<<b;
  }
  colors->addStretch();form->addRow(QObject::tr("Color"),colors);
  auto* corner=new QComboBox;corner->addItems({QObject::tr("Top left"),QObject::tr("Top right"),QObject::tr("Bottom left"),QObject::tr("Bottom right")});
  form->addRow(QObject::tr("Position"),corner);
  auto* reset=new QPushButton(QObject::tr("Reset"));
  auto *actions = new QHBoxLayout;
  layout->addLayout(actions);
  auto *import = new QPushButton(QObject::tr("Import image"));
  auto *save = new QPushButton(QObject::tr("Save template"));
  actions->addWidget(import);
  actions->addWidget(save);actions->addWidget(reset);
  auto *buttons =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  root->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog,
                   &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog,
                   &QDialog::reject);
  ProofWatermark draft = mark;
  const auto refresh = [&] {
    int mask=0;
    for(int i=0;i<inkButtons.size();++i) if(inkButtons[i]->isChecked())mask|=1<<i;
    if(!mask){QSignalBlocker block(inkButtons[0]);inkButtons[0]->setChecked(true);mask=1;}
    draft.inks=mask;draft.corner=corner->currentIndex();
    draft.scale = scale->value();
    draft.angle = angle->value();
    draft.opacity = opacity->value();
    draft.text = title->isEnabled() ? title->text() : QString();
    const bool reload = sample->tile.isNull() ||
                        draft.design != sample->mark.design ||
                        draft.text != sample->mark.text || draft.english_preset != sample->mark.english_preset || draft.inks!=sample->mark.inks || draft.corner!=sample->mark.corner;
    sample->mark = draft;
    sample->mark.enabled = true;
    if (reload)
      sample->tile = proof_watermark_tile(draft);
    sample->update();
    buttons->button(QDialogButtonBox::Ok)->setEnabled(!sample->tile.isNull());
  };
  const auto show = [&](ProofWatermark p) {
    QSignalBlocker a(title), b(scale), c(angle), e(opacity);
    if (p.design=="corner") p.inks &= -p.inks;
    draft = p;
    for(int i=0;i<inkButtons.size();++i) {QSignalBlocker block(inkButtons[i]);inkButtons[i]->setChecked(p.inks & (1<<i));}
    QSignalBlocker blocked(corner);corner->setCurrentIndex(p.corner);
    form->setRowVisible(corner,p.design=="corner");angle->setEnabled(p.design!="corner");
    const bool editable =
        p.design != "review" && !p.design.startsWith("image:");
    title->setEnabled(editable);
    title->setText(p.text);
    title->setPlaceholderText(
        editable ? preset_title(style(p.design), p.english_preset) : QString());
    scale->setValue(p.scale);
    angle->setValue(p.angle);
    opacity->setValue(p.opacity);
    for(auto* button:presetButtons) {
      auto* field=button->property("isAngle").toBool()?angle:opacity;
      button->setEnabled(field->isEnabled());
      button->setChecked(field->value()==button->property("presetValue").toInt());
    }
    refresh();
  };
  const auto populate=[&] {
    QSignalBlocker block(gallery);gallery->clear();
    for(int i=0;i<templates->count();++i) {
      auto m=ProofWatermark::from_json(QJsonObject::fromVariantMap(templates->itemData(i).toMap()));
      QPixmap thumb(90,27);thumb.fill(QColor("#d7d5cf"));QPainter p(&thumb);  // color-literal-ok: Sample paper behind the template artwork.
      p.setRenderHint(QPainter::SmoothPixmapTransform);p.drawImage(thumb.rect(),proof_watermark_tile(m));p.end();
      auto* item=new QListWidgetItem(QIcon(thumb),templates->itemText(i),gallery);
      item->setToolTip(templates->itemText(i));
    }
  };
  populate();
  QObject::connect(gallery,&QListWidget::currentRowChanged,templates,&QComboBox::setCurrentIndex);
  QObject::connect(templates,&QComboBox::currentIndexChanged,gallery,qOverload<int>(&QListWidget::setCurrentRow));
  QObject::connect(reset,&QPushButton::clicked,&dialog,[&] {
    const auto i=templates->currentIndex();
    if(i>=0)show(ProofWatermark::from_json(QJsonObject::fromVariantMap(templates->itemData(i).toMap())));
  });
  QObject::connect(corner,&QComboBox::currentIndexChanged,&dialog,refresh);
  for(auto* b:inkButtons)QObject::connect(b,&QToolButton::clicked,&dialog,[&,b] {
    if (draft.design=="corner") for(auto* candidate:inkButtons) candidate->setChecked(candidate==b);
    refresh();
  });
  const auto selectedPreset = app_settings().value("exportProof/selectedPreset").toString();
  int index = -1;
  for (int i = 0; i < templates->count(); ++i) {
    const auto p = ProofWatermark::from_json(
        QJsonObject::fromVariantMap(templates->itemData(i).toMap()));
    const auto key = i < static_cast<int>(std::size(designs)) ? "style:" + p.design : "template:" + templates->itemText(i);
    if (p.design == mark.design && key == selectedPreset) { index = i; break; }
    if (p.design == mark.design && (index < 0 || p.text == mark.text))
      index = i;
  }
  templates->setCurrentIndex(index);
  gallery->setCurrentRow(index);show(mark);
  QObject::connect(
      templates, &QComboBox::currentIndexChanged, &dialog, [&](int i) {
        if (i >= 0)
          show(ProofWatermark::from_json(
              QJsonObject::fromVariantMap(templates->itemData(i).toMap())));
      });
  QObject::connect(preset_language, &QPushButton::clicked, &dialog, [&] {
    english_presets = !english_presets;
    update_language_button(english_presets);
    const int selected = templates->currentIndex();
    for (int i = 0; i < static_cast<int>(std::size(designs)); ++i) {
      const auto& design = designs[i];
      auto preset = ProofWatermark::from_json(QJsonObject::fromVariantMap(templates->itemData(i).toMap()));
      preset.english_preset = english_presets;
      templates->setItemData(i, preset.json().toVariantMap());
      templates->setItemText(i, english_presets ? QString::fromUtf8(design.name) : QString::fromUtf8(design.chinese_name));
    }
    populate();
    const QSignalBlocker block(gallery);
    gallery->setCurrentRow(selected);
    if (selected >= 0 && selected < static_cast<int>(std::size(designs))) {
      draft.english_preset = english_presets;
      title->setPlaceholderText(title->isEnabled() ? preset_title(style(draft.design), english_presets) : QString());
      refresh();
    }
  });
  for (auto *s : {scale, angle, opacity})
    QObject::connect(s, &QSpinBox::valueChanged, &dialog, refresh);
  QObject::connect(title, &QLineEdit::textChanged, &dialog, refresh);
  const auto store = [&](const QString &name, ProofWatermark p) {
    saved.insert(name, p.json().toVariantMap());
    app_settings().setValue("exportProof/templates", saved);
    int i = templates->findText(name);
    if (i < static_cast<int>(std::size(designs))) {
      templates->addItem(name, p.json().toVariantMap());
      i = templates->count() - 1;
    } else
      templates->setItemData(i, p.json().toVariantMap());
    populate();templates->setCurrentIndex(i);gallery->setCurrentRow(i);
    show(p);
  };
  QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
    const auto name =
        QInputDialog::getText(&dialog, QObject::tr("Save template"),
                              QObject::tr("Name:"))
            .trimmed();
    if (name.isEmpty())
      return;
    if (templates->findText(name) >= 0) {
      QMessageBox::information(&dialog, dialog.windowTitle(),
                               QObject::tr("Choose a different name."));
      return;
    }
    store(name, draft);
  });
  QObject::connect(import, &QPushButton::clicked, &dialog, [&] {
    const auto path = QFileDialog::getOpenFileName(
        &dialog, QObject::tr("Import image"), {},
        "PNG, JPEG, WebP (*.png *.jpg *.jpeg *.webp)");
    if (path.isEmpty())
      return;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const auto size = reader.size();
    if (size.width() > 2048 || size.height() > 2048)
      reader.setScaledSize(size.scaled(2048, 2048, Qt::KeepAspectRatio));
    const auto image = reader.read();
    if (image.isNull()) {
      QMessageBox::warning(&dialog, dialog.windowTitle(), reader.errorString());
      return;
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "PNG") || !QDir().mkpath(asset_dir())) {
      QMessageBox::warning(&dialog, dialog.windowTitle(),
                           QObject::tr("Could not save watermark image."));
      return;
    }
    const auto id = QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    const auto dest = QDir(asset_dir()).filePath(id + ".png");
    if (!QFileInfo::exists(dest)) {
      QSaveFile out(dest);
      if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() ||
          !out.commit()) {
        QMessageBox::warning(&dialog, dialog.windowTitle(), out.errorString());
        return;
      }
    }
    auto p = draft;
    p.design = "image:" + id;
    p.text.clear();
    const QString stem = QFileInfo(path).completeBaseName();
    QString name = stem;
    for (int n = 2; templates->findText(name) >= 0; ++n)
      name = stem + QStringLiteral(" (%1)").arg(n);
    store(name, p);
  });
  const auto room=parent && parent->screen()?parent->screen()->availableGeometry().size():QSize(800,700);
  dialog.resize(std::min(730,room.width()-24),std::min(875,room.height()-55));
  if (parent && !parent->isWindow() && parent->screen()) {
    const auto bounds = parent->screen()->availableGeometry().adjusted(6,6,-6,-6);
    const auto edge = parent->mapToGlobal(QPoint(parent->width()/2,parent->height()+6));
    dialog.resize(dialog.width(), std::min(dialog.height(), std::max(320, bounds.bottom()-edge.y())));
    dialog.move(std::clamp(edge.x()-dialog.width()/2,bounds.left(),std::max(bounds.left(),bounds.right()-dialog.width())),
                std::clamp(edge.y(),bounds.top(),std::max(bounds.top(),bounds.bottom()-dialog.height())));
  }
  if (dialog.exec() != QDialog::Accepted)
    return false;
  app_settings().setValue("exportProof/selectedPreset", templates->currentIndex() < static_cast<int>(std::size(designs))
                          ? "style:" + draft.design : "template:" + templates->currentText());
  app_settings().setValue("exportProof/englishPresets", english_presets);
  draft.enabled = mark.enabled;
  mark = draft;
  return true;
}
} // namespace patchy::ui
