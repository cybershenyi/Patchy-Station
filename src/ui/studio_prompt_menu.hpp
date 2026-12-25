#include <QLabel>
#pragma once
#include <QTextDocumentFragment>
#include "ui/app_settings.hpp"
#include <QDialogButtonBox>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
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

inline QStringList prompt_library() {
  auto settings = app_settings();
  if (settings.contains("studio/promptLibrary"))
    return settings.value("studio/promptLibrary").toStringList();
  auto items = settings.value("studio/customPrompts").toStringList();
  items << "保持原图构图和比例，仅修改选区内容。"
        << "匹配周围光影、色调和纹理，边缘自然融合。"
        << "保留人物五官和自然皮肤质感。";
  items.removeDuplicates();
  return items;
}

inline void save_prompt_library(QStringList items) {
  for (auto& item : items) item = item.trimmed();
  items.removeAll(QString());
  items.removeDuplicates();
  app_settings().setValue("studio/promptLibrary", items);
}

inline void manage_prompt_library(QWidget* parent) {
  QDialog dialog(parent);
  dialog.setWindowTitle("常用提示词");
  dialog.resize(480, 336);
  auto* layout = new QVBoxLayout(&dialog);
  auto* list = new QListWidget(&dialog);
  list->setWordWrap(false);
  list->setDragDropMode(QAbstractItemView::InternalMove);
  list->setDefaultDropAction(Qt::MoveAction);
  list->setTextElideMode(Qt::ElideRight);
  list->setSpacing(3);
  const auto pinned=app_settings().value("studio/promptPin").toString();
  for(const auto& text:prompt_library()){
    auto* item=new QListWidgetItem(text.simplified().left(72),list);
    item->setData(Qt::UserRole,text);
    item->setCheckState(text==pinned?Qt::Checked:Qt::Unchecked);
  }
  layout->insertWidget(0,new QLabel("勾选置顶 · 拖动排序 · 双击编辑",&dialog));
  QObject::connect(list,&QListWidget::itemChanged,list,[list](QListWidgetItem* chosen){
    if(chosen->checkState()==Qt::Checked)for(int i=0;i<list->count();++i)if(list->item(i)!=chosen)list->item(i)->setCheckState(Qt::Unchecked);
  });
  layout->addWidget(list);
  auto* bar = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
  layout->addWidget(bar);
  auto* add = bar->addButton(QObject::tr("Add"), QDialogButtonBox::ActionRole);
  auto* edit = bar->addButton(QObject::tr("Edit…"), QDialogButtonBox::ActionRole);
  auto* remove = bar->addButton(QObject::tr("Delete"), QDialogButtonBox::ActionRole);
  auto update = [=](int row) {
    edit->setEnabled(row >= 0);
    remove->setEnabled(row >= 0);
  };
  QObject::connect(list, &QListWidget::currentRowChanged, &dialog, update);
  list->setCurrentRow(0);
  update(list->currentRow());
  auto change = [=](QListWidgetItem* item) {
    const auto text = QInputDialog::getMultiLineText(list, "常用提示词", QObject::tr("Prompt"),
                                                     item ? item->data(Qt::UserRole).toString() : QString()).trimmed();
    if (text.isEmpty()) return;
    if (item) {item->setText(text.simplified().left(72));item->setData(Qt::UserRole,text);}
    else {
      list->insertItem(0,text.simplified().left(72));list->item(0)->setData(Qt::UserRole,text);list->item(0)->setCheckState(Qt::Unchecked);
      list->setCurrentRow(0);
    }
  };
  QObject::connect(add, &QPushButton::clicked, &dialog, [=] { change(nullptr); });
  QObject::connect(edit, &QPushButton::clicked, &dialog, [=] { change(list->currentItem()); });
  QObject::connect(list, &QListWidget::itemDoubleClicked, &dialog, change);
  QObject::connect(remove, &QPushButton::clicked, &dialog, [=] { delete list->takeItem(list->currentRow()); });
  QObject::connect(bar, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(bar, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  QStringList items;
  QString pin;
  for(int i=0;i<list->count();++i){
    items << list->item(i)->data(Qt::UserRole).toString();
    if(list->item(i)->checkState()==Qt::Checked)pin=items.last();
  }
  app_settings().setValue("studio/promptPin",pin);
  save_prompt_library(items);
}

inline void install_prompt_menu(QPlainTextEdit* edit) {
  edit->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(edit, &QWidget::customContextMenuRequested, edit, [edit](QPoint pos) {
    auto* menu = edit->createStandardContextMenu();
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->addSeparator();
    auto* phrases = menu->addMenu("常用提示词");
    auto entries=prompt_library();
    const auto pin=app_settings().value("studio/promptPin").toString();
    if(entries.removeOne(pin))entries.prepend(pin);
    for (const auto& text : entries) {
      if(!phrases->isEmpty())phrases->addSeparator();
      auto* action = phrases->addAction(text.simplified().left(48).replace("&", "&&"));
      QObject::connect(action, &QAction::triggered, edit, [=] { edit->insertPlainText(text); });
    }
    menu->addAction("常用提示词 · " + QObject::tr("Manage…"), edit, [=] { manage_prompt_library(edit); });
    menu->addAction("添加常用提示词…", edit, [=] {
      auto cursor = edit->textCursor();
      auto text = QInputDialog::getMultiLineText(edit, "添加常用提示词", "提示词",
          cursor.hasSelection() ? cursor.selection().toPlainText() : edit->toPlainText()).trimmed();
      if (text.isEmpty()) return;
      auto list = prompt_library();
      list.prepend(text);
      save_prompt_library(list);
    });
    menu->popup(edit->viewport()->mapToGlobal(pos));
  });
}
}  // namespace patchy::ui
