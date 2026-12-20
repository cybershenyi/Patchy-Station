#pragma once

#include "test_harness.hpp"
#include "ui/app_settings.hpp"
#include "ui/canvas_assistant.hpp"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QScreen>
#include <QScrollBar>
#include <QTest>
#include <QTextCursor>
#include <QWheelEvent>
#include <memory>
#include <utility>

namespace patchy::test::assistant_composer {

struct Fixture {
  QWidget canvas;
  QPushButton* launch{};
  QWidget* composer{};
  QPlainTextEdit* input{};
  QPushButton* send{};
  QDialog* dialog{};

  Fixture() {
    auto settings = patchy::ui::app_settings();
    const auto key = QStringLiteral("assistant/canvasExpanded");
    const auto original = settings.value(key);
    const auto restore = qScopeGuard([&] {
      if (original.isValid()) settings.setValue(key, original);
      else settings.remove(key);
    });
    settings.setValue(key, false);

    canvas.resize(550, 380);
    canvas.move(canvas.screen()->availableGeometry().topLeft() + QPoint(42, 42));
    patchy::ui::AssistantCanvas access;
    access.fields = [] { return QJsonArray{}; };
    access.image = [] { return QImage{}; };
    access.revision = [] { return qint64(-1); };
    access.stageImage = [](const patchy::ui::AssistantImagePlan&, const QList<QImage>&, bool) { return false; };
    patchy::ui::install_canvas_assistant(&canvas, std::move(access));
    launch = canvas.findChild<QPushButton*>(QStringLiteral("canvasAssistantLaunch"));
    composer = canvas.findChild<QWidget*>(QStringLiteral("assistantComposer"));
    dialog = canvas.findChild<QDialog*>(QStringLiteral("canvasAssistantPanel"));
    CHECK(launch && composer && dialog);
    CHECK(launch->text() == QStringLiteral("✦  AI"));
    CHECK(launch->accessibleName() == QStringLiteral("AI"));
    CHECK(dialog->windowTitle() == QStringLiteral("Patchy Station   |   AI"));
    input = composer->findChild<QPlainTextEdit*>();
    send = composer->findChild<QPushButton*>(QStringLiteral("canvasAssistantSend"));
    CHECK(input && send);
    canvas.show();
    launch->click();
    QTest::qWait(35);  // Let the queued measurement see the shown viewport's final width.
    CHECK(composer->isVisible());
    CHECK(canvas.focusWidget() == input);
  }

  void checkControlsFit() const {
    CHECK(send->isVisible());
    CHECK(composer->rect().contains(send->geometry()));
    CHECK(!send->geometry().intersects(input->geometry()));
    CHECK(canvas.rect().contains(composer->geometry()));
    CHECK(canvas.screen()->availableGeometry().contains(
        QRect(composer->mapToGlobal(QPoint()), composer->size())));
    CHECK(input->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff);
    CHECK(!input->verticalScrollBar()->isVisible());
  }
};

struct ResizeCounter final : QObject {
  int count{};
  bool eventFilter(QObject*, QEvent* event) override {
    if (event->type() == QEvent::Resize) ++count;
    return false;
  }
};

inline void wraps_coalesces_and_shrinks() {
  Fixture fixture;
  auto* input = fixture.input;
  const int singleLine = input->height();
  ResizeCounter resizes;
  fixture.composer->installEventFilter(&resizes);
  for (int i = 0; i < 512; ++i) {
    QKeyEvent key(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
    QApplication::sendEvent(input, &key);
  }
  CHECK(input->height() == singleLine);
  CHECK(resizes.count == 0);  // No geometry update inside the keystroke stack.
  QTest::qWait(35);
  CHECK(input->toPlainText().size() == 512);
  CHECK(input->height() > singleLine);
  CHECK(resizes.count == 1);
  CHECK(fixture.canvas.focusWidget() == input);
  auto* dialogInput = fixture.dialog->findChild<QPlainTextEdit*>();
  CHECK(dialogInput && dialogInput->toPlainText().isEmpty());  // No hidden mirror during typing.
  fixture.checkControlsFit();

  auto cursor = input->textCursor();
  cursor.setPosition(3, QTextCursor::KeepAnchor);
  input->setTextCursor(cursor);
  QTest::keyClick(input, Qt::Key_Backspace);
  QTest::qWait(35);
  CHECK(input->toPlainText() == QStringLiteral("aaa"));
  CHECK(input->height() == singleLine);
  CHECK(fixture.canvas.focusWidget() == input);
  fixture.checkControlsFit();
}

inline void long_paste_stays_editable_in_a_short_canvas() {
  Fixture fixture;
  auto* input = fixture.input;
  auto* clipboard = QApplication::clipboard();
  auto previous = std::make_unique<QMimeData>();
  if (const auto* mime = clipboard->mimeData()) {
    for (const auto& format : mime->formats()) previous->setData(format, mime->data(format));
  }
  const auto restore = qScopeGuard([&] { clipboard->setMimeData(previous.release()); });
  const auto prompt = QStringLiteral("A long line with mixed wrapping and 中文输入.\n").repeated(2400);
  clipboard->setText(prompt);
  input->paste();
  QTest::qWait(35);
  const int tallHeight = input->height();
  CHECK(input->toPlainText() == prompt);
  CHECK(input->verticalScrollBar()->maximum() > 0);

  fixture.canvas.resize(550, 148);
  QTest::qWait(35);
  CHECK(input->height() < tallHeight);
  fixture.checkControlsFit();
  input->moveCursor(QTextCursor::Start);
  QTest::keyClick(input, Qt::Key_PageDown);
  CHECK(input->verticalScrollBar()->value() > 0);
  input->moveCursor(QTextCursor::Start);
  CHECK(input->verticalScrollBar()->value() == 0);
  const QPoint point = input->viewport()->rect().center();
  QWheelEvent wheel(point, input->viewport()->mapToGlobal(point), {}, QPoint(0, -120),
                    Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate, false);
  QApplication::sendEvent(input->viewport(), &wheel);
  CHECK(input->verticalScrollBar()->value() > 0);
  input->moveCursor(QTextCursor::End);
  ResizeCounter resizes;
  fixture.composer->installEventFilter(&resizes);
  QTest::keyClick(input, Qt::Key_X);
  QTest::qWait(35);
  CHECK(input->toPlainText() == prompt + QStringLiteral("x"));
  CHECK(resizes.count == 0);
  CHECK(input->cursorRect().intersects(input->viewport()->rect()));
  fixture.checkControlsFit();
}

inline void ime_newline_and_send_keep_the_draft() {
  Fixture fixture;
  auto* input = fixture.input;
  const int singleLine = input->height();
  const auto placeholder = input->placeholderText();
  const auto text = QStringLiteral("中文输入测试").repeated(22);
  QInputMethodEvent preedit(text, {});
  QApplication::sendEvent(input, &preedit);
  QTest::qWait(35);
  CHECK(input->toPlainText().isEmpty());
  CHECK(input->placeholderText().isEmpty());
  CHECK(input->height() > singleLine);
  QInputMethodEvent cancel;
  QApplication::sendEvent(input, &cancel);
  QTest::qWait(35);
  CHECK(input->height() == singleLine);
  CHECK(input->placeholderText() == placeholder);

  QApplication::sendEvent(input, &preedit);
  QInputMethodEvent commit;
  commit.setCommitString(text);
  QApplication::sendEvent(input, &commit);
  QTest::keyClick(input, Qt::Key_Return);
  CHECK(input->toPlainText() == text + u'\n');
  CHECK(!fixture.dialog->isVisible());

  // This mode exits submit before any request because our fake canvas has no active document.
  auto* task = fixture.dialog->findChild<QComboBox*>(QStringLiteral("assistantTaskMode"));
  CHECK(task && task->count() > 3);
  task->setCurrentIndex(3);
  QTest::keyClick(input, Qt::Key_Return, Qt::ControlModifier);  // Before the queued update fires.
  CHECK(fixture.dialog->isVisible());
  auto* dialogInput = fixture.dialog->findChild<QPlainTextEdit*>();
  CHECK(dialogInput && dialogInput->toPlainText() == text + u'\n');
  CHECK(input->toPlainText() == dialogInput->toPlainText());
}

}  // namespace patchy::test::assistant_composer
