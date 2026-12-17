#include <QWidgetAction>
#include <QVariantAnimation>
#include <QElapsedTimer>
#include <QComboBox>
#include <QListWidget>
#include <QPushButton>
#include "ui/studio_controls.hpp"
#include "ui/app_settings.hpp"
// Run against WindowServer: QWidget::grab() does not include AppKit views above Qt.
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <WebKit/WebKit.h>

#include "ui/main_window.hpp"
#include "ui/openai_images_dialog.hpp"
#include <QPushButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QListWidget>
#include <QMenu>
#include "ui/theme_manager.hpp"
#include "ui/theme_file.hpp"
#include "ui/model_portraits.hpp"
#include "ui/theme_palette.hpp"
#include <QLabel>
#include <QFrame>
#include <QAction>
#include <QDialog>
#include <QSpinBox>
#include <QScrollArea>
#include <QScrollBar>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include "ui/app_style.hpp"
#include "ui/focus_radio.hpp"
#include <QSlider>
#include <QDataStream>
#include <QIODevice>
#include <QPointer>
#include <memory>
#include <QStatusBar>
#include <QToolButton>
#include <QLineEdit>
#include <QApplication>
#include <QEventLoop>
#include <QDockWidget>
#include <QImage>
#include <QMovie>
#include <QFontInfo>
#include <QProcess>
#include <QTimer>
#include <QWindow>
#include <QAbstractButton>
#include <cstdio>
#include <stdexcept>

namespace patchy::ui {
void send_native_cmd_q(QWidget* focus) {
  NSWindow* window = reinterpret_cast<NSView*>(focus->window()->winId()).window;
  [NSApp activateIgnoringOtherApps:YES];
  [window makeKeyAndOrderFront:nil];
  focus->setFocus();
  QApplication::processEvents();
  NSEvent* key = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
                             modifierFlags:NSEventModifierFlagCommand timestamp:NSProcessInfo.processInfo.systemUptime
                              windowNumber:window.windowNumber context:nil characters:@"q" charactersIgnoringModifiers:@"q"
                                 isARepeat:NO keyCode:12];
  [NSApp postEvent:key atStart:YES];
  QApplication::processEvents();
}
void check_native_online_music() {
  QApplication::setStyle(new AppStyle);
  const QString oldPlaylist = "https://music.163.com/#/playlist?id=171832981";
  const QString otherPlaylist = "https://music.163.com/#/playlist?id=404";
  app_settings().setValue("focus/radioBookmarks", QVariantMap{{oldPlaylist,QStringLiteral("断背山")},{otherPlaylist,"Custom"}});
  app_settings().setValue("focus/radioSession", QVariantMap{{"page",oldPlaylist},{"title",QStringLiteral("断背山")}});
  app_settings().remove("focus/removedLegacyPlaylist171832981");
  MainWindow window;
  const auto migrated = app_settings().value("focus/radioBookmarks").toMap();
  if (migrated.contains(oldPlaylist) || !migrated.contains(otherPlaylist) || app_settings().contains("focus/radioSession"))
    throw std::runtime_error("retired playlist migration must preserve other bookmarks");
  window.resize(1160, 780);
  window.show();
  QApplication::processEvents();
  auto* button = window.findChild<QToolButton*>("studioRadioPlayback");
  if (!button || !button->menu()) throw std::runtime_error("online music entry");
  auto* menu = button->menu();
  const auto removeSource = [&](QAction* action) {
    auto* source = qobject_cast<QWidgetAction*>(action);
    auto* entry = source ? qobject_cast<QPushButton*>(source->defaultWidget()) : nullptr;
    if (!entry) throw std::runtime_error("missing playlist button");
    entry->customContextMenuRequested(QPoint(1,1));
    auto* context = qobject_cast<QMenu*>(QApplication::activePopupWidget());
    auto* remove = context ? context->findChild<QAction*>("removeRadioSource") : nullptr;
    if (!remove) throw std::runtime_error("missing remove playlist action");
    remove->trigger();
    context->close();
    QMetaObject::invokeMethod(menu,"aboutToShow");
  };
  for (auto* action : menu->actions()) if (action->text()=="Custom") { removeSource(action); break; }
  if (app_settings().value("focus/radioBookmarks").toMap().contains(otherPlaylist))
    throw std::runtime_error("bookmark not removed");
  removeSource(menu->actions().front());
  auto* restore = menu->findChild<QAction*>("restoreRadioSources");
  if (!restore || menu->actions().front()->text().contains("MapleStory"))
    throw std::runtime_error("built-in playlist not hidden");
  restore->trigger();
  QMetaObject::invokeMethod(menu,"aboutToShow");
  const auto sources = menu->actions();
  if (sources.isEmpty() || !sources.front()->text().contains("MapleStory"))
    throw std::runtime_error("public online music source");
  sources.front()->trigger();
  const auto wait = [](int milliseconds) {
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
  };
  const auto findWeb = [](const auto& self, NSView* root) -> WKWebView* {
    if ([root isKindOfClass:WKWebView.class]) return (WKWebView*)root;
    for (NSView* child in root.subviews) if (auto* web = self(self, child)) return web;
    return nil;
  };
  auto* web = findWeb(findWeb, reinterpret_cast<NSView*>(window.winId()));
  if (!web) throw std::runtime_error("missing native web audio view");
  // A real WebKit media element, with a silent fixture and the same document-start bridge as online sources.
  [web stopLoading];
  web.navigationDelegate = nil;
  QByteArray wave;
  QDataStream stream(&wave, QIODevice::WriteOnly);
  stream.setByteOrder(QDataStream::LittleEndian);
  constexpr int sampleRate = 8000;
  constexpr int pcmLength = 20 * sampleRate * 2;
  stream.writeRawData("RIFF", 4); stream << quint32(36 + pcmLength);
  stream.writeRawData("WAVEfmt ", 8);
  stream << quint32(16) << quint16(1) << quint16(1) << quint32(sampleRate) << quint32(sampleRate * 2)
         << quint16(2) << quint16(16);
  stream.writeRawData("data", 4); stream << quint32(pcmLength);
  wave.append(QByteArray(pcmLength, 0));
  const auto html = QStringLiteral(
      "<audio preload='auto' src='data:audio/wav;base64,%1'></audio>"
      "<div id='song-list'><button class='z-sel' data-action='playByIndex' onclick='document.querySelector(&quot;audio&quot;).play()'>Local fixture</button><button data-action='playByIndex'>Second track</button><button data-action='playByIndex'>Third track</button></div>")
      .arg(QString::fromLatin1(wave.toBase64()));
  [web loadHTMLString:html.toNSString() baseURL:nil];
  wait(850);
  menu->popup(button->mapToGlobal(QPoint(0, -380)));
  wait(420);
  auto* panel = menu->findChild<QWidget*>("studioOnlineMusicPlayer");
  auto* progress = panel ? panel->findChild<QSlider*>("studioOnlineMusicSeek") : nullptr;
  auto* volume = panel ? panel->findChild<QSlider*>("studioOnlineMusicVolume") : nullptr;
  auto* readout = panel ? panel->findChild<QLabel*>("studioOnlineMusicTime") : nullptr;
  if (!panel || !panel->isVisible() || !progress || !volume || !readout)
    throw std::runtime_error("playlist, transport, progress and volume in the music popup");
  auto* source = qobject_cast<QWidgetAction*>(menu->actions().front());
  auto* sourceButton = source ? qobject_cast<QPushButton*>(source->defaultWidget()) : nullptr;
  if (!sourceButton) throw std::runtime_error("playlist stays open via source row");
  sourceButton->click();
  auto* loading = menu->findChild<QListWidget*>("studioOnlineMusicTracks");
  if (!loading || loading->count()!=1 || loading->width()<280 ||
      loading->viewport()->height()<loading->fontMetrics().lineSpacing()+12)
    throw std::runtime_error("loading track list is too small for its message");
  wait(450);
  auto* tracks = menu->findChild<QListWidget*>("studioOnlineMusicTracks");
  if (!menu->isVisible() || !tracks || !tracks->isVisible() || tracks->window()==menu ||
      tracks->window()->height()>window.height()/2 || (tracks->count()!=3 || tracks->viewport()->height()<3*tracks->sizeHintForRow(0)))
    throw std::runtime_error("anchored track list and persistent root menu");
  if (!tracks->item(0)->text().startsWith("▶ 1. ") || !tracks->item(0)->font().bold() || !tracks->item(2)->text().startsWith("3. "))
    throw std::runtime_error("track numbers missing");
  [web evaluateJavaScript:@"let rows=document.querySelectorAll('#song-list button'); rows[0].className=''; rows[1].className='z-sel'" completionHandler:nil];
  wait(1200);
  if (tracks->currentRow()!=1 || !tracks->item(1)->text().startsWith("▶ 2. ") || tracks->item(0)->font().bold())
    throw std::runtime_error("now-playing highlight did not follow track change");
  if (const auto out=qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR"); !out.isEmpty()) {
    for (auto mode : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(mode, false);
      QApplication::processEvents();
      tracks->grab().save(out + (mode==ColorSchemePreference::Dark ? "/tracks-dark.png" : "/tracks-light.png"));
    }
  }
  [web evaluateJavaScript:@"rows[1].className=''; rows[0].className='z-sel'" completionHandler:nil];
  tracks->window()->close();
  wait(100);
  const int ambience = app_settings().value("focus/trackVolumes/0", 90).toInt();
  volume->setValue(38);
  if (app_settings().value("focus/radioVolume").toInt() != 38 ||
      app_settings().value("focus/trackVolumes/0", 90).toInt() != ambience)
    throw std::runtime_error("online music volume persists independently of ambience");
  auto* play = panel->findChild<QToolButton*>("studioOnlineMusicPlay");
  if (!play) throw std::runtime_error("play in the music popup");
  play->click();
  const auto read = [&] {
    auto current = std::make_shared<FocusRadioPlayback>();
    QEventLoop loop;
    read_focus_radio_playback(window, [current, guard = QPointer(&loop)](FocusRadioPlayback value) {
      *current = value;
      if (guard) guard->quit();
    });
    QTimer::singleShot(350, &loop, &QEventLoop::quit);
    loop.exec();
    return *current;
  };
  FocusRadioPlayback current;
  for (int i = 0; i < 10; ++i) {
    wait(360);
    current = read();
    if (current.duration == 20 && current.seekable && current.playing && progress->maximum() == 20) break;
  }
  if (current.duration != 20 || !current.seekable || !current.playing || progress->maximum() != 20)
    throw std::runtime_error("native playback exposes duration and a seekable range");
  for (int percent : {0, 58, 100, 38}) {
    volume->setValue(percent);
    [web evaluateJavaScript:@"document.querySelector('audio').volume=.77" completionHandler:nil];
    wait(160);
    auto actual = std::make_shared<double>(-1);
    [web evaluateJavaScript:@"document.querySelector('audio').volume" completionHandler:^(id value, NSError*) {
      if ([value isKindOfClass:NSNumber.class]) *actual = [value doubleValue];
    }];
    wait(120);
    if (std::abs(*actual - percent/100.) > .001) throw std::runtime_error("player volume mismatch");
  }
  progress->setValue(11);
  wait(350);
  current = read();
  if (current.seconds < 11 || current.seconds > 13)
    throw std::runtime_error("music slider seeks through the native bridge");
  if (const auto output = qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR"); !output.isEmpty()) {
    for (auto mode : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(mode, false);
      QApplication::processEvents();
      menu->grab().save(output + (mode == ColorSchemePreference::Dark ? "/online-music-dark.png" : "/online-music-light.png"));
    }
  }
  menu->hide();
  set_focus_radio_playing(window, false);
  for(int attempt=0;attempt<12;++attempt){
    wait(350);
    auto saved=app_settings().value("focus/radioSession").toMap();
    if(saved.value("seconds").toInt()>=11 && !saved.value("playing").toBool()) break;
  }
  const auto checkpoint=app_settings().value("focus/radioSession").toMap();
  if (checkpoint.value("seconds").toInt()<11 || checkpoint.value("track").toInt()!=0 || checkpoint.value("playing").toBool())
    throw std::runtime_error(QString("paused checkpoint track=%1 time=%2 playing=%3").arg(checkpoint.value("track").toInt()).arg(checkpoint.value("seconds").toInt()).arg(checkpoint.value("playing").toBool()).toStdString());
  // Cover a real close during playback and settings written by older builds.
  set_focus_radio_playing(window, true);
  wait(650);
  if (!read().playing) throw std::runtime_error("fixture must be playing at quit");
  auto midFade = std::make_shared<double>(-1);
  QTimer::singleShot(210, &window, [web, midFade] {
    [web evaluateJavaScript:@"document.querySelector('audio').volume" completionHandler:^(id value, NSError*) {
      if ([value isKindOfClass:NSNumber.class]) *midFade = [value doubleValue];
    }];
  });
  window.close();
  if (read().playing || *midFade < 0 || *midFade >= .38)
    throw std::runtime_error("exiting should attenuate then pause the media");
  auto legacy = checkpoint;
  legacy.insert("playing",true);
  app_settings().setValue("focus/radioSession",legacy);
  MainWindow reopened;
  reopened.show();
  wait(650);
  auto* restoredView=findWeb(findWeb,reinterpret_cast<NSView*>(reopened.winId()));
  if (!restoredView) throw std::runtime_error("saved source opens when a fresh main window starts");
  [restoredView stopLoading];
  restoredView.navigationDelegate=nil;
  [restoredView loadHTMLString:html.toNSString() baseURL:nil];
  wait(900);
  const auto readRestored=[&] {
    auto state=std::make_shared<FocusRadioPlayback>();
    QEventLoop loop;
    read_focus_radio_playback(reopened,[state,guard=QPointer(&loop)](FocusRadioPlayback result){
      *state=result;if(guard)guard->quit();
    });
    QTimer::singleShot(800,&loop,&QEventLoop::quit);loop.exec();return *state;
  };
  if (readRestored().playing) throw std::runtime_error("paused session must remain paused when reopened");
  set_focus_radio_playing(reopened,true);
  wait(850);
  const auto resumed=readRestored();
  if (!resumed.playing || resumed.seconds<checkpoint.value("seconds").toInt() || resumed.seconds>checkpoint.value("seconds").toInt()+2)
    throw std::runtime_error("resumed source starts at saved track position");
  set_focus_radio_playing(reopened,false);
  std::printf("PASS native music popup, independent volume and fixture seek, duration=%lld, seekable=%d\n",
      static_cast<long long>(current.duration), current.seekable);
}

// Measure the actual painted silhouette, independently of PNG source bounds.
static QRect visibleDealerBack(QWidget& cover) {
  const QImage shot=cover.grab().toImage().convertToFormat(QImage::Format_RGB32);
  const QColor bg=shot.pixelColor(0,0);
  int left=shot.width(), top=shot.height(), right=-1, bottom=-1;
  for (int y=0;y<shot.height();++y) {
    const auto* row=reinterpret_cast<const QRgb*>(shot.constScanLine(y));
    for (int x=0;x<shot.width();++x) {
      const auto pixel=row[x];
      if (std::max({std::abs(qRed(pixel)-bg.red()),std::abs(qGreen(pixel)-bg.green()),
                    std::abs(qBlue(pixel)-bg.blue())})<7) continue;
      left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);
    }
  }
  return QRect(QPoint(left,top),QPoint(right,bottom));
}

void check_picker_backing(QWidget* picker) {
  auto* native = reinterpret_cast<NSView*>(picker->winId()).window;
  if (!native || !native.opaque || native.backgroundColor.alphaComponent != 1)
    throw std::runtime_error("picker backing must be opaque");
}

void check_dealer_above_bar(MainWindow& window, QWidget* bar) {
  const auto settle = [] {
    QEventLoop wait;
    QTimer::singleShot(120, &wait, &QEventLoop::quit);
    wait.exec();
  };
  auto* native = reinterpret_cast<NSView*>(bar->winId()).window;
  const auto level = native.level;
  const auto position = bar->pos();
  app_settings().setValue("studio/dealerFlipTutorialSeen", true);
  OpenAiImagesDialog panel(&window, &window, true);
  panel.show_operation(OpenAiImagesDialog::EditTab);
  panel.open_dealer();
  settle();
  auto* board = panel.findChild<QDialog*>("studioDealer");
  if (!board || !board->isVisible()) throw std::runtime_error("dealer not open");
  board->move(position);
  settle();
  const auto verify = [&] {
    NSWindow* front = reinterpret_cast<NSView*>(board->winId()).window;
    NSArray* order = [NSWindow windowNumbersWithOptions:0];
    const auto barIndex = [order indexOfObject:@(native.windowNumber)];
    const auto boardIndex = [order indexOfObject:@(front.windowNumber)];
    qInfo() << "dealer/bar" << boardIndex << barIndex << front.level << native.level
            << board->frameGeometry() << bar->frameGeometry() << position;
    if (!native.visible || !front.visible || barIndex == NSNotFound ||
        boardIndex >= barIndex || front.level < native.level ||
        bar->pos() != position || !board->frameGeometry().intersects(bar->frameGeometry()))
      throw std::runtime_error("dealer must stay above overlapping pinned selection bar");
  };
  verify();
  bar->raise();
  settle();
  verify();
  board->hide();
  settle();
  if (!bar->isVisible() || native.level != level || bar->pos() != position)
    throw std::runtime_error("selection bar restores its level and pin");
  board->show();
  settle();
  verify();
  board->close();
  settle();
  std::puts("PASS native dealer above pinned bar, re-raise, hide and reopen");
}

void check_native_dealer(const QString& temp) {
  QApplication::setStyle(new AppStyle);
  for (auto brand : {"openai", "seed", "grok"}) {
    QMovie loading(QStringLiteral(":/studio/loading/%1.gif").arg(QString::fromLatin1(brand)));
    if (!loading.jumpToFrame(0) || loading.frameCount() != 6 || loading.loopCount() != -1 ||
        loading.currentImage().size() != QSize(384, 384) || loading.currentImage().pixelColor(0, 0).alpha() != 0)
      throw std::runtime_error("bundled pixel loading GIF must keep six frames, a transparent canvas and its loop");
  }
  const bool readme_capture = qEnvironmentVariableIsSet("PATCHY_TEST_README_DEALER");
  if (readme_capture) {
    app_settings().setValue("studio/dealerFlipTutorialSeen", true);
    ThemeManager::instance().set_preference(ColorSchemePreference::Dark, false);
  } else {
    app_settings().remove("studio/dealerFlipTutorialSeen");
  }
  qputenv("OPENAI_API_KEY", "patchy-fixture-no-network");
  qunsetenv("ARK_API_KEY");
  MainWindow window;
  window.show();
  Document document(240,160,PixelFormat::rgba8());
  document.add_pixel_layer("Base",PixelBuffer(240,160,PixelFormat::rgba8()));
  window.add_document_session(std::move(document),temp+"/dealer");
  OpenAiImagesDialog panel(&window,&window,true);
  panel.show_operation(OpenAiImagesDialog::EditTab);
  panel.show();
  auto* parent_expand=panel.findChild<QButtonGroup*>("aiSelectionExpansion");
  auto* parent_scope=panel.findChild<QWidget*>("removeReferenceScope")->findChild<QButtonGroup*>();
  parent_expand->button(2)->click();
  parent_scope->button(2)->click();
  panel.findChild<QPushButton*>("imageDispatchModels")->click();
  auto* board = panel.findChild<QDialog*>("studioDealer");
  if (!board) throw std::runtime_error("missing dealer");
  QEventLoop loop;
  QTimer::singleShot(250,&loop,&QEventLoop::quit);
  loop.exec();
  auto* expansion=board->findChild<QButtonGroup*>("dealerSelectionExpansion");
  const auto scopes=board->findChildren<QButtonGroup*>("dealerReferenceScope");
  if (!expansion || expansion->checkedId()!=2 || scopes.size()!=1)
    throw std::runtime_error("dealer inherits expansion and shows one shared reference scope");
  auto* scope = scopes.front();
  if (scope->checkedId()!=3 || !board->findChild<QFrame*>("dealerSourceFrame")->isAncestorOf(scope->button(3)))
    throw std::runtime_error("shared whole-image scope belongs to the selection sidebar");
  scope->button(0)->click();
  if (scope->checkedId()!=0 || parent_scope->checkedId()!=2)
    throw std::runtime_error("board scope remains independent of the tools panel");
  auto* frame=board->findChild<QFrame*>("dealerReferenceFrame");
  auto* add=board->findChild<QPushButton*>("dealerAddReference");
  auto* paste=board->findChild<QPushButton*>("dealerPasteReference");
  if (!frame || !frame->isVisible() || !frame->isAncestorOf(add) || !frame->isAncestorOf(paste) ||
      paste->x()-add->geometry().right()>20)
    throw std::runtime_error("empty reference frame groups both actions beside its title");
  QList<QFrame*> visible_cards;
  for (auto* card:board->findChildren<QFrame*>("dealerModel")) if (card->isVisible()) visible_cards.append(card);
  if (visible_cards.size()!=8) throw std::runtime_error("eight default dealer seats");
  if (readme_capture) {
    const auto capture = qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR");
    board->resize(1408, 1100);
    for (int i = 0; i < visible_cards.size(); ++i) {
      auto* choice = visible_cards[i]->findChild<QCheckBox*>();
      choice->setChecked(i == 0 || i == 2 || i == 5);
    }
    QTimer::singleShot(650, &loop, &QEventLoop::quit);
    loop.exec();
    if (capture.isEmpty() || !board->grab().save(capture + "/dealer-readme-dark.png")) {
      throw std::runtime_error("capture the new default dealer cards");
    }
    return;
  }
  auto* capacity = board->findChild<QComboBox*>("dealerSeatCount");
  if (!capacity) throw std::runtime_error("missing seat count");
  for (int count : {1, 2, 3, 4, 5, 6, 7, 8}) {
    capacity->setCurrentIndex(count - 1);
    QApplication::processEvents();
    QSet<int> rows;
    int visible = 0;
    for (auto* card : visible_cards) {
      if (!card->isVisible()) continue;
      ++visible;
      rows.insert(card->y());
    }
    if (visible != count || rows.size() != (count <= 4 ? 1 : 2))
      throw std::runtime_error("seat count or rows disagree with toolbar choice");
  }
  const auto cardFor = [&visible_cards](const char* tag) -> QFrame* {
    for (auto* card : visible_cards)
      if (card->findChild<QCheckBox*>()->accessibleName().contains(tag)) return card;
    throw std::runtime_error("missing expected model");
  };
  auto* first = cardFor("sunburst");
  auto* last = visible_cards.back();
  auto* black = cardFor("gemini");
  auto* front = first->findChild<QWidget*>("dealerCardBack");
  auto* back = black->findChild<QWidget*>("dealerCardBack");
  auto* prompt = board->findChild<QPlainTextEdit*>("dealerPrompt");
  if (!front || !back) throw std::runtime_error("dealer cards have a portrait side");
  if (!prompt || frame->geometry().right() >= prompt->geometry().left() || frame->width() >= prompt->width())
    throw std::runtime_error("reference tray belongs to the left of the wider prompt");
  for (auto* card : visible_cards)
    if (card->height() != card->width() * 7 / 5)
      throw std::runtime_error("all dealer cards keep the fixed ratio");
  if (board->screen()->availableGeometry().height() >= 822 &&
      board->screen()->availableGeometry().width() >= 1040 &&
      board->findChild<QScrollArea*>()->verticalScrollBar()->maximum() != 0)
    throw std::runtime_error(QStringLiteral("two rows must fit: desktop %1 × %2, board %3 × %4, card %5 × %6, overflow %7")
        .arg(board->screen()->availableGeometry().width()).arg(board->screen()->availableGeometry().height())
        .arg(board->width()).arg(board->height()).arg(first->width()).arg(first->height())
        .arg(board->findChild<QScrollArea*>()->verticalScrollBar()->maximum()).toStdString());
  const auto widthLimit = board->width();
  board->resize(widthLimit + 100, board->height());
  QApplication::processEvents();
  if (board->width() <= widthLimit) throw std::runtime_error("dealer can widen");
  for (auto* card : visible_cards)
    if (card->height() != card->width()*7/5) throw std::runtime_error("resizing distorted a card");
  board->resize(widthLimit - 80, board->height());
  QApplication::processEvents();
  if (board->width() >= widthLimit) throw std::runtime_error("dealer can narrow");
  board->resize(widthLimit, board->height());
  QTimer::singleShot(510, &loop, &QEventLoop::quit);
  loop.exec();
  for(auto* card:visible_cards) {
    const bool checked=card->findChild<QCheckBox*>()->isChecked();
    if(card->findChild<QWidget*>("dealerCardBack")->isVisible()==checked)
      throw std::runtime_error("a face-up card must be selected");
  }
  const auto capture = qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR");
  if (!capture.isEmpty()) {
    const auto previousSize=board->size();
    board->resize(1408,1152);
    QList<QCheckBox*> demoCards;
    for (int i : {2, 5, 7}) {
      auto* check=visible_cards[i]->findChild<QCheckBox*>();
      if (!check->isChecked()) {check->setChecked(true);demoCards.append(check);}
    }
    QTimer::singleShot(500,&loop,&QEventLoop::quit);
    loop.exec();
    for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme, false);
      QApplication::processEvents();
      board->grab().save(capture + (scheme == ColorSchemePreference::Light ? "/dealer-light.png" : "/dealer-dark.png"));
    }
    board->resize(previousSize);
    for(auto* check:demoCards) check->setChecked(false);
  }
  if (!capture.isEmpty()) {
    QList<QCheckBox*> flipped;
    for (auto* card : visible_cards) {
      auto* check = card->findChild<QCheckBox*>();
      if (!check->isChecked()) { check->setChecked(true); flipped.append(check); }
    }
    QTimer::singleShot(470, &loop, &QEventLoop::quit); loop.exec();
    for (auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme,false);
      QApplication::processEvents();
      for (auto* card : visible_cards) {
        auto* check=card->findChild<QCheckBox*>();
        auto* status=card->findChild<QLabel*>("dealerResultStatus");
        auto* version=card->findChild<QPushButton*>("dealerVersion");
        const int gap=version->mapTo(card,QPoint()).x()-check->mapTo(card,QPoint(check->width(),0)).x();
        if (gap!=6 || version->width()<=0) throw std::runtime_error("model label must clear checkbox by six pixels on every card");
        const auto statusBottom=status->mapTo(card,status->rect().bottomLeft()).y();
        if (!check->text().isEmpty() || statusBottom > card->height()*.88)
          throw std::runtime_error("checkbox label or status intrudes into ornamental rails");
      }
      board->grab().save(capture + (scheme==ColorSchemePreference::Light?"/eight-fronts-light.png":"/eight-fronts-dark.png"));
    }
    if (qEnvironmentVariableIsSet("PATCHY_TEST_ALL_DECK_THEMES")) {
      auto& manager = ThemeManager::instance();
      QStringList themes{"light","dark","system"};
      themes.append(bundled_theme_file_names());
      QHash<QWidget*, QImage> defaultBacks;
      for (const auto& name : themes) {
        if (name=="light" || name=="dark" || name=="system") {
          manager.set_preference(name=="system" ? ColorSchemePreference::FollowSystem :
                                 name=="light" ? ColorSchemePreference::Light : ColorSchemePreference::Dark, false);
        } else {
          const auto id = kBundledThemeIdPrefix + name;
          const auto loaded = load_theme_by_id(id);
          if (!loaded.theme) throw std::runtime_error("bundled theme missing");
          manager.set_custom_theme(id,*loaded.theme,false);
        }
        for (int state : {0,1,2}) {
          const bool face=state!=0;
          for (int i=0;i<visible_cards.size();++i) visible_cards[i]->findChild<QCheckBox*>()->setChecked(face && (state!=2 || i%2==0));
          QElapsedTimer timeout;
          timeout.start();
          while (std::any_of(visible_cards.begin(), visible_cards.end(), [](QWidget* card) {
            auto* flip=card->findChild<QVariantAnimation*>(QString(),Qt::FindDirectChildrenOnly);
            return flip && flip->state()==QAbstractAnimation::Running;
          })) {
            if (timeout.elapsed()>10000) throw std::runtime_error("card flip did not finish");
            QTimer::singleShot(25,&loop,&QEventLoop::quit); loop.exec();
          }
          for (auto* card : visible_cards) {
            auto* cover=card->findChild<QWidget*>("dealerCardBack");
            if (cover->isVisible()==card->findChild<QCheckBox*>()->isChecked()) throw std::runtime_error("card artwork visibility mismatch");
            const int index=visible_cards.indexOf(card);
            const auto position=card->mapTo(board,QPoint());
            if (position.y()!=visible_cards[index/4*4]->mapTo(board,QPoint()).y() ||
                position.x()!=visible_cards[index%4]->mapTo(board,QPoint()).x() ||
                card->findChild<QFrame*>("dealerFace")->geometry()!=first->findChild<QFrame*>("dealerFace")->geometry())
              throw std::runtime_error("card bodies disagree on their grid edges");
            const auto shot=card->grab().toImage();
            if (shot.isNull() || shot.width()*7/5-shot.height()>3) throw std::runtime_error("card render failed");
          }
          if (!face) {
            for (auto* card : visible_cards) {
              auto* cover=card->findChild<QWidget*>("dealerCardBack");
              const auto edges=visibleDealerBack(*cover);
              const QRect body=card->findChild<QFrame*>("dealerFace")->geometry();
              const auto dpr=cover->devicePixelRatioF();
              const QRect expected(qRound(body.x()*dpr),qRound(body.y()*dpr),
                                   qRound(body.width()*dpr),qRound(body.height()*dpr));
              if (std::max({std::abs(edges.left()-expected.left()),std::abs(edges.right()-expected.right()),
                            std::abs(edges.top()-expected.top()),std::abs(edges.bottom()-expected.bottom())})>1)
                throw std::runtime_error("default card edge differs from its face");
              const auto shot=cover->grab().toImage();
              const auto ink=shot.copy(expected.adjusted(expected.width()/10,expected.height()/10,
                                                        -expected.width()/10,-expected.height()/10));
              if (!defaultBacks.contains(card)) defaultBacks.insert(card, ink);
              else if (defaultBacks.value(card) != ink) throw std::runtime_error("theme changed a model's default card artwork");
            }
          }
          if (!board->grab().save(capture+"/audit-"+name+(state==2?"-mixed.jpg":face?"-front.jpg":"-back.jpg")))
            throw std::runtime_error("could not capture theme for inspection");
        }
      }
      manager.set_preference(ColorSchemePreference::Dark,false);
      std::printf("PASS %lld theme modes, eight cards, front and back\n",static_cast<long long>(themes.size()));
    }
    for (auto* check : flipped) check->setChecked(false);
    QTimer::singleShot(470, &loop, &QEventLoop::quit); loop.exec();
  }
  const auto clickBlank = [first] {
    const auto pos = QPoint(4, first->height()/2);
    for (const auto kind : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
      QMouseEvent event(kind, pos, first->mapToGlobal(pos), Qt::LeftButton,
                        kind == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(first, &event);
    }
  };
  clickBlank();
  QTimer::singleShot(420, &loop, &QEventLoop::quit);
  loop.exec();
  if (!front->isVisible() || first->findChild<QCheckBox*>()->isChecked())
    throw std::runtime_error("clicking the front outside controls turns it back and clears the checkmark");
  clickBlank();
  QTimer::singleShot(420, &loop, &QEventLoop::quit);
  loop.exec();
  if (front->isVisible() || !first->findChild<QCheckBox*>()->isChecked())
    throw std::runtime_error("clicking the back opens and selects a configured card");
  auto* results=first->findChild<QListWidget*>();
  for(int i=0;i<4;++i) results->addItem(QString(45,'X'));
  for (int width : {850,1060,1250}) {
    board->resize(width,board->height());
    QApplication::processEvents();
    QApplication::processEvents();
    if (std::abs(first->width()-last->width())>1) throw std::runtime_error("model cards must be equal across window sizes");
  }
  int titles = 0;
  for (auto* label : board->findChildren<QLabel*>())
    if (label->text() == board->windowTitle() && QFontInfo(label->font()).pixelSize() >= 22) ++titles;
  if (titles != 1 || reinterpret_cast<NSView*>(board->winId()).window.titleVisibility != NSWindowTitleHidden)
    throw std::runtime_error("dealer must have one large visible title");
  auto* thumbnail = board->findChild<QLabel*>("dealerRangePreview");
  if (!thumbnail) throw std::runtime_error("missing selection preview");
  const auto initialPreview = thumbnail->pixmap().cacheKey();
  SelectionSnapshot selection;
  selection.selection = QRegion(QRect(30,15,68,32));
  window.recall_openai_selection(window.openai_target_session_id(),selection);
  QTimer::singleShot(250,&loop,&QEventLoop::quit);
  loop.exec();
  if (thumbnail->pixmap().cacheKey() == initialPreview || !board->isVisible())
    throw std::runtime_error("live selection preview did not refresh");
  QImage reference(80,40,QImage::Format_RGB32);
  reference.fill(Qt::gray);
  panel.add_reference_for_testing(reference, "border-check");
  auto* tray = board->findChild<QFrame*>("dealerReferenceFrame");
  if (!tray || !tray->isVisible()) throw std::runtime_error("missing reference frame");
  for (auto mode : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
    ThemeManager::instance().set_preference(mode, true);
    QApplication::processEvents();
    const QImage pixels = tray->grab().toImage();
    const int x = pixels.width()/2, y = pixels.height()/2;
    if (qEnvironmentVariableIsSet("PATCHY_TEST_CAPTURE_DIR")) pixels.save(qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR") + (mode == ColorSchemePreference::Dark ? "/tray-dark.png" : "/tray-light.png"));
    const auto edge = theme().field_border;
    const auto distance = [edge](QColor c) {
      return std::abs(c.red()-edge.red()) + std::abs(c.green()-edge.green()) + std::abs(c.blue()-edge.blue());
    };
    const int tolerance = std::max(3, distance(theme().field_bg_large)/3);
    // At fractional scale the outer stroke covers adjacent physical pixels.
    for (const QPoint at : {QPoint(x,0), QPoint(0,y), QPoint(x,pixels.height()-1), QPoint(pixels.width()-1,y)}) {
      const QPoint inward((at.x()==0)-(at.x()==pixels.width()-1), (at.y()==0)-(at.y()==pixels.height()-1));
      if (std::min(distance(pixels.pixelColor(at)), distance(pixels.pixelColor(at+inward))) > tolerance)
        throw std::runtime_error("incomplete themed reference border");
    }
  }
  NSWindow* floating = reinterpret_cast<NSView*>(board->winId()).window;
  NSButton* close = [floating standardWindowButton:NSWindowCloseButton];
  if (!floating || !floating.movable || floating.sheetParent || !close || close.hidden || !close.enabled ||
      board->isModal() || !window.isEnabled()) throw std::runtime_error("native dealer chrome");
  const auto original = floating.frame.origin;
  [floating setFrameOrigin:NSMakePoint(original.x+16,original.y+8)];
  if (std::abs(floating.frame.origin.x-original.x)<8) throw std::runtime_error("floating dealer movement");
  [close performClick:nil];
  QApplication::processEvents();
  if (board->isVisible()) throw std::runtime_error("native dealer close");
  std::puts("PASS native movable non-modal dealer and system close");
}
void check_export_lift_path(QWidget* window, QRect canvas, QRect landing) {
  NSView* host = reinterpret_cast<NSView*>(window->winId());
  for (NSView* view in [host.subviews reverseObjectEnumerator]) {
    for (CALayer* layer in view.layer.sublayers) {
      if (![layer.name isEqual:@"patchy.export.lift"]) continue;
      NSArray* positions = ((CAKeyframeAnimation*)[layer animationForKey:@"position"]).values;
      NSArray* sizes = ((CAKeyframeAnimation*)[layer animationForKey:@"bounds"]).values;
      auto frame = [&](NSUInteger i) {
        const auto center = [positions[i] pointValue];
        const auto size = [sizes[i] rectValue].size;
        NSRect local = NSMakeRect(center.x-size.width/2, center.y-size.height/2, size.width, size.height);
        NSRect inHost = [view convertRect:local toView:host];
        const double scale = window->devicePixelRatioF() / host.window.backingScaleFactor;
        double top = host.isFlipped ? NSMinY(inHost)-NSMinY(host.bounds) : NSMaxY(host.bounds)-NSMaxY(inHost);
        return QRectF((NSMinX(inHost)-NSMinX(host.bounds))/scale, top/scale,
                      NSWidth(inHost)/scale, NSHeight(inHost)/scale);
      };
      auto aligned = [](QRectF a,QRectF b) {
        return QLineF(a.topLeft(),b.topLeft()).length()<3 && QLineF(a.bottomRight(),b.bottomRight()).length()<3;
      };
      if (!aligned(frame(0),canvas)) throw std::runtime_error("native lift did not start on visible canvas pixels");
      bool lifted = false;
      for (NSUInteger i=1; i<positions.count/2; ++i) {
        const auto box = frame(i);
        if (box.width() >= canvas.width()*1.048 &&
            std::abs(box.center().x()-QRectF(canvas).center().x())<2) lifted = true;
      }
      if (!lifted) throw std::runtime_error("missing in-place five percent lift");
      if (!aligned(frame(positions.count-1),landing)) throw std::runtime_error("native landing missed actual window card");
      return;
    }
  }
  throw std::runtime_error("missing native export trajectory");
}
double export_lift_position(QWidget* window, bool archive) {
  NSView* host = reinterpret_cast<NSView*>(window->winId());
  for (NSView* view in host.subviews)
    for (CALayer* layer in view.layer.sublayers)
      if ([layer.name isEqual:(archive ? @"patchy.export.archive" : @"patchy.export.lift")] && layer.presentationLayer)
        return ((CALayer*)layer.presentationLayer).position.x;
  return -1.;
}
namespace {
void check_transparent_dock_hit_area(MainWindow& window) {
  auto* dock = window.findChild<QDockWidget*>("studio.propertiesDock");
  auto* hit = window.findChild<QWidget*>("qt_qmainwindow_extended_splitter", Qt::FindDirectChildrenOnly);
  if (!dock || !hit) throw std::runtime_error("Dock separator fixture missing");
  const auto bounds = hit->geometry();
  const auto mask = hit->mask();
  const bool hidden = hit->isHidden();
  // Nested dock moves can place the masked resize target over the title and
  // its controls. Their visible pixels must survive the hit area above them.
  const QRect sample(dock->x() + 90, dock->y() + 2, 6, 75);
  const auto before = window.grab(sample).toImage();
  hit->setGeometry(sample);
  hit->setMask(QRegion(2, 0, 2, sample.height()));
  hit->show();
  hit->raise();
  const auto after = window.grab(sample).toImage();
  hit->setGeometry(bounds);
  hit->setMask(mask);
  hit->setVisible(!hidden);
  if (before != after) throw std::runtime_error("Dock resize target painted over panel");
}

void check_display(MainWindow& window, const QString& capture, bool editor) {
  // Cocoa commits view layout and handles maximise/restore asynchronously.
  for (int attempt = 0; attempt < 6; ++attempt) {
    QEventLoop events;
    QTimer::singleShot(150, &events, &QEventLoop::quit);
    events.exec();
    NSWindow* native = [reinterpret_cast<NSView*>(window.winId()) window];
    if (!native || !native.isVisible) continue;
    if (QProcess::execute("/usr/sbin/screencapture",
                          {"-x", "-o", "-l", QString::number(native.windowNumber), capture}) != 0)
      throw std::runtime_error("Could not capture the test window");
    const QImage shot = QImage(capture).convertToFormat(QImage::Format_RGB32);
    int logo = 0, canvas = 0, samples = 0;
    for (int y = 50; y < shot.height() - 10; y += 4) {
      const auto* row = reinterpret_cast<const QRgb*>(shot.constScanLine(y));
      for (int x = 10; x < shot.width() - 10; x += 4) {
        const QRgb pixel = row[x];
        if (qRed(pixel) > 205 && qGreen(pixel) > 135 && qGreen(pixel) < 220 && qBlue(pixel) < 60) ++logo;
        if (qRed(pixel) < 95 && qGreen(pixel) > 150 && qBlue(pixel) > 150) ++canvas;
        ++samples;
      }
    }
    if (attempt == 5) {
      std::fprintf(stderr, "Window %d × %d, %d logo and %d canvas samples of %d\n",
                   shot.width(), shot.height(), logo, canvas, samples);
      if (const auto output = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !output.isEmpty())
        shot.save(output + "/native-display-failure.png");
    }
    // After the last tab closes, the recent-files thumbnail can also contain
    // the fixture colour. Check the live Home button and the displayed logo.
    const auto* open = window.findChild<QWidget*>("startPanelOpenButton");
    if (open && open->isVisible() == !editor && samples &&
        (editor ? canvas > samples / 100 : logo > samples / 1000))
      return;
  }
  throw std::runtime_error(editor ? "Canvas pixels missing from native window" : "Home screen missing from native window");
}
} // namespace

void verify_native_studio_window(const QString& temp) {
  ThemeManager::instance().set_preference(ColorSchemePreference::Dark, false);
  MainWindow window;
  window.resize(1100, 760);
  window.show();
  const auto shot = temp + "/window.png";
  check_display(window, shot, false);
  auto* native = [reinterpret_cast<NSView*>(window.winId()) window];
  NSButton* theme = nil;
  NSButton* locale = nil;
  for (NSTitlebarAccessoryViewController* accessory in native.titlebarAccessoryViewControllers) {
    for (NSView* control in accessory.view.subviews) {
      if (![control isKindOfClass:[NSButton class]]) continue;
      NSButton* button = (NSButton*)control;
      if ([button.identifier isEqualToString:@"patchy.title.theme"]) theme = button;
      if (button.action == NSSelectorFromString(@"toggleLocale:")) locale = button;
    }
  }
  if (!theme || !theme.image || !locale || NSMaxX(theme.frame) > NSMinX(locale.frame))
    throw std::runtime_error("Theme button missing or not to the left of language");
  const auto oldScale=stored_gui_scale_percent();
  auto* homeScale=window.findChild<QSpinBox*>("homeInterfaceScale");
  if (!homeScale || homeScale->value()!=oldScale) throw std::runtime_error("Home scale field missing");
  bool nativePreferences=false;
  QTimer::singleShot(300,[&] {
    auto* dialog=window.findChild<QDialog*>("patchyPreferencesDialog");
    if(!dialog)return;
    NSWindow* prefs=[reinterpret_cast<NSView*>(dialog->winId()) window];
    NSButton* close=[prefs standardWindowButton:NSWindowCloseButton];
    auto* scale=dialog->findChild<QSpinBox*>("preferencesGuiScaleSpin");
    auto* edit=scale?scale->findChild<QLineEdit*>():nullptr;
    nativePreferences=prefs && close && !close.hidden && NSMinX(close.frame)<50 &&
        [prefs.title isEqualToString:dialog->windowTitle().toNSString()] &&
        edit && edit->width() > edit->fontMetrics().horizontalAdvance(scale->text())+3;
    if(const auto out=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty()) {
      QProcess::execute("/usr/sbin/screencapture",{"-x","-o","-l",QString::number(prefs.windowNumber),out+"/preferences.png"});
    }
    dialog->reject();
  });
  auto* preferences=window.findChild<QAction*>("studioInterfaceSettings");
  if(!preferences)throw std::runtime_error("Preferences shortcut missing");
  preferences->trigger();
  if(!nativePreferences)throw std::runtime_error("Native preferences geometry or percentage text clipped");
  const auto targetScale=oldScale==150?125:150;
  auto* scaleButton=(NSPopUpButton*)nil;
  for(NSTitlebarAccessoryViewController* accessory in native.titlebarAccessoryViewControllers)
    for(NSView* view in accessory.view.subviews)
      if([view isKindOfClass:[NSPopUpButton class]]) scaleButton=(NSPopUpButton*)view;
  if(!scaleButton)throw std::runtime_error("Missing title bar scale control");
  StudioControls::instance().set_scale(targetScale);QApplication::processEvents();
  const auto expectedRatio = native.backingScaleFactor * targetScale / 100.;
  if (std::abs(window.windowHandle()->devicePixelRatio() - expectedRatio) > .02)
    throw std::runtime_error("Open window did not adopt the new UI pixel scale");
  if(![scaleButton.itemArray.firstObject.title isEqualToString:[NSString stringWithFormat:@"%d%%",targetScale]])
    throw std::runtime_error("Native scale percentage did not update");
  StudioControls::instance().set_scale(oldScale);QApplication::processEvents();
  [theme performClick:nil];
  if (ThemeManager::instance().preference() != ColorSchemePreference::Light)
    throw std::runtime_error("Title button did not select light theme");
  [theme performClick:nil];
  if (ThemeManager::instance().preference() != ColorSchemePreference::Dark)
    throw std::runtime_error("Title button did not select dark theme");
  QImage fixture(640, 420, QImage::Format_RGB32);
  fixture.fill(QColor(20, 190, 200));
  const auto path = temp + "/canvas.png";
  if (!fixture.save(path)) throw std::runtime_error("Could not write canvas fixture");
  window.open_command_line_files({path});
  check_display(window, shot, true);
  check_transparent_dock_hit_area(window);
  auto* home = window.findChild<QAbstractButton*>("studioHomeButton");
  auto* resume = window.findChild<QAbstractButton*>("startPanelReturnButton");
  if (!home || !resume) throw std::runtime_error("Home navigation buttons missing");
  const QPoint homeCenter = home->mapTo(&window, home->rect().center());
  home->click();
  check_display(window, shot, false);
  if (!resume->isVisible() || (resume->mapTo(&window, resume->rect().center()) - homeCenter).manhattanLength() > 2)
    throw std::runtime_error("Back control did not replace Home at its on-screen position");
  resume->click();
  check_display(window, shot, true);
  home->click();
  window.open_command_line_files({path});
  check_display(window, shot, true);
  window.showMaximized();
  check_display(window, shot, true);
  window.showNormal();
  window.resize(1010, 680);
  check_display(window, shot, true);
  auto* close = window.findChild<QAction*>("fileCloseAction");
  if (!close) throw std::runtime_error("Close action missing");
  close->trigger();
  check_display(window, shot, false);
  std::puts("PASS native welcome, canvas, maximise, restore and return to welcome");
}
} // namespace patchy::ui
