#pragma once
#include "ui/hotkey_sets.hpp"
#include <QAction>
#include <QFileInfo>
#include <QSet>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QXmlStreamReader>

namespace patchy::ui {
struct PhotoshopKeys {
  HotkeyOverrideMap bindings;
  QStringList skipped, matched;
  bool valid{};
};

inline QString kys_label(QString label) {
  label = label.section('\t',0,0).section('=',-1).toCaseFolded();
  for (const auto ch : QStringLiteral("&.… _")) label.remove(ch);
  return label;
}

inline QKeySequence kys_sequence(QString text) {
  QString modifiers;
  while (text.indexOf('+')>0) {
    const auto part=text.section('+',0,0).trimmed().toLower();
    text=text.mid(text.indexOf('+')+1);
    if (part=="cmd" || part=="command") modifiers+="Ctrl+";
    else if (part=="ctrl" || part=="control") {
#ifdef Q_OS_MACOS
      modifiers+="Meta+";
#else
      modifiers+="Ctrl+";
#endif
    } else if(part=="shift") modifiers+="Shift+";
    else if(part=="opt" || part=="option" || part=="alt") modifiers+="Alt+";
    else return {};
  }
  text=text.trimmed();
  if(text.isEmpty()) return {};
  auto key=QKeySequence::fromString(modifiers+text,QKeySequence::PortableText);
  if(key.count()!=1 || key[0].key()==Qt::Key_unknown) return {};
  return key;
}

inline PhotoshopKeys read_photoshop_keys(const QByteArray& bytes,const std::vector<HotkeyCommand>& commands) {
  PhotoshopKeys result;
  QXmlStreamReader xml(bytes);
  QHash<QString,QString> names;
  QSet<QString> ids;
  for(const auto& cmd:commands) {
    ids.insert(cmd.id);
    if(!cmd.action) continue;
    const auto name=kys_label(cmd.action->text());
    names[name]=names.contains(name)?QString():cmd.id;
  }
  const QHash<QString,QString> aliases={
    {"undo","edit.undo"},{"redo","edit.redo"},{"copy","edit.copy"},{"cut","edit.cut"},{"paste","edit.paste"},
    {"new","file.new"},{"open","file.open"},{"close","file.close"},{"save","file.save"},{"saveas","file.save_as"},
    {"layerviacopy","layer.via_copy"},{"layerviacut","layer.via_cut"},{"levels","image.levels"},
    {"curves","image.curves"},{"all","select.all"},{"deselect","select.deselect"},{"inverse","select.inverse"},
    {"zoomin","view.zoom_in"},{"zoomout","view.zoom_out"},{"movetool","tools.move"},{"brushtool","tools.brush"},
    {"rectangularmarqueetool","tools.marquee"},{"lassotool","tools.lasso"},{"erasertool","tools.eraser"},
    {"horizontaltypetool","tools.type"},{"handtool","tools.hand"},{"eyedroppertool","tools.eyedropper"},
    {"croptool","tools.crop"},{"zoomtool","tools.zoom"},{"switchforegroundandbackgroundcolors","color.swap"},
    {"撤销","edit.undo"},{"通过拷贝的图层","layer.via_copy"},{"移动工具","tools.move"},{"画笔工具","tools.brush"}};
  QSet<QKeySequence> assigned;
  if(!xml.readNextStartElement() || xml.name()!=u"photoshop-keyboard-shortcuts") return {};
  while(xml.readNextStartElement()) {
    const bool tool=xml.name()==u"tool";
    if(!tool && xml.name()!=u"command") {xml.skipCurrentElement();continue;}
    const auto name=xml.attributes().value("name").toString();
    auto label=kys_label(name);
    const auto id=aliases.value(label,names.value(label));
    QStringList keys;
    if(tool) keys<<xml.readElementText();
    else while(xml.readNextStartElement()) {
      if(xml.name()==u"shortcut") keys<<xml.readElementText();
      else xml.skipCurrentElement();
    }
    if(name.isEmpty() || id.isEmpty() || !ids.contains(id) || keys.isEmpty()) {result.skipped<<name;continue;}
    for(const auto& raw:keys) {
      const auto seq=kys_sequence(raw.trimmed());
      if(seq.isEmpty() || assigned.contains(seq)) {result.skipped<<name+"  "+raw;continue;}
      assigned.insert(seq);
      result.bindings[id]<<seq;
      result.matched<<name+" → "+id+"  "+seq.toString(QKeySequence::NativeText);
    }
  }
  while(!xml.atEnd()) xml.readNext();
  result.valid=!xml.hasError();
  return result;
}

inline bool import_photoshop_keys(QWidget* owner, HotkeyRegistry& registry,bool zh, const QString& droppedPath = {}) {
  const QString title=zh?"导入 Photoshop 快捷键":"Import Photoshop Shortcuts";
  const bool interactive = droppedPath.isEmpty();
  const auto path=interactive ? QFileDialog::getOpenFileName(owner,title,hotkey_file_folder(),"Photoshop (*.kys *.KYS)") : droppedPath;
  if(path.isEmpty()) return false;
  QFile file(path);
  PhotoshopKeys plan;
  if(file.open(QIODevice::ReadOnly) && file.size()<=8*1024*1024)
    plan=read_photoshop_keys(file.readAll(),registry.commands());
  if(!plan.valid || plan.bindings.isEmpty()) {
    if (interactive) QMessageBox::warning(owner,title,zh?"文件无效或没有可匹配的快捷键。":"Invalid file or no supported shortcuts.");
    return false;
  }
  auto bindings=registry.overrides();
  for(auto it=plan.bindings.cbegin(); it!=plan.bindings.cend(); ++it) bindings[it.key()]=it.value();
  if (interactive) {
    const auto resolved=resolve_hotkey_assignments(registry.commands(),bindings);
    QStringList conflicts;
    for(const auto& conflict:resolved.suppressions)
      conflicts<<conflict.sequence.toString(QKeySequence::NativeText)+"  "+conflict.id+" → "+conflict.winner_id;
    QMessageBox review(QMessageBox::Question,title,
      QString(zh?"匹配 %1 项，跳过 %2 项，冲突 %3 项。\n保留未涉及的快捷键，另存并启用新方案？":
                 "%1 matched, %2 skipped, %3 conflicts. Keep other bindings and activate a new profile?")
      .arg(plan.matched.size()).arg(plan.skipped.size()).arg(conflicts.size()),
      QMessageBox::Ok|QMessageBox::Cancel,owner);
    review.setDetailedText(plan.matched.join('\n')+(zh?"\n跳过\n":"\nSkipped\n")+plan.skipped.join('\n')+
                           (zh?"\n冲突（原命令 → 生效命令）\n":"\nConflicts (loser → winner)\n")+conflicts.join('\n'));
    if(review.exec()!=QMessageBox::Ok) return false;
  }
  auto users=load_user_hotkey_sets(registry.commands());
  resolve_hotkey_profile(registry,users);
  int num=1;
  for(const auto& user:users) num=std::max(num,user.id.mid(5).toInt()+1);
  const auto id=QStringLiteral("user-%1").arg(num);
  const auto style=builtin_set_tool_modifier_style(QStringLiteral("photoshop"));
  users.push_back({id,QStringLiteral("Photoshop · %1 (%2)").arg(QFileInfo(path).completeBaseName()).arg(num),bindings,style,"photoshop"});
  store_user_hotkey_sets(users,id);
  set_active_tool_modifier_style(style);
  registry.apply_overrides(bindings);
  remember_hotkey_file_folder(path);
  return true;
}
}
