#include "core/layer_tree.hpp"
#include "ui/studio_dock_columns.hpp"
#include "ui/studio_workspace_backup.hpp"
#include "ui/startup_layout_guard.hpp"
#include <QSaveFile>
#include <QDropEvent>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QTreeWidgetItemIterator>
#include "psd/psd_document_io.hpp"
#include "ui/app_settings.hpp"
#include "ui/canvas_widget.hpp"
#include "ui/dialog_utils.hpp"
#include "ui/hotkey_sets.hpp"
#include "ui/image_document_io.hpp"
#include "ui/localization.hpp"
#include "ui/main_window.hpp"
#include "ui/main_window_shared.hpp"
#include "ui/new_layer_dialog.hpp"
#include "ui/web_export.hpp"
#include "ui/theme_qss.hpp"
#include <QBoxLayout>
#include <QCheckBox>
#include <QButtonGroup>
#include <QLineEdit>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeySequenceEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>

namespace patchy::ui {
#ifdef Q_OS_MACOS
void install_title_language_button(QWidget *);
#endif
namespace {
QString caption(const char *en, const char *zh) {
  return QString::fromUtf8(
      LocalizationManager::instance().current_language() == "zh_CN" ? zh : en);
}
auto actionColors() {
  return QList<QPair<QString,QString>>{
        {caption("None","无"),{}}, {caption("Red","红色"),"#e54848"}, {caption("Orange","橙色"),"#f59636"},
        {caption("Yellow","黄色"),"#ecd951"}, {caption("Green","绿色"),"#5aae68"},
        {caption("Blue","蓝色"),"#469beb"}, {caption("Violet","紫色"),"#a575cf"},
        {caption("Gray","灰色"),"#909090"}};
}
QIcon swatchIcon(const QString& hex, const QPalette& palette) {
  QPixmap pix(16,16);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.setPen(palette.color(QPalette::Text));
  if (!hex.isEmpty()) p.setBrush(QColor(hex));
  p.drawRect(2,2,11,11);
  return QIcon(pix);
}
class ActionNameDelegate final : public QStyledItemDelegate {
 public:
  using QStyledItemDelegate::QStyledItemDelegate;
  std::function<void(const QModelIndex&,QString)> rename;
  void setModelData(QWidget* editor,QAbstractItemModel*,const QModelIndex& index) const override {
    if (auto* field=qobject_cast<QLineEdit*>(editor)) rename(index,field->text().trimmed());
  }
};
constexpr int groupType = QTreeWidgetItem::UserType + 1;
bool is_action(const QTreeWidgetItem* item) {
  return item && item->type() != groupType && (!item->parent() || item->parent()->type() == groupType);
}

bool can_resume(const QTreeWidgetItem* item) {
  const auto* action = item ? item->parent() : nullptr;
  return is_action(action) && item == action->child(action->childCount() - 1);
}

class ActionTree final : public QTreeWidget {
public:
  using QTreeWidget::QTreeWidget;
  QList<QTreeWidgetItem*> actions() {
    QList<QTreeWidgetItem*> result;
    for (QTreeWidgetItemIterator it(this); *it; ++it)
      if (is_action(*it)) result.append(*it);
    return result;
  }
  QTreeWidgetItem* named(const QString& name) {
    for (auto* action : actions()) if (action->text(0) == name) return action;
    return nullptr;
  }
  void saveGroups() {
    QVariantMap groups;
    for (int i = 0; i < topLevelItemCount(); ++i) {
      auto* group = topLevelItem(i);
      if (group->type() != groupType) continue;
      QStringList names;
      for (int j = 0; j < group->childCount(); ++j) names.append(group->child(j)->text(0));
      groups.insert(group->text(0), names);
    }
    app_settings().setValue("customActions/groups", groups);
  }
  void moveActions(QTreeWidgetItem* group, const QList<QTreeWidgetItem*>& selection) {
    for (auto* item : selection) {
      if (!is_action(item) || item->parent() == group) continue;
      if (auto* parent = item->parent()) parent->removeChild(item);
      else takeTopLevelItem(indexOfTopLevelItem(item));
      group->addChild(item);
      item->setSelected(true);
    }
    group->setExpanded(true);
    saveGroups();
  }
  void restoreGroups() {
    const auto groups = app_settings().value("customActions/groups").toMap();
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
      auto* group = new QTreeWidgetItem(this, {it.key()}, groupType);
      group->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
      for (const auto& name : it.value().toStringList()) {
        if (auto* action = named(name); action && !action->parent())
          group->addChild(takeTopLevelItem(indexOfTopLevelItem(action)));
      }
      group->setExpanded(true);
    }
  }
protected:
  void dropEvent(QDropEvent* event) override {
    auto* group = itemAt(event->position().toPoint());
    if (event->source() != this || !group || group->type() != groupType) { event->ignore(); return; }
    moveActions(group, selectedItems());
    event->setDropAction(Qt::CopyAction);
    event->accept();
  }
  void startDrag(Qt::DropActions) override {
    // A copy drag keeps Qt from removing source rows after our explicit reparenting.
    QTreeWidget::startDrag(Qt::CopyAction);
  }
};
class ActionColorDelegate final : public QStyledItemDelegate {
public:
  using QStyledItemDelegate::QStyledItemDelegate;
  void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    QStyledItemDelegate::paint(painter, option, index);
    const auto* tree = static_cast<const ActionTree*>(parent());
    if (!is_action(tree->itemFromIndex(index))) return;
    painter->save();
    const QColor color = index.data(Qt::UserRole).value<QColor>();
    painter->setPen(option.palette.color(option.state.testFlag(QStyle::State_Selected)
                                           ? QPalette::HighlightedText : QPalette::Text));
    painter->setBrush(color.isValid() ? QBrush(color) : QBrush(Qt::NoBrush));
    const QPoint center = option.rect.center();
    painter->drawRect(QRect(center.x()-4, center.y()-4, 9, 9));
    painter->restore();
  }
};
// The same field list drives recording and replay. Per-document availability
// flags and DDS source geometry belong to the target document, not the action.
template <typename Options, typename Visitor>
void visit_save_choices(Options &options, Visitor visit) {
  visit("metadata_policy", options.metadata_policy);
  visit("jpeg_quality", options.jpeg_quality);
  visit("jpeg_progressive", options.jpeg_progressive);
  visit("jpeg_optimize", options.jpeg_optimize);
  visit("jpeg_exif_thumbnail", options.jpeg_exif_thumbnail);
  visit("jpeg_exif_thumbnail_without_metadata",
        options.jpeg_exif_thumbnail_without_metadata);
  visit("bmp_encoding", options.bmp_encoding);
  visit("bmp_palette_mode", options.bmp_palette_mode);
  visit("bmp_palette_path", options.bmp_palette_path);
  visit("ico_resample", options.ico_resample);
  visit("cur_hotspot_x", options.cur_hotspot_x);
  visit("cur_hotspot_y", options.cur_hotspot_y);
  visit("cur_preserve_layer_hotspots", options.cur_preserve_layer_hotspots);
  visit("pdf_lossless", options.pdf_lossless);
  visit("pdf_jpeg_quality", options.pdf_jpeg_quality);
  visit("pdf_keep_original_images", options.pdf_keep_original_images);
  visit("pdf_searchable_text", options.pdf_searchable_text);
  visit("pdf_pages", options.pdf_pages);
  visit("pdf_include_ungrouped_layers", options.pdf_include_ungrouped_layers);
  visit("pdf_include_hidden_groups", options.pdf_include_hidden_groups);
  visit("pdf_editable_layers", options.pdf_editable_layers);
  visit("pdf_missing_fonts_as_images", options.pdf_missing_fonts_as_images);
  visit("export_scale", options.export_scale);
  visit("export_trim_transparent", options.export_trim_transparent);
  visit("export_width", options.export_width);
  visit("export_height", options.export_height);
  visit("export_fill_transparent", options.export_fill_transparent);
  visit("export_background_color", options.export_background_color);
  visit("export_cmyk", options.export_cmyk);
  visit("export_black_ink_only", options.export_black_ink_only);
  visit("export_color_explicit", options.export_color_explicit);
  visit("psd_cmyk_proof", options.psd_cmyk_proof);
  visit("bake_unsupported_blend_modes", options.bake_unsupported_blend_modes);
  visit("webp_quality", options.webp_quality);
  visit("webp_lossless", options.webp_lossless);
  visit("webp_animate", options.webp_animate);
  visit("animation_frame_delay_ms", options.animation_frame_delay_ms);
  visit("webp_loop_count", options.webp_loop_count);
  visit("gif_animate", options.gif_animate);
  visit("gif_frame_delay_cs", options.gif_frame_delay_cs);
  visit("palette_colors", options.palette_colors);
  visit("palette_dither", options.palette_dither);
  visit("palette_dither_amount", options.palette_dither_amount);
  visit("png_palette", options.png_palette);
  visit("jxr_quality", options.jxr_quality);
  visit("jxr_lossless", options.jxr_lossless);
  visit("jxl_quality", options.jxl_quality);
  visit("jxl_lossless", options.jxl_lossless);
  visit("jxl_effort", options.jxl_effort);
  visit("avif_quality", options.avif_quality);
  visit("avif_lossless", options.avif_lossless);
  visit("avif_speed", options.avif_speed);
  visit("jxl_animate", options.jxl_animate);
  visit("jxl_loop_count", options.jxl_loop_count);
  visit("apng_animate", options.apng_animate);
  visit("apng_loop_count", options.apng_loop_count);
  visit("rttex_encoding", options.rttex_encoding);
  visit("rttex_jpeg_quality", options.rttex_jpeg_quality);
  visit("rttex_power_of_two", options.rttex_power_of_two);
  visit("rttex_force_square", options.rttex_force_square);
  visit("rttex_force_alpha", options.rttex_force_alpha);
  visit("rttex_compress", options.rttex_compress);
  visit("dds_compression", options.dds_compression);
  visit("dds_mipmaps", options.dds_mipmaps);
}

QVariantMap save_choices(const ImageSaveOptions &options) {
  QVariantMap fields;
  visit_save_choices(options, [&](const char *key, const auto &value) {
    if constexpr (std::is_enum_v<std::decay_t<decltype(value)>>)
      fields.insert(key, int(value));
    else
      fields.insert(key, QVariant::fromValue(value));
  });
  QVariantList sizes;
  for (int size : options.ico_sizes)
    sizes.append(size);
  fields.insert("ico_sizes", sizes);
  if (options.tiff_layers)
    fields.insert("tiff_layers", *options.tiff_layers);
  return fields;
}

ImageSaveOptions restore_save_choices(const QVariantMap &fields) {
  ImageSaveOptions options;
  visit_save_choices(options, [&](const char *key, auto &value) {
    const auto it = fields.constFind(key);
    if (it == fields.cend())
      return;
    using T = std::decay_t<decltype(value)>;
    if constexpr (std::is_enum_v<T>)
      value = static_cast<T>(it->toInt());
    else
      value = it->template value<T>();
  });
  if (fields.contains("tiff_layers"))
    options.tiff_layers = fields.value("tiff_layers").toBool();
  if (fields.contains("ico_sizes")) {
    options.ico_sizes.clear();
    for (const auto &size : fields.value("ico_sizes").toList())
      options.ico_sizes.push_back(size.toInt());
  }
  return options;
}
QVariantMap action_layer_reference(const Layer& layer) {
  return {{"id", QVariant::fromValue<qulonglong>(layer.id())},
          {"name", QString::fromStdString(layer.name())}};
}

std::optional<LayerId> resolve_action_layer(const Document& document, const QVariantMap& reference) {
  const auto id = static_cast<LayerId>(reference.value("id").toULongLong());
  const auto name = reference.value("name").toString().toStdString();
  if (const auto* original = document.find_layer(id); original && original->name() == name) {
    return id;
  }
  std::vector<LayerId> matches;
  const auto visit = [&](auto&& self, const std::vector<Layer>& layers) -> void {
    for (const auto& layer : layers) {
      if (layer.name() == name) matches.push_back(layer.id());
      self(self, layer.children());
    }
  };
  visit(visit, document.layers());
  return matches.size() == 1 ? std::optional(matches.front()) : std::nullopt;
}

QString step_title(const QVariantMap &step) {
  const auto kind = step.value("kind").toString();
  if (kind == "command")
    return step.value("label", step.value("id")).toString();
  if (kind == "marquee") {
    const auto label = step.value("ellipse").toBool() ? caption("Ellipse", "椭圆选区") : caption("Rectangle", "矩形选区");
    return label + QString(" (%1, %2) %3 × %4").arg(step.value("x").toInt()).arg(step.value("y").toInt())
                      .arg(step.value("width").toInt()).arg(step.value("height").toInt());
  }
  if (kind == "translateLayers")
    return caption("Move", "移动") + QString(" Δx %1, Δy %2 px").arg(step.value("dx").toInt()).arg(step.value("dy").toInt());
  if (kind == "alignLayers") {
    const QStringList labels{caption("Align left", "左对齐"), caption("Center horizontally", "水平居中对齐"),
                             caption("Align right", "右对齐"), caption("Align top", "顶对齐"),
                             caption("Center vertically", "垂直居中对齐"), caption("Align bottom", "底对齐")};
    return labels.value(step.value("edge").toInt()) + (step.value("canvas").toBool() ? caption(" (canvas)", "（画布）") : QString());
  }
  if (kind == "layerEffectsExpanded")
    return step.value("expanded").toBool() ? caption("Expand layer styles", "展开图层样式") : caption("Collapse layer styles", "收起图层样式");
  if (kind == "smartFiltersExpanded")
    return step.value("expanded").toBool() ? caption("Expand Smart Filters", "展开智能滤镜") : caption("Collapse Smart Filters", "收起智能滤镜");
  if (kind == "selectLayers") return caption("Select layers", "选择图层");
  if (kind == "moveLayer") {
    return step.value("direction").toInt() > 0 ? caption("Move layer up", "上移图层")
                                              : caption("Move layer down", "下移图层");
  }
  if (kind == "moveLayerToEnd") {
    return step.value("front").toBool() ? caption("Bring to front", "置顶图层")
                                        : caption("Send to back", "置底图层");
  }
  if (kind == "moveLayerOutOfFolder") return caption("Move layer out of folder", "移出编组");
  if (kind == "moveLayerByDrop") return caption("Reorder layers", "拖拽调整图层顺序");
  if (kind == "smartObjectOpen") return MainWindow::tr("Edit Smart Object Contents");
  if (kind == "smartObjectCrop") return MainWindow::tr("Crop");
  if (kind == "smartObjectCanvasSize") return MainWindow::tr("Canvas size");
  if (kind == "smartObjectSave") return caption("Save Smart Object Contents", "保存智能对象内容");
  if (kind == "smartObjectClose")
    return step.value("save").toBool() ? caption("Save and Close Smart Object Contents", "保存并关闭智能对象内容")
                                      : caption("Close Smart Object Contents Without Saving", "关闭智能对象内容（不保存）");
  if (kind == "convertToSmartObject") return MainWindow::tr("Convert to Smart Object");
  if (kind == "smartFilterAppend")
    return step.value("label", MainWindow::tr("Add Smart Filters")).toString();
  if (kind == "smartFilterStackVisibility")
    return step.value("enabled").toBool() ? MainWindow::tr("Show Smart Filters") : MainWindow::tr("Hide Smart Filters");
  if (kind == "smartFilterVisibility")
    return step.value("enabled").toBool() ? MainWindow::tr("Show Smart Filter") : MainWindow::tr("Hide Smart Filter");
  if (kind == "smartFilterReorder") return MainWindow::tr("Reorder Smart Filters");
  if (kind == "solid")
    return caption("Solid color layer", "纯色填充图层");
  if (kind == "editText")
    return caption("Edit text layer", "编辑文本图层");
  if (kind == "command")
    return caption("Command", "命令");
  if (kind == "text")
    return caption("Create text layer", "添加文本图层");
  if (kind == "style")
    return caption("Apply layer style", "应用图层样式");
  if (kind == "setLayerStylesVisible")
    return step.value("enabled").toBool() ? MainWindow::tr("Show Layer Styles") : MainWindow::tr("Hide Layer Styles");
  if (kind == "setLayerStyleGlobalLight") return caption("Set global light", "设置全局光");
  if (kind == "setLayerStyleOptions") return caption("Set layer style options", "设置图层样式选项");
  const auto effect = [&] { return layer_effect_display_name(static_cast<LayerStyleEffect>(step.value("effect").toInt())); };
  if (kind == "addLayerEffect") return caption("Add %1", "添加%1").arg(effect());
  if (kind == "editLayerEffect") return caption("Edit %1", "编辑%1").arg(effect());
  if (kind == "deleteLayerEffect") return MainWindow::tr("Delete %1").arg(effect());
  if (kind == "reorderLayerEffect") return caption("Reorder %1", "调整%1顺序").arg(effect());
  if (kind == "setLayerEffectEnabled")
    return (step.value("enabled").toBool() ? MainWindow::tr("Show %1") : MainWindow::tr("Hide %1")).arg(effect());
  if (kind == "group")
    return caption("Group selected layers", "将选中图层编组");
  if (kind == "fill")
    return caption("Fill", "填充");
  if (kind == "save")
    return caption("Save", "保存");
  if (kind == "export" || kind == "web")
    return caption("Export", "导出");
  return caption("Add layer", "添加图层");
}
} // namespace
void MainWindow::create_action_panel() {
  auto *dock = new QDockWidget(caption("Actions", "动作"), this);
  dock->setObjectName("customActionsDock");
  auto *body = new QWidget(dock);
  auto *column = new QVBoxLayout(body);
  column->setContentsMargins(4, 3, 4, 3);
  column->setSpacing(2);
  auto* tree = new ActionTree(body);
  action_tree_ = tree;
  tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
  tree->setDragDropMode(QAbstractItemView::DragDrop);
  tree->setContextMenuPolicy(Qt::CustomContextMenu);
  action_tree_->setObjectName("studioActionList");
  action_tree_->setIndentation(12);
  action_tree_->setExpandsOnDoubleClick(false);
  action_tree_->setColumnCount(3);
  tree->setTreePosition(0);
  tree->header()->setMinimumSectionSize(12);
  tree->header()->moveSection(2, 0);
  tree->header()->setSectionResizeMode(2, QHeaderView::Fixed);
  tree->setColumnWidth(2, 17);
  tree->setItemDelegateForColumn(2, new ActionColorDelegate(tree));
  action_tree_->header()->setStretchLastSection(false);
  action_tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  action_tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
  action_tree_->setHeaderHidden(true);
  column->addWidget(action_tree_);
  auto *row = new QHBoxLayout;
  column->addLayout(row);
  row->addStretch();
  auto button = [&](const QString& glyph) {
    auto* b = new QPushButton(glyph, body);
    b->setFlat(true);
    set_themed_style(*b, QStringLiteral(
        "QPushButton { background:transparent; border:1px solid transparent; color:@text_primary; }"
        "QPushButton:hover:enabled { background:@button_hover_bg; }"
        "QPushButton:pressed:enabled { border-color:@accent; }"
        "QPushButton:disabled { color:@text_disabled; }"));
    b->setFixedSize(28, 24);
    row->addWidget(b);
    return b;
  };
  auto* record = button(QStringLiteral("●"));
  auto* stop = button(QStringLiteral("■"));
  auto* play = button(QStringLiteral("▶"));
  auto* options = button(QStringLiteral("⋯"));
  options->setObjectName("actionOptionsButton");
  auto* groupButton = button({});
  groupButton->setIcon(style()->standardIcon(QStyle::SP_DirIcon));
  groupButton->setObjectName("actionCreateGroupButton");
  auto* backup = button(QStringLiteral("⚙"));
  backup->setObjectName("studioWorkspaceSettings");
  auto* backupMenu = new QMenu(backup);
  auto* exportWorkspace = backupMenu->addAction(QString());
  auto* importWorkspace = backupMenu->addAction(QString());
  connect(backup, &QPushButton::clicked, this, [backup,backupMenu] {
    backupMenu->popup(backup->mapToGlobal(QPoint(0, backup->height())));
  });
  auto* remove = button({});
  remove->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
  auto refreshRecord = [tree, record] {
    const auto text = can_resume(tree->currentItem()) ? caption("Continue recording", "继续录制")
                                                      : caption("Record", "录制");
    record->setToolTip(text);
    record->setAccessibleName(text);
  };
  connect(tree, &QTreeWidget::currentItemChanged, this, refreshRecord);
  auto translateButtons = [=] {
    const auto label = [](QPushButton* b, const QString& text) {
      b->setToolTip(text);
      b->setAccessibleName(text);
    };
    label(groupButton, caption("Create group", "创建分组"));
    refreshRecord();
    label(stop, caption("Stop", "停止"));
    label(play, caption("Play", "播放"));
    label(options, caption("Options", "选项"));
    label(backup, caption("Workspace settings", "工作区设置"));
    exportWorkspace->setText(caption("Export workspace backup…", "导出工作区备份…"));
    importWorkspace->setText(caption("Restore workspace backup…", "恢复工作区备份…"));
    label(remove, caption("Delete", "删除"));
  };
  translateButtons();
  record->setObjectName("actionRecordButton");
  stop->setObjectName("actionStopButton");
  play->setObjectName("actionPlayButton");
  remove->setObjectName("actionDeleteButton");
  stop->setEnabled(false);
  recorded_actions_ = app_settings().value("customActions/library").toMap();
  if (!app_settings().value("studio/atnGroup1").toBool()) {
    const QString name = QStringLiteral("新建白图层");
    if (!recorded_actions_.contains(name)) {
      recorded_actions_.insert(name,
                               QVariantList{QVariantMap{{"kind", "layer"}}});
      app_settings().setValue("customActions/library", recorded_actions_);
    }
    app_settings().setValue("studio/atnGroup1", true);
  }
  for (auto it = recorded_actions_.cbegin(); it != recorded_actions_.cend();
       ++it) {
    auto *item = new QTreeWidgetItem(action_tree_, {it.key()});
    for (const auto &step : it.value().toList())
      new QTreeWidgetItem(item, {step_title(step.toMap())});
  }
  auto recording_ui = [=](bool active) {
    record->setEnabled(!active);
    stop->setEnabled(active);
    play->setEnabled(true);
    remove->setEnabled(!active);
    options->setEnabled(!active);
    backup->setEnabled(!active);
  };
  connect(record, &QPushButton::clicked, this, [=, this] {
    if (!has_active_document()) {
      show_status_error(tr("No document"));
      return;
    }
    auto* current = action_tree_->currentItem();
    if (can_resume(current)) {
      recording_name_ = current->parent()->text(0);
      recording_ui(true);
      return;
    }
    bool ok = false;
    auto name = QInputDialog::getText(this, dock->windowTitle(),
                                      caption("Action name", "动作名称"),
                                      QLineEdit::Normal, {}, &ok)
                    .trimmed();
    if (!ok || name.isEmpty())
      return;
    if (recorded_actions_.contains(name)) {
      show_status_error(caption("Name already exists", "动作名称已存在"));
      return;
    }
    recording_name_ = name;
    recorded_actions_.insert(name, QVariantList{});
    action_tree_->setCurrentItem(new QTreeWidgetItem(action_tree_, {name}));
    recording_ui(true);
  });
  connect(stop, &QPushButton::clicked, this, [=, this] {
    finish_active_text_editor();
    recording_name_.clear();
    recording_ui(false);
    refreshRecord();
  });
  auto selected = [this]() {
    auto *item = action_tree_->currentItem();
    return is_action(item) ? item : item && is_action(item->parent()) ? item->parent() : nullptr;
  };
  connect(remove, &QPushButton::clicked, this, [=, this] {
    auto *item = selected();
    if (!item ||
        QMessageBox::question(this, dock->windowTitle(),
                              caption("Delete this action?",
                                      "删除这个动作？")) != QMessageBox::Yes)
      return;
    const auto id = "recorded." + item->text(0);
    if (const auto *cmd = hotkey_registry_.find_command(id)) {
      auto action = cmd->action;
      hotkey_registry_.unregister_command(id);
      if (action)
        action->deleteLater();
    }
    auto overrides = hotkey_registry_.overrides();
    overrides.remove(id);
    hotkey_registry_.apply_overrides(overrides);
    auto colors = app_settings().value("customActions/colors").toMap();
    colors.remove(item->text(0));
    app_settings().setValue("customActions/colors", colors);
    recorded_actions_.remove(item->text(0));
    delete item;
    tree->saveGroups();
    app_settings().setValue("customActions/library", recorded_actions_);
  });
  connect(play, &QPushButton::clicked, this, [=, this] {
    if (!selected() || selected()->text(0) == recording_name_ || !has_active_document() || playing_action_)
      return;
    finish_active_text_editor();
    const auto steps = recorded_actions_.value(selected()->text(0)).toList();
    auto expected_session_id = session().session_id;
    try {
      for (qsizetype i = 0; i < steps.size(); ++i) {
        const auto step = steps[i].toMap();
        const auto kind = step.value("kind").toString();
        const auto replayed = [&] {
          QScopedValueRollback<bool> guard(playing_action_, true);
          if (!has_active_document() || session().session_id != expected_session_id) return false;
          const auto return_parent = kind == "smartObjectClose" && session().smart_object_link
              ? session().smart_object_link->parent_session_id : std::int64_t{0};
          if (!replay_step(step)) return false;
          if (kind == "smartObjectOpen") {
            if (!has_active_document()) return false;
            const auto& child_link = session().smart_object_link;
            if (!child_link || child_link->parent_session_id != expected_session_id) return false;
            expected_session_id = session().session_id;
          } else if (kind == "smartObjectClose") {
            if (!return_parent || !has_active_document() || session().session_id != return_parent) return false;
            expected_session_id = return_parent;
          }
          return true;
        }();
        if (!replayed) {
          show_status_error(
              caption("Stopped at step %1", "已在第 %1 步停止").arg(i + 1));
          return;
        }
        record_step(step.value("kind").toString(), step);
      }
    } catch (const std::exception &e) {
      show_status_error(QString::fromUtf8(e.what()));
    }
  });
  auto bindShortcut = [this, play, tree](QTreeWidgetItem *item) {
    const auto name = item->text(0);
    auto *command = new QAction(name, this);
    addAction(command);
    connect(command, &QAction::triggered, this, [this, play, name, tree] {
      auto* found = tree->named(name);
      if (found && recording_name_ != name) {
        action_tree_->setCurrentItem(found);
        play->click();
      }
    });
    register_hotkey(command, "recorded." + name, QKeySequence{},
                    QStringLiteral("Actions"));
    auto refresh = [tree, name, command] {
      if (auto* found = tree->named(name)) found->setText(1, command->shortcut().toString(QKeySequence::NativeText));
    };
    connect(command, &QAction::changed, this, refresh);
    hotkey_registry_.apply_to_actions();
    refresh();
    const QColor color(app_settings().value("customActions/colors").toMap().value(name).toString());
    item->setData(2, Qt::UserRole, color);
  };
  for (int i = 0; i < action_tree_->topLevelItemCount(); ++i)
    bindShortcut(action_tree_->topLevelItem(i));
  tree->restoreGroups();
  // Reassign the two Studio export keys once, including shortcuts imported with actions.
  if (!app_settings().value("studio/exportKeysAssigned").toBool()) {
    auto keys = hotkey_registry_.overrides();
    for (auto it = keys.begin(); it != keys.end(); ++it) {
      if (it.key() != "file.archive_export_close") it.value().removeAll(QKeySequence(Qt::Key_F10));
      if (it.key() != "file.quick_export_source") it.value().removeAll(QKeySequence(Qt::Key_F12));
    }
    hotkey_registry_.apply_overrides(keys);
    app_settings().setValue("studio/exportKeysAssigned", true);
  }
  connect(stop, &QPushButton::clicked, this, [this, tree, bindShortcut] {
    for (auto* item : tree->actions()) {
      if (!hotkey_registry_.find_command("recorded." + item->text(0)))
        bindShortcut(item);
    }
  });
  connect(options, &QPushButton::clicked, this, [=, this] {
    auto *item = selected();
    if (!item || playing_action_ || !recording_name_.isEmpty()) return;
    const auto old = item->text(0);
    const auto oldId = "recorded." + old;
    const auto *cmd = hotkey_registry_.find_command(oldId);
    if (!cmd || !cmd->action) return;
    const auto keys = cmd->action->shortcuts();
    QDialog dialog(this);
    dialog.setWindowTitle(caption("Action options", "动作选项"));
    QFormLayout form(&dialog);
    QLineEdit name(old);
    name.selectAll();
    form.addRow(caption("Name", "名称"), &name);
    QKeySequenceEdit shortcut(cmd->action->shortcut());
    shortcut.setMaximumSequenceLength(1);
    shortcut.setClearButtonEnabled(true);
    QTimer::singleShot(0, &shortcut, [&shortcut] { shortcut.setFocus(); });
    form.addRow(caption("Shortcut", "快捷键"), &shortcut);
    QWidget functionRow;
    QHBoxLayout functionLayout(&functionRow);
    functionLayout.setContentsMargins(0,0,0,0);
    QComboBox functionKey;
    functionKey.setMinimumWidth(90);
    dialog.setMinimumWidth(395);
    functionKey.addItem(QStringLiteral("—"));
    for (int f=1;f<=19;++f) functionKey.addItem(QStringLiteral("F%1").arg(f));
    fit_combo_popup_to_entries(functionKey);
    QCheckBox shift(QStringLiteral("Shift"));
#ifdef Q_OS_MACOS
    QCheckBox command(QStringLiteral("Command"));
#else
    QCheckBox command(QStringLiteral("Ctrl"));
#endif
    functionLayout.addWidget(&functionKey); functionLayout.addWidget(&shift); functionLayout.addWidget(&command);
    const auto updateFunction = [&] {
      auto seq = shortcut.keySequence();
      const QKeyCombination key = seq.isEmpty() ? QKeyCombination{} : seq[0];
      QSignalBlocker blockKey(functionKey), blockShift(shift), blockCmd(command);
      functionKey.setCurrentIndex(key.key()>=Qt::Key_F1 && key.key()<=Qt::Key_F19 ? key.key()-Qt::Key_F1+1 : 0);
      shift.setChecked(key.keyboardModifiers().testFlag(Qt::ShiftModifier));
      command.setChecked(key.keyboardModifiers().testFlag(Qt::ControlModifier));
    };
    auto applyFunction = [&] {
      Qt::KeyboardModifiers mods;
      if (shift.isChecked()) mods |= Qt::ShiftModifier;
      if (command.isChecked()) mods |= Qt::ControlModifier;
      auto index = functionKey.currentIndex();
      shortcut.setKeySequence(index ? QKeySequence(QKeyCombination(mods,static_cast<Qt::Key>(Qt::Key_F1+index-1))) : QKeySequence{});
    };
    connect(&shortcut,&QKeySequenceEdit::keySequenceChanged,&dialog,updateFunction);
    connect(&functionKey,&QComboBox::currentIndexChanged,&dialog,applyFunction);
    connect(&shift,&QCheckBox::clicked,&dialog,applyFunction);
    connect(&command,&QCheckBox::clicked,&dialog,applyFunction);
    updateFunction();
    form.addRow(caption("Function key","功能键"),&functionRow);
    QWidget swatches;
    QHBoxLayout swatchRow(&swatches);
    swatchRow.setContentsMargins(0,0,0,0);
    swatchRow.setSpacing(3);
    QButtonGroup colorsGroup;
    auto colors = app_settings().value("customActions/colors").toMap();
    int swatchId=0;
    for (const auto& [label,hex] : actionColors()) {
      auto* button=new QToolButton(&swatches);
      button->setObjectName(QStringLiteral("actionColor%1").arg(swatchId));
      button->setProperty("hex",hex);
      button->setIcon(swatchIcon(hex,dialog.palette()));
      button->setToolTip(label);
      button->setAccessibleName(label);
      button->setCheckable(true);
      colorsGroup.addButton(button,swatchId++);
      button->setChecked(hex==colors.value(old).toString());
      swatchRow.addWidget(button);
    }
    swatchRow.addStretch();
    form.addRow(caption("Color","颜色"), &swatches);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,[&] {
      const auto next = name.text().trimmed();
      if (next.isEmpty() || (next != old && recorded_actions_.contains(next))) {
        QMessageBox::information(&dialog, dialog.windowTitle(), caption("Choose a unique name","请输入一个未使用的动作名称"));
        return;
      }
      dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted) return;
    const auto next = name.text().trimmed();
    auto overrides = hotkey_registry_.overrides();
    auto binding = overrides.take(oldId);
    const auto chosen = shortcut.keySequence();
    if (chosen != keys.value(0)) {
      binding.clear();
      if (!chosen.isEmpty()) {
        for (const auto &other : hotkey_registry_.commands()) {
          if (other.id == oldId || !other.action || !other.action->shortcuts().contains(chosen)) continue;
          if (QMessageBox::question(this, dialog.windowTitle(),
              caption("Reassign the shortcut from %1?", "将「%1」的快捷键改给这个动作？").arg(clean_action_text(other.action))) != QMessageBox::Yes) return;
          if (overrides.contains(other.id)) overrides[other.id].removeAll(chosen);
        }
        binding.append(chosen);
      }
    }
    colors.remove(old);
    if (auto* chosenColor=colorsGroup.checkedButton(); chosenColor && colorsGroup.checkedId()>0)
      colors.insert(next,chosenColor->property("hex"));
    app_settings().setValue("customActions/colors", colors);
    auto action = cmd->action;
    hotkey_registry_.unregister_command(oldId);
    removeAction(action); action->deleteLater();
    const auto steps = recorded_actions_.take(old);
    recorded_actions_.insert(next, steps);
    app_settings().setValue("customActions/library",recorded_actions_);
    item->setText(0,next);
    tree->saveGroups();
    bindShortcut(item);
    if (!binding.isEmpty()) overrides.insert("recorded."+next,binding);
    hotkey_registry_.apply_overrides(overrides);
  });
  connect(groupButton, &QPushButton::clicked, this, [=, this] {
    const auto selection = tree->selectedItems();
    bool ok = false;
    const auto name = QInputDialog::getText(this, caption("Create group", "创建分组"),
        caption("Group name", "分组名称"), QLineEdit::Normal, {}, &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
      auto* item = tree->topLevelItem(i);
      if (item->type() == groupType && item->text(0) == name) {
        show_status_error(caption("Group already exists", "分组名称已存在")); return;
      }
    }
    auto* group = new QTreeWidgetItem(tree, {name}, groupType);
    group->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
    tree->moveActions(group, selection);
  });
  auto* nameDelegate=new ActionNameDelegate(tree);
  tree->setItemDelegateForColumn(0,nameDelegate);
  tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
  nameDelegate->rename=[=,this](const QModelIndex& index,const QString& next) {
      auto* item=tree->itemFromIndex(index);
      if (!is_action(item)) return;
      const auto old=item->text(0);
      if (next.isEmpty() || old==next || !recording_name_.isEmpty()) return;
      if (recorded_actions_.contains(next)) { show_status_error(caption("Name already exists", "动作名称已存在")); return; }
      const auto id = "recorded." + old;
      auto keys = hotkey_registry_.overrides();
      if (const auto* cmd = hotkey_registry_.find_command(id)) {
        auto* action = cmd->action.data();
        hotkey_registry_.unregister_command(id);
        if (action) { removeAction(action); action->deleteLater(); }
      }
      if (keys.contains(id)) keys.insert("recorded." + next, keys.take(id));
      auto colors = app_settings().value("customActions/colors").toMap();
      if (colors.contains(old)) colors.insert(next, colors.take(old));
      app_settings().setValue("customActions/colors", colors);
      recorded_actions_.insert(next, recorded_actions_.take(old));
      app_settings().setValue("customActions/library", recorded_actions_);
      item->setText(0, next);
      tree->saveGroups();
      bindShortcut(item);
      hotkey_registry_.apply_overrides(keys);
  };
  connect(tree,&QWidget::customContextMenuRequested,this,[=,this](QPoint pos) {
    auto* item=tree->itemAt(pos);
    if (item && !item->isSelected()) tree->setCurrentItem(item);
    QMenu menu(tree);
    if (is_action(item) && tree->columnAt(pos.x())==2) {
      const auto name=item->text(0);
      const auto current=app_settings().value("customActions/colors").toMap().value(name).toString();
      for (const auto& [label,hex] : actionColors()) {
        auto* choice=menu.addAction(swatchIcon(hex,menu.palette()),label);
        choice->setCheckable(true);
        choice->setChecked(current==hex);
        choice->setData(hex);
      }
      if (auto* picked=menu.exec(tree->viewport()->mapToGlobal(pos))) {
        const auto hex=picked->data().toString();
        auto colors=app_settings().value("customActions/colors").toMap();
        if (hex.isEmpty()) colors.remove(name); else colors.insert(name,hex);
        app_settings().setValue("customActions/colors",colors);
        if (auto* target=tree->named(name)) target->setData(2,Qt::UserRole,QColor(hex));
      }
      return;
    }
    if (is_action(item) && recording_name_.isEmpty()) menu.addAction(caption("Rename…","重命名…"),tree,[tree,item] {
      item->setFlags(item->flags()|Qt::ItemIsEditable);
      tree->editItem(item,0);
    });
    menu.addAction(caption("Create group…", "创建分组…"), groupButton, &QPushButton::click);
    menu.exec(tree->viewport()->mapToGlobal(pos));
  });
  connect(action_tree_, &QTreeWidget::itemDoubleClicked, this,
          [options](QTreeWidgetItem *item, int) {
            if (item)
              options->click();
          });
  for (const auto &id :
       {"select.all", "select.deselect", "select.inverse", "layer.merge_down",
        "layer.merge_visible", "layer.duplicate", "image.flip_horizontal",
        "image.flip_vertical", "image.rotate_cw", "image.rotate_ccw",
        "image.rotate_180"}) {
    if (const auto *command = hotkey_registry_.find_command(id);
        command && command->action)
      connect(command->action, &QAction::triggered, this, [this, id] {
        record_step(
            "command",
            {{"id", id},
             {"label",
              clean_action_text(hotkey_registry_.find_command(id)->action)}});
      });
  }
  register_retranslation([=, this] {
    translateButtons();
    dock->setWindowTitle(caption("Actions", "动作"));
    if (character_dock_) {
      character_dock_->setWindowTitle(tr("Character"));
      const auto language = LocalizationManager::instance().current_language();
      if (character_dock_->property("panelLanguage").toString() != language) {
        const bool hidden = character_dock_->isHidden();
        delete text_character_dialog_.data();
        open_text_character_dialog();
        character_dock_->setVisible(!hidden);
        character_dock_->setProperty("panelLanguage", language);
      }
    }
    if (paragraph_dock_) {
      paragraph_dock_->setWindowTitle(tr("Paragraph"));
      const auto lang = LocalizationManager::instance().current_language();
      if (paragraph_dock_->property("panelLanguage").toString() != lang) {
        const bool hidden = paragraph_dock_->isHidden();
        delete text_paragraph_dialog_.data();
        open_text_paragraph_dialog();
        paragraph_dock_->setVisible(!hidden);
        paragraph_dock_->setProperty("panelLanguage", lang);
      }
    }
    for (auto* item : tree->actions()) {
      const auto steps = recorded_actions_.value(item->text(0)).toList();
      for (int j = 0; j < item->childCount() && j < steps.size(); ++j)
        item->child(j)->setText(0, step_title(steps[j].toMap()));
    }
  });
  dock->setWidget(body);
  addDockWidget(Qt::RightDockWidgetArea, dock);
  open_text_character_dialog();
  open_text_paragraph_dialog();
  const QList<QDockWidget*> docks{dock, character_dock_, paragraph_dock_};
  for (auto *panel : docks) {
    panel->setProperty("panelLanguage", LocalizationManager::instance().current_language());
    if (auto *menu = menuBar()->findChild<QMenu *>("windowMenu"))
      menu->addAction(panel->toggleViewAction());
  }
  setTabPosition(Qt::AllDockWidgetAreas, QTabWidget::North);
  auto* layers = findChild<QDockWidget*>("studio.layersDock");
  auto* channels = findChild<QDockWidget*>("studio.channelsDock");
  auto* properties = findChild<QDockWidget*>("studio.propertiesDock");
  const QList<QDockWidget*> workspace{character_dock_, paragraph_dock_, layers, channels, properties, dock};
  for (auto* panel : workspace)
    removeDockWidget(panel);
#ifndef Q_OS_WASM
  install_openai_docks();
#endif
  auto* ai=findChild<QDockWidget*>("studio.openAiToolsDock");
  if (ai) removeDockWidget(ai);
  removeDockWidget(properties);
  addDockWidget(Qt::RightDockWidgetArea,character_dock_);
  splitDockWidget(character_dock_,ai ? ai : properties,Qt::Horizontal);
  splitDockWidget(character_dock_,layers,Qt::Vertical);
  if (ai) {
    splitDockWidget(ai,properties,Qt::Vertical);
    tabifyDockWidget(properties,dock);
    ai->show();
  } else splitDockWidget(properties,dock,Qt::Vertical);
  tabifyDockWidget(character_dock_,paragraph_dock_);
  tabifyDockWidget(layers,channels);
  if(auto* color=findChild<QDockWidget*>("studio.colorDock")) {
    tabifyDockWidget(character_dock_,color);
    color->show();
  }
  if(auto* paths=findChild<QDockWidget*>("studio.pathsDock")) {
    tabifyDockWidget(layers,paths);
    paths->show();
  }
  for(auto* panel:workspace) panel->show();
  if(ai) dock->hide();
  character_dock_->raise();
  layers->raise();
  properties->raise();
  auto* toolOptions = findChild<QToolBar*>("Options");
  if (toolOptions) toolOptions->show();
  auto* columns = new StudioDockColumns(this, character_dock_, paragraph_dock_);
  const QString backupFilter = QStringLiteral("Patchy Station (*.patchyworkspace)");
  connect(exportWorkspace, &QAction::triggered, this, [this,backupFilter,exportWorkspace] {
    const auto path = get_save_file_name(this, exportWorkspace->text(), "Patchy Station.patchyworkspace", backupFilter);
    if (path.isEmpty()) return;
    write_panel_layout();
    auto settings = app_settings();
    QVariantMap values;
    for (const auto& key : settings.allKeys())
      if (workspace_backup_key(key)) values.insert(key, settings.value(key));
    values.insert("studio/dockLayout5", saveState());
    values.insert("customActions/library", recorded_actions_);
    values.insert("customActions/colors", settings.value("customActions/colors").toMap());
    const auto bytes = encode_workspace_backup(values);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
      show_status_error(file.errorString());
    else statusBar()->showMessage(caption("Workspace backup saved", "工作区备份已保存"), 4000);
  });
  connect(importWorkspace, &QAction::triggered, this, [this,tree,columns,bindShortcut,backupFilter,importWorkspace] {
    if (playing_action_ || !recording_name_.isEmpty()) return;
    const auto path = get_open_file_name(this, importWorkspace->text(), {}, backupFilter);
    if (path.isEmpty()) return;
    QFile file(path);
    QVariantMap values;
    if (!file.open(QIODevice::ReadOnly)) { show_status_error(file.errorString()); return; }
    if (!decode_workspace_backup(file.readAll(), values)) {
      show_status_error(caption("Invalid workspace backup", "无法读取这份工作区备份"));
      return;
    }
    if (QMessageBox::question(this, importWorkspace->text(),
        caption("Replace this computer’s panel layout, shortcuts and actions?",
                "用备份替换本机的面板布局、快捷键和全部动作？")) != QMessageBox::Yes) return;
    const auto layout = values.value("studio/dockLayout5").toByteArray();
    const auto previous = saveState();
    if (!restoreState(layout)) {
      restoreState(previous);
      show_status_error(caption("Invalid panel layout", "备份中的面板布局无效"));
      return;
    }
    columns->expandCollapsed();
    auto settings = app_settings();
    for (const auto& key : settings.allKeys())
      if (workspace_backup_key(key)) settings.remove(key);
    for (auto it = values.cbegin(); it != values.cend(); ++it) settings.setValue(it.key(), it.value());
    for (const auto& name : recorded_actions_.keys()) {
      const auto id = "recorded." + name;
      if (const auto* command = hotkey_registry_.find_command(id)) {
        auto old = command->action;
        hotkey_registry_.unregister_command(id);
        if (old) { removeAction(old); old->setShortcuts({}); old->deleteLater(); }
      }
    }
    recorded_actions_ = values.value("customActions/library").toMap();
    action_tree_->clear();
    for (auto it = recorded_actions_.cbegin(); it != recorded_actions_.cend(); ++it) {
      auto* item = new QTreeWidgetItem(action_tree_, {it.key()});
      for (const auto& step : it.value().toList()) new QTreeWidgetItem(item, {step_title(step.toMap())});
      bindShortcut(item);
    }
    tree->restoreGroups();
    HotkeyOverrideMap keys;
    for (auto it = values.cbegin(); it != values.cend(); ++it)
      if (it.key().startsWith("hotkeys/")) keys.insert(it.key().mid(8), hotkey_shortcuts_from_storage(it.value().toString()));
    hotkey_registry_.apply_overrides(keys);
    read_panel_layout();
    restoreState(layout);
    columns->restoreCollapsed();
    settings.sync();
    statusBar()->showMessage(caption("Workspace restored", "工作区、快捷键和动作已恢复"), 4000);
  });
  size_default_studio_workspace();
  properties->raise();
  setProperty("studioDefaultDockLayout", saveState());
  auto settings = app_settings();
  const QString preset = active_workspace();
  const auto state = settings.value("studio/workspaces/layouts/"+preset,
                                    settings.value("studio/dockLayout5")).toByteArray();
  if (auto* menuBarWindow=menuBar()->findChild<QMenu*>("windowMenu")) {
    auto* workspaces=new QMenu(menuBarWindow);
    workspaces->menuAction()->setMenuRole(QAction::NoRole);
    menuBarWindow->insertMenu(menuBarWindow->actions().value(1),workspaces);
    register_retranslation([workspaces] {workspaces->setTitle(tr("Workspace"));});
    connect(workspaces,&QMenu::aboutToShow,this,[this,workspaces] {
      workspaces->clear();
      for (const auto& [id,label] : workspace_presets()) {
        auto* action=workspaces->addAction(label,this,[this,id]{switch_studio_workspace(id);});
        action->setCheckable(true);
        action->setChecked(id==active_workspace());
      }
      workspaces->addSeparator();
      workspaces->addAction(tr("Reset Workspace"),this,[this]{switch_studio_workspace(active_workspace(),true);});
    });
  }
  const bool restored = !state.isEmpty() && restoreState(state);
  if (!restored && !state.isEmpty()) {
    restoreState(property("studioDefaultDockLayout").toByteArray());
    if (panel_layout_persists()) {
      QVariantMap bad;
      for (const auto& key : QStringList{"studio/dockLayout5", "studio/workspaces/layouts/" + preset})
        if (settings.value(key).toByteArray() == state) bad.insert(key, state);
      StartupLayoutGuard::quarantine(settings, bad);
    }
  }
  if (restored) {
    columns->restoreCollapsed();
  } else if (preset == "author") {
    setProperty("studioSizeOnDocumentOpen", true);
    setProperty("studioFirstTabsPending", true);
  } else {
    arrange_studio_workspace(preset);
  }
  if (toolOptions) toolOptions->show();
#ifdef Q_OS_MACOS
  QTimer::singleShot(0, this, [this] { install_title_language_button(this); });
#endif
}
QList<QPair<QString,QString>> MainWindow::workspace_presets() const {
  return {{"author",tr("Author Recommended (Default)")}, {"essentials",tr("Essentials")},
          {"motion",tr("Motion")}, {"painting",tr("Painting")},
          {"photography",tr("Photography")}, {"graphics",tr("Graphic and Web")}};
}

QString MainWindow::active_workspace() const {
  const auto saved=app_settings().value("studio/workspaces/active","author").toString();
  for (const auto& [id,label] : workspace_presets()) {
    if (id==saved) return id;
  }
  return QStringLiteral("author");
}

void MainWindow::save_studio_workspace() {
  const auto state=saveState();
  auto settings=app_settings();
  settings.setValue("studio/dockLayout5",state);
  settings.setValue("studio/workspaces/layouts/"+active_workspace(),state);
}

void MainWindow::switch_studio_workspace(const QString& preset,bool reset) {
  if (preset==active_workspace() && !reset) return;
  const bool home=home_screen_chrome_hidden_;
  set_home_screen_chrome_hidden(false);
  if (!reset) save_studio_workspace();
  for (auto* dock : findChildren<QDockWidget*>(QString(),Qt::FindDirectChildrenOnly)) {
    if (!dock->property("foldMembers").toStringList().isEmpty())
      if (auto* fold=dock->findChild<QToolButton*>("studioColumnFold")) fold->click();
  }
  auto settings=app_settings();
  const auto state=settings.value("studio/workspaces/layouts/"+preset).toByteArray();
  if (reset || state.isEmpty() || !restoreState(state)) arrange_studio_workspace(preset);
  settings.setValue("studio/workspaces/active",preset);
  setProperty("studioSizeOnDocumentOpen",false);
  save_studio_workspace();
  if (home) {
    setProperty("studioLayoutBeforeBrowsing",saveState());
    set_home_screen_chrome_hidden(true);
  }
}

void MainWindow::arrange_studio_workspace(const QString& preset) {
  restoreState(property("studioDefaultDockLayout").toByteArray());
  auto* properties=findChild<QDockWidget*>("studio.propertiesDock");
  properties->raise();
  if (preset=="author") {
    size_default_studio_workspace();
    return;
  }

  const auto dock=[this](const char* name) {return findChild<QDockWidget*>(QString::fromLatin1(name));};
  auto* layers=dock("studio.layersDock");
  auto* channels=dock("studio.channelsDock");
  auto* paths=dock("studio.pathsDock");
  auto* actions=dock("customActionsDock");
  auto* color=dock("studio.colorDock");
  auto* palette=dock("studio.paletteDock");
  auto* history=dock("studio.historyDock");
  auto* info=dock("studio.infoDock");
  const QList<QDockWidget*> panels{character_dock_,paragraph_dock_,layers,channels,paths,properties,actions,
                                  color,palette,history,info,dock("studio.openAiToolsDock")};
  for (auto* panel : panels) {
    if (!panel) continue;
    panel->hide();
    removeDockWidget(panel);
  }
  QList<QDockWidget*> upper{properties};
  QList<QDockWidget*> lower{layers};
  if (preset=="painting") upper={color,palette,properties};
  if (preset=="photography") upper={properties,history,info};
  if (preset=="graphics") upper={properties,character_dock_,paragraph_dock_,palette};
  if (preset=="motion") upper={actions,properties};
  if (preset!="motion") lower.append(channels);
  if (preset=="graphics") lower.append(paths);
  addDockWidget(Qt::RightDockWidgetArea,upper.front());
  splitDockWidget(upper.front(),layers,Qt::Vertical);
  const auto add_tabs=[this](const QList<QDockWidget*>& group) {
    for (auto* panel : group) {
      if (panel!=group.front()) tabifyDockWidget(group.front(),panel);
      panel->show();
    }
  };
  add_tabs(upper);
  add_tabs(lower);
  for (auto* panel : panels)
    if (panel && !upper.contains(panel) && !lower.contains(panel))
      addDockWidget(Qt::RightDockWidgetArea,panel);
  upper.front()->raise();
  layers->raise();
  resizeDocks({layers},{300},Qt::Horizontal);
  resizeDocks({upper.front(),layers},{2,3},Qt::Vertical);
}

void MainWindow::size_default_studio_workspace() {
  auto* layers = findChild<QDockWidget*>("studio.layersDock");
  auto* properties = findChild<QDockWidget*>("studio.propertiesDock");
  auto* actions = findChild<QDockWidget*>("customActionsDock");
  character_dock_->raise();
  layers->raise();
  const int available = std::max(400, height() - 80);
  const int typeHeight = std::min(available / 3, character_dock_->widget()->sizeHint().height() + 24);
  // Size the whole tab stacks together. Qt otherwise gives hidden tab pages
  // their old widths when they are raised or restored from the welcome screen.
  const QList<QDockWidget*> panels{character_dock_, paragraph_dock_, layers,
                                   findChild<QDockWidget*>("studio.channelsDock"), properties, actions};
  for (auto* panel : panels)
    panel->setFixedWidth(280);
  layout()->activate();
  resizeDocks({character_dock_, properties}, {280, 280}, Qt::Horizontal);
  resizeDocks({character_dock_, layers}, {typeHeight, available - typeHeight}, Qt::Vertical);
  if (auto* ai=findChild<QDockWidget*>("studio.openAiToolsDock"))
    resizeDocks({ai, properties}, {available*2/5, available*3/5}, Qt::Vertical);
  layout()->activate();
  for (auto* panel : panels) {
    panel->setMaximumWidth(QWIDGETSIZE_MAX);
    panel->setMinimumWidth(280);
  }
}

void MainWindow::record_step(QString kind, QVariantMap values) {
  if (recording_name_.isEmpty() || playing_action_)
    return;
  values.insert("kind", kind);
  auto steps = recorded_actions_.value(recording_name_).toList();
  steps.append(values);
  recorded_actions_.insert(recording_name_, steps);
  app_settings().setValue("customActions/library", recorded_actions_);
  if (auto* item = static_cast<ActionTree*>(action_tree_)->named(recording_name_)) {
    auto* added = new QTreeWidgetItem(item, {step_title(values)});
    item->setExpanded(true);
    action_tree_->setCurrentItem(added);
    action_tree_->scrollToItem(added);
  }
}
void MainWindow::record_layer_drop_move(const LayerDropRequest& request) {
  if (recording_name_.isEmpty() || playing_action_) return;
  const auto& doc = std::as_const(document());
  QVariantList sources;
  for (const auto id : request.layer_ids_top_to_bottom) {
    const auto* layer = doc.find_layer(id);
    if (!layer) return;
    auto reference = action_layer_reference(*layer);
    if (doc.active_layer_id() == id) reference.insert("active", true);
    sources.append(reference);
  }
  QVariantMap step{{"layers", sources}, {"position", static_cast<int>(request.position)}};
  if (request.target_layer_id) {
    const auto* target = doc.find_layer(*request.target_layer_id);
    if (!target) return;
    step.insert("target", action_layer_reference(*target));
  }
  record_step("moveLayerByDrop", std::move(step));
}

void MainWindow::record_layer_style_action(LayerId layer_id, QString kind, QVariantMap fields) {
  if (recording_name_.isEmpty() || playing_action_) return;
  const auto& doc = std::as_const(document());
  const auto* layer = doc.find_layer(layer_id);
  if (!layer) return;
  auto reference = action_layer_reference(*layer);
  if (doc.active_layer_id() == layer_id) reference.insert("active", true);
  fields.insert("target", std::move(reference));
  record_step(std::move(kind), std::move(fields));
}

void MainWindow::record_layer_template(QString kind, const Layer &layer) {
  if (recording_name_.isEmpty() || playing_action_)
    return;
  try {
    Document sample(kind == "style" ? 1 : document().width(),
                    kind == "style" ? 1 : document().height(),
                    document().format());
    sample.color_state() = std::as_const(document()).color_state();
    if (kind == "style") {
      Layer styled(sample.allocate_layer_id(), "Style",
                   PixelBuffer(1, 1, PixelFormat::rgba8()));
      styled.layer_style() = layer.layer_style();
      sample.add_layer(std::move(styled));
    } else
      sample.add_layer(layer);
    const auto bytes = psd::DocumentIo::write_layered_rgb8(sample);
    record_step(
        kind, {{"data", QByteArray(reinterpret_cast<const char *>(bytes.data()),
                                   bytes.size())}});
  } catch (const std::exception &e) {
    show_status_error(QString::fromUtf8(e.what()));
  }
}
void MainWindow::record_file_step(const QString &path,
                                  const ImageSaveOptions &o, bool exporting) {
  if (recording_name_.isEmpty() || playing_action_)
    return;
  QFileInfo file(path);
  record_step(exporting ? "export" : "save", {{"ext", file.suffix()},
                                              {"dir", file.absolutePath()},
                                              {"options", save_choices(o)}});
}
bool MainWindow::replay_step(const QVariantMap &s) {
  const auto kind = s.value("kind").toString();
  if (kind == "marquee" || kind == "translateLayers") {
    if (refuse_layer_alignment_command()) return false;
    auto coordinate = [&s](const char* key) {
      bool ok = false;
      const auto value = s.value(key).toInt(&ok);
      return ok && value >= -1000000 && value <= 1000000 ? std::optional<int>(value) : std::nullopt;
    };
    if (kind == "translateLayers") {
      const auto dx = coordinate("dx"), dy = coordinate("dy");
      return dx && dy && canvas_->replay_layer_move({*dx, *dy});
    }
    const auto x = coordinate("x"), y = coordinate("y"), width = coordinate("width"), height = coordinate("height");
    if (!x || !y || !width || !height || *width <= 0 || *height <= 0) return false;
    return canvas_->replay_marquee({QRect(*x, *y, *width, *height), s.value("ellipse").toBool(),
                                    s.value("radius").toInt(), s.value("feather").toInt(), s.value("antialias").toBool()},
                                   SelectionMode(s.value("operation").toInt()));
  }
  if (kind == "alignLayers") {
    bool ok = false;
    const int edge = s.value("edge").toInt(&ok);
    if (!ok || edge < int(AlignEdge::Left) || edge > int(AlignEdge::Bottom)) return false;
    QScopedValueRollback reference(align_to_canvas_, s.value("canvas").toBool());
    return align_selected_layers(AlignEdge(edge));
  }
  if (const auto result = replay_smart_object_step(kind, s); result.has_value()) return *result;
  if (kind == "layer") {
    NewLayerSettings n;
    n.name = s.value("name").toString();
    n.opacity = s.value("opacity", 1).toFloat();
    n.blend_mode = BlendMode(s.value("mode").toInt());
    n.color_label = s.value("label").toUInt();
    n.clip_to_previous = s.value("clip").toBool();
    if (s.contains("color"))
      n.fill_color = s.value("color").value<QColor>();
    if (s.contains("neutral"))
      n.neutral_fill = NeutralFillColor(s.value("neutral").toInt());
    add_layer(s.contains("name") ? &n : nullptr, s.value("below").toBool());
  } else if (kind == "selectLayers") {
    std::vector<LayerId> ids;
    std::optional<LayerId> active;
    for (const auto& raw : s.value("layers").toList()) {
      const auto member = raw.toMap();
      const auto id = resolve_action_layer(std::as_const(document()), member);
      if (!id) return false;
      ids.push_back(*id);
      if (member.value("active").toBool()) active = id;
    }
    if (ids.empty()) return false;
    select_layers_in_layer_list(ids, active.value_or(ids.front()));
  } else if (kind == "moveLayer") {
    move_active_layer(s.value("direction").toInt());
  } else if (kind == "moveLayerToEnd") {
    arrange_selected_layers_to_end(s.value("front").toBool());
  } else if (kind == "moveLayerOutOfFolder") {
    move_selected_layers_out_of_folder(s.value("above").toBool());
  } else if (kind == "moveLayerByDrop") {
    const auto& doc = std::as_const(document());
    const auto skip = [this] {
      show_status_error(caption("Layer move skipped: source or destination unavailable",
                                "已跳过图层移动：找不到来源或目标"));
      return true;
    };
    LayerDropRequest request;
    const auto position = s.value("position", -1).toInt();
    if (position < static_cast<int>(LayerDropPosition::OnItem) ||
        position > static_cast<int>(LayerDropPosition::OnViewport)) return skip();
    request.position = static_cast<LayerDropPosition>(position);
    for (const auto& raw : s.value("layers").toList()) {
      const auto source = raw.toMap();
      const auto id = source.value("active").toBool()
                          ? doc.active_layer_id() : resolve_action_layer(doc, source);
      if (!id || !doc.find_layer(*id)) return skip();
      request.layer_ids_top_to_bottom.push_back(*id);
    }
    if (s.contains("target")) {
      request.target_layer_id = resolve_action_layer(doc, s.value("target").toMap());
      if (!request.target_layer_id) return skip();
    } else if (request.position != LayerDropPosition::OnViewport) {
      return skip();
    }
    if (request.layer_ids_top_to_bottom.empty()) return skip();
    apply_layer_drop_move(request);
  } else if (kind == "convertToSmartObject") {
    return convert_to_smart_object(s.value("expandTextCanvas").toBool());
  } else if (kind == "smartFilterAppend" || kind == "smartFilterStackVisibility" ||
             kind == "smartFilterVisibility" || kind == "smartFilterReorder") {
    if (!s.contains("target")) return replay_smart_filter_step(s);
    const auto& doc = std::as_const(document());
    const auto target = s.value("target").toMap();
    const auto id = target.value("active").toBool() ? doc.active_layer_id() : resolve_action_layer(doc, target);
    return id && replay_smart_filter_step(s, id);
  } else if (kind == "command") {
    const auto *command =
        hotkey_registry_.find_command(s.value("id").toString());
    if (!command || !command->action || !command->action->isEnabled())
      return false;
    command->action->trigger();
  } else if (kind == "solid") {
    const auto color = s.value("color").value<QColor>();
    VectorFill fill;
    fill.kind = VectorFillKind::Solid;
    fill.color = {uint8_t(color.red()), uint8_t(color.green()),
                  uint8_t(color.blue())};
    create_fill_layer(fill, s.value("name").toString(), tr("New fill layer"),
                      s.value("opacity", 1).toFloat());
  } else if (kind == "group") {
    auto before = document().active_layer_id();
    std::vector<LayerId> members;
    for (const auto &value : s.value("members").toList()) {
      const auto entry = value.toMap();
      if (entry.value("active").toBool()) {
        if (!before)
          return false;
        members.push_back(*before);
      } else {
        const auto name = entry.value("name").toString().toStdString();
        std::vector<LayerId> matches;
        const auto find_named = [&](auto &&self,
                                    const std::vector<Layer> &layers) -> void {
          for (const auto &layer : layers) {
            if (layer.name() == name)
              matches.push_back(layer.id());
            self(self, layer.children());
          }
        };
        find_named(find_named, std::as_const(document()).layers());
        if (matches.size() != 1)
          return false;
        members.push_back(matches.front());
      }
    }
    create_layer_folder_from_layers(std::move(members));
    return before != document().active_layer_id();
  } else if (kind == "fill") {
    FillCommandBlend b;
    b.opacity = s.value("opacity").toInt();
    b.mode.kind = PaintModeKind(s.value("kindMode").toInt());
    b.mode.blend = BlendMode(s.value("mode").toInt());
    b.preserve_transparency = s.value("preserve").toBool();
    fill_active_layer_with_color(s.value("color").value<QColor>(), tr("Fill"),
                                 b, s.value("intensity").toDouble());
  } else if (kind == "setLayerStyleGlobalLight") {
    if (!s.contains("angle") || !s.contains("altitude")) return false;
    const GlobalLight light{s.value("angle").toInt(), s.value("altitude").toInt()};
    if (std::as_const(document()).metadata().global_light != light) {
      push_undo_snapshot(tr("Layer style"));
      document().set_global_light(light);
    }
  } else if (kind == "layerEffectsExpanded" || kind == "smartFiltersExpanded" ||
             kind == "setLayerStylesVisible" || kind == "setLayerEffectEnabled" ||
             kind == "addLayerEffect" || kind == "editLayerEffect" || kind == "deleteLayerEffect" ||
             kind == "reorderLayerEffect" || kind == "setLayerStyleOptions") {
    const auto& doc = std::as_const(document());
    const auto target = s.value("target").toMap();
    const auto id = target.value("active").toBool() ? doc.active_layer_id() : resolve_action_layer(doc, target);
    if (!id) return false;
    const bool expanded = s.value("expanded").toBool();
    if (kind == "layerEffectsExpanded") {
      if (session().expanded_layer_effects.contains(*id) != expanded) toggle_layer_effects_expanded(*id);
      return true;
    }
    if (kind == "smartFiltersExpanded") {
      if (session().collapsed_smart_filters.contains(*id) == expanded) toggle_layer_smart_filters_expanded(*id);
      return true;
    }
    return replay_layer_style_action(*id, s);
  } else if (kind == "style" || kind == "text" || kind == "editText") {
    const auto data = s.value("data").toByteArray();
    const auto sample = psd::DocumentIo::read(
        {reinterpret_cast<const uint8_t *>(data.constData()),
         size_t(data.size())});
    if (sample.layers().empty())
      return false;
    const auto &layer = sample.layers().back();
    if (kind == "style") {
      const auto id = document().active_layer_id();
      if (!id)
        return false;
      auto *target = document().find_layer(*id);
      if (!target)
        return false;
      push_undo_snapshot(tr("Layer style"));
      target = document().find_layer(*id);
      clear_layer_psd_style_source(*target);
      target->layer_style() = layer.layer_style();
      reveal_layer_effects(*id);
    } else if (kind == "editText") {
      const auto id = document().active_layer_id();
      if (!id)
        return false;
      const auto *current = std::as_const(document()).find_layer(*id);
      if (!current || !layer_is_text(*current))
        return false;
      push_undo_snapshot(tr("Type"));
      auto *target = document().find_layer(*id);
      target->set_pixels(layer.pixels());
      target->set_bounds(layer.bounds());
      target->metadata() = layer.metadata();
      target->set_name(layer.name());
    } else {
      auto copy = clone_layer_tree_with_document_ids(document(), layer);
      if (!copy)
        return false;
      auto id = copy->id();
      push_undo_snapshot(tr("Type"));
      insert_layer_after_anchor(document(), std::move(*copy),
                                document().active_layer_id());
      document().set_active_layer(id);
    }
    refresh_layer_list();
    refresh_layer_controls();
    canvas_->document_changed();
  } else if (kind == "save" || kind == "export" || kind == "web") {
    const auto ext = s.value("ext").toString();
    const auto base = QFileInfo(session().title).completeBaseName();
    QDir dir(s.value("dir").toString());
    const QString stem = base.isEmpty() ? QStringLiteral("Untitled") : base;
    QString path = dir.filePath(stem + "." + ext);
    for (int n = 1; QFileInfo::exists(path); ++n)
      path = dir.filePath(stem + "-" + QString::number(n) + "." + ext);
    if (kind == "web") {
      const auto preset =
          decode_web_action_preset(s.value("preset").toByteArray());
      if (!preset)
        return false;
      const QSize size(document().width(), document().height());
      const auto settings = apply_web_export_preset(*preset, {}, size);
      const auto job = web_export_job(settings, settings.format, size);
      std::optional<Document> narrowed;
      const auto &source = document_for_8bit_writer(document(), narrowed);
      const auto prepared =
          job.animate ? nullptr
                      : WebExportPreviewEngine::prepare(
                            source, job.geometry, job.convert_to_srgb, nullptr);
      const auto result = WebExportPreviewEngine::encode(source, job, prepared);
      if (!result.bytes)
        return false;
      write_encoded_image_file(path, *result.bytes);
      return true;
    }
    const auto o = restore_save_choices(s.value("options").toMap());
    if (kind == "export") {
      write_recorded_flat_export(path, ext.toLower(), o);
      return true;
    }
    return save_document_to_path(path, o, {false, true, kind == "export"});
  } else
    return false;
  return true;
}
} // namespace patchy::ui
