#include <QInputDialog>
#include "ui/ultimate_big_bang.hpp"
#include "ui/app_settings.hpp"
#include <QDockWidget>
#include "ui/theme_qss.hpp"
#include "ui/theme_palette.hpp"
#include "ui/canvas_widget.hpp"
#include <QGraphicsOpacityEffect>
#include <QFutureWatcher>
#include <QFocusEvent>
#include <QPlainTextEdit>
#include <QPromise>
#include <QThreadPool>
#include "core/document.hpp"
#include <QPainter>
#include <QPainterPath>
#include <QConicalGradient>
#include <QShortcut>
#include <QVariantAnimation>
#include <QStyle>
#include <QStylePainter>
#include <QStyleOptionButton>
#include <cmath>
#include "ui/localization.hpp"
#include <QDrag>
#include <QDragEnterEvent>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QMainWindow>
#include <QMimeData>
#include <QPointer>
#include <QScreen>
#include <QTabWidget>
#include <QResizeEvent>
#include <QToolButton>
#include <QTimer>
#include "ui/ocr_clipboard.hpp"
#include "ui/big_bang_burst.hpp"
#include "ui/section_disclosure.hpp"
#include "ui/ocr_recognition.hpp"
#include "ui/options_flow_layout.hpp"
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QLabel>
#include <QLineF>
#include <algorithm>
#include <QMenu>
#include <QMouseEvent>
#include <QSet>
#include <QScrollBar>
#include <QPushButton>
#include <QScrollArea>
#include <QTextBoundaryFinder>
#include <QThread>
#include <QVBoxLayout>
#include <memory>

namespace patchy::ui {
namespace {
QStringList split_tokens(const QString &text, bool characters) {
#ifdef Q_OS_MACOS
  if (!characters)
    return mac_word_tokens(text);
#endif
  QTextBoundaryFinder boundary(characters ? QTextBoundaryFinder::Grapheme
                                          : QTextBoundaryFinder::Word,
                               text);
  QStringList result;
  qsizetype start = 0;
  for (auto end = boundary.toNextBoundary(); end >= 0;
       end = boundary.toNextBoundary()) {
    result << text.mid(start, end - start);
    start = end;
  }
  return result;
}
// Paint over the live controls so copying and dragging still work during the burst.
// A temporary input-transparent window lets the trails cross the dock frame.
class BurstOverflow final : public QWidget {
public:
  explicit BurstOverflow(QWidget* tiles)
      : QWidget(tiles, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus |
                           Qt::WindowTransparentForInput | Qt::NoDropShadowWindowHint) {
    setObjectName("bigBangBurstOverflow");
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    const auto visible = tiles->visibleRegion().boundingRect();
    const QRect global(tiles->mapToGlobal(visible.topLeft()), visible.size());
    setGeometry(global.adjusted(-global.width() / 2, -global.height() / 2,
                                 global.width() / 2, global.height() / 2)
                    .intersected(tiles->screen()->geometry()));
    field_ = QRectF(global.translated(-geometry().topLeft()));
  }
  void set_progress(qreal progress) {
    progress_ = progress;
    update();
  }
protected:
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    paint_big_bang_burst(painter, field_, progress_, true);
  }
private:
  QRectF field_;
  qreal progress_{};
};

class WordBurst final : public QGraphicsEffect {
 public:
  explicit WordBurst(QWidget* tiles) : tiles_(tiles) {}
  qreal progress{};

 protected:
  void draw(QPainter* painter) override {
    const QRectF field = tiles_->rect();
    if (field.isEmpty()) return;
    QPoint offset;
    const auto pixels = sourcePixmap(Qt::LogicalCoordinates, &offset, QGraphicsEffect::NoPad);
    if (pixels.isNull()) return;
    const auto* cells = tiles_->layout();
    const QPointF center = field.center();
    const qreal front = big_bang_wavefront(progress);
    const auto visible = tiles_->visibleRegion().boundingRect();
    for (int i=0; i<cells->count(); ++i) {
      const QRectF cell = cells->itemAt(i)->geometry();
      if (!cell.intersects(visible)) continue;
      const QPointF delta = cell.center() - center;
      const qreal radius = std::hypot(delta.x()/field.width(), delta.y()/field.height());
      const qreal t = std::clamp((progress - radius*.66 - (i%5)*.011)/.43, 0., 1.);
      if (t<=0.) continue;
      const qreal settle = std::pow(1.-t,3.);
      painter->save();
      painter->setOpacity(t*t*(3.-2.*t));
      painter->translate(cell.center() + QPointF(-delta.x()*.33*settle,(-delta.y()*.33-11)*settle));
      painter->scale(1.-.23*settle,1.-.23*settle);
      painter->translate(-cell.center());
      painter->setClipRect(cell,Qt::IntersectClip);
      painter->drawPixmap(offset,pixels);
      const qreal flash = std::max(0., 1. - std::abs(front - radius*2.) / .27);
      if (flash > 0. && progress < 1.) {
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(QPen(QColor(168,238,255,qRound(200*flash)),1.3));  // color-literal-ok: cyan burst artwork
        painter->setBrush(QColor(50,167,230,qRound(48*flash)));  // color-literal-ok: cyan burst artwork
        painter->drawRoundedRect(cell.adjusted(1.,1.,-1.,-1.),3.,3.);
      }
      painter->restore();
    }

  }

 private:
  QWidget* tiles_;
};
class CopiedTextEdit final : public QPlainTextEdit {
public:
  explicit CopiedTextEdit(std::function<void()> commit) : commit_(std::move(commit)) {}
protected:
  void focusOutEvent(QFocusEvent* event) override {
    QPlainTextEdit::focusOutEvent(event);
    if (event->reason() != Qt::PopupFocusReason) commit_();
  }
  void keyPressEvent(QKeyEvent* event) override {
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
        (event->modifiers() & ~Qt::KeypadModifier) == Qt::ControlModifier) {
      commit_();
      event->accept();
      return;
    }
    QPlainTextEdit::keyPressEvent(event);
  }
private:
  std::function<void()> commit_;
};

class CopyStatus final : public QLabel {
 public:
  CopyStatus() {
    auto* effect = new QGraphicsOpacityEffect(this);
    effect->setOpacity(1.);
    setGraphicsEffect(effect);
    pulse.setDuration(220);
    pulse.setStartValue(.55);
    pulse.setEndValue(1.);
    connect(&pulse,&QVariantAnimation::valueChanged,effect,[effect](const QVariant& v) {
      effect->setOpacity(v.toReal());
    });
  }
  void set_preview(QPlainTextEdit* preview) { preview_ = preview; }
  void set_message(const QString& text) {
    preview_->hide();
    setText(text);
  }
  void copy(const QString& text) {
    if (text.isEmpty()) return;
    preview_->setPlainText(text);
    const int inset = qCeil(2 * preview_->document()->documentMargin()) + 2 * preview_->frameWidth();
    preview_->setFixedHeight(2 * preview_->fontMetrics().lineSpacing() + inset);
    preview_->show();
    publish(text);
  }
  void commit_preview() {
    const auto text = preview_->toPlainText();
    if (text != published_) publish(text);
  }
 private:
  void publish(const QString& text) {
    published_ = text;
    QApplication::clipboard()->setText(text);
    setText(QObject::tr("Copied to clipboard"));
    pulse.stop();
    pulse.start();
  }

  QPlainTextEdit* preview_{};
  QString published_;
  QVariantAnimation pulse;
};
class WordTiles final : public QWidget {
public:
 explicit WordTiles(CopyStatus* status,QWidget* owner) : owner_(owner), status_(status), flow_(new FlowLayout(this, 4, 5)) {}
 bool restore() {
   if (!owner_ || owner_->property("bigBangSplitSource")!=owner_->property("bigBangLines")) return false;
   const auto saved=owner_->property("bigBangSplitTokens").toStringList();
   if (saved.isEmpty() || saved.size()%2) return false;
   for (int n=0;n<saved.size();n+=2) addCell(saved[n],saved[n+1]);
   return true;
 }
 int count() const { return cells_.size(); }
 // The split already happened in the background. Keep the tiles hidden until
 // the burst starts so the first open reads as an unboxing, not a finished list.
 void arm_reveal() {
   armed_ = true;
   for (auto& cell : cells_) cell.button->hide();
 }
 bool armed_{};
 void reveal() {
   if (!isVisible() || cells_.isEmpty()) return;
   flow_->activate();
   auto* effect = new WordBurst(this);
   overflow_ = new BurstOverflow(this);
   overflow_->show();
   connect(effect, &QObject::destroyed, overflow_, [overflow = overflow_] {
     overflow->hide();
     overflow->deleteLater();
   });
   setGraphicsEffect(effect);
   armed_ = false;
   for (auto& cell : cells_) cell.button->show();
   auto* anim = new QVariantAnimation(this);
   anim->setDuration(830);
   anim->setStartValue(0.);
   anim->setEndValue(1.);
   connect(anim, &QVariantAnimation::valueChanged, effect,
           [effect, overflow = QPointer<BurstOverflow>(overflow_)](const QVariant& value) {
     effect->progress=value.toReal();
     if (overflow) overflow->set_progress(effect->progress);
     effect->update();
   });
   connect(anim, &QVariantAnimation::finished, effect, [this] { finish_burst(); });
   anim->start(QAbstractAnimation::DeleteWhenStopped);
 }
 void finish_burst() {
   if (graphicsEffect()) setGraphicsEffect(nullptr);
 }
 void appendLine(const QString& line) {
   if (!cells_.isEmpty()) pending_ += QLatin1Char('\n');
   for (const auto& token : split_tokens(line, false)) {
     if (token.trimmed().isEmpty()) {
       pending_ += token;
       continue;
     }
     addCell(token, pending_);
     pending_.clear();
   }
 }
private:
 void addCell(const QString& token, const QString& separator) {
   const int index = cells_.size();
   auto* button = new QPushButton(QString(token).replace("&", "&&"), this);
   auto sizePolicy = button->sizePolicy();
   sizePolicy.setRetainSizeWhenHidden(true);
   button->setSizePolicy(sizePolicy);
   button->setCheckable(true);
   button->setProperty("ocrIndex", index);
   cells_.push_back({button, token, separator});
   flow_->addWidget(button);
   if (armed_) button->hide();
   button->installEventFilter(this);
   connect(button, &QPushButton::clicked, this, [this,button] {
     begin(button->property("ocrIndex").toInt());
     copy();
   });
   button->setContextMenuPolicy(Qt::CustomContextMenu);
   connect(button, &QWidget::customContextMenuRequested, this, [this,button](QPoint pos) {
     const auto index = button->property("ocrIndex").toInt();
     const QString word = cells_[index].text;
     if (split_tokens(word, true).size() < 2) return;
     QMenu menu(button);
     auto* split = menu.addAction(QObject::tr("Split and copy"));
     if (menu.exec(button->mapToGlobal(pos)) != split) return;
     auto pieces = split_tokens(word, false);
     if (word == QStringLiteral("有限公司")) pieces = {QStringLiteral("有限"), QStringLiteral("公司")};
     if (pieces.size() <= 1) pieces = split_tokens(word, true);
     const auto previous = cells_;
     while (auto* item = flow_->takeAt(0)) {
       item->widget()->hide();
       item->widget()->deleteLater();
       delete item;
     }
     cells_.clear();
     for (int i=0; i<previous.size(); ++i) {
       if (i != index) addCell(previous[i].text, previous[i].separator);
       else for (int j=0; j<pieces.size(); ++j) addCell(pieces[j], j ? QString() : previous[i].separator);
     }
     QStringList saved;
     for (auto& cell : cells_) { cell.button->show(); saved << cell.text << cell.separator; }
     if (owner_) {
       owner_->setProperty("bigBangSplitSource",owner_->property("bigBangLines"));
       owner_->setProperty("bigBangSplitTokens",saved);
     }
   });
 }

protected:
 void hideEvent(QHideEvent* event) override {
   if (overflow_) overflow_->hide();
   QWidget::hideEvent(event);
 }
 bool eventFilter(QObject* target, QEvent* event) override {
   auto* button = qobject_cast<QPushButton*>(target);
   if (!button) return false;
   if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick) {
     auto* mouse = static_cast<QMouseEvent*>(event);
     if (mouse->button() != Qt::LeftButton) return false;
     retained_selection_ = button->isChecked() ? selected_text() : QString();
     begin(button->property("ocrIndex").toInt());
     hold_.start();
     swept_ = false;
     press_global_ = mouse->globalPosition().toPoint();
     last_point_ = mapFromGlobal(mouse->globalPosition().toPoint());
     drag_ = true;
     button->grabMouse();
     return true;
   }
   if (drag_ && (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonRelease)) {
     auto* mouse = static_cast<QMouseEvent*>(event);
     const auto point = mapFromGlobal(mouse->globalPosition().toPoint());
     if (event->type() == QEvent::MouseMove && !swept_ &&
         (mouse->globalPosition().toPoint() - press_global_).manhattanLength() >= QApplication::startDragDistance()) {
       swept_ = true;
       if (hold_.elapsed() >= 350) {
         drag_ = false;
         button->releaseMouse();
         auto* mime = new QMimeData;
         mime->setText(retained_selection_.isEmpty() ? selected_text() : retained_selection_);
         auto* transfer = new QDrag(qApp);
         transfer->setMimeData(mime);
         transfer->exec(Qt::CopyAction);
         transfer->deleteLater();
         return true;
       }
     }
     const QLineF stroke(last_point_, point);
     const int steps = std::max(1, qCeil(stroke.length() / 4.0));
     for (int i = 1; i <= steps; ++i)
       if (auto* hit = qobject_cast<QPushButton*>(childAt(stroke.pointAt(double(i) / steps).toPoint())))
         hit->setChecked(true);
     last_point_ = point;
     if (event->type() == QEvent::MouseButtonRelease && mouse->button() == Qt::LeftButton) {
       drag_ = false;
       button->releaseMouse();
       copy();
     }
     return true;
   }
   return false;
 }

private:
 struct Cell {
   QPushButton* button;
   QString text, separator;
 };
 QPointer<QWidget> owner_;
 QPointer<BurstOverflow> overflow_;
 QVector<Cell> cells_;
 CopyStatus* status_;
 FlowLayout* flow_;
 QString pending_;
 bool drag_{false};
 QPoint last_point_;
 void begin(int index) {
   for (int i = 0; i < cells_.size(); ++i) cells_[i].button->setChecked(i == index);
 }
 QElapsedTimer hold_;
 QPoint press_global_;
 bool swept_{};
 QString retained_selection_;
 QString selected_text() const {
   QString text;
   for (const auto& cell : cells_)
     if (cell.button->isChecked()) {
       if (!text.isEmpty()) text += cell.separator;
       text += cell.text;
     }
   return text;
 }
 void copy() {
   const auto text = selected_text();
   if (!text.isEmpty()) {
     status_->copy(text);
   }
 }
};
class PhraseChip final : public QPushButton {
public:
  PhraseChip(const QString& phrase, QWidget* parent) : QPushButton(phrase, parent) {
    setAccessibleName(phrase);
    auto policy = sizePolicy();
    policy.setVerticalPolicy(QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
  }

  QSize sizeHint() const override {
    int text_width = 0;
    const auto metrics = fontMetrics();
    for (const auto& line : text().split(u'\n')) {
      text_width = std::max(text_width, metrics.horizontalAdvance(line));
    }
    const int width = std::max(QPushButton::sizeHint().width(), text_width + 24);
    return QSize(width, heightForWidth(width));
  }

  QSize minimumSizeHint() const override { return {36, fontMetrics().height() + 12}; }

  int heightForWidth(int width) const override {
    const auto bounds = fontMetrics().boundingRect(QRect(0, 0, std::max(1, width - 20), 0), wrap_flags, text());
    return std::max(QPushButton::sizeHint().height(), bounds.height() + 16);
  }

protected:
  void paintEvent(QPaintEvent*) override {
    QStylePainter painter(this);
    QStyleOptionButton option;
    initStyleOption(&option);
    option.text.clear();
    painter.drawControl(QStyle::CE_PushButton, option);
    painter.drawItemText(rect().adjusted(10, 7, -10, -7), wrap_flags,
                         palette(), isEnabled(), text(), QPalette::ButtonText);
  }

private:
  static constexpr int wrap_flags = Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWrapAnywhere;
};

class PhraseShelf final : public QWidget {
public:
  explicit PhraseShelf(bool global, CopyStatus* status, QWidget* parent) : QWidget(parent), global_(global), status_(status) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    entry_ = new QLineEdit;
    entry_->setPlaceholderText(QObject::tr("Add a phrase or drop words here"));
    auto* row = new QHBoxLayout;
    add_ = new QPushButton(QObject::tr("Add"));
    row->addWidget(entry_, 1);
    row->addWidget(add_);
    layout->addLayout(row);
    layout->addWidget(&tiles_);
    flow_ = new FlowLayout(&tiles_, 4, 5);
    flow_->set_fit_wrapping_items(true);
    connect(add_, &QPushButton::clicked, this, [this] { if (append(entry_->text())) entry_->clear(); });
    connect(entry_, &QLineEdit::returnPressed, add_, &QPushButton::click);
    entry_->setAcceptDrops(false);
    setAcceptDrops(true);
    refresh();
  }
  void bind(QWidget* owner) {
    if (global_) return;
    owner_ = owner;
    entry_->clear();
    setEnabled(owner);
    refresh();
  }
protected:
  void resizeEvent(QResizeEvent* event) override {
    QWidget::resizeEvent(event);
    if (event->size().width() != event->oldSize().width()) fit_phrases();
  }
  void changeEvent(QEvent* event) override {
    QWidget::changeEvent(event);
    if (event->type()==QEvent::LanguageChange && add_) {
      add_->setText(QObject::tr("Add"));
      entry_->setPlaceholderText(QObject::tr("Add a phrase or drop words here"));
    }
  }
  void dragEnterEvent(QDragEnterEvent* e) override {
    if ((global_ || owner_) && e->mimeData()->hasText()) {
      e->setDropAction(Qt::CopyAction);
      e->accept();
    }
  }
  void dropEvent(QDropEvent* e) override {
    if (append(e->mimeData()->text())) {
      e->setDropAction(Qt::CopyAction);
      e->accept();
    }
  }
private:
  void fit_phrases() {
    const int height = flow_->heightForWidth(std::max(1, width()));
    if (tiles_.minimumHeight() != height) tiles_.setMinimumHeight(height);
  }
  QStringList phrases() const {
    if (global_) return app_settings().value("studio/bigBangPhrases").toStringList();
    return owner_ ? owner_->property("bigBangPhrases").toStringList() : QStringList{};
  }
  void save(const QStringList& values) {
    if (global_) app_settings().setValue("studio/bigBangPhrases", values);
    else if (owner_) owner_->setProperty("bigBangPhrases", values);
    refresh();
  }
  bool append(const QString& text) {
    if (text.trimmed().isEmpty() || !(global_ || owner_)) return false;
    auto values = phrases();
    if (!values.contains(text)) { values.append(text); save(values); }
    return true;
  }
  void refresh() {
    while (auto* item = flow_->takeAt(0)) {
      item->widget()->hide();
      item->widget()->deleteLater();
      delete item;
    }
    for (const auto& text : phrases()) {
      auto* chip = new PhraseChip(text, &tiles_);
      chip->setToolTip(text);
      chip->setFocusPolicy(Qt::NoFocus);
      flow_->addWidget(chip);
      chip->show();
      connect(chip, &QPushButton::clicked, this, [this,text] { status_->copy(text); });
      chip->setContextMenuPolicy(Qt::CustomContextMenu);
      connect(chip, &QWidget::customContextMenuRequested, this, [this, chip, text](QPoint pos) {
        QMenu menu(chip);
        auto* edit=menu.addAction(LocalizationManager::instance().current_language().startsWith("zh") ? QStringLiteral("编辑文本") : QStringLiteral("Edit text"));
        auto* remove=menu.addAction(QObject::tr("Remove"));
        const auto* selected=menu.exec(chip->mapToGlobal(pos));
        if (selected==edit) {
          bool ok=false;
          auto replacement=QInputDialog::getMultiLineText(this,edit->text(),{},text,&ok).trimmed();
          auto values=phrases();
          int index=values.indexOf(text);
          if (ok && index>=0 && !replacement.isEmpty() && replacement!=text) {
            values[index]=replacement;values.removeDuplicates();save(values);
          }
        } else if (selected==remove) {
          auto values = phrases();
          values.removeAll(text);
          save(values);
        }
      });
    }
    tiles_.updateGeometry();
    if (isVisible()) fit_phrases();
  }
  bool global_;
  CopyStatus* status_;
  QPointer<QWidget> owner_;
  QWidget tiles_;
  QLineEdit* entry_{};
  QPushButton* add_{};
  FlowLayout* flow_;
};

// A separate transparent rim keeps recognition visibility and document pixels independent.
class BangModeRim final : public QWidget {
  QTimer pulse;
  QElapsedTimer clock;
  CanvasWidget* canvas;
public:
  explicit BangModeRim(CanvasWidget* owner) : QWidget(owner), canvas(owner) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFocusPolicy(Qt::NoFocus);
    setGeometry(canvas->rect());
    canvas->installEventFilter(this);
    clock.start();
    connect(&pulse, &QTimer::timeout, this, [this] {
      const auto area = canvas->view_content_rect().toAlignedRect();
      update(QRegion(area).subtracted(QRegion(area.adjusted(52, 52, -52, -52))));
    });
    show();
  }
  bool eventFilter(QObject* obj, QEvent* event) override {
    if (obj == canvas && event->type() == QEvent::Resize) setGeometry(canvas->rect());
    return false;
  }
  void showEvent(QShowEvent*) override { clock.restart(); pulse.start(33); }
  void hideEvent(QHideEvent*) override { pulse.stop(); }
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF area = canvas->view_content_rect();
    if (area.width()<16 || area.height()<16) return;
    painter.setClipRect(area);
    const double t = clock.elapsed() / 1000.;
    const double spread = std::sqrt(std::min(1., t / .6)) * std::min(1., std::min(area.width(), area.height()) / 160.);
    QConicalGradient light(area.center(), -36.*t);
    for (int i=0; i<=6; ++i)
      light.setColorAt(i/6., i%2 ? QColor(70,79,255) : QColor(10,215,255));
    const QPointF corners[]{area.topLeft(),area.topRight(),area.bottomRight(),area.bottomLeft()};
    const auto stroke = [&](double distance, double width, double opacity) {
      QPainterPath path;
      for (int i=0;i<=384;++i) {
        const int side=i/96%4;
        const double u=(i%96)/96.;
        const double phase=i*6.283185307179586/384.;
        const double inset=distance*spread*(.78+.26*std::cos(phase*3.-t*1.9)+.15*std::sin(phase*5.+t));
        const auto point=corners[side]*(1.-u)+corners[(side+1)%4]*u;
        const auto delta=area.center()-point;
        const auto pos=point+QPointF(delta.x()*2.*inset/area.width(),delta.y()*2.*inset/area.height());
        if (i==0) path.moveTo(pos); else path.lineTo(pos);
      }
      path.closeSubpath();
      painter.setOpacity(opacity);
      painter.setPen(QPen(QBrush(light),width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
      painter.drawPath(path);
    };
    for (int i=12;i>=1;--i) stroke(0.,i*7.*spread+.1,.012+.15*std::exp(-i*.33));
    stroke(24.,1.,.15);
    stroke(14.,1.3,.24);
    stroke(1.8,2.5,.92);
  }
};

class BigBangDock final : public QDockWidget {
  QPointer<BangModeRim> rim;
  void syncRim() {
    auto* canvas = isVisible() ? dynamic_cast<CanvasWidget*>(current.data()) : nullptr;
    if (rim && rim->parentWidget() != canvas) delete rim.data();
    if (canvas && !rim) rim = new BangModeRim(canvas);
  }
public:
  ~BigBangDock() override { delete rim.data(); }
  void setVisible(bool visible) override {
    if (visible && property("floatOnFirstOpen").toBool()) return;
    QDockWidget::setVisible(visible);
  }

  explicit BigBangDock(QMainWindow* parent) : QDockWidget(QObject::tr("Big Bang"), parent) {
    setObjectName("studio.bigBangDock");
    connect(this, &QDockWidget::visibilityChanged, this, [this] { syncRim(); });
    class FitArea final : public QScrollArea {
      void wheelEvent(QWheelEvent* event) override {
        if (!window()->inherits("QDockWidget")) QScrollArea::wheelEvent(event);
      }
    };
    scroll = new FitArea;
    scroll->setObjectName("bigBangContentScroll");
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    panel = new QWidget;
    panel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* layout = new QVBoxLayout(panel);
    layout->setSizeConstraint(QLayout::SetNoConstraint);
    layout->setSpacing(6);
    status = new CopyStatus;
    status->setObjectName("bigBangStatus");
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    auto* status_row = new QHBoxLayout;
    status_row->addWidget(status, 0, Qt::AlignTop);
    auto* preview = new CopiedTextEdit([copy_status = status] { copy_status->commit_preview(); });
    preview->setObjectName("bigBangCopiedText");
    preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    preview->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    preview->setAccessibleName(QObject::tr("Copied to clipboard"));
    status->set_preview(preview);
    status_row->addWidget(preview, 1);
    layout->addLayout(status_row);
    setFocusPolicy(Qt::StrongFocus);
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape),this);
    escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape,&QShortcut::activated,this,&QWidget::hide);
    auto section = [&](const char* title, QWidget* body, const char* key) {
      auto* header = new SectionDisclosure;
      header->setText(QObject::tr(title));
      header->setProperty("sourceTitle", title);
      header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
      header->setAutoRaise(true);
      header->setCheckable(true);
      const QString setting = QStringLiteral("studio/bigBangSections/") + QLatin1String(key);
      auto display = [body](bool on) {
        body->setVisible(on);
      };
      const bool is_result = QByteArray(key)=="words";
      if (is_result) {result_header=header;header->setObjectName("bigBangResultHeader");}
      header->setChecked(is_result || app_settings().value(setting, true).toBool());
      display(header->isChecked());
      connect(header, &QToolButton::toggled, body, [this, display, setting, is_result](bool expanded) {
        if (expanded && isVisible()) QTimer::singleShot(0, this, [this] { fit_for_open(); });
        display(expanded);
        if (!is_result) app_settings().setValue(setting, expanded);
      });
      if (is_result) {
        auto* row = new QHBoxLayout;
        row->addWidget(header);
        row->addStretch();
        retry = new QPushButton(panel);
        retry->setObjectName("bigBangRetry");
        row->addWidget(retry);
        layout->addLayout(row);
        connect(retry, &QPushButton::clicked, this, [this, parent] {
          if (!current || current->property("bigBangRecognizing").toBool()) return;
          if (retry_scan) retry_scan(current);
          else show_ocr_clipboard(parent, current->property("bigBangRetryImage").value<QImage>(), document_title, current);
        });
      } else {
        layout->addWidget(header);
      }
      layout->addWidget(body);
    };
    auto* result = new QWidget;
    result_layout = new QVBoxLayout(result);
    result_layout->setContentsMargins(0, 0, 0, 4);
    all = new QPushButton(QObject::tr("Copy all"));
    result_layout->addWidget(all, 0, Qt::AlignRight);
    connect(all, &QPushButton::clicked, this, [this] {
      if (current) {
        status->copy(current->property("bigBangLines").toStringList().join('\n'));
      }
    });
    section(QT_TRANSLATE_NOOP("QObject", "Recognized words"), result, "words");
    for (bool global : {false,true}) {
      layout->addSpacing(4);
      auto* shelf = new PhraseShelf(global, status, panel);
      shelf->setObjectName(global ? "globalPhraseShelf" : "documentPhraseShelf");
      if (!global) local = shelf;
      section(global ? QT_TRANSLATE_NOOP("QObject", "Global phrases") : QT_TRANSLATE_NOOP("QObject", "Document phrases"), shelf, global ? "global" : "document");
    }
    layout->addStretch();
    scroll->setWidget(panel);
    setWidget(scroll);
    bind(nullptr, {});
  }
  void bind(QWidget* owner, const QString& title, bool preparing = false) {
    if (current != owner || !owner) local->bind(owner);
    current = owner;
    syncRim();
    document_title = title;
    show_result(false, preparing);
  }
  void show_result(bool animate=false, bool preparing=false) {
    QWidget* displayed = isVisible() || preparing ? current.data() : nullptr;
    const QStringList lines = displayed ? displayed->property("bigBangLines").toStringList() : QStringList{};
    const bool recognizing = displayed && displayed->property("bigBangRecognizing").toBool();
    if (!words || rendered_owner != displayed || rendered_lines != lines || animate) {
      delete words;
      words = new WordTiles(status, displayed);
      result_layout->insertWidget(0, words);
      rendered_owner = displayed;
      rendered_lines = lines;
      if (!lines.isEmpty() && !words->restore()) {
        for (const auto& line : lines) words->appendLine(line);
      }
    }
    const auto message = displayed ? displayed->property("bigBangStatus").toString() : QString();
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    QString label = message;
    if (recognizing) label = QObject::tr("Recognizing text…");
    else if (displayed && lines.isEmpty() && label.isEmpty() && displayed->property("bigBangRequest").isValid())
      label = QObject::tr("No text found.");
    if (!recognizing && !lines.isEmpty()) label = (zh ? QStringLiteral("识别完成 · %1 个词块") : QStringLiteral("Ready · %1 words")).arg(words->count());
    else if (label.isEmpty()) label = zh ? QStringLiteral("等待识别") : QStringLiteral("Ready to scan");
    status->set_message(label);
    retry->setEnabled(current && !recognizing &&
                      (retry_scan || current->property("bigBangRetryImage").isValid()));
    retry->setText(recognizing ? (zh ? QStringLiteral("识别中…") : QStringLiteral("Recognizing…"))
                              : (zh ? QStringLiteral("重新识别") : QStringLiteral("Recognize again")));
    if (animate && !lines.isEmpty()) {
      words->arm_reveal();
      QTimer::singleShot(0,words,[tiles=words] { tiles->reveal(); });
    }
    all->setEnabled(!lines.isEmpty());
    words->setToolTip(QObject::tr("Click to copy. Drag across words to copy them together."));
    if (!preparing && isVisible() && isFloating()) {
      QTimer::singleShot(0, this, [this] { if (isVisible()) fit_for_open(); });
    }
  }
  void moveEvent(QMoveEvent* event) override {
    QDockWidget::moveEvent(event);
    if (isFloating() && words) words->finish_burst();
    if (isFloating() && isVisible() && property("stationPlaced").toBool())
      app_settings().setValue("studio/bangPanelPosition",pos());
  }
  void keyPressEvent(QKeyEvent* event) override {
    if(event->key()==Qt::Key_Escape){hide();event->accept();return;}
    QDockWidget::keyPressEvent(event);
  }
  void changeEvent(QEvent* event) override {
    QDockWidget::changeEvent(event);
    if (event->type() != QEvent::LanguageChange || !all) return;
    show_result();
    setWindowTitle(QObject::tr("Big Bang"));
    toggleViewAction()->setToolTip(windowTitle());
    all->setText(QObject::tr("Copy all"));
    for (auto* header : findChildren<QToolButton*>()) {
      const auto source = header->property("sourceTitle").toByteArray();
      if (!source.isEmpty()) header->setText(QObject::tr(source.constData()));
    }
  }
  void fit_for_open() {
    if (!isFloating()) return;
    ensurePolished();
    if (auto* modes=findChild<QTabWidget*>("stationBangModes"); modes && modes->currentIndex()==1) return;
    panel->layout()->activate();
    const auto area = screen()->availableGeometry().adjusted(4, 4, -4, -4);
    const auto* done = findChild<QPushButton*>("bangDone");
    const int chrome = (done ? std::max(done->minimumHeight(), done->sizeHint().height()) + 15 : 0)
        + (titleBarWidget() ? titleBarWidget()->sizeHint().height() : 26)
        + (findChild<QTabWidget*>("stationBangModes") ? 40 : 0);
    const int available = std::max(1, area.height() - std::max(0, frameGeometry().height() - height()));
    const auto measure = [&](int width) {
      return std::max({panel->layout()->totalHeightForWidth(width), panel->layout()->totalMinimumSize().height(),panel->minimumSizeHint().height()})
          + chrome + 12;
    };
    int width = std::min(area.width(), std::max(this->width(), 400));
    int height = measure(width);
    const bool loading = current && current->property("bigBangRecognizing").toBool();
    if (loading) height = std::max(height, 580);
    while (height > available && width < area.width()) {
      width = std::min(width + 64, area.width());
      height = measure(width);
    }
    if (loading) height = std::max(height, 580);
    resize(width, std::min(available, height));
    const auto frame = frameGeometry();
    move(std::clamp(frame.left(), area.left(), std::max(area.left(), area.right() - frame.width() + 1)),
         std::clamp(frame.top(), area.top(), std::max(area.top(), area.bottom() - frame.height() + 1)));
  }
  void present(QWidget* owner, const QString& title, bool animate) {
    const bool opening = !isVisible();
    const auto savedPos=app_settings().value("studio/bangPanelPosition");
    result_header->setChecked(true);
    bind(owner, title, true);
    const bool firstOpen = property("floatOnFirstOpen").toBool();
    if (firstOpen) setProperty("floatOnFirstOpen", false);
    // A saved workspace from an older version can restore a docked panel.
    if (!isFloating()) setFloating(true);
    if (firstOpen && parentWidget()) {
      auto* button = parentWidget()->findChild<QToolButton*>("studioOcrClipboard");
      QWidget* anchor = button && button->isVisible() ? static_cast<QWidget*>(button) : parentWidget();
      const QPoint below = anchor->mapToGlobal(anchor == button
          ? QPoint(anchor->width() / 2, anchor->height() + 8)
          : QPoint(anchor->width() * 3 / 4, 88));
      move(below - QPoint(width() / 2, 0));
      fit_for_open();
      const auto area = anchor->screen()->availableGeometry().adjusted(6,6,-6,-6);
      const auto size = frameGeometry().size();
      move(std::clamp(below.x() - size.width()/2, area.left(), std::max(area.left(), area.right()-size.width()+1)),
           std::clamp(below.y(), area.top(), std::max(area.top(), area.bottom()-size.height()+1)));
    } else if (opening) fit_for_open();
    if ((firstOpen||opening) && isFloating() && savedPos.isValid()){
      const auto point=savedPos.toPoint();
      const auto* display=QGuiApplication::screenAt(point);
      const auto usable=(display?display:screen())->availableGeometry().adjusted(6,25,-6,-6);
      move(std::clamp(point.x(),usable.left(),std::max(usable.left(),usable.right()-width())),
           std::clamp(point.y(),usable.top(),std::max(usable.top(),usable.bottom()-height())));
    }
    setProperty("stationPlaced",true);
    show();
    raise();
    if (isFloating()) activateWindow();
    setFocus(Qt::OtherFocusReason);
    if (animate && words) {
      words->arm_reveal();
      QTimer::singleShot(0, words, [tiles = words] { tiles->reveal(); });
    }
  }
  QWidget* panel{};
  QScrollArea* scroll{};
  QPointer<QWidget> rendered_owner;
  QStringList rendered_lines;
  std::function<void(QWidget*)> retry_scan;
  QPointer<QWidget> current;
  QString document_title;
  CopyStatus* status{};
  WordTiles* words{};
  QVBoxLayout* result_layout{};
  QPushButton* all{};
  QPushButton* retry{};
  QToolButton* result_header{};
  PhraseShelf* local{};
};
}  // namespace

QDockWidget* create_big_bang_dock(QMainWindow* window) {
  auto* dock = new BigBangDock(window);
  dock->setProperty("floatOnFirstOpen",true);
  dock->setAllowedAreas(Qt::NoDockWidgetArea);
  dock->setFloating(true);
  const int available = window->screen()->availableGeometry().height();
  dock->resize(400, std::min(730, available-70));
  dock->hide();
  return dock;
}
void bind_big_bang_document(QMainWindow* window, QWidget* owner, const QString& title) {
  if (auto* native = window->findChild<QDockWidget*>("studio.bigBangDock")) {
    auto* dock = static_cast<BigBangDock*>(native);
    if (dock->current != owner || dock->document_title != title) dock->bind(owner, title);
  }
}
namespace {
BigBangDock* big_bang_dock(QMainWindow* window) {
  return static_cast<BigBangDock*>(window->findChild<QDockWidget*>("studio.bigBangDock"));
}

bool has_big_bang_scan(QWidget* owner, qint64 revision) {
  const auto scanned = owner->property("bigBangRevision");
  return scanned.isValid() && scanned.toLongLong() == revision;
}

struct ScanOutput {
  QString error;
  QStringList lines;
};

void start_big_bang_scan(QMainWindow* window, QWidget* owner, QImage image,
                        std::shared_ptr<const Document> snapshot, bool background) {
  if (auto* pending = owner->findChild<QFutureWatcherBase*>("bigBangScan", Qt::FindDirectChildrenOnly)) {
    pending->setObjectName({});
    pending->cancel();
  }
  const auto request = owner->property("bigBangRequest").toULongLong() + 1;
  owner->setProperty("bigBangRequest", request);
  owner->setProperty("bigBangRecognizing", true);
  owner->setProperty("bigBangStatus", QVariant{});
  // When the Big Bang is opened with an active selection, only recognize text inside it.
  // The scan works on a cropped copy. Consume the property once so it never leaks into a
  // later background warm-up or a full-image rescan.
  const QVariant scanRect = owner->property("bigBangScanRect");
  owner->setProperty("bigBangScanRect", QVariant{});
  const QPointer<BigBangDock> dock(big_bang_dock(window));
  if (dock && dock->current == owner && dock->isVisible()) dock->show_result();

  auto finish = [owner, dock, request](const ScanOutput& output) {
    if (owner->property("bigBangRequest").toULongLong() != request) return;
    owner->setProperty("bigBangRecognizing", false);
    const bool failed = !output.error.isEmpty();
    const auto message = failed ? output.error : QString{};
    if (failed) owner->setProperty("bigBangRevision", QVariant{});
    owner->setProperty("bigBangStatus", message);
    owner->setProperty("bigBangLines", output.lines);
    if (dock && dock->current == owner && dock->isVisible()) dock->show_result(true);
  };

#ifndef Q_OS_MACOS
  ScanOutput unavailable;
  const auto choice = resolve_ocr_choice({}, {}, &unavailable.error);
  if (!choice.engine) {
    finish(unavailable);
    return;
  }
#endif
#ifdef Q_OS_MACOS
  const auto prefetch=background ? quick_recognizer(owner) : StationScan{};
#endif
  auto promise = std::make_shared<QPromise<ScanOutput>>();
  auto* watcher = new QFutureWatcher<ScanOutput>(owner);
  watcher->setObjectName("bigBangScan");
  QObject::connect(owner, &QObject::destroyed, watcher, [watcher] { watcher->cancel(); });
  QObject::connect(watcher, &QFutureWatcher<ScanOutput>::finished, owner, [watcher, finish] {
    if (!watcher->isCanceled()) finish(watcher->result());
    watcher->deleteLater();
  });
  watcher->setFuture(promise->future());
  QThreadPool::globalInstance()->start([=, image = std::move(image), snapshot = std::move(snapshot)]() mutable {
    promise->start();
    if (promise->isCanceled()) {
      promise->finish();
      return;
    }
    ScanOutput output;
    try {
      if (snapshot) {
        const auto source = ocr_source_image(*snapshot, std::nullopt, std::nullopt, &output.error);
        if (source) image = source->image;
        snapshot.reset();
      }
      if (!image.isNull() && scanRect.isValid()) {
        const QRect clip = scanRect.toRect().intersected(image.rect());
        if (!clip.isEmpty()) image = image.copy(clip);
      }
      if (!image.isNull()) {
#ifdef Q_OS_MACOS
        if(prefetch && qint64(image.width())*image.height()<=32000000 && !promise->isCanceled()){
          QJsonArray hints;
          QString ignored;
          try { prefetch(image,&ignored,hints); } catch (...) { /* Copy still works independently. */ }
        }
        output.lines = mac_ocr_lines(image, &output.error);
#else
        ocr::Cancel cancel;
        const auto result = recognize_on_worker(choice.engine, choice.language, image, cancel, [] {});
        for (const auto& line : result.lines) output.lines << QString::fromStdString(line.text);
#endif
      }
    } catch (const std::exception& error) {
      output.error = QString::fromUtf8(error.what());
    } catch (...) {
      output.error = QObject::tr("No text found.");
    }
    promise->addResult(std::move(output));
    promise->finish();
  }, background ? -1 : 0);
}
}  // namespace

// Match PhotoCraft Station's phone portrait heuristic. Only automatic scans use it.
static constexpr bool preload_phone_screenshot(qint64 w, qint64 h) {
  return w >= 480 && w <= 1600 && h >= 0 && h <= 4000 &&
         h * 4 >= w * 7 && h * 2 <= w * 5 && w * h <= 5000000;
}
static_assert(preload_phone_screenshot(1170, 2532) && preload_phone_screenshot(1440, 3200));
static_assert(!preload_phone_screenshot(3024, 4032) && !preload_phone_screenshot(4000, 6000));
static_assert(!preload_phone_screenshot(1200, 1600) && !preload_phone_screenshot(1600, 3500));

void warm_big_bang_document(QMainWindow* window, QWidget* owner, const Document& document, qint64 revision) {
  if (!preload_phone_screenshot(document.width(), document.height())) return;
  if (has_big_bang_scan(owner, revision) || owner->property("bigBangRecognizing").toBool()) return;
  owner->setProperty("bigBangRevision", revision);
  start_big_bang_scan(window, owner, {}, std::make_shared<const Document>(document), true);
}

void retry_big_bang_document(QMainWindow* window, QWidget* owner, const Document& document, qint64 revision) {
  owner->setProperty("bigBangRevision", revision);
  start_big_bang_scan(window, owner, {}, std::make_shared<const Document>(document), false);
}

void show_big_bang_document(QMainWindow* window, QWidget* owner, const QString& title,
                            const Document& document, qint64 revision, std::function<void(QWidget*)> retry) {
  auto* dock = big_bang_dock(window);
  if (!dock) dock = static_cast<BigBangDock*>(create_big_bang_dock(window));
  dock->retry_scan = std::move(retry);
  if (!has_big_bang_scan(owner, revision)) retry_big_bang_document(window, owner, document, revision);
  dock->present(owner, title, !owner->property("bigBangRecognizing").toBool());
}

void show_ocr_clipboard(QMainWindow* window, QImage image, const QString& title, QWidget* document_owner) {
  auto* dock = big_bang_dock(window);
  if (!dock) dock = static_cast<BigBangDock*>(create_big_bang_dock(window));
  QWidget* owner = document_owner ? document_owner : window;
  dock->retry_scan = {};
  if (!image.isNull()) {
    owner->setProperty("bigBangRetryImage", image);
    start_big_bang_scan(window, owner, std::move(image), {}, false);
  }
  dock->present(owner, title, false);
}
}  // namespace patchy::ui
