#pragma once
#include "ui/assistant_image_plan.hpp"
#include <QImage>
#include <QRegion>
#include <QJsonArray>
#include <QJsonObject>
#include <functional>
class QWidget;
class QAction;
class QDateTime;
class QFrame;
namespace patchy { class Document; }
namespace patchy::ui {
void set_canvas_comparison_source(QWidget* canvas, const Document& opened, std::function<const Document*()> current);
struct AssistantLayerPreview {
  QJsonObject details;
  QImage image;
};
struct AssistantCanvas {
  std::function<QJsonArray()> fields;
  std::function<QImage()> image;
  std::function<qint64()> revision;
  std::function<QString(const QJsonArray&)> apply;
  std::function<void()> undo;
  std::function<void(const QJsonArray&)> mark;
  std::function<QList<AssistantLayerPreview>(bool)> layers;
  std::function<int(const QJsonArray&)> rename;
  std::function<QJsonObject()> milestoneContext;
  std::function<QImage(bool baselineOnly)> milestoneImage;
  std::function<bool(const QJsonObject&)> importOrder;
  std::function<bool(const AssistantImagePlan&, const QList<QImage>&, bool)> stageImage;
  std::function<QRegion()> photoRegion;
  std::function<QImage(const QRegion&)> photoSelection;
  std::function<void(QWidget*, int)> openAccounts;
};
QAction* ai_settings_changed();
QWidget* make_ai_settings_page(QWidget* parent, bool chatOnly = false);
void install_canvas_assistant(QWidget* canvas, AssistantCanvas access);
enum class TimedAssistantNotice { None, Sleep, Thursday };
TimedAssistantNotice timed_assistant_notice_due(const QDateTime& localTime, bool chinese);
void install_assistant_time_notices(QWidget* window);
QFrame* create_assistant_milestone_notice(QWidget* parent, const QString& text, const QString& receipt, const QString& model = {});
}
