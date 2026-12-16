#pragma once
class QMimeData;
#include <QColor>
#include <QEvent>
#include <QIcon>
#include <QImage>
#include <QObject>
#include <QToolButton>
#include <functional>
#include <optional>

class QLabel;
class QTimer;
namespace patchy::ui {
class ReferenceSampleEvent final : public QEvent {
public:
  static Type event_type() {
    static const auto type = static_cast<Type>(registerEventType());
    return type;
  }
  explicit ReferenceSampleEvent(std::optional<QColor> value, bool finish = false) : QEvent(event_type()), color(value), finished(finish) { ignore(); }
  std::optional<QColor> color;
  bool finished;
};
class ReferenceSampleFilter final : public QObject {
public:
  std::function<bool(std::optional<QColor>)> receive;
protected:
  bool eventFilter(QObject*, QEvent* event) override {
    if (event->type()!=ReferenceSampleEvent::event_type()) return false;
    if (!receive(static_cast<ReferenceSampleEvent*>(event)->color)) return false;
    event->accept();
    return true;
  }
};
class PinReferenceButton final : public QToolButton {
public:
  explicit PinReferenceButton(QWidget* parent);
  std::function<void(const QImage&,const QString&)> open_project;
  std::function<bool(QDropEvent*)> open_files;
  bool route_external_image(QWidget* receiver,QDropEvent* event);
  std::function<bool(std::optional<QColor>,bool)> sample;
protected:
  bool eventFilter(QObject*, QEvent*) override;
  void paintEvent(QPaintEvent*) override;
  void enterEvent(QEnterEvent*) override;
  void leaveEvent(QEvent*) override;
  void hideEvent(QHideEvent*) override;
  void dragLeaveEvent(QDragLeaveEvent*) override;
  void dragEnterEvent(QDragEnterEvent*) override;
  void dropEvent(QDropEvent*) override;
private:
  QLabel* target_{};
  QTimer* dismiss_{};
  void show_target();
  bool pinMime(const QMimeData* mime);
  void pin(QImage,QString);
};
} // namespace patchy::ui
