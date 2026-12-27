#include "ui/openai_images_dialog.hpp"
#include "ui/main_window.hpp"
#include <QGridLayout>
#include "ui/localization.hpp"
#include <QButtonGroup>
#include <QToolButton>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QScopedValueRollback>
#include <QVBoxLayout>
#include <algorithm>

namespace patchy::ui {
void OpenAiImagesDialog::send_selection(SelectionGroup& group, QString prompt) {
  auto request = group.request;
  const bool retry = !group.attempts.empty();
  if (group.remove && !prompt.isEmpty()) request.prompt += QStringLiteral("\n\n") + prompt;
  if (retry && !group.remove) {
    if (group.whole && prompt.trimmed().isEmpty()) return;
    request.prompt = group.whole ? prompt + QStringLiteral("\n\n") + QString::fromLatin1(openai::kEditWholeInstructions)
        : prompt.isEmpty() ? QString::fromLatin1(openai::kEditPromptWhenEmpty)
        : prompt + QStringLiteral("\n\n") + QString::fromLatin1(openai::kEditOutlineInstructions);
    if (!request.references.empty()) request.prompt += QStringLiteral("\n\n") + QString::fromLatin1(openai::kEditReferencesNote);
  }
  auto& attempt = *group.attempts.emplace_back(std::make_unique<SelectionAttempt>());
  attempt.prompt = prompt;
  attempt.status = group.remove ? tr("Removing...") : tr("Editing...");
  attempt.elapsed.start();
  attempt.client.set_provider(group.provider);
  attempt.client.set_base_url(group.endpoint);
  auto key=group.key;
  if (retry && client_->provider()==group.provider && client_->base_url()==group.endpoint &&
      !key_edit_->text().trimmed().isEmpty()) key=key_edit_->text().trimmed();
  attempt.client.set_api_key(key);
  attempt.client.generate(request, [this, &attempt](openai::GenerateResult result) {
    QString cost = QStringLiteral("费用未知");
    if (result.billed_cost>=0 && !result.billed_currency.isEmpty())
      cost=QStringLiteral("%1 %2").arg(result.billed_currency).arg(result.billed_cost,0,'f',6);
    else if (result.total_tokens>0 && attempt.client.provider()==openai::Provider::OpenAI)
      cost=openai::estimated_cost_summary(5.0*result.total_tokens,30.0*result.total_tokens);
    QString receipt=QStringLiteral("%1 s · %2").arg(attempt.elapsed.elapsed()/1000.,0,'f',1).arg(cost);
    if (result.total_tokens>0) receipt+=QStringLiteral(" · %1 token").arg(result.total_tokens);
    attempt.images = result.images;
    attempt.pending = std::move(result);
    attempt.running = false;
    attempt.status = tr("Result ready")+QStringLiteral("\n")+receipt;
    emit selection_history_changed();
  }, [this, &attempt, &group](const QString& error) {
    attempt.running = false;
    attempt.status = tr("Failed") + QStringLiteral(" · ") + error+
        QStringLiteral("\n%1 s · 费用未知").arg(attempt.elapsed.elapsed()/1000.,0,'f',1);
    if (window_ && group.session == window_->openai_target_session_id() && !busy()) show_status(attempt.status, true);
    emit selection_history_changed();
  });
  refresh_selection_tasks();
  emit selection_history_changed();
}

void OpenAiImagesDialog::stop_latest_selection() {
  if (!window_) return;
  for (auto g = selections_.rbegin(); g != selections_.rend(); ++g) {
    if ((*g)->session != window_->openai_target_session_id()) continue;
    auto& attempts = (*g)->attempts;
    for (auto it = attempts.rbegin(); it != attempts.rend(); ++it) {
      if (!(*it)->running) continue;
      (*it)->client.cancel();
      (*it)->running = false;
      (*it)->status = tr("Stopped");
      emit selection_history_changed();
      refresh_selection_tasks();
      return;
    }
  }
}

void OpenAiImagesDialog::refresh_selection_tasks() {
  if (!window_) return;
  const auto session = window_->openai_target_session_id();
  if (history_dialog_ && history_session_ != session) delete history_dialog_.data();
  std::erase_if(selections_, [this](const auto& g) { return !window_->openai_session_exists(g->session); });
  auto* cards=selection_history_->parentWidget()->findChild<QListWidget*>("selectionTaskCards");
  int count = 0;
  const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
  int running = 0;
  QString progress;
  QStringList rows;
  for (const auto& group : selections_) {
    if (group->session != session) continue;
    auto* row = count<cards->count() ? cards->item(count) : new QListWidgetItem(cards);
    ++count;
    const auto& latest = *group->attempts.back();
    const auto caption = QStringLiteral("#%1   %2\n%3").arg(group->number)
        .arg(latest.prompt.isEmpty() ? (group->remove ? tr("Remove") : tr("Edit")) : latest.prompt.simplified(),
             submission_status(latest.client,latest.status.section(QLatin1Char('\n'),0,0)));
    if (row->text()!=caption || row->data(Qt::UserRole)!=group->id) {
      row->setText(caption);
      row->setIcon(group->thumbnail);
      row->setData(Qt::UserRole,group->id);
      row->setToolTip(submission_status(latest.client,latest.status));
      if (history_dialog_) emit selection_history_changed();
    }
    for (const auto& item : group->attempts) {
      if (item->running) {
        ++running;
        const auto ms = item->elapsed.elapsed();
        const auto frames = QStringLiteral("◐◓◑◒");
        const QString state = item->client.countdown_seconds() > 0 || ms < 800
            ? (zh ? QStringLiteral("提交中") : QStringLiteral("Sending"))
            : (zh ? QStringLiteral("等待返图") : QStringLiteral("Waiting"));
        progress = QStringLiteral("%1  %2 · %3 s · %4").arg(frames.at((ms / 120) % frames.size()))
            .arg(state).arg(ms / 1000).arg(group->providerLabel.simplified().left(24));
        progress.prepend(QStringLiteral("#%1  ").arg(group->number));
        rows.append(progress);
      }
      if (!item->pending || busy() || !window_->openai_can_place_selection()) continue;
      auto result = std::move(*item->pending);
      item->pending.reset();
      const int returned = static_cast<int>(result.images.size());
      task_operation_ = group->remove ? RemoveTab : EditTab;
      task_timer_ = item->elapsed;
      task_sent_ = true;
      task_provider_ = group->provider;
      task_quality_.clear();
      task_dimensions_.clear();
      task_requested_ = group->request.count;
      remember_request(group->request);
      latest_status_.clear();
      const QScopedValueRollback<QDateTime> submitted(selection_submitted_at_, item->client.submitted_at());
      const QScopedValueRollback<SelectionAttempt*> placing(placing_attempt_, item.get());
      group->apply(std::move(result), item->prompt.simplified().left(48), item.get() != group->attempts.front().get());
      item->status = QStringLiteral("%1/%2 · %3").arg(returned).arg(group->request.count).arg(latest_status_);
      emit selection_history_changed();
    }
  }
  while (cards->count()>count) delete cards->takeItem(cards->count()-1);
  if (running > 1) progress.prepend(QStringLiteral("×%1 ").arg(running));
  if (wait_label_->text() != progress) wait_label_->setText(progress);
  wait_bar_->setVisible(running > 0);
  if (!layer_progress_ && running) layer_progress_ = window_->findChild<QLabel*>("stationLayerProgress");
  if (layer_progress_) {
    const QString lines = rows.join(QLatin1Char('\n'));
    if (layer_progress_->text() != lines) {
      layer_progress_->setText(lines);
      layer_progress_->setFixedHeight(28 + std::max(0,running-1)*layer_progress_->fontMetrics().lineSpacing());
    }
    layer_progress_->setVisible(running > 0);
  }
  if (!count) selection_history_->setChecked(false);
  const bool expanded = selection_history_->isChecked();
  cards->setVisible(count && expanded);
  if (count && expanded) cards->setFixedHeight(std::min(3,count)*std::max(39,cards->sizeHintForRow(0))+2*cards->frameWidth());
  selection_history_->setVisible(count > 0);
  if (count) selection_history_->setText((expanded ? QStringLiteral("−  ") : QStringLiteral("+  "))
      + (zh ? QStringLiteral("返图记录") : tr("Selection tasks")) + QStringLiteral("  %1").arg(count));
}

void OpenAiImagesDialog::remove_selection_group(int id) {
  auto it=std::ranges::find_if(selections_,[&](const auto& g){return g->id==id && g->session==window_->openai_target_session_id();});
  if (it==selections_.end() || !window_->openai_can_place_selection()) return;
  if (history_dialog_) {delete history_dialog_.data(); history_dialog_=nullptr;}
  for (auto& a : (*it)->attempts) if (a->running) a->client.cancel();
  window_->remove_openai_outputs((*it)->session,(*it)->output_layers);
  selections_.erase(it);
  refresh_selection_tasks();
}

void OpenAiImagesDialog::open_selection_history() {
  if (!window_) return;
  if (history_dialog_) {history_dialog_->show(); return;}
  auto* dialog = new QWidget(selection_history_->parentWidget());
  auto* stack=qobject_cast<QVBoxLayout*>(selection_history_->parentWidget()->layout());
  stack->insertWidget(stack->indexOf(selection_history_)+2,dialog);
  history_dialog_ = dialog;
  history_session_ = window_->openai_target_session_id();
  dialog->setObjectName("selectionTaskWindow");
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setWindowTitle(tr("Selection tasks"));
  auto* layout = new QVBoxLayout(dialog);
  auto* groups = new QComboBox(dialog);
  groups->setObjectName("selectionGroups");
  groups->setIconSize({75,48});
  layout->addWidget(groups);
  auto* versions = new QComboBox(dialog);
  versions->setObjectName("selectionAttempts");
  layout->addWidget(versions);
  auto* prompt = new QPlainTextEdit(dialog);
  prompt->setObjectName("selectionRetryPrompt");
  prompt->setMaximumHeight(96);
  layout->addWidget(prompt);
  auto* results = new QWidget(dialog);
  results->setObjectName("selectionResultGrid");
  auto* grid = new QGridLayout(results);
  grid->setContentsMargins(0, 0, 0, 0);
  grid->setSpacing(4);
  auto* choices = new QButtonGroup(results);
  for (int i = 0; i < openai::kMaxImagesPerRequest; ++i) {
    auto* choice = new QToolButton(results);
    choice->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    choice->setText(tr("Result %1").arg(i + 1));
    choice->setCheckable(true);
    choice->setMinimumWidth(0);
    choice->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    choice->setIconSize({88, 56});
    choices->addButton(choice, i);
    grid->addWidget(choice, i / 2, i % 2);
  }
  grid->setColumnStretch(0, 1);
  grid->setColumnStretch(1, 1);
  layout->addWidget(results);
  auto* note = new QLabel(dialog);
  note->setWordWrap(true);
  note->setTextFormat(Qt::PlainText);
  layout->addWidget(note);
  auto* actions = new QHBoxLayout;
  auto* stop = new QPushButton(tr("Stop"),dialog);
  auto* retry = new QPushButton(tr("Resubmit"),dialog);
  retry->setObjectName("selectionRetry");
  actions->addWidget(stop);
  actions->addStretch();
  actions->addWidget(retry);
  layout->addLayout(actions);
  auto selected = [this,groups]() -> SelectionGroup* {
    for (auto& g : selections_) if (g->session == history_session_ && g->id == groups->currentData().toInt()) return g.get();
    return nullptr;
  };
  auto display = [=](bool restorePrompt) {
    auto* g = selected();
    int index = versions->currentIndex();
    if (!g || index < 0 || size_t(index) >= g->attempts.size()) return;
    const auto& attempt = *g->attempts[index];
    if (restorePrompt) prompt->setPlainText(attempt.prompt);
    note->setText(submission_status(attempt.client,attempt.status));
    results->setVisible(!attempt.images.empty());
    stop->setEnabled(attempt.running);
    retry->setEnabled(!g->whole || g->remove || !prompt->toPlainText().trimmed().isEmpty());
    const auto key = QStringLiteral("%1/%2/%3").arg(g->id).arg(index).arg(attempt.images.size());
    results->setEnabled(attempt.placed.has_value());
    const bool newImages = results->property("shown").toString() != key;
    results->setProperty("shown", key);
    for (int i = 0; i < openai::kMaxImagesPerRequest; ++i) {
      auto* button = choices->button(i);
      const bool present = i < static_cast<int>(attempt.images.size());
      button->setVisible(present);
      if (!present) continue;
      if (newImages) button->setIcon(QPixmap::fromImage(attempt.images[i].scaled(
          176, 112, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
      button->setChecked(i == (attempt.placed ? attempt.placed->shown : 0));
    }
  };
  auto refresh = [=,this](bool changeGroup) {
    QSignalBlocker a(groups), b(versions);
    const auto old = groups->currentData();
    groups->clear();
    for (const auto& g : selections_) if (g->session == history_session_) {
      groups->addItem(g->thumbnail,QStringLiteral("#%1   %2   ·   %3 × %4   ·   %5").arg(g->id)
          .arg(g->remove ? tr("Remove") : tr("Edit")).arg(g->bounds.width()).arg(g->bounds.height()).arg(g->request.model),g->id);
    }
    groups->setCurrentIndex(old.isValid() ? groups->findData(old) : groups->count()-1);
    auto* g = selected();
    if (!g) return;
    groups->setToolTip(QStringLiteral("X %1   Y %2").arg(g->bounds.x()).arg(g->bounds.y()));
    int index = versions->currentIndex();
    versions->clear();
    for (const auto& item : g->attempts) versions->addItem(QStringLiteral("#%1   %2").arg(versions->count()+1)
        .arg(item->prompt.isEmpty() ? (g->remove ? tr("Remove") : tr("Edit")) : item->prompt.simplified().left(64)));
    versions->setCurrentIndex(changeGroup || index < 0 ? versions->count()-1 : index);
    display(changeGroup || index < 0);
  };
  connect(groups,&QComboBox::currentIndexChanged,dialog,[refresh]{refresh(true);});
  connect(versions,&QComboBox::currentIndexChanged,dialog,[display]{display(true);});
  connect(prompt,&QPlainTextEdit::textChanged,dialog,[display]{display(false);});
  connect(this,&OpenAiImagesDialog::selection_history_changed,dialog,[refresh]{refresh(false);});
  connect(stop,&QPushButton::clicked,dialog,[=,this]{
    if (auto* g = selected()) {
      auto& item = *g->attempts.at(versions->currentIndex());
      if (item.running) {
        const bool queued=item.client.countdown_seconds()>0;
        item.status=queued ? tr("Cancelled before sending") : tr("Stopped");
        if (!queued) item.status+=QStringLiteral("\n%1 s · 费用未知").arg(item.elapsed.elapsed()/1000.,0,'f',1);
        item.client.cancel();
        item.running=false;
        emit selection_history_changed();
      }
    }
  });
  connect(retry,&QPushButton::clicked,dialog,[=,this]{
    if (auto* g = selected(); g && window_ && window_->openai_target_session_id()==g->session) {
      send_selection(*g,prompt->toPlainText().trimmed());
      versions->setCurrentIndex(versions->count()-1);
    }
  });
  connect(choices, &QButtonGroup::idClicked, dialog, [=, this](int index) {
    auto* group = selected();
    const int version = versions->currentIndex();
    if (!group || version < 0 || version >= static_cast<int>(group->attempts.size()) ||
        !window_ || window_->openai_target_session_id() != group->session) return;
    auto& placed = group->attempts[version]->placed;
    if (!placed) return;
    if (placed->embedded) {
      if (window_->select_openai_variation(index, placed->layer_id)) placed->shown = index;
    } else {
      results_ = *placed;
      if (show_variation(index)) *placed = *results_;
    }
    display(false);
  });
  refresh(true);
  dialog->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
  dialog->show();
}
} // namespace patchy::ui
