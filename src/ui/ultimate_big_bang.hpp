#pragma once
#include "ocr/ocr_engine.hpp"
#include "ui/ocr_text_layers.hpp"
#include "core/document.hpp"
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <functional>

namespace patchy::ui {
class CanvasWidget;
#ifdef Q_OS_MACOS
using StationScan = std::function<ocr::Result(const QImage&, QString*, QJsonArray&)>;
StationScan quick_recognizer(QWidget* owner);
#endif
enum class BigBangView { Edit, Overlay, Original };
BigBangView bigbang_view(const Document&);
void set_bigbang_view(Document&,BigBangView);
void merge_bigbang_paper(Document&,const QImage& patch,QPoint origin);
OcrLayerStyle match_bigbang_face(OcrLayerStyle style,const ocr::Line&,const QImage&,const QJsonObject&);
ocr::Result bigbang_text_runs(const ocr::Line&,const OcrLayerStyle&,const QImage&);
QString bigbang_date(const QString& text);
const QRegularExpression& bigbang_runs();
QRect bigbang_avatar(const QImage&);
using RecognizedFieldEdit = std::function<bool(const ocr::Line&, const QImage&, const QJsonObject&)>;
QJsonArray assistant_recognized_fields(CanvasWidget*);
bool pick_assistant_field(CanvasWidget*, const QString& key);
bool press_bigbang_field(CanvasWidget* canvas, QPointF position, bool edit = true);
struct FieldReview {
  std::function<QJsonObject(int,const QJsonObject&)> preview;
  std::function<void(std::function<void(QJsonArray)>)> pick;
  std::function<void(bool)> boxes;
  QStringList labels;
  QStringList alignments;
  QString device, page, system;
  bool limited{};
  std::function<void(int,bool)> highlight;
  std::function<bool(int,const QJsonObject&)> apply;
};
using ReviewReady = std::function<void(FieldReview)>;
void scan_editable_fields(CanvasWidget* canvas,QImage image,const QString& path,RecognizedFieldEdit edit,
                          std::function<void(QString)> status,std::function<void(QRect)> avatar,ReviewReady ready={},std::function<void(int)> toggle={});
void sync_bigbang_dates(Document&,LayerId,const std::function<bool(Layer&,const QString&)>& replace);
#ifdef Q_OS_MACOS
ocr::Result mac_ocr_fields(const QImage& image,QString* error);
#endif
}
