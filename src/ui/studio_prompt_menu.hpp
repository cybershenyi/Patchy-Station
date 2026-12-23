#pragma once
#include <QTextDocumentFragment>
#include "ui/app_settings.hpp"
#include <QInputDialog>
#include <QMenu>
#include <QMimeData>
#include <QPlainTextEdit>

namespace patchy::ui {
inline QString prompt_from_layer_name(const QString& text) {
  static const QStringList prefixes{"GPT","豆包","千问","中转","Grok","Gemini","FLUX","混元","OpenAI","ChatGPT",
      "Seedream","Qwen","Hunyuan","MiniMax","DeepSeek","Claude","GLM","Kimi","MiMo","百度","Relay"};
  const auto dash = text.indexOf('-');
  if (dash <= 0 || !prefixes.contains(text.left(dash).trimmed(), Qt::CaseInsensitive)) return text;
  auto start=dash+1;
  while (start<text.size() && (text[start]==' ' || text[start]=='\t')) ++start;
  return text.mid(start).trimmed().isEmpty() ? text : text.mid(start);
}

inline void install_prompt_menu(QPlainTextEdit* edit) {
  edit->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(edit, &QWidget::customContextMenuRequested, edit, [edit](QPoint pos) {
    auto* menu = edit->createStandardContextMenu();
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->addSeparator();
    auto* phrases = menu->addMenu("常用提示词");
    auto saved = app_settings().value("studio/customPrompts").toStringList();
    auto add = [=](const QString& text) {
      auto* action = phrases->addAction(text.simplified().left(48));
      QObject::connect(action, &QAction::triggered, edit, [=] { edit->insertPlainText(text); });
    };
    for (const auto& text : saved) add(text);
    if (!saved.empty()) phrases->addSeparator();
    add("保持原图构图和比例，仅修改选区内容。");
    add("匹配周围光影、色调和纹理，边缘自然融合。");
    add("保留人物五官和自然皮肤质感。");
    menu->addAction("添加常用提示词…", edit, [=] {
      auto cursor = edit->textCursor();
      auto text = QInputDialog::getMultiLineText(edit, "添加常用提示词", "提示词",
          cursor.hasSelection() ? cursor.selection().toPlainText() : edit->toPlainText()).trimmed();
      if (text.isEmpty()) return;
      auto list = app_settings().value("studio/customPrompts").toStringList();
      list.removeAll(text);
      list.prepend(text);
      app_settings().setValue("studio/customPrompts", list);
    });
    if (!saved.empty()) {
      auto* remove = menu->addMenu("移除常用提示词");
      for (const auto& text : saved) {
        remove->addAction(text.simplified().left(48), edit, [=] {
          auto list = app_settings().value("studio/customPrompts").toStringList();
          list.removeAll(text);
          app_settings().setValue("studio/customPrompts", list);
        });
      }
    }
    menu->popup(edit->viewport()->mapToGlobal(pos));
  });
}
}  // namespace patchy::ui
