#pragma once
#include "core/layer.hpp"
#include <QEvent>
#include <QImage>
#include <QListWidget>
#include <QPointer>
#include <QSet>
#include <functional>
#include <optional>

class QPropertyAnimation;
class QTabWidget;
class QLabel;
class QToolButton;
namespace patchy::ui {
class CanvasWidget;
inline constexpr auto kOneStepDocumentSessionMimeType = "application/x-patchy-onestep-document-session";
QRect home_rect_with_project_sidebar(const QTabWidget& tabs);
inline QEvent::Type one_step_transfer_event() {
  static const auto type = static_cast<QEvent::Type>(QEvent::registerEventType());
  return type;
}

class OneStepPanel final : public QListWidget {
public:
  struct Project { qint64 id; qint64 revision; QString title; bool active; qint64 parent_id{}; bool psb{}; };
  explicit OneStepPanel(QTabWidget* tabs);
  std::function<QList<Project>()> projects;
  std::function<QImage(qint64)> thumbnail;
  std::function<bool(qint64, const std::vector<LayerId>&, qint64)> transfer;
  std::function<void(qint64)> activate;
  std::function<void(qint64, QRect)> rename;
  std::function<std::optional<qint64>(CanvasWidget*)> source_id;
  std::function<std::vector<LayerId>()> selection;
  std::function<void()> request_close;
  std::function<void(qint64)> close_document;
  void set_open(bool open);
protected:
  void resizeEvent(QResizeEvent*) override;
  void changeEvent(QEvent*) override;
  void paintEvent(QPaintEvent*) override;
  bool handle_pointer_event(QObject*, QEvent*);
  void mousePressEvent(QMouseEvent*) override;
  void mouseDoubleClickEvent(QMouseEvent*) override;
  void mouseMoveEvent(QMouseEvent*) override;
  void mouseReleaseEvent(QMouseEvent*) override;
  void dragEnterEvent(QDragEnterEvent*) override;
  void dragMoveEvent(QDragMoveEvent*) override;
  void dropEvent(QDropEvent*) override;
private:
  void sync();
  void set_position(bool animate);
  bool accept_drag(QDropEvent*, bool drop);
  void request_document_close(qint64 id);
  QWidget* grip_{};
  int extent_{};
  std::function<void()> update_inset_;
  QToolButton* close_button_{};
  QLabel* title_{};
  void layoutSidebarControls();
  void set_thumbnail_mode(int mode,bool user);
  QTabWidget* tabs_;
  QPropertyAnimation* slide_;
  QPropertyAnimation* width_slide_;
  QList<qint64> order_;
  QList<qint64> order_before_drag_;
  QSet<qint64> excluded_;
  QPoint press_;
  std::optional<qint64> pressed_;
  std::optional<qint64> middle_pressed_;
  bool reordering_{};
  bool open_{};
};
} // namespace patchy::ui
