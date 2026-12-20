#include "ui/welcome_release_notes.hpp"
#include "ui/localization.hpp"
#include "ui/options_flow_layout.hpp"
#include "ui/section_disclosure.hpp"
#include "ui/theme_qss.hpp"
#include "ui/ui_text_size.hpp"

#include <QButtonGroup>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QWheelEvent>
#include <QTextDocument>
#include <cmath>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QStyleOptionFocusRect>
#include <QResizeEvent>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QVersionNumber>
#include <algorithm>

namespace patchy::ui {
namespace {
const QString notes_root = QStringLiteral(":/patchy/release-notes/");

struct Figure {
  QPixmap image;
  QString caption;
  QString english;
};

struct Release {
  QString body;
  QStringList abstracts;
  QList<Figure> figures;
  QString date;
};

Release read_release(const QString& version, bool chinese, bool load_figures = true) {
  QFile file(notes_root + version + (chinese ? ".md" : "-en.md"));
  Release note;
  if (!file.open(QIODevice::ReadOnly)) return note;
  const QRegularExpression image(QStringLiteral(R"md(^!\[([^\]]+)\]\(([^ )]+)(?: "([^"]*)")?\)$)md"));
  QStringList body;
  for (const auto& line : QString::fromUtf8(file.readAll()).split('\n')) {
    const auto match = image.match(line.trimmed());
    if (match.hasMatch()) {
      // A release can ship relative illustrations. Offline browsing never fetches remote images.
      const auto path = QDir::cleanPath(match.captured(2));
      if (!load_figures || !path.startsWith("images/")) continue;
      QPixmap picture(notes_root + path);
      if (!picture.isNull()) note.figures.append({picture, match.captured(1), match.captured(3)});
    } else if (line.startsWith(QStringLiteral("<!-- date: ")) && line.endsWith(QStringLiteral(" -->"))) {
      note.date = line.mid(11, line.size() - 15);
    } else if (line.startsWith("> ")) {
      note.abstracts.append(line.mid(2));
    } else if (!line.contains("![")) {
      body.append(line);
    }
  }
  note.body = body.join('\n').trimmed();
  return note;
}
Release read_release(const QString& version) {
  const bool chinese = LocalizationManager::instance().current_language().startsWith("zh");
  auto note = read_release(version, chinese);
  if (!chinese && note.body.isEmpty()) return read_release(version, true);
  return note;
}

QString highlights(const QString& markdown) {
  QStringList sections;
  for (const auto& line : markdown.split('\n')) {
    if (line.startsWith("## ")) sections.append(line.mid(3));
    if (sections.size() == 2) break;
  }
  return sections.join(QStringLiteral(" · "));
}
SectionDisclosure* disclosure(QWidget* parent, const char* name) {
  auto* button = new SectionDisclosure(parent);
  button->setObjectName(QString::fromLatin1(name));
  return button;
}
void add_reader(QVBoxLayout* layout, QToolButton* toggle, const QString& markdown) {
  auto* view = new QTextBrowser(toggle->parentWidget());
  view->setOpenLinks(false);
  view->setFrameShape(QFrame::NoFrame);
  view->document()->setIndentWidth(ui_text_length(16));
  view->document()->setDocumentMargin(ui_text_length(10));
  QObject::connect(view, &QTextBrowser::anchorClicked, view, [](const QUrl& url) {
    if (url.scheme() == "https") QDesktopServices::openUrl(url);
  });
  view->setFixedHeight(ui_text_length(156));
  view->hide();
  layout->addWidget(view);
  QObject::connect(toggle, &QToolButton::toggled, view, [view, markdown](bool open) {
    if (open && view->document()->isEmpty()) view->setMarkdown(markdown);
    view->setVisible(open);
  });
}

class ReleaseZoomView final : public QGraphicsView {
public:
  explicit ReleaseZoomView(const QPixmap& picture, QWidget* parent) : QGraphicsView(parent) {
    setScene(new QGraphicsScene(this));
    scene()->addPixmap(picture)->setTransformationMode(Qt::SmoothTransformation);
    setDragMode(ScrollHandDrag);
    setTransformationAnchor(AnchorUnderMouse);
    setResizeAnchor(AnchorViewCenter);
    setFrameShape(QFrame::NoFrame);
  }

  void fit() {
    fitted_ = true;
    fitInView(sceneRect(), Qt::KeepAspectRatio);
  }
  void zoom(qreal factor) {
    fitted_ = false;
    const auto current = transform().m11();
    const auto next = std::clamp(current * factor, .02, 32.);
    scale(next / current, next / current);
  }

protected:
  void wheelEvent(QWheelEvent* event) override {
    const auto delta = event->angleDelta().y() ? event->angleDelta().y() : event->pixelDelta().y();
    zoom(std::pow(1.2, delta / 120.));
    event->accept();
  }
  void resizeEvent(QResizeEvent* event) override {
    QGraphicsView::resizeEvent(event);
    if (fitted_) fit();
  }
private:
  bool fitted_ = true;
};

class ReleasePicture final : public QAbstractButton {
public:
  using QAbstractButton::QAbstractButton;
  QPixmap image;
  QSize sizeHint() const override { return {ui_text_length(340), ui_text_length(205)}; }

  void open_preview() {
    if (image.isNull()) return;
    QDialog preview(window());
    preview.setWindowTitle(accessibleName());
    const QRect available = screen()->availableGeometry();
    preview.resize(available.width()*9/10, available.height()*9/10);
    preview.move(available.center()-preview.rect().center());
    auto* layout = new QVBoxLayout(&preview);
    auto* full = new ReleaseZoomView(image, &preview);
    full->setObjectName("releaseZoomView");
    layout->addWidget(full, 1);
    auto* controls = new QHBoxLayout;
    controls->addStretch();
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    auto button = [&](QString text, auto action) {
      auto* control = new QPushButton(text, &preview);
      control->setAutoDefault(false);
      controls->addWidget(control);
      QObject::connect(control, &QPushButton::clicked, &preview, action);
    };
    button(QStringLiteral("−"), [full]{full->zoom(1/1.25);});
    button(QStringLiteral("+"), [full]{full->zoom(1.25);});
    button(zh ? QStringLiteral("适应窗口") : QStringLiteral("Fit to window"), [full]{full->fit();});
    button(QObject::tr("Close"), [&preview]{preview.reject();});
    layout->addLayout(controls);
    preview.exec();
    window()->activateWindow();
    setFocus(Qt::OtherFocusReason);
  }

protected:
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    if (!image.isNull()) {
      painter.setRenderHint(QPainter::SmoothPixmapTransform);
      painter.drawPixmap(image_rect(), image, image.rect());
    }
    if (hasFocus()) {
      QStyleOptionFocusRect focus;
      focus.initFrom(this);
      focus.rect = rect().adjusted(1, 1, -1, -1);
      style()->drawPrimitive(QStyle::PE_FrameFocusRect, &focus, &painter, this);
    }
  }

private:
  QRect image_rect() const {
    const auto fitted = image.deviceIndependentSize().toSize().scaled(
        size(), Qt::KeepAspectRatio);
    return {(width() - fitted.width()) / 2, (height() - fitted.height()) / 2,
            fitted.width(), fitted.height()};
  }

};

std::function<void()> add_gallery(QBoxLayout* row, const QList<Figure>& figures, QWidget* parent) {
  if (figures.isEmpty()) return []{};
  auto* frame = new QFrame(parent);
  frame->setObjectName("releaseGallery");
  auto* layout = new QVBoxLayout(frame);
  layout->setContentsMargins(9,7,9,8);
  layout->setSpacing(4);
  auto* selector = new QWidget(frame);
  auto* tabs = new FlowLayout(selector, 3, 3);
  tabs->setContentsMargins(0, 0, 0, 0);
  auto* group = new QButtonGroup(frame);
  for (int i=0;i<figures.size();++i) {
    auto* tab = new QPushButton(frame);
    tab->setObjectName("releaseFigureTab");
    tab->setCheckable(true);
    tab->setCursor(Qt::PointingHandCursor);
    group->addButton(tab,i);
    tabs->addWidget(tab);
  }
  layout->addWidget(selector);
  auto* picture = new ReleasePicture(frame);
  picture->setObjectName("releaseFigureImage");
  picture->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
  picture->setCursor(Qt::PointingHandCursor);
  picture->setFocusPolicy(Qt::StrongFocus);
  QObject::connect(picture, &QAbstractButton::clicked, picture, &ReleasePicture::open_preview);
  layout->addWidget(picture);
  auto* caption = new QLabel(frame);
  caption->setObjectName("releaseFigureCaption");
  caption->setWordWrap(true);
  layout->addWidget(caption);
  row->addWidget(frame,6,Qt::AlignTop);
  const auto refresh = [=] {
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    for (int i=0;i<figures.size();++i) {
      const auto& f = figures[i];
      const QString text = zh || f.english.isEmpty() ? f.caption : f.english;
      const auto parts = text.split(QStringLiteral(" · "));
      group->button(i)->setText(parts.front());
      if (group->checkedId()!=i) continue;
      picture->image = f.image;
      picture->setAccessibleName(parts.front());
      picture->update();
      caption->setText(parts.mid(1).join(QStringLiteral(" · ")));
    }
  };
  group->button(0)->setChecked(true);
  QObject::connect(group,&QButtonGroup::idClicked,frame,[refresh](int){refresh();});
  return refresh;
}
} // namespace

QString bilingual_release_body(const QString& version) {
  // The dialog supplies the version and date. Keep the offline feature sections
  // below that title, without loading the welcome page's gallery twice.
  auto sections = [&](bool chinese) {
    auto lines = read_release(version, chinese, false).body.split('\n');
    if (!lines.isEmpty() && lines.front().startsWith("# ")) lines.removeFirst();
    for (auto& line : lines)
      if (line.startsWith("## ")) line.prepend("##");
    return lines.join('\n').trimmed();
  };
  const auto zh = sections(true);
  const auto en = sections(false);
  if (zh.isEmpty() || en.isEmpty() || zh == en) return {};
  return zh + QStringLiteral("\n\n---\n\n") + en;
}

WelcomeReleaseNotes::WelcomeReleaseNotes(QWidget* parent) : QFrame(parent) {
  setObjectName("welcomeReleaseNotes");
  setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Maximum);
  set_themed_style(*this,QStringLiteral(
    "QFrame#welcomeReleaseNotes {background:@panel_bg;border:0;border-radius:7px;}"
    "QFrame#releaseGallery,QTextBrowser {background:@panel_inset_bg;border:0;border-radius:5px;}"
    "QPushButton#releaseFigureTab {background:transparent;color:@text_secondary;border:1px solid transparent;"
    "padding:2px 5px;border-radius:3px;min-width:0;}"
    "QPushButton#releaseFigureTab:checked {background:@button_hover_bg;color:@text_primary;border-color:@panel_card_border;}"
    "QPushButton#releaseFigureTab:focus {border-color:@accent_ring;}"
    "QLabel#releaseFigureCaption {color:@text_secondary;}"));
  auto* outer = new QVBoxLayout(this);
  outer->setContentsMargins(0,0,0,0);
  retranslate();
}

void WelcomeReleaseNotes::build_content() {
  content_ = new QWidget(this);
  layout()->addWidget(content_);
  auto* layout = new QVBoxLayout(content_);
  layout->setContentsMargins(12,10,12,9);
  layout->setSpacing(8);
  QStringList versions = QDir(notes_root).entryList({"*.md"}, QDir::Files);
  versions.removeIf([](const QString& file) { return file.endsWith("-en.md"); });
  for (auto& file : versions) file.chop(3);
  std::sort(versions.begin(),versions.end(),[](const QString& a,const QString& b){
    return QVersionNumber::fromString(a)>QVersionNumber::fromString(b);
  });
  const auto running_version = QVersionNumber::fromString(QCoreApplication::applicationVersion());
  if (running_version.isNull() && versions.isEmpty()) return;
  const auto current = running_version.isNull() ? versions.takeFirst() : QCoreApplication::applicationVersion();
  if (!running_version.isNull()) {
    versions.removeIf([&running_version](const QString& version) {
      return QVersionNumber::fromString(version) >= running_version;
    });
  }
  const auto note = read_release(current);
  lead_ = new QBoxLayout(QBoxLayout::LeftToRight);
  lead_->setSpacing(12);
  layout->addLayout(lead_);
  auto* intro = new QVBoxLayout;
  lead_->addLayout(intro,5);
  auto* title = new QLabel(content_);
  title->setObjectName("welcomeReleaseTitle");
  auto font = title->font();
  font.setBold(true);
  if (font.pointSizeF()>0) font.setPointSizeF(font.pointSizeF()*1.2);
  title->setFont(font);
  intro->addWidget(title);
  if (!note.date.isEmpty()) {
    auto* date = new QLabel(note.date, content_);
    date->setObjectName("welcomeReleaseDate");
    set_themed_style(*date, "QLabel{color:@text_secondary;}");
    intro->addWidget(date);
  }
  auto* summary = new QLabel(content_);
  summary->setObjectName("welcomeReleaseSummary");
  summary->setWordWrap(true);
  intro->addWidget(summary);
  const auto refresh_gallery = add_gallery(lead_,note.figures,content_);
  auto* controls = new QHBoxLayout;
  controls->setSpacing(5);
  intro->addLayout(controls);
  auto* details = disclosure(content_,"welcomeReleaseDetails");
  auto* history = disclosure(content_,"welcomeReleaseHistory");
  controls->addWidget(details);
  controls->addWidget(history);
  controls->addStretch();
  const bool has_details = !note.body.isEmpty();
  details->setVisible(has_details);
  if (has_details) {
    const auto start = note.body.indexOf("\n## ");
    add_reader(intro,details,start<0 ? note.body : note.body.mid(start+1));
  }
  auto* previous = new QWidget(content_);
  previous->setObjectName("welcomeReleaseHistoryList");
  auto* list = new QVBoxLayout(previous);
  list->setContentsMargins(0,0,0,0);
  list->setSpacing(3);
  const auto recent = versions.mid(0,5);
  for (const auto& version : recent) {
    const auto entry = read_release(version);
    auto* row = new QHBoxLayout;
    list->addLayout(row);
    auto* link = disclosure(previous,"welcomePastRelease");
    link->setText(version);
    row->addWidget(link);
    auto* excerpt = new QLabel(highlights(entry.body),previous);
    excerpt->setWordWrap(true);
    row->addWidget(excerpt,1);
    add_reader(list,link,entry.body);
    connect(link,&QToolButton::toggled,previous,[link,previous](bool open){
      if (open) for (auto* other : previous->findChildren<QToolButton*>("welcomePastRelease"))
        if (other!=link) other->setChecked(false);
    });
  }
  previous->hide();
  intro->addWidget(previous);
  connect(history,&QToolButton::toggled,previous,&QWidget::setVisible);
  connect(history,&QToolButton::toggled,details,[details](bool open){if (open) details->setChecked(false);});
  connect(details,&QToolButton::toggled,history,[history](bool open){if (open) history->setChecked(false);});
  auto* github = new QLabel(content_);
  github->setObjectName("welcomeReleaseGitHub");
  github->setOpenExternalLinks(true);
  github->setTextInteractionFlags(Qt::TextBrowserInteraction);
  intro->addWidget(github);
  intro->addStretch();
  details->setChecked(has_details);
  update_text_ = [=] {
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    title->setText((zh ? QStringLiteral("本次更新") : QStringLiteral("What’s new"))+"   "+current);
    summary->setText(note.abstracts.value(zh ? 0 : 1,highlights(note.body)));
    details->setText(zh ? QStringLiteral("本版详情") : QStringLiteral("Release details"));
    history->setText((zh ? QStringLiteral("近期版本（%1）") : QStringLiteral("Recent releases (%1)")).arg(recent.size()));
    set_themed_label_text(*github,QStringLiteral("<a style='color:@link_text;text-decoration:none' href=\"https://github.com/cybershenyi/Patchy-Station/releases\">%1 ↗</a>")
      .arg(zh ? QStringLiteral("在 GitHub 查看更多更新") : QStringLiteral("More releases on GitHub")));
    refresh_gallery();
  };
}


void WelcomeReleaseNotes::resizeEvent(QResizeEvent* event) {
  QFrame::resizeEvent(event);
  if (lead_) lead_->setDirection(event->size().width()<ui_text_length(435) ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
}
void WelcomeReleaseNotes::retranslate() {
  const bool chinese = LocalizationManager::instance().current_language().startsWith("zh");
  if (!content_ || chinese != chinese_content_) {
    const auto* detailsButton = content_ ? content_->findChild<QToolButton*>("welcomeReleaseDetails") : nullptr;
    const bool details = detailsButton && detailsButton->isChecked();
    const auto* historyButton = content_ ? content_->findChild<QToolButton*>("welcomeReleaseHistory") : nullptr;
    const bool history = historyButton && historyButton->isChecked();
    update_text_ = {};
    lead_ = nullptr;
    delete content_;
    chinese_content_ = chinese;
    build_content();
    content_->show();
    if (details || history) {
      if (auto* button = content_->findChild<QToolButton*>(details ? "welcomeReleaseDetails" : "welcomeReleaseHistory"))
        button->setChecked(true);
    }
  }
  if (update_text_) update_text_();
}
} // namespace patchy::ui
