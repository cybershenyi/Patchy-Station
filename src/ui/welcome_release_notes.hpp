#pragma once
#include <QFrame>
#include <functional>

class QBoxLayout;
namespace patchy::ui {
QString bilingual_release_body(const QString& version);

class WelcomeReleaseNotes final : public QFrame {
 public:
  explicit WelcomeReleaseNotes(QWidget* parent);
  void retranslate();
 protected:
  void resizeEvent(QResizeEvent* event) override;
 private:
  void build_content();
  QWidget* content_ = nullptr;
  bool chinese_content_ = false;
  QBoxLayout* lead_ = nullptr;
  std::function<void()> update_text_;
};
}
