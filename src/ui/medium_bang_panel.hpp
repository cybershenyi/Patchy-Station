#pragma once
#include "core/layer_metadata.hpp"
#include "ui/image_document_io.hpp"
#include "ui/script_engine.hpp"
#include "ui/text_find_replace.hpp"
#include "ui/text_layout.hpp"
#include "ui/ultimate_big_bang.hpp"
#include "ui/quick_training.hpp"
#include "ui/font_family_filters.hpp"
#include "ui/color_panel.hpp"
#include "ui/studio_paragraph_info.hpp"
#include <QStandardPaths>
#include <QRadioButton>
#include <QDir>
#include <QDateTime>
#include <QSaveFile>
#include <QDesktopServices>
#include <QColorDialog>
#include <QPointer>
#include <QUrl>
#include <QHideEvent>
#include <QCryptographicHash>
#include <QLockFile>
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QTimeEdit>
#include <QFontComboBox>
#include <QDialogButtonBox>
#include <QDialog>
#include <QCoreApplication>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QSaveFile>
#include <QScrollArea>
#include <QTabWidget>
#include <QTabBar>
#include <QScreen>
#include <QTableWidget>
#include <QTextBlock>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>
#include <set>

namespace patchy::ui {
class MediumPreview final : public QLabel {
public:
  QImage frame;
  void resizeEvent(QResizeEvent *event) override {
    QLabel::resizeEvent(event);
    updateFrame();
  }
  void updateFrame() {
    if (!frame.isNull())
      setPixmap(QPixmap::fromImage(
          frame.scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
  }
};
class MediumBangPanel final : public QDockWidget {
  Q_DECLARE_TR_FUNCTIONS(patchy::ui::MediumBangPanel)
public:
  using Run = ScriptEngineHost::TextRunInfo;
  struct Entry {
    LayerId id;
    QString text;
    QRect rect;
    QString paragraphs, raw;
    std::vector<Run> runs;
  };
  struct Input {
    qint64 session = -1;
    QString title;
    LayerId active{};
    std::vector<Entry> entries;
  };
  using Edit = std::function<bool(LayerId, QTextEdit &)>;
  std::function<Input()> read;
  std::function<qint64()> current;
  std::function<void(LayerId)> locate;
  std::function<const Document &()> source;
  std::function<int(const std::vector<LayerId> &, const Edit &)> commit;
  QLineEdit *device=new QLineEdit, *pageType=new QLineEdit;
  static QString libraryPath(){
    auto dir=qEnvironmentVariable("PATCHY_TRAINING_LIBRARY");
    if(dir.isEmpty())dir=QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)+"/Patchy/Training";
    return QDir(dir).filePath("pending");
  }
  FieldReview review;
  QWidget *reviewBox=new QWidget;
  QListWidget *suggestions=new QListWidget;
  QCheckBox *overlay=new QCheckBox("整组颜色叠加 / Color overlay");
  QPushButton *generate=nullptr;
  QLabel *scope=new QLabel;
  QColor tint=Qt::red;  // color-literal-ok: initial color overlay applied to the document
  QPointer<QAction> scanner;
  bool searching=false;
  bool hasText()const{return !data.entries.empty();}
  bool reviewIsCurrent() const {return current && current()==data.session;}
  bool reviewing()const{return !reviewBox->isHidden();}
  void leaveReview(){
    searching=false;
    review={};
    reviewBox->hide();layers->show();tabs->show();
    if(scanner && scanner->isChecked())scanner->trigger();
  }
  void hideEvent(QHideEvent* event) override {
    QDockWidget::hideEvent(event);
    QTimer::singleShot(0,this,[this]{if(!isVisible()&&reviewing())leaveReview();});
  }
  void startReview(){
    searching=true;review={};
    layers->hide();tabs->hide();reviewBox->show();
    suggestions->clear();generate->setEnabled(false);status->clear();
    scope->setText("正在分析整图… / Analyzing…");
    summary->setText("识别文字 / Recognize text");
    fitPage();
  }
  void showSuggestions(FieldReview incoming){
    if(!reviewing() || current()!=data.session)return;
    searching=false;
    review=std::move(incoming);
    fitPage();
    device->setText(review.device);pageType->setText(review.page);
    if(review.labels.isEmpty()){
      scope->setText(review.limited?"选区内未发现文字，请调整选区后重试。":"未发现文字 / No text found");
      return;
    }
    scope->setText(QString("%1  ·  %2 处建议\n%3  ·  %4").arg(review.limited?"仅选区":"全图")
        .arg(review.labels.size()).arg(review.device.isEmpty()?"机型待确认":review.device,
                                   review.page.isEmpty()?"页面待确认":review.page));
    QSignalBlocker block(suggestions);
    for(const auto& label:review.labels){
      auto* row=new QListWidgetItem(QString("%1      %2").arg(suggestions->count()+1,2,10,QChar(48)).arg(label),suggestions);row->setTextAlignment(Qt::AlignLeft|Qt::AlignVCenter);row->setCheckState(Qt::Unchecked);
      row->setToolTip(label);
    }
    generate->setText("生成文字图层 / Create layers");
  }
  void toggleSuggestion(int i){
    if(auto* row=suggestions->item(i)){
      if(editTime(i))return;
      row->setCheckState(row->checkState()==Qt::Checked?Qt::Unchecked:Qt::Checked);
    }
  }
  bool editTime(int index,bool full=false){
    if(!review.apply || current()!=data.session || index<0 || index>=review.labels.size())return false;
    const auto original=review.labels.at(index);
    static const QRegularExpression clock(QStringLiteral(R"((?<![0-9])([01]?[0-9]|2[0-3])([:：])([0-5][0-9])(?:[:：]([0-5][0-9]))?(?![0-9]))"));
    const auto m=clock.match(original);
    if(!m.hasMatch()&&!full)return false;
    suggestions->setCurrentRow(index);
    const auto owner=data.session;
    QDialog popup(this,Qt::Tool);
    popup.setWindowTitle("原位快改 / Quick edit");
    popup.setObjectName("bangTimeEditor");
    auto* box=new QVBoxLayout(&popup);
    auto* time=new QTimeEdit(QTime(m.captured(1).toInt(),m.captured(3).toInt(),m.captured(4).toInt()),&popup);
    const auto format=QString(m.captured(1).size()==1?"H:mm":"HH:mm")+(m.captured(4).isEmpty()?"":":ss");
    time->setDisplayFormat(format);
    auto* input=new QLineEdit(original,&popup);
    if(m.hasMatch()&&!full){box->addWidget(time);input->hide();}
    else {box->addWidget(input);time->hide();input->selectAll();}
    auto* align=new QComboBox(&popup);
    align->addItem("左对齐","left");align->addItem("居中","center");align->addItem("右对齐","right");
    align->setCurrentIndex(std::max(0,align->findData(review.alignments.value(index))));
    box->addWidget(align);
    auto* iosMixed=new QCheckBox("iOS 混排",&popup);
    auto* sfText=new QRadioButton("苹方 + SF Pro Text",&popup);
    auto* sfDisplay=new QRadioButton("苹方 + SF Pro Display",&popup);
    const bool pf=QFontDatabase::hasFamily("PingFang SC");
    sfText->setEnabled(pf && QFontDatabase::hasFamily("SF Pro Text"));
    sfDisplay->setEnabled(pf && QFontDatabase::hasFamily("SF Pro Display"));
    (sfText->isEnabled()?sfText:sfDisplay)->setChecked(true);
    iosMixed->setEnabled(sfText->isEnabled()||sfDisplay->isEnabled());
    iosMixed->setChecked(iosMixed->isEnabled() && review.system=="iOS" && !original.startsWith('+'));
    box->addWidget(iosMixed);
    box->addWidget(sfText);
    box->addWidget(sfDisplay);
    auto* useFont=new QCheckBox("指定字体 / Font",&popup);
    for(auto* radio:{sfText,sfDisplay})connect(radio,&QRadioButton::clicked,&popup,[iosMixed]{iosMixed->setChecked(true);});
    connect(useFont,&QCheckBox::toggled,&popup,[iosMixed](bool on){if(on)iosMixed->setChecked(false);});
    connect(iosMixed,&QCheckBox::toggled,&popup,[useFont](bool on){if(on)useFont->setChecked(false);});
    auto* font=new QFontComboBox(&popup);
    font->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    connect(font,&QFontComboBox::currentFontChanged,&popup,[useFont]{useFont->setChecked(true);});
    box->addWidget(useFont);
    const auto recent=stored_recent_font_families();
    if(!recent.isEmpty()){
      auto* list=new QComboBox(&popup);list->addItem("最近使用");list->addItems(recent);
      connect(list,&QComboBox::activated,&popup,[list,font,useFont](int i){
        if(i>0){font->setCurrentFont(QFont(list->itemText(i)));useFont->setChecked(true);}
      });
      box->addWidget(list);
    }
    box->addWidget(font);
    auto* actions=new QDialogButtonBox(QDialogButtonBox::Cancel,&popup);
    auto* write=actions->addButton("写入图层 / Apply",QDialogButtonBox::AcceptRole);
    write->setDefault(true);
    connect(actions,&QDialogButtonBox::accepted,&popup,&QDialog::accept);
    connect(actions,&QDialogButtonBox::rejected,&popup,&QDialog::reject);
    box->addWidget(actions);
    popup.setMinimumWidth(300);
    popup.adjustSize();
    const auto area=screen()->availableGeometry();
    const auto pos=QCursor::pos()+QPoint(0,14);
    popup.move(std::clamp(pos.x()-popup.width()/2,area.left(),std::max(area.left(),area.right()-popup.width())),
               std::clamp(pos.y(),area.top(),std::max(area.top(),area.bottom()-popup.height())));
    if(popup.exec()!=QDialog::Accepted || current()!=owner || !review.apply || review.labels.value(index)!=original)return true;
    auto text=input->text();
    if(text.trimmed().isEmpty())return true;
    if(m.hasMatch()&&!full)text.replace(m.capturedStart(),m.capturedLength(),time->time().toString(format).replace(":",m.captured(2)));
    const auto family=useFont->isChecked()?font->currentFont().family():QString();
    const QJsonObject options{{"batch",true},{"first",true},{"limited",review.limited},
      {"overlay",overlay->isChecked()},{"tint",tint.name()},{"western",family},{"iosMixed",iosMixed->isChecked()},{"iosVariant",sfDisplay->isChecked()?"display":"text"},{"timeText",text},{"defaultAlign",align->currentData().toString()}};
    const auto apply=review.apply;
    if(apply(index,options)){
      if(!family.isEmpty())record_recent_font_family(family);
      markWritten(index);
      status->setText("已写入图层 / Layer created");
    }else status->setText("请检查已有文字图层或重新识别 / Check existing layers or rescan");
    return true;
  }
  void markWritten(int i){
    auto* row=suggestions->item(i);
    if(!row)return;
    row->setCheckState(Qt::Unchecked);
    row->setData(Qt::UserRole,true);
    row->setForeground(suggestions->palette().highlight());
    if(!row->text().endsWith("   ✓"))row->setText(row->text()+"   ✓");
  }
  explicit MediumBangPanel(QWidget *owner, QAction *scan)
      : QDockWidget(tr("Ultimate Big Bang") + QStringLiteral(" · Beta"), owner) {
    setObjectName("mediumBangPanel");
    summary->setTextFormat(Qt::PlainText);
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    auto *root = new QWidget(this);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(root);
    setWidget(scroll);
    root->setMinimumWidth(362);
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(8,6,8,6);
    layout->setSpacing(6);
    layout->setAlignment(Qt::AlignTop);
    layout->setSizeConstraint(QLayout::SetMinimumSize);
    auto *head = new QHBoxLayout;
    layout->addLayout(head);
    head->addWidget(summary, 1);
    summary->setMinimumWidth(80);
    summary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto button = [this](QLayout *box, QString text, auto callback) {
      auto *b = new QPushButton(text);
      box->addWidget(b);
      connect(b, &QPushButton::clicked, this, callback);
      return b;
    };
    scanner=scan;
    auto rescan=[this]{
      leaveReview();refresh();
      if(scanner && current()>=0)scanner->trigger();
    };
    button(head, tr("Analyze again"),rescan);
    button(head,"导入训练库",[this]{
      const auto path=QFileDialog::getOpenFileName(this,"训练库",{},"JSON (*.json)");
      if(path.isEmpty())return;
      QFile file(path);
      if(!file.open(QIODevice::ReadOnly)||file.size()>16*1024*1024){status->setText("请选择 16 MB 以内的 JSON 文件");return;}
      const auto result=importQuickTraining(QJsonDocument::fromJson(file.readAll()).object());
      if(result.contains("error")){status->setText(result["error"].toString());return;}
      status->setText(QString("已导入 %1 个样本，重新识别后生效").arg(result["profiles"].toInt()));
    });
    layout->addWidget(reviewBox,1);
    auto *box=new QVBoxLayout(reviewBox);
    scope->setTextFormat(Qt::PlainText);
    scope->setWordWrap(true);box->addWidget(scope);
    auto *bulk=new QHBoxLayout;
    auto mark=[this](Qt::CheckState wanted){
      for(int i=0;i<suggestions->count();++i)suggestions->item(i)->setCheckState(wanted);
    };
    button(bulk,"全选 / All",[mark]{mark(Qt::Checked);});
    button(bulk,"清空 / None",[mark]{mark(Qt::Unchecked);});
    box->addLayout(bulk);
    suggestions->setObjectName("bangSuggestions");
    box->addWidget(suggestions,1);
    connect(suggestions,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem* item){
      editTime(suggestions->row(item),true);
    });
    auto *colors=new QHBoxLayout;
    overlay->setObjectName("bangOverlay");
    colors->addWidget(overlay,1);
    auto *swatch=new QPushButton("#ff0000");
    colors->addWidget(swatch);
    connect(swatch,&QPushButton::clicked,this,[this,swatch]{
      auto c=request_patchy_color(this,tint,"HSB");
      if(c){tint=*c;swatch->setText(c->name());overlay->setChecked(true);}
    });
    box->addLayout(colors);
    auto *western=new QComboBox;
    western->addItems({"自动匹配 / Auto","SF Pro Text","SF Pro Display"});
    western->setObjectName("bangWestern");
    box->addWidget(western);
    generate=button(box,"生成文字图层 / Create layers",[this,western]{
      if(searching||!review.apply||current()!=data.session)return;
      int made=0,requested=0;
      const auto apply=review.apply;
      for(int i=0;i<suggestions->count();++i){
        if(suggestions->item(i)->checkState()!=Qt::Checked)continue;
        ++requested;
        QJsonObject options{{"batch",true},{"first",made==0},{"limited",review.limited},
          {"overlay",overlay->isChecked()},{"tint",tint.name()},
          {"western",western->currentIndex()?western->currentText():QString()}};
        if(apply(i,options)){++made;markWritten(i);}
      }
      status->setText(QString("已生成 %1 / %2 个图层").arg(made).arg(requested));
    });
    generate->setObjectName("bangGenerate");
    button(box,"返回图层 / Back",[this]{leaveReview();refresh();});
    connect(suggestions,&QListWidget::itemChanged,this,[this](QListWidgetItem* row){
      if(review.highlight)review.highlight(suggestions->row(row),row->checkState()==Qt::Checked);
      int n=0;
      for(int i=0;i<suggestions->count();++i)n+=suggestions->item(i)->checkState()==Qt::Checked;
      generate->setEnabled(n>0);
      generate->setText(QString("生成 %1 个文字图层 / Create layers").arg(n));
    });
    reviewBox->hide();
    layers->setFixedHeight(40);
    layers->setObjectName("mediumLayers");
    layout->addWidget(layers);
    layout->addWidget(tabs);
    auto page = [this](QString title) {
      auto *w = new QWidget;
      tabs->addTab(w, title);
      return new QVBoxLayout(w);
    };
    auto *analysis = page(tr("Analysis"));
    detail->setWordWrap(true);
    detail->setTextFormat(Qt::PlainText);
    analysis->addWidget(detail);
    analysis->setAlignment(Qt::AlignTop);
    button(analysis, tr("Locate layer"), [this] {
      if (valid())
        locate(item().id);
    });
    button(analysis, tr("Recognize text on canvas"),rescan);

    auto *adjust = page(tr("Calibrate"));
    auto *row = new QHBoxLayout;
    adjust->addLayout(row);
    mode->addItems(
        {tr("Overlay"), tr("Original"), tr("Result"), tr("Difference")});
    row->addWidget(mode);
    row->addWidget(mixed, 1);
    reference->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    reference->setObjectName("mediumReference");
    adjust->addWidget(reference);
    connect(reference, &QComboBox::currentIndexChanged, this,
            [this] { render(); });
    preview->setMinimumSize(120, 64);
    preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    preview->setAlignment(Qt::AlignCenter);
    adjust->addWidget(preview, 2);
    table->setColumnCount(5);
    table->setHorizontalHeaderLabels(
        {tr("Text"), tr("Size"), tr("Tracking"), tr("Gap px"), tr("Shift px")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setMinimumSectionSize(36);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->setDefaultSectionSize(24);
    table->setMinimumHeight(90);
    adjust->addWidget(table, 3);
    auto *form = new QGridLayout;
    adjust->addLayout(form);
    for (auto *spin : {size, tracking, shift}) {
      spin->setRange(-9999, 9999);
      spin->setDecimals(6);
      spin->setMinimumWidth(70);
      spin->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }
    size->setMinimum(0.01);
    form->addWidget(fontName, 0, 0, 1, 2);
    form->addWidget(bold, 0, 2);
    const QStringList labels = {tr("Size"), tr("Tracking"), tr("Shift px")};
    int col = 0;
    for (auto *spin : {size, tracking, shift}) {
      form->addWidget(new QLabel(labels[col]), 1, col);
      form->addWidget(spin, 2, col++);
    }
    applyRun =
        button(adjust, tr("Apply to selected run"), [this] { calibrate(); });
    auto *train = page(tr("Samples"));
    auto *note = new QLabel(
        tr("Only checked text layers and their image crops are saved locally. "
           "Check the crops for private information before sharing."));
    note->setWordWrap(true);
    train->addWidget(note);
    train->addWidget(count);
    auto *identity=new QFormLayout;
    device->setObjectName("sampleDevice");pageType->setObjectName("samplePage");
    device->setPlaceholderText("未知机型");pageType->setPlaceholderText("未分类");
    identity->addRow("设备 / Device",device);identity->addRow("页面 / Page",pageType);
    train->addLayout(identity);
    submit=button(train,"提交到本地训练库 / Submit locally",[this]{
      QDir dir(libraryPath());
      if(!dir.mkpath(".")){status->setText("无法创建本地训练目录");return;}
      QLockFile lock(dir.filePath(".submit.lock"));
      if(!lock.tryLock(100)){status->setText("训练库正忙，请重试");return;}
      auto clean=[](QString text,QString fallback){
        text=text.simplified().left(48);text.replace(QRegularExpression(R"([^A-Za-z0-9一-鿿_. -])"),"_");
        return text.isEmpty()?fallback:text;
      };
      const auto name=clean(device->text(),"未知机型")+"_"+clean(pageType->text(),"未分类")+"_"+
        QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
      auto file=name+".json";
      for(int n=2;dir.exists(file);++n)file=name+"_"+QString::number(n)+".json";
      if(saveSample(dir.filePath(file))){
        status->setText("已入库 · 待审核  "+file);
        submit->setEnabled(false);
      }
    });
    submit->setObjectName("submitTraining");
    button(train,"打开待审核目录 / Open folder",[]{
      QDir dir(libraryPath());if(dir.mkpath("."))QDesktopServices::openUrl(QUrl::fromLocalFile(dir.absolutePath()));
    });
    train->setAlignment(Qt::AlignTop);
    button(train, tr("Clear selection"), [this] {
      for (int i = 0; i < layers->count(); ++i)
        layers->item(i)->setCheckState(Qt::Unchecked);
    });
    save = button(train, tr("Save training sample…"), [this] {
      const auto path = QFileDialog::getSaveFileName(
          this, tr("Save training sample…"), "sample.json", "JSON (*.json)");
      if (!path.isEmpty())
        saveSample(path.endsWith(".json", Qt::CaseInsensitive)
                       ? path
                       : path + ".json");
    });
    auto *link = page(tr("Linked edits"));
    link->addWidget(
        new QLabel(tr("Replace the entire source text in checked rows")));
    link->addWidget(value);
    link->addWidget(follow, 1);
    auto *actions = new QHBoxLayout;
    link->addLayout(actions);
    button(actions, tr("Cancel"), [this] { resetLinks(); });
    applyLinks = button(actions, tr("Apply"), [this] { linkEdits(); });
    status->setWordWrap(true);
    layout->addWidget(status);
    connect(layers, &QListWidget::currentRowChanged, this,
            [this] { select(); });
    connect(layers, &QListWidget::itemChanged, this, [this] { updateCount(); });
    connect(mode, &QComboBox::currentIndexChanged, this, [this] { render(); });
    connect(tabs, &QTabWidget::currentChanged, this, [this] { render(); fitPage(); });
    connect(layers,&QListWidget::currentRowChanged,this,[this]{fitPage();});
    connect(table, &QTableWidget::currentCellChanged, this,
            [this] { loadRun(); });
    connect(value, &QLineEdit::textChanged, this, [this] { updateLinks(); });
    connect(follow, &QListWidget::itemChanged, this, [this] { updateLinks(); });
    value->setObjectName("mediumValue");
    follow->setObjectName("mediumFollow");
    shift->setObjectName("mediumShift");
    applyRun->setObjectName("mediumApplyRun");
    applyLinks->setObjectName("mediumApplyLinks");
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
      if (isVisible() && !busy && current && current() != data.session)
        refresh();
    });
    timer->start(350);
  }

  void refresh() {
    if (busy)
      return;
    std::set<LayerId> keep;
    for (int i = 0; i < layers->count(); ++i)
      if (checked(i))
        keep.insert(data.entries[i].id);
    const auto old = data.session;
    if(current()!=old){
      if(reviewing())leaveReview();
      device->clear();pageType->clear();
    }
    data = read();
    {
      QSignalBlocker guard(reference);
      auto last = reference->currentData();
      reference->clear();
      reference->addItem(tr("Original"), qulonglong(0));
      if (data.session != -1) {
        const auto &doc = source();
        auto visit = [&](auto &&self, const auto &stack) -> void {
          for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
            if (it->kind() == LayerKind::Pixel && !it->pixels().empty() &&
                std::none_of(data.entries.begin(), data.entries.end(),
                             [&](const auto &e) { return e.id == it->id(); }))
              reference->addItem(tr("Original") + " · " +
                                     QString::fromStdString(it->name()),
                                 qulonglong(it->id()));
            self(self, it->children());
          }
        };
        visit(visit, doc.layers());
        if (old == data.session && reference->findData(last) >= 0)
          reference->setCurrentIndex(reference->findData(last));
        else if (reference->count() > 1)
          reference->setCurrentIndex(reference->count()-1);
      }
    }
    int focus = 0;
    {
      QSignalBlocker block(layers);
      layers->clear();
      for (const auto &e : data.entries) {
        if (e.id == data.active)
          focus = layers->count();
        auto *l = new QListWidgetItem(e.text.simplified(), layers);
        l->setCheckState(old == data.session && keep.count(e.id)
                             ? Qt::Checked
                             : Qt::Unchecked);
      }
    }
    status->clear();
    layers->setCurrentRow(layers->count() ? focus : -1);
    if (!layers->count())
      select();
    updateCount();
    fitPage();
  }

private:
  void fitPage() {
    QTimer::singleShot(0,this,[this]{
      if (!isVisible()) return;
      if (reviewing()) {
        suggestions->setFixedHeight(std::min(std::max(130,screen()->availableGeometry().height()-440),std::clamp(suggestions->count(),5,24)*std::max(26,suggestions->sizeHintForRow(0))+6));
      } else {
      layers->setFixedHeight(std::clamp(layers->count(),1,5)*std::max(28,layers->sizeHintForRow(0))+6);
      auto* page=tabs->currentWidget();
      if (!page) return;
      for (int i=0;i<tabs->count();++i)
        tabs->widget(i)->setSizePolicy(QSizePolicy::Preferred,i==tabs->currentIndex()?QSizePolicy::Preferred:QSizePolicy::Ignored);
      const int content=std::max(page->sizeHint().height(),page->heightForWidth(std::max(360,tabs->width()-6)));
      tabs->setFixedHeight(content+tabs->tabBar()->sizeHint().height()+10);
      }
      auto* root=static_cast<QScrollArea*>(widget())->widget();
      root->layout()->activate();
      auto* dock=qobject_cast<QDockWidget*>(window());
      if (!dock || !dock->isFloating() || dock->objectName()!="studio.bigBangDock") return;
      const auto area=dock->screen()->availableGeometry().adjusted(6,6,-6,-6);
      const int chrome=std::max(70,dock->height()-height());
      const int w=std::min(area.width(),std::max({440,dock->width(),root->minimumSizeHint().width()+18}));
      dock->resize(w,std::min(area.height()-32,root->layout()->totalMinimumSize().height()+chrome+20));
      auto f=dock->frameGeometry();
      dock->move(std::clamp(f.x(),area.left(),std::max(area.left(),area.right()-f.width()+1)),
                 std::clamp(f.y(),area.top(),std::max(area.top(),area.bottom()-f.height()+1)));
    });
  }
  QPushButton *submit=nullptr;
  Input data;
  bool busy = false;
  QLabel *summary = new QLabel, *detail = new QLabel, *mixed = new QLabel,
         *count = new QLabel, *status = new QLabel;
  QTabWidget *tabs = new QTabWidget;
  QListWidget *layers = new QListWidget, *follow = new QListWidget;
  MediumPreview *preview = new MediumPreview;
  QComboBox *mode = new QComboBox, *reference = new QComboBox;
  QTableWidget *table = new QTableWidget;
  QLineEdit *fontName = new QLineEdit, *value = new QLineEdit;
  QCheckBox *bold = new QCheckBox(tr("Bold"));
  QDoubleSpinBox *size = new QDoubleSpinBox, *tracking = new QDoubleSpinBox,
                 *shift = new QDoubleSpinBox;
  QPushButton *applyRun, *applyLinks, *save;
  bool valid() const {
    return current() == data.session && layers->currentRow() >= 0 &&
           layers->currentRow() < int(data.entries.size());
  }
  const Entry &item() const { return data.entries[layers->currentRow()]; }
  bool checked(int i) const {
    return layers->item(i)->checkState() == Qt::Checked;
  }
  void updateCount() {
    int n = 0;
    for (int i = 0; i < layers->count(); ++i)
      n += checked(i);
    count->setText(tr("%1 of %2 selected").arg(n).arg(layers->count()));
    summary->setText(count->text() + "  ·  " + data.title);
    summary->setToolTip(data.title);
    save->setEnabled(n > 0);
    submit->setEnabled(n>0);
  }
  static QString num(double v) { return QString::number(v, 'g', 9); }
  void select() {
    status->clear();
    table->setRowCount(0);
    preview->frame = {};
    preview->clear();
    mixed->clear();
    detail->clear();
    tabs->setTabEnabled(1, valid());
    tabs->setTabEnabled(3, valid());
    resetLinks();
    if (!valid()) {
      detail->setText(tr("No editable text layers. Try canvas recognition."));
      return;
    }
    const auto &e = item();
    detail->setText(e.text.left(100) + "\n" +
                    tr("Position %1, %2  ·  %3 × %4 px")
                        .arg(e.rect.x())
                        .arg(e.rect.y())
                        .arg(e.rect.width())
                        .arg(e.rect.height()));
    bool varies = false;
    for (const auto &r : e.runs) {
      const int i = table->rowCount();
      table->insertRow(i);
      varies |= r.baseline_shift != e.runs.front().baseline_shift;
      const QStringList cells = {r.text, num(r.size), num(r.tracking),
                                 num(r.tracking_pixels), num(r.baseline_shift)};
      for (int j = 0; j < cells.size(); ++j) {
        auto *c = new QTableWidgetItem(cells[j]);
        c->setToolTip(cells[j]);
        table->setItem(i, j, c);
      }
    }
    if (!e.runs.empty()) {
      const auto &r = e.runs.front();
      mixed->setText(varies ? tr("Mixed") : num(r.baseline_shift) + " px");
      detail->setText(detail->text() + "\n\n" + r.family + "  " + r.style +
                      "  " + num(r.size) + " px\n" + tr("Tracking") + "  " +
                      num(r.tracking) + "  /  " + num(r.tracking_pixels) +
                      " px\n" + tr("Shift px") + "  " + mixed->text());
      table->setCurrentCell(0, 0);
    }
    loadRun();
    render();
  }
  void loadRun() {
    const int i = table->currentRow();
    applyRun->setEnabled(valid() && i >= 0 && i < int(item().runs.size()));
    if (!applyRun->isEnabled())
      return;
    const auto &r = item().runs[i];
    fontName->setText(r.family);
    bold->setChecked(r.bold);
    size->setValue(r.size);
    tracking->setValue(r.tracking);
    shift->setValue(r.baseline_shift);
  }
  struct Comparison {
    QRect rect;
    QImage original, result, diff;
  };
  Comparison compare(const Entry &e) {
    auto doc = source();
    const auto area = e.rect.adjusted(-12, -12, 12, 12)
                          .intersected(QRect(0, 0, doc.width(), doc.height()));
    if (area.isEmpty() || qint64(area.width()) * area.height() > 16000000)
      return {};
    QImage a, b;
    const auto ref = reference->currentData().toULongLong();
    if (ref) {
      const auto *base = std::as_const(doc).find_layer(ref);
      const auto *target = std::as_const(doc).find_layer(e.id);
      if (!base || !target)
        return {};
      Layer background = *base, text = *target;
      background.set_visible(true);
      text.set_visible(true);
      doc.layers().clear();
      doc.layers().push_back(std::move(background));
      a = qimage_from_document_rect(doc, area, true);
      doc.layers().push_back(std::move(text));
      b = qimage_from_document_rect(doc, area, true);
    } else {
      set_bigbang_view(doc, BigBangView::Original);
      auto *layer = doc.find_layer(e.id);
      if (!layer)
        return {};
      layer->set_visible(false);
      a = qimage_from_document_rect(doc, area, true);
      set_bigbang_view(doc, BigBangView::Edit);
      doc.find_layer(e.id)->set_visible(true);
      b = qimage_from_document_rect(doc, area, true);
    }
    if (a.isNull() || a.size() != b.size())
      return {};
    auto diff = a.copy();
    QPainter p(&diff);
    p.setCompositionMode(QPainter::CompositionMode_Difference);
    p.drawImage(0, 0, b);
    p.end();
    return {area, a, b, diff};
  }
  void render() {
    if (!valid() || tabs->currentIndex() != 1)
      return;
    auto c = compare(item());
    QImage img = mode->currentIndex() == 3   ? c.diff
                 : mode->currentIndex() == 2 ? c.result
                                             : c.original;
    if (img.isNull()) {
      preview->setText(tr("Preview unavailable"));
      return;
    }
    if (mode->currentIndex() == 0) {
      QPainter p(&img);
      p.setOpacity(0.5);
      p.drawImage(0, 0, c.result);
    }
    preview->frame = img;
    preview->updateFrame();
  }
  static QString png(const QImage &image) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "PNG"))
      return {};
    return QString::fromLatin1(bytes.toBase64());
  }

public:
  bool saveSample(const QString &path) {
    if (!fresh())
      return false;
    QJsonArray samples;
    for (int i = 0; i < layers->count(); ++i) {
      if (!checked(i))
        continue;
      const auto &e = data.entries[i];
      auto c = compare(e);
      if (c.original.isNull()) {
        status->setText(tr("Preview unavailable"));
        return false;
      }
      QJsonArray runs;
      int offset = 0;
      for (const auto &r : e.runs) {
        runs.append(QJsonObject{{"start", offset},
                                {"length", int(r.text.size())},
                                {"text", r.text},
                                {"font", r.family},
                                {"style", r.style},
                                {"size", r.size},
                                {"bold", r.bold},
                                {"italic", r.italic},
                                {"color", r.color},
                                {"tracking", r.tracking},
                                {"trackingPx", r.tracking_pixels},
                                {"baselineShift", r.baseline_shift}});
        offset += r.text.size();
      }
      const auto bounds = [](QRect a) {
        return QJsonArray{a.x(), a.y(), a.width(), a.height()};
      };
      samples.append(QJsonObject{
          {"id", QString::number(e.id)},
          {"text", e.text},
          {"runs", runs},
          {"referenceLayer", reference->currentData().toString()},
          {"alignment", e.paragraphs.section('\n', 1, 1).section('\t', 2, 2)},
          {"bounds", bounds(e.rect)},
          {"paragraphRuns", e.paragraphs},
          {"paragraphs",studio_paragraph_info(e.paragraphs,e.text)},
          {"crop", bounds(c.rect)},
          {"originalPng", png(c.original)},
          {"resultPng", png(c.result)},
          {"differencePng", png(c.diff)}});
    }
    if (samples.isEmpty())
      return false;
    const auto bytes =
        QJsonDocument(QJsonObject{{"schema", "patchy.text-samples/1"},
                                  {"device",device->text().trimmed()},{"pageType",pageType->text().trimmed()},
                                  {"submittedAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
                                  {"width", source().width()},
                                  {"height", source().height()},
                                  {"layers", samples}})
            .toJson(QJsonDocument::Compact);
    QSaveFile file(path);
    bool ok = file.open(QIODevice::WriteOnly) &&
              file.write(bytes) == bytes.size() && file.commit();
    status->setText(ok ? tr("Sample saved") : file.errorString());
    return ok;
  }

private:
  bool fresh() {
    if (!valid() || busy)
      return false;
    const auto now = read();
    if (now.session == data.session &&
        now.entries.size() == data.entries.size() &&
        std::equal(now.entries.begin(), now.entries.end(), data.entries.begin(),
                   [](const Entry &a, const Entry &b) {
                     return a.id == b.id && a.text == b.text &&
                            a.rect == b.rect && a.paragraphs == b.paragraphs &&
                            a.raw == b.raw;
                   }))
      return true;
    status->setText(tr("Document changed. Analyze again."));
    return false;
  }
  void apply(const std::vector<LayerId> &ids, const Edit &edit) {
    if (ids.empty() || !fresh())
      return;
    busy = true;
    const auto changed = commit(ids, edit);
    busy = false;
    refresh();
    status->setText(tr("Updated %1 of %2 layers").arg(changed).arg(ids.size()));
  }
  void calibrate() {
    if (!valid() || table->currentRow() < 0 ||
        table->currentRow() >= int(item().runs.size()))
      return;
    const auto &e = item();
    int start = 0;
    for (int i = 0; i < table->currentRow(); ++i)
      start += e.runs[i].text.size();
    const auto r = e.runs[table->currentRow()];
    apply({e.id}, [&](LayerId, QTextEdit &editor) {
      if (editor.toPlainText() != e.text || r.text.isEmpty())
        return false;
      QTextCursor cursor(editor.document());
      cursor.setPosition(start);
      cursor.setPosition(start + int(r.text.size()), QTextCursor::KeepAnchor);
      auto format = cursor.charFormat();
      const auto family = fontName->text().trimmed();
      if (!family.isEmpty() && family != r.family) {
        format.setFontFamilies({family});
        format.setProperty(kTextDisplayFamilyFormatProperty, family);
        format.clearProperty(kTextStyleNameFormatProperty);
      }
      if (r.bold != bold->isChecked())
        format.setFontWeight(bold->isChecked() ? QFont::Bold : QFont::Normal);
      if (std::abs(size->value() - r.size) > 0.00000051) {
        format.setProperty(kTextExactSizeFormatProperty, size->value());
        format.setProperty(QTextFormat::FontPixelSize,
                           qMax(1, qRound(size->value())));
      }
      if (std::abs(tracking->value() - r.tracking) > 0.00000051) {
        format.setProperty(kTextTrackingFormatProperty, tracking->value());
        format.clearProperty(kTextTrackingPixelsFormatProperty);
      }
      refresh_text_format_tracking(format, size->value());
      format.setProperty(kTextBaselineShiftFormatProperty, shift->value());
      cursor.setCharFormat(format);
      return true;
    });
  }
  void resetLinks() {
    QSignalBlocker guard(follow);
    follow->clear();
    if (!valid())
      return;
    const auto key = item().text;
    value->setText(key);
    for (int i = 0; i < int(data.entries.size()); ++i) {
      const auto &e = data.entries[i];
      if (i == layers->currentRow() || key.trimmed().isEmpty() ||
          e.text.count(key) != 1)
        continue;
      auto *row = new QListWidgetItem(follow);
      row->setData(Qt::UserRole, i);
      row->setCheckState(Qt::Unchecked);
    }
    updateLinks();
  }
  void updateLinks() {
    if (!valid())
      return;
    QSignalBlocker guard(follow);
    int n = 1;
    for (int i = 0; i < follow->count(); ++i) {
      auto *row = follow->item(i);
      const auto text = data.entries[row->data(Qt::UserRole).toInt()].text;
      const bool on = row->checkState() == Qt::Checked;
      n += on;
      row->setText(text + (on ? "  →  " + QString(text).replace(item().text,
                                                                value->text())
                              : QString()));
      row->setToolTip(row->text());
    }
    applyLinks->setText(tr("Apply to %1").arg(n));
    applyLinks->setEnabled(
        !value->text().isEmpty() && value->text() != item().text &&
        !item().text.trimmed().isEmpty() && !item().text.contains('\n'));
  }
  void linkEdits() {
    if (!valid())
      return;
    std::vector<LayerId> ids{item().id};
    for (int i = 0; i < follow->count(); ++i) {
      const auto *row = follow->item(i);
      if (row->checkState() == Qt::Checked)
        ids.push_back(data.entries[row->data(Qt::UserRole).toInt()].id);
    }
    const auto before = item().text, after = value->text();
    apply(ids, [&](LayerId, QTextEdit &editor) {
      const auto pos = editor.toPlainText().indexOf(before);
      if (pos < 0)
        return false;
      if (before.size() == after.size() &&
          !before.contains(QRegularExpression("[^\\x{20}-\\x{7e}]")) &&
          !after.contains(QRegularExpression("[^\\x{20}-\\x{7e}]"))) {
        for (int i = int(before.size()) - 1; i >= 0; --i)
          if (before[i] != after[i])
            replace_text_range(*editor.document(), int(pos) + i, 1,
                               after.mid(i, 1));
      } else
        replace_text_range(*editor.document(), int(pos), int(before.size()),
                           after);
      return true;
    });
  }
};
} // namespace patchy::ui
