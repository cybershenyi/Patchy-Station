#include "ui/display_mip_metal.hpp"
#include "ui/canvas_widget_shared.hpp"
#include <QScreen>
#include "ui/text_render.hpp"
#include "ui/startup_layout_guard.hpp"
#include "ui/qt_paths.hpp"
#include "ui/dealer_card_artwork.hpp"
#include "../unicode_path_names.hpp"
#include "ui/edit_conversions.hpp"
#include "ui/zoomable_image_preview.hpp"
#include "core/layer_metadata.hpp"
#include "ui/tool_palette_footer.hpp"
#include "ui/studio_dock_columns.hpp"
#include "ui/music_title.hpp"
#include <QProcess>
#include <QTcpServer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTcpSocket>
#include "ui/color_panel.hpp"
#include "ui/project_ledger.hpp"
#include "ui/sound_effects.hpp"
#include "ui/assistant_date_edit.hpp"
#include <QColorSpace>
#include "ui/studio_workspace_backup.hpp"
#include "ui/export_metadata_editor.hpp"
#include "ui/edit_session_clock.hpp"
#include "formats/metadata/metadata_containers.hpp"
#include <QHeaderView>
#include <QtEndian>
#include <QJsonDocument>
#include <QJsonArray>
#include "ui/ultimate_big_bang.hpp"
#include "ui/ocr_recognition.hpp"
#include <QStatusBar>
#include "ui/layer_list_widget.hpp"
#include "core/gradient_fill_drag.hpp"
#include "core/layer_render_utils.hpp"
#include "core/smart_filter.hpp"
#include "core/smart_object.hpp"
#include "core/vector_shape.hpp"
#include "psd/psd_document_io.hpp"
#include "psd/psd_text_runs.hpp"
#include "render/compositor.hpp"
#include "ui/app_settings.hpp"
#include <algorithm>
#include "ui/hotkey_editor.hpp"
#include "ui/hotkey_sets.hpp"
#include "ui/appearance_properties.hpp"
#include "ui/canvas_widget.hpp"
#include "ui/document_float_window.hpp"
#include "ui/document_file_rename.hpp"
#include "ui/dialog_utils.hpp"
#include "ui/document_recovery.hpp"
#include "ui/image_document_io.hpp"
#include "ui/image_save_option_keys.hpp"
#include "ui/image_save_options_dialog.hpp"
#include "ui/localization.hpp"
#include "ui/main_window.hpp"
#include "ui/new_layer_dialog.hpp"
#include "ui/ocr_clipboard.hpp"
#include "ui/openai_images_dialog.hpp"
#include "ui/proof_watermark.hpp"
#include "ui/recent_file_list.hpp"
#include "ui/scratch_location.hpp"
#include "ui/shape_appearance_dialog.hpp"
#include "ui/start_panel.hpp"
#include "ui/studio_controls.hpp"
#include "ui/studio_layout.hpp"
#include "ui/studio_paint_picker.hpp"
#include "ui/studio_workspace_backup.hpp"
#include "ui/text_document.hpp"
#include "ui/text_font_service.hpp"
#include "ui/update_available_dialog.hpp"
#include "ui/update_checker.hpp"
#include "ui/text_layout.hpp"
#include <QRawFont>
#include "ui/theme_manager.hpp"
#include "ui/theme_qss.hpp"
#include "ui/theme_file.hpp"
#include "ui/theme_palette.hpp"
#include "ui/photo_critique.hpp"
#include "ui/options_flow_layout.hpp"
#include "ui/canvas_assistant.hpp"
#include <QTimeZone>
#include "ui/web_export.hpp"
#include "ui/zoomable_image_preview.hpp"
#include <QApplication>
#include <QBuffer>
#include <QButtonGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QDrag>
#include <QDropEvent>
#include <QEvent>
#include <QEventLoop>
#include <QImageReader>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QFontComboBox>
#include <QFontDatabase>
#include "ui/font_display_names.hpp"
#include "ui/font_picker.hpp"
#include "ui/app_style.hpp"
#include <QGraphicsOpacityEffect>
#include <QGraphicsView>
#include <QScrollBar>
#include "ui/tool_cursors.hpp"
#include <QInputDialog>
#include <QProgressBar>
#include <QTextBrowser>
#include <QInputMethodEvent>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QShortcutEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTabBar>
#include <QTableWidget>
#include <QStyleOptionComboBox>
#include <QStyleOptionSpinBox>
#include <QVersionNumber>
#include <QTabWidget>
#include <QGridLayout>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextEdit>
#include <QTextLayout>
#include <QTimer>
#include <QThread>
#include <QToolBar>
#include <QContextMenuEvent>
#include <QToolButton>
#include <QTreeWidget>
#include <QUuid>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <iostream>

namespace patchy::ui {
double export_lift_position(QWidget* window, bool archive = false);
void check_export_lift_path(QWidget* window, QRect canvas, QRect landing);
void send_native_cmd_q(QWidget*);
void check_native_dealer(const QString& temp);
void check_picker_backing(QWidget*);
void check_dealer_above_bar(MainWindow&, QWidget*);
void check_native_online_music();
void verify_native_studio_window(const QString& temp);
static void require(bool ok, const char *why) {
  if (!ok)
    throw std::runtime_error(why);
}
class StudioActionTest {
public:
  static void check_custom_layer_label() {
    MainWindow window;
    window.show();
    Document data(32, 32, PixelFormat::rgba8());
    const auto id = data.add_pixel_layer("Label fixture", PixelBuffer(32, 32, PixelFormat::rgba8())).id();
    window.add_document_session(std::move(data), QStringLiteral("Label fixture"));
    window.select_layers_in_layer_list({id}, id);
    const auto getLayer = [&]() -> const Layer& { return *std::as_const(window.document()).find_layer(id); };
    QMenu menu(&window);
    window.populate_layer_color_actions(&menu);
    require(menu.findChild<QAction*>("layerAddCustomColorAction"), "color menu offers a custom picker");
    window.set_selected_layers_color(kLayerColorNone, QStringLiteral("#1BAA99"));
    require(getLayer().metadata().at(kLayerMetadataCustomLabel) == "#1BAA99", "apply an RGB swatch to the selected layer");
    QMetaObject::invokeMethod(&menu, "aboutToShow");
    require(std::ranges::any_of(menu.actions(), [](const auto* action) {
      return action->property("patchyCustomLayerLabel").toString() == "#1BAA99" && action->isChecked();
    }), "reopened menu shows the selected swatch");
    window.set_selected_layers_color(kLayerColorBlue);
    require(getLayer().color_label() == kLayerColorBlue &&
                !getLayer().metadata().contains(kLayerMetadataCustomLabel),
            "standard colors replace the custom swatch");
    window.undo();
    require(getLayer().metadata().at(kLayerMetadataCustomLabel) == "#1BAA99", "undo restores the custom swatch");
    std::cout << "PASS custom layer color menu, replacement and undo" << std::endl;
  }

  // The test driver supplies a loopback fixture which waits for both requests before replying.
  static void time_export(const QString& dir, const QString& path) {
    MainWindow window;
    window.show();
    app_settings().setValue("studio/imageExportRoot", dir);
    window.open_document_path(path);
    require(window.has_active_document(),"open performance fixture");
    QApplication::processEvents();
    QElapsedTimer clock;
    qint64 first=-1, landing=-1;
    QTimer probe;
    probe.setTimerType(Qt::PreciseTimer);
    QObject::connect(&probe,&QTimer::timeout,&window,[&] {
      if (first<0 && export_lift_position(&window)>=0) first=clock.elapsed();
      auto* card=window.findChild<QFrame*>("quickExportCard");
      if (landing<0 && card && card->isVisible()) landing=clock.elapsed();
    });
    clock.start();
    probe.start(8);
    window.studio_quick_export(false);
    const auto written=clock.elapsed();
    QEventLoop finish;
    QTimer::singleShot(1200,&finish,&QEventLoop::quit);
    finish.exec();
    require(first>=0 && landing>=0,"observed native flight and landing");
    std::cout<<"First observed flight "<<first<<" ms, landed "<<landing<<" ms, export returned "<<written<<" ms\n";
  }
  static void verify_tile_target(MainWindow& window, CanvasWidget* originalCanvas, CanvasWidget* currentCanvas) {
    {
      auto* first = window.session_for_canvas(originalCanvas);
      auto* chosen = window.session_for_canvas(currentCanvas);
      require(first && chosen && first->float_window && chosen->float_window, "AI tile sessions exist");
      const auto firstCount = first->document.layers().size();
      const auto chosenCount = chosen->document.layers().size();
      window.activate_document_session(*chosen);
      currentCanvas->select_all();
      QEvent focusReturn(QEvent::WindowActivate);
      QApplication::sendEvent(first->float_window, &focusReturn);
      require(window.canvas_ == currentCanvas, "AI panel focus return preserves selected tile");
      window.activate_document_tab(window.document_tabs_->currentIndex());
      std::int64_t owner = -1;
      QRect area;
      QImage pixels, coverage;
      QString error;
      require(window.openai_masked_source(&owner, &area, &pixels, &coverage, &error) &&
              owner == chosen->session_id && area == QRect(0, 0, 48, 30), "AI reads the selected tile");
      window.activate_document_session(*first);
      pixels.fill(Qt::red);
      require(window.add_openai_masked_layers(owner, {pixels}, area, coverage, "Tile result") == 1 &&
              first->document.layers().size() == firstCount && chosen->document.layers().size() == chosenCount + 1,
              "AI result follows submission even after changing tiles");
    }
  }

  static void check_tile_ai() {
    MainWindow window;
    window.show();
    Document first(80,60,PixelFormat::rgba8());
    first.add_pixel_layer("Base", PixelBuffer(80,60,PixelFormat::rgba8()));
    window.add_document_session(std::move(first),"First");
    auto* originalCanvas = window.canvas_;
    Document second(48,30,PixelFormat::rgba8());
    second.add_pixel_layer("Unsaved", PixelBuffer(48,30,PixelFormat::rgba8()));
    window.add_document_session(std::move(second),"Second");
    auto* currentCanvas = window.canvas_;
    window.tile_float_windows();
    verify_tile_target(window, originalCanvas, currentCanvas);
    std::cout << "PASS tiled AI submission and return" << std::endl;
  }

  static void check_external_ai(const QString& dir) {
    MainWindow w;
    w.show();
    app_settings().setValue("studio/imageExportRoot", dir);
    QImage sample(100,80,QImage::Format_RGB32);
    sample.fill(Qt::red);
    require(sample.save(dir+"/source.png"), "save fixture");
    w.open_document_path(dir+"/source.png");
    PixelBuffer mask(40,30,PixelFormat::gray8());
    std::fill(mask.data().begin(),mask.data().end(),std::uint8_t{255});
    mask.row(5)[5]=0;
    w.canvas_->set_selection_from_coverage(QRect(10,12,40,30),mask);
    const auto owner=w.session().session_id;
    auto* cmd=w.hotkey_registry_.find_command("layer.external_ai_selection");
    require(cmd && cmd->action, "external AI shortcut");
    w.recording_name_ = "Handoff";
    cmd->action->trigger();
    w.recording_name_.clear();
    const auto steps = w.recorded_actions_.value("Handoff").toList();
    require(steps.size()==1 && steps.front().toMap().value("id")=="layer.external_ai_selection", "record one handoff command");
    QImage png(dir+"/AI-Selection.png");
    require(png.size()==QSize(40,30) && png.pixelColor(0,0)==QColor(Qt::red)
        && png.pixelColor(5,5).alpha()==0, "unblended selection PNG");
    require(w.session().session_id!=owner && w.session().smart_object_link
        && w.document().width()==40 && w.document().height()==30, "open smart contents");
    auto* card = w.findChild<QWidget*>("quickExportCard");
    require(card != nullptr, "show quick export card");
    for (auto theme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(theme, false);
      QApplication::processEvents();
      require(!card->grab().isNull(), "render export card");
      auto dirPath = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if (!dirPath.isEmpty()) card->grab().save(dirPath + (theme == ColorSchemePreference::Light ? "/light.png" : "/dark.png"));
    }
    require(w.save_document() && w.close_active_document() && w.session().session_id == owner, "return from smart contents");
    const auto& doc = std::as_const(w.document());
    require(doc.layers().size()==2 && doc.active_layer_id().has_value(), "retain original layer");
    auto* result = doc.find_layer(*doc.active_layer_id());
    require(result && result->mask().has_value(), "keep outer blend mask");
    const auto& m = *result->mask();
    const auto alpha = [&](int x,int y) { return *m.pixels.pixel(x-m.bounds.x,y-m.bounds.y); };
    require(alpha(10,24)<alpha(30,24) && alpha(30,24)==255, "fade perimeter only");
  }

  static void check_quick_export_settings(const QString& dir) {
    MainWindow window;
    window.resize(1960, 850);
    window.show();
    const auto folder = dir + "/quick";
    app_settings().setValue("studio/imageExportRoot", folder);
    app_settings().setValue("studio/manualExportRoot", dir + "/manual");
    app_settings().setValue("studio/defaultExportMetadata", "all");
    const auto waitForArchive = [&window] {
      QElapsedTimer timer;
      timer.start();
      while (window.property("studioArchiveAnimating").toBool() && timer.elapsed() < 15000) {
        QApplication::processEvents(QEventLoop::AllEvents, 50);
        QThread::msleep(10);
      }
      require(!window.property("studioArchiveAnimating").toBool(), "archive animation completed");
    };
    for (const bool png : {false, true}) {
      WebExportSettings manual;
      manual.format = png ? WebExportFormat::Jpeg : WebExportFormat::Png;
      manual.jpeg_quality = 12;
      manual.fill_transparent = true;
      manual.width = 80;
      manual.height = 50;
      save_web_export_settings(manual);
      const QSize size(320, 200);
      const auto legacy = encode_web_action_preset(make_web_export_preset("F12", manual, size));
      app_settings().setValue("studio/quickExportPreset", legacy);
      app_settings().setValue("studio/quickExportHeightScale", 0.25);
      QImage input(size, QImage::Format_ARGB32);
      input.fill(QColor("#198763"));
      if (png) {
        input.setPixelColor(0, 0, Qt::transparent);
        input.setPixelColor(10, 10, QColor(0, 0, 255, 128));
        input.setColorSpace(QColorSpace::SRgb);
      }
      const QString name = png ? "/alpha.png" : "/photo.jpg";
      require(input.save(dir + name), "save F12 source");
      window.open_document_path(dir + name);
      require(window.document().layers().front().name() == (png ? "alpha.PNG" : "photo.JPG"),
              "opened image layer includes its format");
      bool correctFormat=false;
      QTimer::singleShot(0,&window,[&] {
        auto* dialog=window.findChild<QDialog*>("webExportDialog");
        require(dialog,"manual export opens");
        auto* list=dialog->findChild<QTreeWidget*>("webExportFormatList");
        correctFormat=list && list->currentItem() && list->currentItem()->data(0,Qt::UserRole).toString()==
            web_export_format_key(png ? WebExportFormat::Png : WebExportFormat::Jpeg);
        dialog->reject();
      });
      window.export_for_web();
      require(correctFormat,"manual export initially follows the opened image");
      const auto recentBefore=window.recent_files_;
      window.studio_quick_export(false);
      require(window.recent_files_==recentBefore,"export copies leave Recent Files unchanged");
      const QImage out(folder + name);
      require(out.size() == size, "F12 uses source format and full canvas size");
      if (png) {
        require(out.pixelColor(0, 0).alpha() == 0 && out.pixelColor(10, 10).alpha() == 128,
                "F12 keeps transparent and translucent PNG pixels");
        require(out.colorSpace() == QColorSpace(QColorSpace::SRgb), "F12 preserves sRGB");
      } else {
        QFile file(folder + name);
        require(file.open(QIODevice::ReadOnly), "read exported JPEG");
        const auto bytes = file.readAll();
        const auto dqt = bytes.indexOf(QByteArray::fromHex("ffdb"));
        require(dqt >= 0 && bytes.mid(dqt + 5, 64) == QByteArray(64, 1), "JPEG quality 100 quantization");
      }
      const auto savedManual = load_web_export_settings();
      require(savedManual.jpeg_quality == 12 && savedManual.format == manual.format, "F12 leaves manual settings alone");
      bool foundProfile = false;
      for (auto* card : window.findChildren<QFrame*>("quickExportCard")) {
        if (card->accessibleName() != QFileInfo(name).fileName()) continue;
        for (auto* label : card->findChildren<QLabel*>()) {
          if (!label->text().contains("sRGB", Qt::CaseInsensitive)) continue;
          const bool untagged = label->text().contains("未标记") || label->text().contains("Untagged");
          foundProfile = (untagged == !out.colorSpace().isValid());
        }
      }
      require(foundProfile, "F12 receipt distinguishes embedded and assumed sRGB");
      for (const auto scheme : {ColorSchemePreference::Dark, ColorSchemePreference::Light}) {
        ThemeManager::instance().set_preference(scheme, false);
        QApplication::processEvents();
        if (const auto root = qEnvironmentVariable("PATCHY_EXPORT_CAPTURE"); !root.isEmpty()) {
          window.grab().save(root + name + QString::number(int(scheme)) + ".png");
        }
      }
      app_settings().setValue("studio/archiveDaily", false);
      for (int pass = 0; pass < 3; ++pass) {
        const auto root = dir + "/round-" + QString::number(pass);
        app_settings().setValue("studio/archiveRoot", root + "/archives");
        app_settings().setValue("studio/imageExportRoot", root);
        window.studio_quick_export(true);
        waitForArchive();
        require(QImageReader::imageFormat(root + name) == (png ? "png" : "jpeg"),
                "F10 preserves encoded format through repeated PSD reopening");
        const auto archive = root + "/archives/" + QFileInfo(name).completeBaseName() + ".psd";
        require(QFileInfo::exists(archive), "F10 writes a new archive");
        if (pass < 2) window.open_document_path(archive);
      }
      app_settings().setValue("studio/imageExportRoot", folder);
    }
    for (const auto& stem : {QStringLiteral("legacy-opaque"), QStringLiteral("legacy-alpha"),
                             QStringLiteral("marked-opaque")}) {
      const auto base = dir + "/" + stem;
      QImage input(60,40,QImage::Format_ARGB32);
      input.fill(Qt::red);
      if (stem.endsWith("alpha")) input.setPixelColor(59,39,QColor(0,0,0,127));
      require(input.save(base + ".png"), "prepare old archive pixels");
      window.open_document_path(base + ".png");
      if (stem.startsWith("legacy")) {
        window.document().file_info().source_format.clear();
        window.document().layers().front().set_name(stem.endsWith("alpha") ? "scan.PnG" : "scan.JpEg");
      } else {
        window.document().layers().front().set_name("renamed.jpg");
      }
      require(window.save_document_to_path(base + ".psd", std::nullopt, MainWindow::SaveToPathPolicy{true, true, true}), "save archive fixture");
      window.open_document_path(base + ".psd");
      const bool jpeg = stem == "legacy-opaque";
      const auto output = "/" + stem + (jpeg ? ".jpg" : ".png");
      window.studio_quick_export(false);
      require(QImageReader::imageFormat(folder + output) == (jpeg ? "jpeg" : "png"),
              "F12 reads legacy base names but trusts an explicit PNG tag over a rename");
      if (stem.endsWith("alpha"))
        require(QImage(folder + output).pixelColor(59,39).alpha() == 127, "keep last translucent pixel");
      app_settings().setValue("studio/archiveRoot", dir + "/legacy-archives");
      app_settings().setValue("studio/imageExportRoot", dir + "/legacy-f10");
      window.studio_quick_export(true);
      waitForArchive();
      require(QImageReader::imageFormat(dir + "/legacy-f10" + output) == (jpeg ? "jpeg" : "png"),
              "F10 agrees with F12 for old archives and opaque PNG");
      app_settings().setValue("studio/imageExportRoot", folder);
    }
  }
  static void check_export_card(const QString& dir, const QString& nativeReceiver = {}) {
    MainWindow window;
    window.resize(1000,760);
    window.show();
    const auto folder = dir + "/exports";
    app_settings().setValue("studio/imageExportRoot", folder);
    const auto path = dir + "/预览.png";
    QImage input(1200,800,QImage::Format_RGB32);
    input.fill(QColor("#198763"));
    require(input.save(path),"save export fixture");
    window.open_document_path(path);
    if (!nativeReceiver.isEmpty()) {
      window.raise();
      window.activateWindow();
      QEventLoop settle;
      QTimer::singleShot(600,&settle,&QEventLoop::quit);
      settle.exec();
    }
    QTimer sampleFrames;
    std::vector<double> samples;
    QElapsedTimer frameClock;
    double lastPosition = -1;
    if (qEnvironmentVariableIsSet("PATCHY_TEST_CARD_TIMING")) {
      sampleFrames.setTimerType(Qt::PreciseTimer);
      QObject::connect(&sampleFrames,&QTimer::timeout,&window,[&] {
        const double position=export_lift_position(&window);
        if (position<0 || lastPosition==position) return;
        if (lastPosition>=0) samples.push_back(frameClock.nsecsElapsed()/1e6);
        lastPosition=position;
        frameClock.restart();
      });
      sampleFrames.start(6);
    }
    QApplication::processEvents();
    auto* canvas = window.canvas_;
    const QRect imageBounds(canvas->widget_position_for_document_point({0,0}),
                            canvas->widget_position_for_document_point({1200,800}));
    const QRect visible = imageBounds.intersected(canvas->visibleRegion().boundingRect());
    const QRect liftOrigin(canvas->mapTo(&window, visible.topLeft()), visible.size());
    window.studio_quick_export(false);
    window.studio_quick_export(false);
    const auto saved=folder+"/预览 (2).png";
    QPointer<QFrame> card=window.findChild<QFrame*>("quickExportCard");
    require(card && card->accessibleName()==QFileInfo(saved).fileName() && QFileInfo::exists(saved),
            "card follows actual collision-safe filename");
    require(card->x()>window.width()/2 && card->y()<100,"card in upper right");
    if (qEnvironmentVariableIsSet("PATCHY_TEST_CARD_TIMING")) {
      auto* photo = card->findChild<QLabel*>(QString(), Qt::FindDirectChildrenOnly);
      check_export_lift_path(&window, liftOrigin, QRect(photo->mapTo(&window, QPoint()), photo->size()));
    }
    auto wait=[](int ms){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
    const auto captureDir=qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR");
    auto capture=[&](const char* name){if(!captureDir.isEmpty()) window.grab().save(captureDir+"/"+name+".png");};
    wait(120);
    capture("lift");
    wait(900);
    capture("land");
    auto* landedImage = card->findChild<QLabel*>(QString(), Qt::FindDirectChildrenOnly);
    require(landedImage, "landed image exists");
    const QImage enabledFrame = landedImage->grab().toImage();
    card->setEnabled(false);
    require(landedImage->grab().toImage() == enabledFrame, "export photo retains its pixels during save");
    card->setEnabled(true);
    if (qEnvironmentVariableIsSet("PATCHY_TEST_CARD_TIMING")) {
      require(samples.size()>5,"display delivered animation frames");
      std::sort(samples.begin(),samples.end());
      const auto n=samples.size();
      std::cout << "Native presentation position samples (" << n << "): median " << samples[n/2]
                << " ms, p95 " << samples[(n-1)*95/100] << " ms" << std::endl;
      auto* close=card->findChild<QToolButton*>("quickExportClose");
      close->click();
      require(window.findChild<QWidget*>("quickExportDust"),"native manual dust");
      wait(850);
      require(!card,"native dust completed");
      return;
    }
    if (!nativeReceiver.isEmpty()) {
      QFile handoff(nativeReceiver + "/source");
      require(handoff.open(QIODevice::WriteOnly),"open drag receiver handoff");
      const auto global=card->mapToGlobal(card->findChild<QLabel*>()->geometry().center());
      handoff.write(QString("%1\n%2\n%3\n").arg(global.x()).arg(global.y()).arg(saved).toUtf8());
      handoff.close();
      for (int i=0;i<250 && !QFileInfo::exists(nativeReceiver+"/received");++i) {
        QEventLoop wait;
        QTimer::singleShot(50,&wait,&QEventLoop::quit);
        wait.exec();
      }
      QFile received(nativeReceiver+"/received");
      require(received.open(QIODevice::ReadOnly) &&
              QString::fromUtf8(received.readAll())==saved,"native receiver received the exact exported file");
      // The receiver writes its acknowledgement before Cocoa returns from the drop.
      for (int i = 0; i < 25 && card && !card->isHidden(); ++i) wait(20);
      require(!card || card->isHidden(), "native drop dismisses the delivered card");
      std::cout<<"PASS native drag to external receiver"<<std::endl;
      return;
    }
    QEnterEvent enter({10,10},{10,10},card->mapToGlobal(QPoint(10,10)));
    QEvent idle(QEvent::Leave);
    QApplication::sendEvent(card,&idle);
    auto* motion=card->findChild<QVariantAnimation*>("quickExportHoverMotion");
    auto* close=card->findChild<QToolButton*>("quickExportClose");
    require(close && close->isHidden() && close->width()>=36 && close->height()>=36,"large close target appears on hover only");
    require(!motion,"no idle motion timer");
    auto* thumb=card->findChild<QLabel*>();
    require(thumb && thumb->width()>300 && thumb->height()>200 &&
            std::abs(thumb->width()*input.height()-thumb->height()*input.width())<=input.width(),
            "large thumbnail retains source aspect ratio");
    require(card->findChild<QWidget*>("quickExportTools")->isHidden(),"idle photo has no controls or backing plate");
    const auto rest=card->pos();
    wait(320);
    require(card->pos()==rest,"idle card remains stationary");
    const int baseWidth=thumb->width();
    QApplication::sendEvent(card,&enter);
    require(!close->isHidden(),"hover close action visible");
    wait(300);
    require(thumb->width()==baseWidth && card->pos()==rest,"hover only reveals controls");
    auto* previewButton=card->findChild<QPushButton*>("quickExportView");
    auto* folderButton=card->findChild<QPushButton*>("quickExportFolder");
    auto* renameButton=card->findChild<QPushButton*>("quickExportRename");
    require(previewButton && folderButton && renameButton && previewButton->y()==folderButton->y() &&
            previewButton->geometry().right()<folderButton->x() &&
            !folderButton->geometry().intersects(renameButton->geometry()) &&
            folderButton->toolTip()==folder,"file actions fit in at most two rows");
    bool sizeFound = false;
    for (const auto* label : card->findChildren<QLabel*>())
      sizeFound |= label->text().contains(QLocale(QLocale::English).formattedDataSize(QFileInfo(saved).size(), 2, QLocale::DataSizeTraditionalFormat));
    require(sizeFound, "export size matches file");
    bool fullResolution=false;
    bool tall_preview=false;
    QTimer::singleShot(180,&window,[&] {
      auto* dialog=window.findChild<QDialog*>("quickExportPreview");
      if (!dialog) return;
      auto* view=dynamic_cast<ZoomableImagePreview*>(dialog->findChild<QWidget*>("quickExportPreviewImage"));
      fullResolution=view && view->image().size()==input.size() && dialog->property("exportPath")==saved;
      const auto available = window.screen()->availableGeometry();
      const int workspace_height = window.frameGeometry().intersected(available).height();
      tall_preview = dialog->frameGeometry().height() >= qRound(workspace_height * .90) &&
                     dialog->frameGeometry().height() <= available.height();
      dialog->close();
    });
    previewButton->click();
    wait(450);
    require(fullResolution,"preview uses the saved original at full resolution");
    require(tall_preview, "preview height follows the visible workspace");
    QApplication::sendEvent(card,&enter);
    wait(5500);
    require(card && !card->isHidden(),"hover holds card past timeout");
    bool correctFile=false;
    auto inspectDrag=[&]{
      if (card) if(auto* drag=card->findChild<QDrag*>()) {
        const auto urls=drag->mimeData()->urls();
        if (urls.size()==1 && urls.front().toLocalFile()==saved)
          correctFile=QImage(urls.front().toLocalFile()).pixelColor(4,4)==input.pixelColor(4,4);
      }
    };
    QTimer::singleShot(80,&window,[&]{inspectDrag();QDrag::cancel();});
    QPoint pos(12,12);
    QMouseEvent down(QEvent::MouseButtonPress,pos,card->mapToGlobal(pos),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(card,&down);
    require(card->pos()==rest,"press preserves card position");
    pos+=QPoint(30,0);
    QMouseEvent move(QEvent::MouseMove,pos,card->mapToGlobal(pos),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(card,&move);
    inspectDrag();
    require(correctFile,"drag offers the exported file URL with original pixels");
    require(card && !card->isHidden(), "cancelling a drag keeps the receipt available");
    QElapsedTimer ending;
    ending.start();
    while(!window.findChild<QWidget*>("quickExportDust") && ending.elapsed()<6500) wait(15);
    require(window.findChild<QWidget*>("quickExportDust"),"card disintegrates on expiry");
    wait(240);
    capture("dust");
    wait(650);
    require(card.isNull(),"card fades away after leave");
    window.studio_quick_export(false);
    wait(1100);
    card=window.findChild<QFrame*>("quickExportCard");
    require(card && card->isVisible(),"fresh card ready for manual dismissal");
    QApplication::sendEvent(card,&enter);
    card->findChild<QToolButton*>("quickExportClose")->click();
    require(card && !card->isVisible() && window.findChild<QWidget*>("quickExportDust"),"manual close starts dust effect");
    wait(700);
    require(!card,"manual close releases the card after dust");
    for (const QSize size : {QSize(240,720), QSize(1500,120)}) {
      QImage fixture(size,QImage::Format_ARGB32);
      fixture.fill(Qt::transparent);
      fixture.setPixelColor(size.width()/2,size.height()/2,Qt::red);
      const auto fixturePath = dir + QString("/ratio-%1.png").arg(size.width());
      require(fixture.save(fixturePath), "save transparent aspect ratio fixture");
      window.open_document_path(fixturePath);
      window.studio_quick_export(false);
      card = nullptr;
      for (auto* candidate : window.findChildren<QFrame*>("quickExportCard"))
        if (candidate->accessibleName().startsWith(QFileInfo(fixturePath).completeBaseName())) card=candidate;
      require(card, "create photo-only export card");
      auto* photo = card->findChild<QLabel*>();
      const QSize actual = photo->pixmap().size();
      require(actual.width()>0 && actual.height()>0 &&
              std::abs(actual.width()*size.height()-actual.height()*size.width())<=std::max(size.width(),size.height()),
              "portrait and panoramic photos keep original proportions");
      require(photo->pixmap().toImage().pixelColor(0,0).alpha()==0, "retain transparent photo edges");
      wait(1050);
      QApplication::sendEvent(card,&enter);
      wait(260);
      auto* tools = card->findChild<QWidget*>("quickExportTools");
      auto* view = card->findChild<QPushButton*>("quickExportView");
      auto* folder_action = card->findChild<QPushButton*>("quickExportFolder");
      const auto* rename_action = card->findChild<QPushButton*>("quickExportRename");
      require(tools && tools->isVisible() && view && folder_action && rename_action, "export actions appear on hover");
      const auto button_strip = view->geometry().united(folder_action->geometry()).united(rename_action->geometry())
                                    .translated(tools->pos());
      require(std::abs(button_strip.center().x() - photo->geometry().center().x()) <= 1 &&
                  button_strip.top() > photo->geometry().bottom(),
              "actions below portrait and panoramic thumbnails share the image center");
      if (!captureDir.isEmpty()) {
        for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
          ThemeManager::instance().set_preference(scheme,false);
          QApplication::processEvents();
          const auto suffix = scheme == ColorSchemePreference::Light ? "light" : "dark";
          card->grab().save(captureDir + QString("/card-%1-%2.png").arg(size.width()).arg(suffix));
        }
      }
    }
    app_settings().setValue("studio/archiveRoot", dir + "/archives");
    app_settings().setValue("studio/archiveDaily", false);
    window.studio_quick_export(true);
    require(window.findChild<QWidget*>("studioArchiveFlight") &&
                window.findChild<QWidget*>("quickExportLift") && window.has_active_document(),
            "F10 launches both flights before closing a document when other tabs are open");
    wait(1750);
    card = nullptr;
    for (auto* candidate : window.findChildren<QFrame*>("quickExportCard"))
      if (candidate->accessibleName()=="ratio-1500 (2).png") card=candidate;
    require(card && card->isVisible() && card->isEnabled() &&
            card->findChild<QPushButton*>("quickExportFolder")->toolTip()==folder &&
            QFileInfo::exists(dir + "/archives/ratio-1500.psd"), "F10 card refers to image after archival");
    const auto archivedPath = dir + "/archives/ratio-1500.psd";
    auto* reopen = window.findChild<QToolButton*>("projectLedgerReopenArchive");
    require(reopen && !reopen->isHidden() && !reopen->icon().isNull() &&
            app_settings().value("studio/recentF10Path").toString() == archivedPath &&
            !app_settings().value("studio/recentF10Thumbnail").toByteArray().isEmpty(),
            "F10 stores the real archived PSD path and thumbnail");
    const auto old_image = card->accessibleName();
    const auto renamed_psd = dir + "/archives/Renamed export.psd";
    const auto renamed_image = folder + "/Renamed export.png";
    QFile existing_target(dir + "/archives/Existing project.psd");
    require(existing_target.open(QIODevice::WriteOnly) && existing_target.write("keep me") == 7,
            "create a conflicting PSD target");
    existing_target.close();
    auto* rename = card->findChild<QPushButton*>("quickExportRename");
    require(rename != nullptr, "F10 card exposes post-export rename");
    QTimer::singleShot(0, &window, [&] {
      auto* dialog = window.findChild<QDialog*>("patchyRenameFileDialog");
      require(dialog != nullptr, "rename opens the file-name dialog");
      const auto options = dialog->findChildren<QCheckBox*>();
      require(options.size() == 2 && options[0]->isChecked() && options[1]->isChecked(),
              "both names are editable together by default");
      auto* stem_edit = dialog->findChild<QLineEdit*>("renameFileNameEdit");
      auto* confirm = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
      stem_edit->setText("Existing project");
      confirm->click();
      require(dialog->isVisible() && QFileInfo::exists(archivedPath) &&
                  QFileInfo::exists(folder + "/" + old_image) &&
                  !QFileInfo::exists(folder + "/Existing project.png") && existing_target.size() == 7,
              "a name collision leaves both original files and the conflicting file intact");
      stem_edit->setText("Renamed export");
      confirm->click();
    });
    rename->click();
    require(QFileInfo::exists(renamed_psd) && QFileInfo::exists(renamed_image) &&
                !QFileInfo::exists(archivedPath) && !QFileInfo::exists(folder + "/" + old_image) &&
                card->accessibleName() == "Renamed export.png" &&
                app_settings().value("studio/recentF10Path").toString() == renamed_psd,
            "renaming updates both output paths, card, and the recent PSD shortcut");
    reopen->click();
    require(window.has_active_document() && window.session().path == renamed_psd,
            "recent archive reopens the renamed PSD");
    window.close_other_document_sessions(window.session().session_id);
    require(window.sessions_.size() == 1, "single-PSD F10 fixture");
    window.studio_quick_export(true);
    auto* archiveFlight = window.findChild<QWidget*>("studioArchiveFlight");
    auto* exportFlight = window.findChild<QWidget*>("quickExportLift");
    require(archiveFlight && exportFlight && window.has_active_document(),
            "single PSD starts the left and right flights together");
    std::vector<qint64> pairedFrames;
    QTimer samplePair;
    samplePair.setTimerType(Qt::PreciseTimer);
    double lastLeft = -1, lastRight = -1;
    QElapsedTimer pairClock;
    if (QGuiApplication::platformName() == "cocoa") {
      require(archiveFlight->property("nativeArchiveFlight").toBool() &&
              exportFlight->property("nativeExportLift").toBool(), "both flights run in Core Animation");
      QObject::connect(&samplePair, &QTimer::timeout, &window, [&] {
        const auto left = export_lift_position(&window, true);
        const auto right = export_lift_position(&window);
        if (left < 0 || right < 0 || left == lastLeft || right == lastRight) return;
        if (pairClock.isValid()) pairedFrames.push_back(pairClock.restart());
        else pairClock.start();
        lastLeft = left;
        lastRight = right;
      });
      samplePair.start(6);
    }
    wait(1250);
    samplePair.stop();
    require(!window.findChild<QWidget*>("studioArchiveFlight") &&
              !window.findChild<QWidget*>("quickExportLift") &&
              window.findChild<QWidget*>("studioArchiveBurst") && window.has_active_document(),
            "both copies land before the center burst and the PSD stays open while it plays");
    if (QGuiApplication::platformName() == "cocoa") {
      require(pairedFrames.size()>8, "both flights present multiple frames together");
      std::sort(pairedFrames.begin(), pairedFrames.end());
      std::cout << "F10 paired moving frames " << pairedFrames.size()
                << ", median interval " << pairedFrames[pairedFrames.size()/2] << " ms" << std::endl;
    }
    wait(500);
    require(!window.has_active_document() &&
                !window.findChild<QWidget*>("studioArchiveBurst") &&
                window.findChild<QFrame*>("quickExportCard")->isVisible(),
            "single PSD closes after the burst and leaves the export receipt");
    std::cout<<"PASS export card collision, local file drag, hover and fade"<<std::endl;
  }
  static void check_selection_tasks(const QString& dir) {
    require(QUrl(qEnvironmentVariable("PATCHY_OPENAI_BASE_URL")).host()=="127.0.0.1","local fixture required");
    auto vault = openai::make_key_store();
    const QString remembered = QStringLiteral("persisted-fixture-credential");
    require(vault->save(remembered), "seed isolated credential store");
    MainWindow w;
    auto wait=[](int ms){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
    auto until=[&](auto done){QElapsedTimer time;time.start();while(!done() && time.elapsed()<10000)wait(15);return done();};
    QImage sample(192,120,QImage::Format_RGB32);
    for(int y=0;y<sample.height();++y) for(int x=0;x<sample.width();++x)sample.setPixelColor(x,y,QColor(x,y,50));
    const auto first=dir+"/selections.png", other=dir+"/other.png";
    require(sample.save(first)&&sample.save(other),"save task fixtures");
    w.open_document_path(first);
    auto* origin=w.active_session();
    auto layers=[&]{return std::as_const(w.document()).layers().size();};
    const auto before=layers();
    const auto active=std::as_const(w.document()).active_layer_id();
    OpenAiImagesDialog tool(&w,&w,true);
    tool.show_operation(OpenAiImagesDialog::EditTab);
    tool.findChild<QLineEdit*>("openAiImagesKeyEdit")->setText("loopback-test");
    auto* reference = tool.findChild<QCheckBox*>("aiIncludeSurroundings");
    auto* expansion = tool.findChild<QButtonGroup*>("aiSelectionExpansion");
    require(!reference->isChecked() && expansion->checkedId()==0,"selection defaults");
    expansion->button(2)->click();
    tool.findChild<QWidget*>("removeReferenceScope")->findChild<QButtonGroup*>()->button(2)->click();
    {
      OpenAiImagesDialog restored(&w,&w,true);
      restored.show_operation(OpenAiImagesDialog::RemoveTab);
      require(restored.selection_expansion()==2 && restored.findChild<QCheckBox*>("aiIncludeSurroundings")->isChecked()
          && restored.findChild<QWidget*>("removeReferenceScope")->findChild<QButtonGroup*>()->checkedId()==2,"restore selection settings");
    }
    expansion->button(0)->click();
    tool.findChild<QCheckBox*>("aiIncludeSurroundings")->setChecked(false);
    auto* composer=tool.findChild<QPlainTextEdit*>("openAiImagesEditPromptEdit");
    w.show();
    tool.show();
    auto submit=[&](QPoint pos,const QString& prompt) {
      PixelBuffer mask(25,18,PixelFormat::gray8());
      std::fill(mask.data().begin(),mask.data().end(),std::uint8_t{255});
      mask.row(5)[5]=0;
      w.canvas_->set_selection_from_coverage(QRect(pos,QSize(25,18)),mask);
      composer->setPlainText(prompt);
      auto* generate = tool.findChild<QPushButton*>("openAiImagesGenerateButton");
      generate->click();
      require(until([&]{ return generate->isEnabled(); }),"pass the cancellation countdown");
      require(!tool.busy(),"composer remains available");
    };
    composer->setPlainText("Please REMOVE this mark");
    require(!tool.findChild<QCheckBox*>("aiIncludeSurroundings")->isChecked(),"prompt preserves opt-out");
    tool.findChild<QCheckBox*>("aiIncludeSurroundings")->setChecked(false);
    submit({10,12},"first");
    submit({110,32},"second");
    require(until([&]{return layers()==before+1;}),"second result arrived first");
    auto checkLayer=[&](std::string_view word,int x){
      for(const auto& layer:std::as_const(w.document()).layers()) if(layer.name().find(word)!=std::string::npos)
        return layer.bounds().x<=x && layer.bounds().x+layer.bounds().width>x && layer.bounds().width<100;
      return false;
    };
    require(checkLayer("second",115),"second result placed within second selection");
    w.open_document_path(other);
    wait(2300);
    require(w.active_session()!=origin && layers()==1,"background result leaves other document alone");
    w.activate_document_session(*origin);
    require(until([&]{return layers()==before+2;}),"pending result placed on return");
    require(checkLayer("first",15) && std::as_const(w.document()).active_layer_id()==active,"first target and active layer preserved");
    w.show(); tool.show();
    auto* cards=tool.findChild<QListWidget*>("selectionTaskCards");
    cards->itemClicked(cards->item(0));
    require(w.canvas_->selected_document_rect()==QRect(10,12,25,18) &&
            !w.canvas_->selection_alpha_at({15,17}),"restore selection including its hole");
    auto* dialog=tool.findChild<QWidget*>("selectionTaskWindow");
    require(dialog && dialog->isVisible() && !dialog->isWindow(),"inline task history");
    auto* groups=dialog->findChild<QComboBox*>("selectionGroups");
    require(groups && groups->count()==2,"two saved selection groups");
    groups->setCurrentIndex(0);
    auto* prompt=dialog->findChild<QPlainTextEdit*>("selectionRetryPrompt");
    require(prompt->toPlainText()=="first","original prompt retained");
    prompt->setPlainText("revised");
    dialog->findChild<QPushButton*>("selectionRetry")->click();
    require(until([&]{return layers()==before+3;}),"revision created");
    require(checkLayer("revised",15) && composer->toPlainText()=="second","retry uses frozen coordinates and preserves draft");
    auto* versions=dialog->findChild<QComboBox*>("selectionAttempts");
    require(versions->count()==2,"both attempts retained");
    for (int i=0; i<2; ++i) {
      versions->setCurrentIndex(i);
      const auto buttons=dialog->findChild<QWidget*>("selectionResultGrid")->findChildren<QToolButton*>();
      require(std::count_if(buttons.begin(),buttons.end(),[](auto* b){ return !b->isHidden(); })==1,"retained result");
    }
    auto* menuAction = static_cast<QAction*>(nullptr);
    QTimer::singleShot(30,[&]{
      if (auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
        menuAction=menu->actions().front();
        menu->setActiveAction(menuAction);
        QKeyEvent choose(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);
        QApplication::sendEvent(menu,&choose);
      }
    });
    cards->customContextMenuRequested(cards->visualItemRect(cards->item(0)).center());
    require(menuAction && cards->count()==1 && layers()==before+1 && checkLayer("second",115),"task removal deletes only its output layers");
    require(vault->load()==remembered, "programmatic loopback key never overwrites remembered credentials");
    std::cout<<"PASS independent selections, reversed replies, session isolation and prompt revision"<<std::endl;
  }
  static void check_studio_release() {
    require(update_manifest_url().host() == "api.github.com" &&
            update_manifest_url().path() == "/repos/cybershenyi/Patchy-Station/releases/latest", "Station update feed");
    const QByteArray data = R"({"tag_name":"studio-v1.54.90","draft":false,"prerelease":false,
      "html_url":"https://github.com/cybershenyi/Patchy-Station/releases/tag/studio-v1.54.90","body":"notes"})";
    for (const QString& platform : {QStringLiteral("macos"), QStringLiteral("windows")}) {
      const auto result = inspect_update_manifest(data, platform, "1.54.89.001");
      require(result.update && result.update->studio_notes == "notes" && !update_has_installer(*result.update) &&
              result.update->download_url.path() == "/cybershenyi/Patchy-Station/releases/tag/studio-v1.54.90",
              "GitHub release opens the matching version");
      require(!inspect_update_manifest(data, platform, "1.54.90").update &&
              !inspect_update_manifest(QByteArray(data).replace("false","true"), platform, "1.54.89").update &&
              !inspect_update_manifest(QByteArray(data).replace("cybershenyi","SethRobinson"), platform, "1.54.89").update &&
              !inspect_update_manifest(QByteArray(data).replace("studio-v","v"), platform, "1.54.89").update,
              "ignore same, preview and foreign releases");
    }
    MainWindow w;
    w.show();
    Document dataDoc(32, 32, PixelFormat::rgba8());
    dataDoc.add_pixel_layer("Sample", PixelBuffer(32, 32, PixelFormat::rgba8()));
    w.add_document_session(std::move(dataDoc), "Sample");
    auto* filters = w.findChild<QMenu*>("filterMenu");
    require(filters && filters->actions().size() >= 3, "Filter menu present");
    int index = filters->actions().size() - 3;
    for (auto* id : {"gaussian_blur", "add_noise", "unsharp_mask"}) {
      auto* action = filters->actions().at(index++);
      require(action->property("patchy.filterIdentifier").toString() == QStringLiteral("patchy.filters.") + id &&
              std::ranges::any_of(filters->findChildren<QMenu*>(),[action](QMenu* m){return m->actions().contains(action);}),
              "common filter also stays in its submenu");
    }
    QMenu context(&w);
    context.addAction("anchor");
    w.add_layer_context_export_menu(&context, false);
    auto* sub = context.findChild<QMenu*>("layerContextExportMenu");
    require(context.actions().at(1) == w.layer_quick_export_png_action_ && sub &&
            !sub->actions().contains(w.layer_quick_export_png_action_) && sub->actions().contains(w.layer_export_as_action_),
            "PNG belongs to first level only");
  }
  static void check_compact_home() {
    QCoreApplication::setApplicationVersion("1.54.89.001");
    MainWindow w;
    w.show();
    const auto dir = qEnvironmentVariable("PATCHY_HOME_CAPTURE");
    auto* notes = w.findChild<QWidget*>("welcomeReleaseNotes");
    auto* folders = w.findChild<QToolButton*>("welcomeToggleFolders");
    auto* library = w.findChild<QWidget*>("homeFolderLibrary");
    auto* icon = w.findChild<QWidget*>("startPanelArtwork");
    auto* toggle = w.findChild<QToolButton*>("welcomeToggleNotes");
    auto* lang = w.findChild<QToolButton*>("welcomeQuickLanguage");
    require(notes && folders && library && icon && toggle && lang && !notes->isVisible(), "compact welcome");
    folders->setChecked(false);
    for (auto scheme : {ColorSchemePreference::Dark, ColorSchemePreference::Light}) {
      ThemeManager::instance().set_preference(scheme, false);
      for (int width : {1240, 730}) {
        w.resize(width, 780);
        for (int i=0; i<6; ++i) QApplication::processEvents();
        auto* title = w.findChild<QLabel*>("startPanelTitle");
        auto* buttons = w.findChild<QWidget*>("startPanelButtons");
        require(title && buttons && icon->width() > 116 && icon->geometry().right() < title->x() &&
                std::abs((icon->geometry().left() + title->geometry().right()) -
                         (buttons->geometry().left() + buttons->geometry().right())) <= 3,
                "welcome artwork sits left of the text and the group centers above the buttons");
        auto* credit = w.findChild<QLabel*>("startPanelFork");
        auto* create = w.findChild<QPushButton*>("startPanelNewButton");
        require(credit && credit->isVisible() && create &&
                credit->mapTo(&w,QPoint(0,credit->height())).y() <= create->mapTo(&w,QPoint()).y(),
                "welcome text clears buttons");
        for (const auto* key : {"welcomeScratchSettings", "welcomePreferences", "welcomeHotkeys",
                                "welcomeQuickLanguage", "homeInterfaceScale", "welcomeQuickTheme"}) {
          auto* control = w.findChild<QWidget*>(key);
          require(control && control->isVisible() && control->mapTo(&w, QPoint(0,control->height())).y() <
                  icon->mapTo(&w,QPoint()).y(), "toolbar must clear logo");
        }
        if (!dir.isEmpty()) w.grab().save(dir + QString("/home-%1-%2.png").arg(width)
            .arg(scheme == ColorSchemePreference::Dark ? "dark" : "light"));
      }
      auto settings = app_settings();
      settings.setValue("updates/lastRunVersion", "1.52.86.001");
      settings.setValue("updates/neverShowReleaseNotes", false);
      QString text;
      QTimer notesProbe;
      QObject::connect(&notesProbe, &QTimer::timeout, &w, [&] {
        auto* dialog = w.findChild<QDialog*>("postUpgradeNotesDialog");
        if (!dialog || !dialog->isVisible()) return;
        notesProbe.stop();
        text = dialog->findChild<QTextBrowser*>()->toPlainText();
        if (!dir.isEmpty()) dialog->grab().save(dir + (scheme == ColorSchemePreference::Dark ?
            "/dialog-dark.png" : "/dialog-light.png"));
        dialog->reject();
      });
      notesProbe.start(30);
      show_upgrade_notes_if_due(w, settings, "1.54.89.001", true);
      require(text.contains("合并 Patchy 1.54") && text.indexOf("Merge Patchy 1.54") >
              text.indexOf("合并 Patchy 1.54"), "upgrade notes Chinese before English");
      lang->click();
    }
    require(!library->isVisible(), "folders collapsed");
    folders->click();
    require(library->isVisible(), "folders reopened");
    toggle->click();
    QApplication::processEvents();
    for (int i=0; i<5; ++i) QApplication::processEvents();
    const auto* heading = notes->findChild<QLabel*>("welcomeReleaseTitle");
    require(notes->isVisible() && heading && heading->isVisible() && heading->text().contains("1.54.89.001")
            && notes->findChild<QToolButton*>("welcomeReleaseDetails")->isVisible(), "offline notes expanded");
    if (!dir.isEmpty()) notes->grab().save(dir + "/notes.png");
  }
  static void check_panel_rail() {
    MainWindow w;
    w.resize(1500,920);
    w.show();
    auto settle = [] { QEventLoop l; QTimer::singleShot(180,&l,&QEventLoop::quit); l.exec(); };
    settle();
    Document data(120,120,PixelFormat::rgba8());
    data.add_pixel_layer("Sample", PixelBuffer(120,120,PixelFormat::rgba8()));
    w.add_document_session(std::move(data),"Rail");
    settle();
    w.switch_studio_workspace("default",true);
    settle();
    auto *ai=w.findChild<QDockWidget*>("studio.openAiToolsDock");
    require(ai,"AI dock");
    QToolButton *button=nullptr;
    for (auto *b:w.findChildren<QToolButton*>("studioPanelIcon"))
      if (b->property("panelId").toString()==ai->objectName() && b->isVisible()) button=b;
    require(button,"default AI icon");
    button->click();
    settle();
    auto *header=w.findChild<QWidget*>("studioCardHeader");
    require(header && header->isVisible(), "visible AI card");
    auto send=[&](QEvent::Type kind,QPoint pos){
      QMouseEvent event(kind,header->mapFromGlobal(pos),pos,kind==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                        kind==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
      QApplication::sendEvent(header,&event);
      settle();
    };
    send(QEvent::MouseButtonPress,header->mapToGlobal(header->rect().center()));
    const QPoint target=w.centralWidget()->mapToGlobal(w.centralWidget()->rect().center());
    send(QEvent::MouseMove,target);
    auto *ghost=w.findChild<QLabel*>("studioPanelDragPreview");
    require(ghost && ghost->isVisible(),"live card preview");
    const QPoint first=ghost->pos(), shift(26,15);
    send(QEvent::MouseMove,target+shift);
    require(ghost->pos()==first+shift,"preview follows pointer");
    send(QEvent::MouseButtonRelease,target+shift);
    require(ai->isFloating() && ai->isVisible(),"AI panel released");
    qInfo()<<"PASS floating AI card";
    w.switch_studio_workspace("author",true);
    settle();
    auto* layers=w.findChild<QDockWidget*>("studio.layersDock");
    auto* original=layers->widget();
    auto* fold=w.character_dock_->findChild<QToolButton*>("studioColumnFold");
    fold->click();
    settle();
    QToolButton *icon=nullptr,*other=nullptr;
    for (auto* i:w.findChildren<QToolButton*>("studioPanelIcon")) {
      if (i->property("panelId").toString()==layers->objectName()) icon=i;
      if (i->property("panelId").toString()==w.character_dock_->objectName()) other=i;
    }
    require(icon && other && icon->isVisible() && w.character_dock_->width()<=35,"rail icons");
    auto drag=[&](QWidget* handle,QPoint start,QPoint end) {
      for (auto type:{QEvent::MouseButtonPress,QEvent::MouseMove,QEvent::MouseButtonRelease}) {
        const auto point=type==QEvent::MouseButtonPress ? start:end;
        QMouseEvent e(type,handle->mapFromGlobal(point),point,type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                      type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(handle,&e);
      }
      settle();
    };
    auto* rail=w.character_dock_;
    const auto edge=rail->mapToGlobal(QPoint(-1,50));
    drag(&w,edge,edge-QPoint(90,0));
    require(rail->width()>105 && icon->width()>95,"resize the folded column independently");
    for (auto* i:w.findChildren<QToolButton*>("studioPanelIcon")) {
      if (i->property("panelId").toString()=="studioParagraphDock") {
        i->click();
        settle();
        auto* popup=w.findChild<QFrame*>("studioPanelCard");
        require(popup && popup->findChild<QLabel*>("studioCardHeading"),"distinct heading");
        auto* scroller=popup->findChild<QScrollArea*>();
        if (scroller && scroller->verticalScrollBar()->maximum() > 0) {
          qWarning() << "Paragraph panel" << popup->size() << scroller->viewport()->size()
                     << scroller->widget()->minimumSizeHint() << scroller->widget()->sizeHint()
                     << scroller->horizontalScrollBar()->maximum() << scroller->verticalScrollBar()->maximum();
        }
        require(scroller && scroller->verticalScrollBar()->maximum()==0,"paragraph fits");
        i->click();
      }
    }
    const bool hit = w.childAt(icon->mapTo(&w,icon->rect().center()))==icon;
    if (!hit) {
      for (QWidget* v=icon; v && v!=&w; v=v->parentWidget())
        qWarning()<<"RAIL" << v->objectName()<<v->geometry()<<v->visibleRegion().boundingRect();
      qWarning()<<"RAIL hit"<<w.childAt(icon->mapTo(&w,icon->rect().center()));
    }
    icon->click();
    settle();
    auto* card=w.findChild<QFrame*>("studioPanelCard");
    require(card && card->isAncestorOf(original) && original->isVisible() && layers->isHidden(),"live card");
    const auto dir=qEnvironmentVariable("PATCHY_HOME_CAPTURE");
    for (auto scheme : {ColorSchemePreference::Dark,ColorSchemePreference::Light}) {
      ThemeManager::instance().set_preference(scheme,false);
      settle();
      if (!dir.isEmpty()) w.grab().save(dir+(scheme==ColorSchemePreference::Dark?"/rail-dark.png":"/rail-light.png"));
    }
    require(hit,"rail accepts mouse clicks");
    other->click();
    settle();
    require(card->isVisible() && layers->widget()==original && !icon->isChecked(),"switch card");
    QKeyEvent esc(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
    QApplication::sendEvent(&w,&esc);
    require(!card->isVisible(),"escape card");
    icon->click();
    icon->click();
    require(!card->isVisible(),"toggle card");
    icon->click();
    QMouseEvent outside(QEvent::MouseButtonPress,QPointF(1,1),QPointF(1,1),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(&w,&outside);
    require(!card->isVisible(),"outside click");
    fold->click();
    settle();
    require(original->isVisible() && layers->widget()==original && layers->width()>100,"restore column");
    fold->click();
    settle();
    require(rail->width()>105,"remember folded width after expanding");
    fold->click();
    settle();
    auto* channels=w.findChild<QDockWidget*>("studio.channelsDock");
    auto* paths=w.findChild<QDockWidget*>("studio.pathsDock");
    auto* props=w.findChild<QDockWidget*>("studio.propertiesDock");
    layers->raise();props->raise();settle();
    auto* tabs=layers->findChild<QTabBar*>("studioTitleTabs");
    auto grip=[](QTabBar* bar){return bar->mapToGlobal(QPoint(bar->width()-4,bar->height()/2));};
    require(tabs && tabs->isVisible() && tabs->tabAt(tabs->mapFromGlobal(grip(tabs)))<0,"blank title grip");
    drag(tabs,grip(tabs),w.centralWidget()->mapToGlobal(w.centralWidget()->rect().center()));
    auto* host=w.findChild<QMainWindow*>("studioFloatingGroup");
    require(host && host->isVisible() && host->tabifiedDockWidgets(layers).contains(channels),"float whole group");
    drag(tabs,grip(tabs),props->mapToGlobal(QPoint(props->width()/2,props->height()-6)));
    require(layers->parentWidget()==&w && layers->y()>props->y() && w.tabifiedDockWidgets(layers).contains(paths),"dock group below");
    int index=-1;
    for (int n=0;n<tabs->count();++n) if (tabs->tabData(n).toString()==layers->objectName()) index=n;
    require(index>=0,"active tab retained");
    drag(tabs,tabs->mapToGlobal(tabs->tabRect(index).center()),props->mapToGlobal(props->rect().center()));
    require(w.tabifiedDockWidgets(props).contains(layers) && w.tabifiedDockWidgets(paths).contains(channels),"direct tab drag");
    channels->raise();
    layers->raise();
    settle();
    auto* pair=channels->findChild<QTabBar*>("studioTitleTabs");
    require(pair && pair->isVisible(),"source tabs visible");
    drag(pair,grip(pair),layers->mapToGlobal(layers->rect().center()));
    require(w.tabifiedDockWidgets(layers).contains(paths) && w.tabifiedDockWidgets(layers).contains(channels),"merge full tab group");
    auto* single=w.findChild<QDockWidget*>("studio.openAiToolsDock");
    require(single && single->isVisible() && w.tabifiedDockWidgets(single).isEmpty(),"standalone AI panel");
    {
      channels->raise();
      settle();
      require(channels->geometry().intersects(w.rect()),"drop target visible");
      auto* title=single->titleBarWidget();
      drag(title,title->mapToGlobal(title->rect().center()),channels->mapToGlobal(channels->rect().center()));
      require(w.tabifiedDockWidgets(channels).contains(single),"direct standalone drag");
    }
  }
  static void check_studio_preview() {
    MainWindow w;
    w.resize(1500,1000);
    w.show();
    Document d(100,100,PixelFormat::rgba8());
    QImage image(100,100,QImage::Format_RGBA8888);
    image.fill(Qt::gray);
    d.add_pixel_layer("grey",pixels_from_image_native(image));
    w.add_document_session(std::move(d),"preview");
    w.new_color_adjustment_group(true);
    QApplication::processEvents();
    QWidget* panel=nullptr;
    for (auto* page:w.findChildren<QWidget*>("studioAdjustmentProperties"))
      if (page->isVisible() && page->visibleRegion().isEmpty()==false) panel=page;
    if (!panel) panel = w.findChild<QDockWidget*>("studio.propertiesDock")->findChild<QWidget*>("studioAdjustmentProperties");
    require(panel && panel->isVisible(), "adjustment panel visible");
    const auto sliders=panel->findChildren<QSlider*>();
    require(sliders.size()==9, "nine sliders");
    const auto before=qimage_from_document(w.document(),true);
    auto* slider=sliders.front();
    slider->setSliderDown(true);
    slider->setSliderPosition(40);
    QApplication::processEvents();
    const auto during=qimage_from_document(w.document(),true);
    require(before!=during,"grade while pressed");
    slider->setSliderPosition(-30);
    QApplication::processEvents();
    const auto reversed=qimage_from_document(w.document(),true);
    require(during!=reversed,"reverse drag");
    slider->setSliderDown(false);
    require(qimage_from_document(w.document(),true)==reversed,"release keeps preview");
    const auto dir=qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR");
    for (auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme,false);
      QApplication::processEvents();
      if (!dir.isEmpty()) panel->grab().save(dir+(scheme==ColorSchemePreference::Light?"/grade-light.png":"/grade-dark.png"));
    }
    w.undo();
    require(qimage_from_document(w.document(),true)==before,"one undo restores grade");
  }

  static void check_tab_memory() {
    auto settle=[] { QEventLoop loop; QTimer::singleShot(350,&loop,&QEventLoop::quit);loop.exec(); };
    const QStringList defaults{"customCharacterDock","studio.layersDock","studio.propertiesDock"};
    const QStringList picks{"studio.colorDock","studio.pathsDock","customActionsDock"};
    for (int n=0;n<2;++n) {
      MainWindow w;
      w.resize(1500,1000);
      w.show();
      settle();
      w.add_document_session(Document(64,64,PixelFormat::rgba8()),"test");
      if(!n) {
        w.findChild<QDockWidget*>("customActionsDock")->show();
        w.findChild<QDockWidget*>("studio.propertiesDock")->raise();
      }
      settle();
      for (int i=0;i<3;++i) {
        auto* dock=w.findChild<QDockWidget*>(n?picks[i]:defaults[i]);
        qInfo()<<"tab"<<n<<i<<(dock?dock->objectName():QString{})<<(dock?dock->geometry():QRect{});
        require(dock && dock->isVisible() && dock->geometry().intersects(w.rect()),"expected active panel");
        if(n) continue;
        auto* tabs=dock->findChild<QTabBar*>("studioTitleTabs");
        require(tabs && tabs->isVisible(),"active tab strip");
        int index=0;
        while(index<tabs->count() && tabs->tabData(index)!=picks[i]) ++index;
        require(index<tabs->count(),"tab present");
        const auto pos=tabs->tabRect(index).center();
        for(auto type:{QEvent::MouseButtonPress,QEvent::MouseButtonRelease}) {
          QMouseEvent e(type,pos,tabs->mapToGlobal(pos),Qt::LeftButton,type==QEvent::MouseButtonPress?Qt::LeftButton:Qt::NoButton,Qt::NoModifier);
          QApplication::sendEvent(tabs,&e);
        }
        settle();
      }
      w.save_studio_workspace();
    }
  }
  static void check_startup_layers() {
    auto settle = [] {
      QEventLoop loop;
      QTimer::singleShot(200, &loop, &QEventLoop::quit);
      loop.exec();
    };
    auto active = [](MainWindow& w, const QString& id) {
      auto* dock = w.findChild<QDockWidget*>(id);
      return dock && dock->isVisible() && dock->geometry().intersects(w.rect());
    };
    for (int launch = 0; launch < 2; ++launch) {
      MainWindow w;
      w.resize(1400, 900);
      w.show();
      settle();
      w.add_document_session(Document(64,64,PixelFormat::rgba8()), "First");
      settle();
      require(active(w, "studio.layersDock") && !active(w,"studio.channelsDock"), "Layers on startup");
      w.findChild<QDockWidget*>("studio.channelsDock")->raise();
      settle();
      w.add_document_session(Document(64,64,PixelFormat::rgba8()), "Second");
      settle();
      require(active(w,"studio.channelsDock"), "keep manual Channels selection");
      w.save_studio_workspace();
    }
  }
  static void check_yahei() {
    for (const QString family : {"Microsoft YaHei", "Microsoft YaHei UI", "微软雅黑", "微软雅黑 UI"}) {
      const auto styles = available_text_family_styles(family);
      for (const QString style : {"", "Regular", "Semilight", "Light", "Semibold", "Bold", "Heavy"}) {
        const auto font = render_text_font_for_display_family(family, 100, style == "Bold", false, 3, style);
        const auto face = QRawFont::fromFont(font);
        const auto advances = face.advancesForGlyphIndexes(face.glyphIndexesForString("12"));
        const auto expected = style.isEmpty() ? QString("Regular") : style;
        qInfo() << family << style << face.familyName() << face.styleName() << advances;
        require(styles.contains(expected, Qt::CaseInsensitive), "missing picker style");
        require(face.styleName().compare(expected, Qt::CaseInsensitive) == 0, "incorrect resolved face");
        if (expected == "Regular")
          require(advances.size() == 2 && advances[0] == advances[1], "incorrect YaHei regular digit metrics");
      }
    }
  }
  static void check_bitmap_scale_hint() {
    app_settings().setValue("studio/skipBitmapScaleHint", false);
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    Document doc(320, 240, PixelFormat::rgba8());
    PixelBuffer pixels(320, 240, PixelFormat::rgba8());
    pixels.clear(255);
    const auto id = doc.add_pixel_layer("Photo", pixels).id();
    w.add_document_session(std::move(doc), "Scale hint");
    auto* canvas = w.canvas_;
    auto resize = [&](const QRectF& rect) {
      require(canvas->set_layer_frame(rect), "resize bitmap");
      QApplication::processEvents();
      return canvas->findChild<QFrame*>("bitmapScaleHint");
    };
    require(!resize({0, 0, 160, 120}) && !resize({20, 10, 80, 60}), "no hint on shrinking");
    auto* card = resize({25, 35, 200, 150});
    require(card && card->isVisible(), "show hint on enlargement");
    auto* restore = card->findChild<QPushButton*>("restoreBitmapOriginal");
    require(restore && restore->isVisible(), "recoverable bitmap");
    const auto capture = qEnvironmentVariable("PATCHY_HINT_CAPTURE");
    if (!capture.isEmpty()) {
      for (auto scheme : {ColorSchemePreference::Dark, ColorSchemePreference::Light}) {
        ThemeManager::instance().set_preference(scheme, false);
        QApplication::processEvents();
        card->grab().save(capture + (scheme == ColorSchemePreference::Dark ? "/dark.png" : "/light.png"));
      }
    }
    restore->click();
    const auto* layer = std::as_const(w).document().find_layer(id);
    const auto placed = layer ? smart_object_placement_from_layer(*layer) : std::nullopt;
    require(placed && placed->width == 320 && placed->height == 240 &&
            placed->transform[0] == 25 && placed->transform[1] == 35 &&
            placed->transform[4] == 225 && placed->transform[5] == 185,
            "original resolution at current placement");
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    require(!resize({25, 35, 100, 75}) && !resize({25, 35, 200, 150}), "no hint for smart objects");
  }

  static void check_action_gestures() {
    app_settings().setValue("customActions/library", QVariantMap{
        {"Gesture", QVariantList{QVariantMap{{"kind","command"},{"id","select.all"}}}}});
    app_settings().setValue("customActions/groups", QVariantMap{{"Group", QStringList{"Gesture"}}});
    MainWindow w;
    w.resize(1200, 800);
    w.show();
    Document doc(320, 240, PixelFormat::rgba8());
    QImage image(320, 240, QImage::Format_RGBA8888);
    image.fill(Qt::red);
    const auto id = doc.add_pixel_layer("Box", pixels_from_image_native(image)).id();
    w.add_document_session(std::move(doc), "Gestures");
    auto* canvas = w.canvas_;
    auto* tree = w.action_tree_;
    auto* item = tree->findItems("Gesture", Qt::MatchExactly | Qt::MatchRecursive).front();
    require(item->parent(), "group restored");
    auto* record = w.findChild<QPushButton*>("actionRecordButton");
    auto* stop = w.findChild<QPushButton*>("actionStopButton");
    item->setExpanded(true);
    for (auto theme : {ColorSchemePreference::Dark, ColorSchemePreference::Light}) {
      ThemeManager::instance().set_preference(theme, false);
      tree->setCurrentItem(item);
      const auto initial = record->toolTip();
      tree->setCurrentItem(item->child(0));
      QApplication::processEvents();
      require(record->isEnabled() && record->accessibleName() == record->toolTip() &&
              record->toolTip() != initial && !record->grab().isNull(), "last step shows continue recording");
    }
    record->click();
    require(w.recording_name_ == "Gesture", "resume grouped action");
    auto steps = [&] { return w.recorded_actions_.value("Gesture").toList(); };
    auto last = [&] { return steps().last().toMap(); };
    w.hotkey_registry_.find_command("select.all")->action->trigger();
    require(steps().size() == 2 && last().value("id") == "select.all", "record select all once");
    w.hotkey_registry_.find_command("select.deselect")->action->trigger();
    auto drag = [&](QPoint start, QPoint end) {
      for (auto type : {QEvent::MouseButtonPress, QEvent::MouseMove, QEvent::MouseButtonRelease}) {
        const auto pos = canvas->widget_position_for_document_point(type == QEvent::MouseButtonPress ? start : end);
        QMouseEvent event(type, pos, canvas->mapToGlobal(pos), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(canvas, &event);
      }
    };
    w.activate_tool(CanvasTool::Marquee);
    drag({40,30},{230,170});
    const auto rect = canvas->selection_readout_rect();
    require(rect && last().value("kind") == "marquee", "record document rectangle");
    const auto rectangle = last();
    w.align_to_canvas_ = false;
    require(w.align_selected_layers(AlignEdge::HorizontalCenter) && w.align_selected_layers(AlignEdge::VerticalCenter)
            && last().value("kind") == "alignLayers", "record alignment");
    w.hotkey_registry_.find_command("select.deselect")->action->trigger();
    stop->click();
    require(tree->currentItem() == item->child(item->childCount()-1), "follow last step");
    record->click();
    w.activate_tool(CanvasTool::Move);
    auto bounds = [&] { return std::as_const(w).document().find_layer(id)->bounds(); };
    const auto before = bounds();
    const int count = steps().size();
    drag({before.x+20,before.y+20}, {before.x+55,before.y+45});
    require(last().value("kind") == "translateLayers" && steps().size() == count+1, "single drag step");
    const auto after = bounds();
    require(after.x-before.x == last().value("dx").toInt() && after.y-before.y == last().value("dy").toInt(),
            "actual translation");
    w.toggle_layer_effects_expanded(id);
    w.toggle_layer_smart_filters_expanded(id);
    stop->click();
    const auto saved = steps();
    require(saved.front().toMap().value("id") == "select.all" &&
            app_settings().value("customActions/library").toMap().value("Gesture").toList() == saved, "append persisted");
    require(w.replay_step(rectangle) && canvas->selection_readout_rect() == rect, "rectangle replay");
    w.align_to_canvas_ = true;
    for (int repeat = 0; repeat < 2; ++repeat) {
      w.findChild<QPushButton*>("actionPlayButton")->click();
      require(bounds() == after && w.align_to_canvas_ && !canvas->selection_readout_rect() &&
              w.session().expanded_layer_effects.contains(id) && w.session().collapsed_smart_filters.contains(id) &&
              steps() == saved, "repeatable playback without changing settings");
    }
    Document filters(90, 80, PixelFormat::rgba8());
    PixelBuffer pixels(90, 80, PixelFormat::rgba8());
    pixels.clear(255);
    const auto source = filters.add_pixel_layer("Filtered", pixels).id();
    const auto other = filters.add_pixel_layer("Other", pixels).id();
    w.add_document_session(std::move(filters), "Filter visibility");
    w.select_layers_in_layer_list({source}, source);
    require(w.convert_layers_to_smart_object({source}), "create filter target");
    const auto smart = w.document().active_layer_id().value();
    SmartFilterEntry blur;
    blur.kind = SmartFilterKind::GaussianBlur;
    blur.parameters = GaussianBlurSmartFilter{3.5};
    w.paste_smart_filters(smart, std::span(&blur, 1));
    w.select_layers_in_layer_list({other}, other);
    tree->setCurrentItem(item->child(item->childCount()-1));
    record->click();
    require(w.set_smart_filter_enabled(smart, 0, false), "hide one filter");
    const auto eye = last();
    require(w.set_smart_filter_stack_enabled(smart, false), "hide filter stack");
    const auto stack = last();
    stop->click();
    require(eye.value("kind") == "smartFilterVisibility" && stack.value("kind") == "smartFilterStackVisibility",
            "filter visibility steps");
    require(w.set_smart_filter_stack_enabled(smart, true) && w.set_smart_filter_enabled(smart, 0, true),
            "restore filters");
    w.select_layers_in_layer_list({other}, other);
    require(w.replay_step(eye) && w.replay_step(stack), "replay non-active filter target");
    const auto* result = std::as_const(w).document().find_layer(smart)->smart_filter_stack();
    require(result && !result->enabled && !result->entries.front().enabled, "filter states restored");
    std::cout << "PASS non-active filter target and filter eyes" << std::endl;
    std::cout << "PASS grouped resume, marquee, alignment, move and disclosure" << std::endl;
  }

  static void check_composition() {
    app_settings().setValue("customActions/library", QVariantMap{
        {"Compose", QVariantList{QVariantMap{{"kind", "layer"}}}},
        {"Source", QVariantList{QVariantMap{{"kind", "layer"}}}}});
    MainWindow window;
    Document doc(64, 64, PixelFormat::rgba8());
    doc.add_pixel_layer("Base", PixelBuffer(64, 64, PixelFormat::rgba8()));
    window.add_document_session(std::move(doc), "Composition");
    auto* tree = window.action_tree_;
    auto* destination = tree->findItems("Compose", Qt::MatchExactly).front();
    auto* source = tree->findItems("Source", Qt::MatchExactly).front();
    tree->setCurrentItem(destination->child(0));
    window.findChild<QPushButton*>("actionRecordButton")->click();
    require(window.recording_name_ == "Compose", "resume from last recorded command");
    tree->setCurrentItem(source);
    window.findChild<QPushButton*>("actionPlayButton")->click();
    window.findChild<QPushButton*>("actionStopButton")->click();
    require(window.recorded_actions_.value("Compose").toList().size() == 2, "append other action steps");
    const auto before = std::as_const(window.document()).layers().size();
    tree->setCurrentItem(destination);
    window.findChild<QPushButton*>("actionPlayButton")->click();
    require(std::as_const(window.document()).layers().size() == before + 2, "composed action replays both steps");
    std::cout << "PASS append and compose recorded actions" << std::endl;
  }
  static void check_design_controls() {
    MainWindow w;
    w.show();
    auto* welcome = w.findChild<QPushButton*>("welcomeHotkeys");
    require(welcome && welcome->isVisible() && !welcome->text().isEmpty(),"welcome shortcut profile");
    for (const auto* title : {"Target A","Target B","Source"}) {
      Document doc(500,300,PixelFormat::rgba8());
      doc.add_pixel_layer("Base",PixelBuffer(500,300,PixelFormat::rgba8()));
      w.add_document_session(std::move(doc),title);
    }
    LiveShapeParams p;
    p.kind=LiveShapeKind::Rectangle; p.left=50; p.top=50; p.right=250; p.bottom=150;
    w.commit_live_shape(p);
    auto id=*w.document().active_layer_id();
    w.activate_tool(CanvasTool::Move);
    w.canvas_->repaint();
    QApplication::processEvents();
    auto* dot=w.canvas_->findChild<QWidget*>("shapeCornerHandle0");
    require(dot && dot->isVisible(),"corner handle shows on selected rectangle");
    auto from=dot->mapToGlobal(QPoint(8,8));
    for (auto type : {QEvent::MouseButtonPress,QEvent::MouseMove,QEvent::MouseButtonRelease}) {
      const auto global=type==QEvent::MouseButtonPress?from:from+QPoint(10,10);
      QMouseEvent e(type,dot->mapFromGlobal(global),global,type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                    type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::AltModifier);
      QApplication::sendEvent(dot,&e);
    }
    const auto rounded=shape_appearance_settings(*std::as_const(w.document()).find_layer(id)).geometry;
    require(rounded && rounded->corner_radii[0]>0 && rounded->corner_radii[1]==0,"drag one independent corner");
    w.undo();
    require(shape_appearance_settings(*std::as_const(w.document()).find_layer(id)).geometry->corner_radii[0]==0,
            "undo radius drag");
    w.add_text_at({60,70});
    auto* editor=w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    editor->insertPlainText("Center anchor");
    editor->selectAll();
    w.apply_text_alignment_to_active_editor("center");
    w.commit_active_text_editor();
    auto text=*w.document().active_layer_id();
    auto center=[&] {
      const auto& l=*std::as_const(w.document()).find_layer(text);
      const auto b=visible_alpha_local_bounds(l);
      return l.bounds().x+b->x+.5*b->width;
    };
    const auto original=center();
    w.text_size_spin_->setValue(w.text_size_spin_->value()*.7);
    require(std::abs(center()-original)<=1,"centered type size anchor");
    w.activate_tool(CanvasTool::Marquee);
    PixelBuffer mask(80,60,PixelFormat::gray8()); std::fill(mask.data().begin(),mask.data().end(),255);
    w.canvas_->set_selection_from_coverage(QRect(170,90,80,60),mask);
    w.refresh_options_bar();
    auto* align=w.findChild<QToolButton*>("moveAlignHCenterButton");
    require(align && !align->isHidden(),"text selection align in options bar");
    align->click();
    require(std::abs(center()-210)<7,"align text to pixel selection");
    {
      HotkeyEditorPanel profile(w.hotkey_registry_, w.menuBar());
      profile.apply_shortcut_set("recommended");
      profile.findChild<QPushButton*>("hotkeySchemeChanges")->click();
      auto* changes = profile.findChild<QTreeWidget*>("hotkeyBindingComparison");
      require(changes && changes->topLevelItemCount() >= 10, "visible list of actual remappings");
      const auto captureDir = qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR");
      if (!captureDir.isEmpty()) {
        profile.resize(840, 530);
        profile.show();
        QApplication::processEvents();
        const auto alignRows = changes->findItems(QKeySequence("Ctrl+Q").toString(QKeySequence::NativeText),
                                                  Qt::MatchExactly, 2);
        require(!alignRows.isEmpty(), "diff includes vertical alignment");
        changes->setCurrentItem(alignRows.first());
        changes->scrollToItem(alignRows.first(), QAbstractItemView::PositionAtCenter);
        require(profile.grab().save(captureDir + "/recommended.png"), "save keyboard scheme illustration");
        profile.hide();
      }
      profile.commit();
    }
    if (QApplication::platformName()=="cocoa") {
      int triggered=0;
      auto* action=w.findChild<QAction*>("layerAlignVCenterAction");
      const auto countConnection = QObject::connect(action,&QAction::triggered,&w,[&triggered] { ++triggered; });
      require(action->isEnabled() && action->shortcuts().contains(QKeySequence("Ctrl+Q")), "recommended vertical binding");
      QTimer watchdog;
      watchdog.setInterval(75);
      QObject::connect(&watchdog,&QTimer::timeout,[] {
        if (auto* d=qobject_cast<QDialog*>(QApplication::activeModalWidget())) d->reject();
      });
      watchdog.start();
      send_native_cmd_q(w.canvas_);
      require(triggered==1,"AppKit Command+Q dispatches vertical alignment exactly once");
      const auto& l=*std::as_const(w.document()).find_layer(text);
      const auto ink=visible_alpha_local_bounds(l);
      require(ink && std::abs(l.bounds().y+ink->y+.5*ink->height-120)<7,"AppKit vertical alignment moves text");
      QObject::disconnect(countConnection);
      std::cout << "PASS native Command+Q applied vertical alignment exactly once" << std::endl;
    }
    auto* face=w.canvas_->findChild<QComboBox*>("floatingTextFace");
    w.canvas_->repaint(); QApplication::processEvents();
    require(face && face->model()==w.text_style_combo_->model(),"floating type shares styles");
#ifdef Q_OS_MACOS
    if (QFontDatabase::hasFamily("MiSans")) {
      w.refresh_text_style_combo("MiSans",{});
      require(w.text_style_combo_->itemData(0).toString().isEmpty(),"Regular first");
      const auto families=available_text_family_styles("MiSans");
      if (families.contains("Regular") && families.contains("Normal")) {
        require(w.text_style_combo_->findData("Normal")>0,"separate Normal and Regular rows");
        const auto regular=QRawFont::fromFont(render_text_font_for_display_family("MiSans",47,false,false,0,{}));
        require(regular.styleName()=="Regular","MiSans renders actual Regular face");
      }
    }
#endif
    auto& src=w.session();
    Layer group(w.document().allocate_layer_id(),"Design group",LayerKind::Group);
    group.add_child(Layer(w.document().allocate_layer_id(),"Child",PixelBuffer(2,2,PixelFormat::rgba8())));
    const auto groupId=w.document().add_layer(std::move(group)).id();
    w.document().set_active_layer(groupId);
    w.refresh_layer_list();w.select_layers_in_layer_list({groupId},groupId);
    QMenu menu;
    w.add_layer_context_export_menu(&menu,true);
    auto* destinations=menu.findChild<QMenu*>("layerContextCopyDestinations");
    require(destinations && destinations->findChildren<QCheckBox*>().size()==2,"two target documents");
    for(auto* choice:destinations->findChildren<QCheckBox*>()) choice->setChecked(true);
    destinations->actions().last()->trigger();
    for(const auto& session:w.sessions_) if(session.get()!=&src) {
      const auto& group=session->document.layers().back();
      require(group.kind()==LayerKind::Group && group.children().size()==1 && group.children()[0].name()=="Child",
              "group copied to each checked document");
    }
    std::cout<<"PASS shortcut profile, corner drag and undo, centered size, selection alignment, shared weights, document copies\n";
  }
  static void check_layout_date_anchor() {
    MainWindow w;
    w.show();
    Document d(1400, 600, PixelFormat::rgba8());
    d.add_pixel_layer("Base", PixelBuffer(1400, 600, PixelFormat::rgba8()));
    w.add_document_session(std::move(d), "Date stack");
    const auto date = QStringLiteral("2026年12月14日 03:46:17");
    std::vector<LayerId> ids;
    for (int i = 0; i < 3; ++i) {
      w.add_text_at({250, 100 + i * 130});
      auto *editor = w.canvas_->findChild<QTextEdit *>("inlineTextEditor");
      require(editor, "date editor");
      editor->insertPlainText(date);
      w.commit_active_text_editor();
      ids.push_back(*w.document().active_layer_id());
    }
    w.select_layers_in_layer_list(ids, ids.back());
    w.refresh_layer_controls();
    w.findChild<QAction *>("layer.auto_layout")->trigger();
    const auto frame = *w.document().active_layer_id();
    auto &doc = w.document();
    auto cfg = studio_layer_settings(*doc.find_layer(frame), "paut");
    require(cfg["flow"].toInt() == 1, "date column");
    cfg["alignX"] = 2;
    set_studio_layer_settings(*doc.find_layer(frame), "paut", cfg);
    reflow_studio_group(doc, *doc.find_layer(frame));
    const auto bounds = [&](LayerId id) { return doc.find_layer(id)->bounds(); };
    const auto first = bounds(ids[0]), second = bounds(ids[1]), original = bounds(frame);
    for (const auto &value : {QStringLiteral("000") + date, date}) {
      w.edit_text_layer(ids.back());
      auto *editor = w.canvas_->findChild<QTextEdit *>("inlineTextEditor");
      require(editor, "edit last date");
      editor->selectAll();
      editor->insertPlainText(value);
      w.commit_active_text_editor();
      const auto box = bounds(frame);
      require(box.x + box.width == original.x + original.width && box.y == original.y, "hold right edge");
      require(value == date ? box.width == original.width : box.width > original.width, "date width follows edit");
      require(bounds(ids[0]) == first && bounds(ids[1]) == second, "unchanged dates stay put");
    }
    cfg["anchorX"] = 0;
    require(studio_resize_anchor(cfg, true) == 0, "explicit left anchor wins");
  }

  static void check_layout_arrows(bool column) {
    MainWindow w;
    w.show();
    Document d(500, 500, PixelFormat::rgba8());
    d.add_pixel_layer("Base", PixelBuffer(500, 500, PixelFormat::rgba8()));
    std::vector<LayerId> ids;
    for (int i : {2, 0, 1}) {
      auto &l = d.add_pixel_layer("Tile", PixelBuffer(500, 500, PixelFormat::rgba8()));
      l.set_pixels(PixelBuffer(30, 30, PixelFormat::rgba8()));
      l.set_bounds({20 + (column ? 0 : i * 50), 20 + (column ? i * 50 : 0), 30, 30});
      ids.push_back(l.id());
    }
    w.add_document_session(std::move(d), "Layout");
    w.canvas_->set_tool(CanvasTool::Move);
    w.select_layers_in_layer_list(ids, ids.back());
    w.refresh_layer_controls();
    auto *create = w.findChild<QAction *>("layer.auto_layout");
    require(create && create->isEnabled(), "layout enabled for siblings");
    create->trigger();
    const auto frame = *w.document().active_layer_id();
    const auto settings = studio_layer_settings(*w.document().find_layer(frame), "paut");
    require(settings["flow"].toInt(-1) == int(column) && settings["gap"].toInt() == 20, "infer axis and gap");
    const auto id = ids[1];
    w.document().set_active_layer(id);
    w.select_layers_in_layer_list({id}, id);
    auto press = [&](int key) {
      QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier);
      QApplication::sendEvent(w.canvas_, &e);
    };
    auto at = [&](int index) {
      const auto b = w.document().find_layer(id)->bounds();
      return w.document().find_layer(frame)->children().at(column ? 2-index : index).id() == id &&
             (column ? b.y : b.x) == 20 + 50 * index;
    };
    if (column) {
      auto trial=w.document();
      const QPoint delta(51,28);
      std::vector<std::pair<LayerId,QPoint>> offsets;
      for(auto child:ids){
        auto* l=trial.find_layer(child);
        auto b=l->bounds(); b.x+=delta.x();b.y+=delta.y();l->set_bounds(b);
        offsets.emplace_back(child,delta);
      }
      move_studio_frames(trial,offsets);
      reflow_studio_group(trial,*trial.find_layer(frame));
      require(trial.find_layer(id)->bounds().x==71 && trial.find_layer(id)->bounds().y==48,"moved frame stays put");
      w.document().find_layer(id)->pixels().pixel(1,1)[3]=128;
      w.document().find_layer(ids[0])->pixels().pixel(1,1)[3]=255;
      w.document().find_layer(ids[0])->set_visible(false);
      w.canvas_->select_layer_opaque_pixels(frame);
      require(w.canvas_->selection_alpha_at({21,21})==128 && w.canvas_->selection_alpha_at({21,121})==0,"group opacity and hidden child");
      w.document().find_layer(ids[0])->set_visible(true);
      w.canvas_->clear_selection();
    }
    require(at(0), "initial order follows the canvas");
    {
      auto trial = w.document();
      int changes = 0;
      auto drop = [&](QPoint at) {
        return drop_studio_items(trial, {id}, at, at-QPoint(35,35), [&]{ ++changes; });
      };
      require(drop({30,32}) && changes==0, "same slot ignores free movement");
      require(drop(column ? QPoint(32,140) : QPoint(140,32)) && changes==1, "drag reorders layout");
      const auto moved = trial.find_layer(id)->bounds();
      require(moved.x==(column?20:120) && moved.y==(column?120:20), "drag snaps to slot");
      require(drop({220,220}) && changes==2 && trial.find_layer(frame)->children().size()==2 &&
              trial.layers().back().id()==id, "outside drop detaches item");
      require(!drop({250,250}), "detached layer moves freely");
      for (auto mode : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(mode,false);
        QApplication::processEvents();
        auto img = w.cached_layer_content_thumbnail(*w.document().find_layer(frame),500,500).toImage()
                       .scaled(28,28);
        auto bar = img.pixelColor(column?14:10,column?10:14);
        auto gap = img.pixelColor(14,14);
        require(bar.red()>190 && gap.blue()>gap.red()+60,"layout bars reflect flow in both themes");
      }
    }
    press(column ? Qt::Key_Down : Qt::Key_Right);
    require(at(1), "move forward by one slot");
    press(column ? Qt::Key_Up : Qt::Key_Left);
    require(at(0), "move back by one slot");
    press(column ? Qt::Key_Up : Qt::Key_Left);
    require(at(0), "edge does not nudge");
    w.undo();
    require(at(1), "undo order and position");
    const auto last = ids[0];
    require(w.apply_layer_drop_move({{id}, last, column ? LayerDropPosition::BelowItem : LayerDropPosition::AboveItem}), "panel drag");
    require(at(2), "panel drag updates canvas position");
    w.undo();
    require(at(1), "undo panel drag");
    w.redo();
    require(at(2), "redo panel drag");
    w.document().set_active_layer(id);
    w.select_layers_in_layer_list({id}, id);
    w.move_active_layer(column ? 1 : -1);
    require(at(1), "panel move down updates position");
    w.arrange_selected_layers_to_end(true);
    require(at(column ? 0 : 2), "bring to front updates position");
    w.undo();
    require(at(1), "undo bring to front");
    w.document().set_active_layer(id);
    w.select_layers_in_layer_list({id}, id);
    w.duplicate_active_layer();
    const auto copy = *w.document().active_layer_id();
    require(copy != id, "duplicate is selected");
    const auto checkPositions = [&](int count) {
      const auto &group = *std::as_const(w.document()).find_layer(frame);
      require(int(group.children().size()) == count, "layout child count");
      require(studio_layer_settings(group, "paut")["gap"].toInt() == 20, "preserve gap");
      require((column ? group.bounds().height : group.bounds().width) == count * 50 - 20, "hug copies");
      for (int i = 0; i < count; ++i) {
        const auto &child = group.children()[i];
        if (count == 4 && i == 2) require(child.id() == copy, "insert after source");
        const auto b = child.bounds();
        require((column ? b.y : b.x) == 20 + 50 * (column ? count-1-i : i), "immediate spacing after duplicate");
      }
    };
    checkPositions(4);
    w.undo();
    checkPositions(3);
    w.redo();
    checkPositions(4);
  }

  static void check_design_workflow(const QString &dir, bool layoutOnly = false) {
    MainWindow w;
    w.show();
    Document d(550, 240, PixelFormat::rgba8());
    d.add_pixel_layer("Base", PixelBuffer(550, 240, PixelFormat::rgba8()));
    w.add_document_session(std::move(d), "Button design");
    LiveShapeParams p;
    p.kind = LiveShapeKind::RoundedRectangle;
    p.left = 15;
    p.top = 20;
    p.right = 220;
    p.bottom = 100;
    w.commit_live_shape(p);
    const auto shape = *w.document().active_layer_id();
    w.add_text_at({45, 40});
    auto *editor = w.canvas_->findChild<QTextEdit *>("inlineTextEditor");
    require(editor, "new text editor");
    editor->insertPlainText("Button");
    w.commit_active_text_editor();
    const auto text = *w.document().active_layer_id();
    w.select_layers_in_layer_list({shape, text}, text);
    w.refresh_layer_controls();
    auto button = [&](const QString &command) {
      for (auto *panel : w.findChildren<QWidget *>("studioLayoutComponents"))
        for (auto *b : panel->findChildren<QPushButton *>())
          if (b->text() == command)
            return b;
      throw std::runtime_error("missing design command");
    };
    bool createdFromMenu=false;
    QTimer::singleShot(20,&w,[&] {
      auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
      if(!menu) return;
      for(auto* action:menu->actions()) {
        if(action->text()=="Create auto layout") {
          action->trigger();
          createdFromMenu=true;
          break;
        }
      }
      menu->close();
    });
    w.show_layer_context_menu({-1,-1});
    require(createdFromMenu,"create auto layout directly from layer context menu");
    for(const auto& p:{std::pair{"layer.auto_layout","Shift+A"},std::pair{"layer.create_component","Ctrl+Alt+K"}}){
      auto* cmd=w.findChild<QAction*>(p.first);
      require(cmd && cmd->shortcut()==QKeySequence(p.second) && cmd->isShortcutVisibleInContextMenu(),"Figma shortcut visible on shared menu action");
    }
    const auto frame = *w.document().active_layer_id();
    const auto width = [&] {
      return w.document()
                 .find_layer(shape)
                 ->vector_shape()
                 ->path.bounds()
                 ->right -
             w.document()
                 .find_layer(shape)
                 ->vector_shape()
                 ->path.bounds()
                 ->left;
    };
    const double first = width();
    require(!studio_layer_settings(*w.document().find_layer(frame), "paut")
                 .isEmpty(),
            "auto layout created");
    w.edit_text_layer(text);
    editor = w.canvas_->findChild<QTextEdit *>("inlineTextEditor");
    require(editor, "edit label");
    editor->selectAll();
    editor->insertPlainText("This is a much longer button label");
    auto settlePreview = [] {
      QEventLoop loop;
      QTimer::singleShot(150, &loop, &QEventLoop::quit);
      loop.exec();
    };
    settlePreview();
    const auto expanded = width();
    require(expanded > first + 20, "background grows before commit");
    editor->selectAll();
    editor->insertPlainText("Hi");
    settlePreview();
    require(width() < expanded, "background shrinks before commit");
    require(w.cancel_active_text_editor() && std::abs(width() - first) < 1, "cancel restores button");
    w.edit_text_layer(text);
    editor = w.canvas_->findChild<QTextEdit *>("inlineTextEditor");
    require(editor, "reopen label");
    editor->selectAll();
    editor->insertPlainText("This is a much longer button label");
    w.update_text_editor_preview(editor);
    w.commit_active_text_editor();
    require(std::abs(width() - expanded) < 1, "committed width matches preview");
    w.undo();
    require(std::abs(width() - first) < 1, "one undo restores text and layout");
    {
      Document previous=w.document(), current=previous, local=previous;
      local.find_layer(text)->set_name("Instance caption");
      auto* newShape=current.find_layer(shape);
      auto v=*newShape->vector_shape();
      v.fill.color={34,180,87};
      newShape->set_vector_shape(v);
      require(inherit_component_properties(local,previous,current),"instance inherited the master fill");
      require(local.find_layer(shape)->vector_shape()->fill.color==v.fill.color &&
              local.find_layer(text)->name()=="Instance caption","local override and inherited paint coexist");
      auto* inner=local.find_layer(frame);
      auto cfg=studio_layer_settings(*inner,"paut"); cfg["widthMode"]=2;
      set_studio_layer_settings(*inner,"paut",cfg);
      Layer outer(local.allocate_layer_id(),"Outer",LayerKind::Group);
      outer.children().push_back(local.find_layer(shape)->clone_with_id(local.allocate_layer_id()));
      outer.children().push_back(*inner);
      set_studio_layer_settings(outer,"paut",{{"widthMode",1},{"width",310},{"left",25},{"right",15}});
      require(reflow_studio_group(local,outer),"reflow nested container");
      const auto b=outer.children()[1].children()[0].vector_shape()->path.bounds();
      require(b && std::abs(b->right-b->left-270)<1,"nested Fill uses the parent inner width");
    }
    if (layoutOnly) {
      auto *container = w.document().find_layer(frame);
      auto cfg = studio_layer_settings(*container, "paut");
      cfg["anchorX"] = 2;
      set_studio_layer_settings(*container, "paut", cfg);
      const auto right = w.document().find_layer(shape)->vector_shape()->path.bounds()->right;
      w.edit_text_layer(text);
      editor = w.canvas_->findChild<QTextEdit *>("inlineTextEditor");
      require(editor, "edit shorter label");
      editor->selectAll();
      editor->insertPlainText("X");
      w.commit_active_text_editor();
      require(width() < first && std::abs(w.document().find_layer(shape)->vector_shape()->path.bounds()->right - right) < 1,
              "shorter label contracts from the right anchor");
      return;
    }
    w.select_layers_in_layer_list({frame}, frame);
    button("Create component")->click();
    const auto main = *w.document().active_layer_id();
    require(
        studio_layer_settings(*w.document().find_layer(main), "pcmp")["master"]
            .toBool(),
        "create main component");
    button("New instance")->click();
    const auto instance = *w.document().active_layer_id();
    require(main != instance, "create instance");
    auto &parent = w.session();
    const auto source = [&](LayerId id) {
      return smart_object_source_uuid(*parent.document.find_layer(id));
    };
    require(source(main) == source(instance), "initial shared source");
    w.select_layers_in_layer_list({main}, main);
    w.refresh_layer_controls();
    w.open_smart_object_contents();
    w.add_text_at({2, 3});
    editor = w.canvas_->findChild<QTextEdit *>("inlineTextEditor");
    require(editor, "template editor");
    editor->insertPlainText("Master");
    w.commit_active_text_editor();
    const auto before = source(main);
    require(w.commit_smart_object_child_session(w.session()), "save template");
    w.activate_document_session(parent);
    require(source(main) != before && source(main) == source(instance),
            "master edit updates instance");
    w.select_layers_in_layer_list({instance}, instance);
    w.refresh_layer_controls();
    w.open_smart_object_contents();
    w.add_text_at({3, 5});
    editor = w.canvas_->findChild<QTextEdit *>("inlineTextEditor");
    require(editor, "instance editor");
    editor->insertPlainText("Override");
    w.commit_active_text_editor();
    require(w.commit_smart_object_child_session(w.session()),
            "save component override");
    w.activate_document_session(parent);
    require(source(main) != source(instance), "instance edit isolates content");
    w.select_layers_in_layer_list({instance}, instance);
    w.refresh_layer_controls();
    const auto sibling=w.duplicate_layers({instance}).front();
    const auto siblingSource=source(sibling);
    w.select_layers_in_layer_list({instance},instance);w.refresh_layer_controls();
    w.open_smart_object_contents();
    w.add_text_at({170,72});
    editor=w.canvas_->findChild<QTextEdit*>("inlineTextEditor");require(editor,"copied override editor");
    editor->insertPlainText("Published");w.commit_active_text_editor();
    require(w.commit_smart_object_child_session(w.session()),"commit duplicated override");
    w.activate_document_session(parent);w.select_layers_in_layer_list({instance},instance);w.refresh_layer_controls();
    require(source(sibling)==siblingSource && source(instance)!=source(sibling),"duplicate of customized instance edits independently");
    const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    if(!capture.isEmpty()){
      auto& lang=LocalizationManager::instance();const auto initial=lang.current_language();lang.set_language("zh_CN",false);
      QApplication::processEvents();
      for(auto* panel:w.findChildren<QWidget*>("studioLayoutComponents"))
        if(panel->isVisible()){panel->grab().save(capture+"/component.png");break;}
      lang.set_language(initial,false);QApplication::processEvents();
    }
    button("Push to main")->click();
    require(source(main) == source(instance), "push instance into template");
    const auto* rebased=parent.document.metadata().smart_objects.find(source(sibling));
    require(rebased && rebased->file_bytes,"customized sibling source remains embedded");
    auto rebasedDoc=psd::DocumentIo::read(*rebased->file_bytes);
    auto hasPublished=[](auto&& self,const auto& layers)->bool{
      for(const auto& layer:layers){
        if(layer.name()=="Published" || self(self,layer.children()))return true;
      }
      return false;
    };
    require(hasPublished(hasPublished,rebasedDoc.layers()),"pushing a new layer updates customized siblings");
    button("Go to main")->click();
    require(parent.document.active_layer_id()==main,"navigate instance to master");
    w.select_layers_in_layer_list({sibling},sibling);w.refresh_layer_controls();
    button("Reset contents")->click();require(source(sibling)==source(main),"reset instance contents");
    button("Detach instance")->click();
    const auto* detached=std::as_const(parent.document).find_layer(*parent.document.active_layer_id());
    require(detached && detached->kind()==LayerKind::Group && !detached->children().empty() &&
            studio_layer_settings(*detached,"pcmp").isEmpty(),"detach keeps editable layers in a standalone folder");
    w.select_layers_in_layer_list({instance},instance);w.refresh_layer_controls();
    const auto path = dir + "/component.psd";
    require(w.save_document_to_path(path), "save component PSD");
    const auto reopened = psd::DocumentIo::read_file(path.toStdString());
    require(studio_component_master(
                reopened,
                studio_layer_settings(*parent.document.find_layer(instance),
                                      "pcmp")["family"]
                    .toString()),
            "component identity survives PSD");
    w.open_text_character_dialog();
    for (int i = 0; i < 7; ++i) {
      auto *b =
          w.findChild<QToolButton *>(QString("characterLayerAlign%1").arg(i));
      require(b && b->property("alignment").isValid(),
              "seven paragraph alignment controls");
    }
    QTimer::singleShot(100, &w, [&] {
      auto *popup = w.findChild<QDialog *>("statusHotkeysPopup");
      if (popup)
        popup->reject();
    });
    w.findChild<QToolButton *>("statusHotkeys")->click();
    Document other(80,60,PixelFormat::rgba8());other.add_pixel_layer("Background",PixelBuffer(80,60,PixelFormat::rgba8()));
    w.add_document_session(std::move(other),"Other.psd");
    w.findChild<QToolButton*>("studioOneStep")->setChecked(true);
    QEventLoop slide;QTimer::singleShot(250,&slide,&QEventLoop::quit);slide.exec();
    auto* strip=w.findChild<QListWidget*>("studioOneStepProjects");
    require(strip && strip->count()>=4,"OneStep includes master project, two child documents and separate project");
    int parentRow=-1;
    for(int i=0;i<strip->count();++i)if(strip->item(i)->data(Qt::UserRole).toLongLong()==parent.session_id)parentRow=i;
    require(parentRow>=0 && strip->item(parentRow)->data(Qt::UserRole+4).toBool(),"parent begins a family frame");
    int last=parentRow;
    while(last+1<strip->count() && strip->item(last+1)->data(Qt::UserRole+2).toInt()>0)++last;
    require(last>=parentRow+2 && last+1<strip->count() && strip->item(last)->data(Qt::UserRole+5).toBool(),"all child cards precede the next project's frame");
    strip->setFixedHeight(720);strip->scrollToTop();QApplication::processEvents();
    const auto family=strip->viewport()->grab().toImage();
    const auto boundary=strip->visualItemRect(strip->item(parentRow)).bottom();
    const int dpr=qRound(family.devicePixelRatio());
    const auto edge=family.pixelColor(3*dpr,(boundary-2)*dpr);
    require(edge!=family.pixelColor(0,(boundary-2)*dpr) && edge==family.pixelColor(3*dpr,(boundary+2)*dpr),"family outline spans row boundaries continuously");
    if(!capture.isEmpty())strip->viewport()->grab().save(capture+"/one-step-family.png");
  }
  static void check_welcome_stability(const QString& dir) {
    app_settings().setValue("studio/archiveDaily",true);
    app_settings().setValue("studio/archiveRoot",dir);
    StartPanel panel;
    QStringList files;
    for (int i=0;i<46;++i) files << dir+QString("/file-%1.png").arg(i);
    panel.set_recent_files(files);
    panel.set_recent_grid_view(true);
    panel.show();
    auto* list=panel.findChild<QListWidget*>("startPanelRecentList");
    auto* scroll=panel.findChild<QScrollArea*>("startPanelWebScroll");
    require(list && scroll, "welcome gallery");
    for(auto theme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(theme,false);
      // Match MainWindow's refresh of existing style sheets when the scheme changes.
      rebuild_themed_styles_in(panel);
      auto* bar = scroll->verticalScrollBar();
      const auto has_thumb = [bar] {
        const QImage pixels = bar->grab().toImage();
        for (int y = 0; y < pixels.height(); ++y)
          for (int x = 0; x < pixels.width(); ++x)
            if (pixels.pixelColor(x,y).rgb() != patchy::ui::theme().window_bg.rgb()) return true;
        return false;
      };
      const auto resize_home = [&](int height) {
        panel.resize(1440, height);
        for (int n = 0; n < 15; ++n) QApplication::processEvents();
      };
      resize_home(1800);
      require(bar->maximum() == 0 && !has_thumb(), "no page outline when all of Home fits");
      const auto frame = panel.grab().toImage();
      const auto scale = frame.devicePixelRatio();
      const QPoint middle = bar->mapTo(&panel, bar->rect().center());
      require(frame.pixelColor(middle * scale) == frame.pixelColor(QPoint(panel.width()-5, middle.y()) * scale),
              "idle gutter matches the page background");
      resize_home(460);
      require(bar->maximum() > 0, "short Home still scrolls");
      bar->setValue(bar->maximum());
      require(has_thumb() && scroll->widget()->y() < 0, "show the thumb while scrolling");
      bar->setAttribute(Qt::WA_UnderMouse, false);
      QEventLoop pause;
      QTimer::singleShot(1050, &pause, &QEventLoop::quit);
      pause.exec();
      require(!has_thumb(), "no permanent scrollbar in an idle Home");
      bar->setAttribute(Qt::WA_UnderMouse, true);
      require(has_thumb(), "hover reveals the thumb");
      bar->setAttribute(Qt::WA_UnderMouse, false);
      bar->setValue(0);
      for(int w : {1722,1718,1710, 1696, 1440, 1120, 850, 714, 720}) {
        panel.resize(w,620);
        for(int t=0;t<20;++t) QApplication::processEvents();
        const int h=scroll->widget()->height()+panel.height()-scroll->height();
        for(int offset : {-15,-3,-1,0,1,2,3,4,5,6,7,8,9,10,15,100}) {
          panel.resize(w,h+offset);
          for(int t=0;t<25;++t) QApplication::processEvents();
          const QRect before(list->mapTo(&panel,QPoint()),list->size());
          for(int t=0;t<12;++t) {
            QApplication::processEvents();
            const QRect after(list->mapTo(&panel,QPoint()),list->size());
            if(before!=after) qWarning()<<"unstable"<<panel.size()<<before<<after<<scroll->viewport()->size()<<list->gridSize();
            require(before==after,"stationary recent grid");
          }
        }
      }
      const auto out=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if(!out.isEmpty()) panel.grab().scaledToWidth(600).save(out+(theme==ColorSchemePreference::Light?"/welcome-light.png":"/welcome-dark.png"));
    }
  }

  static void check_welcome_profiles(bool header_only = false) {
    MainWindow window;
    window.resize(1100, 750);
    window.show();
    QApplication::processEvents();
    const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (const auto theme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(theme, false);
      QApplication::processEvents();
      auto* calendar = window.findChild<QCalendarWidget*>("welcomeIncomeCalendar");
      require(calendar && calendar->weekdayTextFormat(Qt::Saturday) == calendar->weekdayTextFormat(Qt::Monday)
              && calendar->weekdayTextFormat(Qt::Sunday) == calendar->weekdayTextFormat(Qt::Monday),
              "weekend headers and dates use the normal weekday format");
      for (const auto* button : window.findChildren<QToolButton*>()) {
        require(!button->property("profileUrl").isValid() && !button->objectName().startsWith("profile-"),
                "no standalone profile buttons on welcome");
      }
      auto* fork = window.findChild<QLabel*>("startPanelFork");
      require(fork && fork->isVisible() && fork->text().contains("Seth A. Robinson") &&
              fork->text().contains("Patchy Station"), "both credits below tagline");
      auto* artwork = window.findChild<QWidget*>("startPanelArtwork");
      auto* title = window.findChild<QLabel*>("startPanelTitle");
      require(artwork && title && !window.findChild<QLabel*>("startPanelFeatureCounts") &&
              std::abs(artwork->geometry().center().y() - (title->y() + fork->geometry().bottom()) / 2) <= 2,
              "artwork centers on title through credits");
      require(fork->openExternalLinks() && fork->text().contains("https://github.com/cybershenyi/Patchy-Station"),
              "project link stays in the credit line");
      if (!capture.isEmpty()) {
        const auto suffix = theme == ColorSchemePreference::Light ? "/welcome-profiles-light.png" : "/welcome-profiles-dark.png";
        require(window.grab().save(capture + suffix), "save profile control preview");
      }
    }
    if (header_only) return;
    require(font_app_search_families(QStringLiteral("uBeR")).contains(QStringLiteral("Uber Move")),
            "app font aliases ignore case");
    std::unique_ptr<QComboBox> family(make_character_font_combo(&window));
    const auto query = QStringLiteral("拼多多");
    family->lineEdit()->setText(query);
    emit family->lineEdit()->textEdited(query);
    auto* fonts = family->completer()->model();
    require(fonts->rowCount() >= 1, "the Character field offers the audited Pinduoduo family");
    const auto entry = fonts->index(0, 0);
    const bool installed = QFontDatabase::hasFamily(QStringLiteral("PDD Sans Std06"));
    require(entry.data().toString().startsWith(QStringLiteral("PDD Sans Std06")), "the suggested family is named");
    if (!installed)
      require(!(entry.flags() & Qt::ItemIsEnabled) && entry.data(Qt::ForegroundRole).isValid(),
              "a missing app font is visibly disabled");
    auto* gallery = window.findChild<QAbstractButton*>("releaseFigureImage");
    require(gallery && gallery->isVisible(), "current release has an interactive preview");
    bool escaped = false, zoomed = false;
    QTimer::singleShot(0, &window, [&] {
      if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        if (auto* view = dialog->findChild<QGraphicsView*>("releaseZoomView")) {
          const auto initial = view->transform().m11();
          const QPointF center = view->viewport()->rect().center();
          QWheelEvent wheel(center,view->mapToGlobal(center.toPoint()),{},QPoint(0,480),
                            Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
          QApplication::sendEvent(view->viewport(), &wheel);
          zoomed = view->transform().m11()>initial*1.5 && view->dragMode()==QGraphicsView::ScrollHandDrag &&
                   (view->horizontalScrollBar()->maximum()>0 || view->verticalScrollBar()->maximum()>0);
          for (auto* button : dialog->findChildren<QPushButton*>()) {
            if (button->text()=="Fit to window" || button->text()==QStringLiteral("适应窗口")) {
              button->click();
              zoomed &= view->transform().m11() < initial*1.1;
            }
          }
        }
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(dialog, &escape);
        escaped = !dialog->isVisible();
        if (!escaped) dialog->reject();
      }
    });
    gallery->click();
    QApplication::processEvents();
    require(zoomed, "wheel zoom, pan range and fit reset in the release viewer");
    require(escaped, "Escape closes the preview");
    require(window.focusWidget() == gallery, "closing preview restores the gallery as focus target");
    std::cout << "PASS all welcome profile buttons dispatch their configured URLs in both themes" << std::endl;
  }

  static void check_local_workspace(const QString& dir, bool pinAndCropOnly=false) {
    MainWindow w;
    w.resize(1250,800);
    w.show();
    QApplication::processEvents();
    auto* title = w.findChild<QLabel*>("welcomeReleaseTitle");
    auto* history = w.findChild<QToolButton*>("welcomeReleaseHistory");
    auto* previous = w.findChild<QWidget*>("welcomeReleaseHistoryList");
    auto* disk = w.findChild<QAbstractButton*>("welcomeScratchSettings");
    auto* capacity = disk->findChild<QLabel*>("welcomeScratchCapacity");
    auto* usage = disk->findChild<QProgressBar*>("welcomeScratchUsage");
    auto* reveal = w.findChild<QToolButton*>("welcomeToggleNotes");
    require(reveal && title && !title->isVisible(), "release folded at startup");
    reveal->click();
    QApplication::processEvents();
    require(title->isVisible(), "current release on request");
    const auto current=QVersionNumber::fromString(title->text().section(u' ', -1));
    require(!current.isNull(), "welcome panel shows a release version");
    require(title->mapTo(&w, QPoint(0,0)).x()<w.width()/3, "release at top left");
    require(history && previous && previous->isHidden(), "history initially folded");
    require(!capacity->text().contains('\n') && capacity->height() >= capacity->sizeHint().height()
            && disk->rect().contains(usage->geometry()) && capacity->geometry().bottom()<usage->y(),
            "capacity and usage bar fit inside scratch card");
    auto* github = w.findChild<QLabel*>("welcomeReleaseGitHub");
    require(github && github->openExternalLinks() && github->text().contains("github.com/cybershenyi/Patchy-Station/releases"),
            "more releases links to fork");
    const auto capture = qEnvironmentVariable("PATCHY_HOME_CAPTURE");
    const auto thumbs = w.findChildren<QPushButton*>("releaseFigureTab");
    auto* figure = w.findChild<QWidget*>("releaseFigureImage");
    auto* figureCaption = w.findChild<QLabel*>("releaseFigureCaption");
    if (thumbs.size() >= 2) {
      require(thumbs.size()>=2 && figure && figure->isVisible(),"multiple current release illustrations");
      require(!thumbs.front()->text().contains(QStringLiteral("浅色")),"the release gallery opens on a feature, not a theme sample");
      const auto firstCaption = figureCaption->text();
      thumbs.back()->click();
      require(figureCaption->text()!=firstCaption && !figureCaption->text().isEmpty(),"illustration selector updates caption");
      thumbs.front()->click();
    }
    if (!capture.isEmpty()) w.grab().save(capture+"/welcome.png");
    auto* notes=w.findChild<QWidget*>("welcomeReleaseNotes");
    if (figure && figure->isVisible()) for (int width : {780,340}) {
      notes->setFixedWidth(width);
      QApplication::processEvents();
      const auto imagePos=figure->mapTo(notes,QPoint());
      const auto titlePos=title->mapTo(notes,QPoint());
      require(width==780 ? imagePos.x()>titlePos.x()+title->width() : imagePos.y()>titlePos.y()+title->height(),
              "gallery beside summary at wide width and below it when narrow");
      if (!capture.isEmpty()) notes->grab().save(capture+QString("/notes-%1.png").arg(width));
    }
    notes->setMinimumWidth(0);
    notes->setMaximumWidth(QWIDGETSIZE_MAX);
    history->click();
    const auto past = previous->findChildren<QToolButton*>("welcomePastRelease");
    require(previous->isVisible() && past.size()==5,"five prior releases are available");
    auto prior=current;
    for (auto* release : past) {
      const auto version=QVersionNumber::fromString(release->text());
      require(!version.isNull() && version<prior,"prior releases are in descending version order");
      prior=version;
    }
    past.front()->click();
    require(previous->findChild<QTextBrowser*>()->toPlainText().contains(past.front()->text()),"offline history text");
    history->click();
    auto* welcome=w.findChild<QPushButton*>("welcomeHotkeys");
    auto* menu=welcome->menu();
    require(menu,"welcome uses a compact menu");
    menu->popup(welcome->mapToGlobal(QPoint(0,welcome->height())));
    QApplication::processEvents();
    auto select_profile = [&](const QString& id) {
      for(auto* action:menu->actions()) if(action->data()==id) { action->trigger(); menu->hide(); return; }
      throw std::runtime_error("profile missing");
    };
    select_profile("figma");
    require(load_active_hotkey_set_id()=="figma" && welcome->toolTip().contains("Figma"),"one-click profile applies and persists");
    Document destination(140,100,PixelFormat::rgba8());
    destination.add_pixel_layer("Base",PixelBuffer(140,100,PixelFormat::rgba8()));
    w.add_document_session(std::move(destination),"Destination");
    auto* dst=w.active_session();
    Document source(240,200,PixelFormat::rgba8());
    source.add_pixel_layer("Base",PixelBuffer(240,200,PixelFormat::rgba8()));
    QImage patch(45,31,QImage::Format_RGBA8888);
    patch.fill(QColor(32,145,230));
    Layer group(source.allocate_layer_id(),"Folder",LayerKind::Group);
    const auto group_id=group.id();
    Layer child(source.allocate_layer_id(),"Tile",LayerKind::Pixel);
    child.set_pixels(pixels_from_image_native(patch));
    const Rect original{37,52,patch.width(),patch.height()};
    const auto child_id=child.id();
    child.set_bounds(original);
    group.add_child(std::move(child));
    source.add_layer(std::move(group));
    w.add_document_session(std::move(source),"Source");
    auto* src=w.active_session();
    auto drop=[](QWidget* target,QPoint pos,QMimeData& mime) {
      QDragEnterEvent enter(pos,Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
      QApplication::sendEvent(target,&enter);
      QDropEvent end(pos,Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
      QApplication::sendEvent(target,&end);
      if (!enter.isAccepted() || !end.isAccepted())
        throw std::runtime_error((QString("drop failed on %1 / %2 (enter %3, drop %4)").arg(target->objectName(),target->parent()->objectName()).arg(enter.isAccepted()).arg(end.isAccepted())).toStdString());
    };
    auto click_at=[](QWidget* target,QEvent::Type type,QPoint global) {
      QMouseEvent e(type,target->mapFromGlobal(global),global,type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                    type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
      QApplication::sendEvent(target,&e);
    };
    auto* pin=w.findChild<QToolButton*>("studioPinReference");
    QMimeData image;
    image.setImageData(patch);
    drop(pin,{5,5},image);
    auto* ref=w.findChild<QWidget*>("studioPinnedReference");
    require(ref && ref->isWindow() && ref->windowFlags().testFlag(Qt::WindowStaysOnTopHint),"independent topmost reference");
    w.activate_tool(CanvasTool::Brush);
    const auto historyBeforeCrop=w.session().history.current_state_id();
    w.activate_tool(CanvasTool::Crop);
    QKeyEvent cancelCrop(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
    QApplication::sendEvent(w.canvas_,&cancelCrop);
    require(w.canvas_->tool()==CanvasTool::Brush && w.session().history.current_state_id()==historyBeforeCrop &&
            w.document().width()==240 && w.document().height()==200, "idle crop restores brush without edits");
    w.activate_tool(CanvasTool::Eyedropper);
    const auto mid=ref->rect().center();
    QEnterEvent entered(mid, mid, ref->mapToGlobal(mid));
    QApplication::sendEvent(ref,&entered);
    require(ref->cursor().pixmap().cacheKey()==eyedropper_cursor().pixmap().cacheKey(),
            "eyedropper cursor on entry before click");
    for (int step : {120,-120,-120}) {
      QWheelEvent wheel(mid,ref->mapToGlobal(mid),{},QPoint(0,step),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
      QApplication::sendEvent(ref,&wheel);
      const auto frame = ref->grab().toImage();
      const auto ratio = frame.devicePixelRatio();
      const auto at = [&](int x,int y) { return frame.pixelColor(int(x*ratio),int(y*ratio)); };
      require(at(3,2).alpha()==0 && at(2,20).rgb()==patch.pixelColor(0,0).rgb() &&
              at(2,ref->height()-3).rgb()==patch.pixelColor(0,0).rgb(), "transparent margin and image edges at each zoom");
      bool red_top=false;
      for(int y=1;y<17;++y) {
        const auto c=at(ref->width()/2,y);
        if(c.alpha()>120 && c.red()>150 && c.red()>c.green()*1.5) red_top=true;
      }
      require(red_top && std::abs(ref->width()*31.0/45.0 - (ref->height()-17)) <= 1.1,
              "red pin extends above image at center and window tracks aspect ratio");
    }
    auto* step_button=w.findChild<QToolButton*>("studioOneStep");
    const auto icon=step_button->icon().pixmap({144,144});
    require(!icon.isNull() && step_button->toolButtonStyle() == Qt::ToolButtonIconOnly &&
            step_button->text() == "OneStep", "OneStep has an icon and name in compact mode");
    if (!capture.isEmpty()) icon.save(capture+"/OneStep.png");
    click_at(ref,QEvent::MouseButtonPress,ref->mapToGlobal(ref->rect().center()));
    click_at(ref,QEvent::MouseButtonRelease,ref->mapToGlobal(ref->rect().center()));
    require(w.canvas_->primary_color().rgb()==patch.pixelColor(0,0).rgb(),"reference eyedropper reads original pixels");
    ref->findChild<QToolButton*>("pinOpenDocument")->click();
    require(w.document().width()==45 && w.document().height()==31,"open original reference at native resolution");
    ref->findChild<QToolButton*>("pinClose")->click();
    require(w.findChild<QWidget*>("pinDismissAnimation") && !ref->isVisible(),"pin closes with shared dust effect");
    for (auto scheme : {ColorSchemePreference::Dark, ColorSchemePreference::Light}) {
      ThemeManager::instance().set_preference(scheme,false);
      drop(pin,{5,5},image);
      QWidget* fresh=nullptr;
      for (auto* child:w.findChildren<QWidget*>("studioPinnedReference"))
        if (child->isVisible()) fresh=child;
      require(fresh,"pin creation");
      const auto needle=fresh->mapToGlobal(QPoint(fresh->width()/2,8));
      click_at(fresh,QEvent::MouseButtonPress,needle);
      click_at(fresh,QEvent::MouseMove,needle+QPoint(32,10));
      click_at(fresh,QEvent::MouseButtonRelease,needle+QPoint(32,10));
      require(fresh->isVisible(),"dragging the pin keeps the reference");
      const auto point=fresh->mapToGlobal(QPoint(fresh->width()/2,8));
      if (scheme==ColorSchemePreference::Dark) {
        click_at(fresh,QEvent::MouseButtonPress,point);
        click_at(fresh,QEvent::MouseButtonRelease,point);
      } else {
        const auto center=fresh->rect().center();
        QMouseEvent right(QEvent::MouseButtonPress,center,fresh->mapToGlobal(center),Qt::RightButton,Qt::RightButton,Qt::NoModifier);
        QApplication::sendEvent(fresh,&right);
      }
      require(!fresh->isVisible(),"clicking the pin or right clicking dismisses reference");
      auto hosts=w.findChildren<QWidget*>("pinDismissAnimation");
      require(!hosts.isEmpty() && !hosts.last()->grab().isNull(),"departure animation renders");
    }
    if (pinAndCropOnly) { std::cout << "PASS pin drag, click, right-click, light/dark rendering and idle crop Escape" << std::endl; return; }
    w.activate_document_session(*src);
    show_ocr_clipboard(&w,{},src->title,src->canvas);
    auto* dock=w.findChild<QDockWidget*>("studio.bigBangDock");
    require(dock && dock->isVisible(),"floating Big Bang opened");
    auto* bb=w.findChild<QToolButton*>("studioOcrClipboard");
    require(bb->isChecked(),"toolbar reflects open Big Bang");
    auto* dismiss=dock->findChild<QToolButton*>("bigBangClose");
    require(dismiss && dismiss->isVisible(),"permanent close in title");
    const auto* menu_button=dock->findChild<QToolButton*>("studioColumnFold");
    require(menu_button && menu_button->width()>=24 && menu_button->height()>=24,"larger centered panel controls");
    QStringList many;
    for(int i=0;i<18;++i) many.append(QStringLiteral("One two three four five"));
    src->canvas->setProperty("bigBangLines",many);
    dock->hide();
    show_ocr_clipboard(&w,{},src->title,src->canvas);
    for(int pass=0;pass<6;++pass) QApplication::processEvents();
    auto* flow_scroll=dock->findChild<QScrollArea*>("bigBangContentScroll");
    require(flow_scroll && !flow_scroll->verticalScrollBar()->isVisible() &&
            flow_scroll->verticalScrollBar()->maximum()==0,"90 words and both shelves fit without scrolling");
    require(dock->findChild<QLabel*>("bigBangStatus")->text().contains("90"),"live status counts words");
    if (!capture.isEmpty()) dock->grab().save(capture+"/bigbang-panel.png");
    dismiss->click();
    require(dock->isHidden() && !bb->isChecked(),"close resets toolbar");
    show_ocr_clipboard(&w,{},src->title,src->canvas);
    bb->click();
    require(dock->isHidden() && !bb->isChecked(),"toolbar toggles closed");
    show_ocr_clipboard(&w,{},src->title,src->canvas);
    QApplication::processEvents();
    QKeyEvent escape_key(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
    QApplication::sendEvent(dock,&escape_key);
    require(dock->isHidden() && !bb->isChecked(),"Escape closes floating Big Bang");
    show_ocr_clipboard(&w,{},src->title,src->canvas);
    dock->setFloating(false);
    w.tabifyDockWidget(w.findChild<QDockWidget*>("studio.propertiesDock"),dock);
    require(!w.tabifiedDockWidgets(dock).isEmpty(),"Big Bang tabs with Properties");
    auto* local=dock->findChild<QWidget*>("documentPhraseShelf");
    auto* global=dock->findChild<QWidget*>("globalPhraseShelf");
    auto* entry=global->findChild<QLineEdit*>();
    entry->setText("Public copy");
    QMetaObject::invokeMethod(entry,"returnPressed");
    QMimeData phrase;
    phrase.setText("One & two");
    drop(local,{4,4},phrase);
    drop(local,{4,4},phrase);
    require(src->canvas->property("bigBangPhrases").toStringList()==QStringList{"One & two"},"deduplicate local drops");
    auto chip=[](QWidget* host,QString tip)->QPushButton* {
      for(auto* b:host->findChildren<QPushButton*>()) if(!b->isHidden()&&b->toolTip()==tip)return b;
      return nullptr;
    };
    const QString longPhrase = QStringLiteral("测试常用语应完整换行，数字和标点也要保留。").repeated(6);
    entry->setText(longPhrase);
    QMetaObject::invokeMethod(entry,"returnPressed");
    QApplication::processEvents();
    auto* longChip = chip(global, longPhrase);
    require(longChip && longChip->height() >= longChip->heightForWidth(longChip->width()) &&
                longChip->height() > longChip->fontMetrics().height() * 2,
            "long phrase button uses its full wrapped height");
    require(std::ranges::none_of(dock->findChildren<QFrame*>(), [](auto* frame) {
      return frame->frameShape() == QFrame::HLine;
    }), "Big Bang phrase sections have no rule between them");
    require(chip(local,phrase.text()),"new chip is immediately available");
    auto* copyStatus=dock->findChild<QLabel*>("bigBangStatus");
    chip(global,"Public copy")->click();
    require(QApplication::clipboard()->text()=="Public copy" && copyStatus->text()==QObject::tr("Copied to clipboard"),"global phrase copy feedback");
    copyStatus->clear();
    chip(local,phrase.text())->click();
    require(copyStatus->text()==QObject::tr("Copied to clipboard"),"local phrase copy feedback");
    require(QApplication::clipboard()->text()==phrase.text(),"silent copy preserves ampersand");
    w.activate_document_session(*dst);
    require(!chip(local,phrase.text()) && chip(global,"Public copy"),"local phrases isolated across projects");
    w.activate_document_session(*src);
    require(chip(local,phrase.text()),"local phrases restored on tab switch");
    require(app_settings().value("studio/bigBangPhrases").toStringList()==QStringList{"Public copy", longPhrase},"global phrases persisted");
    dock->hide();
    w.select_layers_in_layer_list({group_id},group_id);
    w.clear_active_layer();
    require(!w.document().find_layer(group_id),"Delete removes folder");
    w.undo();
    require(w.document().find_layer(child_id),"Undo restores folder content");
    w.activate_tool(CanvasTool::Move);
    w.findChild<QToolButton*>("studioOneStep")->setChecked(true);
    QEventLoop settle;
    QTimer::singleShot(300,&settle,&QEventLoop::quit);settle.exec();
    auto* strip=w.findChild<QListWidget*>("studioOneStepProjects");
    require(strip && strip->count()==3 && !strip->item(0)->icon().isNull(),"OneStep displays open projects");
    const auto ruler_clear = [&] {
      return w.canvas_->mapToGlobal(QPoint(0,0)).x() >= strip->mapToGlobal(QPoint(strip->width(),0)).x();
    };
    require(ruler_clear(),"OneStep reserves the canvas and ruler space");
    const QPoint target=strip->visualItemRect(strip->item(0)).center();
    QMimeData layers;
    layers.setData(kLayerDragMimeType,layer_ids_to_mime_data({group_id}));
    layers.setData(kLayerDragSourceSessionMimeType,layer_drag_source_session_to_mime_data(src->session_id));
    drop(strip->viewport(),target,layers);
    QApplication::processEvents();
    require(w.active_session()==dst && dst->document.layers().back().children().front().bounds()==original,
            "layer panel copies group at exact coordinates across different canvas sizes");
    w.activate_document_session(*src);
    require(ruler_clear(),"OneStep keeps ruler clear across tab changes");
    w.select_layers_in_layer_list({child_id},child_id);
    const auto press=src->canvas->mapToGlobal(src->canvas->view_transform().map_to_widget({56,65}).toPoint());
    const auto end=strip->viewport()->mapToGlobal(target);
    click_at(src->canvas,QEvent::MouseButtonPress,press);
    click_at(src->canvas,QEvent::MouseMove,press+QPoint(21,7));
    click_at(src->canvas,QEvent::MouseMove,end);
    click_at(src->canvas,QEvent::MouseButtonRelease,end);
    require(w.active_session()==dst && src->document.find_layer(child_id)->bounds()==original,"canvas drop keeps source");
    const auto flat=*dst->document.active_layer_id();
    require(dst->document.find_layer(flat)->bounds()==original,"canvas drop keeps coordinates");
    const auto psd=dir+"/one-step.psd";
    require(w.save_document_to_path(psd),"save transferred layers");
    auto reopened=psd::DocumentIo::read_file(psd.toStdString());
    require(reopened.layers().size()==dst->document.layers().size(),"transfers survive PSD reopen");
    auto* viewport=strip->viewport();
    const auto first_id=strip->item(0)->data(Qt::UserRole);
    const auto first_pos=viewport->mapToGlobal(strip->visualItemRect(strip->item(0)).center());
    const auto second_pos=viewport->mapToGlobal(strip->visualItemRect(strip->item(1)).center());
    click_at(viewport,QEvent::MouseButtonPress,first_pos);
    click_at(viewport,QEvent::MouseMove,second_pos);
    click_at(viewport,QEvent::MouseButtonRelease,second_pos);
    require(strip->item(1)->data(Qt::UserRole)==first_id && w.active_session()==dst,"drag reorders cards only");
    auto use_menu=[&](int action) {
      QTimer::singleShot(25,strip,[strip,action] {
        auto* popup=strip->findChild<QMenu*>();
        if (popup && action<popup->actions().size()) { popup->actions()[action]->trigger(); popup->close(); }
      });
      strip->customContextMenuRequested(strip->visualItemRect(strip->item(1)).center());
    };
    use_menu(1);
    require(strip->count()==2 && w.sessions_.size()==3 && w.active_session()==dst,"remove only from OneStep");
    use_menu(2);
    require(strip->count()==3 && strip->item(1)->data(Qt::UserRole)==first_id,"restore hidden cards in order");
    app_settings().setValue("studio/archiveRoot", dir + "/archive");
    const QDir daily(studio_today_psd_directory());
    require(QDir().mkpath(daily.path()), "create test archive");
    QFile existing(daily.filePath("Daily.psd"));
    require(existing.open(QIODevice::WriteOnly) && existing.write("old")==3, "existing archive");
    existing.close();
    Document daily_doc(35,26,PixelFormat::rgba8());
    daily_doc.add_pixel_layer("Editable",PixelBuffer(35,26,PixelFormat::rgba8()));
    w.add_document_session(std::move(daily_doc),"Daily");
    w.add_text_at({5,5});
    auto* inline_text = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    inline_text->insertPlainText("Type");
    w.commit_active_text_editor();
    auto verify_glyph=[&] {
      for(auto* label : w.findChildren<QLabel*>("layerContentThumbnail")) {
        if (!label->property("textGlyph").toBool()) continue;
        const auto pixels=label->pixmap().toImage();
        require(!pixels.isNull() && pixels.pixelColor(1,1).alpha()==0 &&
                pixels.pixelColor(pixels.width()-1,pixels.height()-1).alpha()==0 &&
                !label->property("layerThumbnailSlot").toBool(),"text T has transparent corners and no slot");
        return true;
      }
      return false;
    };
    require(verify_glyph(),"selected text layer has glyph");
    const auto original_layer=w.document().layers().front().id();
    w.select_layers_in_layer_list({original_layer},original_layer);
    require(verify_glyph(),"unselected text layer has glyph");
    w.session().advance_revision();
    QTimer::singleShot(25, &w, [&w] {
      auto* box = w.findChild<QMessageBox*>("saveChangesMessageBox");
      require(box && box->button(QMessageBox::Save)->text().contains("(Y)") &&
              box->button(QMessageBox::Discard)->text().contains("(N)"), "close dialog advertises letter keys");
      auto* rename = box->findChild<QPushButton*>("renameFromImage");
      require(rename, "close dialog offers image rename");
      QTimer::singleShot(50, &w, [&w] {
        auto* dialog = w.findChild<QDialog*>("patchyRenameFileDialog");
        require(dialog, "rename opens the existing document naming dialog");
        dialog->reject();
        QTimer::singleShot(50, &w, [&w] {
          auto* confirmation = w.findChild<QMessageBox*>("saveChangesMessageBox");
          require(confirmation, "canceling rename returns to save confirmation");
          QKeyEvent cancel(QEvent::KeyPress, Qt::Key_C, Qt::NoModifier);
          QApplication::sendEvent(confirmation, &cancel);
        });
      });
      rename->click();
    });
    require(!w.close_active_document() && w.session().title == "Daily", "rename alone never closes the document");
    auto choose_daily = [&] {
      QTimer::singleShot(25, &w, [&w,capture] {
        auto* prompt = w.findChild<QMessageBox*>("saveChangesMessageBox");
        require(prompt, "close confirmation");
        auto* button = prompt->findChild<QPushButton*>("saveToDailyPsd");
        require(button && button->isVisible() && button->width() >= button->fontMetrics().horizontalAdvance(button->text())+16 &&
                prompt->rect().contains(QRect(button->mapTo(prompt,QPoint()), button->size())),"daily save caption fits on screen");
        if (!capture.isEmpty()) prompt->grab().save(capture+(w.session().title.endsWith(".jpg") ? "/close-long-name.png" : "/close-document.png"));
        button->click();
      });
    };
    w.session().title=QStringLiteral("aff52cdc75459b6f61ed359928840aa7.jpg");
    app_settings().setValue("studio/archiveRoot", existing.fileName());
    choose_daily();
    require(!w.close_active_document() && w.session().title.endsWith(".jpg"), "failed archive keeps unsaved tab");
    w.session().title=QStringLiteral("Daily");
    app_settings().setValue("studio/archiveRoot", dir + "/archive");
    choose_daily();
    require(w.close_active_document(),"successful daily save closes tab");
    require(existing.open(QIODevice::ReadOnly) && existing.readAll()=="old","existing PSD preserved");
    const auto archived = psd::DocumentIo::read_file(daily.filePath("Daily (2).psd").toStdString());
    require(archived.width()==35 && archived.layers().front().name()=="Editable","daily PSD reopens with editable layers");
#ifdef Q_OS_MACOS
    auto wait_for=[&](auto condition,int limit) {
      QElapsedTimer elapsed;
      elapsed.start();
      while (!condition() && elapsed.elapsed()<limit) {
        QApplication::processEvents(QEventLoop::AllEvents,30);
        QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        QThread::msleep(10);
      }
      return condition();
    };
    auto drop_picture=[&](const QString& name) {
      const QString path=dir+"/"+name;
      QImage picture(850,170,QImage::Format_RGB32);
      picture.fill(Qt::white);
      QPainter painter(&picture);
      painter.setFont(QFont("Helvetica",44));
      painter.drawText(picture.rect(),Qt::AlignCenter,QStringLiteral("Summer Studio"));
      painter.end();
      require(picture.save(path),"write temporary image");
      QMimeData mime;
      mime.setUrls({QUrl::fromLocalFile(path)});
      QDropEvent dropped(QPointF(0,0),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
      require(w.open_dropped_files(&dropped),"drop image as a project");
      require(wait_for([&] { return w.active_session() && w.active_session()->path == path; }, 5000),
              "dropped image opens unchanged");
      require(!w.canvas_->property("imageNamingSource").isValid() &&
              !w.findChild<QFrame*>("droppedImageNameSuggestion"), "drop does not schedule OCR");
    };
    drop_picture("50c417f04e1a8c62a42389df1fcf047b.jpg");
    drop_picture("mmexport1700000000000.png");
    if (!capture.isEmpty()) strip->grab().save(capture+"/one-step-projects.png");
    bb->click();
    require(wait_for([&] {return dock->isVisible() && w.canvas_->property("bigBangLines").toStringList().join(" ").contains("Summer",Qt::CaseInsensitive);},12000),
            "toolbar recognizes the real active image");
    for (const QString& family : QFontDatabase::families()) {
      if (family!="AlipayNumber" && family!="WeChat Sans Std Medium" &&
          family.simplified()!="WeChat Medium" && !family.contains("Num_Alipay",Qt::CaseInsensitive)) continue;
      const QString amount=QStringLiteral("-14.00");
      const auto styleName=QFontDatabase::styles(family).value(0);
      auto font=QFontDatabase::font(family,styleName,36);
      font.setPixelSize(60);
      const auto sample=[&](const QFont& face) {
        QImage image(330,85,QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter p(&image);p.setFont(face);p.setPen(Qt::black);
        p.drawText(QPoint(10,67),amount);
        return image;
      };
      const auto original=sample(font);
      ocr::Line amountLine;
      amountLine.text=amount.toStdString();
      amountLine.box={0,0,330,85};
      const auto face=match_bigbang_face(OcrLayerStyle{},amountLine,original,{{"defaultAlign","center"}});
      auto selected=QFontDatabase::font(face.family,face.face,36);selected.setPixelSize(60);
      require(sample(selected)==original,"amount font reproduces the original digit outlines");
      auto runs=bigbang_text_runs(amountLine,face,original);
      require(runs.lines.size()==1 && runs.lines.front().text==amountLine.text,"preserve signed amount as one run");
      std::cout<<"Matched amount "<<family.toStdString()<<" -> "<<face.family.toStdString()<<" / "<<face.face.toStdString()<<"\n";
    }
    auto* resultHeader=dock->findChild<QToolButton*>("bigBangResultHeader");
    require(resultHeader && resultHeader->isChecked(),"results expanded on open");
    resultHeader->click();
    bb->click();
    bb->click();
    require(resultHeader->isChecked(),"reopen overrides manually collapsed result");
    bb->click();
    auto* ultimate=w.findChild<QAction*>("studioUltimateBigBang");
    require(ultimate && ultimate->isEnabled(),"real ultimate toolbar action");
    ultimate->trigger();
    auto* view=w.canvas_;
    require(wait_for([&] {
      auto* guides=view->findChild<QWidget*>("ultimateBigBangGuides");
      return guides && (w.statusBar()->currentMessage().contains("下划线") || w.statusBar()->currentMessage().contains("underlined"));
    },12000),"Vision identifies canvas fields");
    const auto hit=view->widget_position_f(QPointF(425,85)).toPoint();
    if (!capture.isEmpty()) {
      const QRect sample(view->widget_position_f(QPointF(175,24)).toPoint(),
                         view->widget_position_f(QPointF(675,146)).toPoint());
      view->grab(sample.intersected(view->rect())).save(capture+"/editable-example.png");
    }
    const auto before=w.document().layers().size();
    click_at(view,QEvent::MouseButtonPress,view->mapToGlobal(hit));
    click_at(view,QEvent::MouseButtonRelease,view->mapToGlobal(hit));
    require(w.document().layers().size()==before, "single click does not edit recognized text");
    click_at(view,QEvent::MouseButtonDblClick,view->mapToGlobal(hit));
    click_at(view,QEvent::MouseButtonRelease,view->mapToGlobal(hit));
    require(w.document().layers().size()==before+2 && view->findChild<QTextEdit*>("inlineTextEditor"),
            "double-clicking a recognized field opens native inline text on a new layer");
    w.finish_active_text_editor();
    const auto& summer=w.document().layers().back();
    require(summer.children().size()==1 && summer.layer_style().color_overlays.front().enabled,
            "English words become separate editable layers with red comparison");
    require(!w.findChild<QToolButton*>("selectionCompare") && !w.findChild<QMenu*>("ultimateFloatingCommands"),
            "Ultimate mode has no comparison dropdown");
    QImage sample(780,700,QImage::Format_RGB32);sample.fill(Qt::white);
    {
      QPainter painter(&sample);painter.setRenderHint(QPainter::Antialiasing);
      painter.setBrush(QColor(27,136,165));painter.setPen(Qt::NoPen);painter.drawEllipse(QRect(351,145,78,78));
      painter.setPen(Qt::black);
      QFont testFont("PingFang SC");testFont.setPixelSize(34);painter.setFont(testFont);
      painter.drawText(60,350,QStringLiteral("2026年12月3日"));
      painter.drawText(60,445,QStringLiteral("9820261203751048"));
    }
    require(bigbang_avatar(sample).contains(QPoint(390,184)),"round avatar detected at source coordinates");
    Document example(sample.width(),sample.height(),PixelFormat::rgba8());
    example.add_pixel_layer("Original",pixels_from_image_native(sample));w.add_document_session(std::move(example),"Layout QA");
    auto* dateCanvas=w.canvas_;
    QString visionError;auto found=mac_ocr_fields(sample,&visionError);
    auto date=std::ranges::find_if(found.lines,[](const auto& l){return bigbang_date(QString::fromStdString(l.text))=="20261203";});
    require(date!=found.lines.end(),"Vision recognizes bilingual date");
    const auto regularFile = QCoreApplication::applicationDirPath() + "/fonts/patchy-pro/MODPingFangText-Regular-V3.otf";
    const int regularId = QFontDatabase::addApplicationFont(regularFile);
    require(regularId >= 0 && QFontDatabase::applicationFontFamilies(regularId).contains(QStringLiteral("mod的苹方+text")),
            "bundled iOS Regular is registered from the staged OTF");
    const auto displayFile = QCoreApplication::applicationDirPath() + "/fonts/patchy-pro/MODPingFangDisplay-Regular-V3.otf";
    const int displayId = QFontDatabase::addApplicationFont(displayFile);
    require(displayId >= 0 && QFontDatabase::applicationFontFamilies(displayId).contains(QStringLiteral("mod的苹方+display")),
            "bundled Display Regular registers from the build");
    auto alipayDate = match_bigbang_face({}, *date, sample, {{"system","iOS"},{"app",QStringLiteral("支付宝")},{"creationTime",true}});
    require(alipayDate.family == QStringLiteral("mod的苹方+display") && alipayDate.face == "Regular",
            "Alipay creation time selects Display Regular");
    const auto iosDate = match_bigbang_face(OcrLayerStyle{}, *date, sample, {{"system","iOS"},{"font","sfText"}});
    require(iosDate.family == QStringLiteral("mod的苹方+text") && iosDate.face == "Regular",
            "mixed iOS date uses the supplied Regular");

    for (const auto& body : {"2026年12月2日 13:58:38", "12345678902026120201234567890123"}) {
      auto line = *date;
      line.text = body;
      const auto face = match_bigbang_face({}, line, sample, {{"app","微信"},{"system","iOS"}});
      require(face.family == QStringLiteral("mod的苹方+text") && face.face == "Regular",
              "WeChat detail timestamp and long ID share Text Regular");
    }
    ultimate->trigger();
    require(wait_for([&] {return w.statusBar()->currentMessage().contains("下划线") || w.statusBar()->currentMessage().contains("underlined");},12000),"date guides ready");
    auto* fieldGuides=dateCanvas->findChild<QWidget*>("ultimateBigBangGuides");
    auto* floatingBar=dateCanvas->findChild<QWidget*>("openAiSelectionBar");
    require(fieldGuides && floatingBar && dateCanvas->children().indexOf(fieldGuides) < dateCanvas->children().indexOf(floatingBar),
            "field guides stay behind the existing floating toolbar");
    auto pick=dateCanvas->widget_position_f(QPointF(date->box.x+4,date->box.y+date->box.height*.5)).toPoint();
    click_at(dateCanvas,QEvent::MouseButtonDblClick,dateCanvas->mapToGlobal(pick));
    click_at(dateCanvas,QEvent::MouseButtonRelease,dateCanvas->mapToGlobal(pick));
    auto* editing=dateCanvas->findChild<QTextEdit*>("inlineTextEditor");
    require(editing && editing->toPlainText()==QStringLiteral("2026年12月3日"),"mixed date is one editable text layer");
    auto selected = editing->textCursor();
    selected.setPosition(0);
    selected.setPosition(4,QTextCursor::KeepAnchor);
    editing->setTextCursor(selected);
    w.open_text_character_dialog();
    auto* shift = w.findChild<QDoubleSpinBox*>("textCharacterBaselineShift");
    require(shift && shift->isEnabled(), "baseline shift is editable for the selection");
    shift->setValue(2.0);
    w.finish_active_text_editor();
    auto& dd=w.document();
    require(dd.layers().size()==3 && studio_layer_settings(dd.layers()[1],"paut")["asset"]=="paper","one shared paper above background");
    require(dd.layers()[2].children().size()==1,"only clicked text added");
    const auto dateStyles = psd::text_style_runs_from_layer(dd.layers()[2].children().front());
    require(dateStyles.size()>=2 && dateStyles.front().baseline_shift>0 &&
            dateStyles.back().baseline_shift==0, "baseline shift only changes selected characters");
    require(!dateStyles.empty() && std::ranges::all_of(dateStyles, [](const auto& run) {
      return run.horizontal_scale == 1.0 && run.vertical_scale == 1.0;
    }), "fitted date has native glyph proportions");

    w.activate_tool(CanvasTool::Move);
    require(dateCanvas->begin_free_transform(), "start transform while recognition guides are on");
    dateCanvas->set_transform_reference_point(CanvasAnchor::TopLeft);
    const auto controls = dateCanvas->transform_controls_state();
    require(controls.has_value(), "recognized text has transform controls");
    const QPoint corner = dateCanvas->mapToGlobal(dateCanvas->widget_position_f(controls->reference_position).toPoint());
    click_at(dateCanvas,QEvent::MouseButtonPress,corner);
    click_at(dateCanvas,QEvent::MouseMove,corner-QPoint(22,13));
    click_at(dateCanvas,QEvent::MouseButtonRelease,corner-QPoint(22,13));
    require(dateCanvas->transform_session_has_changes(), "drag transforms recognized text with guides on");
    dateCanvas->cancel_free_transform();
    dateCanvas->set_show_transform_controls(true);
    dateCanvas->set_extras_visible(true);
    dateCanvas->set_transform_reference_point(CanvasAnchor::TopLeft);
    const auto passive = dateCanvas->transform_controls_state();
    require(passive.has_value(), "Move tool has a passive transform box");
    const QPoint visibleCorner = dateCanvas->mapToGlobal(dateCanvas->widget_position_f(passive->reference_position).toPoint());
    click_at(dateCanvas,QEvent::MouseButtonPress,visibleCorner);
    click_at(dateCanvas,QEvent::MouseMove,visibleCorner+QPoint(18,12));
    click_at(dateCanvas,QEvent::MouseButtonRelease,visibleCorner+QPoint(18,12));
    require(dateCanvas->free_transform_active() && dateCanvas->transform_session_has_changes(),
            "move-tool corner starts and drags a transform over recognized text");
    dateCanvas->cancel_free_transform();
    require(!w.findChild<QAction*>("ultimateRedrawAll"),"no bulk redraw action");
    require(ultimate->isChecked(),"mode stays active");
    ultimate->trigger();
    require(!dateCanvas->findChild<QWidget*>("ultimateBigBangGuides"),"turning off hides guides");
    set_bigbang_view(dd,BigBangView::Original);
    auto sourcePreview=ocr_source_image(dd,{}, {},nullptr);
    require(sourcePreview && sourcePreview->image.convertToFormat(QImage::Format_RGB32)==sample,"original view exactly reproduces source pixels");
    set_bigbang_view(dd,BigBangView::Edit);
    require(dd.layers()[1].visible() && !dd.layers()[2].layer_style().color_overlays.front().enabled,"edited view shows paper and native text colors");
    const auto saved=psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(dd));
    require(saved.layers().size()==3 && studio_layer_settings(saved.layers()[2].children().front(),"paut").contains("linkDay"),"PSD preserves text layout and date metadata");
#endif
    const int documents = int(w.sessions_.size());
    w.tile_float_windows();
    QApplication::processEvents();
    auto* tilePage = w.findChild<QWidget*>("documentTilePage");
    require(tilePage && tilePage->isVisible(), "tile page visible inside document workspace");
    const auto tiles = tilePage->findChildren<QWidget*>("documentFloatWindow", Qt::FindDirectChildrenOnly);
    require(tiles.size()==documents && std::ranges::all_of(tiles, [](auto* tile) {return !tile->isWindow();}),
            "all tiled documents use embedded children");
    w.consolidate_all_to_tabs();
    require(w.document_tabs_->count()==documents, "consolidate restores each document tab");
    std::cout<<"PASS welcome profiles, pinned image sampling and document, phrase shelves and dock, folder delete/undo, two OneStep routes and PSD reread"<<std::endl;
  }
  static void check_workbuddy_renamed_tools(const QString& dir) {
    app_settings().setValue("studio/featureIconsOnly", false);
    app_settings().setValue("studio/oneStepOpen", true);
    MainWindow w;
    w.resize(1480, 920);
    w.show();
    Document dest(640, 440, PixelFormat::rgba8());
    dest.add_pixel_layer("Destination", PixelBuffer(640, 440, PixelFormat::rgba8()));
    w.add_document_session(std::move(dest), QStringLiteral("Destination.psd"));
    const auto dest_id = w.session().session_id;
    QImage fixture(700, 440, QImage::Format_RGBA8888);
    fixture.fill(Qt::white);
    {
      QPainter painter(&fixture);
      painter.setPen(Qt::black);
      painter.setFont(QFont(QStringLiteral("Arial"), 38));
      painter.drawText(QPoint(60, 114), QStringLiteral("Garden Lantern"));
      painter.drawText(QPoint(60, 324), QStringLiteral("Mountain Cabin"));
    }
    Document source(700, 440, PixelFormat::rgba8());
    const auto layer = source.add_pixel_layer("Sample", pixels_from_image_native(fixture)).id();
    w.add_document_session(std::move(source), QStringLiteral("Source.psd"));
    const auto source_id = w.session().session_id;
    w.activate_tool(CanvasTool::Move);
    const auto wait = [](const auto& ready) {
      QElapsedTimer timer;
      timer.start();
      while (!ready() && timer.elapsed() < 12000) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
      }
      return ready();
    };
    auto* step = w.findChild<QToolButton*>("studioOneStep");
    auto* small = w.findChild<QToolButton*>("studioOcrClipboard");
    auto* mid = w.findChild<QAction*>("studioUltimateBigBang");
    require(step && small && mid, "renamed commands exist");
    QApplication::processEvents();
    if (!step->isChecked()) step->click();
    QListWidget* strip = nullptr;
    require(wait([&] {
      strip = w.findChild<QListWidget*>("studioOneStepProjects");
      return strip && strip->count() == 2 && strip->isVisible() && strip->x() == 0;
    }), "OneStep shows two PSD test documents");
    const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
    if (LocalizationManager::instance().current_language() == "zh_CN") {
      for (auto key : {Qt::Key_F10, Qt::Key_F12}) {
        const auto caption = key == Qt::Key_F10 ? QStringLiteral("保存导出关闭") : QStringLiteral("快速导出");
        bool found = false;
        for (auto* button : w.findChildren<QToolButton*>()) {
          if (!button->defaultAction() || button->defaultAction()->shortcut() != QKeySequence(key)) continue;
          for (auto* label : button->findChildren<QLabel*>()) found |= label->text() == caption;
        }
        require(found, "compact Chinese export button caption");
      }
    }
    require(step->text() == "OneStep", "OneStep visible label");
    require(small->text() == (zh ? QStringLiteral("大爆炸") : QStringLiteral("Big Bang")), "small OCR visible label");
    require(mid->text() == (zh ? QStringLiteral("究极大爆炸") : QStringLiteral("Ultimate Big Bang")), "whole-image OCR visible label");
    if (zh) {
      require(step->toolTip().contains(QStringLiteral("跨 PSD 拖图层")) &&
              small->toolTip().contains(QStringLiteral("识别选区文字")) &&
              mid->toolTip().contains(QStringLiteral("扫描整图，点选文字生成可编辑图层")), "Chinese tooltips match the requested descriptions");
    }
    const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    if (!capture.isEmpty()) require(w.grab().save(capture + "/renamed-toolbar.png"), "capture renamed toolbar and OneStep");
    auto* target_item = strip->item(0);
    if (target_item->data(Qt::UserRole).toLongLong() != dest_id) target_item = strip->item(1);
    require(target_item->data(Qt::UserRole).toLongLong() == dest_id, "distinguish destination PSD by session");
    const auto target = strip->visualItemRect(target_item).center();
    QMimeData mime;
    mime.setData(kLayerDragMimeType, layer_ids_to_mime_data({layer}));
    mime.setData(kLayerDragSourceSessionMimeType, layer_drag_source_session_to_mime_data(source_id));
    QDragEnterEvent enter(target, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(strip->viewport(), &enter);
    QDropEvent drop(QPointF(target), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(strip->viewport(), &drop);
    require(wait([&] { return w.session().session_id == dest_id && w.document().layers().size() == 2; }), "OneStep copies a layer into another PSD");
    const auto saved = dir + "/onedrag-destination.psd";
    require(w.save_document_to_path(saved) && psd::DocumentIo::read_file(saved.toStdString()).layers().size() == 2,
            "OneStep copied layer survives PSD reopen");
    if (!capture.isEmpty()) {
      QTimer::singleShot(60, strip, [capture] {
        if (auto* popup = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
          popup->grab().save(capture + "/onedrag-menu.png");
          popup->close();
        }
      });
      strip->customContextMenuRequested(strip->visualItemRect(strip->item(0)).center());
    }
    std::cout << "PASS OneStep cross-PSD layer drop and PSD reopen" << std::endl;
    auto* active_source = w.session_with_id(source_id);
    require(active_source != nullptr, "source PSD remains open");
    w.activate_document_session(*active_source);
    auto* canvas = w.canvas_;
    w.activate_tool(CanvasTool::Marquee);
    PixelBuffer selection(610, 140, PixelFormat::gray8());
    std::fill(selection.data().begin(), selection.data().end(), 255);
    canvas->set_selection_from_coverage(QRect(20, 30, 610, 140), selection);
    small->click();
    auto* dock = w.findChild<QDockWidget*>("studio.bigBangDock");
    require(dock && wait([&] {
      return !canvas->property("bigBangLines").toStringList().isEmpty() &&
             !canvas->property("bigBangRecognizing").toBool();
    }), "small OCR recognizes the test image");
    const auto text = canvas->property("bigBangLines").toStringList().join(u' ');
    require(text.contains("Garden Lantern", Qt::CaseInsensitive), "small OCR recognizes words inside the selection");
    if (!capture.isEmpty()) require(dock->grab().save(capture + "/small-bang.png"), "capture small OCR title");
    std::cout << (text.contains("Mountain Cabin", Qt::CaseInsensitive)
        ? "FINDING Big Bang also reads words outside the selection"
        : "PASS Big Bang excludes the words outside the selection") << std::endl;
    dock->hide();
    canvas->clear_selection();
    w.activate_tool(CanvasTool::Move);
    require(mid->isEnabled(), "whole-image OCR action is available");
    mid->trigger();
    require(wait([&] { return !assistant_recognized_fields(canvas).isEmpty(); }), "whole-image OCR flags text");
    const auto local = canvas->widget_position_f(QPointF(140, 101));
    const auto global = canvas->mapToGlobal(local.toPoint());
    const auto before = w.document().layers().size();
    QMouseEvent click(QEvent::MouseButtonDblClick, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(canvas, &click);
    QMouseEvent release(QEvent::MouseButtonRelease, local, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(canvas, &release);
    require(wait([&] { return w.document().layers().size() > before && canvas->findChild<QTextEdit*>("inlineTextEditor"); }),
            "double-click selects OCR text and creates an editable text layer");
    if (!capture.isEmpty()) require(w.grab().save(capture + "/medium-bang-edit.png"), "capture whole-image OCR editing");
    std::cout << "PASS Ultimate Big Bang whole-image OCR and editable text layer" << std::endl;
  }

  static void check_ocr_bursts() {
    QApplication::setStyle(new AppStyle);
    MainWindow window;
    window.resize(1240,760);
    window.show();
    QImage fixture(680,440,QImage::Format_RGBA8888);
    fixture.fill(QColor(252,251,245));
    {
      QPainter p(&fixture);
      p.setPen(QColor(27,26,23));
      p.setFont(QFont(QStringLiteral("Arial"),39));
      p.drawText(QPoint(50,100),QStringLiteral("The picture has a title"));
      p.drawText(QPoint(105,215),QStringLiteral("Preview the golden light"));
      p.drawText(QPoint(87,340),QStringLiteral("Three lines of sample text"));
    }
    Document doc(fixture.width(),fixture.height(),PixelFormat::rgba8());
    doc.add_pixel_layer("Fixture",pixels_from_image_native(fixture));
    window.add_document_session(std::move(doc),"Burst test");
    auto* canvas=window.canvas_;
    auto* dock=window.findChild<QDockWidget*>("studio.bigBangDock");
    require(canvas && dock,"OCR tools installed in the document");
    const auto wait = [](int ms) { QEventLoop loop; QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec(); };
    const auto until = [&](const std::function<bool()>& ready) {
      QElapsedTimer timer;timer.start();
      while (!ready() && timer.elapsed()<10000) wait(12);
      require(ready(),"local OCR completed within the test timeout");
    };
    const auto cyan = [](QImage frame) {
      int count=0;
      for (int y=0; y<frame.height(); ++y) for (int x=0; x<frame.width(); ++x) {
        const auto c=frame.pixelColor(x,y);
        if (c.alpha()>100 && c.green()>c.red()+35 && c.blue()>c.red()+50) ++count;
      }
      return count;
    };
    const auto dir=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    auto* launch = window.findChild<QToolButton*>("studioOcrClipboard");
    auto* shelf = dock->findChild<QWidget*>("globalPhraseShelf");
    require(shelf != nullptr, "global phrase shelf is available");
    const QString phrase = QStringLiteral("标注样本放在右下角，保留这些句子完整显示。保留这些句子完整显示。保留这些句子完整显示。");
    auto* entry = shelf->findChild<QLineEdit*>();
    entry->setText(phrase);
    QMetaObject::invokeMethod(entry, "returnPressed");
    auto* retry = dock->findChild<QPushButton*>("bigBangRetry");
    require(launch && retry, "Big Bang controls installed");
    until([&]{return !canvas->property("bigBangLines").toStringList().isEmpty();});
    require(!dock->isVisible(), "opening a document prepares OCR without showing the panel");
    for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      const auto suffix=scheme==ColorSchemePreference::Light?"light":"dark";
      ThemeManager::instance().set_preference(scheme,false);
      const auto warm_request = canvas->property("bigBangRequest").toULongLong();
      launch->click();
      const auto opening_geometry = dock->geometry();
      require(canvas->property("bigBangRequest").toULongLong() == warm_request,
              "opening the panel plays the cached recognition without rescanning");

      QWidget* tiles=nullptr;
      until([&] {
        for (auto* button : dock->findChildren<QPushButton*>()) {
          if (!button->property("ocrIndex").isValid()) continue;
          tiles=button->parentWidget();
          return tiles->graphicsEffect()!=nullptr;
        }
        return false;
      });
      wait(350);
      QPushButton* chip = nullptr;
      for (auto* button : shelf->findChildren<QPushButton*>()) {
        if (button->text() == phrase) chip = button;
      }
      auto* scroll = dock->findChild<QScrollArea*>("bigBangContentScroll");
      require(chip && chip->isVisible() && chip->height() >= 2 * chip->fontMetrics().height() &&
                  chip->parentWidget()->rect().contains(chip->geometry()) &&
                  scroll && scroll->viewport()->rect().right() >=
                      chip->mapTo(scroll->viewport(), chip->rect().topRight()).x(),
              "long phrases wrap without clipping at the dock width");
      auto* overflow = tiles->findChild<QWidget*>("bigBangBurstOverflow");
      require(overflow && overflow->isVisible() &&
                  overflow->windowFlags().testFlag(Qt::WindowTransparentForInput),
              "Big Bang trails use a transparent window without capturing clicks");
      QImage outside = overflow->grab().toImage();
      {
        QPainter p(&outside);
        p.scale(outside.devicePixelRatio(), outside.devicePixelRatio());
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        p.fillRect(dock->frameGeometry().translated(-overflow->geometry().topLeft()), Qt::transparent);
      }
      require(cyan(outside)>12,"Big Bang trails extend past the floating window frame");
      auto* first = tiles->findChild<QPushButton*>();
      require(first != nullptr, "cached word tiles are present");
      first->click();
      auto* copied = dock->findChild<QPlainTextEdit*>("bigBangCopiedText");
      require(copied && copied->isVisible() && copied->toPlainText()==QApplication::clipboard()->text(),
              "copy displays the actual text beside the status");
      QPushButton* copy_all = nullptr;
      for (auto* button : dock->findChildren<QPushButton*>()) {
        if (button->text() != QObject::tr("Copy all")) continue;
        copy_all = button;
        break;
      }
      require(copy_all != nullptr, "Copy all is available");
      copy_all->click();
      require(copied->toPlainText() == canvas->property("bigBangLines").toStringList().join(u'\n'),
              "Copy all preserves and displays the recognized line breaks");
      require(dock->titleBarWidget()->property("bigBangTitle").toBool(),"standalone Big Bang uses its own title style");
      if (!dir.isEmpty()) dock->grab().save(dir+QString("/word-burst-%1.png").arg(suffix));
      wait(600);
      require(tiles->graphicsEffect()==nullptr && dock->geometry()==opening_geometry,
              "burst clears and copying leaves window geometry steady");
      retry->click();
      require(dock->geometry()==opening_geometry && tiles->findChild<QPushButton*>(),
              "retry preserves the previous buttons while scanning");
      until([&]{return !canvas->property("bigBangRecognizing").toBool();});
      require(canvas->property("bigBangRequest").toULongLong()==warm_request+1 &&
              dock->geometry()==opening_geometry, "retry runs OCR and never resizes its visible window");
      until([&] {
        auto* retry_burst = dock->findChild<QWidget*>("bigBangBurstOverflow");
        return retry_burst && retry_burst->isVisible();
      });
      const auto origin = dock->pos();
      for (int move = 1; move <= 24; ++move) {
        dock->move(origin + QPoint(move * 2, move));
        QApplication::processEvents();
      }
      require(dock->pos() == origin + QPoint(48, 24) &&
                  dock->size() == opening_geometry.size() &&
                  !dock->findChild<QWidget*>("bigBangBurstOverflow"),
              "moving Big Bang ends its render effect without changing the window size");
      dock->hide();

      scan_editable_fields(canvas,fixture,{},[](const auto&,const auto&,const auto&){return false;},
                           [](const QString&){},[](QRect){});
      until([&]{return !assistant_recognized_fields(canvas).isEmpty();});
      wait(350);
      const auto burst=canvas->grab().toImage();
      if (!dir.isEmpty()) canvas->grab().save(dir+QString("/canvas-burst-%1.png").arg(suffix));
      wait(600);
      require(cyan(burst)>cyan(canvas->grab().toImage())+30,"Ultimate Big Bang shows and clears its canvas burst");
      require(!assistant_recognized_fields(canvas).isEmpty(),"recognition marks remain available after the burst");
    }
    std::cout<<"PASS Big Bang moves in both themes, plus both live OCR completion effects"<<std::endl;
  }

  static void check_redact_icon() {
    MainWindow window;
    window.resize(2050, 900);
    window.show();
    Document doc(20, 20, PixelFormat::rgba8());
    QImage pixels(20, 20, QImage::Format_RGBA8888);
    pixels.fill(Qt::green);
    doc.add_pixel_layer("Image", pixels_from_image_native(pixels));
    window.add_document_session(doc, "Redact button");
    const auto dir = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (const auto mode : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(mode, false);
      for (const bool compact : {true, false}) {
        app_settings().setValue("studio/featureIconsOnly", compact);
        window.resize(compact ? 1400 : 2050, 900);
        QApplication::processEvents();
        auto* button = window.findChild<QToolButton*>("studioRedactSelection");
        require(button && button->toolButtonStyle() == Qt::ToolButtonIconOnly &&
                !button->icon().pixmap(20, 20).isNull() && !button->accessibleName().isEmpty() &&
                !button->toolTip().isEmpty() && button->contextMenuPolicy() == Qt::CustomContextMenu,
                "redact stays icon-only with tooltip and settings");
        if (!dir.isEmpty() && !compact) {
          const auto name = mode == ColorSchemePreference::Light ? "light" : "dark";
          button->grab().save(dir + "/ghost-button-" + name + ".png");
        }
      }
    }
  }

  static void check_release_panels(){
    app_settings().setValue("customActions/groups", QVariantMap{{"Editing",QStringList{"新建白图层"}}});
    MainWindow window;
    window.resize(1250,800);
    window.show();
    auto* actions = window.findChild<QTreeWidget*>("studioActionList");
    require(actions && actions->header()->visualIndex(2)==0 && actions->treePosition()==0,
            "color column precedes tree disclosure");
    require(!actions->findItems("Editing",Qt::MatchExactly).isEmpty(),"persisted action group");
    HotkeyEditorPanel editor(window.hotkey_registry_, window.menuBar());
    editor.resize(650,450);editor.show();
    auto* categories=editor.findChild<QListWidget*>("hotkeyCategories");
    require(categories && categories->count()>4,"shortcut categories");
    categories->setCurrentRow(1);
    Document doc(20,20,PixelFormat::rgba8());
    QImage pixels(20,20,QImage::Format_RGBA8888);pixels.fill(Qt::green);
    doc.add_pixel_layer("Image",pixels_from_image_native(pixels));
    window.add_document_session(doc,"Timing");
    auto* clock=EditSessionClock::forCanvas(window.canvas_);
    require(clock && !clock->opened,"new document has a creation clock");
    clock->setActive(true);
    QThread::msleep(35);
    clock->setActive(false);
    auto elapsed=clock->elapsed();
    QThread::msleep(15);
    require(elapsed>=30 && elapsed==clock->elapsed(),"clock pauses and resumes");
    auto* lap=window.findChild<QWidget*>("documentSessionTiming");
    auto* lapButton=lap->findChild<QToolButton*>("recordSessionLap");
    lapButton->click();lapButton->click();
    require(clock->laps.size()==2,"lap marks belong to document");
    auto* undoLap=lap->findChild<QToolButton*>("undoSessionLap");
    undoLap->click();require(clock->laps.size()==1 && clock->elapsed()==elapsed,"undo last lap preserves total");
    undoLap->click();require(clock->laps.isEmpty() && !undoLap->isEnabled(),"undo disabled with no laps");
    QApplication::processEvents();
    auto* hotkeys=window.findChild<QToolButton*>("statusHotkeys");
    require(lap->mapTo(&window,QPoint(lap->width(),0)).x()<=hotkeys->mapTo(&window,QPoint()).x(),"time precedes keyboard shortcuts");
    const auto dir=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    auto* stamp=window.findChild<QToolButton*>("proofWatermarkSettings");
    auto* toggle=window.findChild<QToolButton*>("proofWatermarkToggle");
    require(stamp->toolButtonStyle()==Qt::ToolButtonIconOnly && !stamp->toolTip().isEmpty(),"icon-only watermark settings");
    auto* dealer=window.findChild<QToolButton*>("studioPokerDealer");
    auto* one=window.findChild<QToolButton*>("studioOneStep");
    require(dealer && one && !dealer->icon().pixmap(20,20).isNull() && one->x()<dealer->x(),"OneStep precedes the dealer icon");
    auto* jpegCopy=window.findChild<QToolButton*>("studioAreaCompression");
    auto* jpegCopyC=window.findChild<QToolButton*>("studioAreaCompressionC");
    auto* jpegAction=window.findChild<QAction*>("filterQualityCopyAction");
    const auto expectedJpeg=QIcon(QStringLiteral(":/patchy/studio/jpeg-region-compress.png")).pixmap(20,20).toImage();
    require(jpegCopy && !jpegCopyC && jpegAction && !expectedJpeg.isNull(),
            "one JPEG compression button uses the approved green bitmap");

    for(auto mode:{ColorSchemePreference::Light,ColorSchemePreference::Dark}){
      ThemeManager::instance().set_preference(mode,false);QApplication::processEvents();
      auto setting=stamp->icon().pixmap(36,36).toImage();
      require(!setting.isNull() && setting!=toggle->icon().pixmap(36,36).toImage(),"watermark settings is distinct");
      require(jpegCopy->icon().pixmap(20,20).toImage()==expectedJpeg &&
              jpegCopy->defaultAction()==jpegAction &&
              jpegCopy->isEnabled()==jpegAction->isEnabled(),
              "the JPEG button retains its bitmap and action in both themes");
      if(!dir.isEmpty()){
        auto suffix=mode==ColorSchemePreference::Light?"light":"dark";
        editor.grab().save(dir+"/hotkeys-"+suffix+".png");
        stamp->grab().save(dir+"/watermark-"+suffix+".png");
        jpegCopy->grab().save(dir+"/jpeg-compression-"+suffix+".png");
      }
    }
    QTimer::singleShot(0,[dir] {
      auto* panel=qobject_cast<QDialog*>(QApplication::activeModalWidget());
      auto* preset=panel->findChild<QToolButton*>("exportCameraPreset");
      require(preset && preset->menu(), "camera presets retain the model menu");
      if (!dir.isEmpty()) preset->grab().save(dir+"/metadata-preset-dark.png");
      auto fields=panel->findChildren<QLineEdit*>(QString(),Qt::FindDirectChildrenOnly);
      require(fields.size()>=7,"editable EXIF controls");
      for(auto [i,value] : std::array<std::pair<int,const char*>,3>{{{1,"Test camera"},{5,"-31.25"},{6,"121.5"}}}){
        fields[i]->setText(value); fields[i]->setModified(true);
      }
      panel->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    require(edit_export_metadata(&window,doc,{20,20},"1 KB"),"accept export metadata");
    WebExportSettings cfg;
    cfg.metadata=metadata::MetadataPolicy::All;
    cfg.metadata_edit=std::make_shared<WebExportMetadata>(WebExportMetadata{doc.file_info(),doc.print_settings(),false,1});
    for(auto format:{WebExportFormat::Jpeg,WebExportFormat::Png}){
      auto job=web_export_job(cfg,format,{20,20});
      auto result=WebExportPreviewEngine::encode(doc,job,WebExportPreviewEngine::prepare(doc,job.geometry,true,nullptr));
      require(result.bytes!=nullptr,"metadata output encoded");
      auto camera=metadata::summarize_camera(metadata::extract_file_info(*result.bytes));
      require(camera.model=="Test camera" && camera.latitude && camera.longitude &&
              std::abs(*camera.latitude+31.25)<0.00001 && std::abs(*camera.longitude-121.5)<0.00001,
              "EXIF camera and GPS survive output");
    }
    std::cout<<"PASS document timing, action color column, action groups, shortcut categories, watermark themes, JPEG/PNG metadata"<<std::endl;
  }
  static void check_calibrated_amount(const QString& file) {
#ifdef Q_OS_MACOS
    MainWindow window;
    window.show();
    window.open_document_path(file);
    require(window.has_active_document(),"open the local calibration fixture");
    auto* canvas=window.canvas_;
    auto* bang=window.findChild<QAction*>("studioUltimateBigBang");
    bang->trigger();
    QString fieldKey;
    for(int attempt=0;attempt<60 && fieldKey.isEmpty();++attempt) {
      QEventLoop loop;
      QTimer::singleShot(50,&loop,&QEventLoop::quit);
      loop.exec();
      for(const auto& entry : assistant_recognized_fields(canvas)) {
        const auto field=entry.toObject();
        if (field["y"].toDouble()>670 && field["y"].toDouble()<820 &&
            field["value"].toString().contains(QRegularExpression(QStringLiteral("[0-9]"))))
          fieldKey=field["key"].toString();
      }
    }
    require(!fieldKey.isEmpty() && pick_assistant_field(canvas,fieldKey),"OCR selects the calibrated amount");
    bool found=false;
    for(const auto& layer : std::as_const(window.document()).layers())
      for(const auto& child : layer.children())
        if(const auto box=studio_layer_settings(child,"paut")["originalBox"].toArray();box.size()==4)
          found|=box[0].toInt()==388 && box[1].toInt()==707 && box[2].toInt()==427 && box[3].toInt()==89;
    require(found,"overlay uses exact ink bounds plus the removal margin");
    std::cout<<"PASS calibration fixture uses the measured rectangle"<<std::endl;
#else
    (void)file;
#endif
  }
  static void check_recorded_smart_object_child_sessions() {
    MainWindow w;
    w.show();
    const auto make_parent = [&](const QString& title, int depth) {
      Document parent(64, 48, PixelFormat::rgba8());
      PixelBuffer pixels(64, 48, parent.format());
      pixels.clear(255);
      const auto id = parent.add_pixel_layer(title.toStdString(), std::move(pixels)).id();
      w.add_document_session(std::move(parent), title);
      w.select_layers_in_layer_list({id}, id);
      for (int level = 0; level < depth; ++level) {
        require(w.convert_to_smart_object(), "make embedded PSB level");
      }
      return w.session().session_id;
    };
    const auto open_child = [&](std::int64_t parent_id) {
      w.open_smart_object_contents();
      require(w.session().session_id != parent_id && w.session().smart_object_link &&
                  w.session().smart_object_link->parent_session_id == parent_id,
              "Edit Contents activates a real child of the current session");
      return w.session().session_id;
    };
    const auto close_child = [&](std::int64_t parent_id, QMessageBox::StandardButton answer) {
      bool answered = false;
      QTimer confirm;
      QObject::connect(&confirm, &QTimer::timeout, &w, [&] {
        if (auto* prompt = w.findChild<QMessageBox*>("saveChangesMessageBox"); prompt && prompt->isVisible()) {
          if (auto* button = prompt->button(answered ? QMessageBox::Cancel : answer)) {
            answered = true;
            button->click();
          }
        }
      });
      confirm.start(5);
      require(w.close_active_document() && answered && w.session().session_id == parent_id,
              "confirmed close returns to the immediate live parent");
    };
    const auto original_id = make_parent("Record nested child action", 2);
    auto* tree = w.findChild<QTreeWidget*>("studioActionList");
    auto* record = w.findChild<QPushButton*>("actionRecordButton");
    auto* stop = w.findChild<QPushButton*>("actionStopButton");
    auto* play = w.findChild<QPushButton*>("actionPlayButton");
    require(tree && record && stop && play, "Actions dock controls");
    const QString name = QStringLiteral("Nested embedded contents QA");
    tree->setCurrentItem(nullptr);
    QTimer::singleShot(0, &w, [name] {
      if (auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
        dialog->setTextValue(name);
        dialog->accept();
      }
    });
    record->click();
    require(w.recording_name_ == name, "start nested recording");
    const auto outer_id = open_child(original_id);
    (void)open_child(outer_id);
    w.commit_crop_rect(QRect(2, 3, 40, 30), 0.0);
    require(w.apply_canvas_size(Rect{-1, -2, 44, 34}, QColor(Qt::white), false, false,
                                MainWindow::tr("Canvas size")), "expand the cropped child");
    close_child(outer_id, QMessageBox::Save);
    (void)open_child(outer_id);
    require(w.document().width() == 44 && w.document().height() == 34, "save committed crop and expansion");
    w.commit_crop_rect(QRect(0, 0, 15, 12), 0.0);
    close_child(outer_id, QMessageBox::Discard);
    require(w.save_document() && !w.session_is_modified(w.session()), "explicit Save commits the outer contents");
    require(w.close_active_document() && w.session().session_id == original_id, "clean close goes back to root");
    stop->click();

    auto* action_item = tree->currentItem();
    const auto steps = w.recorded_actions_.value(name).toList();
    require(action_item && action_item->childCount() == 10 && steps.size() == 10, "ten scoped steps recorded");
    require(steps[0].toMap() == QVariantMap{{"kind", "smartObjectOpen"}} &&
                steps[1].toMap() == steps[0].toMap() &&
                steps[4].toMap() == QVariantMap{{"kind", "smartObjectClose"}, {"save", true}} &&
                steps[7].toMap() == QVariantMap{{"kind", "smartObjectClose"}, {"save", false}} &&
                steps[8].toMap() == QVariantMap{{"kind", "smartObjectSave"}} &&
                steps[9].toMap() == steps[7].toMap(),
            "session transitions contain no persisted IDs, paths or source UUIDs");
    const auto playback_id = make_parent("Play on independent nested objects", 2);
    const auto undo_count = w.session().history.undo_stack().size();
    tree->setCurrentItem(action_item);
    play->click();
    require(w.session().session_id == playback_id && w.document().width() == 64 && w.document().height() == 48 &&
                w.session().history.undo_stack().size() == undo_count + 1 &&
                w.open_smart_object_child_sessions(playback_id).empty(),
            "playback commits to the correct parent and leaves the parent canvas unchanged");
    const auto replay_outer_id = open_child(playback_id);
    const auto replay_inner_id = open_child(replay_outer_id);
    require(w.document().width() == 44 && w.document().height() == 34,
            "the re-encoded nested PSB has the saved size, not the discarded size");
    w.commit_crop_rect(QRect(0, 0, 10, 8), 0.0);
    auto* playback_parent = w.session_with_id(playback_id);
    require(playback_parent, "playback parent stays open");
    w.activate_document_session(*playback_parent);
    play->click();
    const auto* dirty_open_child = w.session_with_id(replay_inner_id);
    require(w.session().session_id == replay_outer_id && dirty_open_child &&
                w.session_is_modified(*dirty_open_child) && dirty_open_child->document.width() == 10,
            "playback never takes over and discards a preexisting dirty child");

    const auto shallow_id = make_parent("Nested target is missing", 1);
    tree->setCurrentItem(action_item);
    play->click();
    require(w.session().smart_object_link && w.session().smart_object_link->parent_session_id == shallow_id &&
                !w.session_is_modified(w.session()) && w.document().width() == 64 && w.document().height() == 48,
            "missing nested Smart Object stops before crop, resize or close touches the wrong tab");
    const auto raster_id = make_parent("No Smart Object selection", 0);
    tree->setCurrentItem(action_item);
    play->click();
    require(w.session().session_id == raster_id && w.open_smart_object_child_sessions(raster_id).empty() &&
                !w.replay_step(steps[2].toMap()) && !w.replay_step(steps[4].toMap()),
            "missing entry and orphaned child steps leave the current raster document alone");
    std::cout << "PASS recorded nested Smart Object contents, crop, canvas expansion, save and discard\n";
  }

  static void check_smart_edges(const QString& dir) {
    QImage input(40,36,QImage::Format_RGBA8888);
    input.fill(QColor(255,255,255,0));
    const QColor ink(85,141,172);
    for(int y=3;y<32;++y) for(int x=2;x<37;++x) input.setPixelColor(x,y,ink);
    auto checkInk=[&](const QImage& image) {
      int visible=0;
      for(int y=0;y<image.height();++y) for(int x=0;x<image.width();++x) {
        const auto color=image.pixelColor(x,y);
        if (!color.alpha()) continue;
        ++visible;
        require(std::abs(color.red()-ink.red())<=2 && std::abs(color.green()-ink.green())<=2 &&
                std::abs(color.blue()-ink.blue())<=2,"transform preserves straight color at translucent borders");
      }
      require(visible>10,"image retains artwork");
    };
    for(auto transform : {QTransform().translate(1.25,-0.7),QTransform().scale(1.7,0.8),
                           QTransform().rotate(27),QTransform().scale(-1,1),QTransform().shear(.35,.1)})
      checkInk(resample_transformed_rgba8(input,transform,CanvasWidget::TransformInterpolation::Bicubic).image);
    const auto path=dir+"/edge.png";
    require(input.save(path),"write reference");
    MainWindow w; w.show();
    w.open_document_path(path);
    const auto parentId=w.session().session_id;
    w.convert_to_smart_object();
    const auto object=*w.document().active_layer_id();
    Document other(64,64,PixelFormat::rgba8()); other.add_pixel_layer("Other",PixelBuffer(64,64,PixelFormat::rgba8()));
    w.add_document_session(std::move(other),"Other.psd");
    w.activate_document_session(*w.session_with_id(parentId));
    w.open_smart_object_contents();
    require(w.session().session_id!=parentId,"opened child");
    w.commit_crop_rect(QRect(1,1,30,27),0);
    require(w.save_document(),"save cropped child");
    require(w.close_document_session(w.session(),MainWindow::CloseConfirmation::AlreadyConfirmed),"close child");
    require(w.session().session_id==parentId,"return to actual parent across an unrelated tab");
    checkInk(qimage_from_document(w.document(),true));
    set_studio_layer_settings(*w.document().find_layer(object),"pcmp",{{"family","test-family"},{"master",true}});
    w.refresh_layer_list();
    w.open_smart_object_contents();
    w.commit_crop_rect(QRect(1,1,24,20),0);
    require(w.save_document(),"save cropped master");
    require(w.close_document_session(w.session(),MainWindow::CloseConfirmation::AlreadyConfirmed),"close component");
    require(w.session().session_id==parentId,"component returns to correct PSD");
    checkInk(qimage_from_document(w.document(),true));
    const auto capture=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (auto theme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(theme,false);
      QApplication::processEvents();
      if (!capture.isEmpty()) w.layer_list_->grab().save(capture + (theme==ColorSchemePreference::Dark ? "/master-dark.png" : "/master-light.png"));
    }
    w.activate_tool(CanvasTool::Brush);
    w.add_layer_mask();
    const auto otherLayer=w.document().add_pixel_layer("Blank",PixelBuffer(40,36,PixelFormat::rgba8())).id();
    w.refresh_layer_list();
    for(auto tool:{CanvasTool::Brush,CanvasTool::Fill}) {
      w.activate_tool(tool);
      auto pick=[&](LayerId id){
        for(int i=0;i<w.layer_list_->count();++i) {
          auto* item=w.layer_list_->item(i);
          if(item->data(Qt::UserRole).toULongLong()==id) {w.layer_list_->setCurrentItem(item); return;}
        }
        throw std::runtime_error("missing layer row");
      };
      pick(otherLayer); pick(object);
      require(w.canvas_->layer_edit_target()==CanvasWidget::LayerEditTarget::Mask,"paint tools target existing object mask");
    }
    auto* spin=w.findChild<QDoubleSpinBox*>("propertiesLayerWidthSpin");
    require(spin,"properties width control");
    QWidget wheelWindow;
    spin->setParent(&wheelWindow);
    spin->setEnabled(true);
    QSignalBlocker preventDocumentChanges(spin);
    spin->show(); wheelWindow.show(); wheelWindow.activateWindow(); QApplication::processEvents();
    spin->setRange(1,500); spin->setValue(50); spin->setFocus();
    auto wheel=[&] {
      QWheelEvent step(QPointF(4,4),spin->mapToGlobal(QPoint(4,4)),{},QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
      QApplication::sendEvent(spin,&step);
    };
    wheel(); require(spin->value()==50,"focus without a click cannot change width");
    auto* lineEdit=spin->findChild<QLineEdit*>();
    QMouseEvent click(QEvent::MouseButtonPress,QPointF(4,4),lineEdit->mapToGlobal(QPoint(4,4)),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(lineEdit,&click);
    wheel(); require(spin->value()>50,"click arms the wheel");
    const auto edited=spin->value();
    spin->clearFocus(); wheel(); require(spin->value()==edited,"blur disarms the wheel");
    std::cout<<"PASS guarded property wheel, crop/save, parent activation, mask selection and five transparent-edge transforms"<<std::endl;
  }

#ifdef Q_OS_MACOS
  static void check_manual_image_naming(const QString& dir) {
    MainWindow w;
    w.show();
    app_settings().setValue("studio/imageExportRoot", dir);
    const auto dropped_path = dir + "/mmexport1700000000000.png";
    QImage fixture(160, 96, QImage::Format_RGB32);
    fixture.fill(Qt::white);
    require(fixture.save(dropped_path), "create dropped image");
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(dropped_path)});
    QDropEvent drop(QPointF(0, 0), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    require(w.open_dropped_files(&drop), "accept dropped image");
    QApplication::processEvents();
    require(w.active_session() && w.session().path == dropped_path &&
            !w.canvas_->property("imageNamingSource").isValid() &&
            !w.findChild<QFrame*>("droppedImageNameSuggestion"), "drop preserves name without OCR");

    const auto path = dir + "/report.v2.pdf";
    QFile source(path);
    require(source.open(QIODevice::WriteOnly) && source.write("original") == 8, "create source sentinel");
    source.close();
    for (const auto mode : {ColorSchemePreference::Dark, ColorSchemePreference::Light}) {
      ThemeManager::instance().set_preference(mode, false);
      const bool first = mode == ColorSchemePreference::Dark;
      const QString stem = first ? "report.v2 - 第 52 页" : "report.v2 - 第 71 页";
      QImage image(128, 96, QImage::Format_RGBA8888);
      image.fill(Qt::white);
      w.add_document_session(document_from_qimage(image, "Page"), stem + ".pdf", first ? path : QString());
      w.session().import_requires_save_as = true;
      bool inspected = false;
      const auto id = w.session().session_id;
      QTimer::singleShot(100, &w, [&] {
        auto* dialog = w.findChild<QDialog*>("patchyRenameFileDialog");
        if (!dialog) return;
        auto* field = dialog->findChild<QLineEdit*>("renameFileNameEdit");
        auto* suffix = dialog->findChild<QLabel*>("renameFileExtensionLabel");
        auto* recognize = dialog->findChild<QPushButton*>("nameFromImage");
        inspected = field && suffix && recognize && recognize->isEnabled() &&
                    field->text() == stem && suffix->text() == ".pdf";
        if (!inspected) { dialog->reject(); return; }
        if (const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty())
          dialog->grab().save(out + (first ? "/pdf-rename-dark.png" : "/pdf-rename-light.png"));
        field->setText(stem + " edited");
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
      });
      if (first) {
        auto* tabs = w.findChild<QTabWidget*>("documentTabs");
        auto* pencil = qobject_cast<QToolButton*>(tabs->tabBar()->tabButton(tabs->currentIndex(), QTabBar::RightSide));
        require(pencil, "tab pencil opens rename");
        pencil->click();
      } else {
        QMenu menu;
        w.populate_document_context_menu(menu, id);
        auto* rename = menu.findChild<QAction*>("documentTabRenameFileAction");
        require(rename && rename->isEnabled(), "separate page can be renamed without a source path");
        rename->trigger();
      }
      require(inspected && w.session().title == stem + " edited.pdf", "page suffix belongs to editable name");
      require(w.session().path == (first ? path : QString()), "source association preserved");
      w.studio_quick_export(false);
      const auto outputs = QDir(dir).entryInfoList({stem + " edited.*"}, QDir::Files);
      require(outputs.size() == 1 && outputs.front().completeBaseName() == stem + " edited" &&
              outputs.front().size() > 0, "quick export uses edited page name");
    }
    require(source.open(QIODevice::ReadOnly) && source.readAll() == "original", "source PDF unchanged");
    int reads = 0;
    QTimer::singleShot(100, &w, [&] {
      auto* dialog = w.findChild<QDialog*>("patchyRenameFileDialog");
      auto* button = dialog->findChild<QPushButton*>("nameFromImage");
      require(reads == 0 && button->isEnabled(), "opening a rename dialog must not request pixels");
      button->click();
      dialog->reject();
    });
    request_file_rename(&w, path, [](const QString&) { return QString(); }, {}, [&] {
      ++reads;
      return QImage();
    });
    require(reads == 1, "manual OCR requests pixels exactly once");
    std::cout << "PASS editable PDF page numbers, unchanged source, manual image naming" << std::endl;
  }
#endif

  static void check_wechat_rename(const QString& dir) {
    const QString folder = dir + "/com.tencent.xinWeChat/cache";
    require(QDir().mkpath(folder), "create mock chat folder");
    QImage fixture(40,30,QImage::Format_ARGB32);
    fixture.fill(Qt::green);
    const QString path = folder + "/chat.png";
    require(fixture.save(path), "create chat image");
    QFile original(path);
    require(original.open(QIODevice::ReadOnly), "open original");
    const auto bytes = original.readAll();
    original.close();
    app_settings().setValue("studio/archiveRoot",dir + "/archive");
    MainWindow w;
    w.show();
    w.open_document_path(path);
    QTimer::singleShot(0,&w,[&w] {
      auto* dialog = w.findChild<QDialog*>("patchyRenameFileDialog");
      require(dialog && dialog->findChild<QLabel*>("renameFileExtensionLabel")->text() == ".psd", "show actual output extension");
      dialog->findChild<QLineEdit*>("renameFileNameEdit")->setText("renamed");
      dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    w.rename_document_file(w.session().session_id);
    require(w.session().path.startsWith(dir + "/archive/") && w.session().path.endsWith("/renamed.psd"), "active document follows archive PSD");
    auto reopened = psd::DocumentIo::read_file(w.session().path.toStdString());
    require(reopened.width() == 40 && reopened.height() == 30, "reopen actual PSD");
    require(original.open(QIODevice::ReadOnly) && original.readAll() == bytes, "preserve original PNG");
  }

  static void check_misans_transfer(const QString& dir) {
    MainWindow w;
    w.show();
    Document source(480, 200, PixelFormat::rgba8());
    source.add_pixel_layer("Base", PixelBuffer(480, 200, PixelFormat::rgba8()));
    w.add_document_session(std::move(source), "Source");
    w.add_text_at({20, 70});
    auto* edit = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    edit->insertPlainText("MiSans 画笔");
    edit->selectAll();
    w.apply_text_family_to_editor(*edit, "MiSans");
    w.apply_text_style_to_editor(*edit, "Semibold");
    w.commit_active_text_editor();
    const auto path = dir + "/font-transfer.psd";
    require(w.save_document_to_path(path), "write source PSD");
    auto reopened = psd::DocumentIo::read_file(path.toStdString());
    w.add_document_session(std::move(reopened), "Source PSD");
    const auto srcId = w.session().session_id;
    const auto textId = w.document().layers().back().id();
    Document destination(600, 400, PixelFormat::rgba8());
    destination.add_pixel_layer("Base", PixelBuffer(600, 400, PixelFormat::rgba8()));
    w.add_document_session(std::move(destination), "Destination");
    require(w.duplicate_layers_to_session(srcId, {textId}, w.session().session_id, {}), "OneStep layer transfer");
    const auto copied = *w.document().active_layer_id();
    for (const auto* face : {"Semibold", "Bold", "Medium", "Semibold"}) {
      w.edit_text_layer(copied);
      edit = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(edit, "transferred text remains editable");
      edit->selectAll();
      w.apply_text_style_to_editor(*edit, face);
      w.commit_active_text_editor();
      w.edit_text_layer(copied);
      edit = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      edit->selectAll();
      const auto raw = QRawFont::fromFont(edit->textCursor().charFormat().font());
      if (raw.styleName().compare(face, Qt::CaseInsensitive) != 0)
        throw std::runtime_error(QString("requested %1, reopened as %2").arg(face,raw.styleName()).toStdString());
      require(w.text_style_combo_->currentText().compare(face,Qt::CaseInsensitive)==0, "reopened weight in picker");
      w.commit_active_text_editor();
    }
    std::cout << "PASS OneStep MiSans Semibold/Bold/Medium/Semibold PSD transfer and re-edit" << std::endl;
  }
  static void check_character_font_weights() {
    QWidget parent;
    std::unique_ptr<QComboBox> picker(make_character_font_combo(&parent));
    QString family;
    for (const auto& name : QFontDatabase::families()) {
      if (available_text_family_styles(name).size() > 1 && picker->findData(name) >= 0) {
        family = name;
        break;
      }
    }
    require(!family.isEmpty(), "test needs an installed font with multiple styles");
    picker->lineEdit()->setText(family);
    emit picker->lineEdit()->textEdited(family);
    auto* matches = picker->completer()->model();
    QStringList styles;
    QModelIndex choice;
    bool seenParent = false;
    for (int row = 0; row < matches->rowCount(); ++row) {
      const auto index = matches->index(row, 0);
      if (index.data(Qt::UserRole).toString() != family) continue;
      const auto style = index.data(Qt::UserRole + 2).toString();
      if (style.isEmpty()) { seenParent = true; continue; }
      require(seenParent && index.data().toString().startsWith(QChar(0x3000)),
              "each font style is indented under its family");
      styles.append(style);
      choice = index;
    }
    require(styles == available_text_family_styles(family), "every installed face appears once");
    QString selectedFamily, selectedStyle;
    connect_character_font_choice(picker.get(), &parent, [&](const auto& f, const auto& s) {
      selectedFamily = f;
      selectedStyle = s;
    });
    emit picker->completer()->activated(choice);
    require(selectedFamily == family && selectedStyle == styles.back(), "selecting a child emits its family and style");
    require(picker->completer()->maxVisibleItems()==40 && picker->maxVisibleItems()==40,
            "the Character font picker caps its visible list at forty rows");
    const auto apple = font_app_search_families(QStringLiteral("Apple"));
    require(apple == QStringList({QStringLiteral("mod的苹方+text"),QStringLiteral("mod的苹方+display"),
            QStringLiteral("PingFang SC"),QStringLiteral("SF Pro Text"),QStringLiteral("SF Pro Display")}),
            "Apple candidates follow the requested family order");
    for (const auto* alias : {"果","果子","苹","平方","旧金山","库克","tim","iPhone","iOS","iPad",
                              "mac","苹方","sf","pf","苹果","苹方SC","pingfangsc"})
      require(font_app_search_families(QString::fromUtf8(alias))==apple,"Apple alias chooses the same candidate order");
    require(apple_font_search_families("macaroni").isEmpty() && apple_font_search_families("pf other").isEmpty(),
            "short aliases only match complete search terms");
    for (const auto* alias : {"狗东","刘强东","某东"})
      require(font_app_search_families(QString::fromUtf8(alias))==font_app_search_families(QStringLiteral("京东")),
              "JD aliases match the same candidates");
    require(font_app_search_families(QStringLiteral("某宝"))==font_app_search_families(QStringLiteral("淘宝")),
            "Taobao alias matches the same candidates");
    require(font_app_search_families(QStringLiteral("今日"))==font_app_search_families(QStringLiteral("今日水印相机")) &&
            font_app_search_families(QStringLiteral("美"))==font_app_search_families(QStringLiteral("美团")) &&
            font_app_search_families(QStringLiteral("水印")).contains(QStringLiteral("Alimama ShuHeiTi")) &&
            font_app_search_families("wechat").contains("WeChat Sans Std") &&
            font_app_search_families("wech")==font_app_search_families("wechat"),
            "app name prefixes offer the app's fonts in both scripts");
    picker->lineEdit()->setText("iOS");
    emit picker->lineEdit()->textEdited("iOS");
    auto* apple_rows = picker->completer()->model();
    auto first = apple_rows->index(0,0).data().toString();
    require(first.startsWith(QStringLiteral("mod的苹方+text")),"the first candidate row is the modified PingFang Text");
    std::cout << "PASS Character font weights, indentation and selection" << std::endl;
  }
  static void check_picker_and_pin() {
    MainWindow window;
    window.resize(1150,760);
    window.show();
    const QColor green(24,180,81), violet(67,44,172);
    QImage source(96,64,QImage::Format_RGBA8888);
    source.fill(green);
    for (int y=0; y<source.height(); ++y)
      for (int x=48; x<source.width(); ++x) source.setPixelColor(x,y,violet);
    Document document(96,64,PixelFormat::rgba8());
    document.add_pixel_layer("Sample",pixels_from_image_native(source));
    window.add_document_session(std::move(document),"Picker check");
    QApplication::processEvents();
    auto* canvas = window.canvas_;
    QPointer<QDialog> dialog = create_patchy_color_panel(&window,QColor(10,20,30),
        QStringLiteral("Picker"),{},QDialogButtonBox::Ok);
    dialog->show();
    QApplication::processEvents();
    auto* picker = dialog->findChild<PatchyColorPicker*>();
    auto* hex = dialog->findChild<QLineEdit*>("patchyColorHtmlEdit");
    auto* h = dialog->findChild<QSpinBox*>("patchyColorHueSpin");
    auto* alpha = dialog->findChild<QSpinBox*>("patchyColorOpacitySpin");
    require(picker && hex && h && alpha && hex->isVisible() && h->isVisible() && alpha->isVisible(),
            "HSB, opacity and HEX visible together");
    auto* screenPick = dialog->findChild<QPushButton*>("patchyPickScreenColorButton");
    auto* sat = dialog->findChild<QSpinBox*>("patchyColorSaturationSpin");
    require(screenPick && sat && sat->suffix().isEmpty() && alpha->suffix()=="%" &&
            std::abs(alpha->mapTo(dialog,QPoint{}).y() - hex->mapTo(dialog,QPoint{}).y()) <= 3,
            "the HEX row includes opacity while HSB shows plain numbers");
    screenPick->click();
    require(canvas_color_picker_active(*canvas) &&
            canvas->cursor().pixmap().cacheKey() == eyedropper_cursor().pixmap().cacheKey(),
            "canvas enters eyedropper mode when any shared picker appears");
    alpha->setValue(62);
    const auto initial = picker->currentColor();
    const auto pick = [canvas](QPoint p) {
      const auto local = canvas->widget_position_for_document_point(p);
      for (const auto type : {QEvent::MouseButtonPress,QEvent::MouseButtonRelease}) {
        QMouseEvent event(type,local,canvas->mapToGlobal(local),Qt::LeftButton,
                          type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(canvas,&event);
      }
    };
    pick({12,30});
    const auto first = picker->currentColor();
    pick({70,30});
    require(first.name()==green.name() && picker->currentColor().name()==violet.name() &&
            alpha->value()==62 && dialog->isVisible(), "continuous picks keep the window open and preserve opacity");
    const auto undo = [&] {
      const auto shortcut = QKeySequence(QKeySequence::Undo)[0];
      for (const auto type : {QEvent::ShortcutOverride,QEvent::KeyPress}) {
        QKeyEvent key(type,int(shortcut.key()),shortcut.keyboardModifiers());
        QApplication::sendEvent(hex,&key);
      }
    };
    undo();
    require(picker->currentColor()==first,"first undo restores previous sample");
    undo();
    require(picker->currentColor()==initial,"second undo restores pre-sample color");
    for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme,false);
      QApplication::processEvents();
      if (QApplication::platformName() == "cocoa") check_picker_backing(dialog);
      const auto image = dialog->grab().toImage().convertToFormat(QImage::Format_ARGB32);
      for (int y = 1; y < image.height()-1; ++y) {
        const auto* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 1; x < image.width()-1; ++x)
          require(qAlpha(row[x]) == 255, "opaque picker interior at all field edges");
      }
      const auto path=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if (!path.isEmpty()) {
        const auto variant=scheme==ColorSchemePreference::Light ? "light" : "dark";
        dialog->grab().save(path+"/picker-"+variant+".png");
        window.grab().save(path+"/picker-docks-"+variant+".png");
      }
    }
    const auto otherTool = canvas->tool() == CanvasTool::Move ? CanvasTool::Brush : CanvasTool::Move;
    window.activate_tool(otherTool);
    QApplication::processEvents();
    require(canvas->tool() == otherTool && !canvas_color_picker_active(*canvas) && dialog && dialog->isVisible(),
            "switching tools ends sampling while the picker stays visible");
    auto* currentPick = dialog->findChild<QPushButton*>("patchyPickScreenColorButton");
    require(currentPick && currentPick->isVisible(), "sampling control survives theme and tool changes");
    currentPick->click();
    require(canvas_color_picker_active(*canvas), "sampling can start again");
    dialog->close();
    QApplication::processEvents();
    require(!canvas_color_picker_active(*canvas),"closing picker exits sampling");
    window.choose_text_color();
    QApplication::processEvents();
    require(canvas_color_picker_active(*canvas), "opening Text Color immediately arms the eyedropper");
    pick({70,30});
    require(window.color_dialog_ && window.color_dialog_->isVisible(), "picking from Text Color leaves the window open");
    window.choose_text_color();
    QApplication::processEvents();
    require(!canvas_color_picker_active(*canvas), "the same Text Color control closes and disarms the picker");
    require(!create_assistant_milestone_notice(canvas, QStringLiteral("   "), QStringLiteral("Receipt")),
            "an empty assistant response never creates a notice");
    const auto renderPath=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme,false);
      QPointer<QFrame> notice=create_assistant_milestone_notice(canvas,QStringLiteral("The green and violet balance one another."),
                                                               QStringLiteral("Submitted 13:45 · 1.2 s · ¥0.001"));
      notice->show();
      QEventLoop settle;
      QTimer::singleShot(220,&settle,&QEventLoop::quit);
      settle.exec();
      if (!renderPath.isEmpty()) notice->grab().save(renderPath+(scheme==ColorSchemePreference::Light
                                     ? "/milestone-light.png" : "/milestone-dark.png"));
      auto* close=notice->findChild<QToolButton*>("milestoneClose");
      require(close && close->isVisible(),"milestone close button is visible");
      close->click();
      close->click();
      QTimer::singleShot(220,&settle,&QEventLoop::quit);
      settle.exec();
      QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
      require(!notice,"dismissing a live milestone is safe and idempotent");
    }
    const QJsonObject proposal{{"operation","edit"},{"prompt","Keep the green, replace the purple."},
                               {"outline",QJsonArray{QJsonArray{500,0},QJsonArray{1000,0},
                                                     QJsonArray{1000,1000},QJsonArray{500,1000}}}};
    const auto intended=AssistantImagePlan::parse(proposal,{96,64});
    require(intended && intended->outline.boundingRect().left()==48 &&
            intended->outline.boundingRect().right()==96,"image intent maps normalized points to document coordinates");
    auto invalid=proposal;
    invalid["outline"]=QJsonArray{QJsonArray{-20,0},QJsonArray{1000,0},QJsonArray{1000,1000}};
    require(!AssistantImagePlan::parse(invalid,{96,64}),"reject out-of-range model geometry");
    window.activate_tool(CanvasTool::Marquee);
    PixelBuffer mask(45,30,PixelFormat::gray8());
    std::fill(mask.data().begin(),mask.data().end(),std::uint8_t{255});
    canvas->set_selection_from_coverage(QRect(10,10,45,30),mask);
    QApplication::processEvents();
    auto* bar=canvas->findChild<QFrame*>("openAiSelectionBar");
    auto* pin=bar ? bar->findChild<QToolButton*>("selectionBarPin") : nullptr;
    require(bar && pin && bar->isVisible(),"selection floating bar is visible");
    require(pin->isChecked() && app_settings().value("studio/selectionBarPinned").toBool(),
            "first selection pins the bar near the top-left of the canvas");
    if (QApplication::platformName() == "cocoa") check_dealer_above_bar(window, bar);
    pin->click();
    QApplication::processEvents();
    const auto viewport = canvas->view_content_rect().toAlignedRect();
    const auto selectionTop = canvas->widget_position_for_document_point(QPoint(10,10)).y();
    if (selectionTop - viewport.top() >= bar->height() + 20)
      require(selectionTop - canvas->mapFromGlobal(bar->pos()).y() - bar->height() == 20,
              "an unpinned bar sits 20 pixels above the selection");
    require(!pin->isChecked(), "unpin enables selection anchoring");
    std::cout << "PASS picker HSB/HEX/opacity, repeated sampling, undo, themes and floating pin" << std::endl;
  }

  static void check_perspective_unpack() {
    MainWindow w;
    w.show();
    Document d(200,180,PixelFormat::rgba8());
    PixelBuffer pixels(200,180,PixelFormat::rgba8());
    std::fill(pixels.data().begin(),pixels.data().end(),std::uint8_t{255});
    const auto id=d.add_pixel_layer("test", std::move(pixels)).id();
    w.add_document_session(std::move(d),"Perspective");
    w.select_layers_in_layer_list({id},id);
    require(w.convert_layers_to_smart_object({id}),"convert");
    auto* layer=w.document().find_layer(id);
    auto p=smart_object_placement_from_layer(*layer);
    require(p.has_value(),"placement");
    p->non_affine_transform=std::array<double,8>{40,20,100,20,130,100,10,100};
    store_smart_object_placement(*layer,*p);
    layer->metadata()[kLayerMetadataSmartObjectLock]="non_affine";
    w.convert_smart_object_to_layers();
    const auto& group=std::as_const(w).document().layers().back();
    require(group.kind()==LayerKind::Group && !group.children().empty(),"unpack");
    const auto& child=group.children().front();
    const auto r=child.bounds();
    auto alpha=[&](int x,int y){return r.contains(x,y) ? child.pixels().pixel(x-r.x,y-r.y)[3] : 0;};
    require(!alpha(20,30) && alpha(20,96) && alpha(60,50),"perspective footprint");
  }

  static void check_mixed_font() {
    MainWindow w;
    w.show();
    w.add_document_session(Document(640,200,PixelFormat::rgba8()),"Mixed font");
    w.activate_tool(CanvasTool::Text);
    w.add_text_at({24,60});
    auto* ed=w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(ed,"editor opens");
    auto cursor=ed->textCursor();
    auto left=cursor.charFormat();
    w.apply_text_family_to_format(left, QStringLiteral("Helvetica"));
    auto right=left;
    w.apply_text_family_to_format(right, QStringLiteral("Courier"));
    cursor.insertText("LIU, ",left);
    cursor.insertText("YUHAN",right);
    cursor.insertText("!",left);
    const auto family=[&](int pos) {
      auto c=ed->textCursor();
      c.setPosition(pos+1);
      return c.charFormat().font().family();
    };
    const auto key=[&](QString text) {
      QKeyEvent e(QEvent::KeyPress,0,Qt::NoModifier,text);
      QApplication::sendEvent(ed,&e);
    };
    for(int method : {0,1,2}) {
      auto c=ed->textCursor();
      const int end=ed->toPlainText().size()-1;
      c.setPosition(method==1 ? end : 5);
      c.setPosition(method==1 ? 5 : end,QTextCursor::KeepAnchor);
      ed->setTextCursor(c);
      if(method==0) key("A");
      if(method==1) {
        QApplication::clipboard()->setText("TEST");
        ed->paste();
      }
      if(method==2) {
        QInputMethodEvent preedit("ma",{});
        QApplication::sendEvent(ed,&preedit);
        require(ed->currentCharFormat().font().family()=="Courier","preedit keeps selected font");
        QInputMethodEvent commit;
        commit.setCommitString("MA");
        QApplication::sendEvent(ed,&commit);
      }
      key("X");
      const auto value=ed->toPlainText();
      require(value.startsWith("LIU, ") && value.endsWith("X!"),"replace only selected text");
      require(family(4)=="Helvetica" && family(value.size()-1)=="Helvetica","neighbors unchanged");
      for(int i=5;i<value.size()-1;++i) require(family(i)=="Courier","selected run preserved");
    }
    w.commit_active_text_editor();
    w.edit_text_layer(*std::as_const(w).document().active_layer_id());
    ed=w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(ed && ed->toPlainText()=="LIU, MAX!" && family(5)=="Courier","reopen mixed text");
  }

  static void check_faux_bold_replacement() {
    MainWindow w;
    w.show();
    Document doc(320,200,PixelFormat::rgba8());
    w.add_document_session(std::move(doc),"Text format fixture");
    w.activate_tool(CanvasTool::Text);
    w.add_text_at({24,60});
    auto* editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor,"text editor opens");
    editor->insertPlainText(QStringLiteral("女"));
    editor->selectAll();
    w.apply_text_character_faux_bold_to_active_editor(true);
    w.commit_active_text_editor();
    const auto id = std::as_const(w).document().active_layer_id();
    require(id.has_value(),"text layer committed");
    for (int method : {0, 1, 2}) {
      w.edit_text_layer(*id);
      editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(editor,"reopen text layer");
      editor->moveCursor(QTextCursor::End);
      require(editor->currentCharFormat().property(kTextFauxBoldFormatProperty).toBool(),"fixture starts with faux bold");
      editor->selectAll();
      const auto replacement = method == 1 ? QStringLiteral("女") : QStringLiteral("男");
      if (method == 0) {
        QInputMethodEvent preedit(QStringLiteral("nan"), {});
        QApplication::sendEvent(editor,&preedit);
        QInputMethodEvent commit;
        commit.setCommitString(replacement);
        QApplication::sendEvent(editor,&commit);
      } else if (method == 1) {
        QKeyEvent typed(QEvent::KeyPress, 0, Qt::NoModifier, replacement);
        QApplication::sendEvent(editor,&typed);
      } else {
        QApplication::clipboard()->setText(replacement);
        editor->paste();
      }
      require(editor->toPlainText() == replacement, "replace the complete single-character run");
      editor->moveCursor(QTextCursor::End);
      require(editor->currentCharFormat().property(kTextFauxBoldFormatProperty).toBool(),
              "replacement text inherits faux bold");
      w.commit_active_text_editor();
    }
    w.edit_text_layer(*id);
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    editor->moveCursor(QTextCursor::End);
    require(editor->currentCharFormat().property(kTextFauxBoldFormatProperty).toBool(),
            "committed replacement keeps faux bold");
    w.commit_active_text_editor();
    std::cout << "PASS faux bold survives IME, keyboard and clipboard replacement" << std::endl;
  }

  static void check_layout_recovery() {
    qputenv("PATCHY_PANEL_LAYOUT","1");
    auto settings = app_settings();
    const auto marker = settings.fileName() + ".layout-pending";
    const QString active = "studio/workspaces/layouts/author";
    const QString other = "studio/workspaces/layouts/painting";
    const QByteArray bad("broken-dock-data");
    settings.setValue(other, "keep-other");
    settings.setValue("customActions/library", QVariantMap{});
    settings.setValue("imageServices/customUrl", "https://example.invalid/v1");
    settings.setValue(active, bad);
    settings.setValue("studio/dockLayout5", bad);
    settings.setValue("studio/fold5/test", "folded");
    settings.sync();
    QByteArray fingerprint;
    {
      StartupLayoutGuard first(settings, "author");
      QFile file(marker);
      require(file.open(QIODevice::ReadOnly), "layout guard armed");
      fingerprint = file.readAll();
      StartupLayoutGuard concurrent(settings, "author");
      require(settings.contains(active), "parallel launch does not reset layout");
    }
    require(!QFile::exists(marker), "clean shutdown clears marker");
    auto simulateFailure = [&] {
      QFile file(marker);
      require(file.open(QIODevice::WriteOnly) && file.write(fingerprint) == fingerprint.size(), "simulate interrupted launch");
    };
    simulateFailure();
    settings.setValue(active, "different");
    {
      StartupLayoutGuard changed(settings, "author");
      require(settings.value(active).toString() == "different", "ignore stale fingerprint");
    }
    settings.setValue(active, bad);
    simulateFailure();
    {
      MainWindow window;
      QApplication::processEvents();
      settings.sync();
      require(!settings.contains("studio/fold5/test") && settings.value(active).toByteArray() != bad,
              "interrupted layout is isolated");
      require(settings.value(other).toString() == "keep-other" && settings.contains("customActions/library") &&
              settings.value("imageServices/customUrl").toString() == "https://example.invalid/v1", "unrelated settings survive");
      QDir dir = QFileInfo(settings.fileName()).absoluteDir();
      const auto files = dir.entryList({"*.layout-*.ini"});
      require(files.size() == 1, "one layout backup");
      QSettings backup(dir.filePath(files.front()), QSettings::IniFormat);
      require(backup.value(active).toByteArray() == bad && backup.contains("studio/fold5/test") &&
              !backup.contains("imageServices/customUrl"), "backup contains only layout");
    }
    settings.setValue(active, bad);
    settings.setValue("studio/dockLayout5", bad);
    settings.sync();
    MainWindow second;
    QApplication::processEvents();
    settings.sync();
    require(settings.value(active).toByteArray() != bad && settings.value("studio/dockLayout5").toByteArray() != bad,
            "Qt rejects invalid dock state without a crash loop");
    std::cout << "PASS startup layout recovery" << std::endl;
  }

  static void check_custom_key(const QString& dir) {
    openai::isolate_key_stores_for_testing(dir);
    MainWindow window;
    for (int pass = 0; pass < 4; ++pass) {
      OpenAiImagesDialog panel(&window, &window, true);
      auto* providers = panel.findChild<QComboBox*>("imageServiceProvider");
      providers->setCurrentIndex(2);
      auto* address = panel.findChild<QLineEdit*>("imageServiceBaseUrl");
      auto* key = panel.findChild<QLineEdit*>("openAiImagesKeyEdit");
      auto* remember = panel.findChild<QCheckBox*>("openAiImagesRememberCheck");
      require(address && key && remember && remember->isEnabled(), "custom key controls");
      if (pass == 0) {
        address->setText("https://first.example/v1");
        key->setText("mock-first");
        remember->setChecked(true);
        providers->setCurrentIndex(3);
        require(key->text().isEmpty(), "account isolation");
      } else if (pass == 1) {
        require(key->text()=="mock-first" && remember->isChecked(), "custom key restored");
        address->setText("https://second.example/v1");
        require(key->text().isEmpty(), "endpoint isolation");
        key->setText("mock-second");
        key->setModified(true);
        providers->setCurrentIndex(0);
      } else if (pass == 2) {
        require(key->text()=="mock-second", "updated custom key restored");
        remember->setChecked(false);
      } else {
        require(key->text().isEmpty() && !remember->isChecked(), "custom key forgotten");
      }
    }
  }

  static void check_hiapi() {
    class Reply final : public QNetworkReply {
     public:
      Reply(const QNetworkRequest& request, QByteArray payload, QObject* owner)
          : QNetworkReply(owner), buffer(this) {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute,200);
        buffer.setData(payload);
        buffer.open(QIODevice::ReadOnly);
        open(QIODevice::ReadOnly);
        QTimer::singleShot(0,this,[this] { setFinished(true); emit readyRead(); emit finished(); });
      }
      void abort() override {}
      qint64 bytesAvailable() const override { return buffer.bytesAvailable()+QNetworkReply::bytesAvailable(); }
     protected:
      qint64 readData(char* data,qint64 n) override { return buffer.read(data,n); }
     private:
      QBuffer buffer;
    };
    class Network final : public QNetworkAccessManager {
     public:
      int posts=0,polls=0,downloads=0;
      QStringList uploads;
      QNetworkReply* createRequest(Operation op,const QNetworkRequest& req,QIODevice* source) override {
        const auto path=req.url().path();
        QByteArray body;
        if (op==PostOperation && path=="/mcp") {
          const auto call=QJsonDocument::fromJson(source->readAll()).object();
          QJsonObject result;
          if (call["method"]=="tools/list") {
            const QJsonObject schema{{"properties",QJsonObject{{"data",QJsonObject{{"description","Raw base64, not a data URI"}}}}}};
            result.insert("tools",QJsonArray{QJsonObject{{"name","upload_file"},{"inputSchema",schema}}});
          } else if (call["method"]=="tools/call") {
            auto data=call["params"].toObject()["arguments"].toObject()["data"].toString();
            require(!data.startsWith("data:"), "HiAPI receives bare base64");
            const auto image = QImage::fromData(QByteArray::fromBase64(data.toLatin1()));
            require(!image.isNull(),"upload includes actual reference pixels");
            const auto name = image.pixelColor(0,0) == QColor(Qt::red) ? QStringLiteral("canvas") : QStringLiteral("in");
            uploads.append(name);
            result.insert("content",QJsonArray{QJsonObject{{"type","text"},{"text",
                QStringLiteral("Uploaded reference: [image](https://fixture.invalid/%1.png)").arg(name)}}});
          }
          body=QJsonDocument(QJsonObject{{"result",result}}).toJson();
        } else if (op==PostOperation && path=="/v1/tasks") {
          ++posts;
          const auto data=QJsonDocument::fromJson(source->readAll()).object();
          const auto input = data["input"].toObject();
          if (data["model"]=="grok-imagine/image-to-image") {
            require(input["image_urls"].toArray()==QJsonArray{"https://fixture.invalid/canvas.png","https://fixture.invalid/in.png"} &&
                    !input.contains("image"), "HiAPI preserves canvas-first order in the official multi-image field");
          } else {
            require(input["image"]=="https://fixture.invalid/in.png","HiAPI sends public reference");
            require(data["model"]=="grok-imagine-image-2.0/image-to-image","HiAPI passes exact model ID");
          }
          body=R"({"data":{"taskId":"fixture"}})";
        } else if (op==GetOperation && path=="/v1/tasks/fixture") {
          ++polls;
          body=polls==1 ? R"({"data":{"status":"running"}})" : R"({"data":{"status":"success","output":[{"url":"https://cdn.invalid/out.png"}]}})";
        } else {
          require(req.url().host()=="cdn.invalid" && !req.hasRawHeader("Authorization"),"download excludes API credentials");
          ++downloads;
          QImage image(3,4,QImage::Format_RGB32); image.fill(Qt::green);
          QBuffer encoder(&body); encoder.open(QIODevice::WriteOnly); image.save(&encoder,"PNG");
        }
        return new Reply(req,body,this);
      }
    } network;
    app_settings().setValue("imageServices/delaySubmission",false);
    openai::Client client(&network,&network);
    client.set_provider(openai::Provider::Compatible);
    client.set_base_url(QUrl("https://api.hiapi.sh/v1"));
    client.set_api_key("fixture-key");
    openai::GenerateRequest req;
    req.model="grok-imagine-image-2.0/image-to-image"; req.prompt="clear water";
    QString error;
    bool complete=false;
    auto ok=[&](openai::GenerateResult r){complete=r.images.size()==1 && r.images[0].size()==QSize(3,4);};
    auto fail=[&](QString message){error=message;};
    client.generate(req,ok,fail);
    require(!error.isEmpty() && network.posts==0,"missing public URL rejected before posting");
    req.references.emplace_back(12,12,QImage::Format_RGB32); req.references.back().fill(Qt::green); error.clear();
    client.generate(req,ok,fail);
    QElapsedTimer clock; clock.start();
    while (!complete && error.isEmpty() && clock.elapsed()<10000) QApplication::processEvents(QEventLoop::AllEvents,30);
    require(complete && network.posts==1 && network.polls==2 && network.downloads==1,"HiAPI complete async edit");
    req.hiapi_reference_url="https://fixture.invalid/in.png";
    complete=false;
    client.generate(req,ok,fail);
    clock.restart();
    while (!complete && error.isEmpty() && clock.elapsed()<10000) QApplication::processEvents(QEventLoop::AllEvents,30);
    require(complete && network.posts==2,"direct link works with a local reference still selected");
    req.hiapi_reference_url="file:///local.png";
    error.clear();
    client.generate(req,ok,fail);
    require(!error.isEmpty() && network.posts==2,"invalid link never creates a task");
    req.hiapi_reference_url.clear();
    req.edit_image = QImage(12,12,QImage::Format_RGB32);
    req.edit_image.fill(Qt::red);
    error.clear();
    client.generate(req,ok,fail);
    require(error.contains("grok-imagine/image-to-image") && network.posts==2,
            "single-input model explains the capacity limit without submitting");
    req.model = "grok-imagine/image-to-image";
    complete=false;
    error.clear();
    network.uploads.clear();
    client.generate(req,ok,fail);
    clock.restart();
    while (!complete && error.isEmpty() && clock.elapsed()<10000) QApplication::processEvents(QEventLoop::AllEvents,30);
    require(complete && network.posts==3 && network.uploads==QStringList{"canvas","in"},
            "HiAPI uploads both the canvas and the attached reference before creating a task");
    std::cout << "PASS HiAPI single and multiple references, optional link, validation, poll and result download" << std::endl;
  }

  static void check_image_studio() {
    QTcpServer server;
    require(server.listen(QHostAddress::LocalHost), "image studio fixture listens locally");
    int readModels = 0, generateCalls = 0;
    QJsonObject actual;
    QImage image(16, 16, QImage::Format_ARGB32);
    image.fill(Qt::green);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    require(image.save(&buffer, "PNG"), "encode image studio fixture");
    QImage alternative(23, 11, QImage::Format_ARGB32);
    alternative.fill(Qt::blue);
    QByteArray otherPng;
    QBuffer second(&otherPng);
    second.open(QIODevice::WriteOnly);
    require(alternative.save(&second, "PNG"), "encode second studio result");
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
      auto* socket = server.nextPendingConnection();
      auto data = std::make_shared<QByteArray>();
      QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket, data] {
        *data += socket->readAll();
        const auto header = data->indexOf("\r\n\r\n");
        if (header < 0) return;
        int length = 0;
        for (const auto& line : data->left(header).split('\n'))
          if (line.toLower().startsWith("content-length:")) length = line.mid(15).trimmed().toInt();
        if (data->size() < header + 4 + length || socket->property("answered").toBool()) return;
        socket->setProperty("answered", true);
        QByteArray out;
        if (data->startsWith("GET /v1/models")) {
          ++readModels;
          out = R"({"data":[{"id":"gpt-image-2.5-sunburst"},{"id":"gpt-image-2-2026-04-21"},{"id":"gpt-image-2.5-test-snapshot"}]})";
        } else if (data->startsWith("POST /v1/images/generations") || data->startsWith("POST /v1/images/edits")) {
          ++generateCalls;
          actual = QJsonDocument::fromJson(data->mid(header + 4, length)).object();
          QJsonArray results{QJsonObject{{"b64_json",QString::fromLatin1(png.toBase64())}},
                             QJsonObject{{"b64_json",QString::fromLatin1(otherPng.toBase64())}}};
          out = QJsonDocument(QJsonObject{{"data",results}}).toJson(QJsonDocument::Compact);
        } else {
          out = "{}";
        }
        socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
                      QByteArray::number(out.size()) + "\r\n\r\n" + out);
        socket->disconnectFromHost();
      });
    });
    app_settings().setValue("imageServices/delaySubmission", false);
    MainWindow window;
    window.resize(1200, 800);
    window.show();
    window.add_document_session(Document(64, 64, PixelFormat::rgba8()), "Studio fixture");
    window.open_openai_images_dialog();
    auto* tools = qobject_cast<OpenAiImagesDialog*>(window.openai_images_dialog_.data());
    require(tools, "existing image tools account is available");
    tools->client().set_base_url(QUrl(QString("http://127.0.0.1:%1/v1").arg(server.serverPort())));
    tools->findChild<QLineEdit*>("openAiImagesKeyEdit")->setText("test-only-key");
    auto* entry = window.findChild<QToolButton*>("studioImageGeneration");
    require(entry && !entry->icon().isNull(), "AI image generation toolbar icon exists");
    entry->click();
    auto* panel = window.findChild<QDialog*>("studioImageGenerationWindow");
    require(panel && panel->isVisible(), "the main toolbar opens the independent image studio");
    require(panel->findChild<QFrame*>("imageStudioComposer") &&
            panel->findChild<QFrame*>("imageStudioResults"), "the studio has separate prompt and output columns");
    auto* preview = panel->findChild<QWidget*>("imageStudioPreview");
    require(preview && !preview->findChild<QTimer*>("imageStudioIdleRotation"), "idle artwork is no longer rotated");
    const auto captureDir = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme, false);
      panel->resize(scheme == ColorSchemePreference::Light ? 1300 : 1090, captureDir.isEmpty() ? 670 : 844);
      QApplication::processEvents();
      const auto blank = preview->grab().toImage();
      const auto y = blank.height() / 2;
      require(!blank.isNull() && blank.pixelColor(8, y) == blank.pixelColor(blank.width() - 9, y - 11),
              "the idle preview starts in a solid color");
      if (!captureDir.isEmpty()) {
        const auto name = scheme == ColorSchemePreference::Light ? "/studio-readme-light.png" : "/studio-readme-dark.png";
        require(panel->grab().save(captureDir + name), "capture the current blank Image Studio UI");
      }
      const auto double_click = [&] {
        const auto pos = preview->rect().center();
        QMouseEvent event(QEvent::MouseButtonDblClick, QPointF(pos), QPointF(preview->mapToGlobal(pos)),
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(preview, &event);
        QApplication::processEvents();
      };
      double_click();
      const auto revealed = preview->grab().toImage();
      require(revealed != blank, "double-click reveals the remaining welcome artwork");
      double_click();
      require(preview->grab().toImage() == blank, "a second double-click restores the solid background");
    }
    auto* studioPages = panel->findChild<QStackedWidget*>("imageStudioPages");
    window.open_image_generation_accounts();
    QApplication::processEvents();
    require(panel->height() <= panel->screen()->availableGeometry().height() - 32 && panel->windowTitle()=="API Console",
            "API console keeps a margin within the screen");
    auto* accountTools = studioPages ? studioPages->widget(1)->findChild<OpenAiImagesDialog*>() : nullptr;
    require(studioPages && studioPages->currentIndex() == 1 && accountTools && accountTools != tools &&
            !studioPages->widget(1)->isAncestorOf(tools),
            "account settings open independently and leave the docked tools in place");
    auto* accounts = accountTools->findChild<QListWidget*>("apiAccountList");
    auto* accountLeft = accountTools->findChild<QFrame*>("apiAccountSidebar");
    auto* accountEditor = accountTools->findChild<QFrame*>("apiAccountEditor");
    auto* accountResources = accountTools->findChild<QFrame*>("apiAccountResources");
    auto* reveal = accountTools->findChild<QPushButton*>("apiAccountRevealKey");
    auto* save = accountTools->findChild<QPushButton*>("apiAccountSave");
    auto* key = accountTools->findChild<QLineEdit*>("openAiImagesKeyEdit");
    QApplication::processEvents();
    require(accounts && accounts->count()>=5 && accountLeft->isVisible() && accountEditor->isVisible() &&
            accountResources->isVisible() && accountLeft->geometry().right()<accountEditor->x() &&
            accountEditor->geometry().right()<accountResources->x(),
            "the API workbench shows three separate columns and the provider presets");
    auto* official = accountResources->findChild<QLabel*>("apiOfficialLinks");
    const auto selectAccount = [&](const QString& prefix) {
      const auto matches = accounts->findItems(prefix, Qt::MatchStartsWith);
      require(!matches.isEmpty(), "built-in account exists");
      accounts->setCurrentItem(matches.front());
    };
    selectAccount("Grok Imagine");
    require(official && official->openExternalLinks() && official->text().contains("console.x.ai/") &&
            official->text().contains("docs.grok.com/developers/models"), "Grok links use the direct provider");
    selectAccount("MiniMax Image");
    require(official->text().contains("platform.minimax.io/") && !official->text().contains("console.x.ai"),
            "switching accounts updates official links");
    accounts->setCurrentRow(0);
    const auto initialKey = key->text();
    require(key->echoMode()==QLineEdit::Password && reveal && save, "the workbench masks the key");
    reveal->click();
    require(key->echoMode()==QLineEdit::Normal, "reveal makes the key visible on request");
    accounts->setCurrentRow(1);
    require(key->echoMode()==QLineEdit::Password && accounts->currentRow()==1 &&
            accountTools->client().provider()==openai::Provider::Seedream,
            "selecting another account remasks its key");
    accounts->setCurrentRow(0);
    require(key->text()==initialKey, "account switching preserves the session key");
    accountTools->client().set_base_url(QUrl(QString("http://127.0.0.1:%1/v1").arg(server.serverPort())));
    save->click();
    require(readModels==0 && generateCalls==0, "saving account settings sends no request");
    const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme,false);
      QApplication::processEvents();
      if (!capture.isEmpty()) panel->grab().save(capture+(scheme==ColorSchemePreference::Light ?
          "/api-workbench-a-light.png" : "/api-workbench-a-dark.png"));
    }
    panel->close();
    entry->click();
    QApplication::processEvents();
    require(panel->isVisible() && studioPages->currentIndex() == 0 && panel->windowTitle() == "AI Studio",
            "reopening AI Studio after closing the API console returns to the composer");
    QDialog caller(&window);
    caller.show();
    window.open_image_generation_accounts(&caller);
    require(panel->isVisible() && studioPages->currentIndex() == 1 && panel->property("returnToCaller").toBool(),
            "a deliberate account command still opens the console for the caller");
    entry->click();
    QApplication::processEvents();
    require(panel->isVisible() && studioPages->currentIndex() == 0 && !panel->property("returnToCaller").toBool(),
            "the dedicated launcher clears the console caller when the dialog is already open");
    caller.close();
    if (!capture.isEmpty()) {
      const auto previousSize=panel->size();
      panel->resize(1408,1152);
      QApplication::processEvents();
      require(panel->grab().save(capture+"/studio-welcome-dark.png"),"save studio documentation screenshot");
      panel->resize(previousSize);
    }
    require(!panel->isAncestorOf(tools), "the tools editor remains in its dock while returning to the studio");

    const auto until = [](auto done) {
      QElapsedTimer clock;
      clock.start();
      while (!done() && clock.elapsed() < 7000) QApplication::processEvents(QEventLoop::AllEvents, 40);
      return done();
    };
    for (auto* button : panel->findChildren<QPushButton*>())
      if (button->text() == "Check connection / Refresh models") button->click();
    require(until([&] { return readModels == 1; }) && generateCalls == 0,
            "connection check issues only a model-list request");
    auto* configModel = tools->findChild<QComboBox*>("openAiImagesModelCombo");
    auto* configQuality = tools->findChild<QComboBox*>("openAiImagesQualityCombo");
    require(configModel && configQuality, "dock model picker and quality exist");
    for (const auto& id : openai::image_model_choices())
      require(configModel->findData(id) >= 0, "the dock offers every known model ID");
    configQuality->setCurrentIndex(configQuality->findData("max"));
    configModel->setCurrentIndex(configModel->findData("gpt-image-2"));
    require(configQuality->currentData() == "high", "GPT Image 2 drops unsupported quality values");
    auto* keyCheck = tools->findChild<QPushButton*>("openAiImagesCheckKeyButton");
    require(keyCheck, "the dock offers model discovery through the key check");
    keyCheck->click();
    require(until([&] { return configModel->findData("gpt-image-2.5-test-snapshot") >= 0; }) &&
            readModels == 2 && generateCalls == 0, "checking the dock key discovers additional image models");
    auto* configItems = qobject_cast<QStandardItemModel*>(configModel->model());
    require(configItems->item(configModel->findData("gpt-image-2-2026-04-21"))->isEnabled() &&
            !configItems->item(configModel->findData("gpt-image-2.6-sunburst"))->isEnabled(),
            "selectability reflects the account's model list");
    auto* model = panel->findChild<QComboBox*>("imageStudioModel");
    model->setEditText("gpt-image-2.5-sunburst");
    auto* size = panel->findChild<QComboBox*>("imageStudioSize");
    require(size && size->findData("3840x2160") >= 0, "extended output sizes are available");
    size->showPopup();
    require(until([&] { return size->view()->isVisible(); }), "size list opens");
    const int wide_option = size->findData("3840x2160");
    require(size->view()->viewport()->width() >= combo_list_entry_width(*size, wide_option),
            "size popup fits the full experimental size label");
    size->hidePopup();
    auto* editor = panel->findChild<QPlainTextEdit*>("imageStudioPrompt");
    editor->setPlainText("A green square");
    editor->selectAll();
    auto* library = panel->findChild<QPushButton*>("imageStudioPromptLibrary");
    require(library && library->menu()->actions().size() == 5, "prompt library categories available");
    auto* composition = library->menu()->actions().first()->menu();
    auto* phraseMenu = composition->actions().first()->menu();
    require(phraseMenu && phraseMenu->actions().size() == 1 &&
            editor->toPlainText() == "A green square", "the third menu previews the complete phrase");
    phraseMenu->actions().first()->trigger();
    require(editor->toPlainText().startsWith("A green square\nKeep the subject"), "append preserves selected original text");
    editor->undo();
    require(editor->toPlainText() == "A green square", "one undo removes only the inserted phrase");
    auto* generate = panel->findChild<QPushButton*>("imageStudioGenerate");
    require(until([&] { return generate->isEnabled(); }), "connection check finishes");
    generate->click();
    auto* tasks = panel->findChild<QListWidget*>("imageStudioTasks");
    require(until([&] { return tasks->count() && !tasks->item(0)->icon().isNull(); }) &&
            generateCalls == 1 && actual.value("model").toString() == "gpt-image-2.5-sunburst",
            "generation sends the chosen model and displays returned image");
    const auto captures = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    if (!captures.isEmpty()) {
      for (const auto theme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(theme, false);
        QApplication::processEvents();
        const auto file = theme == ColorSchemePreference::Light ? "/image-studio-light.png" : "/image-studio-dark.png";
        require(panel->grab().save(captures + file), "render the image studio result in both themes");
      }
    }
    require(tasks->count()==2, "both returned images can be selected");
    tasks->setCurrentRow(1);
    const auto sourceId = window.openai_target_session_id();
    const auto before = window.document().layers().size();
    for (auto* button : panel->findChildren<QPushButton*>())
      if (button->text() == "Insert into current document") button->click();
    require(window.document().layers().size() == before + 1, "result can be inserted as its own layer");
    require(window.openai_target_session_id()==sourceId && window.openai_canvas_size()==QSize(64,64),
            "insertion preserves the source canvas");
    for (auto* button : panel->findChildren<QPushButton*>())
      if (button->text()=="Insert as Smart Object") button->click();
    const auto active = window.document().active_layer_id();
    const auto* fitted = active ? window.document().find_layer(*active) : nullptr;
    const auto geometry = fitted ? smart_object_placement_from_layer(*fitted) : std::nullopt;
    require(geometry && std::abs(geometry->transform[0]) < 0.001 &&
            std::abs(geometry->transform[2] - 64) < 0.001 &&
            std::abs(geometry->transform[5] - geometry->transform[1] - 64.0 * 11 / 23) < 0.001,
            "smaller generated result spans canvas width with proportional height");
    for (auto* button : panel->findChildren<QPushButton*>())
      if (button->text()=="Open as new document") button->click();
    require(window.session().title == "gpt-A green square", "new document uses the selected task name");
    require(window.openai_target_session_id()!=sourceId && window.openai_canvas_size()==QSize(23,11),
            "second result opens as a separate document at its native size");
    auto* services = panel->findChild<QComboBox*>("imageStudioService");
    require(services && services->count()>1 && until([&]{return generate->isEnabled();}),"ready for multi-service submission");
    services->setItemData(0,Qt::Checked,Qt::CheckStateRole);
    services->setItemData(1,Qt::Checked,Qt::CheckStateRole);
    generate->click();
    require(until([&]{return generate->isEnabled() && tasks->count()==5;}) && generateCalls==2,
            "a missing account key does not stop a concurrent local model");
    auto* selectedStatus=panel->findChild<QLabel*>("imageStudioTaskStatus");
    require(tasks->item(3)->data(Qt::UserRole+1).toBool() && tasks->item(3)->icon().isNull(),
            "failed history entry is marked separately");
    tasks->setCurrentRow(3);
    require(selectedStatus && selectedStatus->text()==tasks->item(3)->toolTip(),"failed task shows its own error");
    tasks->setCurrentRow(4);
    require(selectedStatus->text()=="Generation complete","switching tasks restores the selected result status");
    for (auto* button : panel->findChildren<QPushButton*>())
      if (button->text()=="Insert as Smart Object") button->click();
    const auto picked=window.selected_layer_ids();
    require(!picked.empty(),"inserted Smart Object is selected");
    const auto* placed=window.document().find_layer(picked.front());
    require(placed && layer_is_smart_object(*placed) && placed->bounds().width==23 && placed->bounds().height==11,
            "smart insertion uses native pixel dimensions");
    require(panel->findChild<QListWidget*>("imageStudioBatchResults")->count() == 3 &&
            panel->findChildren<QCheckBox*>("studioChoiceCheck").size() == 2,
            "all selected models and batch results remain available");
    services->setItemData(1, Qt::Unchecked, Qt::CheckStateRole);
    editor->setPlainText("First pending group");
    generate->click();
    require(generate->isEnabled() && services->isEnabled(), "draft controls stay usable during generation");
    editor->setPlainText("Another group");
    generate->click();
    QKeyEvent escapeKey(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(panel, &escapeKey);
    require(!panel->isVisible(), "Escape hides the studio");
    require(until([&]{ return tasks->count() == 9 && !tasks->item(8)->icon().isNull(); }),
            "both pending groups finish with the window closed");
    entry->click();
    require(panel->isVisible() && editor->toPlainText() == "Another group" && generateCalls == 4,
            "reopen restores draft and task history");
    panel->close();
    entry->click();
    require(panel->isVisible() && tasks->count() == 9, "window close also preserves the session");
    auto* saveBeside = panel->findChild<QPushButton*>("imageStudioExportBesideReference");
    auto* references = panel->findChild<QListWidget*>("imageStudioReferenceStrip");
    require(saveBeside && references && !saveBeside->isEnabled(), "a result without a file reference has no export folder");
    QTemporaryDir localReferences;
    require(localReferences.isValid(), "create local reference fixture directory");
    const auto folderName = to_qstring(std::filesystem::path(patchy::test::kUnicodeDirName));
    require(QDir(localReferences.path()).mkdir(folderName), "create Unicode reference directory");
    const QDir referenceDirectory(localReferences.filePath(folderName));
    const auto source = referenceDirectory.filePath("gpt-Another group.png");
    QImage original(28, 19, QImage::Format_ARGB32);
    original.fill(Qt::red);
    require(original.save(source, "PNG"), "write reference that collides with the default result filename");
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(source)});
    QDragEnterEvent drag(QPoint(12, 12), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(references->viewport(), &drag);
    QDropEvent drop(QPointF(12, 12), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(references->viewport(), &drop);
    require(drop.isAccepted() && references->count() == 1, "accept the reference from a file URL drop");
    generate->click();
    for (auto* button : panel->findChildren<QPushButton*>()) {
      if (button->text() == "Clear references") button->click();
    }
    require(references->count() == 0 && until([&] { return tasks->count() == 11 && !tasks->item(10)->icon().isNull(); }),
            "both results retain the submitted reference after the draft references are cleared");
    tasks->setCurrentRow(10);
    require(saveBeside->isEnabled(), "the second result can be saved beside its reference");
    saveBeside->click();
    const QImage secondExport(referenceDirectory.filePath("gpt-Another group (2).png"));
    require(secondExport.size() == alternative.size() && secondExport.pixelColor(0, 0) == QColor(Qt::blue),
            "export the selected second result under a new filename in the source directory");
    tasks->setCurrentRow(9);
    saveBeside->click();
    const QImage firstExport(referenceDirectory.filePath("gpt-Another group (3).png"));
    require(firstExport.size() == image.size() && firstExport.pixelColor(0, 0) == QColor(Qt::green),
            "another export keeps both earlier files");
    const QImage savedSource(source);
    require(savedSource.size() == original.size() && savedSource.pixelColor(0, 0) == QColor(Qt::red),
            "the dropped reference is untouched");
    if (!captures.isEmpty()) {
      auto* results = panel->findChild<QFrame*>("imageStudioResults");
      for (const auto theme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(theme, false);
        QApplication::processEvents();
        require(saveBeside->isVisible() && saveBeside->isEnabled() &&
                results->rect().contains(QRect(saveBeside->mapTo(results, QPoint()), saveBeside->size())),
                "the export button fits in the result area after a theme switch");
        const auto file = theme == ColorSchemePreference::Light ? "/export-beside-light.png" : "/export-beside-dark.png";
        require(panel->grab().save(captures + file), "capture the enabled reference-folder action");
      }
    }
    panel->close();
    std::cout << "PASS independent image studio connection, request, selected result insertion and independent original-size document" << std::endl;
  }

  static void check_image_tools_language() {
    auto& language = LocalizationManager::instance();
    require(language.set_language("zh_CN", false), "load Simplified Chinese catalog");
    MainWindow window;
    window.resize(1240, 760);
    window.show();
    window.open_image_generation_studio();
    auto* studio=window.findChild<QDialog*>("studioImageGenerationWindow");
    auto* studioGenerate=studio->findChild<QPushButton*>("imageStudioGenerate");
    auto* studioPrompt=studio->findChild<QPlainTextEdit*>("imageStudioPrompt");
    studioPrompt->setPlainText("draft 草稿");
    auto* library = studio->findChild<QPushButton*>("imageStudioPromptLibrary");
    const auto first_phrase = [&] {
      auto* category = library->menu()->actions().first()->menu();
      return category->actions().first()->menu();
    };
    require(first_phrase() && first_phrase()->title() == QStringLiteral("背景虚化"), "Chinese prompt submenu");
    first_phrase()->actions().first()->trigger();
    require(studioPrompt->toPlainText().endsWith(QStringLiteral("主体清晰对焦，背景逐渐虚化，远处光点形成柔和散景。")),
            "the Chinese leaf appends its complete phrase");
    studioPrompt->undo();

    OpenAiImagesDialog panel(&window, &window, true);
    panel.show_operation(OpenAiImagesDialog::EditTab, false);
    auto* edit = panel.findChild<QToolButton*>("openAiOperation1");
    auto* dealer = panel.findChild<QPushButton*>("imageDispatchModels");
    auto* prompt = panel.findChild<QPlainTextEdit*>("openAiImagesEditPromptEdit");
    auto* target = panel.findChild<QComboBox*>("openAiImagesTargetCombo");
    require(edit && dealer && prompt && target && edit->text() != "Edit", "panel initially opens in Chinese");
    prompt->setPlainText(QStringLiteral("原始提示词"));
    target->setCurrentIndex(1);
    require(language.set_language("en", false), "switch to English");
    for (int i = 0; i < 4; ++i) QApplication::processEvents();
    require(first_phrase() && first_phrase()->title() == QStringLiteral("Shallow depth of field"),
            "the open Studio submenu switches to English");
    require(studioGenerate->text()=="Generate" && studioPrompt->placeholderText()=="Enter a prompt" &&
            studioPrompt->toPlainText()=="draft 草稿", "open studio updates English and preserves draft");
    require(edit->text() == "Edit" && dealer->text() == "Poker Dealer" &&
                prompt->placeholderText().startsWith("Describe what") && target->currentText() == "Active layer",
            "already-open AI image tools switch buttons, input hints and choices to English");
    require(prompt->toPlainText() == QStringLiteral("原始提示词") && edit->isChecked(),
            "language switch preserves the prompt and selected operation");
    require(language.set_language("zh_CN", false), "switch back to Chinese");
    for (int i = 0; i < 4; ++i) QApplication::processEvents();
    require(first_phrase() && first_phrase()->title() == QStringLiteral("背景虚化"),
            "the open Studio submenu switches back to Chinese");
    require(studioGenerate->text()=="生成" && studioPrompt->placeholderText()=="输入提示词" &&
            studio->windowTitle()=="AI创作台" && studioPrompt->toPlainText()=="draft 草稿", "open studio switches back to Chinese");
    require(edit->text() != "Edit" && target->currentIndex() == 1, "return to Chinese without changing the selection");
    std::cout<<"PASS live image tools localization and draft preservation"<<std::endl;
  }

  static void check_image_intent(bool organizeOnly=false) {
    QTcpServer server;
    require(server.listen(QHostAddress::LocalHost),"intention fixture listens on localhost");
    const auto base=QStringLiteral("http://127.0.0.1:%1/v1").arg(server.serverPort());
    app_settings().setValue("assistant/account/0/url",base);
    const auto id=QUuid::createUuidV5(QUuid("{715e4f98-451c-435f-98a7-ea51a353bcec}"),QStringLiteral("0")+base);
    const auto vault=openai::make_account_key_store(id.toString());
    require(vault && vault->save(QStringLiteral("local-test-key")),"isolated key store accepts fixture key");
    int requests=0;
    QString organizerResponse;
    QByteArray clientBody;
    QObject::connect(&server,&QTcpServer::newConnection,&server,[&] {
      auto* socket=server.nextPendingConnection();
      auto buffer=std::make_shared<QByteArray>();
      QObject::connect(socket,&QTcpSocket::readyRead,socket,[&,socket,buffer] {
        buffer->append(socket->readAll());
        const auto split=buffer->indexOf("\r\n\r\n");
        if (split<0) return;
        qsizetype length=0;
        for (const auto& line : buffer->left(split).split('\n'))
          if (line.toLower().startsWith("content-length:")) length=line.mid(15).trimmed().toLongLong();
        if (buffer->size()<split+4+length) return;
        clientBody=buffer->mid(split+4,length);
        ++requests;
        const QByteArray plan=R"({"operation":"edit","prompt":"Change only the right half to vibrant orange.","outline":[[500,0],[1000,0],[1000,1000],[500,1000]]})";
        const QString response = organizeOnly ? organizerResponse : requests==1 ? QString::fromUtf8(plan) :
            requests==2 ? QStringLiteral(R"({"score":8,"impression":"蓝色铺得干净。","strength":"留白舒服。","weakness":"留意蓝色的层次。","advice":"保持简洁。"})") :
                          QString::fromUtf8(QJsonDocument(QJsonObject{{"score",6},
                              {"impression",QStringLiteral("天空的渐变自然，前景和远山之间有清晰层次。色彩冷暖明确，但前景占了过多面积，观者的注意力容易停留在画面下方。").repeated(2)},
                              {"strength",QStringLiteral("从蓝色天空过渡到深色山脉，轮廓之间有良好的分离。留白给画面增加呼吸感，色彩选择也保持统一。").repeated(2)},
                              {"weakness",QStringLiteral("画面缺少明确的视觉重心。既没有可以停留的主体，前景也没有足够细节支撑它在画面中占据的比例。").repeated(2)},
                              {"advice",QStringLiteral("缩小前景的面积，把重要元素放在背景色更亮的区域。保留天空与山脉的冷暖关系。重新调整构图。").repeated(2)}
                          }).toJson(QJsonDocument::Compact));
        const auto payload=QJsonDocument(QJsonObject{{"choices",QJsonArray{
            QJsonObject{{"message",QJsonObject{{"content",response}}}}}},
            {"usage",QJsonObject{{"total_tokens",125},{"cost",0.001},{"currency","CNY"}}}}).toJson(QJsonDocument::Compact);
        socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "+
                      QByteArray::number(payload.size())+"\r\nConnection: close\r\n\r\n"+payload);
        socket->disconnectFromHost();
      });
      QObject::connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);
    });
    MainWindow window;
    window.resize(1200,760);
    window.show();
    QImage image(96,64,QImage::Format_RGBA8888);image.fill(QColor(40,88,171));
    {
      QPainter painter(&image);
      painter.setRenderHint(QPainter::Antialiasing);
      QLinearGradient sky(0,0,0,45);
      sky.setColorAt(0,QColor(38,78,156));
      sky.setColorAt(1,QColor(157,200,219));
      painter.fillRect(image.rect(),sky);
      painter.setPen(Qt::NoPen);
      painter.setBrush(QColor(246,216,148));
      painter.drawEllipse(QRectF(66,12,10,10));
      painter.setBrush(QColor(47,88,112));
      painter.drawPolygon(QPolygonF{{0,53},{23,25},{38,44},{65,28},{96,54},{96,64},{0,64}});
      painter.setBrush(QColor(24,65,78));
      painter.drawPolygon(QPolygonF{{0,57},{27,46},{48,57},{79,43},{96,48},{96,64},{0,64}});
    }
    Document doc(96,64,PixelFormat::rgba8());
    doc.add_pixel_layer("Fixture",pixels_from_image_native(image));
    if (organizeOnly) {
      const auto id=doc.add_pixel_layer("Target",pixels_from_image_native(image)).id();
      organizerResponse=QString::fromUtf8(QJsonDocument(QJsonObject{{"names",QJsonArray{
          QJsonObject{{"id",QString::number(id)},{"name","Organized"}}}}}).toJson());
      window.add_document_session(std::move(doc),"Organizer fixture");
      auto* organize=window.findChild<QToolButton*>("organizeLayersWithAI");
      require(organize,"layer organizer entry exists");
      for(bool accept : {false,true}){
        ThemeManager::instance().set_preference(accept ? ColorSchemePreference::Light : ColorSchemePreference::Dark, false);
        const auto ready = organize->grab().toImage();
        const int previous = requests;
        bool reviewed=false;
        QEventLoop wait;
        QTimer poll;
        QObject::connect(&poll,&QTimer::timeout,&wait,[&]{
          auto* prompt=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
          if(!prompt)return;
          reviewed=prompt->informativeText().contains("Target") && prompt->informativeText().contains("Organized");
          prompt->done(accept ? QMessageBox::Ok : QMessageBox::Cancel);
          wait.quit();
        });
        poll.start(15);
        QTimer::singleShot(7000,&wait,&QEventLoop::quit);
        organize->click();
        const auto pending = organize->grab().toImage();
        require(!organize->isEnabled() && ready != pending,"organizer visibly disables immediately");
        if (const auto dir = qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR"); !dir.isEmpty()) {
          const auto prefix = dir + (accept ? "/organize-light-" : "/organize-dark-");
          ready.save(prefix + "ready.png");
          pending.save(prefix + "pending.png");
        }
        auto* panel=window.canvas_->findChild<QDialog*>("canvasAssistantPanel");
        require(panel && !panel->isVisible(),"organizing does not open the assistant");
        organize->click();
        wait.exec();
        require(organize->isEnabled() && requests == previous + 1,"one request per review, then unlock");
        require(reviewed && window.document().find_layer(id)->name()==(accept?"Organized":"Target"),"organizer reviews and applies only on confirmation");
      }
      window.undo();
      require(window.document().find_layer(id)->name()=="Target","one undo restores the original name");
      std::cout<<"PASS layer organizer reply, visible changes, cancel, confirm, undo"<<std::endl;
      return;
    }
    window.add_document_session(std::move(doc),"Intent check");
    QApplication::processEvents();
    auto* canvas=window.canvas_;
    auto* assistant=canvas->findChild<QDialog*>("canvasAssistantPanel");
    require(assistant!=nullptr,"intention assistant constructed");
    assistant->show();
    assistant->findChild<QComboBox*>("assistantTaskMode")->setCurrentIndex(3);
    assistant->findChild<QPlainTextEdit*>()->setPlainText("把右半部分变成橙色");
    assistant->findChild<QPushButton*>("assistantSubmit")->click();
    auto* handoff=assistant->findChild<QPushButton*>("assistantStageImage");
    QEventLoop wait;
    QTimer poll;
    QObject::connect(&poll,&QTimer::timeout,&wait,[&]{if (handoff->isVisible()) wait.quit();});
    poll.start(20);
    QTimer::singleShot(5000,&wait,&QEventLoop::quit);
    wait.exec();
    require(requests==1 && clientBody.contains("image_url") && handoff->isVisible(),
            "assistant receives a valid visual plan from the configured service");
    require(!canvas->has_selection(),"analysis alone has no canvas side effects");
    handoff->click();
    QApplication::processEvents();
    auto* tools=qobject_cast<OpenAiImagesDialog*>(window.openai_images_dialog_.data());
    auto* prompt=tools ? tools->findChild<QPlainTextEdit*>("openAiImagesEditPromptEdit") : nullptr;
    require(prompt && prompt->toPlainText().contains("right half"),"expanded prompt is staged for image tool");
    require(canvas->selected_document_rect()==QRect(48,0,48,64) && requests==1,
            "stage applies the region without submitting an image request");
    window.undo();
    require(!canvas->has_selection(),"staged selection can be undone");
    auto* task = assistant->findChild<QComboBox*>("assistantTaskMode");
    auto* quick = canvas->findChild<QPushButton*>("canvasCritique");
    auto* result = assistant->findChild<QLabel*>("assistantEditReview");
    auto* bar = assistant->findChild<QFrame*>("critiqueInputBar");
    auto* order = assistant->findChild<QPushButton*>("assistantImportOrder");
    require(quick && task && result && bar && order,"photo shortcut and controls exist");
    auto* scope = assistant->findChild<QComboBox*>("assistantPhotoScope");
    auto* score = assistant->findChild<QWidget*>("assistantPhotoScore");
    auto* preview = assistant->findChild<QLabel*>("assistantPhotoPreview");
    auto* submit = assistant->findChild<QPushButton*>("assistantSubmit");
    auto* portrait = assistant->findChild<QToolButton*>("assistantPanelPortrait");
    require(scope && score && preview && submit && portrait,"photo review widgets exist");
    const QSize assistantSize = assistant->size();
    require(task->count() == 5 && assistantSize.height() > assistantSize.width(),
            "assistant starts in portrait with five modes");
    for (int index = 0; index < task->count(); ++index) {
      task->setCurrentIndex(index);
      QApplication::processEvents();
      require(assistant->size() == assistantSize, "all assistant modes use the same portrait window");
    }
    for (const auto& [name,index] : {std::pair{"canvasCritiquePhoto",2},std::pair{"canvasPraisePhoto",1}}) {
      auto* shortcut = canvas->findChild<QPushButton*>(name);
      require(shortcut,"photo mode shortcut exists");
      shortcut->click();
      require(task->currentIndex()==index && requests==1,"shortcut selects only its requested mode");
    }
    task->setCurrentIndex(0);
    window.recall_openai_selection(window.openai_target_session_id(),
        SelectionSnapshot{.selection=QRegion(QRect(10,8,32,24))});
    quick->click();
    QApplication::processEvents();
    require(requests==1 && task->currentIndex()==1 && scope->currentIndex()==1 && !preview->pixmap().isNull() &&
            assistant->height()>assistant->width() && !score->isVisible(),
            "photo shortcut opens a narrow panel on the existing selection without submitting");
    require(!order->isVisible() && bar->height()<=64 && !portrait->icon().isNull(),
            "photo mode shows its own controls and model portrait");
    const auto waitForScore = [&] {
      QEventLoop loop;
      QTimer timer;
      QObject::connect(&timer,&QTimer::timeout,&loop,[&] { if (score->isVisible()) loop.quit(); });
      timer.start(15);
      QTimer::singleShot(5000,&loop,&QEventLoop::quit);
      loop.exec();
    };
    submit->click();
    waitForScore();
    require(requests==2 && score->accessibleName().contains("8 / 10") && clientBody.contains("夸赞"),
            "praise returns a numeric score and detailed feedback after an explicit submission");
    auto sentImage = [&] {
      const auto message = QJsonDocument::fromJson(clientBody).object()["messages"].toArray().last().toObject();
      const auto url = message["content"].toArray().first().toObject()["image_url"].toObject()["url"].toString();
      return QImage::fromData(QByteArray::fromBase64(url.section(',',1).toLatin1()));
    };
    require(sentImage().size()==QSize(32,24),"the submitted photo matches the chosen selection");
    task->setCurrentIndex(2);
    scope->setCurrentIndex(0);
    require(requests==2 && !score->isVisible(),"switching mode or region does not submit a score");
    submit->click();
    waitForScore();
    require(requests==3 && score->accessibleName().contains("6 / 10") && sentImage().size()==QSize(96,64),
            "critique uses the same score widget and can submit the whole canvas");
    auto* photoNotes = assistant->findChild<QScrollArea*>("assistantPhotoNotes");
    require(assistant->width() == assistantSize.width() && photoNotes &&
            photoNotes->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff,
            "rated photo retains panel width and does not draw a scrollbar");
    QEventLoop settleScore;
    QTimer::singleShot(760,&settleScore,&QEventLoop::quit);
    settleScore.exec();
    if (photoNotes->verticalScrollBar()->maximum() != 0 || assistant->height() < assistantSize.height())
      std::cerr << "Photo review height " << assistant->height() << " (initial " << assistantSize.height()
                << "), notes overflow " << photoNotes->verticalScrollBar()->maximum() << " pixels" << std::endl;
    require(assistant->height() >= assistantSize.height() &&
            photoNotes->verticalScrollBar()->maximum() == 0,
            "the photo review grows vertically enough to show all wrapped sections");
    for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme,false);
      QApplication::processEvents();
      const auto dir=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if (!dir.isEmpty()) assistant->grab().save(dir+(scheme==ColorSchemePreference::Light ?
          "/photo-review-light.png" : "/photo-review-dark.png"));
    }
    auto* dockToggle = assistant->findChild<QToolButton*>("assistantPhotoDockToggle");
    require(dockToggle,"photo review offers a docking control");
    dockToggle->click();
    auto* dock = window.findChild<QDockWidget*>("assistantPhotoDock");
    require(dock && dock->widget()==assistant && !dock->isFloating(),"photo review can dock as an assistant panel");
    dockToggle->click();
    require(dock->isFloating(),"docked score can be floated again");
    std::cout << "PASS explicit scoring in both styles, selection and canvas input, score card and docking" << std::endl;
  }

  static void check_local_edit_history(const QString& root) {
    const auto name = to_qstring(test::unicode_path_piece(test::kUnicodeCombinedStem)) + QStringLiteral(".psd");
    const QDir folder(root);
    require(folder.mkdir(QStringLiteral("other")), "make a separate folder for the same-named PSD");
    const auto original = folder.filePath(name);
    const auto copy = folder.filePath(QStringLiteral("other/") + name);
    const auto renamed = folder.filePath(QStringLiteral("renamed-") + name);
    const auto external_move = folder.filePath(QStringLiteral("moved-") + name);
    const auto save_as = folder.filePath(QStringLiteral("new.psb"));
    const auto legacy_key = EditSessionClock::checkpointKey(original);
    const QVariantList legacy{qint64(900000), qint64(300000)};
    app_settings().setValue(legacy_key, legacy);

    MainWindow window;
    window.show();
    Document doc(32, 24, PixelFormat::rgba8());
    doc.add_pixel_layer("Test", PixelBuffer(32, 24, PixelFormat::rgba8()));
    window.add_document_session(std::move(doc), QStringLiteral("History check"));
    const auto run_clock = [](MainWindow& host) {
      auto* clock = EditSessionClock::forCanvas(host.canvas_);
      require(clock != nullptr, "an open document owns its clock");
      clock->setActive(true);
      QThread::msleep(30);
      clock->setActive(false);
      require(clock->elapsed() >= 20, "foreground time accrued");
      return clock;
    };
    auto* clock = run_clock(window);
    require(window.save_document_to_path(original), "first PSD save attaches the local clock");
    require(window.save_document_to_path(original), "repeat an in-place save");
    clock->setActive(false);
    const auto first = clock->elapsed();
    require(clock->history().previous.isEmpty() && clock->total() == first,
            "multiple saves do not increment the session count or double count time");
    const auto saved = psd::DocumentIo::read_file(to_filesystem_path(original));
    const auto& xmp = saved.file_info().xmp;
    const auto packet = xmp ? metadata::parse_xmp(*xmp) : std::nullopt;
    require(!packet || packet->text(EditSessionClock::xmp_namespace, EditSessionClock::xmp_property).empty(),
            "PSD writer does not add a timing property");
    require(window.close_document_session(window.session(), MainWindow::CloseConfirmation::AlreadyConfirmed),
            "closing the PSD records its first session");
    window.open_document_path(original);
    clock = run_clock(window);
    require(clock->history().previous.size() == 1 && clock->history().previous.front().duration_ms == first &&
                clock->total() == first + clock->elapsed(), "reopen shows the saved session and excludes the legacy aggregate");
    auto* button = window.findChild<QToolButton*>("editSessionTime");
    require(button && button->menu(), "status-bar clock opens its history menu");
    QMetaObject::invokeMethod(button->menu(), "aboutToShow");
    auto* rows = button->menu()->findChild<QListWidget*>("editSessionHistory");
    require(rows && rows->count() == 1, "history menu includes one row per earlier session");
    require(window.close_document_session(window.session(), MainWindow::CloseConfirmation::AlreadyConfirmed),
            "closing without saving still records the second session");
    require(QFile::copy(original, copy), "copy the same-named PSD to another folder");
    window.open_document_path(copy);
    require(EditSessionClock::forCanvas(window.canvas_)->history().previous.isEmpty(),
            "a byte-identical same-named copy does not share history");
    require(window.close_document_session(window.session(), MainWindow::CloseConfirmation::AlreadyConfirmed),
            "close the independent copy");

    const auto id = EditSessionClock::localDocumentId(original);
    require(!id.isEmpty() && QFile::rename(original, renamed), "rename source PSD in place");
    EditSessionClock::followRename(id, renamed);
    require(EditSessionClock::localDocumentId(renamed) == id, "Patchy rename keeps the source history identity");
    window.open_document_path(renamed);
    clock = run_clock(window);
    require(clock->history().previous.size() == 2, "renamed PSD retains both prior sessions");
    require(window.save_document_to_path(save_as), "Save As creates a separate PSB");
    require(clock->history().previous.isEmpty() && clock->documentElapsed() <= clock->elapsed(),
            "Save As does not transfer source history into the new PSB");
    require(window.close(), "quit with a clean saved PSB still open");
    MainWindow reopened;
    reopened.open_document_path(save_as);
    require(EditSessionClock::forCanvas(reopened.canvas_)->history().previous.size() == 1,
            "quit updates the same session key used by Save As");

    require(QFile::rename(renamed, external_move), "externally move the renamed PSD");
    require(QFile::copy(copy, renamed), "put a different file at the old pathname");
    QFile replacement(renamed);
    require(replacement.open(QIODevice::ReadWrite) && replacement.setFileTime(
                QFileInfo(external_move).lastModified().addSecs(-60), QFileDevice::FileModificationTime),
            "give the replacement a distinguishable file stamp");
    replacement.close();
    require(EditSessionClock::localDocumentId(external_move) != id && EditSessionClock::localDocumentId(renamed) != id,
            "external moves and replacements are not guessed to be the original file");
    const auto unchanged = app_settings().value(legacy_key).toList();
    require(unchanged.size() == 2 && unchanged[0].toLongLong() == 900000 && unchanged[1].toLongLong() == 300000,
            "legacy local timing keys remain untouched");

    Document legacy_document(32, 24, PixelFormat::rgba8());
    legacy_document.add_pixel_layer("Test", PixelBuffer(32, 24, PixelFormat::rgba8()));
    metadata::XmpPacket legacy_packet;
    legacy_packet.set_simple(EditSessionClock::xmp_namespace, EditSessionClock::xmp_property, "1800000");
    const auto legacy_xml = metadata::serialize_xmp(legacy_packet);
    legacy_document.file_info().xmp = make_metadata_bytes({legacy_xml.begin(), legacy_xml.end()});
    reopened.add_document_session(std::move(legacy_document), QStringLiteral("Legacy XMP"));
    const auto legacy_path = folder.filePath(QStringLiteral("legacy-xmp.psd"));
    require(reopened.save_document_to_path(legacy_path), "save an existing embedded timing value");
    const auto preserved = psd::DocumentIo::read_file(to_filesystem_path(legacy_path));
    const auto& preserved_xmp = preserved.file_info().xmp;
    const auto preserved_packet = preserved_xmp ? metadata::parse_xmp(*preserved_xmp) : std::nullopt;
    require(preserved_packet && preserved_packet->text(EditSessionClock::xmp_namespace, EditSessionClock::xmp_property) == "1800000",
            "existing embedded timing value passes through untouched");
    std::cout << "PASS local editing history, session isolation and existing PSD metadata preservation\n";
  }

  static void check_focus_tools(const QString& root) {
    QSet<QByteArray> soundFiles;
    const auto scenes = {FocusSound::Rain, FocusSound::Wind, FocusSound::Surf, FocusSound::WindowRain,
                         FocusSound::Stream, FocusSound::Fireplace, FocusSound::Thunder, FocusSound::Night,
                         FocusSound::Chimes, FocusSound::Waterfall, FocusSound::Clock, FocusSound::DeepSea};
    for (auto scene : scenes) {
      const auto wave=build_focus_wav(scene);
      require(is_well_formed_wav(wave) && wav_duration_ms(wave)==(scene==FocusSound::Chimes?54000:scene<=FocusSound::Surf?8000:24000),
              "focus audio is valid loop PCM");
      const auto pcm = parse_wav(wave);
      double energy = 0;
      int peak = 0;
      for (qsizetype i = 0; i < pcm.data.size(); i += 2) {
        const int sample = qFromLittleEndian<qint16>(pcm.data.constData() + i);
        peak = std::max(peak, std::abs(sample));
        energy += double(sample) * sample;
      }
      const double rms = std::sqrt(energy / (pcm.data.size() / 2)) / 32767.;
      require(rms > .06 && peak <= 16384, "audible ambient levels retain headroom");
      soundFiles.insert(wave);
    }
    require(soundFiles.size()==12,"each ambience has its own audio");
#ifdef Q_OS_MACOS
    if (qEnvironmentVariableIsSet("PATCHY_TEST_NATIVE_MIX")) {
      const auto mix = {FocusSound::Rain, FocusSound::Wind, FocusSound::Surf};
      for (auto scene : mix) require(start_focus_audio(scene,build_focus_wav(scene),0.),"three native players start together");
      for (auto scene : mix) set_focus_audio_volume(scene,0.01);
      for (auto scene : mix) pause_focus_audio(scene);
      for (auto scene : mix) require(resume_focus_audio(scene),"native ambient channel can resume");
      for (auto scene : mix) stop_focus_audio(scene);
    }
#endif
    require(build_focus_wav(FocusSound::Rain)!=build_focus_wav(FocusSound::Surf),"ambience uses distinct sounds");
    MainWindow window;
    window.resize(1220,780);
    window.show();
    Document doc(32,24,PixelFormat::rgba8());
    doc.add_pixel_layer("Test",PixelBuffer(32,24,PixelFormat::rgba8()));
    metadata::XmpPacket packet;
    packet.set_simple(EditSessionClock::xmp_namespace,EditSessionClock::xmp_property,"1800000");
    const auto xml=metadata::serialize_xmp(packet);
    doc.file_info().xmp=make_metadata_bytes({xml.begin(),xml.end()});
    window.add_document_session(std::move(doc),"Focus check");
    QApplication::processEvents();
    auto* clock=EditSessionClock::forCanvas(window.canvas_);
    require(clock != nullptr, "document has a session clock");
    clock->setActive(false);
    require(clock->total() == clock->elapsed(), "embedded edit time does not seed local history");
    const auto path=root+"/focus-clock.psd";
    require(window.save_document_to_path(path),"write PSD with existing timing metadata");
    const auto read = psd::DocumentIo::read_file(path.toStdString());
    const auto& xmp=read.file_info().xmp;
    const auto loaded=xmp ? metadata::parse_xmp(*xmp) : std::nullopt;
    require(loaded && EditSessionClock::read(*loaded) == 1800000, "PSD leaves existing editing-time XMP unchanged");
    namespace ledger=project_ledger;
    const auto today=QDate::currentDate().toString(Qt::ISODate);
    auto* name=window.findChild<QLineEdit*>("projectLedgerCustomer");
    auto* fee=window.findChild<QLineEdit*>("projectLedgerFee");
    require(!name && fee && !fee->isVisible(),"first launch hides the ledger and removes the editor customer field");
    app_settings().setValue("studio/showLedgerOnWelcome",true);
    window.tool_palette_footer_->refresh_ledger_visibility();
    auto* compact_ledger = window.findChild<QToolButton*>("projectLedgerCompactButton");
    auto* recent_psd = window.findChild<QToolButton*>("projectLedgerReopenArchive");
    require(recent_psd && recent_psd->isEnabled() && recent_psd->toolTip().contains("focus-clock.psd"),
            "the recent PSD fallback is available without an F10 archive");
    const QColor marker("#df1974");
    const auto verify_psd_thumbnail = [&](QSize size) {
      QImage sample(size, QImage::Format_RGB32);
      sample.fill(marker);
      QByteArray png;
      QBuffer buffer(&png);
      require(buffer.open(QIODevice::WriteOnly) && sample.save(&buffer, "PNG"), "prepare PSD thumbnail fixture");
      app_settings().setValue("studio/recentF10Path", path);
      app_settings().setValue("studio/recentF10Thumbnail", png);
      window.tool_palette_footer_->refresh_archive();
      const auto pixels = recent_psd->grab().toImage();
      QRect image_bounds;
      for (int y = 0; y < pixels.height(); ++y) {
        for (int x = 0; x < pixels.width(); ++x) {
          if (pixels.pixelColor(x,y) == marker) image_bounds |= QRect(x,y,1,1);
        }
      }
      require(!image_bounds.isEmpty() &&
                  std::abs(image_bounds.width() * size.height() - image_bounds.height() * size.width())
                      <= 2 * std::max(size.width(), size.height()) * pixels.devicePixelRatio(),
              "PSD toolbar draws the full thumbnail at its original aspect ratio");
    };
    auto palette = window.tool_palette_customization();
    palette.two_columns = true;
    window.apply_tool_palette_customization(palette);
    QApplication::processEvents();
    const auto wide_card = recent_psd->size();
    verify_psd_thumbnail({20,60});
    verify_psd_thumbnail({60,20});
    const auto archive_capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    if (!archive_capture.isEmpty()) recent_psd->grab().save(archive_capture + "/recent-psd-double-column.png");
    palette.two_columns = false;
    window.apply_tool_palette_customization(palette);
    QApplication::processEvents();
    verify_psd_thumbnail({60,20});
    verify_psd_thumbnail({20,60});
    if (!archive_capture.isEmpty()) recent_psd->grab().save(archive_capture + "/recent-psd-single-column.png");
    require(compact_ledger && compact_ledger->isVisible() && !fee->isVisible() &&
                recent_psd->width() < wide_card.width() && recent_psd->height() < wide_card.height() &&
                recent_psd->geometry().bottom() < compact_ledger->geometry().top() - 3,
            "single column has a smaller separated preview and a dedicated ledger button");
    compact_ledger->click();
    QApplication::processEvents();
    require(fee->isVisible(),"compact ledger exposes the fee");
    require(fee->fontMetrics().horizontalAdvance(fee->placeholderText())+6 <= fee->width(),
            "the amount hint fits in the toolbar input");
    auto namedOrder=ledger::forDocument(window.document().file_info());
    namedOrder["customer"]=QStringLiteral("小林");
    require(ledger::store(window.document().file_info(),namedOrder),"seed an existing customer name");
    fee->setText(QStringLiteral("300"));
    fee->setModified(true);
    QMetaObject::invokeMethod(fee,"editingFinished");
    auto order=ledger::forDocument(window.document().file_info());
    require(order["customer"].toString()==QStringLiteral("小林") && order["fee"].toInteger()==30000,
            "ledger fields store nickname and agreed fee");
    window.findChild<QWidget*>("projectLedgerPopup")->hide();
    palette.two_columns = true;
    window.apply_tool_palette_customization(palette);
    QApplication::processEvents();
    order["cost"]=3000;
    order["payments"]=QJsonArray{QJsonObject{{"kind","payment"},{"date",today},{"minor",30000},{"currency","CNY"}}};
    require(ledger::store(window.document().file_info(),order),"store actual payment");
    ledger::updateProjectTiming(window.document().file_info(),path,*clock);
    ledger::updateProjectTiming(window.document().file_info(),root+"/source.png",*clock);
    require(ledger::forDocument(window.document().file_info())["project"].toString()==QFileInfo(path).fileName(),
            "the archived PSD name survives subsequent source image timing updates");
    const auto stem=ledger::fileStem("Retouch",order);
    require(stem.contains(QStringLiteral("小林")) && stem.contains("300") && stem.contains("270") &&
            ledger::fileStem(stem,order)==stem,"file rename includes nickname, fee and profit without duplicating");
    require(window.save_document_to_path(path),"save ledger in PSD");
    const auto withLedger=psd::DocumentIo::read_file(path.toStdString());
    const auto xmpLedger=metadata::parse_xmp(*withLedger.file_info().xmp);
    require(xmpLedger && ledger::fromPacket(*xmpLedger)["fee"].toInteger()==30000,"PSD includes order records");
    {
      const auto original = app_settings().value(ledger::kLocalOrders);
      const auto day = QDate::currentDate();
      const auto record = [](QDate when, int cents) {
        return QJsonObject{{"date",when.toString(Qt::ISODate)},{"fee",cents},{"currency","CNY"}};
      };
      QJsonObject fixture{{"one",record(day,4000)},{"two",record(day,1000)},
                          {"lastMonth",record(day.addMonths(-1),7000)}};
      const auto verifyTotals = [&](int daily,int monthly) {
        app_settings().setValue(ledger::kLocalOrders,QJsonDocument(fixture).toJson());
        app_settings().sync();
        std::unique_ptr<QWidget> restarted(ledger::dashboard(nullptr));
        const auto text=restarted->findChild<QToolButton*>("welcomeIncomeToday")->text();
        require(text.contains(ledger::label("今日收入 ","Today's income ")+ledger::money(daily,"CNY")) &&
                text.contains(ledger::label("本月收入 ","This month ")+ledger::money(monthly,"CNY")),
                "order fees supply daily and monthly totals across calendar boundaries");
      };
      verifyTotals(5000,5000);
      fixture.insert("anotherDay",record(day.day()==1?day.addDays(1):day.addDays(-1),2300));
      verifyTotals(5000,7300);
      require(QProcess::execute(QCoreApplication::applicationFilePath(),
                  {QStringLiteral("--read-saved-income"), root}) == 0,
              "new process reads the same daily and monthly income");
      app_settings().setValue(ledger::kLocalOrders,original);
    }
    std::unique_ptr<QWidget> dashboard(ledger::dashboard(nullptr));
    dashboard->show();
    auto* todayButton=dashboard->findChild<QToolButton*>("welcomeIncomeToday");
    auto* table=dashboard->findChild<QTableWidget*>("welcomeIncomeOrders");
    require(todayButton && table && !table->isVisible() && todayButton->text().contains("300"),"welcome initially shows only income summary");
    todayButton->click();
    require(table->isVisible() && table->rowCount()==1,"one day's orders expand without double counting");
    require(table->columnCount()==8 && table->item(0,6)->text().contains(QStringLiteral("¥")) &&
                table->horizontalHeaderItem(7)->text() == ledger::label("文字图层", "Text layers"),
            "ledger lists the editing time, estimated hourly rate and text layer count");
    const auto editCell = [table](int column) -> QLineEdit* {
      table->setCurrentCell(0, column);
      table->scrollToItem(table->item(0, column));
      const auto point = table->visualItemRect(table->item(0, column)).center();
      auto* viewport = table->viewport();
      for (auto eventType : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick}) {
        QMouseEvent event(eventType, point, viewport->mapToGlobal(point), Qt::LeftButton,
                          eventType == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(viewport, &event);
      }
      QApplication::processEvents();
      auto* editor = viewport->findChild<QLineEdit*>("welcomeIncomeCellEditor");
      require(editor && editor->isVisible() && !QApplication::activeModalWidget(),
              "double click opens the editor inside the cell");
      return editor;
    };
    const auto endEdit = [](QLineEdit* editor, Qt::Key key) {
      QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
      QApplication::sendEvent(editor, &event);
      QEventLoop settle;
      QTimer::singleShot(35, &settle, &QEventLoop::quit);
      settle.exec();
    };
    auto* feeEdit = editCell(2);
    require(feeEdit->text() == "300", "fee editor contains numeric text");
    feeEdit->setText(QStringLiteral("345.60"));
    const auto oldRate = table->item(0, 6)->text();
    endEdit(feeEdit, Qt::Key_Return);
    if (table->item(0, 2)->text() != QStringLiteral("¥345.60"))
      std::cerr << "Ledger fee display after Enter: " << table->item(0, 2)->text().toStdString() << std::endl;
    require(table->item(0, 2)->text() == QStringLiteral("¥345.60"), "Enter saves fee and updates its display");
    require(todayButton->text().count(QStringLiteral("345.60"))==2,"editing the fee immediately updates day and month");
    require(table->item(0, 6)->text() != oldRate, "hourly rate updates after fee edit");
    require(table->item(0, 6)->text().contains(QStringLiteral("¥")) &&
                !(table->item(0, 6)->flags() & Qt::ItemIsEditable), "computed hourly rate is read only");
    auto* cancelled = editCell(2);
    cancelled->setText("1.00");
    endEdit(cancelled, Qt::Key_Escape);
    require(table->item(0, 2)->text() == QStringLiteral("¥345.60"), "Escape cancels an inline ledger change");
    auto* invalid = editCell(2);
    invalid->setText(QStringLiteral("error"));
    endEdit(invalid, Qt::Key_Return);
    require(table->item(0, 2)->text() == QStringLiteral("¥345.60") &&
                dashboard->findChild<QLabel*>("welcomeIncomeEditFeedback")->isVisible() &&
                !QApplication::activeModalWidget(), "invalid values stay unchanged with inline feedback");
    auto* countEdit = editCell(7);
    countEdit->setText(QStringLiteral("5"));
    endEdit(countEdit, Qt::Key_Return);
    require(table->item(0, 7)->text() == "5", "manual text layer counts display immediately");
    auto* automatic = editCell(7);
    automatic->clear();
    endEdit(automatic, Qt::Key_Return);
    require(table->item(0, 7)->text() != "5", "clearing returns the text layer row to the automatic count");
    QApplication::processEvents();
    dashboard->resize(1050,240);
    QApplication::processEvents();
    auto* header = table->horizontalHeader();
    require(header->sectionSize(1) < table->width() / 3, "project column stays compact in a wide ledger");
    for (int column = 0; column < table->columnCount(); ++column)
      require(header->sectionResizeMode(column) == QHeaderView::Interactive, "all ledger columns are resizable");
    const auto boundary = [header](int column) {
      return QPoint(header->sectionViewportPosition(column) + header->sectionSize(column) - 1,
                    header->height() / 2);
    };
    auto* grip = header->viewport();
    const auto sendPointer = [grip](QEvent::Type type, const QPoint& point, Qt::MouseButton button,
                                  Qt::MouseButtons buttons) {
      QMouseEvent event(type, point, grip->mapToGlobal(point), button, buttons, Qt::NoModifier);
      QApplication::sendEvent(grip, &event);
    };
    const auto dragColumn = [&](int column) {
      const int width = header->sectionSize(column);
      const auto point = boundary(column);
      sendPointer(QEvent::MouseMove, point, Qt::NoButton, Qt::NoButton);
      require(grip->cursor().shape() == Qt::SplitHCursor || header->cursor().shape() == Qt::SplitHCursor,
              "hovering a ledger boundary shows the resize cursor");
      sendPointer(QEvent::MouseButtonPress, point, Qt::LeftButton, Qt::LeftButton);
      sendPointer(QEvent::MouseMove, point + QPoint(18,0), Qt::NoButton, Qt::LeftButton);
      sendPointer(QEvent::MouseButtonRelease, point + QPoint(18,0), Qt::LeftButton, Qt::NoButton);
      require(header->sectionSize(column) == width + 18,"drag moves the requested column boundary");
    };
    dragColumn(2);
    dragColumn(6);
    const int resizedWidth = header->sectionSize(2);
    todayButton->click();
    todayButton->click();
    require(header->sectionSize(2) == resizedWidth,"refresh preserves the manually adjusted width");
    std::unique_ptr<QWidget> reopened(ledger::dashboard(nullptr));
    require(reopened->findChild<QTableWidget*>("welcomeIncomeOrders")->columnWidth(2) == resizedWidth,
            "a newly opened ledger restores the adjusted width");
    const auto dashboardCapture=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    if (!dashboardCapture.isEmpty()) {
      for (auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(scheme,false);
        QApplication::processEvents();
        sendPointer(QEvent::MouseMove, boundary(2), Qt::NoButton, Qt::NoButton);
        dashboard->grab().save(dashboardCapture + (scheme==ColorSchemePreference::Light
            ? "/ledger-table-light.png" : "/ledger-table-dark.png"));
      }
    }
    dashboard->close();
    window.activateWindow();

    auto* timer=window.findChild<QToolButton*>("studioFocusTimer");
    auto* sounds=window.findChild<QToolButton*>("studioFocusSound");
    auto* play=window.findChild<QToolButton*>("studioFocusPlayback");
    require(timer && sounds && play && play->isVisible() && !play->icon().isNull(),"bottom focus tools include independent playback");
    require(!sounds->icon().isNull() && sounds->toolButtonStyle()==Qt::ToolButtonTextBesideIcon,
            "the ambience shortcut displays its waveform and text");
    app_settings().setValue("focus/radioBookmarks",QVariantMap{{"https://music.163.com/#/playlist?id=100","Saved playlist"}});
    auto* online=window.findChild<QToolButton*>("studioRadioPlayback");
    require(online && online->isVisible() && online->menu(), "online music has its own status bar button");
    QMetaObject::invokeMethod(online->menu(),"aboutToShow");
    require(std::ranges::any_of(online->menu()->actions(), [](auto* action) { return action->text() == "Saved playlist"; }),
            "online music menu shows the saved playlist");
    for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme,false);
      sounds->click();
      QApplication::processEvents();
      auto* panel=window.findChild<QFrame*>("studioFocusPopup");
      require(panel && panel->isVisible() && panel->findChild<QSlider*>(),"sound picker has volume control");
      require(std::ranges::any_of(online->menu()->actions(), [](auto* action) {
        return action->text().contains("冒险岛") || action->text().contains("MapleStory");
      }), "online music menu includes MapleStory");
      auto* wind=panel->findChild<QPushButton*>("focusScene1");
      auto* surf=panel->findChild<QPushButton*>("focusScene2");
      auto* chime=panel->findChild<QPushButton*>("focusScene11");
      require(wind && surf && chime,"ambient track buttons are available");
      wind->click();
#ifdef Q_OS_MACOS
      if (qEnvironmentVariableIsSet("PATCHY_TEST_NATIVE_MIX")) {
        require(play->accessibleName().startsWith("暂停") || play->accessibleName().startsWith("Pause"),
                "choosing a new sound immediately plays the mix");
        play->click();
        require(play->accessibleName().startsWith("播放") || play->accessibleName().startsWith("Play"),
                "the play button pauses the mix");
      }
#endif
      surf->click();
#ifdef Q_OS_MACOS
      if (qEnvironmentVariableIsSet("PATCHY_TEST_NATIVE_MIX"))
        require(play->accessibleName().startsWith("暂停") || play->accessibleName().startsWith("Pause"),
                "choosing another sound resumes a paused mix");
#endif
      require(!chime->isEnabled() && app_settings().value("focus/mix").toList().size()==3,"fourth simultaneous sound is disabled");
      auto* rainVolume=panel->findChild<QSlider*>("focusTrackVolume0");
      auto* windVolume=panel->findChild<QSlider*>("focusTrackVolume1");
      require(rainVolume && windVolume && windVolume->isVisible(),"separate channel controls");
      if (scheme==ColorSchemePreference::Light) {
        require(rainVolume->value()==90 && windVolume->value()==90,"new channels default to 90 percent");
      } else {
        require(rainVolume->value()==54 && windVolume->value()==19,"manual volumes persist");
      }
      rainVolume->setValue(54);
      windVolume->setValue(19);
      require(app_settings().value("focus/trackVolumes/0").toInt()==54 &&
              app_settings().value("focus/trackVolumes/1").toInt()==19,"each track saves its own volume");
      const auto screenshot=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if (!screenshot.isEmpty()) {
        auto* ledgerFields=window.findChild<QWidget*>("projectLedgerFields");
        ledgerFields->grab().save(screenshot + (scheme==ColorSchemePreference::Light
                                    ? "/ledger-light.png" : "/ledger-dark.png"));
        panel->grab().save(screenshot + (scheme==ColorSchemePreference::Light
                                      ? "/focus-sound-light.png" : "/focus-sound-dark.png"));
        window.statusBar()->grab().save(screenshot + (scheme==ColorSchemePreference::Light
                                      ? "/focus-status-light.png" : "/focus-status-dark.png"));
      }
      surf->click();
      wind->click();
      require(chime->isEnabled(),"removing a track re-enables available choices");
      if (play->accessibleName().startsWith("暂停") || play->accessibleName().startsWith("Pause")) play->click();
      panel->close();
      QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    }
    timer->click();
    QApplication::processEvents();
    auto* panel=window.findChild<QFrame*>("studioFocusPopup");
    require(panel && panel->findChildren<QSpinBox*>().size()==2,"timer popup includes both durations");
    const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    if (!capture.isEmpty()) {
      panel->grab().save(capture + "/focus-timer-dark.png");
      ThemeManager::instance().set_preference(ColorSchemePreference::Light,false);
      QApplication::processEvents();
      panel->grab().save(capture + "/focus-timer-light.png");
    }
    auto* primary=panel->findChild<QPushButton*>("studioFocusPrimary");
    auto* stop=panel->findChild<QPushButton*>("studioFocusEnd");
    require(primary && stop,"timer actions");
    primary->click();
    require(timer->text().contains("25:00") && play->isVisible(),"playback stays in the status bar during a focus session");
    primary->click();
    require(primary->text()==QStringLiteral("Resume") || primary->text()==QStringLiteral("继续"),"timer pauses");
    stop->click();
    require(!timer->text().contains("25:00"),"timer stops on command");
    panel->close();
#ifdef Q_OS_MACOS
    if (qEnvironmentVariableIsSet("PATCHY_TEST_NATIVE_RADIO")) {
      play->click();
      const auto pausing = [](QToolButton* button) {
        return button->accessibleName().startsWith("Pause") || button->accessibleName().startsWith("暂停");
      };
      require(pausing(play),"ambience starts before switching to radio");
      online->menu()->actions().front()->trigger();
      require(pausing(online) && !pausing(play),"opening online music pauses the ambient mix");
      play->click();
      require(pausing(play) && !pausing(online),"resuming the ambient mix pauses online music");
      online->click();
      require(pausing(online) && !pausing(play),"resuming online music pauses the ambient mix");
      online->click();
    }
#endif
    auto* originalCanvas = window.canvas_;
    Document second(48,30,PixelFormat::rgba8());
    second.add_pixel_layer("Unsaved", PixelBuffer(48,30,PixelFormat::rgba8()));
    window.add_document_session(std::move(second),"Unsaved");
    auto* currentCanvas = window.canvas_;
    window.tile_float_windows();
    verify_tile_target(window, originalCanvas, currentCanvas);
    auto* tileClose = window.findChild<QToolButton*>("documentTileClose");
    require(tileClose && tileClose->isVisible(), "tiled workspace exposes a close control");
    for (auto* button : window.findChildren<QToolButton*>("tiledDocumentClose"))
      require(button->isVisible() && !button->icon().isNull() && !button->accessibleName().isEmpty(),"each tiled document keeps its close button");
    const auto tiledRenames = window.findChildren<QToolButton*>("tiledDocumentRename");
    require(tiledRenames.size()==2 && std::ranges::all_of(tiledRenames, [](auto* button) {
      return button->isVisible() && !button->icon().isNull();
    }), "each tiled document keeps its rename button");
    tileClose->click();
    require(window.document_tabs_->count() == 2 && window.document_tabs_->widget(0) == originalCanvas &&
            window.document_tabs_->widget(1) == currentCanvas && window.canvas_ == currentCanvas,
            "cancel tiling restores ordinary tabs and keeps both documents open");
    QMainWindow tabWindow;
    tabWindow.resize(700,450);
    tabWindow.setCentralWidget(new QWidget);
    QList<QDockWidget*> dockGroup;
    for (const auto* id : {"studio.testLayers","studio.testChannels","studio.testPaths"}) {
      auto* dock = new QDockWidget(QString::fromLatin1(id),&tabWindow);
      dock->setObjectName(QString::fromLatin1(id));
      auto* panel = new QLabel(QString::fromLatin1(id),dock);
      panel->setMinimumSize(100,100);
      dock->setWidget(panel);
      tabWindow.addDockWidget(Qt::RightDockWidgetArea,dock);
      if (!dockGroup.isEmpty()) tabWindow.tabifyDockWidget(dockGroup.front(),dock);
      dockGroup.append(dock);
    }
    app_settings().setValue("studio/dockTabOrder",QVariantMap{
        {"studio.testChannels,studio.testLayers,studio.testPaths",
          QStringList{"studio.testChannels","studio.testLayers","studio.testPaths"}}});
    new StudioDockColumns(&tabWindow,nullptr,nullptr);
    tabWindow.show();
    dockGroup.back()->raise();
    const auto settle = [] {
      QEventLoop loop;
      QTimer::singleShot(125,&loop,&QEventLoop::quit);
      loop.exec();
    };
    const auto activeTab = [](QDockWidget* dock) {
      auto* tabs = dock->findChild<QTabBar*>("studioTitleTabs");
      return tabs && tabs->isVisible() && !dock->visibleRegion().isEmpty() ? tabs->currentIndex() : -1;
    };
    settle();
    require(activeTab(dockGroup[1])==0,"startup selects the first tab in the saved three-tab order");
    dockGroup.front()->raise();
    settle();
    require(activeTab(dockGroup.front())==1,"switching tabs after startup keeps the user's choice");
    std::cout<<"PASS resizable ledger, tiled workspace exit, independent audio controls, themed popups and PSD edit time"<<std::endl;
  }
  static void check_music_title() {
    QApplication::setStyle(new AppStyle);
    MainWindow owner;
    for (const auto theme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(theme, false);
      QMenu menu(&owner);
      auto* action = new QWidgetAction(&menu);
      auto* player = new QWidget(&menu);
      auto* layout = new QVBoxLayout(player);
      layout->setContentsMargins(10, 6, 10, 8);
      auto* heading = new QLabel(player);
      auto* controls = new QPushButton("Play", player);
      layout->addWidget(heading);
      layout->addWidget(controls);
      action->setDefaultWidget(player);
      update_track_name(heading, action, "BGM");
      menu.addAction(action);
      menu.popup(QPoint(30, 120));
      QApplication::processEvents();
      const int start = menu.height();
      const auto title = QStringLiteral("冒险岛 阿黛尔的誓言——“即便要燃烧我的灵魂，我也一定会救你” ") +
                         QString(64, QLatin1Char('M'));
      update_track_name(heading, action, title);
      QApplication::processEvents();
      require(heading->text().remove(QLatin1Char('\n')) == title && menu.height() > start &&
              heading->geometry().bottom() < controls->y() && player->rect().contains(controls->geometry()) &&
              menu.rect().contains(player->geometry()), "long track names expand the popup and keep controls visible");
      if (const auto dir = qEnvironmentVariable("PATCHY_EXPORT_CAPTURE"); !dir.isEmpty())
        menu.grab().save(dir + "/music-" + QString::number(int(theme)) + ".png");
      update_track_name(heading, action, "BGM");
      QApplication::processEvents();
      require(menu.height() == start, "short track restores menu height");
    }
  }

  static void check_release_workspace_features() {
    QApplication::setStyle(new AppStyle);
    using Gamut=WebExportGamut;
    {
      QMainWindow workspace;
      workspace.setCentralWidget(new QWidget(&workspace));
      workspace.resize(1000,760);
      auto* upper = new QDockWidget("Color", &workspace);
      upper->setObjectName("studio.propertiesDock");
      auto* scroll = new QScrollArea(upper);
      auto* content = new QWidget(scroll);
      auto* contentLayout = new QVBoxLayout(content);
      auto* field = new QLabel("Expandable options",content);
      field->setFixedHeight(120);
      contentLayout->addWidget(field);
      scroll->setWidget(content);
      scroll->setWidgetResizable(true);
      upper->setWidget(scroll);
      auto* lower = new QDockWidget("Actions", &workspace);
      lower->setObjectName("studio.actionsDock");
      lower->setWidget(new QWidget(lower));
      workspace.addDockWidget(Qt::RightDockWidgetArea,upper);
      workspace.splitDockWidget(upper,lower,Qt::Vertical);
      new StudioDockColumns(&workspace,nullptr,nullptr);
      const auto wait = [](int ms) { QEventLoop loop; QTimer::singleShot(ms,&loop,&QEventLoop::quit); loop.exec(); };
      workspace.show();
      wait(220);
      const int start = lower->y();
      int peak = 0;
      QList<int> positions;
      auto* animation = upper->findChild<QVariantAnimation*>("studioInspectorHeightMotion");
      require(animation, "the stacked inspector owns a height transition");
      QObject::connect(animation,&QVariantAnimation::valueChanged,lower,[&](const QVariant&) {
        QTimer::singleShot(0,lower,[&] { positions.append(lower->y()); });
      });
      field->setFixedHeight(240);
      wait(260);
      peak = lower->y();
      require(peak > start + 90 && std::ranges::any_of(positions,[&](int y) { return y>start && y<peak; }),
              "lower panel moves through intermediate heights as the upper panel grows");
      positions.clear();
      field->setFixedHeight(120);
      wait(260);
      require(lower->y() == start && std::ranges::any_of(positions,[&](int y) { return y>start && y<peak; }),
              "lower panel also follows the upper panel as it shrinks");
      for (const auto theme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(theme, false);
        wait(30);
        auto* title = upper->titleBarWidget();
        auto* name = title->findChild<QLabel*>("studioPanelName");
        require(name && name->width() == name->sizeHint().width() && name->width() < title->width()/2,
                "the single panel caption keeps a compact selection outline");
      }
      lower->setMinimumHeight(280);
      workspace.resize(1000, 620);
      wait(220);
      const auto before = workspace.geometry();
      field->setFixedHeight(1400);
      wait(1100);
      require(workspace.geometry() == before && scroll->verticalScrollBar()->maximum() > 0,
              "oversized inspector scrolls without stretching the workspace");
    }
    const QString stamp="2026–12–04 17:16:11";
    const QDate today(2026,12,5);
    require(preserve_assistant_date_parts(stamp,"2026-12-06 21:00:00","时间改成明天晚上9点",today)==
            QStringLiteral("2026–12–06 21:16:11"),"relative hour keeps minutes and seconds");
    require(preserve_assistant_date_parts(stamp,"2026-12-06 18:30:00","日期改成明天下午6点半",today)==
            QStringLiteral("2026–12–06 18:30:11"),"half hour keeps seconds");
    require(preserve_assistant_date_parts(stamp,"2026-12-06 18:30:10","明天下午6点整",today)==
            QStringLiteral("2026–12–06 18:00:00"),"whole hour clears minutes and seconds");
    require(load_web_export_settings().compare==WebExportCompare::Single,"single image is default");
    Document doc(64,40,PixelFormat::rgba8());
    doc.add_pixel_layer("Base",PixelBuffer(64,40,PixelFormat::rgba8()));
    for (auto choice : {Gamut::DisplayP3,Gamut::AdobeRgb}) {
      WebExportSettings settings;
      settings.wide_gamut=choice;
      const auto png=web_export_job(settings,WebExportFormat::Png,{64,40});
      const auto bytes=WebExportPreviewEngine::encode(doc,png,{}).bytes;
      const auto image=QImage::fromData(QByteArray(reinterpret_cast<const char*>(bytes->data()),qsizetype(bytes->size())));
      require(image.colorSpace().isValid() && image.colorSpace()!=QColorSpace(QColorSpace::SRgb),"wide gamut PNG has a wide ICC profile");
      require(web_export_job(settings,WebExportFormat::Gif,{64,40}).wide_gamut==Gamut::Standard,"GIF uses standard color");
    }
    const QVariantMap backup{{"tools/brushSize",57}};
    auto settings=app_settings();
    settings.setValue("hotkeys/example","Alt+F9");
    settings.setValue(pending_backup_key,encode_settings_backup(backup,8));
    apply_pending_settings_backup();
    require(settings.value("tools/brushSize").toInt()==57 &&
            settings.value("hotkeys/example").toString()=="Alt+F9","partial backup leaves shortcuts alone");
    MainWindow window;
    window.show();
    window.add_document_session(std::move(doc),"Workspace test");
    QApplication::processEvents();
    auto* layers=window.findChild<QDockWidget*>("studio.layersDock");
    auto* properties=window.findChild<QDockWidget*>("studio.propertiesDock");
    require(layers && properties && layers->x()<properties->x(),"recommended workspace has two columns");
    window.switch_studio_workspace("photography");
    QApplication::processEvents();
    require(layers->isVisible() && properties->isVisible() && layers->x()==properties->x(),"photography uses one dock column");
    window.switch_studio_workspace("author");
    QApplication::processEvents();
    require(layers->x()<properties->x(),"recommended workspace restored");
    auto* paths=window.findChild<QDockWidget*>("studio.pathsDock");
    window.tabifyDockWidget(layers,paths);
    paths->show();
    layers->raise();
    const auto settleTabs = [] {QEventLoop loop; QTimer::singleShot(120,&loop,&QEventLoop::quit); loop.exec();};
    settleTabs();
    const auto assertTabs = [&window] {
      QTabBar *type=nullptr, *layer=nullptr;
      for (auto* tab : window.findChildren<QTabBar*>("studioTitleTabs")) {
        if (!tab->isVisible() || !window.rect().contains(tab->mapTo(&window,tab->rect().center()))) continue;
        const auto members=tab->property("group").toString();
        if (members.contains("customCharacterDock") && members.contains("studio.colorDock") && tab->count()==3) type=tab;
        if (members.contains("studio.layersDock") && tab->count()==3) layer=tab;
      }
      require(type && layer,"both stacked tab groups are visible");
      const auto typeX=type->mapToGlobal(type->tabRect(0).topLeft()).x();
      const auto layerX=layer->mapToGlobal(layer->tabRect(0).topLeft()).x();
      if (typeX!=layerX) qWarning() << "Dock tab left edges:" << typeX << layerX;
      require(typeX==layerX,"the first tabs share the same left edge");
    };
    assertTabs();
    if (auto* channels = window.findChild<QDockWidget*>("studio.channelsDock")) channels->raise();
    window.resize(window.width()+60,window.height());
    settleTabs();
    assertTabs();
    require(font_brand_search_family(QStringLiteral("加油华为"))=="HarmonyOS Sans" &&
            font_brand_search_family(QStringLiteral("aRE yOu OK"))=="MiSans" &&
            font_brand_search_family(QStringLiteral("iQOO"))=="vivo Sans" &&
            font_brand_search_family(QStringLiteral("ReALmE"))=="OPPO Sans" &&
            font_brand_search_family(QStringLiteral("米粒")).isEmpty(),"aliases ignore case without matching substrings");
    require(font_brand_family_matches(QStringLiteral("OPPOSans 2.0"),QStringLiteral("OPPO Sans")) &&
            font_brand_family_matches(QStringLiteral("vivo Sans SC L3"),QStringLiteral("vivo Sans")),
            "alias search includes installed family name variants");
    window.switch_studio_workspace("graphics");
    QApplication::processEvents();
    QTabBar* layerTabs=nullptr;
    for (auto* tabs : window.findChildren<QTabBar*>("studioTitleTabs")) {
      if (tabs->isVisible() && tabs->count()==3) layerTabs=tabs;
    }
    require(layerTabs && layerTabs->isMovable(),"layer, channel and path tabs are reorderable");
    const QString first=layerTabs->tabText(0);
    layerTabs->moveTab(0,2);
    QApplication::processEvents();
    require(layerTabs->tabText(2)==first,"tab move reorders the three panels");
    require(app_settings().value("studio/dockTabOrder").toMap().value(layerTabs->property("group").toString()).toStringList().size()==3,
            "tab order is saved for the group");
    std::cout<<"PASS workspaces, partial migration, default view, two embedded profiles and date components"<<std::endl;
  }
  static void check_action_row_edits() {
    app_settings().setValue("customActions/library",QVariantMap{{"Fixture",QVariantList{QVariantMap{{"kind","layer"}}}}});
    MainWindow w;
    w.show();
    auto* tree=w.findChild<QTreeWidget*>("studioActionList");
    auto* item=tree->topLevelItem(0);
    require(item,"action present");
    auto context=[&](int col,const QString& label) {
      tree->scrollToItem(item);
      const QPoint where(tree->columnViewportPosition(col)+tree->columnWidth(col)/2,
                         tree->visualItemRect(item).center().y());
      QTimer::singleShot(0,[label] {
        auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
        require(menu,"action context menu");
        for (auto* action:menu->actions()) {
          if(action->text()!=label) continue;
          menu->setActiveAction(action);
          QKeyEvent enter(QEvent::KeyPress,Qt::Key_Return,{});
          QApplication::sendEvent(menu,&enter);
          return;
        }
        menu->close();
      });
      tree->customContextMenuRequested(where);
      QApplication::processEvents();
    };
    context(2,"Blue");
    require(item->data(2,Qt::UserRole).value<QColor>()==QColor("#469beb"),"swatch context menu sets blue");
    context(0,"Rename…");
    auto* editor=tree->findChild<QLineEdit*>();
    require(editor && !QApplication::activeModalWidget(),"rename edits within the row");
    editor->setText("QA inline");
    QKeyEvent enter(QEvent::KeyPress,Qt::Key_Return,{});
    QApplication::sendEvent(editor,&enter);
    QApplication::processEvents();
    require(item->text(0)=="QA inline" && w.recorded_actions_.contains("QA inline") &&
            item->data(2,Qt::UserRole).value<QColor>()==QColor("#469beb"),"inline rename preserves color");
    context(2,"None");
    require(!item->data(2,Qt::UserRole).value<QColor>().isValid(),"swatch can clear color");
    std::cout<<"PASS inline rename and color menu"<<std::endl;
  }
  static void check_font_association_preferences() {
    const QString legacyKey = QStringLiteral("legacy-group");
    const QString legacyFace = QStringLiteral("Saved Font 123");
    set_custom_keyword_fonts({{legacyKey, QStringList{legacyFace}}});
    set_stored_preferences_last_page(QStringLiteral("fonts"));
    MainWindow window;
    window.show();
    std::exception_ptr failure;
    QTimer::singleShot(0, &window, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      try {
        require(dialog, "preferences dialog opens");
        auto* tree = dialog->findChild<QTreeWidget*>("preferencesFontAssociations");
        auto* filter = dialog->findChild<QLineEdit*>("preferencesFontAssociationSearch");
        auto* picker = dialog->findChild<FontPickerCombo*>("preferencesFontAssociationPicker");
        auto* keyword = dialog->findChild<QLineEdit*>("preferencesFontAssociationKeyword");
        auto* add = dialog->findChild<QPushButton*>("preferencesAddFontAssociation");
        auto* remove = dialog->findChild<QPushButton*>("preferencesRemoveFontAssociation");
        require(tree && filter && picker && keyword && add && remove && tree->isVisible(),
                "search, grouped list and installed font picker on the Fonts page");
        require(tree->topLevelItemCount() == static_cast<int>(builtin_font_search_groups().size()) + 1,
                "all built-in groups and saved custom groups are shown");
        const auto group_for = [tree](const QString& title) -> QTreeWidgetItem* {
          for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            auto* group = tree->topLevelItem(i);
            if (group->text(0) == title) return group;
          }
          return nullptr;
        };
        auto* pdd = group_for(QStringLiteral("拼多多"));
        auto* jd = group_for(QStringLiteral("京东"));
        auto* legacy = group_for(legacyKey);
        require(pdd && jd && legacy && !pdd->isExpanded() && !jd->isExpanded() && !legacy->isExpanded(),
                "built-in and custom groups start collapsed");
        filter->setText(QStringLiteral("PDD Sans Std06"));
        require(!pdd->isHidden() && pdd->isExpanded() && jd->isHidden(), "family search reveals its group");
        filter->setText(QStringLiteral("狗东"));
        require(!jd->isHidden() && jd->isExpanded() && pdd->isHidden(), "keyword search finds an alias");
        filter->clear();
        const auto captures = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
        if (!captures.isEmpty()) {
          for (const auto theme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
            ThemeManager::instance().set_preference(theme, false);
            QApplication::processEvents();
            pdd->setExpanded(true);
            tree->setCurrentItem(pdd);
            const auto suffix = theme == ColorSchemePreference::Light ? "light" : "dark";
            require(dialog->grab().save(captures + "/font-associations-" + suffix + ".png"),
                    "render the Fonts page");
          }
        }

        const auto family = picker->row_family();
        require(!family.isEmpty() && QFontDatabase::hasFamily(family), "picker starts with an installed family");
        picker->showPopup();
        auto* popup = picker->findChild<QWidget*>(QString::fromLatin1(kFontPickerPopupObjectName));
        require(popup, "shared font picker opens its searchable popup");
        auto* search = popup->findChild<QLineEdit*>("textFontPickerSearchEdit");
        auto* list = popup->findChild<QListView*>("textFontPickerList");
        require(search && list, "installed families can be searched");
        search->setText(family);
        QApplication::processEvents();
        const auto first = list->model()->index(0, 0);
        require(first.isValid() && list->model()->rowCount() < picker->count(),
                "the picker narrows its installed-font results");
        picker->hidePopup();
        keyword->setText(QStringLiteral("pdd"));
        add->click();
        pdd = group_for(QStringLiteral("拼多多"));
        require(pdd, "adding via an alias retains the existing App group");
        for (int i = 0; i < pdd->childCount(); ++i) {
          auto* item = pdd->child(i);
          if (item->text(0) == QStringLiteral("pdd")) {
            tree->setCurrentItem(item);
            break;
          }
        }
        require(remove->isEnabled(), "the custom association is removable from the group");
        remove->click();
        keyword->setText(QStringLiteral("new-group"));
        add->click();
        dialog->accept();
      } catch (...) {
        failure = std::current_exception();
        if (dialog) dialog->reject();
      }
    });
    window.show_preferences();
    if (failure) std::rethrow_exception(failure);
    const auto saved = custom_keyword_fonts();
    require(saved.value(legacyKey).toStringList() == QStringList{legacyFace} &&
                saved.contains(QStringLiteral("new-group")) && !saved.contains(QStringLiteral("pdd")),
            "saving preserves previous associations and applies add and remove");
    std::cout << "PASS font associations, alias filtering, installed font search and persistence" << std::endl;
  }

  static void check_feathered_mask(const QString& path = {}) {
    const bool fixture = !path.isEmpty();
    Document doc = fixture ? psd::DocumentIo::read_file(path.toStdString())
                           : Document(640, 480, PixelFormat::rgba8());
    if (!fixture) {
      QImage pixels(640, 480, QImage::Format_RGBA8888);
      pixels.fill(Qt::white);
      doc.add_pixel_layer("Backdrop", pixels_from_image_native(pixels));
      pixels.fill(Qt::blue);
      doc.add_pixel_layer("Ink", pixels_from_image_native(pixels));
    }
    require(!doc.layers().empty(), "document has a layer to paint");
    const auto center = fixture ? QPoint(993, 2019) : QPoint(320, 240);
    auto id = doc.layers().back().id();
    MainWindow w;
    w.add_document_session(std::move(doc), QStringLiteral("Feathered mask"));
    if (!fixture) {
      require(w.convert_layers_to_smart_object({id}), "convert the blue layer to a smart object");
      id = *w.document().active_layer_id();
      LayerMask mask;
      mask.bounds = Rect{-16, -16, 400, 528};
      mask.pixels = PixelBuffer(mask.bounds.width, mask.bounds.height, PixelFormat::gray8());
      mask.pixels.clear(255);
      mask.feather = 30.0;
      auto* layer = w.document().find_layer(id);
      require(layer && layer_is_smart_object(*layer), "brush target is a smart object");
      layer->set_mask(std::move(mask));
      w.canvas_->document_changed();
    }
    require(std::as_const(w.document()).find_layer(id)->mask().has_value(), "top layer has its pixel mask");
    w.show();
    QApplication::processEvents();
    w.select_layers_in_layer_list({id}, id);
    w.activate_tool(CanvasTool::Brush);
    auto* canvas = w.canvas_;
    canvas->fit_to_view();
    w.refresh_layer_list();
    auto* row = w.layer_list_->itemWidget(w.layer_list_->currentItem());
    auto* thumbnail = row ? row->findChild<QLabel*>("layerMaskThumbnail") : nullptr;
    require(thumbnail, "selected layer has a mask thumbnail to target");
    for (int i = 0; i < 2; ++i) {
      const auto pos = thumbnail->rect().center();
      for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
        QMouseEvent click(type, pos, thumbnail->mapToGlobal(pos), Qt::LeftButton,
                          type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(thumbnail, &click);
      }
      require(canvas->layer_edit_target() == CanvasWidget::LayerEditTarget::Mask,
              "each click on the same thumbnail keeps the mask selected");
    }
    canvas->set_primary_color(Qt::black);
    canvas->set_brush_size(105);
    canvas->set_brush_softness(0);
    canvas->set_brush_opacity(100);
    canvas->set_brush_flow(100);
    QApplication::processEvents();
    canvas->set_brush_size(31);
    double worst_landing_error = 0.0;
    for (const auto [zoom, angle] : {std::pair{0.41, 0.0}, std::pair{0.76, 25.0}}) {
      canvas->set_view_rotation(angle);
      canvas->center_view_on_document_point(QPointF(center), zoom);
      canvas->set_layer_edit_target(CanvasWidget::LayerEditTarget::Mask);
      const QPointF expected = QPointF(center) + QPointF(-0.40, 0.36);
      const auto at = canvas->widget_position_f(expected + QPointF(0.5, 0.5));
      QMouseEvent press(QEvent::MouseButtonPress, at, canvas->mapToGlobal(at),
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(canvas, &press);
      const auto& mask = *std::as_const(w.document()).find_layer(id)->mask();
      double mass = 0;
      QPointF center_of_coverage;
      for (int y = center.y() - 17; y <= center.y() + 17; ++y) {
        for (int x = center.x() - 17; x <= center.x() + 17; ++x) {
          const int weight = 255 - *mask.pixels.pixel(x - mask.bounds.x, y - mask.bounds.y);
          center_of_coverage += QPointF(x, y) * weight;
          mass += weight;
        }
      }
      require(mass > 0, "mask press covers the pointer location");
      const auto error = QLineF(center_of_coverage / mass, expected).length();
      worst_landing_error = std::max(worst_landing_error, error);
      require(error < 0.20, "mask press coverage is centered under the pointer at fractional zoom and rotation");
      QMouseEvent release(QEvent::MouseButtonRelease, at, canvas->mapToGlobal(at),
                          Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(canvas, &release);
      w.undo();
    }
    std::cout << "mask landing error <= " << worst_landing_error << " document px" << std::endl;
    canvas->set_view_rotation(0.0);
    canvas->fit_to_view();
    canvas->set_layer_edit_target(CanvasWidget::LayerEditTarget::Mask);
    canvas->set_brush_size(105);
    QApplication::processEvents();
    QElapsedTimer settle_timer;
    settle_timer.start();
    while (canvas->current_composite().isNull() && settle_timer.elapsed() < 3000) {
      QEventLoop wait;
      QTimer::singleShot(15, &wait, &QEventLoop::quit);
      wait.exec();
      canvas->repaint();
    }
    require(!canvas->current_composite().isNull(), "the document composite is ready after undo");
    const auto mask_value = [&] {
      const auto& mask = *std::as_const(w.document()).find_layer(id)->mask();
      return *mask.pixels.pixel(center.x() - mask.bounds.x, center.y() - mask.bounds.y);
    };
    const auto pixel = [&] { return canvas->current_composite().pixelColor(center); };
    const auto before = pixel();
    const auto before_mask = mask_value();
    const auto send = [&](QEvent::Type type, QPoint pos) {
      const auto at = canvas->widget_position_for_document_point(pos);
      QMouseEvent event(type, at, canvas->mapToGlobal(at),
                        type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                        type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
      QElapsedTimer timer;
      timer.start();
      QApplication::sendEvent(canvas, &event);
      canvas->repaint();
      return timer.nsecsElapsed() / 1e6;
    };
    const auto press = send(QEvent::MouseButtonPress, center);
    const auto after_press = pixel();
    std::cout << "press " << press << " ms, raw " << static_cast<int>(before_mask) << " -> "
              << static_cast<int>(mask_value()) << ", preview "
              << before.name(QColor::HexArgb).toStdString() << " -> "
              << after_press.name(QColor::HexArgb).toStdString() << std::endl;
    require(after_press.isValid() && after_press != before, "a single dab updates the feathered preview");
    std::vector<double> moves;
    for (int step = 1; step <= 28; ++step) {
      moves.push_back(send(QEvent::MouseMove, center + QPoint(step * 6, 0)));
    }
    send(QEvent::MouseButtonRelease, center + QPoint(168, 0));
    std::sort(moves.begin(), moves.end());
    std::cout << "move median " << moves[moves.size() / 2] << " ms, p95 " << moves[26] << " ms" << std::endl;
    require(mask_value() < before_mask, "black brush must write the targeted raster mask");
    require(pixel() != before, "the composite updates after painting on the feathered mask");
    if (!fixture) {
      const auto& mask = *std::as_const(w.document()).find_layer(id)->mask();
      require(mask.bounds.x == -16 && mask.bounds.y == -16 && mask.bounds.width > 400,
              "mask growth preserves bounds beyond the canvas");
    }
    w.undo();
    require(mask_value() == before_mask, "undo restores the original feathered mask");
  }

  static void check_panel_footers() {
    qputenv("OPENAI_API_KEY", "patchy-fixture-no-network");
    app_settings().setValue("studio/dealerFlipTutorialSeen", true);
    MainWindow window;
    window.show();
    Document doc(240, 160, PixelFormat::rgba8());
    doc.add_pixel_layer("Base", PixelBuffer(240, 160, PixelFormat::rgba8()));
    window.add_document_session(std::move(doc), "Demo");
    show_ocr_clipboard(&window, {}, "Demo", window.canvas_);
    auto* dock = window.findChild<QDockWidget*>("studio.bigBangDock");
    QApplication::processEvents();
    OpenAiImagesDialog panel(&window, &window, true);
    panel.show_operation(OpenAiImagesDialog::EditTab);
    panel.show();
    QApplication::processEvents();
    panel.open_dealer();
    QApplication::processEvents();
    auto* board = panel.findChild<QDialog*>("studioDealer");
    require(dock, "Big Bang dock exists");
    require(board, "Dealer board exists");
    const auto dir = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme, false);
      QApplication::processEvents();
      for (QWidget* widget : std::array<QWidget*, 2>{dock, board}) {
        for (auto* label : widget->findChildren<QLabel*>())
          require(!label->text().contains("SmartisanOS", Qt::CaseInsensitive), "no panel attribution");
        if (!dir.isEmpty())
          require(widget->grab().save(dir + "/" + widget->objectName() +
                       (scheme == ColorSchemePreference::Light ? "-light.png" : "-dark.png")), "capture panel");
      }
    }
    board->reject();
  }

  static void check_visual_workspace() {
    auto& manager = ThemeManager::instance();
    const auto output = qEnvironmentVariable("PATCHY_VISUAL_DIR");
    const auto pause = [] {
      QEventLoop wait;
      QTimer::singleShot(300,&wait,&QEventLoop::quit);
      wait.exec();
    };
    app_settings().setValue("studio/editorAiHintSeen", true);
    app_settings().setValue("studio/oneStepOpen", true);
    app_settings().setValue("studio/oneStepThumbnailMode", 3);
    LocalizationManager::instance().set_language("zh_CN", false);
    MainWindow w;
    w.resize(1830, 1040);
    w.show();
    if (QGuiApplication::platformName()=="offscreen") QCursor::setPos(w.mapToGlobal(QPoint(670,440)));
    pause();
    manager.load_saved_preference();
    require(!manager.active_custom_theme_id(), "fresh workspace uses classic theme");
    auto* create = w.findChild<QPushButton*>("startPanelNewButton");
    require(create, "welcome new button");
    for (auto file : {"obsidian-gold", "moonlight-violet"}) {
      const auto id = QStringLiteral("bundled:") + file + ".patchytheme";
      const auto loaded = load_theme_by_id(id);
      require(bool(loaded.theme), "optional theme");
      manager.set_custom_theme(id, *loaded.theme, false);
      pause();
      if (!output.isEmpty()) create->grab().save(output + "/" + file + "-new.png");
      if (active_color_scheme() == ColorScheme::Light)
        require(create->palette().color(QPalette::ButtonText) == QColor(Qt::white), "white New caption");
    }
    manager.set_preference(ColorSchemePreference::Dark, false);
    for (int i = 0; i < 18; ++i) {
      QImage photo(qEnvironmentVariable("PATCHY_VISUAL_PHOTOS") + "/" + QString::number(i) + ".jpg");
      if (photo.isNull()) {
        photo = QImage(900,600,QImage::Format_RGBA8888);
        photo.fill(QColor::fromHsv(20*i,170,195));
      }
      photo = photo.scaled(1280,850,Qt::KeepAspectRatio,Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBA8888);
      Document doc(photo.width(),photo.height(),PixelFormat::rgba8());
      doc.add_pixel_layer("背景",pixels_from_image_native(photo));
      if (i==17) {
        for (auto name:{"光影","夏日调色","高光","环境","色彩","曲线","细节"})
          doc.add_pixel_layer(name,pixels_from_image_native(photo));
      }
      w.add_document_session(std::move(doc), i==17 ? QStringLiteral("夏日公路.psd") :
          QStringLiteral("旅行 %1.psd").arg(i+1));
    }
    pause();
    auto* strip = w.findChild<QListWidget*>("studioOneStepProjects");
    auto* cycle = strip ? strip->findChild<QToolButton*>("oneStepCycleLayout") : nullptr;
    auto* pages = w.document_tabs_->findChild<QStackedWidget*>("qt_tabwidget_stackedwidget");
    require(strip && cycle && pages, "OneStep controls");
    const auto check = [&](int mode) {
      require(strip->property("thumbnailMode").toInt() == mode, "cycle mode");
      const bool bottom = mode>=4;
      require(strip->flow()==(mode>=3 ? QListView::LeftToRight : QListView::TopToBottom), "flow");
      require(strip->isWrapping()==(mode==3),"wrapping");
      const auto inset = pages->contentsMargins();
      require(bottom ? (inset.bottom() == strip->height() && inset.left()==0)
                     : (inset.left()==strip->width() && inset.bottom()==0), "canvas inset follows OneStep");
      require(!strip->viewport()->geometry().intersects(cycle->geometry()),"separate switch");
      if (bottom) {
        require(strip->count()==18 && strip->visualItemRect(strip->item(0)).top()==
                strip->visualItemRect(strip->item(17)).top(),"one row only");
        require(strip->horizontalScrollBar()->maximum()>0 && strip->verticalScrollBar()->maximum()==0,"horizontal overflow");
        require(strip->visualItemRect(strip->item(0)).height()<=strip->viewport()->height(), "filmstrip fits");
      }
    };
    auto capture = [&](QString name) {
      w.canvas_->fit_to_view();
      pause();
      if (!output.isEmpty()) w.grab().save(output+"/"+name+".png");
    };
    manager.set_preference(ColorSchemePreference::FollowSystem,true);
    manager.set_system_color_scheme_for_testing(Qt::ColorScheme::Dark);
    require(theme().accent == dark_palette().accent,"classic dark system");
    auto dock=[&](int side){
      QTimer::singleShot(0,strip,[side]{
        auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if(!menu)return;
        auto* location=menu->actions().front()->menu();
        if(location && location->actions().size()==3)location->actions()[side]->trigger();
        menu->close();
      });
      strip->customContextMenuRequested(QPoint(4,4));
      pause();
    };
    cycle->click();pause();check(0);
    dock(1);
    require(pages->contentsMargins().right()==strip->width() && pages->contentsMargins().left()==0,"right dock reserves right inset");
    capture("right-dark");
    dock(2);
    capture("classic-dark");
    check(4);
    manager.set_system_color_scheme_for_testing(Qt::ColorScheme::Light);
    require(theme().accent == light_palette().accent,"classic light system");
    pause();
    check(4);
    cycle->click();pause();check(5);
    cycle->click();pause();check(4);
    dock(0);check(0);
    capture("classic-light");
    cycle->click();pause();check(2);
    cycle->click();pause();check(3);
    cycle->click();pause();check(0);
    dock(2);check(4);
    auto* toggle=w.findChild<QToolButton*>("studioOneStep");
    toggle->click();pause();
    require(!strip->isVisible() && pages->contentsMargins().bottom()==0, "close filmstrip");
    toggle->click();pause();check(4);
    manager.set_preference(ColorSchemePreference::Light,true);
    require(theme().accent!=QColor("#703aff"), "classic light");
    auto* quick = w.findChild<QToolButton*>("studioQuickExport");
    require(quick && theme().text_on_accent_bright == QColor(Qt::white), "light export ink");
    for (const auto& file : {"obsidian-gold", "moonlight-violet"}) {
      auto id = QStringLiteral("bundled:")+file+".patchytheme";
      auto loaded = load_theme_by_id(id);
      require(loaded.theme && loaded.warnings.empty(),"bundled palette valid");
      manager.set_custom_theme(id,*loaded.theme,true);
      manager.set_preference(ColorSchemePreference::Dark,false);
      manager.load_saved_preference();
      require(manager.active_custom_theme_id()==id,"theme restored");
      capture(QString::fromLatin1(file));
      check(4);
    }
    std::cout << "PASS visual workspace" << std::endl;
  }

  static void check_one_step_and_phrases() {
    {
      app_settings().remove("studio/oneStepThumbnailMode");
      app_settings().remove("studio/oneStepOpen");
      app_settings().remove("studio/featureIconsOnly");
      MainWindow probe;
      probe.resize(1850, 900);
      probe.show();
      QApplication::processEvents();
      auto* toggle=probe.findChild<QToolButton*>("studioOneStep");
      auto* probeList=probe.findChild<QListWidget*>("studioOneStepProjects");
      require(toggle && toggle->isChecked() && probeList && probeList->isVisible() &&
              probeList->property("thumbnailMode").toInt()==0,
              "fresh configuration shows OneStep in the large single column layout");
      require(toggle->toolButtonStyle()==Qt::ToolButtonTextBesideIcon,
              "fresh configuration shows feature names");
      std::unique_ptr<QMenu> panelMenu(probe.createPopupMenu());
      require(!panelMenu->actions().front()->isChecked(), "icons-only is optional");
      panelMenu->actions().front()->setChecked(true);
    }
    {
      app_settings().setValue("studio/oneStepThumbnailMode",1);
      app_settings().remove("studio/oneStepOpen");
      MainWindow probe;
      probe.show();
      auto* toggle=probe.findChild<QToolButton*>("studioOneStep");
      QApplication::processEvents();
      auto* probeList=probe.findChild<QListWidget*>("studioOneStepProjects");
      require(toggle && toggle->isChecked() && probeList && probeList->property("thumbnailMode").toInt()==2,
              "retired two-column preference migrates to small single column");
      require(toggle->toolButtonStyle()==Qt::ToolButtonIconOnly,
              "a saved icons-only preference is restored");
      toggle->click();
    }
    app_settings().remove("studio/oneStepThumbnailMode");
    app_settings().remove("studio/featureIconsOnly");
    for (bool expected : {false,true,false}) {
      MainWindow w;
      w.show();
      Document doc(160,80,PixelFormat::rgba8());
      doc.add_pixel_layer("Base",PixelBuffer(160,80,PixelFormat::rgba8()));
      w.add_document_session(std::move(doc),"Workspace");
      Document portrait(120,260,PixelFormat::rgba8());
      QImage sample(120,260,QImage::Format_RGBA8888);
      sample.fill(QColor(74,118,176));
      portrait.add_pixel_layer("Sample",pixels_from_image_native(sample));
      w.add_document_session(std::move(portrait),"Portrait project.psd");
      QEventLoop wait;
      QTimer::singleShot(240,&wait,&QEventLoop::quit);
      wait.exec();
      auto* toggle=w.findChild<QToolButton*>("studioOneStep");
      require(toggle && toggle->isChecked()==expected,"OneStep restores last explicit choice");
      if (expected) {
        auto* list=w.findChild<QListWidget*>("studioOneStepProjects");
        require(list && !list->findChild<QLabel*>("oneStepCredit"), "no sidebar attribution label");
        require(list->count()==2, "two projects for thumbnail layout switching");
        const int regularWidth=list->width();
        for (int n=0; n<16; ++n) {
          Document extra(32,32,PixelFormat::rgba8());
          extra.add_pixel_layer("Base",PixelBuffer(32,32,PixelFormat::rgba8()));
          w.add_document_session(std::move(extra),QString("Sidebar %1.psd").arg(n));
        }
        const auto check_switch=[&] {
          auto* cycle=list->findChild<QToolButton*>("oneStepCycleLayout");
          auto* bar=list->verticalScrollBar();
          require(cycle && bar->isVisible() && bar->maximum()>0,"OneStep has a scrollable project list");
          require(cycle->geometry().right() < bar->mapTo(list,QPoint()).x() &&
                  list->childAt(cycle->geometry().topRight())==cycle,
                  "OneStep view switch remains fully clickable beside scrollbar");
        };
        const auto settle=[&] {
          QEventLoop wait;
          QTimer::singleShot(240,&wait,&QEventLoop::quit);
          wait.exec();
        };
        for (int slot : {0,1,2,0,2,1}) {
          const int mode=slot==0 ? 0 : slot==1 ? 2 : 3;
          bool chosen=false;
          QTimer::singleShot(0,list,[&] {
            auto* popup=qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (!popup) return;
            auto* layouts=popup->actions().at(1)->menu();
            if (layouts && layouts->actions().size()==5) {
              layouts->actions()[slot]->trigger();
              chosen=true;
            }
            popup->close();
          });
          list->customContextMenuRequested(QPoint(5,5));
          QApplication::processEvents();
          require(chosen && list->property("thumbnailMode").toInt()==mode &&
                  app_settings().value("studio/oneStepThumbnailMode").toInt()==mode,
                  "thumbnail right-click selection and saved mode agree");
          settle();
          check_switch();
          require((mode==2)==(list->width()<regularWidth), "small single column is narrow");
          require((mode!=3 || list->width()>regularWidth) && list->isWrapping()==(mode==3) &&
                  list->flow()==(mode==3 ? QListView::LeftToRight : QListView::TopToBottom),
                  "only the large two-column layout wraps left to right");
          auto* close = list->findChild<QToolButton*>("oneStepClose");
          require(close && close->isVisible() && close->y() > list->viewport()->geometry().bottom(),
                  "close button stays below the scroll area");
          require(list->height() - close->geometry().bottom() <= 10, "no empty credit row below close");
          const auto labels = list->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly);
          const auto title = std::find_if(labels.begin(), labels.end(),
                                          [](const QLabel* label){ return label->text() == QObject::tr("OneStep"); });
          require(title != labels.end() && (*title)->fontMetrics().horizontalAdvance((*title)->text()) <= (*title)->width(),
                  "OneStep title fits the selected sidebar width");
        }
        std::unique_ptr<QMenu> panelMenu(w.createPopupMenu());
        require(panelMenu->actions().front()->text() == (LocalizationManager::instance().current_language().startsWith("zh")
                    ? QStringLiteral("仅显示图标") : QStringLiteral("Show icons only")) &&
                panelMenu->actions().front()->isCheckable(), "icons-only toggle comes first");
        auto* options = w.findChild<QToolBar*>("Options");
        auto badges = options->findChildren<QLabel*>("studioExportShortcut");
        require(badges.size() == 3, "three export toolbar buttons");
        for (auto* badge : badges) {
          auto* button = badge->parentWidget();
          const auto center = button->rect().center();
          QContextMenuEvent context(QContextMenuEvent::Mouse, center, button->mapToGlobal(center));
          QApplication::sendEvent(button, &context);
          auto* popup = qobject_cast<QMenu*>(QApplication::activePopupWidget());
          require(popup && popup->objectName() == "toolbarPanelMenu", "right-click on each export button opens the shared menu");
          popup->close();
        }
        for (const auto theme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
          ThemeManager::instance().set_preference(theme, false);
          QApplication::processEvents();
          check_switch();
          for (const bool compact : {true, false, true}) {
            panelMenu->actions().front()->setChecked(compact);
            QApplication::processEvents();
            for (auto* badge : badges) {
              auto* caption = badge->parentWidget()->layout()->itemAt(1)->widget();
              require(caption->isHidden() == compact, "export captions share feature display mode");
              require(badge->isHidden() == badge->text().isEmpty(), "shortcut remains visible in both modes");
            }
          }
          const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
          if (!out.isEmpty()) {
            const auto scheme = theme == ColorSchemePreference::Light ? "light" : "dark";
            options->grab().save(out + "/export-toolbar-" + scheme + ".png");
            list->grab().save(out + "/one-step-" + scheme + ".png");
          }
        }
        auto* reference = w.findChild<QWidget*>("studioPinDropZone");
        auto* studio = w.findChild<QWidget*>("studioImageGeneration");
        require(reference && studio && reference->width() >= 64 &&
                reference->mapTo(&w, QPoint()).x() < studio->mapTo(&w, QPoint()).x(),
                "wide pin drop area precedes image tools");
        w.browsing_home_ = true;
        w.update_start_panel_visibility();
        QApplication::processEvents();
        require(w.document_tabs_->tabBar()->isHidden() && list->y() == 0, "home hides document title above OneStep");
        w.browsing_home_ = false;
        w.update_start_panel_visibility();
        QApplication::processEvents();
        require(w.document_tabs_->tabBar()->isVisible() && list->y() > 0, "editor restores document tab above OneStep");
        const auto capture=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
        if (!capture.isEmpty()) list->grab().save(capture + "/one-step-portrait.png");
      }
      if (expected) w.findChild<QToolButton*>("oneStepClose")->click(); else toggle->click();
      require(app_settings().value("studio/oneStepOpen").toBool()==!expected,"OneStep saves both states");
      show_ocr_clipboard(&w,{},"Workspace",w.canvas_);
      auto* dock=w.findChild<QDockWidget*>("studio.bigBangDock");
      auto* status=dock->findChild<QLabel*>("bigBangStatus");
      for(auto name:{"documentPhraseShelf","globalPhraseShelf"}) {
        auto* shelf=dock->findChild<QWidget*>(name);
        auto* entry=shelf->findChild<QLineEdit*>();
        entry->setText(name);
        QMetaObject::invokeMethod(entry,"returnPressed");
        status->clear();
        for(auto* chip:shelf->findChildren<QPushButton*>())
          if(chip->toolTip()==name && !chip->isHidden()) chip->click();
        require(status->text()==QObject::tr("Copied to clipboard") && QApplication::clipboard()->text()==name,
                "phrase click copies full text and confirms at top");
      }
    }
    std::cout<<"PASS OneStep reopen, footer geometry and both phrase shelves"<<std::endl;
  }
  static void check_assistant_themes(){
    MainWindow w;w.resize(1250,800);w.show();
    Document doc(160,80,PixelFormat::rgba8());
    doc.add_pixel_layer("Base",PixelBuffer(160,80,PixelFormat::rgba8()));
    w.add_document_session(std::move(doc),"Selection test");
    auto* surface=w.canvas_;
    auto* toolbar=surface->findChild<QWidget*>("openAiSelectionBar");
    auto* fill=toolbar->findChild<QPushButton*>("openAiSelectionFill");
    surface->select_all();
    const auto settle=[] {QEventLoop loop; QTimer::singleShot(90,&loop,&QEventLoop::quit);loop.exec();};
    for(auto tool:{CanvasTool::Marquee,CanvasTool::SelectionBrush,CanvasTool::ObjectSelect}){
      surface->set_tool(tool);surface->update();settle();
      require(fill->isVisible(),"selection tools expose fill actions");
    }
    auto* pin=toolbar->findChild<QToolButton*>("selectionBarPin");
    if(!pin->isChecked())pin->click();
    for(auto mode:{ColorSchemePreference::Light,ColorSchemePreference::Dark}){
      ThemeManager::instance().set_preference(mode,false);settle();
      const auto out=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if(!out.isEmpty())toolbar->grab().save(out+(mode==ColorSchemePreference::Light?"/selection-mist-light.png":"/selection-mist-dark.png"));
    }
    for(auto tool:{CanvasTool::Text,CanvasTool::Move,CanvasTool::Brush}){
      surface->set_tool(tool);surface->update();settle();
      require(!fill->isVisible(),"other tools hide pinned selection actions");
    }
    auto* chipButton=surface->findChild<QPushButton*>("canvasAssistantLaunch");
    chipButton->click();
    settle(); settle();
    const auto assertAssistantBounds = [surface] {
      const auto bounds = surface->view_content_rect();
      for (const auto* name : {"assistantComposer", "canvasAssistantLaunch"}) {
        auto* control = surface->findChild<QWidget*>(name);
        require(control && control->isVisible() && bounds.contains(QRectF(control->geometry())),
                "canvas assistant controls stay inside the artwork viewport");
      }
    };
    surface->set_rulers_visible(false);
    settle();
    assertAssistantBounds();
    auto* inputSurface = surface->findChild<QWidget*>("assistantComposer");
    auto* prompt = inputSurface->findChild<QPlainTextEdit*>();
    require(prompt, "canvas assistant prompt");
    const int compactHeight = inputSurface->height();
    prompt->setPlainText(QStringLiteral("第一行\nSecond line\nThird line\nFourth line"));
    settle();
    require(inputSurface->height() > compactHeight, "multi-line prompt grows the assistant");
    prompt->clear();
    settle();
    require(inputSurface->height() == compactHeight, "clearing the prompt restores the compact height");
    const int unruledTop = inputSurface->y();
    surface->set_rulers_visible(true);
    settle();
    assertAssistantBounds();
    require(surface->findChild<QWidget*>("assistantComposer")->y() > unruledTop,
            "showing rulers immediately moves all canvas assistant controls down");
    const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme, false);
      settle();
      for (const auto* name : {"canvasAssistantAddReference", "canvasAssistantMicrophone"}) {
        auto* button = surface->findChild<QAbstractButton*>(name);
        require(button && !button->icon().pixmap(QSize(36,36), 3.0).isNull(),
                "canvas assistant glyph renders at high pixel density");
      }
      auto* chip = surface->findChild<QWidget*>("assistantComposer");
      const auto bounds = chip->geometry();
      const auto shown = surface->grab(bounds);
      chip->hide();
      const auto bare = surface->grab(bounds);
      chip->show();
      const auto withChip = shown.toImage();
      const auto withoutChip = bare.toImage();
      for (const QPoint point : {QPoint(1,1),QPoint(withChip.width()-2,1),
                                 QPoint(1,withChip.height()-2),QPoint(withChip.width()-2,withChip.height()-2)}) {
        require(withChip.pixel(point)==withoutChip.pixel(point),"glass composer corners show the underlying canvas");
      }
      if (!out.isEmpty()) surface->grab(QRect(0,0,surface->width(),100)).save(
          out + (scheme == ColorSchemePreference::Light ? "/assistant-ruler-light.png" : "/assistant-ruler-dark.png"));
    }
    auto* launcher = surface->findChild<QPushButton*>("canvasAssistantLaunch");
    auto* panel = surface->findChild<QDialog*>("canvasAssistantPanel");
    require(launcher && panel, "assistant launcher and window");
    const auto screen = w.screen()->availableGeometry();
    w.move(screen.topLeft());
    settle();
    launcher->click();
    settle();
    const QRect chip(launcher->mapToGlobal(QPoint()), launcher->size());
    require(panel->isVisible() && screen.contains(panel->frameGeometry()),
            "assistant opens inside the usable space on the launcher screen");
    require(panel->frameGeometry().top() > chip.bottom() &&
            panel->frameGeometry().left() <= chip.left() && panel->frameGeometry().right() >= chip.left(),
            "assistant opens immediately below its button");
    for (auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme, false);
      settle();
      if (!out.isEmpty()) panel->grab().save(out + (scheme == ColorSchemePreference::Light ?
          "/assistant-popup-light.png" : "/assistant-popup-dark.png"));
    }
    panel->close();
    w.move(screen.topLeft() + QPoint(0, screen.height() - 160));
    settle();
    launcher->click();
    settle();
    require(panel->isVisible() && screen.contains(panel->frameGeometry()),
            "reopening after moving the launcher keeps the frame within the screen edge");
    panel->close();
    w.move(screen.topLeft());
    surface->set_tool(CanvasTool::Text);
    w.add_text_at({12,24});
    auto* inlineText=surface->findChild<QTextEdit*>("inlineTextEditor");
    require(inlineText,"text editor opens");
    inlineText->insertPlainText("Patchy");
    w.commit_active_text_editor();
    settle();
    require(toolbar->isVisible() && toolbar->findChild<QComboBox*>("floatingTextFace")->isVisible() && !fill->isVisible(),
            "text toolbar shows typography without selection actions");
    auto* font=w.text_font_combo_;
    w.activateWindow();
    font->lineEdit()->setFocus();
    settle();
    require(font->lineEdit()->hasFocus(), "font name field takes keyboard focus");
    font->lineEdit()->selectAll();
    QKeyEvent backspace(QEvent::KeyPress,Qt::Key_Backspace,Qt::NoModifier);
    QApplication::sendEvent(font->lineEdit(),&backspace);
    settle();
    require(font->lineEdit()->text().isEmpty(),"font field stays empty after deleting the name");
    const auto chosenRow=std::max(0,font->currentIndex()+1)%font->count();
    const auto chosenName=font->itemText(chosenRow);
    font->lineEdit()->insert(chosenName);
    QKeyEvent enter(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);
    QApplication::sendEvent(font->lineEdit(),&enter);
    settle();
    require(font->currentFont().family()==chosenName,"an installed font can be picked by typing and pressing Enter");
    const auto capture=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    if(!capture.isEmpty())toolbar->grab().save(capture+"/text-mist-dark.png");
    w.activate_tool(CanvasTool::Move);
    auto* snap = w.findChild<QToolButton*>("moveSnapCheck");
    auto* nest = w.findChild<QToolButton*>("artboardAutoNestCheck");
    auto* target = w.findChild<QComboBox*>("moveAutoSelectTargetCombo");
    auto* transform = w.findChild<QCheckBox*>("moveShowTransformControlsCheck");
    auto* warp = w.findChild<QToolButton*>("moveWarpButton");
    require(snap && nest && target && transform && warp,"move toolbar tools are available");
    for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme,false);
      settle();
      const auto x = [&w](const QWidget* widget) { return widget->mapTo(&w,QPoint{}).x(); };
      require(x(target) < x(transform) && x(transform) < x(warp),"transform controls follow the auto-select target");
      if (snap->isChecked()) snap->click();
      if (nest->isChecked()) nest->click();
      const auto neutralSnap=snap->icon().pixmap(QSize(18,18)).toImage();
      const auto neutralNest=nest->icon().pixmap(QSize(18,18)).toImage();
      if (!capture.isEmpty()) snap->parentWidget()->grab().save(capture+
          (scheme==ColorSchemePreference::Light ? "/move-off-light.png" : "/move-off-dark.png"));
      snap->click();
      nest->click();
      require(snap->isChecked() && nest->isChecked() &&
              neutralSnap!=snap->icon().pixmap(QSize(18,18)).toImage() &&
              neutralNest!=nest->icon().pixmap(QSize(18,18)).toImage(),"both move tools change their glyph color when checked");
      if (!capture.isEmpty()) snap->parentWidget()->grab().save(capture+
          (scheme==ColorSchemePreference::Light ? "/move-on-light.png" : "/move-on-dark.png"));
    }
    QWidget bar;auto* flow=new FlowLayout(&bar,0,0);flow->setContentsMargins(0,0,0,0);
    QSet<QWidget*> widgets;
    for(int group:{0,2,1}){
      auto* b=new QPushButton("Tool");b->setFixedSize(80,22);b->setProperty("moveFoldGroup",group);flow->addWidget(b);widgets.insert(b);
    }
    flow->set_rows({widgets});
    require(flow->measure_rows(250).folded_groups.front()==0 && flow->measure_rows(170).folded_groups.front()==1
            && flow->measure_rows(90).folded_groups.front()==2,"distribution folds before alignment");
    QWidget canvas;canvas.resize(900,450);canvas.show();
    AssistantCanvas testCanvas;
    testCanvas.fields = [] { return QJsonArray{}; };
    testCanvas.image = [] { return QImage{}; };
    testCanvas.revision = [] { return qint64(-1); };
    install_canvas_assistant(&canvas,std::move(testCanvas));
    auto* launch=canvas.findChild<QPushButton*>("canvasAssistantLaunch");
    require(launch,"canvas assistant entry");
    auto* composer=canvas.findChild<QWidget*>("assistantComposer");
    auto* entry=composer->findChild<QPlainTextEdit*>();
    auto* dialog=canvas.findChild<QDialog*>();
    auto* critique=canvas.findChild<QPushButton*>("canvasCritique");
    require(critique && critique->parentWidget()==&canvas,"independent critique button");
    const auto anchor=critique->pos();
    const auto waitForAnimation=[] {QEventLoop loop;QTimer::singleShot(230,&loop,&QEventLoop::quit);loop.exec();};
    if (composer->isVisible()) {
      QMouseEvent click(QEvent::MouseButtonPress,QPointF(1,1),QPointF(1,1),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
      QApplication::sendEvent(&canvas,&click);
      waitForAnimation();
    }
    const int collapsedHeight=composer->height();
    launch->click();waitForAnimation();
    require(composer->height()>collapsedHeight && critique->pos()==anchor,"composer expands in place");
    auto* modelAvatar = composer->findChild<QToolButton*>("assistantModelAvatar");
    require(modelAvatar && modelAvatar->isVisible() && !modelAvatar->icon().isNull(),
            "expanded composer exposes the model picker avatar");
    const auto placeholder = entry->placeholderText();
    QInputMethodEvent composing(QStringLiteral("da"), {});
    QApplication::sendEvent(entry,&composing);
    require(!placeholder.isEmpty() && entry->placeholderText().isEmpty(),"IME preedit hides the hint before commit");
    QInputMethodEvent cancelled;
    QApplication::sendEvent(entry,&cancelled);
    require(entry->placeholderText()==placeholder,"cancelled preedit restores the hint");
    entry->setPlainText("比较两张参考图");
    entry->moveCursor(QTextCursor::End);
    QKeyEvent newline(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);
    QApplication::sendEvent(entry,&newline);
    require(entry->toPlainText().endsWith('\n') && !dialog->isVisible(),"plain Return inserts a newline without submitting");
    entry->setPlainText("比较两张参考图");
    QKeyEvent sendPrompt(QEvent::KeyPress,Qt::Key_Return,Qt::ControlModifier);
    QApplication::sendEvent(entry,&sendPrompt);
    QApplication::processEvents();
    require(dialog->isVisible() && !entry->toPlainText().endsWith('\n'),"primary modifier Return uses the send action");
    dialog->close();
    QKeyEvent esc(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);QApplication::sendEvent(entry,&esc);
    waitForAnimation();
    require(composer->height()==collapsedHeight && entry->toPlainText()=="比较两张参考图","collapse preserves draft");
    launch->click();waitForAnimation();launch->click();
    require(dialog->findChild<QPlainTextEdit*>()->toPlainText()==entry->toPlainText(),"shared canvas draft");
    QImage ref(40,30,QImage::Format_RGB32);ref.fill(Qt::green);
    QApplication::clipboard()->setImage(ref);entry->paste();entry->paste();
    auto* refs=composer->findChild<QToolButton*>("canvasAssistantAddReference");
    require(refs && refs->menu() && composer->findChild<QLabel*>("referenceCount")->text().contains("2"),"paste two images");
    QMetaObject::invokeMethod(refs->menu(),"aboutToShow");refs->menu()->actions().last()->trigger();
    require(composer->findChild<QLabel*>("referenceCount")->text().contains("1"),"remove a reference");
    auto* gear = dialog->findChild<QPushButton*>("assistantApiSettings");
    auto* model = dialog->findChild<QComboBox*>("assistantProvider");
    auto* task = dialog->findChild<QComboBox*>("assistantTaskMode");
    require(gear && model && task, "assistant settings and model controls");
    auto& languages = LocalizationManager::instance();
    const auto originalLanguage = languages.current_language();
    require(languages.set_language("en", false), "select English");
    QApplication::processEvents();
    require(gear->accessibleName() == "API settings" && task->currentText() == "Chat" &&
            dialog->windowTitle().contains("AI Assistant") && model->itemText(0) == QStringLiteral("Qwen · qwen3.7-flash") &&
            entry->placeholderText().startsWith("Ask"), "assistant canvas and dialog use English");
    require(languages.set_language("zh_CN", false), "select Chinese");
    QApplication::processEvents();
    require(gear->accessibleName() == QStringLiteral("接口设置") && task->currentText() == QStringLiteral("普通问答"),
            "open assistant responds to language changes");
    languages.set_language(originalLanguage, false);
    QApplication::processEvents();
    launcher->click();
    QApplication::processEvents();
    auto* livePicker = panel->findChild<QComboBox*>("assistantProvider");
    auto* liveGear = panel->findChild<QPushButton*>("assistantApiSettings");
    require(panel->isVisible() && livePicker && liveGear && liveGear->isEnabled(),
            "document assistant exposes the functional workbench entry");
    const auto draft = QStringLiteral("Keep this draft");
    panel->findChild<QPlainTextEdit*>()->setPlainText(draft);
    livePicker->setCurrentIndex(6);
    liveGear->click();
    QApplication::processEvents();
    auto* workbench = w.findChild<QDialog*>("studioImageGenerationWindow");
    auto* pages = workbench ? workbench->findChild<QStackedWidget*>("imageStudioPages") : nullptr;
    auto* profile = workbench ? workbench->findChild<QComboBox*>("assistantAccountProfile") : nullptr;
    auto* chatTab = workbench ? workbench->findChild<QToolButton*>("apiAccountsAssistantTab") : nullptr;
    auto* imageTab = workbench ? workbench->findChild<QToolButton*>("apiAccountsImageTab") : nullptr;
    require(workbench && workbench->isVisible() && pages && pages->currentIndex() == 1 &&
            chatTab && chatTab->isChecked() && profile && profile->isVisible() &&
            profile->currentText() == "OpenAI", "assistant gear opens the selected chat account in the shared workbench");
    require(panel->isVisible() && panel->findChild<QPlainTextEdit*>()->toPlainText() == draft,
            "opening API workbench preserves the assistant draft");
    require(imageTab, "image accounts tab exists");
    imageTab->click();
    require(!profile->isVisible() && pages->widget(1)->findChild<QListWidget*>("apiAccountList")->isVisible(),
            "image and chat accounts are separate tabs in one workbench");
    chatTab->click();
    const auto selectedProfile = profile->currentIndex();
    profile->setCurrentIndex(profile->count()-1);
    auto* preset = workbench->findChild<QComboBox*>("assistantChatAccountPreset");
    auto* address = workbench->findChild<QLineEdit*>("assistantAccountUrl");
    auto* accountModel = workbench->findChild<QLineEdit*>("assistantAccountModel");
    require(preset && preset->isVisible() && address && accountModel &&
            preset->findText("Claude") >= 0 && preset->findText("MiniMax") >= 0 &&
            preset->findText("Gemini") >= 0, "new chat accounts can be created from provider presets");
    preset->setCurrentIndex(preset->findText("MiniMax"));
    emit preset->activated(preset->currentIndex());
    require(address->text()=="https://api.minimax.io/v1" && accountModel->text().startsWith("MiniMax"),"MiniMax chat preset fills a separate model and endpoint");
    preset->setCurrentIndex(preset->findText("Gemini"));
    emit preset->activated(preset->currentIndex());
    require(address->text() == "https://generativelanguage.googleapis.com/v1beta/openai" &&
            accountModel->text() == "gemini-4-hydrogen", "preset fills only the pending chat account");
    profile->setCurrentIndex(selectedProfile);
    require(profile->currentText() == "OpenAI", "existing chat account remains selected");
    const auto dir=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    QComboBox drawMode;
    for (int i=0;i<5;++i) drawMode.addItem(QString::number(i));
    auto* operations=w.shape_boolean_buttons(&w);
    auto* toolbarOperations=w.shape_boolean_buttons(&w,&drawMode);
    for (QWidget* readout : {w.findChild<QWidget*>("studioProcessUsage"),w.findChild<QWidget*>("editSessionTime")}) {
      require(readout,"status readout exists");
      const QFontMetricsF metrics(readout->font());
      for (QChar digit : QStringLiteral("0123456789"))
        require(qAbs(metrics.horizontalAdvance(digit)-metrics.horizontalAdvance(QChar('0'))) < .02,
                "status digits have equal advances");
    }
    PhotoScore score(nullptr);score.resize(380,76);
    for(auto mode:{ColorSchemePreference::Dark,ColorSchemePreference::Light}){
      ThemeManager::instance().set_preference(mode,false);QApplication::processEvents();
      score.reveal(2);QEventLoop loop;QTimer::singleShot(940,&loop,&QEventLoop::quit);loop.exec();
      const auto name=mode==ColorSchemePreference::Dark?"dark":"light";
      const auto image=score.grab().toImage();
      require((image.pixelColor(10,15).lightness()<145)==(mode==ColorSchemePreference::Dark),"score surface follows theme");
      if(!dir.isEmpty()){image.save(dir+"/score-"+name+".png");workbench->grab().save(dir+"/assistant-accounts-"+name+".png");}
      for (int i=0;i<drawMode.count();++i) {
        drawMode.setCurrentIndex(i);
        auto* selected=toolbarOperations->findChild<QToolButton*>(QStringLiteral("shapeBoolean%1").arg(i));
        require(selected && selected->isChecked(),"all five shape operations track the current mode");
        const auto selectedIcon=selected->icon().pixmap(QSize(22,22)).toImage();
        int colored=0;
        for (int y=0;y<selectedIcon.height();++y)
          for (int x=0;x<selectedIcon.width();++x) {
            const auto pixel=selectedIcon.pixelColor(x,y);
            if (pixel.alpha()>200 && pixel.rgb()==theme().accent.rgb()) ++colored;
          }
        require(colored>=8,"active shape glyph uses the current theme accent");
      }
      for(auto state:{QIcon::Normal,QIcon::Disabled}){
        for(auto* button:operations->findChildren<QToolButton*>()){
          const auto glyph=button->icon().pixmap(QSize(22,22),state).toImage();
          int readable=0;for(int y=0;y<glyph.height();++y)for(int x=0;x<glyph.width();++x){
            auto pixel=glyph.pixelColor(x,y);if(pixel.alpha()>128 && std::abs(pixel.lightness()-theme().window_bg.lightness())>45)++readable;
          }
          require(readable>=12,"boolean icon visible in enabled and disabled states");
        }
      }
    }
    std::cout<<"PASS assistant languages, shared API accounts, draft, references, light and dark score and icons"<<std::endl;
  }
  static void check_many_page_tabs(){
    MainWindow w;
    w.resize(1780,960);
    w.show();
    for(int i=1;i<=100;++i){
      Document doc(50,60,PixelFormat::rgba8());
      doc.add_pixel_layer("Base",PixelBuffer(50,60,PixelFormat::rgba8()));
      w.add_document_session(std::move(doc),QString("Long-document-title-%1.pdf - 第 %1 页").arg(i));
      if(i!=1 && i!=30 && i!=100)continue;
      QApplication::processEvents();
      w.resize(1460,940);
      QApplication::processEvents();
      std::cout<<i<<" tabs, width="<<w.width()<<" minimum="<<w.minimumWidth()<<std::endl;
      require(w.width()<=1550 && w.document_tabs_->minimumSizeHint().width()<=200,"tabs allow shrinking");
      require(w.document_tabs_->usesScrollButtons(),"scrollable overflow");
      w.resize(1780,960);
    }
  }
  static void check_station_drops(const QString& path) {
    const auto dir=QFileInfo(app_settings().fileName()).dir();
    require(dir.mkpath("."),"settings folder");
    MainWindow window;
    window.show();
    QApplication::processEvents();
    auto drop=[](QWidget* target, const QString& path) {
      QMimeData mime;
      mime.setUrls({QUrl::fromLocalFile(path)});
      QDragEnterEvent enter({8,8},Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
      QApplication::sendEvent(target,&enter);
      require(enter.isAccepted(),"accept preset");
      QDropEvent event(QPointF(8,8),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
      QApplication::sendEvent(target,&event);
      require(event.isAccepted(),"import preset");
    };
    QFile kys(dir.filePath("自定义.KYS"));
    require(kys.open(QIODevice::WriteOnly),"create KYS");
    kys.write(R"(<photoshop-keyboard-shortcuts><command name="Undo"><shortcut>Cmd+Shift+U</shortcut></command></photoshop-keyboard-shortcuts>)");
    kys.close();
    drop(&window,kys.fileName());
    const auto keys=window.hotkey_registry_.overrides();
    require(!keys.value("edit.undo").isEmpty(),"direct shortcut import");
    require(kys.open(QIODevice::WriteOnly|QIODevice::Truncate),"rewrite KYS");
    kys.write("not XML");
    kys.close();
    auto* tree=window.action_tree_;
    drop(tree->viewport(),kys.fileName());
    require(window.hotkey_registry_.overrides()==keys,"invalid key file preserved bindings");
    drop(tree->viewport(),path);
    drop(tree->viewport(),path);
    const auto n=window.recorded_actions_.size();
    require(n>=6,"imported actions");
    auto* a=tree->topLevelItem(tree->topLevelItemCount()-2);
    auto* b=tree->topLevelItem(tree->topLevelItemCount()-1);
    require(a->childCount()>=3 && b->childCount()>=3,"two sets");
    a->setExpanded(true);
    b->setExpanded(true);
    tree->clearSelection();
    QStringList names;
    for(auto* item:{a->child(0),a->child(2),b->child(1)}) {
      names<<item->text(0);
      item->setSelected(true);
    }
    auto* del=window.findChild<QPushButton*>("actionDeleteButton");
    require(del && tree->selectedItems().size()==3,"multiselect across groups");
    auto answer=[](QMessageBox::StandardButton button){
      QTimer::singleShot(0,[button] {
        if (auto* prompt=qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
          prompt->button(button)->click();
      });
    };
    answer(QMessageBox::No);
    del->click();
    require(window.recorded_actions_.size()==n,"cancel bulk delete");
    answer(QMessageBox::Yes);
    del->click();
    require(window.recorded_actions_.size()==n-3,"only three deleted");
    auto library=app_settings().value("customActions/library").toMap();
    require(library.size()==n-3,"persisted action library");
    for(const auto& name:names){
      require(!library.contains(name) && !window.hotkey_registry_.find_command("recorded."+name),"cleanup bindings");
    }
    tree->setCurrentItem(b->child(0));
    answer(QMessageBox::Yes);
    QKeyEvent key(QEvent::KeyPress,Qt::Key_Backspace,Qt::NoModifier);
    QApplication::sendEvent(tree,&key);
    require(window.recorded_actions_.size()==n-4,"backspace in actions");
    std::cout<<"PASS drops, invalid KYS, cancel, cross-group deletion, backspace: "<<n<<std::endl;
  }
  static void check_station_actions(const QString& path) {
    auto folder=QFileInfo(app_settings().fileName()).dir();
    require(folder.mkpath("."),"test settings");
    require(QFile::copy(path,folder.filePath("PendingActions.atn")),"copy fixture");
    MainWindow window;
    require(QFile::exists(folder.filePath("ImportedActions.atn")),"import completed");
    auto library=window.recorded_actions_;
    require(!library.isEmpty(),"actions present");
    for(auto it=library.cbegin();it!=library.cend();++it){
      QStringList blocked;
      for(auto value:it.value().toList()){
        const auto step=value.toMap();
        if(step.value("kind")=="atnBlocked")blocked.append(step.value("event").toString());
      }
      std::cout<<"ATN|"<<it.key().toStdString()<<"|"<<blocked.join(",").toStdString()<<std::endl;
    }
    // No imported action is run. Exercise the editor with synthetic content only.
    window.show();
    window.reset_document(900,600,Qt::white,"Test");
    QApplication::processEvents();
    const QVariantMap params{{"text","Test"},{"runs",QVariantList{QVariantMap{{"start",0},{"end",4},{"size",32},{"color","#123456"}}}}};
    require(window.replay_step({{"kind","atn"},{"event","type.create"},{"params",params}}),"create ATN text");
    QApplication::processEvents();
    auto id=window.document().active_layer_id();
    require(id && layer_is_text(*window.document().find_layer(*id)),"ATN text remains editable");
    require(window.replay_step({{"kind","atn"},{"event","type.edit"},{"params",QVariantMap{{"color","#224466"}}}}),"change ATN text");
    QApplication::processEvents();
    require(window.replay_step({{"kind","group"},{"members",QVariantList{QVariantMap{{"active",true}}}}}),"group ATN text");
  }
  static void check_metal_preview() {
    // ARGB32 on little-endian Macs is also straight alpha in byte 3, but
    // always uses the CPU reference. Channel order does not change averaging.
    for (const QSize size : {QSize(765, 675), QSize(2600, 2131)}) {
      QImage source(size, QImage::Format_RGBA8888);
      for (int y = 0; y < size.height(); ++y) {
        auto* row = source.scanLine(y);
        for (int i = 0; i < size.width()*4; ++i)
          row[i] = uchar(i%4 == 3 && i < 120 ? 0 : (i*37 + y*11 + i*y) % 256);
      }
      auto ref_source = source;
      ref_source.reinterpretAsFormat(QImage::Format_ARGB32);
      auto cpu = halved_display_mip(ref_source);
      cpu.reinterpretAsFormat(QImage::Format_RGBA8888);
      QImage gpu(cpu.size(), cpu.format());
      gpu.fill(Qt::red);
      const QRect dirty = gpu.rect().adjusted(19, 7, 0, 0);
      require(try_metal_display_mip(source, gpu, dirty), "Metal mip ran");
      require(gpu.copy(dirty) == cpu.copy(dirty) && gpu.pixelColor(0, 0) == QColor(Qt::red), "partial Metal mip matches CPU");
      require(try_metal_display_mip(source, gpu, gpu.rect()) && gpu == cpu, "full Metal mip matches CPU");
      std::vector<QImage> reference, levels;
      auto input=ref_source;
      for(int i=0;i<4;++i){
        input=halved_display_mip(input);
        auto converted=input;
        converted.reinterpretAsFormat(QImage::Format_RGBA8888);
        reference.push_back(converted);
        levels.emplace_back(input.size(),QImage::Format_RGBA8888).fill(Qt::magenta);
      }
      const QRect edge=source.rect().adjusted(size.width()-527,size.height()-391,0,0);
      require(try_metal_mip_chain(source,levels,edge),"Metal chain ran");
      for(int i=0;i<4;++i){
        const auto& actual=levels[i];
        auto area=actual.rect().adjusted((edge.x()/16*16)>>(i+1),(edge.y()/16*16)>>(i+1),0,0);
        require(actual.copy(area)==reference[i].copy(area),"Metal chain matches CPU at odd edges");
        require(actual.pixelColor(0,0)==QColor(Qt::magenta),"Metal chain preserves neighbours");
      }
    }
    const int width = 1351, height = 1013;
    Document doc(width, height, PixelFormat::rgb8());
    PixelBuffer bg(width, height, PixelFormat::rgb8()), fg(width, height, PixelFormat::rgba8());
    LayerMask mask;
    mask.bounds = {0, 0, width, height};
    mask.pixels = PixelBuffer(width, height, PixelFormat::gray8());
    for (int y = 0; y < height; ++y) {
      auto back = bg.row(y), front = fg.row(y), coverage = mask.pixels.row(y);
      for (int x = 0; x < width; ++x) {
        for (int c = 0; c < 3; ++c) {
          back[x*3+c] = uchar(y*43+x*13+c);
          front[x*4+c] = uchar(y*9+x*7+c*31);
        }
        front[x*4+3] = 255;
        coverage[x] = uchar(x+y*3);
      }
    }
    doc.add_pixel_layer("Background", std::move(bg));
    auto& top = doc.add_pixel_layer("Photo", std::move(fg));
    top.mask() = std::move(mask);
    const QRect rect(7, 5, 1341, 1002);
    const auto ref = qimage_from_document_rect(doc, rect, true).convertToFormat(QImage::Format_RGBA8888);
    const auto got = metal_mask_preview(doc, rect);
    require(!got.isNull() && got == ref, "Metal mask matches CPU");
    top.mask()->density = 128;
    require(metal_mask_preview(doc, rect).isNull(), "density requires reference compositor");
    top.mask()->density = 255;
    top.pixels().row(10)[4*11+3] = 128;
    require(metal_mask_preview(doc, rect).isNull(), "translucent input falls back to CPU");
    top.mask().reset();
    top.pixels().row(10)[4*11+3] = 255;
    const auto verify_top = [&] {
      const auto image = qimage_from_document_rect(doc, rect, true).convertToFormat(QImage::Format_RGBA8888);
      require(metal_paint_preview(doc, rect) == image, "opaque and edge-alpha preview matches CPU");
    };
    verify_top();
    top.pixels().row(rect.bottom())[4*rect.right()+3]=73;
    verify_top();
    for (int y = 0; y < height; ++y) {
      auto row = top.pixels().row(y);
      for (int x = 0; x < width; ++x) row[x*4+3] = uchar(x+y*3);
    }
    const auto composite = qimage_from_document_rect(doc, rect, true).convertToFormat(QImage::Format_RGBA8888);
    require(metal_paint_preview(doc, rect) == composite, "Metal pixel brush preview matches CPU");
    std::cout << "PASS Metal display mips and mask patches match CPU, including fallback checks" << std::endl;
  }
  static void check_receipt_below_tabs(MainWindow& w) {
    QApplication::processEvents();
    auto* receipt = w.findChild<QFrame*>("studioExportReceipt");
    auto* bar = w.document_tabs_->tabBar();
    require(receipt && receipt->isVisible() && bar->isVisible(), "receipt and document tabs are visible");
    const int bottom = bar->mapTo(&w, QPoint(0, bar->height())).y();
    require(receipt->geometry().top() > bottom, "receipt clears the entire tab strip");
    const auto tab_point = bar->mapTo(&w, bar->tabRect(bar->currentIndex()).center());
    const auto* hit = w.childAt(tab_point);
    require(hit == bar || (hit && bar->isAncestorOf(hit)), "document tab receives pointer events");
    const int center = w.document_tabs_->mapTo(&w, w.document_tabs_->rect().center()).x();
    require(std::abs(receipt->geometry().center().x() - center) <= 1, "receipt stays centered over the document");
    require(receipt->findChild<QPushButton*>() != nullptr, "receipt retains folder link");
  }

  static void check_export_destination(const QString& dir) {
    MainWindow w;
    w.setGeometry(100, 80, 1400, 1120);
    w.show();
    QImage source(132, 96, QImage::Format_RGBA8888);
    source.fill(QColor(30, 120, 162));
    Document doc(132, 96, PixelFormat::rgba8());
    doc.add_pixel_layer("Photo", pixels_from_image_native(source));
    w.add_document_session(std::move(doc), "Photo.psd");
    const QString destination = dir + "/exports";
    for (int pass = 0; pass < 2; ++pass) {
      ThemeManager::instance().set_preference(pass ? ColorSchemePreference::Light : ColorSchemePreference::Dark, false);
      QApplication::processEvents();
      bool inspected = false;
      QTimer watchdog;
      watchdog.setInterval(12000);
      QObject::connect(&watchdog, &QTimer::timeout, &w, [] {
        if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) dialog->reject();
      });
      watchdog.start();
      QTimer::singleShot(250, &w, [&] {
        auto* dialog = w.findChild<QDialog*>("webExportDialog");
        if (!dialog) return;
        auto* path = dialog->findChild<QLineEdit*>("webExportDirectory");
        auto* name = dialog->findChild<QLineEdit*>("webExportFileName");
        auto* suffix = dialog->findChild<QLabel*>("webExportSuffix");
        auto* save = dialog->findChild<QPushButton*>("webExportSaveButton");
        auto* formats = dialog->findChild<QTreeWidget*>("webExportFormatList");
        if (!path || !name || !suffix || !save || !formats || name->text() != "Photo" ||
            (pass && path->text() != destination)) {
          dialog->reject();
          return;
        }
        const QRect frame = dialog->frameGeometry();
        const QRect area = dialog->screen()->availableGeometry();
        const QPoint center = w.frameGeometry().center();
        const QPoint expected(std::clamp(center.x() - frame.width()/2, area.left(), std::max(area.left(), area.right()+1-frame.width())),
                              std::clamp(center.y() - frame.height()/2, area.top(), std::max(area.top(), area.bottom()+1-frame.height())));
        if ((frame.topLeft()-expected).manhattanLength() > 6) {
          qWarning() << "export position" << frame << w.frameGeometry() << area << expected;
          dialog->reject();
          return;
        }
        for (int row = 0; row < formats->topLevelItemCount(); ++row) {
          auto* item = formats->topLevelItem(row);
          if (item->data(0, Qt::UserRole).toString() == "png") formats->setCurrentItem(item);
        }
        if (suffix->text() != ".png") { dialog->reject(); return; }
        formats->setCurrentItem(formats->topLevelItem(0));
        path->setText(destination);
        name->setText("../outside");
        save->click();
        if (!dialog->isVisible() || suffix->text() != ".jpg") { dialog->reject(); return; }
        name->setText(pass ? "成片.jpg" : "成片");
        name->setModified(true);
        name->editingFinished();
        if (name->text() != "成片") { dialog->reject(); return; }
        name->selectAll();
        if (const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty())
          dialog->grab().save(out + (pass ? "/export-light.png" : "/export-dark.png"));
        if (!pass) dialog->move(0, 0);
        inspected = path->isVisible() && name->isVisible();
        save->click();
      });
      w.export_for_web();
      check_receipt_below_tabs(w);
      w.resize(w.width() + (pass ? -80 : 80), w.height());
      check_receipt_below_tabs(w);
      if (const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty()) {
        QEventLoop fade;
        QTimer::singleShot(220, &fade, &QEventLoop::quit);
        fade.exec();
        w.grab(QRect(0, 0, w.width(), 350)).save(out + (pass ? "/receipt-light.png" : "/receipt-dark.png"));
      }
      const QString target = destination + (pass ? "/成片 (2).jpg" : "/成片.jpg");
      require(inspected && QImage(target).size() == source.size(), "direct export with persisted folder and unique file name");
    }
    require(!QFileInfo::exists(dir + "/outside.jpg"), "path traversal rejected");
    std::cout << "PASS centered export, remembered folder, rename and conflict handling" << std::endl;
  }
  static void check_pdf_copy(const QString& dir) {
    MainWindow w;
    w.show();
    QImage source(132, 96, QImage::Format_RGBA8888);
    source.fill(QColor(30, 120, 162));
    Document doc(132, 96, PixelFormat::rgba8());
    doc.add_pixel_layer("Private layer name", pixels_from_image_native(source));
    w.add_document_session(std::move(doc), "Export document");
    const auto destination = dir + QStringLiteral("/public-copy.pdf");
    bool triggered = false;
    bool selected = false;
    QTimer driver;
    driver.setInterval(25);
    QObject::connect(&driver, &QTimer::timeout, &w, [&] {
      auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!modal) return;
      if (!triggered && modal->objectName() == "webExportDialog") {
        if (auto* button = modal->findChild<QPushButton*>("webExportPdfCopyButton")) {
          triggered = true;
          button->click();
        }
      } else if (auto* choose = qobject_cast<QFileDialog*>(modal); choose && !selected) {
        selected = true;
        choose->selectFile(destination);
        static_cast<QDialog*>(choose)->accept();
      } else if (auto* error = qobject_cast<QMessageBox*>(modal)) {
        std::cerr << error->text().toStdString() << std::endl;
        error->reject();
      }
    });
    driver.start();
    QTimer::singleShot(12000, &driver, [] {
      if (auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget())) modal->reject();
    });
    w.export_for_web();
    check_receipt_below_tabs(w);
    QFile file(destination);
    require(triggered && selected && file.open(QIODevice::ReadOnly), "export preview writes a PDF copy");
    const auto bytes = file.readAll();
    require(bytes.startsWith("%PDF-") && bytes.contains("/Subtype /Image") && bytes.contains("/Count 1"),
            "PDF copy contains a single rendered image page");
    for (const auto* entry : {"/Creator", "/Producer", "/Info", "/Metadata", "/CreationDate", "/ID [", "/Font", "Private layer name"})
      require(!bytes.contains(entry), "PDF copy omits document metadata and editing structures");
    require(w.document().layers().size() == 1, "PDF copy leaves the document intact");
    if (const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty()) {
      QFile verified(out + "/public-copy.pdf");
      if (verified.open(QIODevice::WriteOnly)) verified.write(bytes);
    }
    std::cout << "PASS raster PDF export without document metadata" << std::endl;
  }
  static void check_inspector_paints(const QString& dir) {
    MainWindow w;
    w.show();
    QImage base(100,90,QImage::Format_RGBA8888);base.fill(QColor(24,180,81));
    Document d(100,90,PixelFormat::rgba8());
    d.add_pixel_layer("Background",pixels_from_image_native(base));
    w.add_document_session(std::move(d),"Shape paints");
    LiveShapeParams p;
    p.kind=LiveShapeKind::Rectangle;p.left=10;p.top=10;p.right=80;p.bottom=80;
    w.commit_live_shape(p);QApplication::processEvents();
    auto id=*w.document().active_layer_id();
    auto content=[&]{return w.document().find_layer(id)->vector_shape();};
    auto* inspector=w.findChild<QWidget*>("studioShapeInspector");
    if (const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !capture.isEmpty()) {
      for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(scheme, false);
        QApplication::processEvents();
        inspector->grab().save(capture + (scheme == ColorSchemePreference::Light ?
                              "/shape-inspector-light.png" : "/shape-inspector-dark.png"));
      }
    }
    const auto click=[&](bool stroke,int tab,bool sample) {
      auto* opacity=inspector->findChild<QDoubleSpinBox*>(stroke?"studioStrokeOpacity":"studioFillOpacity");
      require(opacity,"paint row exists");
      auto* chip=opacity->parentWidget()->findChild<QPushButton*>("paintColor");
      std::cout << "Shape paint heights: "
                << (chip ? chip->height() : -1) << " / " << opacity->height() << std::endl;
      require(chip && opacity->height() == chip->height() &&
                  opacity->buttonSymbols() == QAbstractSpinBox::NoButtons,
              "paint swatch and arrowless opacity field have matching height");
      auto* opacityText = opacity->findChild<QLineEdit*>();
      opacityText->selectAll();
      require(opacityText->selectedText() == QString::number(qRound(opacity->value())) &&
                  opacityText->findChild<QLabel*>()->text() == "%", "the visible percent sign stays outside the selection");
      bool visited=false;
      QTimer::singleShot(80,&w,[&]{
        auto* dlg=w.findChild<QDialog*>("inspectorPaintPicker");
        if(!dlg)return;
        auto* tabs=dlg->findChild<QTabWidget*>("paintModes");
        if(!tabs || tabs->count()!=3 || dlg->isModal()){dlg->reject();return;}
        tabs->setCurrentIndex(tab);
        if (tab == 0 && sample) {
          auto* canvas = w.canvas_;
          const QPoint local = canvas->rect().center();
          const QPoint global = canvas->mapToGlobal(local);
          dlg->move(global + QPoint(35, 40));
          QApplication::processEvents();
          canvas->set_wheel_zooms(false);
          const auto previous = canvas->zoom();
          QWheelEvent step(local, global, {}, QPoint(0, 120), Qt::NoButton,
                           Qt::NoModifier, Qt::NoScrollPhase, false);
          QApplication::sendEvent(dlg, &step);
          require(canvas->zoom() > previous && dlg->isVisible(), "zoom canvas while picker owns focus");
          canvas->set_zoom(previous);
        }
        if (tab == 0) {
          require(tabs->currentWidget()->findChild<QWidget*>("patchyAdvancedColorPicker") &&
                  tabs->currentWidget()->findChild<QWidget*>("documentColorStrip"),"shared picker and document colors");
          auto* value=tabs->currentWidget()->findChild<QSpinBox*>("patchyColorValueSpin");
          auto* alpha=tabs->currentWidget()->findChild<QSpinBox*>("patchyColorOpacitySpin");
          auto* plane=tabs->currentWidget()->findChild<QWidget*>("patchyColorPlane");
          require(value && alpha && plane &&
                  value->mapToGlobal(QPoint(value->width(),0)).x() == alpha->mapToGlobal(QPoint(alpha->width(),0)).x(),
                  "HSB row aligns with opacity");

          const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
          if (!capture.isEmpty()) {
            for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
              ThemeManager::instance().set_preference(scheme, false);
              QApplication::processEvents();
              dlg->grab().save(capture + (scheme==ColorSchemePreference::Light ? "/shape-picker-light.png" : "/shape-picker-dark.png"));
            }
          }
          const auto* opacity = tabs->currentWidget()->findChild<QWidget*>("pickerOpacity");
          require(opacity && value->mapToGlobal(QPoint{}).y() -
                      opacity->mapToGlobal(QPoint(0, opacity->height())).y() < 50,
                  "shape picker keeps the sliders and numeric fields together");
        }
        if(tab==1) {
          QEventLoop previewLoop;
          QTimer::singleShot(160,&previewLoop,&QEventLoop::quit);
          previewLoop.exec();
          require(content()->fill.kind==VectorFillKind::Gradient,"gradient appears on canvas before acceptance");
          const auto g = content()->fill.gradient;
          const auto line = gradient_fill_line(g, {10, 10, 70, 70});
          const auto pt = [&](double x, double y) {
            return w.canvas_->widget_position_f({x, y}).toPoint();
          };
          const auto start = pt(line.start_x, line.start_y),
                     end = pt(line.end_x, line.end_y);
          const auto drag = [&](QPoint from, QPoint to) {
            for (auto kind : {QEvent::MouseButtonPress, QEvent::MouseMove,
                              QEvent::MouseButtonRelease}) {
              const auto point = kind == QEvent::MouseButtonPress ? from : to;
              QMouseEvent event(
                  kind, point, w.canvas_->mapToGlobal(point),
                  kind == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                  kind == QEvent::MouseButtonRelease ? Qt::NoButton
                                                     : Qt::LeftButton,
                  Qt::NoModifier);
              QApplication::sendEvent(w.canvas_, &event);
            }
            QTimer::singleShot(90, &previewLoop, &QEventLoop::quit);
            previewLoop.exec();
          };
          drag((start + end) / 2, (start + 3 * end) / 4);
          require(content()->fill.gradient.color_stops[1].midpoint > .6,
                  "drag gradient midpoint on canvas");
          drag(end, end + QPoint(12, 18));
          require(std::abs(content()->fill.gradient.angle_degrees -
                           g.angle_degrees) > 1,
                  "rotate gradient on canvas");
          auto* metals = dlg->findChild<QComboBox*>("shapeMetallicGoldPresets");
          require(metals && metals->count() == 6, "six gold finishes in the paint picker");
          const float angle = content()->fill.gradient.angle_degrees;
          metals->activated(4);
          QTimer::singleShot(90, &previewLoop, &QEventLoop::quit);
          previewLoop.exec();
          const auto& preview = content()->fill.gradient;
          require(preview.color_stops.size() == 8 &&
                  preview.color_stops[3].color == RgbColor{255,251,220} &&
                  preview.angle_degrees == angle, "preview gold stops and preserve canvas angle");
        }
        if(sample){
          auto* canvas=w.canvas_;
          QPoint pos=canvas->widget_position_for_document_point(QPoint(3,3));
          QMouseEvent e(QEvent::MouseButtonPress,pos,canvas->mapToGlobal(pos),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
          QApplication::sendEvent(canvas,&e);
          QMouseEvent release(QEvent::MouseButtonRelease,pos,canvas->mapToGlobal(pos),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
          QApplication::sendEvent(canvas,&release);
        }
        visited=true;dlg->accept();
      });
      chip->click();
      require(visited,"actual inspector swatch opens three-mode nonmodal picker");
    };
    click(false,0,true);
    require(content()->fill.color==RgbColor{24,180,81},"canvas clicked through open fill picker");
    click(true,0,true);
    require(content()->stroke.content.color==RgbColor{24,180,81},"canvas clicked through open stroke picker");
    click(false,1,false);
    require(content()->fill.kind==VectorFillKind::Gradient,"apply native PSD gradient");
    auto gradient=decode_inspector_paints(content()->fill,w.script_engine_host(),w.document().metadata().patterns);
    require(gradient.size()==1 && gradient[0].value.gradient.color_stops.size()==8,"reopen editable metallic gradient");
    InspectorPaint image;
    image.value.kind=VectorFillKind::Pattern;image.imported=QImage(4,2,QImage::Format_RGBA8888);
    image.imported.fill(Qt::red);image.imported.setPixelColor(3,0,Qt::blue);
    image.placement=1;image.adjustments[0]=-50;
    PatternStore added;VectorFill composite;
    require(encode_inspector_paints({gradient[0],image},QRect(10,10,70,70),{},w.document().metadata().patterns,added,composite),"compose gradient and fitted image");
    auto state=shape_appearance_settings(*w.document().find_layer(id));state.fill=composite;
    state.paint_resources=std::make_shared<PatternStore>(added);
    require(w.commit_shape_appearance_edit({id},state),"commit layered image paint");
    const auto path=dir+"/paint.psd";
    require(w.save_document_to_path(path),"save image paint PSD");
    auto saved=psd::DocumentIo::read_file(path.toStdString());
    const auto* savedShape=saved.layers().back().vector_shape();
    require(savedShape && savedShape->fill.kind==VectorFillKind::Pattern,"reopen PSD paint");
    auto rows=decode_inspector_paints(savedShape->fill,w.script_engine_host(),saved.metadata().patterns);
    require(rows.size()==2 && rows[1].placement==1 && rows[1].adjustments[0]==-50,"reopen independent paint settings");
    require(saved.metadata().patterns.find(rows[1].value.pattern_id),"original image embedded");
    require(rows[0].value.gradient.color_stops.size() == 8 &&
            rows[0].value.gradient.color_stops[3].color == RgbColor{255,251,220},
            "PSD retains editable mirror gold stops");
    auto rendered=qimage_from_document(saved,true);
    auto pixel=rendered.pixelColor(28,40);
    require(pixel.red()>105 && pixel.red()<150 && pixel.green()<10,"reopened canvas renders fitted exposure-adjusted image");
    require(rendered.pixelColor(28,15)!=pixel,"fitted image leaves gradient visible");
    w.undo();require(content()->fill.kind==VectorFillKind::Gradient,"undo image layers");
    if(QApplication::platformName()=="offscreen") {
      auto path=dir+"/chosen.png";require(image.imported.save(path),"write upload fixture");
      QTimer::singleShot(100,&w,[&]{
        auto* dlg=w.findChild<QDialog*>("inspectorPaintPicker");
        if(!dlg)return;
        dlg->findChild<QTabWidget*>("paintModes")->setCurrentIndex(2);
        QTimer choose;
        QObject::connect(&choose,&QTimer::timeout,dlg,[&]{
          auto* chooser=qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
          if(!chooser)return;
          auto* name=chooser->findChild<QLineEdit*>("fileNameEdit");
          if(!name)return;
          name->setText(path);
          QMetaObject::invokeMethod(chooser,"accept",Qt::QueuedConnection);
        });
        QTimer::singleShot(5000,dlg,[]{
          if(auto* open=qobject_cast<QFileDialog*>(QApplication::activeModalWidget()))open->reject();
        });
        choose.start(80);
        dlg->findChild<QPushButton*>("inspectorChooseImage")->click();
        choose.stop();
        dlg->findChild<QComboBox*>("imagePlacement")->setCurrentIndex(3);
        auto* ok=dlg->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
        if(ok->isEnabled())ok->click();else dlg->reject();
      });
      auto* fill=inspector->findChild<QDoubleSpinBox*>("studioFillOpacity");
      fill->parentWidget()->findChild<QPushButton*>("paintColor")->click();
      auto final=decode_inspector_paints(content()->fill,w.script_engine_host(),w.document().metadata().patterns);
      require(final.size()==1 && final[0].placement==3 && w.document().metadata().patterns.find(final[0].value.pattern_id),
              "choose image from file and apply tile from inspector");
    }
    std::cout<<"PASS inspector swatches, live canvas sampling, gradient, mixed image paint, PSD round trip, undo"<<std::endl;
  }
  static void check_account_delete() {
    MainWindow w;
    OpenAiImagesDialog panel(&w,&w,true);
    panel.set_account_page_only(true);
    panel.resize(1050,800);
    panel.show();
    auto* combo=panel.findChild<QComboBox*>("imageServiceProvider");
    auto* list=panel.findChild<QListWidget*>("apiAccountList");
    auto* add=panel.findChild<QAction*>("imageAccountPreset0");
    auto* keys=panel.findChild<QLineEdit*>("openAiImagesKeyEdit");
    require(combo && list && add && keys,"account controls");
    add->trigger();
    const auto id=combo->currentData().toString();
    auto store=openai::make_account_key_store(id);
    require(store && store->save("fixture-a"),"fixture key");
    add->trigger();
    const auto other=combo->currentData().toString();
    keys->setText("fixture-b");
    OpenAiImagesDialog peer(&w,&w,true);
    auto remove=[&](QString target,bool accept) {
      const int index=combo->findData(target);
      QListWidgetItem* row=nullptr;
      for(int i=0;i<list->count();++i)
        if(list->item(i)->data(Qt::UserRole).toInt()==index) row=list->item(i);
      require(row && index>=3,"account listed");
      list->scrollToItem(row);
      bool confirmed=false;
      QTimer::singleShot(20,&panel,[&] {
        auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
        require(menu,"account menu");
        auto* action=menu->findChild<QAction*>("deleteImageAccount");
        require(action && action->isEnabled(),"delete action");
        menu->setActiveAction(action);
        QTimer::singleShot(20,&panel,[&] {
          auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
          require(box && box->defaultButton()==box->button(QMessageBox::Cancel),"safe default");
          confirmed=true;
          for(auto* b:box->buttons())
            if(box->buttonRole(b)==(accept?QMessageBox::DestructiveRole:QMessageBox::RejectRole)) {
              b->click();return;
            }
          box->reject();
        });
        QKeyEvent key(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);
        QApplication::sendEvent(menu,&key);
      });
      list->customContextMenuRequested(list->visualItemRect(row).center());
      require(confirmed,"account confirmation");
      QApplication::processEvents();
    };
    ThemeManager::instance().set_preference(ColorSchemePreference::Light,false);
    remove(id,false);
    require(combo->findData(id)>=3 && store->load()=="fixture-a","cancel preserves key");
    ThemeManager::instance().set_preference(ColorSchemePreference::Dark,false);
    remove(id,true);
    require(combo->findData(id)<0 && store->load().isEmpty() && combo->currentData()==other &&
            keys->text()=="fixture-b","deleting another account preserves current key");
    require(peer.findChild<QComboBox*>("imageServiceProvider")->findData(id)<0,"peer updated");
    remove(other,true);
    require(combo->currentIndex()==0 && combo->findData(other)<0,"active account falls back");
    OpenAiImagesDialog reopened(&w,&w,true);
    auto* after=reopened.findChild<QComboBox*>("imageServiceProvider");
    require(after->findData(id)<0 && after->findData(other)<0,"deletion persists");
  }

  static void check_named_accounts(const QString& dir) {
    openai::set_key_store_factory_for_testing([dir] { return openai::make_file_key_store(dir + "/named-account-keys"); });
    MainWindow window;
    QImage input(50,50,QImage::Format_RGB32);
    input.fill(Qt::white);
    const auto path=dir+"/account.png";
    require(input.save(path),"prepare account test image");
    window.open_document_path(path);
    app_settings().setValue("imageServices/delaySubmission",false);
    OpenAiImagesDialog panel(&window,&window,true);
    require(QUrl(qEnvironmentVariable("PATCHY_OPENAI_BASE_URL")).host()=="127.0.0.1","loopback fixture required");
    auto* keys=panel.findChild<QLineEdit*>("openAiImagesKeyEdit");
    keys->setText("test-account-first");
    auto* add=panel.findChild<QToolButton*>("addImageAccount");
    add->menu()->actions().front()->trigger();
    auto* name=panel.findChild<QLineEdit*>("imageAccountName");
    name->setText("Second studio");
    emit name->editingFinished();
    keys->setText("test-account-second");
    auto* providers=panel.findChild<QComboBox*>("imageServiceProvider");
    const auto secondId=providers->currentData().toString();
    auto* second=panel.findChild<QCheckBox*>(QStringLiteral("imageAccountCheck%1").arg(providers->currentIndex()));
    auto* first=panel.findChild<QCheckBox*>("imageAccountCheck0");
    require(second->isChecked() && second->text()=="Second studio","editable account name on the selection strip");
    first->click();
    require(first->isChecked() && second->isChecked() && keys->text()=="test-account-first","same provider with two independent keys");
    panel.show_operation(OpenAiImagesDialog::CreateTab);
    const auto chosen=panel.findChild<QComboBox*>("openAiImagesModelCombo")->currentData().toString();
    app_settings().setValue("imageServices/dealerSeatOrder",QStringList{"imageAccounts/0/"+chosen,"imageAccounts/"+secondId+"/"+chosen});
    panel.findChild<QPlainTextEdit*>("openAiImagesPromptEdit")->setPlainText("two separate accounts");
    panel.findChild<QPushButton*>("imageDispatchModels")->click();
    auto* board=panel.findChild<QDialog*>("studioDealer");
    require(board && board->isVisible(),"named accounts open dealer");
    int selected=0;
    for (auto* card : board->findChildren<QFrame*>("dealerModel"))
      selected+=card->findChild<QCheckBox*>()->isChecked();
    require(selected==2,"dealer inherits both named accounts");
    // The checked-seat combination is snapshotted on any check toggle, so a custom
    // selection is remembered on reopen instead of collapsing to the fixed defaults.
    {
      QFrame* first=nullptr;
      for (auto* card : board->findChildren<QFrame*>("dealerModel"))
        if (card->findChild<QCheckBox*>()->isChecked()) { first=card; break; }
      require(first,"a named-account seat is checked");
      const auto firstId=first->property("dealerSeatId").toString();
      auto* firstCheck=first->findChild<QCheckBox*>();
      firstCheck->click();
      QApplication::processEvents();
      const auto snapshot=app_settings().value("imageServices/dealerCheckedSeats").toStringList();
      require(!snapshot.contains(firstId),"unchecked seat is excluded from the remembered combination");
      require(snapshot.size()==1,"the other named-account seat stays in the remembered combination");
      firstCheck->click();
      QApplication::processEvents();
    }
    for (auto* card : board->findChildren<QFrame*>("dealerModel")) {
      if (!card->findChild<QCheckBox*>()->isChecked()) continue;
      for (auto* group : card->findChildren<QButtonGroup*>())
        if (group->button(4) && group->button(2)) group->button(card->property("dealerSeatId").toString().startsWith("imageAccounts/0/") ? 2 : 1)->click();
    }
    const auto before=std::as_const(window).document().layers().size();
    board->findChild<QPushButton*>("dealerSubmit")->click();
    QElapsedTimer timer;
    timer.start();
    while (panel.busy() && timer.elapsed()<10000) QApplication::processEvents(QEventLoop::AllEvents,50);
    require(!panel.busy() && std::as_const(window).document().layers().size()==before+2,"one result for each named account");
    const auto waitForResults = [&] {
      QElapsedTimer timer;
      timer.start();
      while (panel.busy() && timer.elapsed()<10000) QApplication::processEvents(QEventLoop::AllEvents,50);
      require(!panel.busy(),"dealer requests completed");
      QApplication::processEvents();
    };
    const auto checkGallery = [&](int expectedCount) {
      for (auto* list : board->findChildren<QListWidget*>("dealerModelPreviews")) {
        if (list->count() != expectedCount) continue;
        auto* card = list->parentWidget();
        auto* main = card->findChild<QPushButton*>("dealerMainPreview");
        auto* actions = card->findChild<QWidget*>("dealerResultActions");
        auto* settings = card->findChild<QPushButton*>("dealerCompactSettings");
        auto* receipt = card->findChild<QLabel*>("dealerResultStatus");
        const auto* retry = card->findChild<QPushButton*>("dealerResubmit");
        require(retry->size() == settings->size() && retry->height() == 25, "dealer action buttons share dimensions");
        // The result row must surface both elapsed time and the estimated cost, not just time.
        require(receipt->text().contains(QStringLiteral("费用")) || receipt->text().contains(QStringLiteral("Cost")),
                "dealer result row shows the estimated cost alongside elapsed time");
        QApplication::processEvents();
        const auto verticallyFits = main->geometry().bottom() < actions->y() &&
                                   receipt->mapTo(card, receipt->rect().bottomLeft()).y() < main->y();
        const int centerOffset = actions->geometry().center().x() - main->geometry().center().x();
        if (!(main->isVisible() && actions->isVisible() && receipt->isVisible() &&
              (expectedCount > 1) == list->isVisible() && verticallyFits && std::abs(centerOffset) <= 1)) {
          qInfo() << "dealer layout" << expectedCount << card->geometry()
                  << main->geometry() << actions->geometry() << receipt->geometry()
                  << main->isVisible() << actions->isVisible() << receipt->isVisible() << list->isVisible() << centerOffset;
          if (const auto dir = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !dir.isEmpty())
            board->grab().save(dir + "/dealer-layout-failure.png");
          throw std::runtime_error("main preview, centered actions and receipt fit on the card");
        }
        if (expectedCount > 1) {
          list->doItemsLayout();
          const auto first = list->visualItemRect(list->item(0));
          const auto last = list->visualItemRect(list->item(expectedCount - 1));
          require(first.top()==last.top() && first.right()<last.left() &&
                  list->viewport()->rect().contains(last), "all thumbnails fit side by side");
        }
        const int actionY = actions->y();
        settings->click();
        QApplication::processEvents();
        require(actions->y() == actionY, "card actions retain their vertical position when switching to settings");
        require(!main->isVisible() && card->findChild<QWidget*>("dealerModelSettings")->isVisible(),
                "back to settings reveals the controls and hides the gallery");
        settings->click();
        require(main->isVisible(), "existing results can be shown again");
        return list;
      }
      throw std::runtime_error("missing result gallery");
    };
    auto* results = checkGallery(2);
    auto* single = checkGallery(1);
    const auto checkAlignment = [board, single](QListWidget* other) {
      QApplication::processEvents();
      const auto bounds = [board](QListWidget* list, const char* name) {
        const auto* widget = list->parentWidget()->findChild<QWidget*>(name);
        return QRect(widget->mapTo(board, QPoint()), widget->size());
      };
      for (const auto* name : {"dealerMainPreview", "dealerResultActions", "dealerResultStatus"}) {
        const auto left = bounds(other, name);
        const auto right = bounds(single, name);
        if (left.top() != right.top() || left.height() != right.height())
          throw std::runtime_error(QStringLiteral("%1 must align: y=%2/%3, height=%4/%5")
              .arg(QString::fromLatin1(name)).arg(left.top()).arg(right.top())
              .arg(left.height()).arg(right.height()).toStdString());
      }
    };
    checkAlignment(results);
    const auto rankOf = [](QListWidget* list) { return list->parentWidget()->findChild<QLabel*>("dealerResultRank"); };
    require(rankOf(results)->isVisible(), "simultaneous results show a rank");
    const auto capture = [&](const QString& name) {
      const auto path = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if (path.isEmpty()) return;
      for (auto style : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(style,false);
        QEventLoop settle;
        QTimer::singleShot(470,&settle,&QEventLoop::quit);
        settle.exec();
        board->grab().save(path + "/" + name + (style==ColorSchemePreference::Light ? "-light.png" : "-dark.png"));
      }
    };
    capture("results-two");
    results->setCurrentRow(1);
    board->close();
    QApplication::processEvents();
    require(!board->isVisible(), "dealer window closed");
    panel.findChild<QPushButton*>("imageDispatchModels")->click();
    QApplication::processEvents();
    require(panel.findChild<QDialog*>("dealerResults") == board && board->isVisible() &&
            results->isVisible() && results->currentRow()==1, "reopened dealer keeps the previous results and selected image");
    results->parentWidget()->findChild<QPushButton*>("dealerMainPreview")->click();
    auto* preview = dynamic_cast<ZoomableImagePreview*>(board->findChild<QWidget*>("dealerResultImage"));
    require(preview && preview->isVisible() &&
            preview->image() == results->item(1)->data(Qt::UserRole + 1).value<QImage>(),
            "main image opens the selected full-resolution result on click");
    require(std::as_const(window).document().layers().size() == before + 2, "selecting a thumbnail and previewing do not insert layers");
    preview->window()->findChild<QPushButton*>("dealerInsertPreview")->click();
    require(std::as_const(window).document().layers().size() == before + 3, "explicit insertion adds one selected result layer");
    if (qEnvironmentVariableIsSet("PATCHY_TEST_DEALER_EXTENDED")) {
      require(rankOf(results)->text().contains('2'), "rank follows receipt order");
      for (int count : {3, 4}) {
        auto* card = results->parentWidget();
        auto* settings = card->findChild<QPushButton*>("dealerCompactSettings");
        settings->click();
        for (auto* group : card->findChildren<QButtonGroup*>())
          if (group->button(4) && group->button(2)) group->button(count)->click();
        card->findChild<QPushButton*>("dealerResubmit")->click();
        waitForResults();
        results = checkGallery(count);
        require(!rankOf(results)->isVisible(), "single resubmission has no competition rank");
        checkAlignment(results);
        capture(QStringLiteral("results-%1").arg(count));
      }
      single->parentWidget()->findChild<QCheckBox*>()->setChecked(false);
      board->findChild<QPushButton*>("dealerSubmit")->click();
      waitForResults();
      results = checkGallery(4);
      require(!rankOf(results)->isVisible() && !rankOf(single)->isVisible(),
              "one eligible card in a new deal has no rank and clears old competition badges");
    }
    board->close();
    panel.show_operation(OpenAiImagesDialog::EditTab);
    add->menu()->actions().at(3)->trigger();
    require(panel.findChild<QLineEdit*>("imageServiceModel")->text()=="qwen-image-2.1-turbo","Qwen edit account preset");
    auto* qwen=panel.findChild<QCheckBox*>(QStringLiteral("imageAccountCheck%1").arg(providers->currentIndex()));
    panel.show_operation(OpenAiImagesDialog::RemoveTab);
    if(!qwen->isChecked())qwen->click();
    panel.show_operation(OpenAiImagesDialog::EditTab);
    require(!qwen->isChecked(),"editing recalls its own model selection");
    panel.show_operation(OpenAiImagesDialog::RemoveTab);
    require(qwen->isChecked(),"removal recalls Qwen");
    std::cout<<"PASS named accounts execute independently"<<std::endl;
  }
  static void check_dealer_card_files(const QString& dir) {
    using namespace dealer_card;
    require(default_filename("seed") == "seed-C.webp" && front_filename("seed") == "front-seed.png",
            "Doubao has one fixed C card and retains its existing control-side frame");
    for (const QString id : {"openai", "grok", "claude", "deepseek", "mimo", "qwen", "hunyuan", "gemini",
                             "kimi", "glm", "minimax", "flux", "baidu", "relay"}) {
      require(default_filename(id) == "dealer-default-" + id + ".webp", "each model has a fixed package filename");
      require(candidate_path(dir, id).isEmpty(), "no other model discovers the Doubao candidate");
    }
    require(front_filename("relay") == "front-relay-C.png", "relay front ornament is fixed, not taken from a back variant");
    const auto local = QDir(dir).filePath(to_qstring(std::filesystem::path(patchy::test::kUnicodeDirName)));
    require(QDir().mkpath(local), "create Unicode folder for dealer images");
    const auto candidate = candidate_path(local, "seed");
    require(candidate == local + "/dealer-card-candidates/seed/original-seed-C-revised.webp" &&
            candidate_path({}, "seed").isEmpty() && read_local(candidate).isNull(),
            "Doubao candidate is only discovered under explicit app data, not from the package");
    const auto seat = custom_path(local, "account/seed");
    const auto otherSeat = custom_path(local, "account/openai");
    const auto source = QDir(local).filePath(to_qstring(std::filesystem::path(patchy::test::kUnicodeCombinedStem)) + ".png");
    QImage original(68, 95, QImage::Format_ARGB32);
    original.fill(Qt::blue);
    require(original.save(source, "PNG"), "write Unicode card fixture");
    const auto payload = read_local_payload(source);
    const auto imported = read_local(source);
    require(!payload.isEmpty() && imported == decode_single_image(payload) &&
            imported.size() == original.size() && imported.pixelColor(0, 0) == Qt::blue,
            "Unicode file import uses the same byte decoder as HTTPS and preserves the printed edge");
    require(save_custom(seat, imported) && read_local(seat).pixelColor(0, 0) == Qt::blue &&
            read_local(otherSeat).isNull() && !save_custom(seat, {}) && !read_local(seat).isNull(),
            "only the chosen seat receives an atomic local override; invalid input leaves it unchanged");
    require(QDir().mkpath(QFileInfo(candidate).absolutePath()) && original.save(candidate, "WEBP") &&
            !read_local(candidate).isNull() && restore_custom(seat) && read_local(seat).isNull() &&
            restore_custom(seat) && !read_local(candidate).isNull(),
            "restore removes only the override and never the optional candidate");
    const auto encodePng = [](const QSize size) {
      QImage image(size, QImage::Format_RGB32);
      image.fill(Qt::white);
      QByteArray bytes;
      QBuffer buffer(&bytes);
      buffer.open(QIODevice::WriteOnly);
      image.save(&buffer, "PNG");
      return bytes;
    };
    require(decode_single_image(encodePng(QSize(16, 16))).size() == QSize(16, 16) &&
            decode_single_image(encodePng(QSize(max_edge + 1, 1))).isNull() &&
            decode_single_image(encodePng(QSize(max_edge, 3000))).isNull() &&
            decode_single_image(QByteArray(max_bytes + 1, '\0')).isNull() &&
            decode_single_image("<svg xmlns=\"http://www.w3.org/2000/svg\"/>").isNull() &&
            decode_single_image("PK\x03\x04").isNull(),
            "card data is content-validated and bounded by bytes, side and total pixels");
    require(download_url(" https://cards.example:8443/image?token=sample ").host() == "cards.example" &&
            download_url("http://cards.example/a").isEmpty() && download_url("file:///card.png").isEmpty() &&
            download_url("https://user:secret@cards.example/a").isEmpty() &&
            download_url("https://cards.example/a#part").isEmpty() && download_url({}).isEmpty(),
            "only an explicit, credential-free direct HTTPS address is accepted");
    std::puts("PASS dealer card names, private candidate, Unicode import, reset, decode limits and HTTPS policy");
  }

  static void check_unconfigured_card(const QString& dir) {
    check_dealer_card_files(dir);
    qunsetenv("OPENAI_API_KEY");
    qunsetenv("ARK_API_KEY");
    MainWindow window;
    QImage input(64, 64, QImage::Format_RGB32);
    input.fill(Qt::white);
    const auto path = dir + "/card.png";
    require(input.save(path), "write a document for the dealer");
    window.open_command_line_files({path});
    OpenAiImagesDialog panel(&window, &window, true);
    panel.show_operation(OpenAiImagesDialog::CreateTab);
    panel.findChild<QPushButton*>("imageDispatchModels")->click();
    auto* board = panel.findChild<QDialog*>("studioDealer");
    require(board && board->isVisible(), "open dealer with no API keys");
    auto* submit = board->findChild<QPushButton*>("dealerSubmit");
    require(!board->findChild<QPushButton*>("dealerStyle_") && !board->findChild<QPushButton*>("dealerStyle_junior"),
            "legacy theme-following card style controls are gone");
    QImage artwork;
    QString seatId;
    for (auto theme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(theme, false);
      QApplication::processEvents();
      bool tested = false;
      for (auto* card : board->findChildren<QFrame*>("dealerModel")) {
        auto* check = card->findChild<QCheckBox*>();
        auto* back = card->findChild<QWidget*>("dealerCardBack");
        if (!card->isVisible() || !back || !back->isVisible() || check->isEnabled()) continue;
        const auto id = card->property("dealerSeatId").toString();
        const auto sample = back->grab().toImage();
        const auto interior = sample.copy(sample.rect().adjusted(sample.width()/5, sample.height()/5,
                                                                 -sample.width()/5, -sample.height()/5));
        require(!interior.isNull(), "grab artwork inside its theme-painted margins");
        if (artwork.isNull()) {
          artwork = interior;
          seatId = id;
          app_settings().setValue("imageServices/deckSeries", "junior");
          app_settings().setValue("imageServices/dealerStyle/" + id, "original-seed-C-revised");
        } else {
          require(seatId == id && artwork == interior, "theme switches and old style settings cannot replace the same card back");
        }
        for (bool front : {true, false}) {
          const QPoint point(card->width()/2, card->height()/16);
          auto* target = card->childAt(point);
          if (!target) target = card;
          const QPoint global = card->mapToGlobal(point);
          for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
            QMouseEvent click(type, target->mapFromGlobal(global), global, Qt::LeftButton,
                              type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(target, &click);
          }
          QElapsedTimer timer;
          timer.start();
          do { QApplication::processEvents(); } while (timer.elapsed() < 500);
          require(back->isHidden() == front, "unconfigured card flips in both directions");
          check->click();
          require(!check->isEnabled() && !check->isChecked() && !submit->isEnabled(),
                  "previewing a card without a key cannot select or submit it");
          require(!board->grab().isNull(), "render the flipped card");
        }
        tested = true;
        break;
      }
      require(tested, "found a visible unconfigured illustrated card");
    }
    std::puts("PASS unconfigured card flips both ways, stays unchecked, and cannot deal in light and dark");
  }

  static void check_dispatch(const QString& dir) {
    const QUrl url(qEnvironmentVariable("PATCHY_OPENAI_BASE_URL"));
    require(url.host() == "127.0.0.1" && url.scheme() == "http", "loopback fixture required");
    openai::set_key_store_factory_for_testing([dir] { return openai::make_file_key_store(dir + "/mock-keys"); });
    MainWindow window;
    QImage input(64,64,QImage::Format_RGB32);
    input.fill(Qt::white);
    app_settings().setValue("aiResults/blur", true);
    app_settings().setValue("aiResults/usm", true);
    const auto path = dir + "/dispatch.png";
    require(input.save(path), "write dispatch fixture");
    window.open_document_path(path);
    const auto before = std::as_const(window.document()).layers().size();
    OpenAiImagesDialog tool(&window, &window, true);
    tool.show_operation(OpenAiImagesDialog::CreateTab);
    tool.findChild<QLineEdit*>("openAiImagesKeyEdit")->setText("loopback-test");
    tool.findChild<QPlainTextEdit*>("openAiImagesPromptEdit")->setPlainText("fixture prompt");
    auto* dealer = tool.findChild<QPushButton*>("imageDispatchModels");
    bool verifiedDesign = false;
    bool submittedAgain = false;
    app_settings().setValue("studio/popupPosition","anchor");
    app_settings().setValue("imageServices/dealerSeatOrder",QStringList{"imageAccounts/0/gpt-image-2.6-sunburst","imageAccounts/0/gpt-image-2.6-flare"});
    app_settings().setValue("imageServices/dealerSeatCount",2);
    QTimer::singleShot(20, [&] {
      auto* dialog = tool.findChild<QDialog*>("studioDealer");
      if (!dialog) return;
      const auto area = dialog->frameGeometry().adjusted(-12, -35, 12, 35);
      const auto anchor = dealer->mapToGlobal(QPoint(dealer->width()-1, dealer->height()));
      auto* credit = dialog->findChild<QLabel*>("dealerCredit");
      verifiedDesign = !dialog->isModal() && dialog->windowFlags().testFlag(Qt::WindowCloseButtonHint) && area.intersects(QRect(anchor-QPoint(40,60),QSize(81,121))) && !credit && dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->text() == QCoreApplication::translate("patchy::ui::OpenAiImagesDialog","Deal") &&
                       (dialog->windowTitle() == dealer->text() || dialog->accessibleName() == dealer->text());
      QList<QFrame*> cards;
      for (auto* card : dialog->findChildren<QFrame*>("dealerModel")) {
        auto* choice = card->findChild<QCheckBox*>();
        if (!card->isHidden() && choice && choice->isEnabled() && choice->accessibleName().startsWith("gpt-image"))
          cards.append(card);
      }
      auto* prompt=dialog->findChild<QPlainTextEdit*>("dealerPrompt");
      tool.add_reference_for_testing(input, "test reference");
      auto* referenceView = dialog->findChild<QListView*>("dealerReferences");
      require(referenceView && referenceView->model()->rowCount()==1 && !referenceView->isHidden(),
              "shared reference thumbnail in dealer");
      const auto original=prompt->toPlainText();
      prompt->clear();
      QInputMethodEvent compose(QStringLiteral("pin"),{});
      QApplication::sendEvent(prompt,&compose);
      require(prompt->height()>=100 && prompt->placeholderText().isEmpty(),"dealer prompt reserves space and hides the IME hint");
      QInputMethodEvent commit;
      commit.setCommitString(QStringLiteral("拼"));
      QApplication::sendEvent(prompt,&commit);
      require(!prompt->placeholderText().isEmpty() && prompt->toPlainText()==QStringLiteral("拼"),"IME commits and restores prompt hint");
      prompt->setPlainText(original);
      const auto capture=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if (!capture.isEmpty()) dialog->grab().save(capture+"/dealer.png");
      require(cards.size() == 2,"two eligible model cards are visible");
      for (int i = 0; i < 2; ++i) {
        auto* check = cards[i]->findChild<QCheckBox*>();
        check->setChecked(false);
        auto* blank = cards[i]->findChild<QLabel*>("dealerPreviewSpace");
        const QPointF at = blank->rect().center();
        QMouseEvent press(QEvent::MouseButtonPress, at, blank->mapToGlobal(at.toPoint()),
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, at, blank->mapToGlobal(at.toPoint()),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(blank, &press);
        QApplication::sendEvent(blank, &release);
        require(check->isChecked(),"blank card area selects the model");
        cards[i]->findChild<QPushButton*>(QStringLiteral("dealerCount%1").arg(i+1))->click();
        require(check->isChecked(),"count button does not toggle its model");
      }
      auto* submit=dialog->findChild<QPushButton*>("dealerSubmit");
      submit->click();
      QList<QPushButton*> cancel;
      for (auto* card : cards) cancel.append(card->findChild<QPushButton*>("dealerCancelTask"));
      auto* all=dialog->findChild<QPushButton*>("dealerCancelAll");
      require(cancel.size()>=2 && !cancel[0]->isHidden() && !all->isHidden(),"dealer cancellation controls appear");
      const auto countdown=QCoreApplication::translate("patchy::ui::OpenAiImagesDialog","Sending in %1 s…").arg(3);
      const auto statuses=dialog->findChildren<QLabel*>();
      require(std::ranges::any_of(statuses,[&](auto* label){return label->text()==countdown;}),"default three-second countdown");
      cancel[0]->click();
      require(tool.busy() && cancel[0]->isHidden() && !cancel[1]->isHidden(),"cancel one preserves the other model");
      all->click();
      require(!tool.busy() && all->isHidden() && submit->isEnabled(),"cancel all enables resubmission");
      QTimer::singleShot(3300,dialog,[submit, &submittedAgain] {
        app_settings().setValue("imageServices/delaySeconds",2);
        submit->click();
        submittedAgain = true;
      });
    });
    tool.show();
    dealer->click();
    QEventLoop prepare;
    QTimer::singleShot(3600,&prepare,&QEventLoop::quit);
    prepare.exec();
    require(verifiedDesign, "dealer popover is anchored to the AI control and credits its inspiration");
    QElapsedTimer timer;
    timer.start();
    while ((!submittedAgain || tool.busy()) && timer.elapsed() < 15000)
      QApplication::processEvents(QEventLoop::AllEvents, 50);
    require(!tool.busy() && std::as_const(window.document()).layers().size() == before+2,
            "separate result layer per model");
    const auto saved_results = psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(std::as_const(window).document()));
    const auto with_treatment = std::ranges::count_if(saved_results.layers(), [](const Layer& layer) {
      const auto* stack = layer.smart_filter_stack();
      return layer_is_smart_object(layer) && stack && stack->entries.size() == 2 &&
             stack->entries[0].kind == SmartFilterKind::GaussianBlur && stack->entries[1].kind == SmartFilterKind::UnsharpMask;
    });
    require(with_treatment == 2, "every model output preserves both editable filters in the PSD");
    auto* results = tool.findChild<QDialog*>("dealerResults");
    require(results && results->isVisible(), "model result window visible");
    int thumbnails=0;
    for(auto* list : results->findChildren<QListWidget*>()) thumbnails+=list->count();
    require(thumbnails==3,"three previews across both models");
    auto* multiple = results->findChildren<QListWidget*>().back();
    for (auto* tiles : results->findChildren<QListWidget*>()) if (tiles->count()==2) multiple=tiles;
    require(multiple->count()==2,"model has two candidates");
    multiple->doItemsLayout();
    const QRect firstTile = multiple->visualItemRect(multiple->item(0));
    const QRect secondTile = multiple->visualItemRect(multiple->item(1));
    require(firstTile.top()==secondTile.top() && firstTile.right()<secondTile.left() &&
            multiple->viewport()->rect().contains(secondTile), "two results fit side by side");
    emit multiple->itemClicked(multiple->item(1));
    require(!QApplication::activeModalWidget(),"candidate previews in canvas");
    multiple->item(0)->setSelected(true);
    multiple->item(1)->setSelected(true);
    results->findChild<QPushButton*>("dealerInsertResults")->click();
    require(std::as_const(window).document().layers().size()==before+4,"both candidates inserted independently");
    const auto handoff=qEnvironmentVariable("PATCHY_TEST_DEALER_HANDOFF");
    require(!handoff.isEmpty(),"in-flight cancellation fixture available");
    app_settings().setValue("imageServices/delaySubmission",false);
    results->findChild<QPlainTextEdit*>()->setPlainText("in-flight cancellation");
    results->findChild<QPushButton*>("dealerSubmit")->click();
    timer.restart();
    while (!QFile::exists(handoff+"/received") && timer.elapsed()<6000)
      QApplication::processEvents(QEventLoop::AllEvents,40);
    require(QFile::exists(handoff+"/received"),"both model requests reached the fixture");
    const auto cancelButtons = results->findChildren<QPushButton*>("dealerPreviewCancel");
    const auto pending = std::ranges::find_if(cancelButtons, [](auto* button) { return !button->isHidden(); });
    require(pending != cancelButtons.end(),"a running model is cancellable");
    (*pending)->click();
    QFile release(handoff+"/release");
    require(release.open(QIODevice::WriteOnly),"release model responses");
    release.close();
    timer.restart();
    while (tool.busy() && timer.elapsed()<6000) QApplication::processEvents(QEventLoop::AllEvents,40);
    require(!tool.busy() && std::as_const(window.document()).layers().size()==before+5,
            "only the uncancelled model adds a layer after both requests were sent");
    std::cout << "PASS concurrent model results on separate layers" << std::endl;
  }
  static void check_result_masks(const QString& dir) {
    MainWindow w;
    QImage image(80,80,QImage::Format_RGB32);
    image.fill(Qt::white);
    const QString path=dir+"/mask-source.png";
    require(image.save(path),"save source");
    w.open_document_path(path);
    const auto source=*w.document().active_layer_id();
    const auto target=w.duplicate_layers({source}).front();
    QImage coverage(80,80,QImage::Format_Grayscale8);
    coverage.fill(255);
    const auto owner=w.openai_target_session_id();
    LayerId generated{};
    require(w.add_openai_generated_layers(owner, {image}, "移除\n信号塔", false, &generated, "gpt-image-2") == 1,
            "insert a named result");
    require(w.convert_layers_to_smart_object({generated}), "convert the result to a smart object");
    const auto* result = std::as_const(w).document().find_layer(generated);
    require(result && result->name() == "gpt-移除 信号塔" &&
            result->metadata().at(kLayerMetadataCustomLabel) == "#ffc4fc", "smart result retains name and color");
    QPoint origin(0,0);
    for(auto id:{source,target})
      w.remember_ai_blend(owner,id,{coverage,QRect(origin,coverage.size()),4,true,false,*w.openai_layer_revision(owner,id), {}, {}, {}});
    OpenAiImagesDialog panel(&w,&w,true);
    auto* slider=panel.findChild<QSlider*>("openAiImagesDeepBlendSlider");
    w.document().set_active_layer(target);
    slider->setValue(75);
    QEventLoop wait; QTimer::singleShot(400,&wait,&QEventLoop::quit); wait.exec();
    const auto& doc=std::as_const(w).document();
    require(doc.find_layer(target)->mask().has_value() && !doc.find_layer(source)->mask(),"deep blend affects second layer alone");
    {
      const QRect region(12, 10, 56, 58);
      QImage whole(region.size(), QImage::Format_Grayscale8);
      whole.fill(255);
      w.remember_ai_blend(owner, generated, {whole, region, 4, false, true,
                                           *w.openai_layer_revision(owner, generated), {}, {}, {}});
      auto* edge = panel.findChild<QSlider*>("openAiImagesEdgeBlendSlider");
      const auto settle = [&] {
        QTimer::singleShot(150, &wait, &QEventLoop::quit);
        wait.exec();
      };
      w.document().set_active_layer(generated);
      slider->setValue(0);
      edge->setValue(0);
      settle();
      require(!doc.find_layer(generated)->mask(), "zero blend preserves an unmasked whole-image result");
      edge->setValue(100);
      settle();
      const auto alpha = [&](QPoint point) {
        const auto& mask = *doc.find_layer(generated)->mask();
        return *mask.pixels.pixel(point.x() - mask.bounds.x, point.y() - mask.bounds.y);
      };
      const QPoint border = region.topLeft() + QPoint(0, 24);
      const QPoint hand = region.center();
      require(doc.find_layer(generated)->mask().has_value() && alpha(border) > 0 &&
                  alpha(border) < alpha(hand) && alpha(hand) == 255,
              "edge slider fades the perimeter of a whole result at its document offset");
      auto& painted = *w.document().find_layer(generated)->mask();
      *painted.pixels.pixel(hand.x() - painted.bounds.x, hand.y() - painted.bounds.y) = 32;
      slider->setValue(100);
      settle();
      require(alpha(border) == 0 && alpha(hand) == 32,
              "deep blend changes the perimeter after manual painting and preserves the painted pixel");
      edge->setValue(0);
      slider->setValue(0);
      settle();
      require(alpha(border) == 255 && alpha(hand) == 32,
              "returning both blend sliders to zero preserves the hand-edited mask");
    }
    w.document().set_active_layer(target);
    w.transfer_layer_mask(target,source,true);
    require(doc.find_layer(source)->mask().has_value(),"copy creates destination mask");
    const auto revision=doc.find_layer(source)->content_revision();
    QTimer::singleShot(0,[]{ if(auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->reject(); });
    w.transfer_layer_mask(target,source,true);
    require(revision==doc.find_layer(source)->content_revision(),"cancel preserves destination mask");
    w.undo();
    require(!doc.find_layer(source)->mask() && doc.find_layer(target)->mask(),"undo copy retains original mask");
    w.document().set_active_layer(target);
    w.new_color_adjustment_group(true);
    require(doc.find_layer(*doc.active_layer_id())->clipped(),"Color Master clips to selected layer");
    const auto capture=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    if (!capture.isEmpty()) {
      w.show();
      auto* controls=w.build_color_properties();
      controls->setParent(&w,Qt::Tool);
      controls->resize(350,480);controls->show();
      for(auto scheme:{ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(scheme,false);
        QApplication::processEvents();
        require(controls->findChildren<QSlider*>().size()==9,"nine Color Master sliders");
        const auto suffix=scheme==ColorSchemePreference::Dark ? "/color-master-dark.png" : "/color-master-light.png";
        require(controls->grab().save(capture+suffix),"render Color Master");
      }
      controls->close();
      w.document().set_active_layer(target);
      w.convert_to_smart_object();
      const auto smart=*w.document().active_layer_id();
      for(auto scheme:{ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(scheme,false);
        bool captured=false;
        QTimer probe;
        QObject::connect(&probe,&QTimer::timeout,&w,[&] {
          for (auto* widget:QApplication::topLevelWidgets()) {
            auto* dlg=qobject_cast<QDialog*>(widget);
            if (!dlg || !dlg->isVisible() || dlg==&panel) continue;
            const auto suffix=scheme==ColorSchemePreference::Dark ? "/unsharp-dark.png" : "/unsharp-light.png";
            captured=dlg->findChildren<QSlider*>().size()==4 && dlg->grab().save(capture+suffix);
            dlg->reject();
            break;
          }
        });
        probe.start(100);
        w.unsharp_mask_smart_filter_dialog(smart);
        probe.stop();
        require(captured,"render four Unsharp Mask sliders");
      }
      w.document().set_active_layer(source);
      const std::pair<const char*,void (MainWindow::*)()> dialogs[]={
        {"levels",&MainWindow::levels_dialog},{"exposure",&MainWindow::exposure_dialog},
        {"color-balance",&MainWindow::color_balance_dialog},{"vibrance",&MainWindow::vibrance_dialog},
        {"hue-saturation",&MainWindow::hue_saturation_dialog}};
      for (const auto& [name,open]:dialogs) {
        for(auto scheme:{ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
          ThemeManager::instance().set_preference(scheme,false);
          QTimer probe;
          bool captured=false;
          QObject::connect(&probe,&QTimer::timeout,&w,[&] {
            for(auto* widget:QApplication::topLevelWidgets()) {
              auto* dlg=qobject_cast<QDialog*>(widget);
              if (!dlg || !dlg->isVisible() || dlg==&panel) continue;
              const auto suffix=scheme==ColorSchemePreference::Dark?"-dark.png":"-light.png";
              captured=dlg->grab().save(capture+"/"+name+suffix);
              dlg->reject();
              break;
            }
          });
          probe.start(100);
          (w.*open)();
          require(captured,name);
        }
      }
    }
    std::cout<<"PASS selected result blending, copied mask, replacement cancellation, undo and clipped Color Master"<<std::endl;
  }
  static void check_review(const QString& dir) {
    MainWindow w;
    w.show();
    auto* controls=w.findChild<QAction*>("studioInterfaceSettings");
#ifdef Q_OS_MACOS
    require(controls,"interface settings action");
    auto* up=w.hotkey_registry_.find_command("studio.ui_scale_up");
    require(up && !up->action->shortcuts().isEmpty(),"registered zoom command");
#endif
    auto* testSpin=new QDoubleSpinBox(&w);testSpin->setSingleStep(.25);testSpin->setValue(5);
    const auto wheel=[&](Qt::KeyboardModifiers mods,int delta){
      QWheelEvent step(QPointF(1,1),QPointF(1,1),{},QPoint(0,delta),Qt::NoButton,mods,Qt::NoScrollPhase,false);
      QApplication::sendEvent(testSpin,&step);
    };
    wheel(Qt::NoModifier,120);wheel(Qt::ShiftModifier,-120);
    require(testSpin->value()==4,"fine and five-step wheel");
    testSpin->setMinimum(-100);
    for (int i=0; i<3; ++i) wheel(Qt::ShiftModifier,-120);
    require(testSpin->value()==-1,"sustained Shift wheel accelerates to ten steps");
    QImage ref(2532, 1170, QImage::Format_RGB32);
    ref.fill(Qt::white);
    const auto f = dir + "/sample.png";
    require(ref.save(f), "write image");
    w.open_document_path(f);
    const auto original = qimage_from_document(w.document(), true);
    ProofWatermark sampleMark;
    bool previewFits=false;
    QTimer::singleShot(100,[&] {
      auto* d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d) return;
      const auto* sample=d->findChild<QWidget*>("watermarkPhotoPreview");
      int buttons=0;
      for (auto* b : d->findChildren<QPushButton*>()) if (b->property("presetValue").isValid()) ++buttons;
      previewFits=sample && sample->height()>250 && std::abs(sample->width()*2/3-sample->height())<6 && buttons==9;
      const auto out=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if (!out.isEmpty()) d->grab().save(out+"/watermark-zh.png");
      auto* language = d->findChild<QPushButton*>("proofPresetLanguage");
      require(language && language->text() == "English", "watermark offers English presets");
      language->click();
      require(language->text() == "简体中文", "watermark offers returning to Chinese presets");
      if (!out.isEmpty()) d->grab().save(out+"/watermark-en.png");
      d->reject();
    });
    edit_proof_watermark(&w,sampleMark);
    require(previewFits,"watermark sample fits entire 3:2 photo at readable size");
    bool drove = false;
    QTimer::singleShot(0, [&] {
      auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dlg)
        return;
      auto *preset = dlg->findChild<QPushButton *>("imageSizeSet300Ppi");
      auto *units = dlg->findChild<QComboBox *>("imageSizeResolutionUnitCombo");
      dlg->findChild<QDoubleSpinBox *>("imageSizeWidthSpin")->setValue(800);
      units->setCurrentIndex(units->findData(2.54));
      auto* wu = dlg->findChild<QComboBox*>("imageSizeWidthUnitCombo");
      auto* hu = dlg->findChild<QComboBox*>("imageSizeHeightUnitCombo");
      auto* resample = dlg->findChild<QCheckBox*>("imageSizeResampleCheck");
      auto* resolution = dlg->findChild<QDoubleSpinBox*>("imageSizeResolutionSpin");
      drove = wu && hu;
      for (int i = 0; drove && i < wu->count(); ++i) {
        resample->setChecked(true);
        wu->setCurrentIndex(i);
        preset->click();
        drove = !resample->isChecked() && wu->currentIndex() == i && hu->currentIndex() == i &&
                units->currentData().toDouble() == 2.54 && std::abs(resolution->value() - 300.0 / 2.54) < 0.01;
      }
      dlg->accept();
    });
    w.findChild<QAction *>("imageSizeAction")->trigger();
    require(drove && w.document().print_settings().horizontal_ppi == 300 &&
                w.document().print_settings().vertical_ppi == 300 &&
                w.document().width() == 2532 && w.document().height() == 1170 &&
                qimage_from_document(w.document(), true) == original,
            "300 PPI retains original pixels");
    const auto saved = dir + "/resolution.psd";
    require(w.save_document_to_path(saved), "write 300 PPI PSD");
    w.open_document_path(saved);
    auto roundtrip = psd::DocumentIo::read_file(saved.toStdString());
    require(roundtrip.width() == 2532 && roundtrip.height() == 1170 &&
                roundtrip.print_settings().horizontal_ppi == 300,
            "reopen 300 PPI PSD");
    auto *toggle = w.findChild<QToolButton *>("proofWatermarkToggle");
    require(toggle && !toggle->isChecked(), "watermark initially off");
    toggle->click();
    auto mark = ProofWatermarks::instance().current();
    require(mark.enabled && mark.angle == -30 && mark.opacity == 30 &&
                mark.scale == 100,
            "watermark controls");
    const auto clean = WebExportPreviewEngine::prepare(
        w.document(), ImageSaveOptions{}, false, nullptr);
    for (const auto *id :
         {"review", "type", "moon", "wave", "ticket", "frame", "orbit"}) {
      mark.design = id;
      WebExportSettings settings;
      settings.proof = mark;
      auto job = web_export_job(settings, WebExportFormat::Png, ref.size());
      const auto tile = job.proof_tile;
      require(!tile.isNull(), "built-in template exists");
      auto result = WebExportPreviewEngine::encode(w.document(), job, clean);
      require(!result.decoded.isNull() && result.decoded.size() == ref.size(),
              "template encodes at original size");
      const auto rgb = result.decoded.convertToFormat(QImage::Format_RGB32);
      require(rgb != ref, "export contains visible marks");
    }
    require(qimage_from_document(w.document(), true) == original,
            "live layers stay clean");
    mark.design="corner";mark.inks=1|4|16;mark.opacity=100;
    for(int i=0;i<4;++i) {
      mark.corner=i;
      auto restored=ProofWatermark::from_json(mark.json());
      require(restored==mark,"roundtrip mark settings");
      QImage preview(420,200,QImage::Format_ARGB32_Premultiplied);preview.fill(Qt::transparent);
      QPainter painter(&preview);draw_proof_watermark(painter,preview.size(),restored,proof_watermark_tile(restored));painter.end();
      int pixels=0;
      for(int y=0;y<200;++y)for(int x=0;x<420;++x)if(qAlpha(preview.pixel(x,y))) {
        require((x>=210)==bool(i&1) && (y>=100)==bool(i&2),"mark only in chosen corner");++pixels;
      }
      require(pixels>6,"corner mark present");
    }
    toggle->click();
#ifdef Q_OS_MACOS
    QImage receipt(700, 220, QImage::Format_RGB32);
    receipt.fill(Qt::white);
    {
      QPainter p(&receipt);
      QFont font;
      font.setPixelSize(42);
      p.setFont(font);
      p.setPen(Qt::black);
      p.drawText(25, 80, "支付成功");
      p.drawText(25, 160, "Total 41.17");
    }
    QString error;
    const auto text = mac_ocr_lines(receipt, &error).join(" ");
    require(error.isEmpty() && text.contains("41.17") &&
                text.contains("支付成功"),
            "on-device Chinese and decimal OCR");
    show_ocr_clipboard(&w, receipt, "OCR fixture", w.canvas_);
    QList<QPushButton*> words;
    QElapsedTimer deadline;
    deadline.start();
    while (words.isEmpty() && deadline.elapsed() < 8000) {
      QApplication::processEvents(QEventLoop::AllEvents, 50);
      for (auto* button : w.findChildren<QPushButton*>())
        if (button->property("ocrIndex").isValid()) words.push_back(button);
    }
    QApplication::processEvents();
    require(words.size() >= 2, "recognized words are separate buttons");
    words.front()->click();
    require(QApplication::clipboard()->text() == words.front()->text(), "single OCR word copies immediately");
    auto* first = words.front();
    for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseMove, QEvent::MouseButtonRelease}) {
      auto* hit = type == QEvent::MouseButtonPress ? first : words[1];
      const auto global = hit->mapToGlobal(hit->rect().center());
      QMouseEvent event(type, first->mapFromGlobal(global), global,
                        type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                        type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(first, &event);
    }
    require(QApplication::clipboard()->text().startsWith(first->text()) &&
            QApplication::clipboard()->text().endsWith(words[1]->text()), "drag copies multiple OCR words");
    require(mac_word_tokens("支付成功 41.17").join("") == "支付成功 41.17",
            "word splitting preserves punctuation");
#endif
    std::cout << "PASS 2532x1170 at 300 PPI, PSD readback, 8 watermark "
                 "designs, OCR numbers and word tokens"
              << std::endl;
  }
  static void check_tab_image_name(const QString& dir, const QString& fixture) {
    MainWindow window;
    window.show();
    window.open_document_path(fixture);
    const QString original = dir + "/before.psd";
    require(window.save_document_to_path(original), "save disposable PSD for tab naming");
    auto* canvas = window.canvas_;
    QImage plain(24, 24, QImage::Format_RGB32);
    plain.fill(Qt::white);
    const QString other = dir + "/other.png";
    require(plain.save(other), "save blank document");
    window.open_document_path(other);
    auto* tabs = window.document_tabs_;
    auto* bar = tabs->tabBar();
    const int index = tabs->indexOf(canvas);
    require(index >= 0 && tabs->currentIndex() != index, "inactive document tab");
    auto* icon = qobject_cast<QToolButton*>(bar->tabButton(index, QTabBar::RightSide));
    require(icon && icon->isVisible() && !icon->icon().isNull() &&
            icon->toolButtonStyle() == Qt::ToolButtonIconOnly && !icon->toolTip().isEmpty(),
            "visible icon-only tab action with hover guidance");
    for (const bool confirm : {false, true}) {
      bool received = false;
      QTimer poll;
      QObject::connect(&poll, &QTimer::timeout, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        auto* edit = dialog->findChild<QLineEdit*>("renameFileNameEdit");
        if (!edit || !edit->text().startsWith("支付成功_充电_")) return;
        received = QFileInfo::exists(original);
        if (confirm) {
          edit->setText("reviewed");
          dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        } else {
          dialog->reject();
        }
      });
      poll.start(50);
      QTimer timeout;
      timeout.setSingleShot(true);
      QObject::connect(&timeout, &QTimer::timeout, [] {
        if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) dialog->reject();
      });
      timeout.start(20000);
      icon->click();
      require(received, "tab icon automatically recognizes its own canvas before confirmation");
      require(QFileInfo::exists(original) == !confirm && QFileInfo::exists(dir + "/reviewed.psd") == confirm,
              "cancel preserves the name and confirmation applies the edited name");
    }
    require(QFileInfo::exists(other), "other open file preserved");
    std::cout << "PASS tab image naming, inactive PSD, cancel and confirm" << std::endl;
  }

  static void check_layer_display(const QString& fixture) {
    MainWindow window;
    window.resize(1400, 1000);
    window.show();
    window.open_document_path(fixture);
    auto* canvas = window.canvas_;
    require(window.has_active_document(), "open layered PSD");
    auto& doc = window.document();
    const auto& layers = std::as_const(doc).layers();
    const auto group = std::find_if(layers.begin(), layers.end(), [](const Layer& layer) {
      return layer.kind() == LayerKind::Group && !layer.layer_style().empty();
    });
    require(group != layers.end(), "fixture contains styled group");
    LayerId target = 0;
    int widest = 0;
    for (const auto& child : group->children()) {
      if (child.visible() && layer_is_text(child) && child.bounds().width > widest) {
        target = child.id();
        widest = child.bounds().width;
      }
    }
    require(target != 0, "visible text layer in styled group");
    const auto group_id = group->id();
    const auto bounds = std::as_const(doc).find_layer(target)->bounds();
    auto settle = [](int ms) {
      QEventLoop loop;
      QTimer::singleShot(ms, &loop, &QEventLoop::quit);
      loop.exec();
    };
    canvas->fit_to_view();
    canvas->set_show_transform_controls(false);
    const auto top = canvas->widget_position_for_document_point(QPoint(bounds.x, bounds.y));
    const auto bottom = canvas->widget_position_for_document_point(QPoint(bounds.x + bounds.width, bounds.y + bounds.height));
    const QRect area = QRect(top, bottom).normalized().intersected(canvas->rect());
    require(!area.isEmpty(), "target visible on canvas");
    const auto red = [&](QRect sample) {
      const auto image = canvas->grab(sample).toImage().convertToFormat(QImage::Format_RGB32);
      int count = 0;
      for (int y = 0; y < image.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x)
          count += qRed(line[x]) > 180 && qGreen(line[x]) < 90 && qBlue(line[x]) < 90;
      }
      return count;
    };
    window.set_layer_visibility(group_id, true);
    window.set_layer_visibility(target, true);
    settle(400);
    const int shown = red(area);
    const auto revision = [&] { return style_mask_cache_revision(*std::as_const(doc).find_layer(group_id)); };
    const auto visibleRevision = revision();
    window.set_layer_visibility(target, false);
    require(revision() != visibleRevision, "cached group silhouette follows child visibility");
    settle(400);
    const int hidden = red(area);
    std::cout << "red pixels shown=" << shown << " hidden=" << hidden << std::endl;
    require(shown > hidden + 5, "hiding the text updates canvas pixels");
    for (const auto id : {target, group_id}) {
      window.set_layer_visibility(id, true);
      window.set_layer_visibility(id, false);
      window.set_layer_visibility(id, true);
      settle(400);
      require(red(area) == shown, "rapid eye toggles restore canvas colors");
    }
    doc.set_active_layer(target);
    window.select_layers_in_layer_list({target}, target);
    const auto check_drag = [&] {
      require(canvas->begin_free_transform(), "enter text transform");
      settle(300);
      require(red(area) > hidden + 5, "entry preview keeps red overlay");
      const auto quad = canvas->free_transform_quad();
      const auto center = (quad[0] + quad[2]) * 0.5;
      const QPoint shift(0, bounds.height + 20);
      const auto down = canvas->widget_position_for_document_point(center.toPoint());
      const auto moved = canvas->widget_position_for_document_point(center.toPoint() + shift);
      auto send = [&](QEvent::Type type, QPoint pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
        QMouseEvent event(type, pos, canvas->mapToGlobal(pos), button, buttons, Qt::NoModifier);
        QApplication::sendEvent(canvas, &event);
        QApplication::processEvents();
      };
      send(QEvent::MouseButtonPress, down, Qt::LeftButton, Qt::LeftButton);
      send(QEvent::MouseMove, moved, Qt::NoButton, Qt::LeftButton);
      settle(250);
      const int dragged = red(area.translated(moved - down));
      std::cout << "red pixels during drag=" << dragged << std::endl;
      require(dragged > shown / 2 && red(area) < shown / 2, "styled glyphs follow the drag before release");
      send(QEvent::MouseButtonRelease, moved, Qt::LeftButton, Qt::NoButton);
      canvas->cancel_free_transform();
    };
    check_drag();
    // Exercise the other common PSD layout: put the overlay on the text itself.
    const auto style = std::as_const(doc).find_layer(group_id)->layer_style();
    doc.find_layer(group_id)->layer_style() = {};
    doc.find_layer(target)->layer_style() = style;
    canvas->document_changed();
    settle(400);
    check_drag();
    std::cout << "PASS layer display and styled transform" << std::endl;
  }

#ifdef Q_OS_MACOS
  static void check_batch_names(const QString& dir) {
    MainWindow window;
    QImage image(320,120,QImage::Format_RGB32);
    image.fill(Qt::white);
    { QPainter painter(&image); painter.setPen(Qt::black); painter.setFont(QFont("Helvetica",30)); painter.drawText(12,65,"Spring Album"); }
    for (const auto& stem : {"first","second","occupied"})
      require(image.save(dir+"/"+stem+".png"),"batch fixture written");
    window.open_document_path(dir+"/first.png");
    window.open_document_path(dir+"/second.png");
    QMenu menu;
    window.populate_document_context_menu(menu,window.session_for_canvas(window.canvas_)->session_id);
    auto* action=menu.findChild<QAction*>("batchNameOpenDocuments");
    require(action,"tab menu exposes batch naming");
    action->trigger();
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
    require(dialog,"batch naming review dialog opened");
    auto* table=dialog->findChild<QTableWidget*>();
    auto* apply=dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply);
    require(table && table->rowCount()==2,"both open files in review");
    require(apply->isEnabled() && table->item(0,1)->text().isEmpty(), "batch recognition waits for a click");
    dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Retry)->click();
    QElapsedTimer timer;timer.start();
    while(!apply->isEnabled() && timer.elapsed()<30000) QApplication::processEvents(QEventLoop::AllEvents,50);
    require(apply->isEnabled() && !table->item(0,1)->text().isEmpty(),"content generates editable suggestions");
    table->item(0,1)->setText("occupied");
    table->item(1,1)->setText("renamed");
    apply->click();
    require(!table->isRowHidden(0) && !table->item(0,2)->text().isEmpty() && table->isRowHidden(1) &&
            QFileInfo::exists(dir+"/renamed.png"),"collision stays editable and independent row succeeds");
    table->item(0,1)->setText("retried");
    apply->click();
    require(table->isRowHidden(0) && QFileInfo::exists(dir+"/retried.png"),"retry preserves image extension");
    dialog->reject();
    std::cout<<"PASS batch OCR suggestions, two open documents, edit, collision and retry"<<std::endl;
  }
#endif
  static void check_paragraph_insets() {
    MainWindow window;
    window.show();
    window.open_text_paragraph_dialog();
    for (auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme,false);
      QApplication::processEvents();
      const auto directions = window.findChildren<QToolButton*>("studioParagraphDirection");
      auto* vertical = window.findChild<QCheckBox*>("textParagraphVerticalCheck");
      require(directions.size() == 3 && vertical && vertical->isVisible(),
              "paragraph direction and vertical controls are present");
      for (auto* button : directions) {
        require(button->mapToGlobal(QPoint(0, button->height())).y() + 4 <=
                    vertical->mapToGlobal(QPoint(0, 0)).y(),
                "vertical checkbox clears the direction buttons");
      }
      const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if (!capture.isEmpty()) {
        auto* source = window.findChild<QWidget*>("textParagraphDialog");
        source->grab().save(capture + (scheme == ColorSchemePreference::Light ?
                           "/paragraph-light.png" : "/paragraph-dark.png"));
      }
      int total=0;
      for (const char* name : {"studioKinsoku","studioCompression","studioHanging"}) {
        const auto boxes=window.findChildren<QComboBox*>(name);
        require(boxes.size()==3,"three panel entry points per paragraph option");
        for (auto* box:boxes) {
          box->ensurePolished();
          QStyleOptionComboBox option; option.initFrom(box);
          option.rect=QRect(0,0,180,32);
          const auto text=box->style()->subControlRect(QStyle::CC_ComboBox,&option,QStyle::SC_ComboBoxEditField,box);
          const auto arrow=box->style()->subControlRect(QStyle::CC_ComboBox,&option,QStyle::SC_ComboBoxArrow,box);
          std::cout<<name<<" text left="<<text.left()<<" arrow="<<arrow.left()<<std::endl;
          require(text.left()>0 && text.left()<=12 && text.right()<arrow.right(),"paragraph label inset and arrow fit");
          ++total;
        }
      }
      for (auto* spin:window.findChildren<QSpinBox*>("studioMixedGap")) {
        spin->ensurePolished();
        QStyleOptionSpinBox option;option.initFrom(spin);option.rect=QRect(0,0,180,32);
        option.buttonSymbols=spin->buttonSymbols();option.frame=spin->hasFrame();
        const auto text=spin->style()->subControlRect(QStyle::CC_SpinBox,&option,QStyle::SC_SpinBoxEditField,spin);
        std::cout<<"mixed gap text left="<<text.left()<<std::endl;
        require(spin->buttonSymbols()==QAbstractSpinBox::NoButtons && text.left()>0 && text.left()<=12,"percentage inset and absent steppers");
        auto* adjacent = spin->parentWidget()->findChild<QComboBox*>("studioHanging");
        require(adjacent, "Han–Latin spacing has adjacent punctuation field");
        if (spin->isVisibleTo(spin->window())) {
          std::cout << "Han–Latin / punctuation height: " << spin->height() << " / " << adjacent->height() << std::endl;
          require(std::abs(adjacent->height()-spin->height()) <= 1,
                  "Han–Latin spacing matches adjacent field height");
        }
        ++total;
      }
      require(total==12,"twelve paragraph fields per scheme");
    }
    std::cout<<"PASS twelve paragraph controls in both color schemes"<<std::endl;
  }

  static void check_latest_controls() {
    MainWindow w;
    w.resize(1300, 830);
    w.show();
    const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme, false);
      QApplication::processEvents();
      bool rows_match = false;
      QTimer::singleShot(0, &w, [&] {
        auto* box = w.findChild<QMessageBox*>("saveChangesMessageBox");
        if (!box) return;
        const auto row = [box](QMessageBox::StandardButton id) {
          return box->button(id)->mapTo(box, QPoint()).y();
        };
        const auto question = row(QMessageBox::Save);
        const auto files = row(QMessageBox::Retry);
        rows_match = files < question && files == row(QMessageBox::SaveAll) &&
                     question == row(QMessageBox::Discard) && question == row(QMessageBox::Cancel);
        if (!capture.isEmpty())
          box->grab().save(capture + (scheme == ColorSchemePreference::Light
              ? "/close-two-rows-light.png" : "/close-two-rows-dark.png"));
        box->button(QMessageBox::Cancel)->click();
      });
      const auto response = show_save_changes_message(&w, QStringLiteral("Patchy Pro"),
          QStringLiteral("Save changes to Sample document with a long name.psd?"),
          QMessageBox::Retry | QMessageBox::SaveAll | QMessageBox::Discard | QMessageBox::Cancel | QMessageBox::Save,
          {});
      require(rows_match && response == QMessageBox::Cancel, "close dialog displays two plus three buttons");
    }
    ThemeManager::instance().set_preference(ColorSchemePreference::Light, false);
    Document d(640, 240, PixelFormat::rgba8());
    d.add_pixel_layer("Base", PixelBuffer(640, 240, PixelFormat::rgba8()));
    w.add_document_session(std::move(d), "Controls");
    const auto active = w.document().active_layer_id();
    require(active.has_value(), "test opens with a selected layer");
    for (auto* surface : {static_cast<QWidget*>(w.canvas_), static_cast<QWidget*>(w.layer_list_)}) {
      for (int press = 0; press < 3; ++press) {
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(surface, &escape);
        require(w.document().active_layer_id() == active, "repeated Escape keeps the active layer");
      }
    }
    w.activate_tool(CanvasTool::Rectangle);
    w.findChild<QComboBox*>("vectorModeCombo")->setCurrentIndex(0);
    auto* width = w.findChild<QDoubleSpinBox*>("vectorStrokeWidthSpin");
    require(width, "shape stroke width");
    width->setValue(0);
    QApplication::processEvents();
    require(width->isVisible() && width->value() == 0 && w.findChild<QToolButton*>("vectorStrokeSwatchButton")->isVisible(),
            "shape stroke controls stay on the toolbar at zero width");
    auto* boolean_strip = w.findChild<QWidget*>("shapeBooleanToolbar");
    require(boolean_strip, "boolean toolbar exists");
    QPoint last;
    for (int i = 1; i <= 4; ++i) {
      auto* button = boolean_strip->findChild<QToolButton*>(QString("shapeBoolean%1").arg(i));
      require(button && button->isVisible(), "boolean button visible");
      const auto next = button->mapTo(&w, QPoint());
      require(i == 1 || (next.x() - last.x() <= 28 && next.y() == last.y()),
              "boolean icons are compact and in one row");
      last = next;
    }
    w.open_text_character_dialog();
    const auto assert_checked_white = [&](QAbstractButton* button) {
      require(button, "character control exists");
      const auto on = button->icon().pixmap(QSize(22,22), QIcon::Normal, QIcon::On).toImage();
      const auto off = button->icon().pixmap(QSize(22,22), QIcon::Normal, QIcon::Off).toImage();
      bool white = false;
      bool dark = false;
      for (int y=0; y<on.height(); ++y) for (int x=0; x<on.width(); ++x) {
        const auto a=on.pixelColor(x,y);
        const auto b=off.pixelColor(x,y);
        white |= a.alpha()>190 && a.lightness()>240;
        dark |= b.alpha()>190 && b.lightness()<145;
      }
      require(white && dark, "checked glyph uses white ink and unchecked glyph keeps dark ink");
    };
    assert_checked_white(w.findChild<QPushButton*>("textCharacterFauxBold"));
    assert_checked_white(w.findChild<QToolButton*>("characterLayerAlign0"));
    w.open_text_paragraph_dialog();
    const auto buttons = w.findChildren<QToolButton*>("studioParagraphDirection");
    require(buttons.size() == 3, "paragraph has all three direction controls");
    for (auto* button : buttons) {
      button->setEnabled(true);
      button->setChecked(true);
      const auto image = button->grab().toImage();
      bool white = false;
      bool blue = false;
      for (int y = 3; y < image.height() - 3; ++y) {
        for (int x = 3; x < image.width() - 3; ++x) {
          const auto color = image.pixelColor(x, y);
          white |= color.red() > 200 && color.green() > 200 && color.blue() > 200;
          blue |= color.blue() > color.red() + 55 && color.blue() > color.green();
        }
      }
      require(white && blue, "selected light-theme direction uses white ink on blue");
    }
    OpenAiImagesDialog image_panel(&w, &w, true);
    image_panel.show_operation(OpenAiImagesDialog::RemoveTab, false);
    image_panel.show();
    const auto has_checked_color = [](QAbstractButton& button) {
      const auto image = button.grab().toImage();
      const auto bg = theme().accent_checked_bg;
      for (int y = 3; y < image.height() - 3; ++y)
        for (int x = 3; x < image.width() - 3; ++x)
          if (image.pixelColor(x, y).rgb() == bg.rgb()) return true;
      return false;
    };
    auto* ai_mode = image_panel.findChild<QToolButton*>("openAiOperation0");
    auto* ai_count = image_panel.findChild<QToolButton*>("openAiImagesCount1");
    auto* alignment = w.findChild<QToolButton*>("characterLayerAlign0");
    require(ai_mode && ai_count && alignment, "AI operation, count and Character alignment controls");
    for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      ThemeManager::instance().set_preference(scheme, false);
      QApplication::processEvents();
      for (auto* button : {ai_mode, ai_count, alignment, buttons.front()}) {
        button->setEnabled(true);
        button->setChecked(true);
        require(has_checked_color(*button), "active Character, Paragraph and AI controls share the checked color");
      }
    }
    std::cout << "PASS save confirmation, compact shape tools and shared light/dark checked colors"
              << std::endl;
  }

  static void check_fill_separate_selections() {
    MainWindow window;
    window.resize(950, 680);
    window.show();
    Document document(160, 110, PixelFormat::rgba8());
    QImage image(160, 110, QImage::Format_RGBA8888);
    image.fill(Qt::red);
    for (int y = 0; y < image.height(); ++y)
      for (int x = 80; x < image.width(); ++x) image.setPixelColor(x, y, Qt::blue);
    const auto id = document.add_pixel_layer("Color fields", pixels_from_image_native(image)).id();
    window.add_document_session(std::move(document), "Fill islands");
    auto* canvas = window.canvas_;
    window.activate_tool(CanvasTool::Fill);
    canvas->set_primary_color(Qt::green);
    canvas->set_fill_tolerance(0);
    canvas->set_fill_contiguous(true);
    const auto select = [&](const QRegion& region) {
      const auto bounds = region.boundingRect();
      PixelBuffer alpha(bounds.width(), bounds.height(), PixelFormat::gray8());
      for (const auto& rect : region)
        for (int y = rect.top(); y <= rect.bottom(); ++y)
          for (int x = rect.left(); x <= rect.right(); ++x)
            *alpha.pixel(x - bounds.x(), y - bounds.y()) = 255;
      canvas->set_selection_from_coverage(bounds, alpha);
    };
    const auto color = [&](int x, int y) {
      const auto* layer = std::as_const(window).document().find_layer(id);
      const auto* pixel = layer->pixels().pixel(x, y);
      return QColor(pixel[0], pixel[1], pixel[2]);
    };
    const auto click = [&](QPoint point) {
      const auto position = canvas->widget_position_for_document_point(point);
      for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
        QMouseEvent event(type, position, canvas->mapToGlobal(position), Qt::LeftButton,
                          type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(canvas, &event);
      }
    };
    select(QRegion(15, 15, 25, 25).united(QRegion(104, 24, 29, 21)));
    click({20, 20});
    require(color(20, 20) == Qt::green && color(110, 29) == Qt::green &&
                color(54, 28) == Qt::red && color(85, 28) == Qt::blue,
            "one Paint Bucket click fills disconnected selections over different colors");
    select(QRegion(46, 64, 62, 10).united(QRegion(46, 74, 19, 20)));
    click({55, 67});
    require(color(55, 86) == Qt::green && color(100, 67) == Qt::blue,
            "a connected nonrectangular selection keeps the normal flood tolerance");
    std::cout << "PASS Paint Bucket fills separated selections and keeps connected flood behavior" << std::endl;
  }

  static void check_selection_brush_and_bitmap_delete() {
    MainWindow window;
    window.resize(950, 680);
    window.show();
    Document document(240, 200, PixelFormat::rgba8());
    QImage pixels(240, 200, QImage::Format_RGBA8888);
    pixels.fill(Qt::red);
    const auto base = document.add_pixel_layer("Base", pixels_from_image_native(pixels)).id();
    const auto target = document.add_pixel_layer("Bitmap", pixels_from_image_native(pixels)).id();
    window.add_document_session(std::move(document), "Selection and Delete");
    auto* canvas = window.canvas_;
    window.select_layers_in_layer_list({target}, target);
    window.activate_tool(CanvasTool::SelectionBrush);
    canvas->set_selection_brush_size(8);
    canvas->set_selection_mode(CanvasWidget::SelectionMode::Replace);
    const auto mouse = [&](QEvent::Type type, QPoint document_point, Qt::KeyboardModifiers modifiers) {
      const auto position = canvas->widget_position_for_document_point(document_point);
      QMouseEvent event(type, position, canvas->mapToGlobal(position),
                        type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                        type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, modifiers);
      QApplication::sendEvent(canvas, &event);
      QApplication::processEvents();
    };
    const auto drag = [&](QPoint start, QPoint middle, QPoint end, Qt::KeyboardModifiers modifiers) {
      mouse(QEvent::MouseButtonPress, start, modifiers);
      mouse(QEvent::MouseMove, middle, modifiers);
      mouse(QEvent::MouseButtonRelease, end, modifiers);
    };
    drag({20, 40}, {80, 63}, {143, 84}, Qt::ShiftModifier);
    auto selected = canvas->selected_document_region();
    require(selected.contains(QPoint(125, 40)) && !selected.contains(QPoint(125, 77)),
            "Shift constrains the selection brush to a horizontal segment from its start");
    drag({174, 35}, {189, 94}, {202, 151}, Qt::ShiftModifier);
    selected = canvas->selected_document_region();
    require(selected.contains(QPoint(174, 141)) && selected.contains(QPoint(125, 40)) &&
                !selected.contains(QPoint(202, 151)),
            "vertical Shift stroke retains the preceding selection");
    drag({22, 120}, {45, 132}, {65, 159}, Qt::NoModifier);
    require(canvas->selected_document_region().contains(QPoint(65, 159)),
            "the selection brush follows the pointer without Shift");

    canvas->clear_selection();
    drag({20, 20}, {20, 20}, {20, 20}, Qt::NoModifier);
    drag({132, 87}, {132, 87}, {132, 87}, Qt::ShiftModifier);
    const auto diagonal = canvas->selected_document_region();
    require(diagonal.contains(QPoint(76, 54)) && diagonal.contains(QPoint(132, 87)) &&
                !diagonal.contains(QPoint(76, 20)), "Shift-click connects arbitrary endpoints along the diagonal");
    auto* clear = window.findChild<QAction*>("layerClearAction");
    require(clear && clear->shortcuts().contains(QKeySequence(Qt::Key_Delete)), "default Delete is registered");
    const auto press_delete = [&] {
      QShortcutEvent shortcut{QKeySequence(Qt::Key_Delete)};
      QApplication::sendEvent(clear, &shortcut);
    };
    press_delete();
    const auto* kept = std::as_const(window).document().find_layer(target);
    require(kept && kept->pixels().pixel(76, 54)[3] == 0 && kept->pixels().pixel(210, 10)[3] == 255,
            "Delete clears only selected pixels when a selection is active");
    canvas->clear_selection();
    press_delete();
    require(!std::as_const(window).document().find_layer(target) &&
                std::as_const(window).document().find_layer(base), "Delete removes the active bitmap layer");
    clear->trigger();
    require(std::as_const(window).document().find_layer(base), "explicit Clear keeps the layer");
    std::cout << "PASS Shift selection brush strokes and Delete versus explicit Clear" << std::endl;
  }

  static void check_document_tile_presets() {
    QApplication::setStyle(new AppStyle);
    MainWindow window;
    window.resize(1200, 800);
    window.show();
    for (int index = 1; index <= 4; ++index) {
      Document document(40, 40, PixelFormat::rgba8());
      document.add_pixel_layer("Image", PixelBuffer(40, 40, PixelFormat::rgba8()));
      window.add_document_session(std::move(document), QString::number(index));
    }
    const auto* active = window.active_session();
    const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
    for (const auto scheme : {ColorSchemePreference::Dark, ColorSchemePreference::Light}) {
      ThemeManager::instance().set_preference(scheme, false);
      for (const auto& [name, count, stacked] : {
               std::tuple{"windowTileTwoVerticalAction", 2, false},
               std::tuple{"windowTileThreeVerticalAction", 3, false},
               std::tuple{"windowTileTwoHorizontalAction", 2, true},
               std::tuple{"windowTileThreeHorizontalAction", 3, true},
           }) {
        auto* action = window.findChild<QAction*>(QString::fromLatin1(name));
        require(action && action->isEnabled(), name);
        action->trigger();
        QApplication::processEvents();
        auto* page = window.document_tabs_->findChild<QWidget*>(QStringLiteral("documentTilePage"));
        auto* grid = page ? qobject_cast<QGridLayout*>(page->layout()) : nullptr;
        require(grid && grid->count() == count, "tile the requested number of documents");
        if (!capture.isEmpty() && count == 2) {
          require(page->grab().save(capture + '/' + QString::fromLatin1(name) +
                                    (scheme == ColorSchemePreference::Dark ? "-dark.png" : "-light.png")),
                  "capture the rendered tiled workspace");
        }
        for (int index = 0; index < count; ++index) {
          const auto* tile = grid->itemAtPosition(stacked ? index : 0, stacked ? 0 : index);
          require(tile && tile->widget() && tile->widget()->isVisible(), "lay tiles out along the requested axis");
          auto* pane = tile->widget();
          auto* title = pane->findChild<QPushButton*>("documentTileTitle");
          auto* canvas = pane->findChild<CanvasWidget*>();
          require(title && title->isVisible() && canvas && canvas->isVisible(),
                  "each pane displays a title and canvas");
          const auto* heading = title->parentWidget();
          require(heading->height() == heading->sizeHint().height() &&
                      canvas->geometry().top() == heading->geometry().bottom() + 1 &&
                      canvas->height() + heading->height() == pane->height(),
                  "keep the header at its natural height and give the remaining space to the canvas");
        }
        require(window.active_session() == active && window.sessions_.size() == 4,
                "keep the active document and all four documents open");
      }
    }
    window.findChild<QToolButton*>("documentTileClose")->click();
    QApplication::processEvents();
    require(window.document_tabs_->count() == 4, "exit tiling with all four documents in tabs");
    require(window.active_session() == active && window.document_tabs_->currentWidget() == active->canvas,
            "exit tiling on the same active document");
    std::cout << "PASS 2-up and 3-up in both directions" << std::endl;
  }

  static void check_filter_and_mask_transfer(const QString& dir) {
    MainWindow window;
    Document document(90, 80, PixelFormat::rgba8());
    PixelBuffer pixels(90, 80, PixelFormat::rgba8());
    pixels.clear(255U);
    const auto source_pixels = document.add_pixel_layer("Source", pixels).id();
    const auto target_pixels = document.add_pixel_layer("Target", pixels).id();
    window.add_document_session(std::move(document), "Filter and mask transfer");
    window.show();
    QApplication::processEvents();
    const auto make_smart = [&](LayerId id) {
      window.select_layers_in_layer_list({id}, id);
      require(window.convert_layers_to_smart_object({id}), "create a Smart Object");
      return window.document().active_layer_id().value();
    };
    const auto source = make_smart(source_pixels);
    const auto target = make_smart(target_pixels);
    const auto& doc = std::as_const(window).document();
    const auto stack = [&](LayerId id) { return doc.find_layer(id)->smart_filter_stack(); };
    SmartFilterEntry blur;
    blur.kind = SmartFilterKind::GaussianBlur;
    blur.parameters = GaussianBlurSmartFilter{3.5};
    window.paste_smart_filters(source, std::span(&blur, 1));
    require(stack(source) && stack(source)->entries.size() == 1, "author the source filter");
    window.copy_smart_filter_to_layer(source, 0, target);
    require(stack(target) && stack(target)->entries.size() == 1, "copy onto an empty Smart Object");
    const auto use_context_action = [&](LayerId id, const char* name) {
      window.select_layers_in_layer_list({id}, id);
      bool triggered = false;
      QTimer::singleShot(20, &window, [&] {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!menu) return;
        auto* smart_menu = menu->findChild<QMenu*>(QStringLiteral("layerContextSmartObjectsMenu"));
        if (auto* action = smart_menu ? smart_menu->findChild<QAction*>(QString::fromLatin1(name)) : nullptr;
            action && action->isEnabled()) {
          action->trigger();
          triggered = true;
        }
        menu->close();
      });
      window.show_layer_context_menu({-1, -1});
      require(triggered, name);
    };
    use_context_action(source, "layerContextCopySmartFiltersAction");
    use_context_action(target, "layerContextPasteSmartFiltersAction");
    require(stack(target)->entries.size() == 2 && stack(source)->entries.size() == 1,
            "paste appends independently of the source");
    window.undo();
    require(stack(target) && stack(target)->entries.size() == 1, "undo only the last paste");
    const auto file = dir + "/transferred-smart-filters.psd";
    require(window.save_document_to_path(file), "save cross-layer Smart Filter as PSD");
    const auto reopened = psd::DocumentIo::read_file(file.toStdString());
    std::size_t copied_filters = 0;
    for (const auto& layer : reopened.layers()) {
      if (const auto* filters = layer.smart_filter_stack(); filters && filters->entries.size() == 1) {
        const auto* gaussian = std::get_if<GaussianBlurSmartFilter>(&filters->entries.front().parameters);
        if (gaussian && gaussian->radius_pixels == 3.5) ++copied_filters;
      }
    }
    require(copied_filters == 2, "both filters survive PSD reopen with the same radius");

    PixelBuffer coverage(7, 9, PixelFormat::gray8());
    coverage.clear(137U);
    window.document().find_layer(source)->set_mask(LayerMask{Rect{3, 4, 7, 9}, coverage, 0U, false});
    window.transfer_layer_mask(source, target, false);
    require(!doc.find_layer(source)->mask() && doc.find_layer(target)->mask(),
            "plain drag transfers the mask");
    require(doc.find_layer(target)->mask()->pixels.data()[0] == 137U, "transferred mask keeps its coverage");
    window.undo();
    require(doc.find_layer(source)->mask() && !doc.find_layer(target)->mask(), "undo restores both masks");
    window.transfer_layer_mask(source, target, true);
    require(doc.find_layer(source)->mask() && doc.find_layer(target)->mask(), "Option drag copies the mask");
    std::cout << "PASS Smart Filter copy, paste, PSD reopen and mask transfer, copy, undo" << std::endl;
  }

  static void check_fill_double_click() {
    MainWindow window;
    window.resize(950, 680);
    window.show();
    Document document(360, 220, PixelFormat::rgba8());
    document.add_pixel_layer("Base", PixelBuffer(360, 220, PixelFormat::rgba8()));
    window.add_document_session(std::move(document), "Fill over text");
    window.add_text_at({110, 75});
    auto* editor = window.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "create text for double-click testing");
    editor->insertPlainText(QStringLiteral("Text layer"));
    window.commit_active_text_editor();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const auto text_id = window.document().active_layer_id().value();
    const auto base_id = window.document().layers().front().id();
    const auto* text = std::as_const(window).document().find_layer(text_id);
    const auto ink = visible_alpha_local_bounds(*text).value();
    const QPoint target(text->bounds().x + ink.x + ink.width / 2, text->bounds().y + ink.y + ink.height / 2);
    const auto click_twice = [&](QPointF point) {
      const auto pos = window.canvas_->widget_position_f(point);
      const auto global = window.canvas_->mapToGlobal(pos.toPoint());
      QMouseEvent click(QEvent::MouseButtonDblClick, pos, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(window.canvas_, &click);
      QMouseEvent release(QEvent::MouseButtonRelease, pos, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(window.canvas_, &release);
      QApplication::processEvents();
    };
    window.select_layers_in_layer_list({base_id}, base_id);
    window.activate_tool(CanvasTool::Fill);
    click_twice(target);
    require(window.current_tool_ == CanvasTool::Fill &&
                !window.canvas_->findChild<QTextEdit*>("inlineTextEditor") &&
                window.document().active_layer_id() == base_id,
            "double-clicking on text with the fill tool keeps the tool and layer");
    for (const auto tool : {CanvasTool::Brush, CanvasTool::SelectionBrush, CanvasTool::Marquee,
                           CanvasTool::Lasso, CanvasTool::MagicWand}) {
      window.activate_tool(tool);
      click_twice(target);
      require(window.current_tool_ == tool && !window.canvas_->findChild<QTextEdit*>("inlineTextEditor"),
              "painting and selection tools retain their tool on a text double-click");
    }
    window.activate_tool(CanvasTool::Move);
    click_twice(target);
    require(window.canvas_->findChild<QTextEdit*>("inlineTextEditor") &&
                window.document().active_layer_id() == text_id,
            "Move can still open text after a double-click");
    window.commit_active_text_editor();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    for (const bool corner : {true, false}) {
      require(window.canvas_->begin_free_transform(), "begin the text layer transform");
      require(window.canvas_->rotate_free_transform_session(11.0), "rotate the text transform preview");
      const auto corners = window.canvas_->free_transform_quad();
      click_twice(corner ? corners.front() : (corners.front() + corners[2]) / 2.0);
      require(!window.canvas_->free_transform_active() && !window.canvas_->findChild<QTextEdit*>("inlineTextEditor"),
              "double-click on the text transform commits without opening the text editor");
    }
    std::cout << "PASS Fill keeps its tool, Move opens text, and a text transform double-click commits"
              << std::endl;
  }

  static void check_big_bang_copy_editor() {
    MainWindow window;
    Document document(320, 240, PixelFormat::rgba8());
    document.add_pixel_layer("Base", PixelBuffer(320, 240, PixelFormat::rgba8()));
    window.add_document_session(std::move(document), "Big Bang");
    window.show();
    auto* owner = window.canvas_;
    owner->setProperty("bigBangLines", QStringList{QStringLiteral("Five words for the test")});
    show_ocr_clipboard(&window, {}, QStringLiteral("Big Bang"), owner);
    QApplication::processEvents();
    auto* dock = window.findChild<QDockWidget*>("studio.bigBangDock");
    auto* editor = dock->findChild<QPlainTextEdit*>("bigBangCopiedText");
    auto* status = dock->findChild<QLabel*>("bigBangStatus");
    QPushButton* word = nullptr;
    for (auto* button : dock->findChildren<QPushButton*>()) {
      if (button->property("ocrIndex").isValid()) { word = button; break; }
    }
    require(word && editor && status && !editor->isReadOnly(), "Big Bang offers an editable copy field");
    word->click();
    const auto original = QApplication::clipboard()->text();
    editor->setFocus();
    editor->setPlainText(QStringLiteral("修改后\nRefined"));
    require(QApplication::clipboard()->text() == original, "typing does not update the clipboard early");
    QFocusEvent popup(QEvent::FocusOut, Qt::PopupFocusReason);
    QApplication::sendEvent(editor, &popup);
    require(QApplication::clipboard()->text() == original, "opening the editing menu leaves pending text alone");
    QFocusEvent leave(QEvent::FocusOut, Qt::MouseFocusReason);
    QApplication::sendEvent(editor, &leave);
    require(QApplication::clipboard()->text() == editor->toPlainText(), "leaving the editor copies the revision");
    editor->setPlainText(QStringLiteral("确认后"));
    QKeyEvent confirm(QEvent::KeyPress, Qt::Key_Return, Qt::ControlModifier);
    QApplication::sendEvent(editor, &confirm);
    require(QApplication::clipboard()->text() == editor->toPlainText() &&
                status->text() == QObject::tr("Copied to clipboard"),
            "the shortcut confirms and copies the revised text");
    QApplication::clipboard()->setText(QStringLiteral("New external clipboard"));
    QApplication::sendEvent(editor, &leave);
    require(QApplication::clipboard()->text() == QStringLiteral("New external clipboard"),
            "leaving unchanged text preserves a later clipboard value");
    std::cout << "PASS Big Bang copies edits on blur or confirmation and avoids stale clipboard writes" << std::endl;
  }

  static void check_picker_drag_and_layer_styles() {
    MainWindow window;
    window.show();
    const auto drag = [](QWidget& surface, QPoint start, QPoint delta) {
      const auto global = surface.mapToGlobal(start);
      for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseMove, QEvent::MouseButtonRelease}) {
        const auto where = global + (type == QEvent::MouseButtonPress ? QPoint{} : delta);
        QMouseEvent event(type, surface.mapFromGlobal(where), where,
                          type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&surface, &event);
      }
    };
    const auto check_picker = [&](QDialog& dialog) {
      auto* title = dialog.findChild<QWidget*>("dialogChromeTitleLabel");
      auto* body = dialog.findChild<QWidget*>("dialogChromeContent");
      auto* hex = dialog.findChild<QLineEdit*>("patchyColorHtmlEdit");
      require(title && body && hex, "picker exposes title, body and color field");
      for (auto* surface : {title, body}) {
        const auto before = dialog.pos();
        const auto size = dialog.size();
        const QPoint start = surface == title ? QPoint(5, title->height() / 2) : QPoint(3, body->height() / 2);
        drag(*surface, start, {18, 12});
        require(dialog.pos() == before + QPoint(18, 12) && dialog.size() == size,
                "picker drags from its title and blank body without resizing");
      }
      const auto before = dialog.pos();
      drag(*hex, hex->rect().center(), {6, 0});
      require(dialog.pos() == before, "dragging inside the HEX control keeps the picker still");
    };
    for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
      auto* dialog = create_patchy_color_panel(&window, Qt::red, QStringLiteral("Text color"), [](QColor) {},
                                               QDialogButtonBox::Ok);
      dialog->show();
      QApplication::processEvents();
      ThemeManager::instance().set_preference(scheme, false);
      QApplication::processEvents();
      check_picker(*dialog);
      if (const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty()) {
        dialog->grab().save(out + (scheme == ColorSchemePreference::Light ? "/picker-light.png" : "/picker-dark.png"));
      }
      dialog->close();
      QApplication::processEvents();
    }
    bool request_checked = false;
    QTimer::singleShot(30, &window, [&] {
      auto* dialog = open_color_picker_dialog();
      if (!dialog) return;
      check_picker(*dialog);
      request_checked = true;
      dialog->reject();
    });
    (void)request_patchy_color(&window, Qt::blue, QStringLiteral("Stroke color"));
    require(request_checked, "the request picker shares the drag behavior");

    Document document(320, 180, PixelFormat::rgba8());
    document.add_pixel_layer("Base", PixelBuffer(320, 180, PixelFormat::rgba8()));
    window.add_document_session(std::move(document), "Layer styles");
    window.create_layer_folder();
    const auto id = window.document().active_layer_id().value();
    require(window.document().find_layer(id)->kind() == LayerKind::Group, "a new folder is selected");
    for (const auto effect : {LayerStyleEffect::ColorOverlay, LayerStyleEffect::DropShadow}) {
      QTimer::singleShot(10, &window, [&] {
        if (auto* dialog = window.findChild<QDialog*>("patchyLayerStyleDialog")) dialog->accept();
      });
      window.edit_active_layer_style(effect);
      require(window.session().expanded_layer_effects.contains(id), "applying a layer style expands its effects");
      window.toggle_layer_effects_expanded(id);
      require(!window.session().expanded_layer_effects.contains(id), "the user can still collapse applied effects");
    }
    std::cout << "PASS picker title and blank-body drag, plus folder Color Overlay and Drop Shadow disclosure" << std::endl;
  }

  static void check_simsun_mono(const QString& dir) {
    const QString family = QStringLiteral("SimSun");
    require(QFontDatabase::hasFamily(family) || QFontDatabase::hasFamily(QStringLiteral("宋体")),
            "installed SimSun is required for the mono raster check");
    auto render = [&](QString text, int size, bool bold, int mode = kTextAntiAliasNone,
                      double scale = 1.0, bool boxed = false) {
      TextToolSettings settings;
      settings.text = text;
      settings.family = family;
      settings.size = size;
      settings.anti_alias = mode;
      settings.photoshop_layout = scale != 1.0;
      settings.boxed = boxed;
      settings.box_width = boxed ? 400 : 0;
      settings.box_height = boxed ? 100 : 0;
      QTextDocument document;
      QTextCursor cursor(&document);
      QTextCharFormat format;
      format.setFont(render_text_font_for_display_family(family, size, false, false, mode, {}));
      set_text_display_family(format, family);
      format.setForeground(Qt::black);
      format.setProperty(kTextFauxBoldFormatProperty, bold);
      cursor.insertText(text, format);
      const auto runs = rich_text_runs_from_document(document, settings, Qt::black);
      auto rendered = render_text_pixels_with_local_rect(settings, Qt::black, settings.box_width, {}, runs,
          std::nullopt, 1.0, QTransform::fromScale(scale, scale));
      const auto bounds = visible_alpha_local_bounds(rendered.pixels);
      require(bounds.has_value(), "SimSun mono raster contains ink");
      return qimage_from_pixel_buffer(rendered.pixels).copy(bounds->x, bounds->y, bounds->width, bounds->height);
    };
    for (int size : {13, 16, 18}) {
      for (const auto letter : QStringLiteral("20261208宋体")) {
        const auto regular = render(QString(letter), size, false);
        const auto bold = render(QString(letter), size, true);
        require(bold.width() == regular.width() + 1 && bold.height() == regular.height(),
                "faux-bold SimSun grows by one column without moving the baseline");
        for (int y = 0; y < bold.height(); ++y) {
          for (int x = 0; x < bold.width(); ++x) {
            const bool ink = (x < regular.width() && regular.pixelColor(x, y).alpha() != 0) ||
                             (x > 0 && regular.pixelColor(x - 1, y).alpha() != 0);
            require(bold.pixelColor(x, y).alpha() == (ink ? 255 : 0),
                    "faux-bold SimSun preserves the regular pixel strokes");
          }
        }
      }
    }
    for (const bool bold : {false, true}) {
      const auto standard = render(QStringLiteral("一"), 16, bold, kTextAntiAliasNone, 15.83 / 16.0);
      const auto windows = render(QStringLiteral("一"), 16, bold, kTextAntiAliasWindowsMono, 15.83 / 16.0);
      require(standard.height() == 2 && windows.height() == 1 && windows.width() == standard.width(),
              "Windows-style SimSun keeps the complete horizontal stroke and removes its serif pixel");
    }
    const auto sample = QStringLiteral("1234567890壹贰叁肆伍陆柒捌玖张卫三四天国");
    for (const int mode : {kTextAntiAliasNone, kTextAntiAliasWindowsMono}) {
      for (const bool boxed : {false, true}) {
        for (const bool bold : {false, true}) {
          for (const QChar character : sample) {
            const auto nominal = render(QString(character), 16, bold, mode, 1.0, boxed);
            const auto fractional = render(QString(character), 16, bold, mode, 15.83 / 16.0, boxed);
            require(nominal == fractional, "15.83 px SimSun uses the same hinted strike as 16 px");
          }
        }
      }
    }
    MainWindow window;
    Document document(640, 240, PixelFormat::rgba8());
    document.add_pixel_layer("Base", PixelBuffer(640, 240, PixelFormat::rgba8()));
    window.add_document_session(std::move(document), "Mono");
    window.show();
    window.add_text_at({40, 40});
    auto* editor = window.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "mono test can edit text");
    editor->insertPlainText(sample);
    window.commit_active_text_editor();
    window.open_text_character_dialog();
    auto* combo = window.findChild<QComboBox*>("textCharacterAntiAliasCombo");
    require(combo && combo->findData(kTextAntiAliasWindowsMono) >= 0, "Windows-style choice appears in the Character panel");
    combo->setCurrentIndex(combo->findData(kTextAntiAliasWindowsMono));
    Q_EMIT combo->activated(combo->currentIndex());
    auto& language = LocalizationManager::instance();
    const auto original_language = language.current_language();
    require(language.set_language("zh_CN", false), "load the Simplified Chinese catalog");
    QApplication::processEvents();
    window.open_text_character_dialog();
    const auto* localized_combo = window.findChild<QComboBox*>("textCharacterAntiAliasCombo");
    require(localized_combo && localized_combo->currentText() == QStringLiteral("仿 Windows 无抗锯齿"),
            "the Character panel shows the translated text for the saved mode");
    language.set_language(original_language, false);
    QApplication::processEvents();
    const auto* changed = std::as_const(window).document().find_layer(window.document().active_layer_id().value());
    require(changed && changed->metadata().at(kLayerMetadataTextAntiAlias) == std::to_string(kTextAntiAliasWindowsMono),
            "the dropdown applies the new monochrome mode to the layer");
    const auto path = dir + "/windows-mono.psd";
    require(window.save_document_to_path(path), "write Windows-style monochrome PSD");
    const auto loaded = psd::DocumentIo::read_file(path.toStdString());
    require(std::any_of(loaded.layers().begin(), loaded.layers().end(), [](const Layer& layer) {
      const auto mode = layer.metadata().find(kLayerMetadataTextAntiAlias);
      return mode != layer.metadata().end() && mode->second == std::to_string(kTextAntiAliasWindowsMono);
    }), "reopen PSD with the Windows-style mode selected");
    if (const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty()) {
      render(QStringLiteral("20261208宋体"), 16, false).save(out + "/simsun-regular-16.png");
      render(QStringLiteral("20261208宋体"), 16, true).save(out + "/simsun-faux-bold-16.png");
      render(sample, 16, false, kTextAntiAliasNone, 15.83 / 16.0).save(out + "/simsun-15.83-regular.png");
      render(sample, 16, true, kTextAntiAliasWindowsMono, 15.83 / 16.0).save(out + "/simsun-15.83-bold.png");
      const auto serif_sample = QStringLiteral("一二三四五爱在国测试");
      render(serif_sample, 16, false, kTextAntiAliasNone, 15.83 / 16.0).save(out + "/simsun-serifs-none.png");
      render(serif_sample, 16, false, kTextAntiAliasWindowsMono, 15.83 / 16.0).save(out + "/simsun-serifs-windows.png");
    }
    std::cout << "PASS SimSun at 13, 15.83, 16 and 18 px, regular and faux bold, with Windows-style PSD round trip" << std::endl;
  }

  static void check_release_editor_fixes() {
    MainWindow w;
    w.resize(1100, 760);
    w.show();
    const auto make_document = [](const char* name) {
      Document doc(320, 240, PixelFormat::rgba8());
      PixelBuffer pixels(320, 240, PixelFormat::rgba8());
      pixels.clear(255);
      doc.add_pixel_layer(name, std::move(pixels));
      return doc;
    };
    w.add_document_session(make_document("Parent layer"), "Parent.psd");
    auto* parent = w.canvas_;
    w.add_document_session(make_document("Neighbor layer"), "Neighbor.psd");
    auto* neighbor = w.canvas_;
    w.document_tabs_->setCurrentWidget(parent);
    auto* move = w.findChild<QAction*>("toolMoveAction");
    auto* brush = w.findChild<QAction*>("toolBrushAction");
    require(move && brush, "Move and Brush are present in the tool palette");
    brush->trigger();
    require(brush->isChecked() && parent->tool() == CanvasTool::Brush, "Brush can take over");
    brush->setChecked(false);
    QApplication::processEvents();
    require(move->isChecked() && parent->tool() == CanvasTool::Move, "empty palette recovers Move");
    const auto layer = w.document().active_layer_id().value();
    const auto before = std::as_const(w).document().find_layer(layer)->bounds();
    QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
    QApplication::sendEvent(parent, &right);
    require(w.document().active_layer_id() == layer &&
            std::as_const(w).document().find_layer(layer)->bounds().x == before.x + 1,
            "Right nudges the same layer after palette recovery");
    w.layer_list_->setFocus();
    QKeyEvent down(QEvent::KeyPress, Qt::Key_Down, Qt::ShiftModifier);
    QApplication::sendEvent(w.layer_list_, &down);
    require(w.document().active_layer_id() == layer &&
            std::as_const(w).document().find_layer(layer)->bounds().y == before.y + 10,
            "Shift+Down nudges the same layer even with layer-list focus");

    require(w.convert_layers_to_smart_object({layer}), "make embedded Smart Object");
    w.open_smart_object_contents();
    auto* child = w.canvas_;
    require(child != parent && child != neighbor &&
            w.document_tabs_->indexOf(child) == w.document_tabs_->indexOf(parent) + 1 &&
            w.document_tabs_->indexOf(child) < w.document_tabs_->indexOf(neighbor),
            "embedded PSB opens next to its parent");
    w.document_tabs_->setCurrentWidget(parent);
    w.open_smart_object_contents();
    require(w.canvas_ == child && w.document_tabs_->count() == 3, "reopen activates the existing PSB tab");

    w.document_tabs_->setCurrentWidget(neighbor);
    w.activate_tool(CanvasTool::Crop);
    neighbor->set_crop_session_size(QSize(160, 120));
    require(neighbor->crop_session_active() && neighbor->crop_session_rect().has_value(),
            "crop is ready to confirm");
    const auto pos = neighbor->widget_position_for_document_point(neighbor->crop_session_rect()->center());
    QMouseEvent click(QEvent::MouseButtonDblClick, pos, neighbor->mapToGlobal(pos),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(neighbor, &click);
    require(w.document().width() == 160 && w.document().height() == 120,
            "canvas double-click confirms the crop");
    w.undo();
    w.activate_tool(CanvasTool::Crop);
    neighbor->set_crop_session_size(QSize(160, 120));
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(neighbor, &enter);
    require(w.document().width() == 160 && w.document().height() == 120,
            "Enter confirms the same crop");
    neighbor->set_crop_session_size(QSize(80, 60));
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(neighbor, &escape);
    require(w.document().width() == 160 && w.document().height() == 120,
            "Escape cancels the second crop");
    std::cout << "PASS Move fallback and arrow nudge, adjacent embedded PSB tab, double-click crop\n";
  }

  static void check_text_spacing_shortcuts() {
    MainWindow w;
    Document doc(640, 480, PixelFormat::rgba8());
    doc.add_pixel_layer("Base", PixelBuffer(640, 480, PixelFormat::rgba8()));
    w.add_document_session(std::move(doc), "Text spacing");
    w.show();
    w.activate_tool(CanvasTool::Text);
    w.add_text_at({60, 70});
    auto* editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor != nullptr, "inline spacing editor");
    editor->selectAll();
    editor->insertPlainText(QStringLiteral("ABCDE\nSecond line"));
    const auto set_range = [&editor](int start, int end) {
      auto cursor = editor->textCursor();
      cursor.setPosition(start);
      cursor.setPosition(end, QTextCursor::KeepAnchor);
      editor->setTextCursor(cursor);
    };
    const auto format_at = [&editor](int index) {
      auto cursor = editor->textCursor();
      cursor.setPosition(index + 1);
      return cursor.charFormat();
    };
    const auto tracking_at = [&](int index) {
      return format_at(index).property(kTextTrackingFormatProperty).toDouble();
    };
    const auto leading_at = [&] {
      return format_at(0).property(kTextLeadingFormatProperty).toDouble();
    };
    const auto press = [](QWidget* receiver, Qt::Key key, Qt::KeyboardModifiers modifiers) {
      QKeyEvent event(QEvent::KeyPress, key, modifiers);
      QApplication::sendEvent(receiver, &event);
    };

    set_range(1, 3);
    press(editor, Qt::Key_Left, Qt::AltModifier);
    require(tracking_at(0) == 0.0 && tracking_at(1) == -20.0 && tracking_at(2) == -20.0 &&
            tracking_at(3) == 0.0, "Alt+Left tightens only selected characters");
    press(editor, Qt::Key_Right, Qt::AltModifier);
    require(tracking_at(1) == 0.0 && tracking_at(2) == 0.0, "Alt+Right increases tracking");
    set_range(2, 2);
    press(editor, Qt::Key_Right, Qt::AltModifier);
    require(tracking_at(0) == 0.0 && tracking_at(1) == 20.0 && tracking_at(2) == 0.0 &&
            !editor->textCursor().hasSelection() && editor->textCursor().position() == 2,
            "caret shortcut adjusts a single gap and keeps cursor in place");
    press(editor, Qt::Key_Right, Qt::NoModifier);
    require(editor->textCursor().position() == 3 && tracking_at(1) == 20.0,
            "ordinary arrows still move the caret");
    // Exercise the inline editor's user-facing undo, which skips internal format sync steps.
    press(editor, Qt::Key_Z, Qt::ControlModifier);
    require(tracking_at(1) == 0.0, "one undo restores spacing");

    editor->selectAll();
    press(editor, Qt::Key_Down, Qt::AltModifier);
    const double wider_leading = leading_at();
    require(wider_leading > 0.0 && !format_at(0).property(kTextAutoLeadingFormatProperty).toBool(),
            "Alt+Down activates and increases fixed leading");
    press(editor, Qt::Key_Up, Qt::AltModifier);
    require(leading_at() < wider_leading && leading_at() > 0.0, "Alt+Up decreases leading");

    w.commit_active_text_editor();
    const auto layer_id = w.document().active_layer_id().value();
    press(w.canvas_, Qt::Key_Right, Qt::AltModifier);
    w.edit_text_layer(layer_id);
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor && tracking_at(0) == 20.0 && tracking_at(4) == 20.0,
            "shortcut formats the selected text layer without editing");
    std::cout << "PASS text spacing shortcuts, caret, selection, undo, and selected layer\n";
  }

  static void check_oriented_frame() {
    MainWindow w;
    Document doc(440, 300, PixelFormat::rgba8());
    PixelBuffer pixels(440, 300, PixelFormat::rgba8());
    pixels.clear(255);
    const auto pixel = doc.add_pixel_layer("Pixels", pixels).id();
    const auto source = doc.add_pixel_layer("Smart source", pixels).id();
    w.add_document_session(std::move(doc), "Frame");
    w.resize(2050,1200);
    w.show();
    w.select_layers_in_layer_list({source}, source);
    require(w.convert_layers_to_smart_object({source}), "make Smart Object");
    const auto smart = w.document().active_layer_id().value();
    w.add_text_at({100,150});
    auto* editor=w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor != nullptr, "text editor");
    editor->insertPlainText("Rotate Test");
    w.commit_active_text_editor();
    const auto text = w.document().active_layer_id().value();
    auto* c = w.canvas_;
    w.activate_tool(CanvasTool::Move);
    c->set_show_transform_controls(true);
    for (const auto id : {pixel,smart,text}) {
      w.select_layers_in_layer_list({id}, id);
      require(c->begin_free_transform() && c->rotate_free_transform_session(30), "rotate");
      c->finish_free_transform();
      auto angle = [&] {return CanvasWidget::layer_frame_angle(*w.document().find_layer(id));};
      std::cerr << "Layer " << w.document().find_layer(id)->name() << " angle " << angle() << std::endl;
      require(std::abs(angle()-30)<0.01, "angle after rotation");
      require(c->begin_free_transform(), "reopen rotated frame");
      auto q = c->free_transform_quad();
      auto edge = q[1]-q[0];
      require(std::abs(std::atan2(edge.y(),edge.x())-0.523599)<0.001, "handles follow baseline");
      const auto state = c->transform_controls_state();
      require(state && c->set_transform_controls_state(state->reference_position,120,100,30), "local resize");
      c->finish_free_transform();
      require(std::abs(angle()-30)<0.01, "local resize retains angle");
    }
    auto saved=psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(w.document()));
    for (const auto& layer : saved.layers()) {
      std::cerr << "PSD " << layer.name() << " angle " << CanvasWidget::layer_frame_angle(layer) << std::endl;
      require(std::abs(CanvasWidget::layer_frame_angle(layer)-30)<0.01,"PSD angle");
    }
    auto* panel = qobject_cast<OpenAiImagesDialog*>(w.openai_images_dialog_.data());
    require(panel != nullptr, "AI dock");
    const auto dir = qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR");
    QApplication::processEvents();
    const int before = panel->minimumSizeHint().width();
    panel->show_status(QStringLiteral("HTTP 400 · Request id: ") + QString(150, 'f'), true);
    QApplication::processEvents();
    require(panel->minimumSizeHint().width() <= before, "long error does not widen AI tools");
    for (auto scheme : {ColorSchemePreference::Dark, ColorSchemePreference::Light}) {
      ThemeManager::instance().set_preference(scheme,false);
      QApplication::processEvents();
      if (!dir.isEmpty()) w.grab().save(dir+(scheme==ColorSchemePreference::Light?"/frame-light.png":"/frame-dark.png"));
    }
    QMenu menu;
    w.add_layer_context_export_menu(&menu,false);
    require(w.properties_rotation_spin_->isEnabled(), "angle field available");
    w.properties_rotation_spin_->setValue(-15);
    require(std::abs(CanvasWidget::layer_frame_angle(*w.document().find_layer(text))+15)<0.01, "absolute angle");
    auto* reset = menu.findChild<QAction*>("layerResetBoundingBox");
    require(reset != nullptr, "reset frame menu");
    reset->trigger();
    require(CanvasWidget::layer_frame_angle(*w.document().find_layer(text))==0,"reset angle");
  }
  static void check_group_filters() {
    MainWindow w;
    Document doc(100, 80, PixelFormat::rgba8());
    PixelBuffer pixels(56, 40, PixelFormat::rgba8());
    pixels.clear(255);
    for (int y = 0; y < 40; ++y)
      for (int x = 0; x < 28; ++x) std::fill_n(pixels.pixel(x, y), 3, 0);
    Layer group(doc.allocate_layer_id(), "Folder", LayerKind::Group);
    const auto id = group.id();
    group.set_blend_mode(BlendMode::PassThrough);
    Layer child(doc.allocate_layer_id(), "Child", pixels);
    const auto inner = child.id();
    child.set_bounds({18, 9, 56, 40});
    group.add_child(std::move(child));
    doc.add_layer(std::move(group));
    w.add_document_session(std::move(doc), "Group filters");
    w.show();
    w.select_layers_in_layer_list({id}, id);
    auto render = [&] { return qimage_from_document(std::as_const(w).document(), true); };
    const auto original = render();
    SmartFilterEntry blur;
    blur.kind = SmartFilterKind::GaussianBlur;
    blur.parameters = GaussianBlurSmartFilter{2.5};
    const auto open_blur = [&](bool accept) {
      bool seen = false;
      QTimer::singleShot(150, &w, [&] {
        auto* dialog = w.findChild<QDialog*>("patchyFilterDialog");
        if (!dialog || !dialog->isVisible()) return;
        seen = true;
        dialog->done(accept ? QDialog::Accepted : QDialog::Rejected);
      });
      w.apply_filter("patchy.filters.gaussian_blur");
      require(seen, "group opens Gaussian Blur dialog");
    };
    open_blur(false);
    require(!w.document().find_layer(id)->smart_filter_stack() && render() == original, "cancel group preview");
    open_blur(true);
    require(w.can_paste_smart_filters(id), "group paste eligibility");
    require(w.document().find_layer(id)->smart_filter_stack(), "group has stack");
    const auto filtered = render();
    require(filtered != original, "group filter changes the composite");
    require(w.set_smart_filter_enabled(id, 0, false) && render() == original, "group eye hides filter");
    require(w.set_smart_filter_enabled(id, 0, true) && render() == filtered, "group eye restores filter");
    auto roundtrip = [&] { return psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(w.document())); };
    auto saved = roundtrip();
    const auto& folder = saved.layers().front();
    require(folder.smart_filter_stack() && folder.children().size() == 1, "PSD group stack and child");
    require(qimage_from_document(saved, true) == filtered, "PSD group composite");
    w.select_layers_in_layer_list({inner}, inner);
    require(w.convert_layers_to_smart_object({inner}), "create inner object");
    w.paste_smart_filters(inner, std::span(&blur, 1));
    require(w.document().find_layer(inner)->smart_filter_stack(), "inner filter");
    auto before = render();
    require(before != filtered, "child changes affect group");
    require(w.convert_layers_to_smart_object({inner}), "wrap filtered smart object");
    require(render() == before, "nested composite matches");
    w.paste_smart_filters(inner, std::span(&blur, 1));
    auto outer = render();
    require(outer != before, "independent outer filter");
    auto nested = roundtrip();
    require(qimage_from_document(nested, true) == outer, "nested PSD appearance");
    w.add_document_session(std::move(nested), "Reopened");
    const auto wrapped = w.document().layers().front().children().front().id();
    w.select_layers_in_layer_list({wrapped}, wrapped);
    w.convert_smart_object_to_layers();
    const auto& unpacked = std::as_const(w).document().layers().front().children().front();
    require(unpacked.kind() == LayerKind::Group && !unpacked.children().empty(), "unpacked folder");
    const auto placed = unpacked.children().front().id();
    require(unpacked.smart_filter_stack(), "outer stack stays on the unpacked group");
    require(render() == outer, "outer filter appearance after unpack");
    require(w.set_smart_filter_enabled(unpacked.id(), 0, false), "hide outer filter independently");
    require(render() == before && w.set_smart_filter_enabled(placed, 0, false) && render() == filtered,
            "nested filter survives unpack and remains editable");
    const auto width = w.document().width();
    const auto height = w.document().height();
    require(w.commit_crop_rect_impl(QRect(1, 1, width - 2, height - 2), 0, Qt::transparent, false, false),
            "crop with group and placed filters");
    require(w.document().width() == width - 2 && w.document().find_layer(placed)->smart_filter_stack() &&
            w.document().layers().front().smart_filter_stack(), "crop retains both filter stacks");
    std::cout << "PASS group and nested Smart Filters" << std::endl;
  }

  static void check_filter_initial_values() {
    MainWindow w;
    Document doc(80, 64, PixelFormat::rgba8());
    PixelBuffer pixels(80, 64, PixelFormat::rgba8());
    pixels.clear(255);
    for (int y = 8; y < 56; ++y)
      for (int x = 12; x < 68; ++x)
        if (x % 6 < 2 || y % 10 < 2) std::fill_n(pixels.pixel(x, y), 3, 0);
    const auto pixel = doc.add_pixel_layer("Pixels", pixels).id();
    const auto source = doc.add_pixel_layer("Smart source", pixels).id();
    w.add_document_session(std::move(doc), "Filter inputs");
    w.show();
    w.select_layers_in_layer_list({source}, source);
    require(w.convert_layers_to_smart_object({source}), "make filter test Smart Object");
    const auto smart = w.document().active_layer_id().value();

    const auto jitter_dialog = [&](bool editing) {
      bool checked = false;
      QTimer::singleShot(300, &w, [&] {
        auto* dialog = w.findChild<QDialog*>("patchyFilterDialog");
        if (!dialog) return;
        auto* amount = dialog->findChild<QSpinBox*>("filterAmountSpin");
        auto* size = dialog->findChild<QSpinBox*>("filterSizeSpin");
        auto* seed = dialog->findChild<QSpinBox*>("filterSeedSpin");
        auto* direction = dialog->findChild<QComboBox*>("filterDirectionCombo");
        if (amount && size && seed && direction) {
          checked = !editing || (amount->value() == 123 && size->value() == 3 &&
                                 seed->value() == 78 && direction->currentIndex() == 1);
          direction->setCurrentIndex(1);
          amount->setValue(editing ? 145 : 123);
          size->setValue(3);
          seed->setValue(78);
          if (const auto dir = qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR"); !dir.isEmpty())
            dialog->grab().save(dir + (editing ? "/jitter-dark.png" : "/jitter-light.png"));
        }
        dialog->done(checked ? QDialog::Accepted : QDialog::Rejected);
      });
      if (editing) w.edit_smart_filter(smart, 0);
      else w.apply_filter("patchy.filters.directional_jitter");
      require(checked, "editable jitter controls");
    };
    const auto check_saved = [&](std::size_t count, bool enabled, int amount) {
      const auto bytes = psd::DocumentIo::write_layered_rgb8(std::as_const(w).document());
      if (const auto dir = qEnvironmentVariable("PATCHY_TEST_CAPTURE_DIR"); !dir.isEmpty()) {
        QFile fixture(dir + (count == 2 ? "/jitter-mixed.psd" : "/jitter-only.psd"));
        require(fixture.open(QIODevice::WriteOnly) &&
                fixture.write(reinterpret_cast<const char*>(bytes.data()), bytes.size()) == qint64(bytes.size()),
                "capture jitter test document");
      }
      auto doc2 = psd::DocumentIo::read(bytes);
      for (int pass = 0; pass != 2; ++pass) {
        const auto& layer = std::as_const(doc2).layers().back();
        const auto* stack = layer.smart_filter_stack();
        require(layer_is_smart_object(layer) && stack && stack->entries.size() == count &&
                stack->support == SmartFilterStackSupport::Supported, "editable stack after reopen");
        const auto& entry = stack->entries.front();
        require(entry.kind == SmartFilterKind::DirectionalJitter && entry.enabled == enabled &&
                std::get<SchemaSmartFilter>(entry.parameters).values == std::vector<int>{1,amount,3,78},
                "jitter direction, strength, block size, seed and visibility");
        if (count == 2) require(stack->entries.back().kind == SmartFilterKind::Ripple, "native ripple retained");
        psd::WriteOptions options;
        options.large_document = pass == 0;
        doc2 = psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(doc2, options));
      }
    };
    ThemeManager::instance().set_preference(ColorSchemePreference::Light, false);
    jitter_dialog(false);
    check_saved(1, true, 123);
    ThemeManager::instance().set_preference(ColorSchemePreference::Dark, false);
    jitter_dialog(true);
    check_saved(1, true, 145);
    w.undo();
    check_saved(1, true, 123);
    w.redo();
    require(w.set_smart_filter_enabled(smart, 0, false), "hide jitter");
    check_saved(1, false, 145);
    require(w.set_smart_filter_enabled(smart, 0, true), "show jitter");
    QTimer::singleShot(300, &w, [&] {
      if (auto* dialog = w.findChild<QDialog*>("patchyFilterDialog")) dialog->accept();
    });
    w.apply_filter("patchy.filters.ripple");
    check_saved(2, true, 145);
    w.undo();
    w.undo();
    w.undo();
    w.undo();
    w.undo();
    require(!std::as_const(w).document().find_layer(smart)->smart_filter_stack(), "undo jitter");

    const auto interact = [&](const char* name, const QString& expected, const QString& replacement,
                              bool accept, const auto& open) {
      bool checked = false;
      QTimer::singleShot(40, &w, [&] {
        auto* dialog = w.findChild<QDialog*>("patchyFilterDialog");
        if (!dialog || !dialog->isVisible()) return;
        auto* spin = dialog->findChild<QAbstractSpinBox*>(name);
        auto* field = spin ? spin->findChild<QLineEdit*>() : nullptr;
        checked = field && dialog->focusWidget() == spin && field->selectedText() == expected;
        if (checked && !replacement.isEmpty()) {
          field->insert(replacement);
        }
        dialog->done(checked && accept ? QDialog::Accepted : QDialog::Rejected);
      });
      open();
      const auto message = QStringLiteral("initial focus and numeric selection: %1 (%2)")
                               .arg(QString::fromLatin1(name), expected);
      require(checked, message.toStdString().c_str());
    };
    ThemeManager::instance().set_preference(ColorSchemePreference::Light, false);
    const auto gaussian = [&] { w.gaussian_smart_filter_dialog(smart); };
    interact("filterRadiusSpin", "2.00", "0.3", true, gaussian);
    const auto& stored = std::as_const(w).document().find_layer(smart)->smart_filter_stack()->entries;
    require(std::get<GaussianBlurSmartFilter>(stored.front().parameters).radius_pixels == 0.3,
            "typed fractional radius was applied");
    ThemeManager::instance().set_preference(ColorSchemePreference::Dark, false);
    interact("filterRadiusSpin", "0.30", "4.5", false, gaussian);
    interact("filterRadiusSpin", "0.30", {}, false, gaussian);
    app_settings().setValue("filters/lastGaussianBlurRadius", 2.5);
    interact("filterRadiusSpin", "0.30", {}, false, [&] { w.edit_smart_filter(smart, 0); });
    interact("filterRadiusSpin", "10.00", {}, false, [&] { w.high_pass_smart_filter_dialog(smart); });

    w.select_layers_in_layer_list({pixel}, pixel);
    // Ordinary pixels now use the same two-decimal Smart Filter dialog.
    interact("filterRadiusSpin", "2.50", {}, false, [&] { w.apply_filter("patchy.filters.gaussian_blur"); });
    std::cout << "PASS filter focus in light and dark, fractional radius, Cancel and existing filter values\n";
  }

  static void check_recorded_layer_style_actions() {
    MainWindow w;
    const auto pixel_format = PixelFormat::rgba8();
    const std::string pattern_id = "ca6b20ac-76ac-4471-810e-240f30248efe";
    PixelBuffer pixels(24, 24, pixel_format);
    pixels.clear(255);
    PixelBuffer recorded_tile(2, 2, pixel_format);
    recorded_tile.clear(255);
    Document source(24, 24, pixel_format);
    const auto artwork = source.add_pixel_layer("Record here", pixels).id();
    const auto palette = source.add_pixel_layer("Effect palette", pixels).id();
    auto& palette_style = source.find_layer(palette)->layer_style();
    const RgbColor blue{20, 50, 220};
    palette_style.color_overlays.push_back({true, BlendMode::Normal, blue, 1.0F});
    LayerPatternOverlay overlay;
    overlay.enabled = true;
    overlay.pattern_name = "Recorded tile";
    overlay.pattern_id = pattern_id;
    overlay.scale = 1.5F;
    palette_style.pattern_overlays.push_back(overlay);
    source.metadata().patterns.adopt({pattern_id, overlay.pattern_name, recorded_tile});
    w.add_document_session(std::move(source), "Record effect actions");
    w.show();
    w.select_layers_in_layer_list({artwork}, artwork);
    w.recording_name_ = "Layer effect actions QA";
    const auto dialog_edit = [&](LayerStyleEffect effect, const char* control, int value, bool accept = true) {
      bool found = false;
      QTimer::singleShot(0, &w, [&] {
        auto* dialog = w.findChild<QDialog*>("patchyLayerStyleDialog");
        if (!dialog) return;
        auto* spin = dialog->findChild<QSpinBox*>(QString::fromLatin1(control));
        found = spin != nullptr;
        if (spin) spin->setValue(value);
        dialog->done(found && accept ? QDialog::Accepted : QDialog::Rejected);
      });
      w.edit_active_layer_style(effect);
      require(found, control);
    };
    dialog_edit(LayerStyleEffect::Stroke, "layerStyleStrokeSizeSpin", 14, false);
    dialog_edit(LayerStyleEffect::Stroke, "layerStyleStrokeSizeSpin", 9);
    dialog_edit(LayerStyleEffect::DropShadow, "layerStyleDropShadowDistanceSpin", 21);
    dialog_edit(LayerStyleEffect::ColorOverlay, "layerStyleColorOverlayOpacitySpin", 61);
    w.copy_layer_effect_to(palette, artwork, LayerStyleEffect::ColorOverlay, 0);
    w.copy_layer_effect_to(palette, artwork, LayerStyleEffect::PatternOverlay, 0);
    w.set_layer_effects_visible(artwork, false);
    w.set_layer_effects_visible(artwork, false); // no-op
    w.set_layer_effects_visible(artwork, true);
    w.set_layer_effect_enabled(artwork, LayerStyleEffect::Stroke, 0, false);
    w.set_layer_effect_enabled(artwork, LayerStyleEffect::Stroke, 0, true);
    require(!w.reorder_layer_effect(artwork, LayerStyleEffect::ColorOverlay, 0, LayerStyleEffect::Stroke, 0),
            "cross-kind reorder refused");
    require(w.reorder_layer_effect(artwork, LayerStyleEffect::ColorOverlay, 0, LayerStyleEffect::ColorOverlay, 1),
            "move a real repeated effect");
    w.recording_name_.clear();
    const auto steps = w.recorded_actions_.value("Layer effect actions QA").toList();
    QStringList kinds;
    for (const auto& step : steps) kinds.push_back(step.toMap().value("kind").toString());
    const auto step_list = QStringLiteral("Expected 10 style-only steps (no implicit selection, cancel or no-op); recorded: %1")
                               .arg(kinds.join(QStringLiteral(", "))).toStdString();
    require(steps.size() == 10, step_list.c_str());
    for (int i = 0; i < 5; ++i) {
      require(steps[i].toMap().value("kind") == "addLayerEffect" && !steps[i].toMap().value("data").toByteArray().isEmpty(),
              "each add has its own effect payload");
    }
    require(steps[5].toMap().value("kind") == "setLayerStylesVisible" &&
            steps[7].toMap().value("kind") == "setLayerEffectEnabled" &&
            steps[9].toMap().value("kind") == "reorderLayerEffect" &&
            !steps[5].toMap().contains("data") && !steps[7].toMap().contains("data") && !steps[9].toMap().contains("data"),
            "eyes and reorder do not carry a replacement stack");

    Document destination(24, 24, pixel_format);
    const auto target = destination.add_pixel_layer("Different playback layer", pixels).id();
    auto& initial = destination.find_layer(target)->layer_style();
    const LayerColorOverlay unrelated{true, BlendMode::Normal, {30, 190, 80}, 0.25F};
    initial.color_overlays.push_back(unrelated);
    initial.vector_mask_hides_effects = true;
    PixelBuffer existing_tile(2, 2, pixel_format);
    existing_tile.clear(0);
    for (int y = 0; y < 2; ++y) for (int x = 0; x < 2; ++x) existing_tile.pixel(x, y)[3] = 255;
    // An unrelated pattern overlay owns this ID, but has different pixels.
    auto existing_overlay = overlay;
    existing_overlay.enabled = false;
    initial.pattern_overlays.push_back(existing_overlay);
    destination.metadata().patterns.adopt({pattern_id, "Different tile", existing_tile});
    w.add_document_session(std::move(destination), "Replay effect actions");
    w.select_layers_in_layer_list({target}, target);
    const auto style = [&]() -> const LayerStyle& { return std::as_const(w).document().find_layer(target)->layer_style(); };
    for (qsizetype i = 0; i < steps.size() - 1; ++i) {
      require(w.replay_step(steps[i].toMap()), "play individual style action");
      if (i == 5) require(!style().effects_visible && style().strokes[0].enabled, "master hide leaves effect flags alone");
      if (i == 7) require(style().effects_visible && !style().strokes[0].enabled, "effect hide leaves the master on");
    }
    require(style().strokes.size() == 1 && style().strokes[0].size == 9 && style().strokes[0].enabled &&
            style().drop_shadows.size() == 1 && style().drop_shadows[0].distance == 21 &&
            style().color_overlays.size() == 3 && std::abs(style().color_overlays[0].opacity - 0.61F) < 0.001F,
            "dialog parameters round trip without losing the destination overlay");
    require(style().pattern_overlays.size() == 2 && style().pattern_overlays[0].scale == 1.5F &&
            style().pattern_overlays[0].pattern_id != pattern_id && style().pattern_overlays[1] == existing_overlay,
            "recorded pattern is imported without replacing a colliding tile");
    const auto& patterns = std::as_const(w).document().metadata().patterns;
    const auto* imported = patterns.find(style().pattern_overlays[0].pattern_id);
    require(imported && std::ranges::equal(imported->tile.data(), std::as_const(recorded_tile).data()) &&
            std::ranges::equal(patterns.find(pattern_id)->tile.data(), std::as_const(existing_tile).data()),
            "original and recorded pattern pixels both survive");
    require(style().vector_mask_hides_effects && style().color_overlays.back() == unrelated,
            "unrelated blending options and effects are unchanged");

    const auto composite_before = Compositor{}.flatten_rgb8(std::as_const(w).document());
    require(w.replay_step(steps.last().toMap()) && style().color_overlays.front().color == blue,
            "reorder moves the destination's same-kind instance, not a snapshot from recording");
    const auto composite_after = Compositor{}.flatten_rgb8(std::as_const(w).document());
    require(!std::ranges::equal(composite_before.data(), composite_after.data()), "same-kind order affects rendering");
    w.undo();
    require(style().color_overlays[1].color == blue, "reorder has a single undo step");
    w.redo();
    const auto reopened = psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(w.session().document_for_write()));
    require(reopened.layers().size() == 1 && reopened.layers()[0].layer_style().color_overlays.size() == 3 &&
            reopened.layers()[0].layer_style().color_overlays.front().color == blue,
            "same-kind reorder survives PSD reopen");
    const auto composite_reopened = Compositor{}.flatten_rgb8(reopened);
    require(std::ranges::equal(composite_after.data(), composite_reopened.data()), "reopened document renders in the saved order");
    std::cout << "PASS layer effect action parameters, eyes, pattern imports and repeated effect order\n";
  }

  static void check_recorded_layer_moves() {
    MainWindow w;
    Document doc(64, 48, PixelFormat::rgba8());
    const auto first = doc.add_pixel_layer("Base artwork", PixelBuffer(64, 48, doc.format())).id();
    const auto source = doc.add_pixel_layer("Moving artwork", PixelBuffer(64, 48, doc.format())).id();
    const auto target = doc.add_pixel_layer("Target artwork", PixelBuffer(64, 48, doc.format())).id();
    w.add_document_session(std::move(doc), "Recorded layer moves");
    w.show();
    w.select_layers_in_layer_list({source}, source);
    w.recording_name_ = "Layer movement QA";
    w.move_active_layer(1);
    w.arrange_selected_layers_to_end(false);
    require(w.apply_layer_drop_move({{source}, target, LayerDropPosition::AboveItem}),
            "drop moves the layer relative to a named target");
    w.recording_name_.clear();
    const auto steps = w.recorded_actions_.value("Layer movement QA").toList();
    require(steps.size() == 3 && steps[0].toMap().value("kind") == "moveLayer" &&
            steps[1].toMap().value("kind") == "moveLayerToEnd" &&
            steps[2].toMap().value("kind") == "moveLayerByDrop", "arrangements record their own steps");
    require(std::as_const(w).document().layers().back().id() == source, "drag reaches the requested destination");
    w.undo();
    require(std::as_const(w).document().layers().front().id() == source, "one undo reverts drag");
    require(w.replay_step(steps[2].toMap()) && std::as_const(w).document().layers().back().id() == source,
            "replay uses the relative destination");
    auto missing = steps[2].toMap();
    missing.insert("target", QVariantMap{{"name", "Missing target"}});
    require(w.replay_step(missing) && std::as_const(w).document().layers().back().id() == source,
            "a missing destination leaves the stack alone");

    auto* styled = w.document().find_layer(source);
    styled->layer_style().color_overlays.push_back({true, BlendMode::Normal, {255, 0, 0}, 1});
    w.recording_name_ = "Layer style QA";
    w.record_layer_template("style", *styled);
    w.recording_name_.clear();
    const auto style_step = w.recorded_actions_.value("Layer style QA").toList().front().toMap();
    w.select_layers_in_layer_list({target}, target);
    require(w.replay_step(style_step) && w.session().expanded_layer_effects.contains(target),
            "applying recorded effects opens the list");
    w.transfer_layer_style(source, first, true);
    const auto count = [&](LayerId id) { return std::as_const(w).document().find_layer(id)->layer_style().effect_count(); };
    require(count(source) == 1 && count(first) == 1, "Alt-copy leaves both effect stacks");
    w.transfer_layer_style(source, target, false);
    require(count(source) == 0 && count(target) == 1, "move transfers the effect stack");
    w.undo();
    require(count(source) == 1 && count(target) == 1, "one undo restores the source");
    w.redo();
    require(count(source) == 0 && count(target) == 1, "redo performs the move");
    const auto bytes = psd::DocumentIo::write_layered_rgb8(w.session().document_for_write());
    const auto reopened = psd::DocumentIo::read(bytes);
    const auto saved_target = std::find_if(reopened.layers().begin(), reopened.layers().end(),
                                           [](const Layer& layer) { return layer.name() == "Target artwork"; });
    std::set<LayerId> expanded, collapsed;
    collect_initial_layer_fx_disclosure(reopened.layers(), expanded, collapsed);
    require(saved_target != reopened.layers().end() && saved_target->layer_style().effect_count() == 1 &&
            expanded.contains(saved_target->id()), "effects and their disclosure survive PSD reopen");
    w.document().find_layer(first)->set_lock_flags(kLayerLockAll);
    w.transfer_layer_style(target, first, false);
    require(count(target) == 1 && count(first) == 1, "locked targets cannot consume the source style");
    w.document().find_layer(first)->set_lock_flags(kLayerLockNone);
    w.create_layer_folder_from_layers({source, first});
    const auto group_id = w.document().active_layer_id().value();
    w.select_layers_in_layer_list({source}, source);
    w.recording_name_ = "Move out of group QA";
    w.move_selected_layers_out_of_folder(true);
    w.recording_name_.clear();
    const auto out = w.recorded_actions_.value("Move out of group QA").toList();
    require(out.size() == 1 && out.front().toMap().value("kind") == "moveLayerOutOfFolder",
            "moving out of a group records the direction");
    w.undo();
    require(layer_contains_descendant(*std::as_const(w).document().find_layer(group_id), source),
            "undo puts the layer inside its group");
    w.select_layers_in_layer_list({source}, source);
    require(w.replay_step(out.front().toMap()) &&
            !layer_contains_descendant(*std::as_const(w).document().find_layer(group_id), source),
            "replay moves the selected layer out of its group");
    std::cout << "PASS recorded layer moves, style disclosure, copy and move with history\n";
  }

  static void check_recorded_convert_to_smart_object() {
    MainWindow w;
    Document recording(64, 48, PixelFormat::rgba8());
    PixelBuffer pixels(64, 48, recording.format());
    pixels.clear(255);
    const auto recording_id = recording.add_pixel_layer("Recording artwork", pixels).id();
    w.add_document_session(std::move(recording), "Record Smart Object conversion");
    w.show();
    w.select_layers_in_layer_list({recording_id}, recording_id);
    const auto recording_session_id = w.session().session_id;
    auto* tree = w.findChild<QTreeWidget*>("studioActionList");
    auto* record = w.findChild<QPushButton*>("actionRecordButton");
    auto* stop = w.findChild<QPushButton*>("actionStopButton");
    auto* play = w.findChild<QPushButton*>("actionPlayButton");
    auto* convert = w.findChild<QAction*>("layerConvertSmartObjectAction");
    require(tree && record && stop && play && convert && convert->isEnabled(),
            "the Actions dock and Convert to Smart Object command are available");

    const QString action_name = QStringLiteral("Convert to Smart Object QA");
    tree->setCurrentItem(nullptr);
    QTimer::singleShot(0, &w, [action_name] {
      if (auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
        dialog->setTextValue(action_name);
        dialog->accept();
      }
    });
    record->click();
    require(w.recording_name_ == action_name, "recording starts from the Actions dock");
    convert->trigger();
    stop->click();
    const auto* source = std::as_const(w).document().find_layer(recording_id);
    require(source && layer_is_smart_object(*source), "the command converts the recording selection");
    auto* action_item = tree->currentItem();
    require(action_item && action_item->childCount() == 1 &&
            action_item->child(0)->text(0) == MainWindow::tr("Convert to Smart Object"),
            "the Actions dock shows one named conversion step");
    const auto steps = w.recorded_actions_.value(action_name).toList();
    require(steps == QVariantList{QVariantMap{{"kind", "convertToSmartObject"}}},
            "the conversion step contains no recording-document layers or history");

    Document playback(64, 48, PixelFormat::rgba8());
    const auto unselected = playback.add_pixel_layer("Keep outside", pixels).id();
    const auto selected = playback.add_pixel_layer("Playback artwork", pixels).id();
    Layer folder(playback.allocate_layer_id(), "Playback group", LayerKind::Group);
    const auto child_id = playback.allocate_layer_id();
    folder.add_child(Layer(child_id, "Playback child", pixels));
    const auto folder_id = playback.add_layer(std::move(folder)).id();
    w.add_document_session(std::move(playback), "Play Smart Object conversion");
    require(w.session().session_id != recording_session_id, "playback uses a different document");
    w.select_layers_in_layer_list({folder_id, child_id, selected}, folder_id);
    const auto undo_count = w.session().history.undo_stack().size();
    tree->setCurrentItem(action_item);
    play->click();

    const auto& result = std::as_const(w).document();
    const auto* converted = result.find_layer(folder_id);
    require(converted && layer_is_smart_object(*converted) && result.active_layer_id() == folder_id &&
            result.layers().size() == 2 && result.find_layer(unselected) && !result.find_layer(selected),
            "playback converts just the new document's selected layer trees in their topmost slot");
    const auto* embedded = result.metadata().smart_objects.find(smart_object_source_uuid(*converted));
    require(embedded && embedded->file_bytes, "playback creates embedded contents");
    const auto contents = psd::DocumentIo::read(*embedded->file_bytes);
    require(contents.layers().size() == 2 && contents.layers().front().name() == "Playback artwork" &&
            contents.layers().back().name() == "Playback group" &&
            contents.layers().back().children().size() == 1 &&
            contents.layers().back().children().front().name() == "Playback child",
            "the embedded PSB contains playback layers and the selected descendant only once");
    require(w.session().history.undo_stack().size() == undo_count + 1 && action_item->childCount() == 1,
            "playback creates one local undo and does not append to the action");
    w.undo();
    const auto& restored = std::as_const(w).document();
    const auto* restored_folder = restored.find_layer(folder_id);
    require(restored.layers().size() == 3 && restored.find_layer(selected) && restored_folder &&
            restored_folder->kind() == LayerKind::Group && restored.find_layer(child_id) &&
            w.session().history.undo_stack().size() == undo_count,
            "one undo restores the playback document's original layers");
    std::cout << "PASS recorded Convert to Smart Object on another document\n";
  }

  static void check_group_style_shortcut() {
    const QString action_name = QStringLiteral("打组变红");
    const auto hotkey_id = QStringLiteral("recorded.") + action_name;
    const QKeySequence shortcut(Qt::Key_F7);
    Document styled(1, 1, PixelFormat::rgba8());
    auto& template_layer = styled.add_pixel_layer("Style", PixelBuffer(1, 1, styled.format()));
    template_layer.layer_style().color_overlays.push_back({true, BlendMode::Normal, {255, 0, 0}, 1});
    const auto bytes = psd::DocumentIo::write_layered_rgb8(styled);
    const QByteArray serialized_style(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    for (const bool multiple : {false, true}) {
      ThemeManager::instance().set_preference(multiple ? ColorSchemePreference::Light
                                                       : ColorSchemePreference::Dark, false);
      QVariantList members{QVariantMap{{"active", true}, {"name", "Recording-time active layer"}}};
      if (multiple) members.append(QVariantMap{{"active", false}, {"name", "Additional selected layer"}});
      const QVariantList steps{QVariantMap{{"kind", "group"}, {"members", members}},
                               QVariantMap{{"kind", "style"}, {"data", serialized_style}}};
      app_settings().setValue("customActions/library", QVariantMap{{action_name, steps}});
      MainWindow window;
      window.show();

      Document doc(160, 120, PixelFormat::rgba8());
      const auto extra = doc.add_pixel_layer("Additional selected layer", PixelBuffer(160, 120, doc.format())).id();
      const auto active = doc.add_pixel_layer("Current active layer", PixelBuffer(160, 120, doc.format())).id();
      window.add_document_session(std::move(doc), "F7 group and color");
      const auto selected = multiple ? std::vector<LayerId>{active, extra} : std::vector<LayerId>{active};
      window.select_layers_in_layer_list(selected, active);
      auto overrides = window.hotkey_registry_.overrides();
      overrides.insert(hotkey_id, {shortcut});
      window.hotkey_registry_.apply_overrides(overrides);
      const auto* command = window.hotkey_registry_.find_command(hotkey_id);
      require(command && command->action && command->action->shortcuts().contains(shortcut),
              "F7 is bound to the saved action");
      QShortcutEvent key(shortcut);
      QApplication::sendEvent(command->action, &key);
      QApplication::processEvents();

      const auto& result = std::as_const(window).document();
      const auto id = result.active_layer_id().value();
      const auto* group = result.find_layer(id);
      require(group && group->kind() == LayerKind::Group && group->children().size() == selected.size(),
              "F7 creates a group for the intended layers");
      const auto& overlays = group->layer_style().color_overlays;
      require(overlays.size() == 1 && overlays.front().enabled && overlays.front().color == RgbColor{255, 0, 0},
              "the saved action styles the group red");
      auto* list = dynamic_cast<LayerListWidget*>(window.layer_list_);
      auto* row = list ? list->itemWidget(list->item_for_layer_id(id)) : nullptr;
      require(row && row->findChild<QWidget*>("layerEffectEntryRow") && window.session().expanded_layer_effects.contains(id),
              "the group's red effect row is expanded after the shortcut");
      if (const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !capture.isEmpty()) {
        require(list->grab().save(capture + (multiple ? "/f7-multiple-light.png" : "/f7-single-dark.png")),
                "capture the expanded group style");
      }
    }
    std::cout << "PASS F7 reveals the red group style for one or multiple selected layers\n";
  }

  static void check_styled_text_move_preview() {
    constexpr int width = 1800, height = 1440;
    Document doc(width, height, PixelFormat::rgba8());
    PixelBuffer background(width, height, doc.format());
    background.clear(255);
    doc.add_pixel_layer("White", std::move(background));
    PixelBuffer ink(1150, 960, doc.format());
    ink.clear(255);
    Layer text(doc.allocate_layer_id(), "Styled text preview fixture", std::move(ink));
    const auto id = text.id();
    text.metadata()[kLayerMetadataText] = "Preview fixture";
    text.set_bounds(Rect{250, 180, 1150, 960});
    text.layer_style().color_overlays.push_back({true, BlendMode::Normal, {150, 40, 70}, 1});
    doc.add_layer(std::move(text));
    CanvasWidget canvas;
    canvas.resize(840, 640);
    canvas.set_document(&doc);
    canvas.set_tool(CanvasTool::Move);
    canvas.set_show_transform_controls(false);
    canvas.set_auto_select_layer(false);
    canvas.set_snap_enabled(false);
    canvas.set_selected_layer_ids({id});
    canvas.show();
    const auto send = [&](QEvent::Type type, const QPoint point, Qt::MouseButton button, Qt::MouseButtons buttons) {
      const auto local = canvas.widget_position_for_document_point(point);
      QMouseEvent event(type, local, canvas.mapToGlobal(local), button, buttons, Qt::NoModifier);
      QApplication::sendEvent(&canvas, &event);
      QApplication::processEvents();
    };
    const auto until = [](const auto& ready) {
      QElapsedTimer timeout;
      timeout.start();
      while (!ready() && timeout.elapsed() < 5000) {
        QApplication::processEvents();
        QThread::msleep(5);
      }
      return ready();
    };
    for (const auto zoom : {1.0, 1.5}) {
      const QPoint start(1000, 700);
      canvas.center_view_on_document_point(start, zoom);
      QApplication::processEvents();
      const QPoint delta(-90, 35);
      require(canvas.rect().contains(canvas.widget_position_for_document_point(start)), "drag starts within the view");
      const auto before = canvas.render_cache_diagnostics().move_proxy_previews;
      send(QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
      send(QEvent::MouseMove, start + delta, Qt::NoButton, Qt::LeftButton);
      require(until([&] { return canvas.render_cache_diagnostics().move_proxy_previews > before; }),
              "styled text uses the translated preview at this zoom");
      const auto sample = canvas.widget_position_for_document_point(start + QPoint(-48, -70));
      const auto mid = canvas.grab().toImage();
      const auto bounds = std::as_const(doc).find_layer(id)->bounds();
      send(QEvent::MouseButtonRelease, start + delta, Qt::LeftButton, Qt::NoButton);
      require(until([&] { return canvas.render_settled(); }), "styled move settles");
      const auto moved = std::as_const(doc).find_layer(id)->bounds();
      require(moved.x - bounds.x == delta.x() && moved.y - bounds.y == delta.y(),
              "committed move matches the drag");
      const auto after = canvas.grab().toImage();
      const auto dpr = mid.devicePixelRatio();
      const auto color = mid.pixelColor(qRound(sample.x() * dpr), qRound(sample.y() * dpr));
      require(color == after.pixelColor(qRound(sample.x() * dpr), qRound(sample.y() * dpr)) && color.red() > color.green(),
              "the overlay color is the same in the preview and final image");
    }
    std::cout << "PASS styled text drag preview and final overlay at 100% and 150%\n";
  }

  static void check_review_alignment() {
    MainWindow w;
    Document d(640,240,PixelFormat::rgba8());
    d.add_pixel_layer("Base",PixelBuffer(640,240,PixelFormat::rgba8()));
    w.add_document_session(std::move(d),"Review15");
    w.show();
    w.add_text_at({120,75});
    auto* editor=w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor,"inline editor");
    editor->insertPlainText(QStringLiteral("2026年12月04日 13:57:19"));
    w.commit_active_text_editor();
    const auto id=*w.document().active_layer_id();
    w.select_layers_in_layer_list({id},id);
    w.open_text_character_dialog();
    const auto ink=[&] {
      const auto* layer=std::as_const(w).document().find_layer(id);
      const auto box=visible_alpha_local_bounds(*layer);
      require(box.has_value(),"visible ink");
      return QPoint(layer->bounds().x+box->x,layer->bounds().y+box->y);
    };
    const auto anchor=ink();
    for (int round=0;round<10;++round) for (int i : {2,0,1}) {
      auto* b=w.findChild<QToolButton*>(QString("characterLayerAlign%1").arg(i));
      require(b && b->isEnabled(),"alignment control enabled");
      b->click(); QApplication::processEvents();
      require(w.current_text_alignment_name()==QStringList{"left","center","right"}[i],"applied alignment");
      if(ink()!=anchor) throw std::runtime_error(QString("ink moved %1,%2 -> %3,%4 at %5").arg(anchor.x()).arg(anchor.y()).arg(ink().x()).arg(ink().y()).arg(i).toStdString());
    }
    if (const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !capture.isEmpty()) {
      if (auto* character = w.findChild<QWidget*>("textCharacterDialog"))
        character->grab().save(capture + "/character.png");
    }
    w.findChild<QToolButton*>("characterLayerAlign2")->click();
    const auto rightEdge = [&] {
      const auto* layer = std::as_const(w).document().find_layer(id);
      const auto box = visible_alpha_local_bounds(*layer).value();
      return layer->bounds().x + box.x + box.width;
    };
    const int rightBefore = rightEdge();
    auto* tracking = w.findChild<QLineEdit*>("textCharacterTrackingSpin");
    require(tracking, "character tracking control exists");
    const auto check_tracking = [&](const auto& right_edge) {
      const auto before = right_edge();
      for (const int amount : {200, -80, 0}) {
        tracking->setText(QString::number(amount / 10.0) + QStringLiteral("%"));
        tracking->setModified(true);
        tracking->editingFinished();
        require(std::abs(right_edge() - before) <= 1, "tracking leaves the right guide fixed");
      }
    };
    check_tracking(rightEdge);
    w.edit_text_layer(id);
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "reopen right-aligned point text");
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText("11");
    w.commit_active_text_editor();
    std::cout << "right edge before and after typing: " << rightBefore << " " << rightEdge() << std::endl;
    require(std::abs(rightEdge() - rightBefore) <= 1, "appending digits keeps the right-aligned edge");
    w.edit_text_layer(id);
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    for (int mode : {0, 1, 2}) {
      w.findChild<QToolButton*>(QString("characterLayerAlign%1").arg(mode))->click();
      w.update_text_editor_preview(editor);
      const auto bounds = editor->property("patchy.pointTextInkBounds").toRect();
      auto* outline = w.canvas_->findChild<QWidget*>("pointTextEditOutline");
      const auto* preview = std::as_const(w).document().find_layer(editor->property("patchy.textPreviewLayerId").toULongLong());
      require(preview && outline && outline->isVisible(), "point-text alignment shows the ink outline");
      const auto ink = visible_alpha_local_bounds(*preview).value();
      require(bounds == QRect(preview->bounds().x + ink.x, preview->bounds().y + ink.y, ink.width, ink.height),
              "point-text edit outline uses the live ink after changing alignment");
    }
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText("11");
    w.commit_active_text_editor();
    require(std::abs(rightEdge() - rightBefore) <= 1, "same-session alignment anchors appended digits");
    for (int side : {0, 1, 2}) {
      w.findChild<QToolButton*>(QString("characterLayerAlign%1").arg(side))->click();
      const auto horizontalAnchor = [&](LayerId target) {
        const auto* layer = std::as_const(w).document().find_layer(target);
        require(layer != nullptr, "rendered text layer");
        const auto box = visible_alpha_local_bounds(*layer).value();
        return layer->bounds().x + box.x + 0.5 * side * box.width;
      };
      const double initial = horizontalAnchor(id);
      w.edit_text_layer(id);
      editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      editor->selectAll();
      for (const QString& text : {QStringLiteral("6天"), QStringLiteral("网龄88"), QStringLiteral("ABC")}) {
        editor->insertPlainText(text);
        w.update_text_editor_preview(editor);
        auto preview = editor->property("patchy.textPreviewLayerId");
        require(preview.isValid(), "live text preview renders");
        std::cout << "alignment " << side << " text " << text.toStdString() << " live offset "
                  << horizontalAnchor(preview.toULongLong()) - initial << std::endl;
        require(std::abs(horizontalAnchor(preview.toULongLong()) - initial) <= 1, "live typing retains alignment anchor");
      }
      w.commit_active_text_editor();
      require(std::abs(horizontalAnchor(id) - initial) <= 1, "committed text retains alignment anchor");
    }
    for (int side : {1, 2, 0}) {
      w.findChild<QToolButton*>(QString("characterLayerAlign%1").arg(side))->click();
      const int clickX = 120 + 180 * side;
      w.add_text_at({clickX,180});
      editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(w.current_text_alignment_name() == QStringList{"left","center","right"}[side],
              "new point text uses the chosen typing alignment");
      editor->selectAll();
      for (const auto& text : {QStringLiteral("6天"), QStringLiteral("1234")}) {
        QInputMethodEvent ime;
        ime.setCommitString(text);
        QApplication::sendEvent(editor,&ime);
        w.update_text_editor_preview(editor);
        auto* layer = std::as_const(w).document().find_layer(editor->property("patchy.textPreviewLayerId").toULongLong());
        require(layer != nullptr, "IME preview appears");
        const auto inkBox = visible_alpha_local_bounds(*layer).value();
        const double x = layer->bounds().x + inkBox.x + 0.5 * side * inkBox.width;
        std::cout << "IME side=" << side << " click=" << clickX << " anchor=" << x << std::endl;
        require(std::abs(x - clickX) <= 1, "text grows around insertion point according to chosen alignment");
      }
      w.commit_active_text_editor();
    }
    w.add_text_at({30,130}, QRect(30,130,400,90));
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    editor->insertPlainText(QStringLiteral("¥176.70"));
    w.commit_active_text_editor();
    const auto boxId = *w.document().active_layer_id();
    const auto boxInkX = [&] {
      const auto* layer = std::as_const(w).document().find_layer(boxId);
      return layer->bounds().x + visible_alpha_local_bounds(*layer).value().x;
    };
    w.select_layers_in_layer_list({boxId},boxId);
    w.findChild<QToolButton*>("characterLayerAlign0")->click();
    const int left = boxInkX();
    w.findChild<QToolButton*>("characterLayerAlign2")->click();
    require(boxInkX() > left + 100, "right-align moves the glyphs across a wide text frame");
    const auto boxRight = [&] {
      const auto* layer = std::as_const(w).document().find_layer(boxId);
      const auto inkRect = visible_alpha_local_bounds(*layer).value();
      return layer->bounds().x + inkRect.x + inkRect.width;
    };
    check_tracking(boxRight);
    w.findChild<QToolButton*>("characterLayerAlign5")->click();
    check_tracking(boxRight);

    w.findChild<QToolButton*>("characterLayerAlign0")->click();
    require(std::abs(boxInkX() - left) <= 1, "left-align restores glyphs inside the same frame");
    w.edit_text_layer(boxId);
    editor=w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    const QRect frame=editor->geometry();
    const QStringList modes{"left","center","right","justify","justifyCenter","justifyRight","justifyAll"};
    for (const auto scheme : {ColorSchemePreference::Dark, ColorSchemePreference::Light}) {
      ThemeManager::instance().set_preference(scheme, false);
      for (int i : {4, 1, 5, 2, 6, 3, 0}) {
        auto* button = w.findChild<QToolButton*>(QString("characterLayerAlign%1").arg(i));
        require(button && button->isEnabled(), "box supports all seven modes");
        button->click();
        QApplication::processEvents();
        require(editor->geometry() == frame && w.current_text_alignment_name() == modes[i],
                "seven modes keep the frame fixed in both themes");
        if (const auto capture = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !capture.isEmpty()) {
          const QString theme_name = scheme == ColorSchemePreference::Dark ? "dark" : "light";
          require(w.grab().save(capture + QString("/alignment-box-%1-%2.png").arg(theme_name, modes[i])),
                  "capture the seven paragraph modes in the app window");
        }
      }
    }
    w.commit_active_text_editor();
    std::cout<<"PASS 30 character panel alignment changes at invariant ink origin "<<anchor.x()<<","<<anchor.y()<<std::endl;

    // Regression: paragraph-alignment via the OPTIONS BAR right button. The user sets a
    // right-aligned point text, then types new characters; the right edge must stay pinned.
    const auto type_text = [](QTextEdit* ed, const QString& text) {
      QInputMethodEvent ime;
      ime.setCommitString(text);
      QApplication::sendEvent(ed, &ime);
      QApplication::processEvents();
    };
    auto* barRight = w.findChild<QPushButton*>("textAlignRightButton");
    require(barRight, "options bar right-align button exists");

    // Scene A: edit an existing layer, switch to right via options bar, then type at the end.
    w.edit_text_layer(id);
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "reopen for options-bar scene A");
    barRight->click();
    QApplication::processEvents();
    w.update_text_editor_preview(editor);
    const auto rightEdgeOf = [&] {
      const auto* preview = std::as_const(w).document().find_layer(editor->property("patchy.textPreviewLayerId").toULongLong());
      if (!preview) return -1;
      const auto box = visible_alpha_local_bounds(*preview).value();
      return preview->bounds().x + box.x + box.width;
    };
    const int barBefore = rightEdgeOf();
    editor->moveCursor(QTextCursor::End);
    type_text(editor, QStringLiteral("HHHHHHHH"));
    w.update_text_editor_preview(editor);
    const int barAfter = rightEdgeOf();
    require(std::abs(barAfter - barBefore) <= 2, "options-bar right align pins edge while typing existing");
    w.commit_active_text_editor();

    // Scene B: choose right on options bar with no session, then create point text and type.
    w.findChild<QPushButton*>("textAlignLeftButton")->click();
    QApplication::processEvents();
    barRight->click();
    QApplication::processEvents();
    w.add_text_at({160,180});
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "new text for options-bar scene B");
    require(w.current_text_alignment_name()=="right", "options-bar typing alignment is right");
    const int newBefore = rightEdgeOf();
    // Type character by character through real IME + debounced preview, as the user does.
    for (QChar ch : QStringLiteral("HHHHHHHH")) {
      type_text(editor, QString(ch));
      QEventLoop l; QTimer::singleShot(120, &l, &QEventLoop::quit); l.exec();
      require(std::abs(rightEdgeOf() - newBefore) <= 2, "each keystroke keeps the right edge pinned");
    }
    const int newAfter = rightEdgeOf();
    require(std::abs(newAfter - newBefore) <= 2, "options-bar right align pins edge while typing new text");
    w.commit_active_text_editor();

    // Scene C: multi-line point text (two paragraphs). The anchor setup in add_text_at and
    // apply_shown_text_alignment_to_editor is gated on blockCount()==1, so multiple paragraphs
    // may skip pinning the alignment and let the text march rightward.
    w.findChild<QPushButton*>("textAlignLeftButton")->click();
    QApplication::processEvents();
    barRight->click();
    QApplication::processEvents();
    w.add_text_at({200,180});
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "new text for options-bar scene C");
    type_text(editor, QStringLiteral("第一行文字"));
    type_text(editor, QStringLiteral("\n第二行文字"));
    w.update_text_editor_preview(editor);
    const int multiBefore = rightEdgeOf();
    type_text(editor, QStringLiteral("继续输入更多文字"));
    w.update_text_editor_preview(editor);
    const int multiAfter = rightEdgeOf();
    require(editor->document()->blockCount() == 2, "multi-line scene has two paragraphs");
    require(std::abs(multiAfter - multiBefore) <= 2, "options-bar right align pins edge for multi-line text");
    w.commit_active_text_editor();

    // Scene D: reopen that committed MULTI-paragraph right-aligned layer and append text.
    // The anchor setup in add_text_at is gated on blockCount()==1, so a multi-paragraph layer
    // loses its right anchor on re-edit and the glyphs march rightward (the user's bug).
    const auto multiId = *w.document().active_layer_id();
    const auto committedRight = [&] {
      const auto* layer = std::as_const(w).document().find_layer(multiId);
      const auto box = visible_alpha_local_bounds(*layer).value();
      return layer->bounds().x + box.x + box.width;
    };
    const int reopenBefore = committedRight();
    w.edit_text_layer(multiId);
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "reopen multi-paragraph right-aligned layer");
    editor->moveCursor(QTextCursor::End);
    type_text(editor, QStringLiteral("追加文字"));
    w.update_text_editor_preview(editor);
    w.commit_active_text_editor();
    const int reopenAfter = committedRight();
    require(std::abs(reopenAfter - reopenBefore) <= 2, "re-editing multi-paragraph right text pins the edge");

    // Scene E: CENTER alignment. The user reported center also grows left-to-right. The center
    // anchor (bounds.x + ink.x + 0.5*width) must stay put as characters are typed.
    w.findChild<QPushButton*>("textAlignLeftButton")->click();
    QApplication::processEvents();
    w.findChild<QPushButton*>("textAlignCenterButton")->click();
    QApplication::processEvents();
    w.add_text_at({300,180});
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "new text for center scene");
    const auto centerOf = [&] {
      const auto* preview = std::as_const(w).document().find_layer(editor->property("patchy.textPreviewLayerId").toULongLong());
      if (!preview) return -1;
      const auto box = visible_alpha_local_bounds(*preview).value();
      return preview->bounds().x + box.x + box.width / 2;
    };
    type_text(editor, QStringLiteral("HH"));
    w.update_text_editor_preview(editor);
    const int centerBefore = centerOf();
    type_text(editor, QStringLiteral("HHHHHH"));
    w.update_text_editor_preview(editor);
    const int centerAfter = centerOf();
    require(std::abs(centerAfter - centerBefore) <= 2, "center alignment pins text center while typing");
    w.commit_active_text_editor();
    std::cout << "PASS options-bar paragraph right alignment while typing" << std::endl;
  }
  // Reproduce the user's recording: an already-committed CENTER-aligned point-text layer is
  // re-opened and more digits are appended at the end. The live ink center must stay pinned;
  // if the center marches rightward, the newly typed glyphs are anchored at the left edge.
  static void check_center_reenedit_append() {
    MainWindow w;
    Document d(640, 240, PixelFormat::rgba8());
    d.add_pixel_layer("Base", PixelBuffer(640, 240, PixelFormat::rgba8()));
    w.add_document_session(std::move(d), "CenterReedit");
    w.show();

    w.findChild<QPushButton*>("textAlignCenterButton")->click();
    QApplication::processEvents();
    w.add_text_at({200, 90});
    auto* editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "inline editor for center layer");
    QInputMethodEvent first;
    first.setCommitString(QStringLiteral("66"));
    QApplication::sendEvent(editor, &first);
    QApplication::processEvents();
    w.commit_active_text_editor();
    const auto id = *w.document().active_layer_id();

    const auto centerOf = [&](LayerId target) {
      const auto* layer = std::as_const(w).document().find_layer(target);
      if (!layer) return -1.0;
      const auto box = visible_alpha_local_bounds(*layer);
      if (!box) return -1.0;
      return layer->bounds().x + box->x + 0.5 * box->width;
    };
    const double committedCenter = centerOf(id);
    std::cout << "committed center before re-edit: " << committedCenter << std::endl;

    // Re-open the committed layer, then append digits one by one through the real IME path.
    w.edit_text_layer(id);
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "reopen committed center layer");
    editor->moveCursor(QTextCursor::End);
    const auto previewCenter = [&] {
      const auto previewId = editor->property("patchy.textPreviewLayerId").toULongLong();
      return centerOf(previewId);
    };
    w.update_text_editor_preview(editor);
    const double liveBefore = previewCenter();
    for (QChar ch : QStringLiteral("11123311")) {
      QInputMethodEvent ime;
      ime.setCommitString(QString(ch));
      QApplication::sendEvent(editor, &ime);
      QApplication::processEvents();
    }
    w.update_text_editor_preview(editor);
    const double liveAfter = previewCenter();
    std::cout << "live center " << liveBefore << " -> " << liveAfter
              << " (drift " << (liveAfter - liveBefore) << ")" << std::endl;
    require(std::abs(liveAfter - liveBefore) <= 2,
            "re-edit center: live ink center pinned while appending digits");

    w.commit_active_text_editor();
    const double committedAfter = centerOf(id);
    std::cout << "committed center " << committedCenter << " -> " << committedAfter
              << " (drift " << (committedAfter - committedCenter) << ")" << std::endl;
    require(std::abs(committedAfter - committedCenter) <= 2,
            "re-edit center: committed ink center pinned while appending digits");

    // Scene matching the recording most closely: reopen, press the CENTER button again while
    // the session is live (the user said "先按了居中按钮"), then keep appending digits.
    w.edit_text_layer(id);
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "reopen for re-press-center scene");
    w.findChild<QPushButton*>("textAlignCenterButton")->click();
    QApplication::processEvents();
    w.update_text_editor_preview(editor);
    editor->moveCursor(QTextCursor::End);
    const double centerAfterRepress = previewCenter();
    std::cout << "center after re-press: " << centerAfterRepress << std::endl;
    for (QChar ch : QStringLiteral("99998888")) {
      QInputMethodEvent ime;
      ime.setCommitString(QString(ch));
      QApplication::sendEvent(editor, &ime);
      QApplication::processEvents();
    }
    w.update_text_editor_preview(editor);
    const double liveAfterRepress = previewCenter();
    std::cout << "live center after re-press+type " << centerAfterRepress << " -> " << liveAfterRepress
              << " (drift " << (liveAfterRepress - centerAfterRepress) << ")" << std::endl;
    require(std::abs(liveAfterRepress - centerAfterRepress) <= 2,
            "re-press center then type: live ink center pinned");
    w.commit_active_text_editor();
    const double committedAfterRepress = centerOf(id);
    std::cout << "committed center after re-press+type: " << committedAfterRepress << std::endl;
    require(std::abs(committedAfterRepress - centerAfterRepress) <= 2,
            "re-press center then type: committed ink center pinned");

    // MULTI-PARAGRAPH center text: add_text_at's anchor setup (line 9369) and
    // apply_shown_text_alignment_to_editor are gated on blockCount()==1, so a multi-line
    // centered layer may skip pinning the anchor and let the glyphs march rightward.
    w.findChild<QPushButton*>("textAlignCenterButton")->click();
    QApplication::processEvents();
    w.add_text_at({300, 120});
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "inline editor for multi-paragraph center layer");
    QInputMethodEvent ml1;
    ml1.setCommitString(QStringLiteral("缺考\n成绩"));
    QApplication::sendEvent(editor, &ml1);
    QApplication::processEvents();
    w.commit_active_text_editor();
    const auto multiId = *w.document().active_layer_id();
    const double multiCommittedCenter = centerOf(multiId);
    std::cout << "multi center before re-edit: " << multiCommittedCenter << std::endl;

    w.edit_text_layer(multiId);
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "reopen multi-paragraph center layer");
    editor->moveCursor(QTextCursor::End);
    const auto multiPreviewCenter = [&] {
      const auto previewId = editor->property("patchy.textPreviewLayerId").toULongLong();
      return centerOf(previewId);
    };
    w.update_text_editor_preview(editor);
    const double multiLiveBefore = multiPreviewCenter();
    for (QChar ch : QStringLiteral("6666")) {
      QInputMethodEvent ime;
      ime.setCommitString(QString(ch));
      QApplication::sendEvent(editor, &ime);
      QApplication::processEvents();
    }
    w.update_text_editor_preview(editor);
    const double multiLiveAfter = multiPreviewCenter();
    std::cout << "multi live center " << multiLiveBefore << " -> " << multiLiveAfter
              << " (drift " << (multiLiveAfter - multiLiveBefore) << ") blockCount="
              << editor->document()->blockCount() << std::endl;
    require(std::abs(multiLiveAfter - multiLiveBefore) <= 2,
            "multi-paragraph center: live ink center pinned while appending digits");
    w.commit_active_text_editor();
    const double multiCommittedAfter = centerOf(multiId);
    std::cout << "multi committed center " << multiCommittedCenter << " -> " << multiCommittedAfter
              << " (drift " << (multiCommittedAfter - multiCommittedCenter) << ")" << std::endl;
    require(std::abs(multiCommittedAfter - multiCommittedCenter) <= 2,
            "multi-paragraph center: committed ink center pinned while appending digits");
  }

  // Diagnostic for the alignment-loss bug reported 2026-12-10 (new recording):
  // "first typing is centered, but after pausing and re-entering the layer everything
  //  becomes left-aligned". Print the full round-trip state at every step.
  static void check_alignment_roundtrip_diag() {
    MainWindow w;
    Document d(900, 300, PixelFormat::rgba8());
    d.add_pixel_layer("Base", PixelBuffer(900, 300, PixelFormat::rgba8()));
    w.add_document_session(std::move(d), "AlignDiag");
    w.show();

    const auto dumpLayer = [&](const char* tag, LayerId id) {
      const auto* layer = std::as_const(w).document().find_layer(id);
      if (!layer) { std::cout << tag << " <no layer>" << std::endl; return; }
      const auto& m = layer->metadata();
      const auto pr = m.find(kLayerMetadataTextParagraphRuns);
      const auto tx = m.find(kLayerMetadataText);
      auto escaped = [](const std::string& s) {
        std::string out;
        for (const char c : s) out += (c == '\n') ? std::string("\\n") : (c == '\t') ? std::string("\\t") : std::string(1, c);
        return out;
      };
      std::cout << tag << " text=\"" << escaped(tx != m.end() ? tx->second : std::string())
                << "\" runs=\"" << escaped(pr != m.end() ? pr->second : std::string("<ABSENT>"))
                << "\"" << std::endl;
    };
    const auto inkCenter = [&](const char* tag) {
      auto* ed = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      const auto preview = ed ? ed->property("patchy.textPreviewLayerId").toULongLong() : 0;
      if (const auto* layer = std::as_const(w).document().find_layer(preview)) {
        if (const auto ink = visible_alpha_local_bounds(*layer)) {
          const double c = layer->bounds().x + ink->x + 0.5 * ink->width;
          std::cout << "  INKCENTER " << tag << " previewId=" << preview
                    << " left=" << (layer->bounds().x + ink->x)
                    << " right=" << (layer->bounds().x + ink->x + ink->width)
                    << " center=" << c << std::endl;
          return c;
        }
      }
      return -1.0;
    };
    const auto dumpEditor = [&](const char* tag) {
      auto* editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      if (!editor) { std::cout << tag << " <no editor>" << std::endl; return; }
      const auto blk = editor->document()->firstBlock();
      const auto shown = w.current_text_alignment_name();
      const auto inkX = editor->property("patchy.pointAlignmentInkX");
      const auto area = editor->property("patchy.documentTextArea");
      const auto flow = editor->property("patchy.documentTextFlow");
      const auto probe = [&](const char* key) {
        return editor->property(key).isValid() ? std::string("SET") : std::string("-");
      };
      std::cout << tag << " blockAlign=" << blk.blockFormat().alignment()
                << " shown=" << shown.toStdString()
                << " blocks=" << editor->document()->blockCount()
                << " inkX=" << (inkX.isValid() ? QString::number(inkX.toDouble()).toStdString() : std::string("INVALID"))
                << " flow=" << flow.toString().toStdString()
                << " area=" << area.toString().toStdString()
                << " editId=" << editor->property("patchy.editingLayerId").toULongLong()
                << " srcVisAnchor=" << probe("patchy.textEditorSourceVisibleAnchor")
                << " srcVisSize=" << probe("patchy.textEditorSourceVisibleSize")
                << " renderLocalRect=" << probe("patchy.textEditorRenderLocalRect")
                << " resizeModeAnchor=" << probe("patchy.resizeModeInkAnchor")
                << " transformOverride=" << probe("patchy.textTransformOverride")
                << " liveInkTrans=" << (editor->property("patchy.liveInkTranslation").isValid()
                     ? QString("%1,%2").arg(editor->property("patchy.liveInkTranslation").toPoint().x())
                                       .arg(editor->property("patchy.liveInkTranslation").toPoint().y()).toStdString()
                     : std::string("INVALID"))
                << " srcVisAnchor=" << probe("patchy.sourceVisibleAnchor")
                << " docTextX=" << (editor->property("patchy.documentTextX").isValid()
                      ? QString::number(editor->property("patchy.documentTextX").toInt()).toStdString() : std::string("INVALID"))
                << std::endl;
    };

    std::cout << "---- STEP 1: create new point text, press CENTER, type ----" << std::endl;
    w.findChild<QPushButton*>("textAlignCenterButton")->click();
    QApplication::processEvents();
    w.add_text_at({300, 120});
    dumpEditor("  after add_text_at:");
    auto* editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "editor for new center text");
    QInputMethodEvent e1;
    e1.setCommitString(QStringLiteral("66"));
    QApplication::sendEvent(editor, &e1);
    QApplication::processEvents();
    dumpEditor("  after typing 66:");
    w.commit_active_text_editor();
    const auto id = *w.document().active_layer_id();
    dumpLayer("  committed layer:", id);

    std::cout << "---- STEP 2: re-enter (edit_text_layer), inspect restored alignment ----" << std::endl;
    w.edit_text_layer(id);
    dumpEditor("  after re-edit:");
    dumpLayer("  layer still:", id);
    w.update_text_editor_preview(w.canvas_->findChild<QTextEdit*>("inlineTextEditor"));
    const double reCenterBefore = inkCenter("re-edit before typing");

    std::cout << "---- STEP 3: append digits after re-edit ----" << std::endl;
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "editor after re-edit");
    editor->moveCursor(QTextCursor::End);
    for (QChar ch : QStringLiteral("1111")) {
      QInputMethodEvent ime;
      ime.setCommitString(QString(ch));
      QApplication::sendEvent(editor, &ime);
      QApplication::processEvents();
      w.update_text_editor_preview(editor);
      inkCenter("typing");
    }
    dumpEditor("  after appending:");
    std::cout << "  >>> RE-EDIT DRIFT = " << (inkCenter("re-edit after typing") - reCenterBefore) << std::endl;
    w.commit_active_text_editor();
    dumpLayer("  committed layer:", id);

    std::cout << "---- STEP 4: re-enter a SECOND time ----" << std::endl;
    w.edit_text_layer(id);
    dumpEditor("  after 2nd re-edit:");
    w.commit_active_text_editor();

    std::cout << "---- STEP 5: click CENTER again while session live, then type ----" << std::endl;
    w.edit_text_layer(id);
    w.findChild<QPushButton*>("textAlignCenterButton")->click();
    QApplication::processEvents();
    dumpEditor("  after re-press CENTER:");
    editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "editor after re-press");
    editor->moveCursor(QTextCursor::End);
    for (QChar ch : QStringLiteral("2222")) {
      QInputMethodEvent ime;
      ime.setCommitString(QString(ch));
      QApplication::sendEvent(editor, &ime);
      QApplication::processEvents();
    }
    dumpEditor("  after typing more:");
    w.commit_active_text_editor();
    dumpLayer("  final layer:", id);
  }

  // Reproduce the recording: several centered text layers, re-enter each in turn, keep typing.
  // Tracks the ink center of every layer to catch "second re-edit loses alignment".
  static void check_multi_layer_alignment_session() {
    MainWindow w;
    Document d(900, 400, PixelFormat::rgba8());
    d.add_pixel_layer("Base", PixelBuffer(900, 400, PixelFormat::rgba8()));
    w.add_document_session(std::move(d), "MultiLayerAlign");
    w.show();

    const auto centerOf = [&](LayerId id) {
      const auto* layer = std::as_const(w).document().find_layer(id);
      if (!layer) return -1.0;
      const auto ink = visible_alpha_local_bounds(*layer);
      return ink ? layer->bounds().x + ink->x + 0.5 * ink->width : -1.0;
    };
    const auto typeInto = [&](QTextEdit* ed, const QString& s) {
      for (QChar ch : s) {
        QInputMethodEvent ime;
        ime.setCommitString(QString(ch));
        QApplication::sendEvent(ed, &ime);
        QApplication::processEvents();
      }
    };

    // Create three centered point-text layers at distinct x positions.
    std::vector<LayerId> ids;
    for (int i = 0; i < 3; ++i) {
      w.findChild<QPushButton*>("textAlignCenterButton")->click();
      QApplication::processEvents();
      w.add_text_at({200 + i * 200, 100});
      auto* ed = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(ed, "editor for new layer");
      typeInto(ed, QStringLiteral("66"));
      w.commit_active_text_editor();
      const auto id = *w.document().active_layer_id();
      ids.push_back(id);
      std::cout << "created layer " << i << " id=" << id << " center=" << centerOf(id)
                << " shown=" << w.current_text_alignment_name().toStdString() << std::endl;
    }

    // Now re-enter each layer in turn, append digits, and check the center stays pinned.
    for (int pass = 1; pass <= 3; ++pass) {
      for (int i = 0; i < 3; ++i) {
        const auto id = ids[i];
        const double before = centerOf(id);
        w.edit_text_layer(id);
        auto* ed = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
        require(ed, "editor re-entered");
        const QString shown = w.current_text_alignment_name();
        ed->moveCursor(QTextCursor::End);
        typeInto(ed, QStringLiteral("1111"));
        w.update_text_editor_preview(ed);
        w.commit_active_text_editor();
        const double after = centerOf(id);
        std::cout << "pass " << pass << " layer " << i
                  << " shown=" << shown.toStdString()
                  << " center " << before << " -> " << after
                  << " drift=" << (after - before) << std::endl;
        require(shown == QStringLiteral("center"),
                "re-entered layer still shows center alignment");
        require(std::abs(after - before) <= 2.0,
                "re-entered layer ink center stays pinned while typing");
      }
    }
  }

  // Reproduce a PSD-imported centered point-text layer (the recording's score table):
  // it carries patchy.psd.text.transform + PSD bounds + a source block, so the re-edit
  // session takes the "source visible anchor" path that the pure-Patchy tests never hit.
  static void check_psd_text_alignment_session() {
    const auto centerOf = [](const Layer& layer) {
      const auto ink = visible_alpha_local_bounds(layer);
      return ink ? layer.bounds().x + ink->x + 0.5 * ink->width : -1.0;
    };

    MainWindow w;
    Document d(900, 300, PixelFormat::rgba8());
    d.add_pixel_layer("Base", PixelBuffer(900, 300, PixelFormat::rgba8()));
    w.add_document_session(std::move(d), "PsdTextAlign");
    w.show();

    // Create a real centered point-text layer with a genuinely rendered raster.
    w.findChild<QPushButton*>("textAlignCenterButton")->click();
    QApplication::processEvents();
    w.add_text_at({300, 100});
    auto* firstEditor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(firstEditor, "editor for new centered text");
    QInputMethodEvent seed;
    seed.setCommitString(QStringLiteral("66"));
    QApplication::sendEvent(firstEditor, &seed);
    QApplication::processEvents();
    w.commit_active_text_editor();
    const auto id = *w.document().active_layer_id();

    // Inject the PSD-import markers onto the committed layer, exactly what
    // psd_document_io.cpp stores for a Photoshop-authored point-text layer.
    if (auto* layer = w.document().find_layer(id)) {
      auto& m = layer->metadata();
      m[kLayerMetadataTextRasterStatus] = "psd_raster_preview";
      m[kLayerMetadataTextLayoutMode] = "photoshop";
      m[kLayerMetadataTextTransform] = "1 0 0 1 300 100";
      m[kLayerMetadataPsdTextTransform] = "1 0 0 1 300 100";
      m[kLayerMetadataPsdTextBounds] = "0 0 60 60";
      m[kLayerMetadataTextSourceBlock] = "Txt2";
    }
    const auto* l0 = std::as_const(w).document().find_layer(id);
    std::cout << "PSD-injected layer id=" << id << " center=" << (l0 ? centerOf(*l0) : -1.0)
              << " runs=" << (l0 ? l0->metadata().at(kLayerMetadataTextParagraphRuns) : std::string()) << std::endl;

    for (int pass = 1; pass <= 3; ++pass) {
      const auto* before = std::as_const(w).document().find_layer(id);
      const double c0 = before ? centerOf(*before) : -1.0;
      w.edit_text_layer(id);
      auto* editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(editor, "editor for PSD text layer");
      const auto shown = w.current_text_alignment_name();
      std::cout << "pass " << pass << " shown=" << shown.toStdString()
                << " srcVisAnchor=" << editor->property("patchy.sourceVisibleAnchor").isValid()
                << " transformOverride=" << editor->property("patchy.textTransformOverride").isValid()
                << " inkX=" << editor->property("patchy.pointAlignmentInkX").isValid()
                << " docTextX=" << editor->property("patchy.documentTextX").toInt() << std::endl;
      editor->moveCursor(QTextCursor::End);
      for (QChar ch : QStringLiteral("1111")) {
        QInputMethodEvent ime;
        ime.setCommitString(QString(ch));
        QApplication::sendEvent(editor, &ime);
        QApplication::processEvents();
      }
      w.update_text_editor_preview(editor);
      const auto preview = editor->property("patchy.textPreviewLayerId").toULongLong();
      double liveCenter = -1.0;
      if (const auto* pl = std::as_const(w).document().find_layer(preview)) liveCenter = centerOf(*pl);
      w.commit_active_text_editor();
      const auto* after = std::as_const(w).document().find_layer(id);
      const double c1 = after ? centerOf(*after) : -1.0;
      std::cout << "pass " << pass << " liveCenter=" << liveCenter
                << " committed " << c0 << " -> " << c1 << " drift=" << (c1 - c0) << std::endl;
      require(shown == QStringLiteral("center"), "PSD layer re-edit shows center alignment");
      require(std::abs(c1 - c0) <= 2.0, "PSD centered layer ink center stays pinned across re-edits");
    }
  }

  static void check_scaled_point_text_reopen_anchor() {
    MainWindow window;
    Document fixture(1000, 440, PixelFormat::rgba8());
    fixture.add_pixel_layer("Base", PixelBuffer(1000, 440, PixelFormat::rgba8()));
    window.add_document_session(std::move(fixture), "Scaled point text");
    window.show();
    auto* canvas = window.canvas_;
    const auto editor = [&] { return canvas->findChild<QTextEdit*>("inlineTextEditor"); };
    const auto send_text = [](QTextEdit& edit, const QString& text) {
      QInputMethodEvent event;
      event.setCommitString(text);
      QApplication::sendEvent(&edit, &event);
    };
    const auto layer = [&](LayerId id) -> const Layer& {
      const auto* found = std::as_const(window).document().find_layer(id);
      require(found, "same point text layer survives editing");
      return *found;
    };
    auto* center_button = window.findChild<QPushButton*>("textAlignCenterButton");
    auto* right_button = window.findChild<QPushButton*>("textAlignRightButton");
    require(center_button && right_button, "point text alignment buttons exist");
    for (const bool initially_right : {false, true}) {
      // With a pixel layer selected, the button sets the next session's typing alignment.
      const auto base = std::as_const(window).document().layers().front().id();
      window.select_layers_in_layer_list({base}, base);
      (initially_right ? right_button : center_button)->click();
      window.add_text_at({560, initially_right ? 280 : 110});
      require(editor(), "new point text editor opens");
      send_text(*editor(), QStringLiteral("66"));
      window.commit_active_text_editor();
      QApplication::processEvents();
      const auto id = *std::as_const(window).document().active_layer_id();
      canvas->set_show_transform_controls(true);
      require(canvas->begin_free_transform(), "begin scaling committed point text");
      const auto controls = canvas->transform_controls_state();
      require(controls && canvas->set_transform_controls_state(controls->reference_position, 125, 100, 0),
              "set nonidentity point text scale");
      QKeyEvent accept(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
      QApplication::sendEvent(canvas, &accept);
      QApplication::processEvents();
      require(!canvas->free_transform_active(), "point text scale committed");
      const auto affine = layer(id).metadata().at(kLayerMetadataTextTransform);
      const auto scale = parse_layer_affine_transform(affine);
      require(scale && std::abs((*scale)[0] - 1.25) < 0.01, "point text has a stored linear scale");
      // Model an imported legacy raster without a local ink rectangle. Its first edit
      // must use the PSD raster anchor, then discard PSD source metadata at commit.
      auto& metadata = window.document().find_layer(id)->metadata();
      metadata[kLayerMetadataPsdTextTransform] = affine;
      metadata[kLayerMetadataTextRasterStatus] = "psd_raster_preview";
      for (int pass = 0; pass < (initially_right ? 3 : 4); ++pass) {
        if (pass == 3) {
          // A layer-level alignment change commits a hidden session, without a live editor.
          require(!editor(), "visible text edit is closed before layer-only alignment change");
          right_button->click();
          QApplication::processEvents();
        }
        const bool right = initially_right || pass == 3;
        const auto alignment = right ? QStringLiteral("right") : QStringLiteral("center");
        const auto anchor = [right](const QRect& ink) { return ink.x() + (right ? 1.0 : 0.5) * ink.width(); };
        window.edit_text_layer(id);
        auto* edit = editor();
        require(edit && window.current_text_alignment_name() == alignment, "reopened alignment stays selected");
        window.update_text_editor_preview(edit);
        const auto before = edit->property("patchy.pointTextInkBounds").toRect();
        require(before.isValid(), "reopened point text has live ink");
        const auto source_ink = visible_alpha_local_bounds(layer(id).pixels());
        require(source_ink.has_value(), "point text has committed pixels before edit");
        const auto bounds = layer(id).bounds();
        const QRect source(bounds.x + source_ink->x, bounds.y + source_ink->y, source_ink->width, source_ink->height);
        require(std::abs(anchor(before) - anchor(source)) <= 2.0, "reopening keeps the committed visual anchor");
        edit->moveCursor(QTextCursor::End);
        send_text(*edit, QStringLiteral("6666"));
        window.update_text_editor_preview(edit);
        const auto after = edit->property("patchy.pointTextInkBounds").toRect();
        require(after.width() >= before.width() + 20, "typing widens the live point text");
        window.commit_active_text_editor();
        QApplication::processEvents();
        const auto& result = layer(id);
        require(!result.metadata().contains(kLayerMetadataPsdTextTransform), "the edited layer stores native geometry");
        const auto ink = visible_alpha_local_bounds(result.pixels());
        require(ink.has_value(), "commit produced visible point text");
        const QRect committed(result.bounds().x + ink->x, result.bounds().y + ink->y, ink->width, ink->height);
        std::cout << "scaled point text " << alignment.toStdString() << " pass " << pass + 1
                  << " anchor: " << anchor(before) << " -> " << anchor(after) << " -> " << anchor(committed) << '\n';
        require(std::abs(anchor(after) - anchor(before)) <= 2.0, "typing pins the reopened point text anchor");
        require(committed == after, "scaled point text commits at its live ink position");
      }
    }
  }

  // Load the user's REAL score-sheet PSD and dump every text layer's full metadata.
  // This is the ground truth that all synthetic tests were missing.
  static void check_real_psd_dump(const QString& path) {
    std::cout << "==== REAL PSD DUMP: " << path.toStdString() << " ====" << std::endl;
    auto doc = psd::DocumentIo::read_file(path.toStdString());
    std::cout << "canvas " << doc.width() << "x" << doc.height()
              << " layers=" << doc.layers().size() << std::endl;

    auto esc = [](const std::string& s) {
      std::string out;
      for (unsigned char c : s) {
        if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (c < 32 || c > 126) { char buf[8]; snprintf(buf, sizeof(buf), "\\x%02x", c); out += buf; }
        else out += static_cast<char>(c);
      }
      return out;
    };

    // Overview of ALL layers (text or not) so we can see what survived the edit+save.
    int layerIdx = 0;
    for (const auto& layer : doc.layers()) {
      ++layerIdx;
      const auto& lm = layer.metadata();
      std::cout << "---- LAYER[" << layerIdx << "] name=\"" << layer.name() << "\""
                << " id=" << layer.id()
                << " isText=" << (layer_is_text(layer) ? 1 : 0)
                << " bounds=[" << layer.bounds().x << "," << layer.bounds().y
                << "," << layer.bounds().width << "x" << layer.bounds().height << "]"
                << " metaKeys=" << lm.size() << std::endl;
      if (!lm.empty()) {
        std::vector<std::string> okeys;
        for (const auto& kv : lm) okeys.push_back(kv.first);
        std::sort(okeys.begin(), okeys.end());
        for (const auto& k : okeys) {
          std::cout << "      META " << k << " = \"" << esc(lm.at(k)) << "\"" << std::endl;
        }
      }
    }

    int textCount = 0;
    for (const auto& layer : doc.layers()) {
      if (!layer_is_text(layer)) continue;
      ++textCount;
      const auto& m = layer.metadata();
      std::cout << "---- TEXT LAYER #" << textCount << " name=\"" << layer.name() << "\""
                << " id=" << layer.id()
                << " bounds=[" << layer.bounds().x << "," << layer.bounds().y
                << "," << layer.bounds().width << "x" << layer.bounds().height << "]" << std::endl;
      // Dump all metadata keys, sorted, escaped.
      std::vector<std::string> keys;
      for (const auto& kv : m) keys.push_back(kv.first);
      std::sort(keys.begin(), keys.end());
      for (const auto& k : keys) {
        std::cout << "    " << k << " = \"" << esc(m.at(k)) << "\"" << std::endl;
      }
    }
    std::cout << "==== total text layers = " << textCount << " ====" << std::endl;
  }

  // Reproduce against the user's REAL score-sheet PSD text layer (v3 paragraph runs,
  // patchy_raster, Helvetica Neue with CJK glyphs, translation-only transform).
  static void check_real_psd_align(const QString& path) {
    auto doc = psd::DocumentIo::read_file(path.toStdString());
    MainWindow w;
    w.add_document_session(std::move(doc), "RealPsdAlign");
    w.show();
    w.canvas_->set_zoom(0.75);  // non-integer zoom: exercise the overlay-point rounding path
    QApplication::processEvents();

    const auto centerOf = [&](const Layer& layer) {
      const auto ink = visible_alpha_local_bounds(layer);
      return ink ? layer.bounds().x + ink->x + 0.5 * ink->width : -1.0;
    };
    const auto boxOf = [&](const Layer& layer) {
      const auto ink = visible_alpha_local_bounds(layer);
      return ink ? std::vector<double>{double(layer.bounds().x + ink->x),
                                       double(layer.bounds().x + ink->x + ink->width)}
                 : std::vector<double>{-1, -1};
    };

    const auto layers = std::as_const(w).document().layers();
    const auto it = std::ranges::find_if(layers, [](const Layer& l) { return layer_is_text(l); });
    require(it != layers.end(), "real PSD has a text layer");
    const auto id = it->id();
    const auto* l0 = std::as_const(w).document().find_layer(id);
    const auto box0 = boxOf(*l0);
    std::cout << "REAL layer id=" << id << " name=" << l0->name()
              << " box=[" << box0[0] << "," << box0[1] << "]"
              << " center=" << centerOf(*l0)
              << " raster=" << l0->metadata().at(kLayerMetadataTextRasterStatus)
              << " runs=" << l0->metadata().at(kLayerMetadataTextParagraphRuns) << std::endl;

    const auto dumpEditor = [&](const char* tag) {
      auto* ed = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      if (!ed) { std::cout << tag << " <no editor>" << std::endl; return; }
      const auto blk = ed->document()->firstBlock();
      const auto probe = [&](const char* key) { return ed->property(key).isValid() ? std::string("SET") : std::string("-"); };
      std::cout << tag
                << " text=\"" << ed->toPlainText().toStdString() << "\""
                << " blockAlign=" << blk.blockFormat().alignment()
                << " shown=" << w.current_text_alignment_name().toStdString()
                << " blocks=" << ed->document()->blockCount()
                << " inkX=" << (ed->property("patchy.pointAlignmentInkX").isValid()
                      ? QString::number(ed->property("patchy.pointAlignmentInkX").toDouble()).toStdString() : std::string("INVALID"))
                << " srcVisAnchor=" << probe("patchy.sourceVisibleAnchor")
                << " transformOverride=" << probe("patchy.textTransformOverride")
                << " docTextX=" << (ed->property("patchy.documentTextX").isValid()
                      ? QString::number(ed->property("patchy.documentTextX").toInt()).toStdString() : std::string("INVALID"))
                << std::endl;
    };

    const auto typeInto = [&](QTextEdit* ed, const QString& s) {
      for (QChar ch : s) {
        QInputMethodEvent ime;
        ime.setCommitString(QString(ch));
        QApplication::sendEvent(ed, &ime);
        QApplication::processEvents();
      }
    };

    // Simulate the recording more faithfully on a freshly created centered red number layer:
    // pass 1 = create "66" centered; pass 2 = re-enter and SELECT-ALL overwrite (not append);
    // pass 3 = re-enter and IME-composing overwrite. Measure ink box each time.
    {
      w.findChild<QPushButton*>("textAlignCenterButton")->click();
      QApplication::processEvents();
      w.add_text_at(QPoint(680, 660));  // a score-table cell
      auto* ed = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(ed, "editor for new score number");
      // color it red like the recording
      QInputMethodEvent seed;
      seed.setCommitString(QStringLiteral("66"));
      QApplication::sendEvent(ed, &seed);
      QApplication::processEvents();
      w.commit_active_text_editor();
      const auto newId = *w.document().active_layer_id();
      const auto* nl = std::as_const(w).document().find_layer(newId);
      std::cout << "NEW score layer id=" << newId
                << " box=[" << boxOf(*nl)[0] << "," << boxOf(*nl)[1] << "]"
                << " center=" << centerOf(*nl)
                << " runs=" << nl->metadata().at(kLayerMetadataTextParagraphRuns) << std::endl;

      // pass A: select-all overwrite with a long digit string
      w.edit_text_layer(newId);
      auto* ed2 = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(ed2, "editor re-enter for overwrite");
      std::cout << "  overwrite-start shown=" << w.current_text_alignment_name().toStdString()
                << " hasSelection=" << ed2->textCursor().hasSelection() << std::endl;
      for (QChar ch : QStringLiteral("50000800000000")) {
        QInputMethodEvent ime;
        ime.setCommitString(QString(ch));
        QApplication::sendEvent(ed2, &ime);
        QApplication::processEvents();
      }
      w.update_text_editor_preview(ed2);
      dumpEditor("  after overwrite:");
      w.commit_active_text_editor();
      const auto* over = std::as_const(w).document().find_layer(newId);
      std::cout << "OVERWRITE box=[" << boxOf(*over)[0] << "," << boxOf(*over)[1] << "]"
                << " center=" << centerOf(*over)
                << " shown=" << w.current_text_alignment_name().toStdString() << std::endl;

      // pass B: re-enter, IME composing then commit a long string
      w.edit_text_layer(newId);
      auto* ed3 = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(ed3, "editor re-enter for IME");
      for (QChar ch : QStringLiteral("999999")) {
        QInputMethodEvent ime;
        ime.setCommitString(QString(ch));
        QApplication::sendEvent(ed3, &ime);
        QApplication::processEvents();
      }
      w.update_text_editor_preview(ed3);
      dumpEditor("  after IME:");
      w.commit_active_text_editor();
      const auto* imeLayer = std::as_const(w).document().find_layer(newId);
      std::cout << "IME box=[" << boxOf(*imeLayer)[0] << "," << boxOf(*imeLayer)[1] << "]"
                << " center=" << centerOf(*imeLayer)
                << " shown=" << w.current_text_alignment_name().toStdString() << std::endl;
    }

    // Simulate the recording: re-enter the same text layer repeatedly, append digits at end.
    for (int pass = 1; pass <= 3; ++pass) {
      const auto* before = std::as_const(w).document().find_layer(id);
      const auto bbox = boxOf(*before);
      w.edit_text_layer(id);
      auto* ed = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(ed, "editor for real PSD text layer");
      const QString shown = w.current_text_alignment_name();
      dumpEditor("  re-entered:");
      // Live preview center before typing.
      w.update_text_editor_preview(ed);
      const auto preview = ed->property("patchy.textPreviewLayerId").toULongLong();
      const auto* pl = std::as_const(w).document().find_layer(preview);
      const double liveBefore = pl ? centerOf(*pl) : -1.0;

      ed->moveCursor(QTextCursor::End);
      typeInto(ed, QStringLiteral("1111"));
      w.update_text_editor_preview(ed);
      dumpEditor("  after typing:");
      const auto* pl2 = std::as_const(w).document().find_layer(preview);
      const auto liveBox = pl2 ? boxOf(*pl2) : std::vector<double>{-1, -1};
      const double liveAfter = pl2 ? centerOf(*pl2) : -1.0;
      w.commit_active_text_editor();
      const auto* after = std::as_const(w).document().find_layer(id);
      const auto abox = boxOf(*after);

      std::cout << "PASS " << pass
                << " shown=" << shown.toStdString()
                << " liveCenter " << liveBefore << " -> " << liveAfter
                << " liveBox=[" << liveBox[0] << "," << liveBox[1] << "]"
                << " committedBox [" << bbox[0] << "," << bbox[1] << "] -> [" << abox[0] << "," << abox[1] << "]"
                << " committedCenterDrift=" << (centerOf(*after) - centerOf(*before)) << std::endl;
    }
  }

  // DECISIVE test: reproduce the recording's real GUI path. The user clicks on DIFFERENT
  // character positions of a long centered number to re-enter editing (not selectAll/End).
  // request_text_at_press() sets canvas_->text_request_precise_point_ so add_text_at() computes
  // initial_cursor_local_position from the actual click, which then drives alignment sync.
  static void check_click_position_alignment(const QString& path) {
    auto doc = psd::DocumentIo::read_file(path.toStdString());
    MainWindow w;
    w.add_document_session(std::move(doc), "ClickPosAlign");
    w.show();
    QApplication::processEvents();

    const auto boxOf = [&](const Layer& layer) {
      const auto ink = visible_alpha_local_bounds(layer);
      return ink ? std::vector<double>{double(layer.bounds().x + ink->x),
                                       double(layer.bounds().x + ink->x + ink->width)}
                 : std::vector<double>{-1, -1};
    };
    const auto centerOf = [&](const Layer& layer) {
      const auto b = boxOf(layer);
      return (b[0] + b[1]) / 2.0;
    };

    // Create a centered long number (like the recording's score digits).
    w.findChild<QPushButton*>("textAlignCenterButton")->click();
    QApplication::processEvents();
    w.add_text_at(QPoint(950, 660));
    auto* ed = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(ed, "editor for click-position test");
    for (QChar ch : QStringLiteral("50000800000000")) {
      QInputMethodEvent ime; ime.setCommitString(QString(ch));
      QApplication::sendEvent(ed, &ime);
      QApplication::processEvents();
    }
    w.commit_active_text_editor();
    const auto id = *w.document().active_layer_id();
    const auto b0 = boxOf(*std::as_const(w).document().find_layer(id));
    std::cout << "CLICKTEST base box=[" << b0[0] << "," << b0[1] << "] center=" << centerOf(*std::as_const(w).document().find_layer(id)) << std::endl;

    // Re-enter by CLICKING at different character positions along the ink, via real GUI path.
    // Send a real QMouseEvent to the canvas so mousePressEvent -> type_tool_target_at ->
    // request_text_at_press(precise point) -> add_text_at(target=nullopt) all execute.
    w.activate_tool(CanvasTool::Text);
    QApplication::processEvents();
    const double fractions[] = {0.15, 0.5, 0.85};
    for (double frac : fractions) {
      const auto* layer = std::as_const(w).document().find_layer(id);
      const auto b = boxOf(*layer);
      const int clickDocX = int(b[0] + frac * (b[1] - b[0]));
      const int clickDocY = int(layer->bounds().y + layer->bounds().height / 2);
      const QPoint docPt(clickDocX, clickDocY);
      const QPointF widgetPt = w.canvas_->widget_position_for_document_point(docPt);

      QMouseEvent press(QEvent::MouseButtonPress, QPointF(widgetPt), QPointF(widgetPt),
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(w.canvas_, &press);
      QApplication::processEvents();
      auto* ed2 = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      if (!ed2 || ed2->property("patchy.editingLayerId").toULongLong() != id) {
        std::cout << "CLICKTEST frac=" << frac << " clickX=" << clickDocX << " NO EDIT (miss layer)" << std::endl;
        continue;
      }
      const int cursorPos = ed2->textCursor().position();
      const std::string shown = w.current_text_alignment_name().toStdString();
      const auto blkAlign = ed2->document()->firstBlock().blockFormat().alignment();
      // Type one more digit at the click cursor position (like user continuing to type).
      QInputMethodEvent ime; ime.setCommitString(QStringLiteral("7"));
      QApplication::sendEvent(ed2, &ime);
      QApplication::processEvents();
      w.update_text_editor_preview(ed2);
      const auto previewId = ed2->property("patchy.textPreviewLayerId").toULongLong();
      const auto* pl = std::as_const(w).document().find_layer(previewId);
      const double liveCenter = pl ? centerOf(*pl) : -1;
      const auto liveBox = pl ? boxOf(*pl) : std::vector<double>{-1,-1};
      w.commit_active_text_editor();
      const auto* after = std::as_const(w).document().find_layer(id);
      const double committedCenter = centerOf(*after);
      std::cout << "CLICKTEST frac=" << frac << " clickX=" << clickDocX
                << " cursor=" << cursorPos << " shown=" << shown << " blockAlign=" << blkAlign
                << " liveBox=[" << liveBox[0] << "," << liveBox[1] << "] liveCenter=" << liveCenter
                << " committedCenter=" << committedCenter << std::endl;

      // Round-trip through PSD save/reload (the user's actual workflow), then measure the ink
      // center of the reloaded layer. This reveals whether drift is baked into the saved file.
      const auto saved = psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(std::as_const(w).document()));
      const auto reloadLayers = saved.layers();
      const auto rit = std::ranges::find_if(reloadLayers, [&](const Layer& l) { return l.id() == id; });
      if (rit != reloadLayers.end()) {
        const auto rb = [&]() {
          const auto ink = visible_alpha_local_bounds(rit->pixels());
          return ink ? std::vector<double>{double(rit->bounds().x + ink->x),
                                           double(rit->bounds().x + ink->x + ink->width)}
                     : std::vector<double>{-1, -1};
        }();
        std::cout << "CLICKTEST   RELOAD box=[" << rb[0] << "," << rb[1]
                  << "] center=" << (rb[0]+rb[1])/2.0
                  << " (committed was " << committedCenter << ")" << std::endl;
      }
    }
  }

  static void check_alignment_multiline_ime() {
    MainWindow window;
    Document fixture(1200, 600, PixelFormat::rgba8());
    fixture.add_pixel_layer("Base", PixelBuffer(1200, 600, PixelFormat::rgba8()));
    window.add_document_session(std::move(fixture), "Multiline IME alignment");
    window.show();
    window.activate_tool(CanvasTool::Text);
    QApplication::processEvents();

    const auto bounds = [&](LayerId id) {
      const auto* layer = std::as_const(window).document().find_layer(id);
      require(layer, "multiline IME ink layer exists");
      const auto ink = visible_alpha_local_bounds(*layer);
      require(ink.has_value(), "multiline IME ink is not empty");
      return QRect(layer->bounds().x + ink->x, layer->bounds().y + ink->y,
                   ink->width, ink->height);
    };
    const auto editor = [&] {
      auto* edit = window.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(edit, "multiline IME inline editor exists");
      return edit;
    };
    const auto waitPreview = [] {
      for (int step = 0; step < 12; ++step) {
        QApplication::processEvents();
        QThread::msleep(10);
      }
      QApplication::processEvents();
    };
    const auto sendIme = [](QTextEdit* edit, const QString& preedit, const QString& commit) {
      QInputMethodEvent event(preedit, {{QInputMethodEvent::Cursor, int(preedit.size()), 1, {}}});
      event.setCommitString(commit);
      QApplication::sendEvent(edit, &event);
    };
    const auto clickCanvas = [&](QPoint point) {
      const QPointF local = window.canvas_->widget_position_for_document_point(point);
      const QPointF global = window.canvas_->mapToGlobal(local.toPoint());
      QMouseEvent press(QEvent::MouseButtonPress, local, global,
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(window.canvas_, &press);
      QMouseEvent release(QEvent::MouseButtonRelease, local, global,
                          Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(window.canvas_, &release);
    };
    const auto key = [](QTextEdit* edit, int code, Qt::KeyboardModifiers modifiers,
                        const QString& text = {}) {
      QKeyEvent press(QEvent::KeyPress, code, modifiers, text);
      QApplication::sendEvent(edit, &press);
      QKeyEvent release(QEvent::KeyRelease, code, modifiers, text);
      QApplication::sendEvent(edit, &release);
    };
    // Neutral CJK first line exercises font fallback without depending on a user fixture.
    const auto shortLine = QString::fromUtf8("\xe6\xb5\x8b\xe8\xaf\x95");
    const auto digits = QStringLiteral("8888888888888888");
    for (const bool right : {false, true}) {
      const auto alignment = right ? QStringLiteral("right") : QStringLiteral("center");
      auto* button = window.findChild<QPushButton*>(right ? "textAlignRightButton" : "textAlignCenterButton");
      require(button, "multiline IME alignment button exists");
      clickCanvas(QPoint(660, right ? 360 : 150));
      auto* edit = editor();
      button->click();
      sendIme(edit, {}, shortLine);
      key(edit, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
      sendIme(edit, {}, QStringLiteral("88"));
      require(edit->document()->blockCount() == 2, "multiline IME seeded two paragraphs");
      window.commit_active_text_editor();
      const auto id = *window.document().active_layer_id();
      const auto initial = bounds(id);
      const auto anchor = [right](const QRect& b) {
        return b.x() + b.width() * (right ? 1.0 : 0.5);
      };
      double maxDrift = 0.0;
      bool alignmentChanged = false;
      bool buttonChanged = false;
      const auto measure = [&](const char* stage, const QRect& b, const QTextEdit* active) {
        maxDrift = std::max(maxDrift, std::abs(anchor(b) - anchor(initial)));
        const auto shown = window.current_text_alignment_name();
        alignmentChanged |= shown != alignment;
        buttonChanged |= active != nullptr && !button->isChecked();
        std::cout << "MULTIIME " << alignment.toStdString() << ' ' << stage
                  << " ink=[" << b.x() << ',' << b.x() + b.width() << ") anchor=" << anchor(b)
                  << " shown=" << shown.toStdString() << " button=" << button->isChecked();
        if (active != nullptr) {
          std::cout << " blocks=" << active->document()->blockCount()
                    << " cursor=" << active->textCursor().position()
                    << " docX=" << active->property("patchy.documentTextX").toDouble()
                    << " inkX=" << active->property("patchy.pointAlignmentInkX").isValid()
                    << " override=" << active->property("patchy.textTransformOverride").isValid()
                    << " liveTranslation=" << active->property("patchy.liveInkTranslation").isValid();
        }
        std::cout << std::endl;
      };
      measure("seed commit", initial, nullptr);
      for (int pass = 0; pass < 2; ++pass) {
        const auto committed = bounds(id);
        clickCanvas(QPoint(committed.center().x(), committed.bottom() - 2));
        edit = editor();
        require(edit->property("patchy.editingLayerId").toULongLong() == id,
                "canvas click reopened the same multiline IME layer");
        const auto live = [&](const char* stage) {
          waitPreview();
          measure(stage, bounds(edit->property("patchy.textPreviewLayerId").toULongLong()), edit);
        };
        live("reopen before keystroke");
        require(edit->hasFocus(), "reopened multiline IME editor owns keyboard focus");
        key(edit, Qt::Key_A, Qt::ControlModifier, QStringLiteral("a"));
        require(edit->textCursor().selectedText().contains(QChar::ParagraphSeparator),
                "Select All includes the paragraph break");
        sendIme(edit, digits, {});
        require(edit->property("patchy.preeditText").toString() == digits, "IME has uncommitted marked text");
        live("select-all marked text");
        sendIme(edit, {}, digits);
        require(edit->toPlainText() == digits, "IME committed over the entire selection");
        live("select-all overwrite");
        key(edit, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
        sendIme(edit, QStringLiteral("ceshi"), {});
        require(edit->document()->blockCount() == 2, "Return restores second paragraph");
        live("second paragraph preedit");
        sendIme(edit, {}, shortLine);
        require(edit->toPlainText() == digits + QLatin1Char('\n') + shortLine, "IME committed CJK on second paragraph");
        live("second paragraph commit");
        window.commit_active_text_editor();
        measure("layer commit", bounds(id), nullptr);
      }
      require(!alignmentChanged && !buttonChanged, "IME multiline text keeps displayed and checked alignment");
      require(maxDrift <= 2.0, "IME multiline text keeps its visible horizontal alignment anchor within two pixels");
    }
  }

  static void check_template_archive(const QString& dir) {
    MainWindow window;
    const QString source = dir + "/signed-template.psdt";
    Document fixture(60, 40, PixelFormat::rgba8());
    fixture.add_pixel_layer("Template artwork", PixelBuffer(60, 40, PixelFormat::rgba8()));
    const auto bytes = psd::DocumentIo::write_layered_rgb8(fixture);
    QFile file(source);
    require(file.open(QIODevice::WriteOnly), "template test file");
    require(file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size()) == qint64(bytes.size()), "write template");
    file.close();
    app_settings().setValue("studio/archiveDaily", false);
    app_settings().setValue("studio/archiveRoot", dir + "/archive");
    app_settings().setValue("studio/imageExportRoot", dir + "/exports");
    window.show();
    window.open_document_path(source);
    require(window.has_active_document() && window.session().path.isEmpty(), "template opens detached");
    window.studio_quick_export(true);
    QElapsedTimer time;
    time.start();
    while (window.has_active_document() && time.elapsed() < 5000) {
      QApplication::processEvents(QEventLoop::AllEvents, 50);
      QThread::msleep(8);
    }
    require(!window.has_active_document(), "F10 closes after flights");
    require(!QDir(dir + "/archive").entryList({"*.psd"}, QDir::Files).isEmpty(), "archived PSD exists");
    require(!QDir(dir + "/exports").entryList(QDir::Files).isEmpty(), "export exists");
    require(file.open(QIODevice::ReadOnly) && file.readAll() == QByteArray(reinterpret_cast<const char*>(bytes.data()), bytes.size()), "template bytes stay intact");
    std::cout << "PASS F10 archives template copy and exports before close; original untouched" << std::endl;
  }
  static void check_partial_font() {
    MainWindow w;
    Document doc(640, 240, PixelFormat::rgba8());
    doc.add_pixel_layer("Base", PixelBuffer(640, 240, PixelFormat::rgba8()));
    w.add_document_session(std::move(doc), "Partial");
    w.show();
    w.open_text_character_dialog();
    QApplication::processEvents();
    w.canvas_->set_tool(CanvasTool::Text);
    ThemeManager::instance().set_preference(qEnvironmentVariableIsSet("PATCHY_TEST_LIGHT") ?
        ColorSchemePreference::Light : ColorSchemePreference::Dark, false);
    auto* picker = w.canvas_->findChild<QComboBox*>("floatingTextFamily");
    auto* dock = w.findChild<QComboBox*>("dockCharacterFamily");
    require(picker && dock, "both font pickers");
    QString family = qEnvironmentVariable("PATCHY_TEST_FONT_FAMILY", "mod的苹方+text");
    const auto row = dock->findData(family);
    require(row >= 0, "installed test family");
    dock->setCurrentIndex(row);
    emit dock->activated(row);
    QApplication::processEvents();
    require(w.text_style_combo_->count() >= QFontDatabase::styles(family).size(), "complete face list");
    {
      const QSignalBlocker block(w.text_style_combo_);
      while (w.text_style_combo_->count()>1) w.text_style_combo_->removeItem(1);
    }
    for (auto* face : {w.findChild<QComboBox*>("studioCharacterFace"),
                       w.canvas_->findChild<QComboBox*>("floatingTextFace"), w.text_style_combo_}) {
      require(face != nullptr, "style picker exists");
      face->showPopup();
      require(face->count() >= QFontDatabase::styles(family).size(), "restore weights on popup");
      require(face->currentIndex() == w.text_style_combo_->currentIndex(), "mirror chosen weight");
      face->hidePopup();
      const QSignalBlocker block(w.text_style_combo_);
      while (w.text_style_combo_->count() > 1) w.text_style_combo_->removeItem(1);
    }
    emit dock->activated(dock->findData(family));
    require(w.text_style_combo_->count() >= QFontDatabase::styles(family).size(), "refresh on same family");
    for (const auto& style : QFontDatabase::styles(family)) {
      if (style!="Regular") require(w.text_style_combo_->findData(style)>=0, "missing a font weight");
    }
    QApplication::processEvents();
    require(!w.grab().isNull(), "character panel renders");
    w.add_text_at({100,70});
    auto* editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "inline text");
    editor->insertPlainText("A-B");
    require(!editor->property("patchy.textEditorFinished").toBool(), "live text selection");
    auto cursor = editor->textCursor();
    cursor.setPosition(1);
    cursor.setPosition(2, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    const auto read = [editor](int pos) {
      QTextCursor c(editor->document());
      c.setPosition(pos+1);
      return text_display_family_from_format(c.charFormat(), {});
    };
    const auto left = read(0), right = read(2);
    require(left == family && right == family, "initial family");
    require(w.is_text_option_widget(picker->lineEdit()) &&
            w.is_text_option_widget(picker->completer()->popup()), "floating focus retains selection");
    const QString other = "Arial";
    picker->lineEdit()->setText(other);
    emit picker->lineEdit()->textEdited(other);
    auto* model = picker->completer()->model();
    QModelIndex hit;
    for (int i=0; i<model->rowCount(); ++i) {
      auto idx=model->index(i,0);
      if (idx.data(Qt::UserRole).toString()==other && idx.data(Qt::UserRole+2).toString()=="Bold") hit=idx;
    }
    require(hit.isValid(), "bold suggestion");
    emit picker->completer()->activated(hit);
    QApplication::processEvents();
    require(w.canvas_->findChild<QTextEdit*>("inlineTextEditor")==editor, "keep editing");
    require(read(0)==left && read(2)==right && read(1)==other, "floating font changes selected character only");
    require(editor->textCursor().selectedText()=="-", "selection preserved");
    require(editor->textCursor().charFormat().font().bold(), "selected face applied");
    w.commit_active_text_editor();
    std::cout << "PASS partial font" << std::endl;
  }
  static void check_font_hover() {
    MainWindow w;
    Document doc(640, 240, PixelFormat::rgba8());
    doc.add_pixel_layer("Base", PixelBuffer(640, 240, PixelFormat::rgba8()));
    w.add_document_session(std::move(doc), "Hover");
    w.show();
    w.add_text_at({100,70});
    auto* editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(editor, "create target text");
    editor->insertPlainText("2026 Big Wide MIX");
    w.commit_active_text_editor();
    const auto id = *w.document().active_layer_id();
    w.select_layers_in_layer_list({id}, id);
    w.open_text_character_dialog();
    const auto initial = w.document().find_layer(id)->metadata();
    const auto check = [&](QComboBox* combo, QAbstractItemView* list, const QModelIndex& index) {
      require(combo && list && index.isValid(), "font list entry");
      list->entered(index);
      QEventLoop hoverDelay;
      QTimer::singleShot(150, &hoverDelay, &QEventLoop::quit);
      hoverDelay.exec();
      require(!w.canvas_->property("fontPreviewImage").value<QImage>().isNull(), "canvas renders hover candidate");
      require(w.document().find_layer(id)->metadata() == initial, "hover preserves text metadata");
      combo->hidePopup();
      QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
      QApplication::processEvents();
      require(w.canvas_->property("fontPreviewImage").value<QImage>().isNull(), "cancel clears preview");
    };
    for (const auto* name : {"dockCharacterFamily", "studioInspectorFont", "floatingTextFamily"}) {
      auto* combo = w.findChild<QComboBox*>(name);
      require(combo, name);
      combo->showPopup();
      QApplication::processEvents();
      const int row = combo->findData("Courier New");
      check(combo, combo->view(), combo->model()->index(row >= 0 ? row : 2, 0));
    }
    auto* combo = qobject_cast<FontPickerCombo*>(w.text_font_combo_);
    require(combo, "toolbar font picker");
    combo->showPopup();
    QApplication::processEvents();
    auto* list = combo->findChild<QListView*>("textFontPickerList");
    require(list, "toolbar popup list");
    for (int row=0; row<list->model()->rowCount(); ++row) {
      auto index = list->model()->index(row, 0);
      if (index.data().toString() == "Courier New") {
        check(combo, list, index);
        std::cout << "PASS four font controls preview on canvas and cancel without mutation" << std::endl;
        return;
      }
    }
    throw std::runtime_error("missing font fixture");
  }
  static void check_mixed_digits() {
    // Disabling the ffi ligature exercises feature re-shaping on Helvetica Neue.
    // The full line width alone cannot detect a gap moved across a Han glyph.
    TextToolSettings date;
    date.family = QStringLiteral("Helvetica Neue");
    date.size = 40;
    date.photoshop_layout = true;
    date.text = QStringLiteral("2026年12月14日 03:43:29 ffi");
    QTextDocument sourceDate;
    QTextCharFormat format;
    QFont face(date.family);
    face.setPixelSize(date.size);
    format.setFont(face);
    format.setForeground(Qt::black);
    TextCharacterStyles styles;
    styles.ligatures = false;
    set_text_character_styles_on_format(format, styles);
    QTextCursor(&sourceDate).insertText(date.text, format);
    const auto rich = rich_text_runs_from_document(sourceDate, date, Qt::black);
    QList<qreal> widths;
    for (int gap : {0, 21, 75}) {
      const auto runs = QStringLiteral("v6\n0\t%1\tleft\t0\t0\t0\t0\t0\t1.2\tauto\t1\tmixedgap:%2")
                            .arg(date.text.size()).arg(gap);
      auto result = build_text_render_document(date, Qt::black, 1600, runs, rich, 1);
      const auto block = result.document->begin();
      const auto line = block.layout()->lineAt(0);
      require(line.isValid() && block.text() == date.text, "date keeps its original characters");
      for (int i = 0; i < 12; ++i) {
        const auto advance = line.cursorToX(i + 1) - line.cursorToX(i);
        if (!gap) widths.append(advance);
        const bool boundary = i == 3 || i == 4 || i == 6 || i == 7 || i == 9;
        const auto extra = boundary ? gap * 0.4 : 0.0;
        require(std::abs(advance - widths.at(i) - extra) < 0.1, "only adjacent mixed pairs get spacing");
        require(line.xToCursor(line.cursorToX(i)) == i, "date caret round trip");
      }
      for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto fragment = it.fragment();
        if (!gap || !text_format_has_render_features(fragment.charFormat()) ||
            (fragment.text() != QStringLiteral("6年") && fragment.text() != QStringLiteral("2月"))) continue;
        const auto drawFont = text_render_featured_font(fragment.charFormat());
        require(std::abs(drawFont.letterSpacing() - gap * 0.4) < 0.1,
                "feature shaping preserves the gap within each date fragment");
      }
    }
    TextToolSettings type;
    type.family = "PingFang SC";
    type.size = 40;
    for (auto text : {QStringLiteral("2026年"),QStringLiteral("12月"),QStringLiteral("年2026"),QStringLiteral("版本V2更新")}) {
      type.text = text;
      const int boundaries = text.startsWith(QStringLiteral("版本")) ? 2 : 1;
      qreal baseline = 0;
      for (int percent : {0,25,40}) {
        const auto runs = QStringLiteral("v6\n0\t%1\tleft\t0\t0\t0\t0\t0\t1.2\tauto\t1\tmixedgap:%2").arg(text.size()).arg(percent);
        auto result = build_text_render_document(type, Qt::black, 600, runs, {}, 1);
        Document source(600,80,PixelFormat::rgba8());
        auto* layer=&source.add_pixel_layer("Text",PixelBuffer(600,80,PixelFormat::rgba8()));
        layer->metadata()[kLayerMetadataText]=text.toStdString();
        layer->metadata()[kLayerMetadataTextFont]="PingFang SC";
        layer->metadata()[kLayerMetadataTextSize]="40";
        layer->metadata()[kLayerMetadataTextParagraphRuns]=runs.toStdString();
        const auto reopened=psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(source));
        const auto restored=std::ranges::find_if(reopened.layers(),[](const Layer& layer){return layer_is_text(layer);});
        require(restored!=reopened.layers().end(),"editable text layer survives reopening");
        const auto savedRuns=restored->metadata().at(kLayerMetadataTextParagraphRuns);
        auto after=build_text_render_document(type,Qt::black,600,QString::fromStdString(savedRuns),{},1);
        require(after.document->idealWidth()==result.document->idealWidth(),"PSD paragraph spacing renders identically after reopening");
        const auto width = result.document->idealWidth();
        if (!percent) baseline = width;
        require(std::abs(width-baseline-boundaries*40*percent/100.) < 2 && result.document->toPlainText()==text,
                "mixed Han and decimal digit advances at 0, 25 and 40 percent");
      }
    }
    std::cout << "PASS four mixed-text samples at three spacing levels" << std::endl;
  }

  static void run(QString dir) {
    {
      TextToolSettings type;
      type.text = QStringLiteral("版本V2更新");
      type.family = "PingFang SC";
      type.size = 40;
      const auto shape = [&](const QString& options) {
        const auto runs = QStringLiteral("v6\n0\t%1\tleft\t0\t0\t0\t0\t0\t1.2\tauto\t1\t%2")
                            .arg(type.text.size()).arg(options);
        return build_text_render_document(type,Qt::black,200,runs,{},1);
      };
      auto normal = shape("-");
      auto spaced = shape("mixedgap:25");
      require(spaced.document->toPlainText()==type.text, "mixed spacing preserves original text");
      const auto delta = spaced.document->idealWidth()-normal.document->idealWidth();
      require(delta>17 && delta<23, "quarter-em spacing at both Han/Latin boundaries");
      type.text = QStringLiteral("一二三四，五六七八。九十");
      type.boxed = true;
      type.box_height = 400;
      type.box_width = 155;
      auto composed = shape("kinsoku:2,hanging:2,compression:1");
      bool hangingChangedBreak = false;
      for (int width=100; width<=180 && !hangingChangedBreak; width+=3) {
        type.box_width=width;
        auto baseline = shape("-");
        auto hanging = shape("hanging:2");
        hangingChangedBreak = hanging.document->begin().layout()->lineAt(0).textLength() >
                              baseline.document->begin().layout()->lineAt(0).textLength();
      }
      type.boxed=false;
      type.text=QStringLiteral("测试。”再排（中文）");
      auto loose=shape("-");
      auto tight=shape("compression:2");
      require(tight.document->idealWidth()<loose.document->idealWidth(),"punctuation spacing reduces advance");
      type.boxed=true;
      require(hangingChangedBreak,"hanging punctuation takes punctuation past the normal line end");
      require(composed.document->begin().layout()->lineCount()>1, "East Asian paragraph wraps");
      require(paragraph_runs_from_document(*composed.document).contains("kinsoku:2"), "East Asian settings retained");
    }
    const QByteArray binary("abc\0x", 5);
    const QVariantMap step{{"kind","fill"},{"color",QColor(12,34,56,78)},{"data",binary}};
    const QVariantMap backup{{"studio/dockLayout5",binary},{"customActions/colors",QVariantMap{}},
                             {"customActions/library", QVariantMap{{"example", QVariantList{step}}}},
                             {"hotkeys/recorded.example","Shift+F1"}};
    QVariantMap restored;
    require(decode_workspace_backup(encode_workspace_backup(backup), restored), "read workspace backup");
    const auto copied = restored.value("customActions/library").toMap().value("example").toList().first().toMap();
    require(copied.value("color").value<QColor>() == step.value("color").value<QColor>()
            && copied.value("data").toByteArray() == binary, "action color and binary template round-trip");
    require(!workspace_backup_key("plugins/openai/apiKey") && !decode_workspace_backup("broken", restored),
            "workspace keys and format restricted");
    require(stored_gui_scale_percent() == 100, "default desktop UI scale");
    auto& theme = ThemeManager::instance();
    app_settings().setValue("preferences/colorScheme", "system");
    theme.load_saved_preference();
    require(theme.preference() == ColorSchemePreference::Dark, "Studio starts with dark panels");
    theme.set_preference(ColorSchemePreference::FollowSystem, true);
    theme.load_saved_preference();
    require(theme.preference() == ColorSchemePreference::FollowSystem, "later theme choice persists");
    theme.set_preference(ColorSchemePreference::Dark, true);
    auto makeDoc = [](MainWindow &w, int width, const char *name) {
      Document d(width, 80, PixelFormat::rgba8());
      d.add_pixel_layer("Base", PixelBuffer(width, 80, PixelFormat::rgba8()));
      w.add_document_session(std::move(d), name);
    };
    auto selectSampleText = [](MainWindow& window) {
      for (const auto& group : std::as_const(window).document().layers()) {
        for (const auto& child : group.children()) {
          if (layer_is_text(child)) {
            const auto id = child.id();
            window.select_layers_in_layer_list({id}, id);
            return;
          }
        }
      }
      throw std::runtime_error("sample text layer missing");
    };
    {
      MainWindow w;
      w.show();
      QApplication::processEvents();
      require(w.findChild<QDockWidget *>("customActionsDock")->isHidden(),
              "welcome hides actions");
      const auto studioTitle = QStringLiteral("Patchy Pro 2026 · 1.46.45 Beta");
      require(w.windowTitle() == studioTitle, "welcome window title");
      {
        const QString folder = dir + "/Templates";
        require(QDir().mkpath(folder), "create template folder");
        QImage templateImage(8,8,QImage::Format_RGB32);
        templateImage.fill(Qt::red);
        require(templateImage.save(folder + "/Sample.png"), "save template image");
        require(QDir(folder).mkdir("Nested") && templateImage.save(folder + "/Nested/Child.png"), "nested template");
        QMimeData data;
        data.setUrls({QUrl::fromLocalFile(folder)});
        for (int i=0;i<2;++i) {
          QDropEvent drop(QPointF(10,10),Qt::CopyAction,&data,Qt::LeftButton,Qt::NoModifier);
          require(w.open_dropped_files(&drop), "accept folder drop on Home");
          QApplication::processEvents();
        }
        require(app_settings().value("studio/pinnedFolders").toStringList().size()==1 && !w.has_active_document(), "pin folder once");
        app_settings().setValue("studio/archiveDaily",true);
        StartPanel restored;
        bool foundTemplate = false, foundToday = false;
        for (auto* list : restored.findChildren<QListWidget*>("studioPinnedFiles")) {
          if (list->property("folderPath").toString() == QFileInfo(folder).canonicalFilePath())
            foundTemplate =
                list->count() == 2 && list->item(0)->data(kRecentDirectoryRole).toBool() && list->item(1)->data(kRecentPathRole).toString().endsWith("Sample.png");
          if (list->property("folderPath")
                  .toString()
                  .endsWith(QDate::currentDate().toString("yyyy-MM/yyyy.MM.dd")))
            foundToday = true;
        }
        require(foundTemplate && foundToday, "today and template cards restored together");
        restored.resize(1000, 600);
        restored.show();
        QApplication::processEvents();
        const auto templateList = [&](StartPanel& panel) -> RecentFileList* {
          for (auto* widget : panel.findChildren<QListWidget*>("studioPinnedFiles")) {
            if (!widget->parentWidget()->isHidden() && widget->property("folderPath").toString() == folder)
              return static_cast<RecentFileList*>(widget);
          }
          return nullptr;
        };
        auto* fileList = templateList(restored);
        require(fileList, "folder file list visible");
        auto* card = fileList->parentWidget();
        auto* slider = card->findChild<QSlider*>("homeThumbnailSize");
        auto* grip = card->findChild<QWidget*>("homeHeightGrip");
        require(slider && grip, "folder size controls");
        fileList->itemClicked(fileList->item(0));
        require(fileList->count() == 1 && fileList->item(0)->text() == "Child.png", "browse child folder");
        card->findChild<QToolButton*>("homeFolderUp")->click();
        require(fileList->count() == 2 && fileList->item(0)->data(kRecentDirectoryRole).toBool(), "return to pinned folder");
        const int oldZoom = slider->value();
        QWheelEvent zoom(QPointF(10,10), QPointF(10,10), {}, QPoint(0,120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(fileList->viewport(), &zoom);
        require(slider->value() == oldZoom + slider->singleStep(), "wheel updates this card's slider");
        const auto* fork = restored.findChild<QLabel*>("startPanelFork");
        require(fork && fork->text().contains("https://github.com/cybershenyi/Patchy-Station") && fork->text().contains("83 additional features"), "fork credit and feature count");
        slider->setValue(256);
        const int largeCell = fileList->grid_cell_size().width();
        slider->setValue(68);
        require(fileList->grid_cell_size().width() < largeCell / 2, "smaller thumbnails fit more files per row");
        const int originalHeight = fileList->height();
        const QPointF local = grip->rect().center();
        const QPointF global = grip->mapToGlobal(local.toPoint());
        QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(grip, &press);
        QMouseEvent drag(QEvent::MouseMove, local, global + QPointF(0,640), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(grip, &drag);
        QMouseEvent release(QEvent::MouseButtonRelease, local, global + QPointF(0,640), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(grip, &release);
        QApplication::processEvents();
        require(fileList->height() == originalHeight + 640, "drag folder beyond two rows");
        StartPanel reopened;
        reopened.resize(640, 480);
        reopened.show();
        QApplication::processEvents();
        auto* remembered = templateList(reopened);
        require(remembered && remembered->height() == fileList->height() &&
                remembered->parentWidget()->findChild<QSlider*>("homeThumbnailSize")->value() == 68,
                "folder height and zoom survive reopening");
        auto* scroller = reopened.findChild<QScrollArea*>("startPanelWebScroll");
        for (int i = 0; i < 6; ++i) QApplication::processEvents();
        require(scroller->verticalScrollBar()->maximum() > 0,
                "tall folders scroll within the welcome page");
        const auto cardButtons = remembered->parentWidget()->findChildren<QToolButton*>();
        int modes = 0;
        for (auto* button : cardButtons) {
          if (!button->property("homeViewButton").toBool()) continue;
          ++modes;
          require(button->isVisible() && button->width() >= button->fontMetrics().horizontalAdvance(button->text()),
                  "view button label fits a narrow folder");
          button->click();
          require(button->isChecked(), "view mode button selects without opening a menu");
        }
        require(modes == 2, "folder offers separate List and Grid buttons");
        auto* todayCaption = reopened.findChild<QLabel*>("homeFolderCaption");
        require(todayCaption && todayCaption->parentWidget()->findChild<QLabel*>("homeFolderName")->text() ==
                QDate::currentDate().toString("yyyy.MM.dd"), "daily folder name precedes its caption");
      }
      makeDoc(w, 100, "Title check");
      {
        const auto original = w.tool_palette_customization();
        auto single = original;
        single.two_columns = false;
        const QSize oldSize = w.size();
        w.apply_tool_palette_customization(single);
        w.resize(w.width(), 1800);
        for (int i = 0; i < 8; ++i) QApplication::processEvents();
        auto* zoom = w.findChild<QToolButton*>("zoomToolButton");
        auto* footer = w.findChild<QWidget*>("toolPaletteFooter");
        require(zoom && zoom->isVisible() && footer && footer->isVisible(), "single-column tools visible");
        const int gap = footer->mapTo(&w, QPoint()).y() - zoom->mapTo(&w, QPoint(0, zoom->height())).y();
        require(gap >= 0 && gap <= 12, "single-column footer immediately follows zoom");
        w.apply_tool_palette_customization(original);
        w.resize(oldSize);
      }
      makeDoc(w, 160, "First");
      auto* tabs = w.document_tabs_;
      const int first = tabs->currentIndex();
      const int other = first - 1;
      require(other >= 0 && tabs->tabText(first) == "First" && tabs->tabText(other) == "Title check",
              "document names stay on the tabs");
      w.mark_session_modified(w.session());
      require(tabs->tabText(first) == "First*" && w.windowTitle() == studioTitle, "editing keeps the window title");
      auto* home = w.findChild<QToolButton*>("studioHomeButton");
      auto* resume = w.findChild<QPushButton*>("startPanelReturnButton");
      require(home && resume && home->isVisible(), "Home button available in editor");
      const QPoint homeCenter = home->mapTo(&w, home->rect().center());
      home->click();
      QApplication::processEvents();
      require((resume->mapTo(&w, resume->rect().center()) - homeCenter).manhattanLength() <= 2,
              "back button occupies the editor Home button position");
      require(resume->isVisible() && !home->isVisible() && tabs->count() == 2, "Home retains both documents");
      resume->click();
      QApplication::processEvents();
      require(home->isVisible() && !resume->isVisible() && tabs->currentIndex() == first &&
              tabs->tabText(first) == "First*", "Return to editor retains active unsaved tab");
      tabs->setCurrentIndex(other);
      require(w.session().title == "Title check" && w.windowTitle() == studioTitle, "switching keeps the window title");
      tabs->setCurrentIndex(first);
      w.set_session_saved(w.session());
      require(tabs->tabText(first) == "First" && w.windowTitle() == studioTitle, "saving keeps the window title");
      auto *dock = w.findChild<QDockWidget *>("customActionsDock");
      require(dock, "action dock");
      QApplication::processEvents();
      auto* visibleLayers = w.findChild<QDockWidget*>("studio.layersDock");
      require(w.character_dock_->x() >= 0 && visibleLayers->x() == w.character_dock_->x() &&
              visibleLayers->y() > w.character_dock_->y(), "first document opens on Character and Layers");

      QTimer::singleShot(0, [&] {
        auto *d =
            qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
        if (d) {
          d->setTextValue("QA");
          d->accept();
        }
      });
      dock->findChild<QPushButton *>("actionRecordButton")->click();
      require(w.recording_name_ == "QA", "record button");
      NewLayerSettings n;
      n.name = "Test";
      w.add_layer(&n);
      w.add_text_at({16, 20});
      auto *editor = w.findChild<QTextEdit *>("inlineTextEditor");
      require(editor, "text editor");
      editor->insertPlainText("Sample");
      w.commit_active_text_editor();
      const auto &source = w.document().layers();
      w.create_layer_folder_from_layers(
          {source.back().id(), source.at(1).id()});
      auto *group = w.document().find_layer(*w.document().active_layer_id());
      require(group, "group");
      group->layer_style().color_overlays.push_back(
          {true, BlendMode::Normal, {255, 0, 0}, 1});
      w.record_layer_template("style", *group);
      VectorFill fill;
      fill.kind = VectorFillKind::Solid;
      fill.color = {255, 0, 0};
      w.create_fill_layer(fill, "Red", "Fill");
      require(
          w.save_document_to_path(dir + "/First.psd", {}, {false, true, false}),
          "first PSD");
      ImageSaveOptions o;
      o.png_palette = true;
      o.palette_colors = 32;
      w.record_file_step(dir + "/First.png", o, true);
      dock->findChild<QPushButton *>("actionStopButton")->click();
      require(w.recording_name_.isEmpty(), "stop");
      auto steps = w.recorded_actions_.value("QA").toList();
      for (auto step : steps)
        std::cout << step.toMap().value("kind").toString().toStdString() << " ";
      std::cout << std::endl;
      require(steps.size() == 8 && steps[1].toMap().value("id").toString().startsWith("tools."),
              "tool switch recorded alongside the seven document operations");
      QTimer::singleShot(0, [&] {
        auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        require(d, "options dialog");
        d->findChild<QLineEdit*>()->setText("Workflow");
        d->findChild<QKeySequenceEdit*>()->setKeySequence(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F12));
        d->findChild<QToolButton*>("actionColor3")->click();
        d->accept();
      });
      dock->findChild<QPushButton*>("actionOptionsButton")->click();
      require(w.recorded_actions_.value("Workflow").toList() == steps, "rename preserves steps");
      const auto workspacePath = dir + "/studio.patchyworkspace";
      auto pickWorkspace = [workspacePath] {
        QTimer::singleShot(0, [workspacePath] {
          auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
          require(dialog, "workspace file dialog");
          dialog->selectFile(workspacePath);
          static_cast<QDialog*>(dialog)->accept();
        });
      };
      auto* settingsMenu = dock->findChild<QPushButton*>("studioWorkspaceSettings")->findChild<QMenu*>();
      pickWorkspace();
      settingsMenu->actions().first()->trigger();
      require(QFileInfo(workspacePath).size() > 0, "export workspace through action settings");
      const auto area = w.dockWidgetArea(dock);
      w.addDockWidget(Qt::LeftDockWidgetArea, dock);
      w.recorded_actions_["temporary"] = QVariantList{};
      auto keysBefore = w.hotkey_registry_.overrides();
      w.hotkey_registry_.apply_overrides({});
      pickWorkspace();
      QTimer confirm;
      QObject::connect(&confirm, &QTimer::timeout, [&confirm] {
        if (auto* prompt = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
          confirm.stop();
          prompt->button(QMessageBox::Yes)->click();
        }
      });
      confirm.start(10);
      settingsMenu->actions().last()->trigger();
      require(!w.recorded_actions_.contains("temporary") && w.recorded_actions_.contains("Workflow"),
              "restore replaces library");
      require(w.dockWidgetArea(dock) == area, "restore dock placement");
      require(w.hotkey_registry_.overrides()==keysBefore, "restore all shortcuts");
      QMenu layerMenu;
      w.add_layer_context_export_menu(&layerMenu,false);
      auto* copySvg = w.findChild<QAction*>("editCopySvgAction");
      require(copySvg && layerMenu.actions().contains(copySvg), "copy SVG in layer context menu");
      copySvg->trigger();
      require(QApplication::clipboard()->mimeData()->hasFormat("image/svg+xml") &&
              QApplication::clipboard()->text().contains("<svg"), "SVG clipboard for Figma");
      auto* columns = w.findChild<QToolButton*>("studioPaletteColumns");
      require(w.tool_palette_customization_.two_columns, "two column toolbar default");
      columns->click();
      require(!w.tool_palette_customization_.two_columns, "single column toolbar");
      columns->click();
      auto* design = w.findChild<QDockWidget*>("studio.figmaPropertiesDock");
      auto* ps = w.findChild<QDockWidget*>("studio.propertiesDock");
      require(design && ps && design->isHidden() && ps->windowTitle().contains("Photoshop"), "two named inspectors");
      require(w.menuBar()->findChild<QMenu*>("windowMenu")->actions().contains(design->toggleViewAction()), "Figma in Window menu");
      design->toggleViewAction()->trigger();
      design->setFloating(true);
      design->resize(300,560);
      QApplication::processEvents();
      require(design->isFloating() && design->isVisible() && ps->isVisible(), "both inspectors open");
      selectSampleText(w);
      QApplication::processEvents();
      require(design->findChild<QComboBox*>("studioInspectorFont")->isEnabled(), "Figma edits selected type");
      const auto modes = design->findChildren<QPushButton*>("studioTextResizing");
      modes[0]->click();
      const auto widthBefore = w.text_character_target_layer()->bounds().width;
      auto* justify = design->findChildren<QToolButton*>("studioParagraphAlign").at(3);
      require(justify->isEnabled(), "auto width permits justify");
      justify->click();
      require(modes[2]->isChecked() && justify->isChecked(), "justify freezes point text in one edit");
      auto* gap = design->findChild<QSpinBox*>("studioMixedGap");
      gap->setValue(25);
      require(ps->findChild<QSpinBox*>("studioMixedGap")->value()==25 &&
              w.paragraph_dock_->findChild<QSpinBox*>("studioMixedGap")->value()==25, "gap synced across panels");
      const auto reopened = psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(std::as_const(w).document()));
      bool retainedGap = false;
      for (const auto& root : reopened.layers()) {
        for (const auto& child : root.children()) {
          const auto runs = child.metadata().find(kLayerMetadataTextParagraphRuns);
          if (runs != child.metadata().end() && runs->second.find("mixedgap:25") != std::string::npos)
            retainedGap = true;
        }
      }
      require(retainedGap, "mixed spacing survives PSD write and read");
      w.undo();
      w.undo();
      require(modes[0]->isChecked() && w.text_character_target_layer()->bounds().width==widthBefore,
              "undo reverses justify and frame conversion together");
      const auto inkPosition = [](const Layer& layer) {
        const auto ink = visible_alpha_local_bounds(layer);
        require(ink.has_value(), "type has visible ink");
        return QPoint(layer.bounds().x + ink->x, layer.bounds().y + ink->y);
      };
      const auto originalInk = inkPosition(*w.text_character_target_layer());
      w.open_text_character_dialog();
      for (int cycle=0; cycle<5; ++cycle) {
        for (int i : {2,0,1}) {
          auto* alignment = w.findChild<QToolButton*>(QString("characterLayerAlign%1").arg(i));
          require(alignment && alignment->isEnabled(), "character alignment enabled on text");
          alignment->click();
          QApplication::processEvents();
          require(w.current_text_alignment_name() == QStringList{"left","center","right"}.at(i),
                  "character control sets paragraph alignment");
          require(inkPosition(*w.text_character_target_layer()) == originalInk, "character alignment keeps ink anchored");
        }
      }
      const int initial_width = std::max(16, w.text_character_target_layer()->bounds().width);
      for (int mode : {1, 2, 0, 1, 0}) {
        const auto buttons = design->findChildren<QPushButton*>("studioTextResizing");
        require(buttons.size() == 3 && buttons[mode]->isEnabled(), "text resizing controls");
        buttons[mode]->click();
        QApplication::processEvents();
        const auto* layer = w.text_character_target_layer();
        require(layer && layer->metadata().at(kLayerMetadataTextFlow) == (mode ? "box" : "point") &&
                layer->metadata().contains(kLayerMetadataTextAutoHeight) == (mode == 1), "text resize mode applied");
        require(inkPosition(*layer) == originalInk, "switching text resizing modes keeps ink anchored");
        if (mode != 0)
          require(std::stoi(layer->metadata().at(kLayerMetadataTextBoxWidth)) == initial_width,
                  "auto height and fixed size retain the current point text width");
        if (mode == 1) {
          auto reopened = psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(std::as_const(w).document()));
          bool found = false;
          const auto scan = [&](const auto& self, const std::vector<Layer>& layers) -> void {
            for (const auto& item : layers) {
              found |= item.metadata().contains(kLayerMetadataTextAutoHeight);
              self(self, item.children());
            }
          };
          scan(scan, reopened.layers());
          require(found, "auto height survives a PSD round trip");
          const auto id = layer->id();
          w.edit_text_layer(id);
          auto* editor = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
          require(editor, "inline text sizing editor");
          const auto width = editor->property("patchy.documentTextWidth").toInt();
          editor->setPlainText("a\nb\nc\nd\ne\nf");
          const auto tall = editor->property("patchy.documentTextHeight").toInt();
          editor->setPlainText("a");
          require(tall > editor->property("patchy.documentTextHeight").toInt() &&
                  width == editor->property("patchy.documentTextWidth").toInt(), "auto height follows lines at fixed width");
          w.cancel_text_editor(editor, id);
        }
        for (auto* peer : w.findChildren<QPushButton*>("studioTextResizing"))
          require(peer->isChecked() == (peer->property("mode").toInt() == mode), "text sizing synchronized");
      }
      const auto typeId = w.text_character_target_layer()->id();
      w.edit_text_layer(typeId);
      auto* live = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
      require(live, "active text session for mode switching");
      const auto modeButtons = design->findChildren<QPushButton*>("studioTextResizing");
      for (auto mode : {1, 0}) {
        modeButtons.at(mode)->click();
        const auto* preview = std::as_const(w).document().find_layer(live->property("patchy.textPreviewLayerId").toULongLong());
        require(preview && inkPosition(*preview) == originalInk, "inline resizing preview stays in place");
      }
      w.commit_active_text_editor();
      require(inkPosition(*std::as_const(w).document().find_layer(typeId)) == originalInk, "inline commit stays in place");
      ps->hide();
      w.sync_layer_size_fields();
      auto* x = design->findChild<QDoubleSpinBox*>("figmaAxis0");
      require(x && x->isEnabled(), "Figma-only position editor");
      const auto newX = x->value() + 3;
      x->setValue(newX);
      require(w.apply_layer_size_fields(), "Figma-only edit applies to the layer");
      w.sync_layer_size_fields();
      require(std::abs(x->value() - newX) < 1.0, "Figma position synced");
      ps->show();
      for (auto* inspector : {ps,design}) {
        require(!inspector->findChild<QSpinBox*>("studioInspectorOpacity"), "inspector opacity removed");
        require(inspector->findChildren<QToolButton*>("studioParagraphAlign").size()==7, "seven paragraph alignments");
        require(inspector->findChildren<QDoubleSpinBox*>("studioParagraphMetric").size()==5, "five paragraph metrics");
        require(inspector->findChild<QLineEdit*>("studioTextHex")->isReadOnly(), "copyable hex");
      }
      if (const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty())
        design->grab().save(out + "/figma.png");
      design->close();
    }
    // The next scenario checks the default layout in a fresh window.
    app_settings().remove("studio/dockLayout5");
    MainWindow w;
    w.show();
    makeDoc(w, 100, "Second");
    auto *dock = w.findChild<QDockWidget *>("customActionsDock");
    w.action_tree_->setCurrentItem(
        w.action_tree_->findItems("Workflow", Qt::MatchExactly).value(0));
    require(w.tool_palette_customization_.two_columns, "persisted toolbar");

    auto* item = w.action_tree_->currentItem();
    require(item && item->text(0)=="Workflow" && item->data(2,Qt::UserRole).value<QColor>().isValid(), "persisted name and color");
    const auto* cmd = w.hotkey_registry_.find_command("recorded.Workflow");
    require(cmd && cmd->action && cmd->action->shortcut()==QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F12), "persisted shortcut");
    cmd->action->trigger();
    const auto &doc = std::as_const(w).document();
    bool text = false, group = false, solid = false;
    for (auto &l : doc.layers()) {
      solid |= l.vector_shape() != nullptr;
      if (l.kind() == LayerKind::Group && !l.children().empty()) {
        group = !l.layer_style().color_overlays.empty();
        text = l.children().size() == 2 &&
               std::any_of(
                   l.children().begin(), l.children().end(),
                   [](const Layer &child) { return layer_is_text(child); });
      }
    }
    require(text && group && solid, "editable text + group style + solid fill");
    require(QFileInfo::exists(dir + "/Second.psd"), "second PSD");
    require(QImage(dir + "/Second.png").width() == 100, "second PNG");
    require(w.character_dock_ && !w.character_dock_->isFloating(),
            "character dock");
    auto* menu = w.menuBar()->findChild<QMenu*>("windowMenu");
    require(menu && menu->actions().contains(w.paragraph_dock_->toggleViewAction()) && menu->actions().contains(w.character_dock_->toggleViewAction()), "Window panel actions");
    auto* layersDock=w.findChild<QDockWidget*>("studio.layersDock");
    auto* propDock=w.findChild<QDockWidget*>("studio.propertiesDock");
    w.resize(1500,900);
    QApplication::processEvents();
    QApplication::processEvents();
    require(w.findChild<QWidget*>("panelColumn")->isHidden(),"no empty workspace column");
    require(w.character_dock_->maximumHeight()<600 && w.paragraph_dock_->maximumHeight()<500,"text dock height limits");
    auto* channels = w.findChild<QDockWidget*>("studio.channelsDock");
    require(w.tabifiedDockWidgets(layersDock).contains(channels) &&
            w.tabifiedDockWidgets(w.character_dock_).contains(w.paragraph_dock_), "Photoshop tab groups");
    require(propDock->findChild<QWidget*>("propertiesPanel")->isVisible(), "Photoshop inspector body visible");
    require(std::abs(layersDock->width()-propDock->width()) <= 8, "balanced default columns");
    require(w.character_dock_->x() >= 0 && layersDock->x() == w.character_dock_->x() &&
            layersDock->y() > w.character_dock_->y() && propDock->x() > layersDock->x() &&
            dock->x() == propDock->x() && dock->y() > propDock->y(), "Photoshop workspace positions");
    require(dock->height() > propDock->height() && propDock->height() > dock->height()/3,
            "actions get the larger share of the right column");
    auto dragDivider = [&w](QDockWidget* column, int dx) {
      const QPoint start(column->x() - 1, column->y() + 36);
      for (auto type : {QEvent::MouseButtonPress, QEvent::MouseMove, QEvent::MouseButtonRelease}) {
        auto pos = type == QEvent::MouseButtonPress ? start : start + QPoint(dx,0);
        QMouseEvent mouse(type, pos, w.mapToGlobal(pos), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&w, &mouse);
        QApplication::processEvents();
      }
    };
    int leftWidth=layersDock->width(), rightWidth=propDock->width();
    dragDivider(layersDock,-48);
    require(layersDock->width()==leftWidth+48 && propDock->width()==rightWidth,"resize left dock independently");
    dragDivider(propDock,-26);
    require(layersDock->width()==leftWidth+48 && propDock->width()==rightWidth+26,"resize right dock independently");
    selectSampleText(w);
    QApplication::processEvents();
    if (const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty())
      w.grab().save(out + "/workspace.png");
    auto* leftFold=w.character_dock_->findChild<QToolButton*>("studioColumnFold");
    auto* rightFold=propDock->findChild<QToolButton*>("studioColumnFold");
    require(leftFold && leftFold->isVisible() && rightFold && rightFold->isVisible(),"headers on both columns");
    leftFold->click(); QApplication::processEvents();
    require(layersDock->isHidden() && !dock->isHidden() && w.character_dock_->width()<=35,"left column independent");
    rightFold->click(); QApplication::processEvents();
    require(dock->isHidden(),"right column folds");
    leftFold->click(); rightFold->click();
    QApplication::processEvents();
    require(!layersDock->isHidden() && !dock->isHidden(),"restore columns");
    if (std::abs(layersDock->width()-leftWidth-48)>1 || std::abs(propDock->width()-rightWidth-26)>1)
      std::cerr << "fold restore " << layersDock->width() << "/" << propDock->width()
                << " expected " << leftWidth+48 << "/" << rightWidth+26 << std::endl;
    require(std::abs(layersDock->width()-leftWidth-48)<=1 && std::abs(propDock->width()-rightWidth-26)<=1,
            "restored columns keep their separate widths");
    w.addDockWidget(Qt::BottomDockWidgetArea,layersDock);
    w.addDockWidget(Qt::RightDockWidgetArea,layersDock);
    QApplication::processEvents();
    require(layersDock->width()>=235,"redocked layer width");
    w.reset_panels();
    QEventLoop settled;
    QTimer::singleShot(350, &settled, &QEventLoop::quit);
    settled.exec();
    QApplication::processEvents();
    require(w.tabifiedDockWidgets(layersDock).contains(channels) && layersDock->x() >= 0 &&
            w.character_dock_->x() == layersDock->x() && propDock->x() == dock->x() &&
            std::abs(propDock->width()-layersDock->width()) <= 8 &&
            dock->height()>propDock->height(), "reset returns to the default workspace");
    makeDoc(w,160,"Brush");
    const auto* brush = w.hotkey_registry_.find_command("tools.selection_brush");
    require(brush && brush->action, "selection brush in palette");
    auto* lassoGroup=w.findChild<QToolButton*>("lassoToolButton");
    require(lassoGroup && lassoGroup->defaultAction()==brush->action,"selection brush is flyout default");
    require(lassoGroup->menu()->actions().first()==brush->action,"selection brush first in flyout");
    lassoGroup->click();
    auto* canvas = w.canvas_;
#ifdef Q_OS_MACOS
    canvas->set_wheel_zooms(false);
    const QPointF cursor=canvas->widget_position_f({70,34});
    const auto before=canvas->document_point_for_widget_position(cursor);
    auto sendWheel=[&](int delta){
      QWheelEvent wheel(cursor,canvas->mapToGlobal(cursor),{},QPoint(0,delta),Qt::NoButton,Qt::ControlModifier,Qt::NoScrollPhase,false);
      QApplication::sendEvent(canvas,&wheel);
    };
    const double z=canvas->zoom();
    sendWheel(120);
    require(canvas->zoom()>z,"Command wheel zoom in");
    require(QLineF(before,canvas->document_point_for_widget_position(cursor)).length()<1.5,"zoom anchor");
    auto enlarged=canvas->zoom(); sendWheel(-120);
    require(canvas->zoom()<enlarged,"Command wheel zoom out");
#endif
    canvas->set_quick_select_size(9);
    QApplication::processEvents();
    auto mouse = [&](QEvent::Type type, QPoint docPoint,Qt::MouseButton button, Qt::MouseButtons buttons){
      auto point=canvas->widget_position_for_document_point(docPoint);
      QMouseEvent e(type, point,canvas->mapToGlobal(point),button,buttons,Qt::NoModifier);
      QApplication::sendEvent(canvas,&e);
      QApplication::processEvents();
    };
    const auto sampledPixel = [&] {
      const auto pos = canvas->widget_position_for_document_point({42,30});
      return canvas->grab(QRect(pos, QSize(1,1))).toImage().pixelColor(0,0);
    };
    const auto cleanPixel = sampledPixel();
    const auto cleanComposite = canvas->current_composite().pixelColor(42,30);
    mouse(QEvent::MouseButtonPress,{20,30},Qt::LeftButton,Qt::LeftButton);
    mouse(QEvent::MouseMove,{70,30},Qt::NoButton,Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease,{70,30},Qt::LeftButton,Qt::NoButton);
    const auto paintedPixel = sampledPixel();
    require(paintedPixel != cleanPixel && paintedPixel.blue() >= paintedPixel.green() &&
            canvas->current_composite().pixelColor(42,30) == cleanComposite,
            "lavender canvas overlay leaves composite untouched");
    auto region=canvas->selected_document_region();
    require(region.contains({42,30}) && !region.contains({42,45}), "painted footprint");
    auto* bar = canvas->findChild<QWidget*>("openAiSelectionBar");
    auto* fill = canvas->findChild<QPushButton*>("openAiSelectionFill");
    auto* remove = canvas->findChild<QPushButton*>("openAiSelectionRemove");
    QApplication::processEvents();
    require(bar && bar->isVisible() && fill && remove, "bitmap selection shows contextual actions");
    auto* localFill = canvas->findChild<QPushButton*>("selectionContentAwareFill");
    require(localFill && fill->x() < remove->x() && remove->x() < localFill->x(), "selection actions in order");
    const auto originalLayer = w.document().active_layer_id();
    const auto originalCount = std::as_const(w.document()).layers().size();
    QTimer sampling;
    QObject::connect(&sampling, &QTimer::timeout, [&] {
      if (auto* modal = QApplication::activeModalWidget())
        if (auto* apply = modal->findChild<QPushButton*>("applyFillSampling"); apply && apply->isEnabled()) apply->click();
    });
    sampling.start(20);
    QTimer fill_timeout;
    fill_timeout.setSingleShot(true);
    QObject::connect(&fill_timeout,&QTimer::timeout,[] { if(auto* d=qobject_cast<QDialog*>(QApplication::activeModalWidget())) d->reject(); });
    fill_timeout.start(10000);
    localFill->click();
    sampling.stop();
    fill_timeout.stop();
    require(std::as_const(w.document()).layers().size() == originalCount + 1, "local fill creates a result layer");
    w.undo();
    require(w.document().active_layer_id() == originalLayer, "undo local fill");
    openai::set_key_store_factory_for_testing([dir] { return openai::make_file_key_store(dir + "/test-store"); });
    fill->click();
    QApplication::processEvents();
    auto* toolsDock = w.findChild<QDockWidget*>("studio.openAiToolsDock");
    auto* tabs = toolsDock->findChild<QTabWidget*>("openAiImagesModeTabs");
    require(toolsDock->isVisible() && tabs && tabs->currentIndex() == OpenAiImagesDialog::EditTab, "fill opens docked Edit");
    auto* addReference = toolsDock->findChild<QPushButton*>("openAiImagesAddReferenceButton");
    require(addReference && !addReference->menu(), "reference button shows only its inline arrow");
    auto* refs = toolsDock->findChild<QListWidget*>("openAiImagesReferenceList");
    require(refs, "reference drop zone");
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(dir + "/reference.png")});
    QImage referenceImage(24, 24, QImage::Format_RGB32);
    referenceImage.fill(Qt::blue);
    require(referenceImage.save(dir + "/reference.png"), "reference PNG fixture");
    QDragEnterEvent enter({8, 8}, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(refs->viewport(), &enter);
    QDropEvent drop(QPointF(8, 8), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(refs->viewport(), &drop);
    require(drop.isAccepted() && refs->count() == 1, "file drag adds reference");
    refs->selectAll();
    QApplication::processEvents();
    require(addReference->width() >= addReference->fontMetrics().horizontalAdvance(addReference->text()),
            "entire arrow and label fit after dropping and selecting a reference");
    addReference->click();
    auto* sources = addReference->findChild<QMenu*>();
    require(sources && sources->isVisible() && sources->actions().size() == 3, "reference sources popup");
    sources->close();
    remove->click();
    require(tabs->currentIndex()==OpenAiImagesDialog::RemoveTab && tabs->currentIndex()==0 &&
            tabs->widget(2)->objectName()=="openAiImagesCreatePage", "remove opens first operation");
    auto* scroll = toolsDock->findChild<QScrollArea*>();
    require(scroll, "AI tools scroll area");
    auto settle = [](int ms) { QEventLoop loop; QTimer::singleShot(ms, &loop, &QEventLoop::quit); loop.exec(); };
    auto* thumb = toolsDock->findChild<QLabel*>("aiSelectionPreview");
    settle(360);
    require(thumb && !thumb->isHidden() && !thumb->pixmap().isNull(), "bitmap selection thumbnail");
    tabs->setCurrentIndex(OpenAiImagesDialog::EditTab);
    scroll->setFixedHeight(1000);
    settle(50);
    auto* prompt = tabs->currentWidget()->findChild<QPlainTextEdit*>();
    require(prompt, "docked edit prompt");
    const auto placeholder = prompt->placeholderText();
    QInputMethodEvent pinyin("pin", {});
    QApplication::sendEvent(prompt, &pinyin);
    require(!placeholder.isEmpty() && prompt->placeholderText().isEmpty(), "hide placeholder during Chinese preedit");
    QInputMethodEvent commit;
    commit.setCommitString(QStringLiteral("拼"));
    QApplication::sendEvent(prompt, &commit);
    require(prompt->toPlainText()==QStringLiteral("拼") && prompt->placeholderText()==placeholder, "IME commit retains text and restores hint");
    prompt->clear();
    auto* configButton=toolsDock->findChild<QToolButton*>(QStringLiteral("openAiOperation%1").arg(OpenAiImagesDialog::ConfigTab));
    auto* createButton=toolsDock->findChild<QToolButton*>(QStringLiteral("openAiOperation%1").arg(OpenAiImagesDialog::CreateTab));
    auto* blend=toolsDock->findChild<QSlider*>("openAiImagesEdgeBlendSlider");
    require(configButton && createButton && configButton->geometry().center().x()==createButton->geometry().center().x(),
            "config and create share the same header column");
    require(blend && blend->parentWidget()->height()<60,"edge blend stays compact in a tall dock");
    const int belowPrompt = tabs->mapToGlobal(QPoint(0,tabs->height())).y()
                            - prompt->mapToGlobal(QPoint(0,prompt->height())).y();
    require(belowPrompt>=0 && belowPrompt<16, "no empty band after prompt in tall dock");
    scroll->setMinimumHeight(0);
    scroll->setMaximumHeight(QWIDGETSIZE_MAX);
    scroll->setFixedWidth(254);
    for (int i = 0; i < tabs->count(); ++i) {
      tabs->setCurrentIndex(i);
      settle(30);
      if (scroll->horizontalScrollBar()->maximum() != 0) {
        std::cerr << "tab " << i << " viewport " << scroll->viewport()->width()
                  << " content " << scroll->widget()->width() << std::endl;
        for (auto* child : scroll->widget()->findChildren<QWidget*>())
          if (child->isVisible() && std::max(child->minimumWidth(),child->minimumSizeHint().width()) >= 145)
            std::cerr << child->metaObject()->className() << " " << child->objectName().toStdString()
                      << " " << child->minimumSizeHint().width() << " min " << child->minimumWidth() << " width " << child->width() << std::endl;
      }
      require(scroll->horizontalScrollBar()->maximum()==0, "narrow AI operation fits");
    }
    auto* price = toolsDock->findChild<QLabel*>("imageServicePricing");
    auto* provider = toolsDock->findChild<QComboBox*>("imageServiceProvider");
    auto* serviceModel = toolsDock->findChild<QLineEdit*>("imageServiceModel");
    require(price && price->text().contains("$30") && price->text().contains("2026-12-02"),"OpenAI reference rates");
    provider->setCurrentIndex(1);
    require(price->text().contains("0.52") && price->text().contains("0.05") && price->text().contains("0.18") && price->text().contains("volcengine"),
            "Ark rates follow provider");
    auto* keyField = toolsDock->findChild<QLineEdit*>("openAiImagesKeyEdit");
    auto* state = toolsDock->findChild<QLabel*>("aiKeyState");
    keyField->setText("test-key");
    require(state->text().contains("entered"), "key entry acknowledged before verification");
    keyField->clear();
    require(state->text().contains("Enter"), "empty key resets feedback");
    serviceModel->setText("ep-custom");
    require(!price->text().contains("0.52"),"no Seedream quote for an unverified endpoint");
    serviceModel->setText(openai::kSeedreamModel);
    provider->setCurrentIndex(2);
    require(!price->text().contains("0.52") && !price->text().contains("$30"), "custom provider has independent rates");
    provider->setCurrentIndex(0);
    settle(200);
    require(thumb->isHidden(), "config hides selection thumbnail");
    scroll->setMinimumWidth(0);
    scroll->setMaximumWidth(QWIDGETSIZE_MAX);
    auto* grip = bar->findChild<QToolButton*>("selectionBarHandle");
    auto* pin = bar->findChild<QToolButton*>("selectionBarPin");
    require(grip && pin && pin->isCheckable(), "drag and pin controls");
    if (pin->isChecked()) pin->click();
    const QPoint start = grip->mapToGlobal(grip->rect().center());
    const auto barStart = bar->pos();
    for (auto type : {QEvent::MouseButtonPress, QEvent::MouseMove, QEvent::MouseButtonRelease}) {
      const QPoint pos = type == QEvent::MouseButtonPress ? start : start + QPoint(14,30);
      QMouseEvent event(type, grip->mapFromGlobal(pos), pos,
                        type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                        type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(grip, &event);
    }
    require(barStart != bar->pos(), "handle moves selection bar");
    pin->click();
    require(app_settings().value("studio/selectionBarPinned").toBool() &&
            app_settings().value("studio/selectionBarScreenPosition").toPoint()==bar->pos(), "pin keeps canvas location");
    pin->click();
    require(!app_settings().value("studio/selectionBarPinned").toBool(), "release pin");
    require(w.findChild<QToolBar*>("Options") && w.findChild<QToolBar*>("Options")->isVisible(), "tool options visible");
    toolsDock->hide();
    w.open_openai_images_dialog();
    require(toolsDock->isVisible() && tabs->currentIndex()==0, "reopen tool dock");
    toolsDock->hide();
    w.findChild<QAction*>("pluginsOpenAiImagesAction")->trigger();
    require(toolsDock->isVisible() && tabs->currentIndex()==OpenAiImagesDialog::EditTab,
            "entering AI tools with a selection opens Edit");
    tabs->setCurrentIndex(OpenAiImagesDialog::CreateTab);
    QApplication::processEvents();
    require(tabs->currentIndex()==OpenAiImagesDialog::CreateTab,"manual operation choice persists");

    toolsDock->hide();
    openai::set_key_store_factory_for_testing(nullptr);
    canvas->set_selection_mode(CanvasWidget::SelectionMode::Subtract);
    mouse(QEvent::MouseButtonPress,{42,30},Qt::LeftButton,Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease,{42,30},Qt::LeftButton,Qt::NoButton);
    require(!canvas->selected_document_region().contains({42,30}) && canvas->selected_document_region().contains({24,30}), "subtract dab");
    auto *props = w.findChild<QDockWidget *>("studio.propertiesDock");
    require(props && w.findChild<QDockWidget *>("studio.channelsDock"),
            "independent panel windows");
    props->setFloating(true);
    require(props->isFloating(), "floating properties");
    const auto *smaller = w.hotkey_registry_.find_command("brush.smaller");
    const auto *larger = w.hotkey_registry_.find_command("brush.larger");
    require(!find_builtin_hotkey_set(QStringLiteral("qiu")) &&
            smaller->action->shortcuts().contains(QKeySequence("[")) &&
            larger->action->shortcuts().contains(QKeySequence("]")),
            "fresh launch uses standard brush shortcuts");
    props->setFloating(false);
    w.activateWindow();
    canvas->setFocus();
    QApplication::processEvents();
    const auto key = [canvas](Qt::Key value) {
      for (auto type : {QEvent::KeyPress, QEvent::KeyRelease}) {
        QKeyEvent event(type, value, Qt::NoModifier, QChar(value));
        QApplication::sendEvent(canvas, &event);
      }
      QApplication::processEvents();
    };
    auto *selectionSize = w.findChild<QSpinBox *>("quickSelectSizeSpin");
    selectionSize->setValue(30);
    w.hotkey_registry_.find_command("tools.lasso")->action->trigger();
    w.hotkey_registry_.find_command("tools.selection_brush")->action->trigger();
    require(w.current_tool_==CanvasTool::SelectionBrush,"selection brush can be activated after lasso");
    key(Qt::Key_BracketLeft);
    require(canvas->quick_select_size() < 30, "left bracket shrinks selection brush");
    const auto smallSize = canvas->quick_select_size();
    key(Qt::Key_BracketRight);
    require(canvas->quick_select_size() > smallSize,
            "right bracket enlarges selection brush");
    auto sample = psd::DocumentIo::read_file(
        std::filesystem::path(__FILE__)
            .parent_path()
            .parent_path()
            .parent_path() /
        "test-fixtures/psd/photoshop-smart-filter-box-blur.psd");
    const auto originalWidth = sample.width(), originalHeight = sample.height();
    auto filterLayer = std::find_if(
        sample.layers().begin(), sample.layers().end(),
        [](const Layer &l) { return l.smart_filter_stack() != nullptr; });
    require(filterLayer != sample.layers().end(), "fixture has a smart filter");
    const auto smart = filterLayer->id();
    w.add_document_session(std::move(sample), "Crop");
    w.commit_crop_rect(QRect(4, 4, originalWidth - 8, originalHeight - 8), 0);
    require(w.document().width() == originalWidth - 8 &&
                w.document().find_layer(smart)->smart_filter_stack(),
            "non destructive smart crop");
    w.commit_crop_rect(QRect(-4, -4, originalWidth, originalHeight), 0);
    require(w.document().width() == originalWidth &&
                w.document().find_layer(smart)->smart_filter_stack(),
            "restore smart canvas");
    const auto reopened = psd::DocumentIo::read(
        psd::DocumentIo::write_layered_rgb8(w.document()));
    require(std::any_of(reopened.layers().begin(), reopened.layers().end(),
                        [](const Layer &l) {
                          return l.smart_filter_stack() != nullptr;
                        }),
            "roundtrip cropped filter");
    w.commit_crop_rect(QRect(4, 4, originalWidth - 8, originalHeight - 8),
                       15.0);
    require(w.document().width() == originalWidth - 8 &&
                w.document().find_layer(smart)->smart_filter_stack(),
            "rotated smart crop");
    makeDoc(w, 80, "Keep pixels");
    const auto base = *w.document().active_layer_id();
    EditOptions paint;
    paint.primary = {255, 0, 0, 255};
    (void)fill_rect(w.document(), base, {1, 1, 3, 3}, paint);
    w.commit_crop_rect(QRect(10, 10, 60, 60), 0);
    w.commit_crop_rect(QRect(-10, -10, 80, 80), 0);
    require(w.document().find_layer(base)->pixels().row(2)[2 * 4] == 255,
            "restored off-canvas pixel");
    {
      Document photo(64, 48, PixelFormat::rgba8());
      PixelBuffer pattern(64, 48, PixelFormat::rgba8());
      for (int y = 0; y < 48; ++y) {
        auto row = pattern.row(y);
        for (int x = 0; x < 64; ++x) {
          row[x*4] = (x % 2) * 255; row[x*4+1] = ((x+y) % 3) * 120;
          row[x*4+2] = (y % 2) * 255; row[x*4+3] = 255;
        }
      }
      photo.add_pixel_layer("Photo", std::move(pattern));
      w.add_document_session(std::move(photo), "JPEG quality");
      QImage mask(13, 11, QImage::Format_Grayscale8);
      mask.fill(255);
      mask.scanLine(4)[4] = 0;
      mask.scanLine(4)[5] = 128;
      w.canvas_->apply_selection_mask(QRect(9, 7, 13, 11), mask, SelectionMode::Replace, "test");
      auto* action = w.findChild<QAction*>("filterQualityCopyAction");
      require(action && action->shortcut() == QKeySequence(Qt::SHIFT | Qt::Key_F11), "quality copy shortcut");
      for (int quality : {70, 10, 20, 30, 40, 50, 60, 80, 90}) {
        QTimer::singleShot(0, [quality] {
          auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
          require(dialog, "JPEG preset dialog");
          auto* option=dialog->findChild<QPushButton*>(QString("quality%1").arg(quality));
          require(option && (quality!=70 || option->isChecked()), "visible preset and default");
          option->click();
          dialog->accept();
        });
        action->trigger();
        const auto& stack = std::as_const(w).document().layers();
        require(stack.size() == 2 && stack.back().bounds() == Rect{0,0,64,48}, "aligned top stamp");
        const auto& coverage = stack.back().mask().value();
        require(coverage.default_color == 0 && coverage.bounds == Rect{9,7,13,11} &&
                coverage.pixels.row(4)[4] == 0 && coverage.pixels.row(4)[5] == 128, "editable selection coverage");
        require(stack.back().pixels().row(8)[0] != stack.front().pixels().row(8)[0] ||
                stack.back().pixels().row(8)[4] != stack.front().pixels().row(8)[4], "JPEG compression applied");
        w.undo();
        require(std::as_const(w).document().layers().size() == 1, "single undo removes quality copy");
      }
    }
    makeDoc(w, 80, "Offline AI alternatives");
    const auto sessionId = w.openai_target_session_id();
    QImage red(16, 20, QImage::Format_RGBA8888), blue(red.size(), red.format()), mask(red.size(), QImage::Format_Grayscale8);
    red.fill(Qt::red); blue.fill(Qt::blue); mask.fill(Qt::white);
    require(openai::describe_request_json(red, openai::kDescribeModel)["model"].toString() == "gpt-6.2-sol",
            "describe model is used in request");
    LayerId one=0, many=0;
    require(w.add_openai_masked_layers(sessionId, {red}, {9,12,16,20}, mask, "Single", 0, &one)==1 &&
            w.store_openai_variations(sessionId, one, {red}), "single smart result");
    auto* choices = toolsDock->findChild<QWidget*>("embeddedAiResults");
    require(choices && choices->isHidden(), "one result never opens a picker");
    require(w.add_openai_masked_layers(sessionId, {red}, {5,7,16,20}, mask, "Two", 0, &many)==1 &&
            w.store_openai_variations(sessionId, many, {red,blue}), "multiple smart results");
    require(!choices->isHidden() && layer_is_smart_object(*std::as_const(w).document().find_layer(many)),
            "multi-result smart object opens picker");
    auto* b2=choices->findChild<QToolButton*>("openAiResult2");
    auto* b1=choices->findChild<QToolButton*>("openAiResult1");
    require(b1 && b2 && !b2->isHidden(), "second preview available");
    b2->click();
    auto verifyColour=[&](bool second) {
      const auto* layer=std::as_const(w).document().find_layer(*std::as_const(w).document().active_layer_id());
      require(layer && layer->mask() && layer->bounds().x==5 && layer->bounds().y==7 &&
              layer->pixels().row(0)[second ? 2 : 0]==255, "switch preserves mask, placement and displayed pixels");
    };
    verifyColour(true);
    w.select_layers_in_layer_list({one},one);
    require(choices->isHidden(), "selecting a single result hides previous picker");
    w.select_layers_in_layer_list({many},many);
    require(!choices->isHidden() && b2->isChecked(), "selecting smart object restores chosen result");
    auto aiReopened=psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(std::as_const(w).document()));
    const auto aiReopenedId=aiReopened.layers().back().id();
    aiReopened.set_active_layer(aiReopenedId);
    w.add_document_session(std::move(aiReopened),"Reopened AI results");
    require(!choices->isHidden() && b2->isChecked(),"alternatives persisted inside PSD");
    b1->click(); verifyColour(false);
    require(b1->isChecked(),"switch persisted choices offline");
    makeDoc(w, 320, "Text QA");
    auto& basePixels = w.document().layers().front().pixels();
    for (int y = 0; y < basePixels.height(); ++y) {
      for (int x = 0; x < basePixels.width(); ++x) {
        auto* pixel = basePixels.row(y).data() + 4*x;
        pixel[0] = 221; pixel[1] = 39; pixel[2] = 81; pixel[3] = 255;
      }
    }
    w.canvas_->document_changed();
    w.add_text_at({8, 20});
    auto* typing = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(typing, "text editor for copy");
    typing->insertPlainText("Original title");
    w.commit_active_text_editor();
    const auto original = *w.document().active_layer_id();
    w.activate_tool(CanvasTool::Eyedropper);
    const auto point = w.canvas_->widget_position_for_document_point({280,60});
    for (auto eventType : {QEvent::MouseButtonPress,QEvent::MouseButtonRelease}) {
      QMouseEvent event(eventType,point,w.canvas_->mapToGlobal(point),Qt::LeftButton,
                        eventType==QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton,Qt::NoModifier);
      QApplication::sendEvent(w.canvas_, &event);
    }
    const auto& glyphs = std::as_const(w).document().find_layer(original)->pixels();
    bool pickedText = false;
    for (int y=0; y<glyphs.height(); ++y) {
      for (int x=0; x<glyphs.width(); ++x) {
        const auto* pixel = glyphs.row(y).data() + 4*x;
        if (pixel[3]>200 && pixel[0]==221 && pixel[1]==39 && pixel[2]==81) pickedText=true;
      }
    }
    require(pickedText, "eyedropper recolors selected text");
    w.undo();
    auto* picker = w.findChild<QComboBox*>("dockCharacterFamily");
    require(picker && picker->isEditable(), "inline character font search");
    if (qEnvironmentVariableIsSet("PATCHY_TEST_PINGFANG_FILE")) {
      const auto ping = picker->findData(QStringLiteral("PingFang SC"));
      require(ping >= 0 && picker->itemText(ping).contains(QStringLiteral("苹方")), "native Chinese PingFang family label");
      for (const auto& term : {QStringLiteral("苹方"), QStringLiteral("PingFang")}) {
        picker->completer()->setCompletionPrefix(term);
        require(picker->completer()->completionCount() > 0, "search by Chinese or English family");
      }
    }
    const auto previous = w.text_font_combo_->currentFont().family();
    const QString desired = previous == QStringLiteral("Arial") ? QStringLiteral("Helvetica") : QStringLiteral("Arial");
    const auto row = picker->findData(desired);
    if (row >= 0) {
      picker->setFocus();
      picker->setCurrentIndex(row);
      emit picker->activated(row);
      QApplication::processEvents();
      require(w.text_font_combo_->currentFont().family() == desired && !picker->hasFocus(),
              "font selection commits and releases keyboard focus");
      auto* focus = QApplication::focusWidget();
      require(focus, "keyboard target after font change");
      QKeyEvent undoPress(QEvent::KeyPress, Qt::Key_Z, Qt::ControlModifier);
      QApplication::sendEvent(focus, &undoPress);
      QApplication::processEvents();
      require(w.text_font_combo_->currentFont().family() == previous, "undo shortcut restores previous family");
      picker->showPopup();
      require(picker->itemData(0).toString() == desired, "last font appears first");
      picker->hidePopup();

    }
    const auto copies = w.duplicate_layers({original});
    require(copies.size() == 1, "duplicate type");
    w.edit_text_layer(copies.front());
    typing = w.canvas_->findChild<QTextEdit*>("inlineTextEditor");
    require(typing, "edit duplicated type");
    typing->setPlainText("A very long name for the bounding box check");
    const auto wide = typing->width();
    typing->setPlainText(QStringLiteral("检查日期"));
    require(typing->width() < wide, "auto width contracts with shorter copy");
    w.commit_active_text_editor();
    require(w.document().find_layer(original)->name() == "Original title" &&
            w.document().find_layer(copies.front())->name() == "检查日期", "copy name follows new text");
    w.apply_layer_rename(original, QStringLiteral("Permanent title"));
    w.select_layers_in_layer_list({original, copies.front()}, original);
    QApplication::clipboard()->setText("Shared title");
    w.paste_clipboard(false);
    const auto pasted = psd::DocumentIo::read(psd::DocumentIo::write_layered_rgb8(std::as_const(w).document()));
    bool foundManualName = false;
    bool foundAutomaticName = false;
    for (const auto& layer : pasted.layers()) {
      const auto text = layer.metadata().find(kLayerMetadataText);
      if (text == layer.metadata().end() || text->second != "Shared title") continue;
      if (layer.name() == "Permanent title" && layer.metadata().contains(kTextLayerCustomName)) foundManualName = true;
      if (layer.name() == "Shared title" && !layer.metadata().contains(kTextLayerCustomName)) foundAutomaticName = true;
    }
    require(foundManualName && foundAutomaticName, "bulk paste and manual names survive saving");
    const auto exportDir = dir + "/exports";
    set_studio_export_folder(exportDir);
    app_settings().setValue("studio/archiveRoot",dir+"/archive");
    app_settings().setValue("studio/archiveDaily",true);
    const auto* quick = w.hotkey_registry_.find_command("file.quick_export_source");
    const auto* archive = w.hotkey_registry_.find_command("file.archive_export_close");
    require(quick && quick->action->shortcut()==QKeySequence(Qt::Key_F12) &&
            archive && archive->action->shortcut()==QKeySequence(Qt::Key_F10), "export shortcuts");
    for (auto* cmd : {quick, archive}) {
      bool labeled = false;
      for (auto* button : w.findChildren<QToolButton*>())
        if (button->defaultAction() == cmd->action) { auto* badge = button->findChild<QLabel*>("studioExportShortcut"); labeled |= badge && badge->text() == cmd->action->shortcut().toString(); }
      require(labeled,"shortcut printed on export button");
    }
    const auto stem = QStringLiteral("Patchy-QA-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    w.session().title = stem + "-text";
    quick->action->trigger();
    const auto textExport = exportDir + "/" + stem + "-text.png";
    require(QFileInfo::exists(textExport), "quick export to shared desktop folder");
    QFile::remove(textExport);
    const auto jpeg = dir + "/" + stem + ".jpg";
    QImage fixture(40,30,QImage::Format_RGB32);
    fixture.fill(Qt::red);
    require(fixture.save(jpeg), "write JPEG fixture");
    w.open_document_path(jpeg);
    require(w.session().path == jpeg, "open original JPEG");
    const auto workfile = dir + "/" + stem + ".psd";
    require(w.save_document_to_path(workfile), "save JPEG project as PSD");
    quick->action->trigger();
    require(!QImage(exportDir + "/" + stem + ".jpg").isNull(), "JPEG export after saving as PSD");
    auto* card = w.findChild<QFrame*>("quickExportCard");
    QElapsedTimer flight;flight.start();
    while(card && card->isHidden() && flight.elapsed()<4000) {
      QEventLoop frame;QTimer::singleShot(16,&frame,&QEventLoop::quit);frame.exec();
    }
    require(card && !card->isHidden() && card->accessibleName()==stem+".jpg" &&
            card->findChild<QLabel*>()->pixmap().size().width()>0, "quick export displays saved JPEG for dragging");
    const auto today = QDate::currentDate();
    const auto dateDir = QDir(studio_archive_root()).filePath(today.toString("yyyy-MM/yyyy.MM.dd"));

    const auto archived = dateDir + "/" + stem + ".psd";
    const auto first = exportDir + "/" + stem + ".jpg";
    const auto second = exportDir + "/" + stem + " (2).jpg";
    auto cleanup = qScopeGuard([&]{ QFile::remove(archived); QFile::remove(first); QFile::remove(second); });
    require(QDir().mkpath(exportDir), "prepare collision fixture");
    require(QFile::remove(first),"remove test JPEG before collision fixture");
    QFile occupied(first);
    require(occupied.open(QIODevice::WriteOnly | QIODevice::NewOnly) && occupied.write("keep")==4, "reserve original export");
    occupied.close();
    archive->action->trigger();
    require(QFileInfo(archived).size()>0 && !QImage(second).isNull() && occupied.open(QIODevice::ReadOnly) &&
            occupied.readAll()=="keep" && w.session().path != workfile, "archive PSD, preserve collision and close");
    w.open_document_path(archived);
    require(w.session().path == archived, "reopen dated PSD");
    quick->action->trigger();
    const auto third = exportDir + "/" + stem + " (3).jpg";
    require(QImageReader::imageFormat(third) == "jpeg", "reopened JPEG archive exports JPEG");
    QFile::remove(third);
    require(!w.findChild<QFrame*>("studioExportReceipt") && w.findChild<QFrame*>("quickExportCard"), "export card is the only success notification");
    {
      QComboBox choices;
      add_export_metadata_choices(choices);
      std::unique_ptr<QPushButton> saveDefault(export_metadata_default_button(choices));
      require(default_export_metadata_policy()==metadata::MetadataPolicy::None, "fresh metadata default is none");
      for (int i : {1,2,3,0}) {
        choices.setCurrentIndex(i);
        saveDefault->click();
        require(metadata_policy_key(default_export_metadata_policy())==choices.currentData(), "persist each policy");
      }
      auto* menu = w.findChild<QMenu*>("layerNewAdjustmentButtonMenu");
      require(menu && menu->actions().last()->objectName()=="ColorMasterAction", "Color Master at bottom");
      const QImage beforeGrade = qimage_from_document(w.document(), true);
      menu->actions().last()->trigger();
      auto* group = w.document().find_layer(*w.document().active_layer_id());
      require(group && group->kind()==LayerKind::Adjustment && group->children().empty(), "single clip-able adjustment layer");
      auto* inspector = w.findChild<QDockWidget*>("studio.propertiesDock");
      bool changed = false;
      for (auto* spin : inspector->findChildren<QSpinBox*>()) {
        if (spin->accessibleName()!="Temperature") continue;
        spin->setValue(24);
        changed = adjustment_settings_from_layer(*group)->color_lookup.name.starts_with("Patchy.ColorMaster.v1:24,");
      }
      for (auto* spin : inspector->findChildren<QSpinBox*>())
        if (spin->accessibleName()=="Hue") spin->setValue(120);
      const auto graded = qimage_from_document(w.document(), true);
      require(graded.pixelColor(10,10).green() > beforeGrade.pixelColor(10,10).green()+100,
              "pass-through adjustments visibly grade the underlying image");
      require(changed, "temperature field updates backing PSD adjustment");
      w.toggle_active_layer_clipping();
      require(w.document().find_layer(*w.document().active_layer_id())->clipped(),"clip master using layer command");
      const QString colorDoc = dir + "/color-master.psd";
      require(w.save_document_to_path(colorDoc), "save color master PSD");
      auto reopened = psd::DocumentIo::read_file(colorDoc.toStdString());
      require(qimage_from_document(reopened,true).pixelColor(10,10)==graded.pixelColor(10,10), "reopened PSD renders same grade");
      const auto& savedGroup = reopened.layers().back();
      require(savedGroup.kind() == LayerKind::Adjustment && savedGroup.clipped() &&
                  adjustment_settings_from_layer(savedGroup)
                      ->color_lookup.name.starts_with("Patchy.ColorMaster.v1:24,"),
              "PSD round-trip of color master");
    }
    {
      makeDoc(w, 96, "Shape QA");
      LiveShapeParams p;
      p.kind = LiveShapeKind::Rectangle;
      p.left = 10;
      p.top = 10;
      p.right = 80;
      p.bottom = 70;
      w.commit_live_shape(p);
      auto id = *w.document().active_layer_id();
      auto content = [&] { return w.document().find_layer(id)->vector_shape(); };
      require(content(), "create editable rectangle");
      PixelBuffer mask(8, 8, PixelFormat::gray8());
      std::fill(mask.data().begin(), mask.data().end(), std::uint8_t{255});
      mask.row(2)[2] = 0;
      w.canvas_->set_selection_from_coverage(QRect(20, 20, 8, 8), mask);
      QRect region;
      QImage source, coverage;
      std::int64_t session;
      QString error;
      const auto count = w.document().layers().size();
      const QRect square(100,100,100,100);
      require(openai::surrounding_region(square,{400,400},0).size()==QSize(110,110) &&
              openai::surrounding_region(square,{400,400},1).size()==QSize(122,122) &&
              openai::surrounding_region(square,{400,400},2)==QRect(0,0,400,400),
              "medium and large percentages describe additional area, extra large uses the canvas");
      require(openai::surrounding_region({0,0,100,100},{150,150},0)==QRect(0,0,105,105),
              "reported crop clips at document edges");
      require(w.openai_masked_source(&session, &region, &source, &coverage, &error) &&
              region == QRect(20, 20, 8, 8) && coverage.constScanLine(2)[2] == 0 &&
              source.pixelColor(0, 0) == qimage_from_document(w.document(), true).pixelColor(20, 20),
              "masked AI input from visible composite on a vector layer");
      w.document().clear_active_layer();
      require(w.openai_masked_source(&session,&region,&source,&coverage,&error) && w.document().layers().size()==count,
              "no active layer samples composite without changing layer stack");
      w.document().set_active_layer(id);
      bool useComposite = false;
      require(!w.openai_active_layer_region(region, nullptr, nullptr, nullptr, nullptr, &error, &useComposite) &&
              useComposite && w.document().layers().size() == count && content(), "no temporary bitmap in document");
      QTimer confirm;
      QObject::connect(&confirm, &QTimer::timeout, [] {
        if (auto* d = QApplication::activeModalWidget())
          if (auto* b = d->findChild<QPushButton*>("applyFillSampling"); b && b->isEnabled()) b->click();
      });
      QTimer timeout;
      timeout.setSingleShot(true);
      QObject::connect(&timeout, &QTimer::timeout, [] {
        if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) d->reject();
      });
      confirm.start(25);
      timeout.start(8000);
      w.content_aware_fill_selection(true);
      confirm.stop();
      timeout.stop();
      require(content() && w.document().layers().size() == count + 1, "fill shape selection adds only its result");
      w.undo();
      require(w.document().active_layer_id() == id && content(), "undo restores editable shape");
      w.studio_pick_shape_color(id, false, QColor("#ce3860"));
      w.studio_pick_shape_color(id, true, QColor("#235996"));
      require(content()->stroke.enabled && content()->stroke.content.color.blue == 150,
              "pick adds native stroke");
      auto* dock = w.findChild<QDockWidget*>("studio.propertiesDock");
      auto* inspector = dock->findChild<QWidget*>("studioShapeInspector");
      require(inspector && !inspector->isHidden(), "shape shows dedicated inspector");
    for (int i=1;i<=4;++i) require(inspector->findChild<QToolButton*>(QStringLiteral("shapeBoolean%1").arg(i)),
                                   "shape inspector exposes boolean operations");
      inspector->findChild<QDoubleSpinBox*>("studioRadius")->setValue(8);
      require(content()->origination.front().corner_radii[3] == 8, "set live rectangle radii");
      inspector->findChild<QToolButton*>("studioAddFill")->click();
      inspector->findChild<QDoubleSpinBox*>("studioFillOpacity")->setValue(40);
      const auto name = content()->fill.gradient.name;
      require(name.starts_with("Patchy.Fills.v1:") && name.find(",40,1") != std::string::npos,
              "second editable fill");
      inspector->findChild<QToolButton*>("studioAddStroke")->click();
      auto strokeRows=inspector->findChildren<QDoubleSpinBox*>("studioStrokeOpacity");
      require(strokeRows.size()==2,"inspector exposes both stroke paints");
      strokeRows.back()->setValue(55);
      auto* strokeRow=strokeRows.back()->parentWidget();
      auto* eye=strokeRow->findChild<QToolButton*>("paintVisibility");
      eye->click();
      auto strokeName=content()->stroke.content.gradient.name;
      require(strokeName.starts_with("Patchy.Strokes.v1:") && strokeName.find(",55,0")!=std::string::npos,"hide one translucent stroke");
      eye->click();
      strokeName=content()->stroke.content.gradient.name;
      require(strokeName.find(",55,1")!=std::string::npos,"show one translucent stroke");
      QApplication::processEvents();
      require(!strokeRows[0]->parentWidget()->isHidden() && !strokeRows[1]->parentWidget()->isHidden()
              && strokeRows[0]->parentWidget()->geometry().top()!=strokeRows[1]->parentWidget()->geometry().top(),
              "each stroke has its own visible row");
      const auto inspectorCapture=qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
      if (!inspectorCapture.isEmpty()) inspector->grab().save(inspectorCapture+"/shape.png");
      QColor sample;
      const QPoint point(20,20);
      QString sampleError;
      const auto expected=w.canvas_->automatic_selection_source(true,&sampleError).pixelColor(point);
      QTimer::singleShot(40,&w,[&] {
        const auto pos=w.canvas_->widget_position_for_document_point(point);
        QMouseEvent press(QEvent::MouseButtonPress,pos,w.canvas_->mapToGlobal(pos),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(w.canvas_,&press);
        if (auto *dialog = w.findChild<QDialog *>("inspectorPaintPicker")) {
          if (auto *hex = dialog->findChild<QLineEdit *>("patchyColorHtmlEdit"))
            sample = QColor(hex->text());
          dialog->reject();
        }
      });
      w.studio_pick_shape_color(*w.document().active_layer_id(), false);
      require(sample.isValid() && sample.rgb()==expected.rgb(),"sample canvas directly in the shape color picker");
      const auto shapeFile = dir + "/studio-shape.psd";
      require(w.save_document_to_path(shapeFile), "save multilayer fill");
      const auto restored = psd::DocumentIo::read_file(shapeFile.toStdString());
      const auto* shape = restored.layers().back().vector_shape();
      require(shape && shape->fill.gradient.name == name && shape->stroke.enabled && shape->stroke.content.gradient.name == strokeName,
              "PSD restores fill stack and stroke");
      for (int i=1;i<=4;++i) {
        const auto baseCount=w.document().layers().size();
        p.left=40;p.right=89;
        w.current_vector_combine_index_=0;
        w.commit_live_shape(p);
        const auto second=*w.document().active_layer_id();
        w.select_layers_in_layer_list({id,second},second);
        w.refresh_combine_shapes_action_states();
        auto* operation=inspector->findChild<QToolButton*>(QStringLiteral("shapeBoolean%1").arg(i));
        require(operation && operation->isEnabled(),"boolean available for two shape layers");
        operation->click();
        require(w.document().layers().size()==baseCount,"boolean combines selected shape layers");
        w.undo();
        w.undo();
      }
    }
    std::cout << "PASS record, persist, restart, replay on second document, "
                 "PSD/PNG, character dock"
              << std::endl;
  }
};
} // namespace patchy::ui
int main(int argc, char **argv) {
  const bool native = argc > 1 && (qEnvironmentVariableIsSet("PATCHY_TEST_CARD_TIMING") || qEnvironmentVariableIsSet("PATCHY_TEST_NATIVE_UI") || QByteArray(argv[1]) == "--check-native-paints" || QByteArray(argv[1]) == "--check-native-workspace" || QByteArray(argv[1]) == "--check-native-dealer" || QByteArray(argv[1]) == "--check-native-online-music" || QByteArray(argv[1]) == "--check-native-window" || QByteArray(argv[1]) == "--check-export-native");
  qputenv("QT_QPA_PLATFORM", native ? "cocoa" : "offscreen");
  QApplication app(argc, argv);
  if (qEnvironmentVariableIsSet("PATCHY_TEST_PINGFANG_FILE"))
    QFontDatabase::addApplicationFont(qEnvironmentVariable("PATCHY_TEST_PINGFANG_FILE"));
  QTemporaryDir tmp;
  if (!tmp.isValid()) return 1;
  patchy::ui::set_app_settings_root(tmp.path());
  patchy::ui::openai::isolate_key_stores_for_testing(tmp.filePath("test-credentials"));
  patchy::ui::LocalizationManager::instance().set_language(qEnvironmentVariable("PATCHY_TEST_LANGUAGE", QStringLiteral("en")), false);
  try {
    if (argc == 2 && QByteArray(argv[1]) == "--check-camera-presets") {
      using namespace patchy;
      using namespace patchy::ui;
      MainWindow window;
      window.show();
      Document doc(320, 240, PixelFormat::rgba8());
      QTimer::singleShot(0, [] {
        auto* panel = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        auto* menu = panel->findChild<QToolButton*>("exportCameraPreset")->menu();
        auto fields = panel->findChildren<QLineEdit*>(QString(), Qt::FindDirectChildrenOnly);
        QSet<QString> models;
        for (auto* group : menu->findChildren<QMenu*>()) {
          for (auto* item : group->actions()) {
            if (item->menu()) continue;
            item->trigger();
            if (fields[0]->text().isEmpty() || fields[1]->text()!=item->text() ||
                models.contains(item->text())) qFatal("Invalid preset %s",qPrintable(item->text()));
            models.insert(item->text());
          }
        }
        qInfo() << "Camera presets" << models.size();
        if (models.size()<300) qFatal("Missing presets");
        const auto dir = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR");
        for (auto mode : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
          ThemeManager::instance().set_preference(mode,false);
          QApplication::processEvents();
          menu->setActiveAction(menu->actions().at(2));
          if (!dir.isEmpty()) menu->grab().save(dir+(mode==ColorSchemePreference::Light?"/cam-light.png":"/cam-dark.png"));
        }
        panel->reject();
      });
      edit_export_metadata(&window,doc,{320,240},"1 KB");
      return 0;
    }
    if (argc == 3 && QByteArray(argv[1]) == "--read-saved-income") {
      using namespace patchy::ui;
      namespace ledger = patchy::ui::project_ledger;
      set_app_settings_root(QString::fromLocal8Bit(argv[2]));
      std::unique_ptr<QWidget> dashboard(ledger::dashboard(nullptr));
      const auto text = dashboard->findChild<QToolButton*>("welcomeIncomeToday")->text();
      return text.contains(ledger::label("今日收入 ","Today's income ")+ledger::money(5000,"CNY")) &&
             text.contains(ledger::label("本月收入 ","This month ")+ledger::money(7300,"CNY")) ? 0 : 1;
    }
    if(argc==2 && QByteArray(argv[1])=="--check-welcome-stability"){patchy::ui::StudioActionTest::check_welcome_stability(tmp.path());return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-welcome-header"){patchy::ui::StudioActionTest::check_welcome_profiles(true);return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-welcome-profiles"){patchy::ui::StudioActionTest::check_welcome_profiles();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-image-tools-language"){patchy::ui::StudioActionTest::check_image_tools_language();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-workbuddy-renamed-tools") {
      patchy::ui::StudioActionTest::check_workbuddy_renamed_tools(tmp.path());
      return 0;
    }
    if(argc==2 && QByteArray(argv[1])=="--check-ocr-bursts"){patchy::ui::StudioActionTest::check_ocr_bursts();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-redact-icon"){patchy::ui::StudioActionTest::check_redact_icon();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-release-panels"){patchy::ui::StudioActionTest::check_release_panels();return 0;}
    if(argc==3 && QByteArray(argv[1])=="--check-calibrated-amount"){patchy::ui::StudioActionTest::check_calibrated_amount(QString::fromLocal8Bit(argv[2]));return 0;}
    if(argc==3 && QByteArray(argv[1])=="--check-real-psd-dump"){patchy::ui::StudioActionTest::check_real_psd_dump(QString::fromLocal8Bit(argv[2]));return 0;}
    if(argc==3 && QByteArray(argv[1])=="--check-real-psd-align"){patchy::ui::StudioActionTest::check_real_psd_align(QString::fromLocal8Bit(argv[2]));return 0;}
    if(argc==3 && QByteArray(argv[1])=="--check-click-position-align"){patchy::ui::StudioActionTest::check_click_position_alignment(QString::fromLocal8Bit(argv[2]));return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-recorded-smart-object-child-sessions") {
      patchy::ui::StudioActionTest::check_recorded_smart_object_child_sessions();
      return 0;
    }
    if(argc==2 && QByteArray(argv[1])=="--check-smart-edges"){patchy::ui::StudioActionTest::check_smart_edges(tmp.path());return 0;}
#ifdef Q_OS_MACOS
    if (argc == 2 && QByteArray(argv[1]) == "--check-manual-image-naming") {
      patchy::ui::StudioActionTest::check_manual_image_naming(tmp.path());
      return 0;
    }
#endif
    if(argc==2 && QByteArray(argv[1])=="--check-wechat-rename"){patchy::ui::StudioActionTest::check_wechat_rename(tmp.path());return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-misans-transfer"){patchy::ui::StudioActionTest::check_misans_transfer(tmp.path());return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-character-font-weights"){patchy::ui::StudioActionTest::check_character_font_weights();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-picker-and-pin"){patchy::ui::StudioActionTest::check_picker_and_pin();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-pin-crop"){patchy::ui::StudioActionTest::check_local_workspace(tmp.path(),true);return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-perspective-unpack") { patchy::ui::StudioActionTest::check_perspective_unpack(); return 0; }
    if (argc == 2 && QByteArray(argv[1]) == "--check-mixed-font") { patchy::ui::StudioActionTest::check_mixed_font(); return 0; }
    if (argc == 2 && QByteArray(argv[1]) == "--check-faux-bold-replacement") { patchy::ui::StudioActionTest::check_faux_bold_replacement(); return 0; }
    if(argc==2 && QByteArray(argv[1])=="--check-layout-recovery"){patchy::ui::StudioActionTest::check_layout_recovery();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-custom-key"){patchy::ui::StudioActionTest::check_custom_key(tmp.path());return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-hiapi"){patchy::ui::StudioActionTest::check_hiapi();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-image-studio"){patchy::ui::StudioActionTest::check_image_studio();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-image-intent"){patchy::ui::StudioActionTest::check_image_intent();return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-custom-layer-label") {
      patchy::ui::StudioActionTest::check_custom_layer_label();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-timed-assistant") {
      using patchy::ui::TimedAssistantNotice;
      using patchy::ui::require;
      using patchy::ui::timed_assistant_notice_due;
      const auto local = [](QTime time, int offset) {
        return QDateTime(QDate(2026, 12, 3), time, QTimeZone(offset * 3600));
      };
      for (int offset : {-8, 8}) {
        require(timed_assistant_notice_due(local(QTime(4, 0), offset), false) == TimedAssistantNotice::Sleep,
                "sleep notice uses device local time in either time zone");
        require(timed_assistant_notice_due(local(QTime(10, 0), offset), true) == TimedAssistantNotice::Thursday,
                "Thursday notice uses device local time");
        require(timed_assistant_notice_due(local(QTime(10, 0), offset), false) == TimedAssistantNotice::None &&
                timed_assistant_notice_due(local(QTime(10, 1), offset), true) == TimedAssistantNotice::None &&
                timed_assistant_notice_due(local(QTime(10, 0), offset).addDays(1), true) == TimedAssistantNotice::None,
                "English, off-minute and Friday never trigger the Thursday notice");
      }
      std::cout << "PASS timed assistant notices in two time zones" << std::endl;
      return 0;
    }
#ifdef Q_OS_MACOS
    if(argc==2 && QByteArray(argv[1])=="--check-batch-names"){patchy::ui::StudioActionTest::check_batch_names(tmp.path());return 0;}
#endif
    if(argc==2 && QByteArray(argv[1])=="--check-paragraph-insets"){patchy::ui::StudioActionTest::check_paragraph_insets();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-template-archive"){patchy::ui::StudioActionTest::check_template_archive(tmp.path());return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-partial-font"){patchy::ui::StudioActionTest::check_partial_font();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-font-hover"){patchy::ui::StudioActionTest::check_font_hover();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-latest-controls"){patchy::ui::StudioActionTest::check_latest_controls();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-fill-separate-selections"){patchy::ui::StudioActionTest::check_fill_separate_selections();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-selection-brush-delete"){patchy::ui::StudioActionTest::check_selection_brush_and_bitmap_delete();return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-document-tile-presets") {
      patchy::ui::StudioActionTest::check_document_tile_presets();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-filter-and-mask-transfer") {
      patchy::ui::StudioActionTest::check_filter_and_mask_transfer(tmp.path());
      return 0;
    }
    if(argc==2 && QByteArray(argv[1])=="--check-fill-double-click"){patchy::ui::StudioActionTest::check_fill_double_click();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-big-bang-copy-editor"){patchy::ui::StudioActionTest::check_big_bang_copy_editor();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-picker-style-ux"){patchy::ui::StudioActionTest::check_picker_drag_and_layer_styles();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-simsun-mono"){patchy::ui::StudioActionTest::check_simsun_mono(tmp.path());return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-release-editor-fixes") {
      patchy::ui::StudioActionTest::check_release_editor_fixes();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-text-spacing-shortcuts") {
      patchy::ui::StudioActionTest::check_text_spacing_shortcuts();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-oriented-frame") {
      patchy::ui::StudioActionTest::check_oriented_frame();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-group-filters") {
      patchy::ui::StudioActionTest::check_group_filters();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-filter-initial-values") {
      patchy::ui::StudioActionTest::check_filter_initial_values();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-recorded-layer-style-actions") {
      patchy::ui::StudioActionTest::check_recorded_layer_style_actions();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-recorded-layer-moves") {
      patchy::ui::StudioActionTest::check_recorded_layer_moves();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-recorded-convert-to-smart-object") {
      patchy::ui::StudioActionTest::check_recorded_convert_to_smart_object();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-group-style-shortcut") {
      patchy::ui::StudioActionTest::check_group_style_shortcut();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-styled-text-move-preview") {
      patchy::ui::StudioActionTest::check_styled_text_move_preview();
      return 0;
    }
    if(argc==2 && QByteArray(argv[1])=="--check-review-alignment"){patchy::ui::StudioActionTest::check_review_alignment();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-center-reenedit-append"){patchy::ui::StudioActionTest::check_center_reenedit_append();return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-alignment-multiline-ime") {
      patchy::ui::StudioActionTest::check_alignment_multiline_ime();
      return 0;
    }
    if(argc==2 && QByteArray(argv[1])=="--check-alignment-roundtrip-diag"){patchy::ui::StudioActionTest::check_alignment_roundtrip_diag();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-multi-layer-alignment"){patchy::ui::StudioActionTest::check_multi_layer_alignment_session();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-psd-text-alignment"){patchy::ui::StudioActionTest::check_psd_text_alignment_session();return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-scaled-point-text-reopen-anchor") {
      patchy::ui::StudioActionTest::check_scaled_point_text_reopen_anchor();
      return 0;
    }
    if(argc==2 && QByteArray(argv[1])=="--check-organizer-reply"){patchy::ui::StudioActionTest::check_image_intent(true);return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-mixed-digits"){patchy::ui::StudioActionTest::check_mixed_digits();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-focus-tools"){patchy::ui::StudioActionTest::check_focus_tools(tmp.path());return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-local-edit-history"){patchy::ui::StudioActionTest::check_local_edit_history(tmp.path());return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-music-title"){patchy::ui::StudioActionTest::check_music_title();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-release-workspace-features"){patchy::ui::StudioActionTest::check_release_workspace_features();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-action-row-edits"){patchy::ui::StudioActionTest::check_action_row_edits();return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-font-associations") {
      patchy::ui::StudioActionTest::check_font_association_preferences();
      return 0;
    }
    if ((argc == 2 || argc == 3) && QByteArray(argv[1]) == "--check-feathered-mask") {
      patchy::ui::StudioActionTest::check_feathered_mask(argc == 3 ? QString::fromLocal8Bit(argv[2]) : QString());
      return 0;
    }
    if(argc==2 && QByteArray(argv[1])=="--check-panel-footers"){patchy::ui::StudioActionTest::check_panel_footers();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-visual-workspace"){patchy::ui::StudioActionTest::check_visual_workspace();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-one-step-phrases"){patchy::ui::StudioActionTest::check_one_step_and_phrases();return 0;}
    if(argc==2 && QByteArray(argv[1])=="--check-assistant-themes"){patchy::ui::StudioActionTest::check_assistant_themes();return 0;}
    if (argc == 3 && QByteArray(argv[1]) == "--check-bill-fonts") {
      using namespace patchy::ui;
      const QDir fonts(QCoreApplication::applicationDirPath()+"/fonts/patchy-pro");
      for (const auto& file : fonts.entryList({"*.otf"}))
        if (QFontDatabase::addApplicationFont(fonts.filePath(file)) < 0) return 2;
      QFile manifest(QString::fromLocal8Bit(argv[2]));
      if (!manifest.open(QIODevice::ReadOnly)) return 2;
      const auto cases = QJsonDocument::fromJson(manifest.readAll()).array();
      int matched=0, expectedDisplay=0, foundDisplay=0;
      for (const auto& entry : cases) {
        const auto row=entry.toObject(); const auto box=row["box"].toArray();
        const QImage pixels(row["path"].toString());
        if (pixels.isNull() || box.size()!=4) return 2;
        patchy::ocr::Line line;
        line.text=row["text"].toString().toStdString();
        line.box={box[0].toDouble(),box[1].toDouble(),box[2].toDouble(),box[3].toDouble()};
        const auto result=match_bigbang_face({},line,pixels,{{"system","iOS"},{"app",row["app"]}});
        const bool display=result.family.endsWith("+display");
        matched += row["display"].toBool() ? display : result.family.endsWith("+text");
        expectedDisplay += row["display"].toBool();
        foundDisplay += display;
      }
      std::cout << "Matched " << matched << "/" << cases.size() << ", Display expected " << expectedDisplay
                << ", selected " << foundDisplay << std::endl;
      return cases.isEmpty() ? 1 : 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-native-online-music") {patchy::ui::check_native_online_music();return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-native-dealer") {patchy::ui::check_native_dealer(tmp.path());return 0;}
    if (argc == 3 && QByteArray(argv[1]) == "--check-layer-display") {
      patchy::ui::StudioActionTest::check_layer_display(QFileInfo(QString::fromLocal8Bit(argv[2])).absoluteFilePath());
      return 0;
    }
    if (argc == 3 && QByteArray(argv[1]) == "--check-tab-name") {
      patchy::ui::StudioActionTest::check_tab_image_name(tmp.path(), QFileInfo(QString::fromLocal8Bit(argv[2])).absoluteFilePath());
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-rename-reset") {
      using namespace patchy::ui;
      QWidget owner;
      owner.show();
      for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
        ThemeManager::instance().set_preference(scheme, false);
        bool restored = false;
        int attempts = 0;
        QTimer::singleShot(0, &owner, [&] {
          auto* dialog = owner.findChild<QDialog*>("patchyRenameFileDialog");
          if (!dialog) return;
          auto* field = dialog->findChild<QLineEdit*>("renameFileNameEdit");
          auto* reset = dialog->findChild<QAction*>("renameFileResetNameAction");
          if (field && reset && reset->isEnabled() && field->text() == "suggested") {
            reset->trigger();
            restored = field->text() == "original.suffix" && field->selectedText() == field->text() &&
                       !reset->isEnabled() && attempts == 0;
            field->setText("typed");
            reset->trigger();
            restored = restored && field->text() == "original.suffix";
          }
          if (const auto out = qEnvironmentVariable("PATCHY_STUDIO_RENDER_DIR"); !out.isEmpty()) {
            field->setText("Manual name");
            dialog->grab().save(out + (scheme == ColorSchemePreference::Light ? "/rename-light.png" : "/rename-dark.png"));
            reset->trigger();
          }
          dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        });
        const bool renamed = request_file_rename(&owner, tmp.filePath("original.suffix.pdf"), [&](const QString&) {
          ++attempts;
          return QString{};
        }, {}, {}, QStringLiteral("suggested"));
        require(restored && attempts == 0 && !renamed, "reset restores the original stem without renaming");
      }
      std::cout << "PASS file rename can restore the original name in light and dark themes" << std::endl;
      return 0;
    }
    if (argc == 3 && QByteArray(argv[1]) == "--check-name-dialog") {
      using namespace patchy::ui;
      QWidget owner;
      owner.show();
      const QRect anchor(40, 108, 120, 28);
      QTimer probe;
      QString renamed;
      bool started = false;
      bool anchored = false;
      QObject::connect(&probe, &QTimer::timeout, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        if (!started) {
          anchored = (dialog->frameGeometry().topLeft() - QPoint(anchor.left(), anchor.bottom() + 1)).manhattanLength() <= 3;
          dialog->findChild<QPushButton*>("nameFromImage")->click();
          started = true;
        } else if (dialog->findChild<QLineEdit*>("renameFileNameEdit")->text().startsWith("支付成功_充电_")) {
          dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        }
      });
      probe.start(100);
      QTimer::singleShot(15000, &owner, [] { if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) dialog->reject(); });
      const QImage image(QString::fromLocal8Bit(argv[2]));
      const bool accepted = request_file_rename(&owner, tmp.filePath("fixture.psd"), [&](const QString& path) {
        renamed = QFileInfo(path).fileName(); return QString{};
      }, anchor, [image] { return image; });
      std::cout << "anchored=" << anchored << " result=" << renamed.toStdString() << std::endl;
      return accepted && anchored && renamed.endsWith(".psd") ? 0 : 1;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-design-controls") {
      patchy::ui::StudioActionTest::check_design_controls(); return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-many-page-tabs") {
      patchy::ui::StudioActionTest::check_many_page_tabs(); return 0;
    }
    if (argc == 3 && QByteArray(argv[1]) == "--check-station-drops") {
      patchy::ui::StudioActionTest::check_station_drops(QString::fromLocal8Bit(argv[2])); return 0;
    }
    if (argc == 3 && QByteArray(argv[1]) == "--check-station-actions") {
      patchy::ui::StudioActionTest::check_station_actions(QString::fromLocal8Bit(argv[2])); return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-metal-preview") {
      patchy::ui::StudioActionTest::check_metal_preview(); return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-export-destination") {
      patchy::ui::StudioActionTest::check_export_destination(tmp.path()); return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-pdf-copy") {
      patchy::ui::StudioActionTest::check_pdf_copy(tmp.path()); return 0;
    }
    if (argc == 2 && (QByteArray(argv[1]) == "--check-design-workflow" || QByteArray(argv[1]) == "--check-auto-layout")) {
      patchy::ui::StudioActionTest::check_layout_date_anchor();
      patchy::ui::StudioActionTest::check_layout_arrows(false);
      patchy::ui::StudioActionTest::check_layout_arrows(true);
      patchy::ui::StudioActionTest::check_design_workflow(tmp.path(), QByteArray(argv[1]) == "--check-auto-layout");
      return 0;
    }
    if (argc == 2 && (QByteArray(argv[1]) == "--check-inspector-paints" || QByteArray(argv[1]) == "--check-native-paints")) {patchy::ui::StudioActionTest::check_inspector_paints(tmp.path());return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-record-compose") { patchy::ui::StudioActionTest::check_composition(); return 0; }
    if (argc == 2 && QByteArray(argv[1]) == "--check-account-delete") {
      patchy::ui::StudioActionTest::check_account_delete(); return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-named-accounts") { patchy::ui::StudioActionTest::check_named_accounts(tmp.path()); return 0; }
    if (argc == 2 && QByteArray(argv[1]) == "--check-unconfigured-card") {
      patchy::ui::StudioActionTest::check_unconfigured_card(tmp.path());
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-dispatch") {
      patchy::ui::StudioActionTest::check_dispatch(tmp.path());
      return 0;
    }
    if (argc == 3 && QByteArray(argv[1]) == "--time-export") {patchy::ui::StudioActionTest::time_export(tmp.path(),QString::fromLocal8Bit(argv[2]));return 0;}
    if (argc == 3 && QByteArray(argv[1]) == "--check-export-native") { patchy::ui::StudioActionTest::check_export_card(tmp.path(),QString::fromLocal8Bit(argv[2])); return 0; }
    if (argc == 2 && QByteArray(argv[1]) == "--check-selection-tasks") {patchy::ui::StudioActionTest::check_selection_tasks(tmp.path());return 0;}
    if (argc == 2 && QByteArray(argv[1]) == "--check-panel-rail") {
      patchy::ui::StudioActionTest::check_panel_rail();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-tab-memory") { patchy::ui::StudioActionTest::check_tab_memory();return 0; }
    if (argc == 2 && QByteArray(argv[1]) == "--check-studio-preview") { patchy::ui::StudioActionTest::check_studio_preview();return 0; }
    if (argc == 2 && QByteArray(argv[1]) == "--check-startup-layers") {
      patchy::ui::StudioActionTest::check_startup_layers();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-studio-release") {
      patchy::ui::StudioActionTest::check_studio_release();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-compact-home") {
      patchy::ui::StudioActionTest::check_compact_home();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-yahei") {
      patchy::ui::StudioActionTest::check_yahei();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-bitmap-scale-hint") {
      patchy::ui::StudioActionTest::check_bitmap_scale_hint();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-action-gestures") {
      patchy::ui::StudioActionTest::check_action_gestures();
      patchy::ui::StudioActionTest::check_composition();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-tile-ai") {
      patchy::ui::StudioActionTest::check_tile_ai();
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-external-ai") {
      patchy::ui::StudioActionTest::check_external_ai(tmp.path());
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-quick-export-settings") {
      patchy::ui::StudioActionTest::check_quick_export_settings(tmp.path());
      return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--check-export-card") {patchy::ui::StudioActionTest::check_export_card(tmp.path());return 0;}
    if (argc == 2 && (QByteArray(argv[1]) == "--check-local-workspace" || QByteArray(argv[1]) == "--check-native-workspace")) { patchy::ui::StudioActionTest::check_local_workspace(tmp.path()); return 0; }
    if (argc == 2 && QByteArray(argv[1]) == "--check-result-masks") { patchy::ui::StudioActionTest::check_result_masks(tmp.path());return 0; }
    if (argc == 2 && QByteArray(argv[1]) == "--check-review") { patchy::ui::StudioActionTest::check_review(tmp.path()); return 0; }
    if (argc == 3 && QByteArray(argv[1]) == "--image-name") {
      const auto stem = patchy::ui::suggested_image_stem(QImage(QString::fromLocal8Bit(argv[2])));
      std::cout << stem.toStdString() << std::endl;
      return stem.isEmpty() ? 1 : 0;
    }
    if (argc == 3 && QByteArray(argv[1]) == "--check-scratch") {
      using namespace patchy::ui;
      const QString base = QString::fromLocal8Bit(argv[2]);
      QTemporaryDir external(QDir(base).filePath("patchy-test-XXXXXX"));
      if (!external.isValid()) return 1;
      app_settings().setValue(kScratchPath, external.path());
      if (scratch_directory() != external.path()) return 2;
      RecoveryInstanceFolder recovery(RecoveryInstanceFolder::recovery_root());
      if (!recovery.ensure_created() || !recovery.directory_string().startsWith(external.path() + "/Patchy-AutoRecover/")) return 3;
      QTemporaryDir encoded(QDir(scratch_directory()).filePath("patchy-encode-XXXXXX"));
      QFile sample(encoded.filePath("sample.png"));
      if (!sample.open(QIODevice::WriteOnly) || sample.write("test") != 4) return 4;
      app_settings().setValue(kScratchPath, external.path() + "/missing");
      if (scratch_directory() != QDir::tempPath()) return 5;
      std::cout << "PASS scratch and recovery storage, disconnected-path fallback" << std::endl;
      return 0;
    }
    if (native) patchy::ui::verify_native_studio_window(tmp.path());
    else patchy::ui::StudioActionTest::run(tmp.path());
  } catch (const std::exception &e) {
    std::cerr << e.what() << std::endl;
    return 1;
  }
}
