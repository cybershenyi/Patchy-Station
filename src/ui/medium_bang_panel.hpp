#pragma once
#include "ui/theme_qss.hpp"
#include <QToolButton>
#include <QButtonGroup>
#include <QStyle>
#include <QMenu>
#include <QSignalBlocker>
#include "ui/app_settings.hpp"
#include <QSpinBox>
#include <QScreen>
#include <QGuiApplication>
#include <QAbstractItemView>
#include "core/layer_metadata.hpp"
#include "ui/image_document_io.hpp"
#include "ui/script_engine.hpp"
#include "ui/text_find_replace.hpp"
#include "ui/text_layout.hpp"
#include "ui/ultimate_big_bang.hpp"
#include "ui/quick_training.hpp"
#include "ui/font_family_filters.hpp"
#include "ui/font_display_names.hpp"
#include <QCompleter>
#include <QStringListModel>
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
#include <QDateEdit>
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
  QPointer<QDialog> quick;
  QHash<int,QJsonObject> drafts;
  std::function<void()> saveDraft;
  void closeQuick() {
    if(quick)quick->reject();
    saveDraft={};
  }
  void clearQuick(){
    closeQuick();
    drafts.clear();
  }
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
    clearQuick();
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
    clearQuick();
    searching=true;review={};
    layers->hide();tabs->hide();reviewBox->show();
    suggestions->clear();generate->setEnabled(false);status->clear();
    scope->setText("正在分析整图… / Analyzing…");
    summary->setText("正在识别…");
    fitPage();
  }
  void showSuggestions(FieldReview incoming){
    if(!reviewing() || current()!=data.session)return;
    searching=false;
    review=std::move(incoming);
    if(auto* f=findChild<QToolButton*>("bangFrames");f&&review.boxes)review.boxes(!f->isChecked());
    fitPage();
    device->setText(review.device);pageType->setText(review.page);
    if(review.labels.isEmpty()){
      scope->setText(review.limited?"选区内未发现文字，请调整选区后重试。":"未发现文字 / No text found");
      return;
    }
    scope->setText(QString("识别结果   %1 行").arg(review.labels.size()));
    summary->setText(review.limited?"选区":"全图");
    summary->setToolTip(review.device+"  "+review.page);
    QSignalBlocker block(suggestions);
    for(const auto& label:review.labels){
      auto* row=new QListWidgetItem(QString("%1      %2").arg(suggestions->count()+1,2,10,QChar(48)).arg(label),suggestions);row->setTextAlignment(Qt::AlignLeft|Qt::AlignVCenter);row->setCheckState(Qt::Unchecked);
      row->setToolTip(label);
    }
    generate->setText("写入图层");
  }
  void toggleSuggestion(int i){
    if(auto* row=suggestions->item(i)){
      if(!(QGuiApplication::keyboardModifiers() & (Qt::ShiftModifier|Qt::ControlModifier|Qt::MetaModifier))){
        if(editTime(i))return;
      }
      row->setCheckState(row->checkState()==Qt::Checked?Qt::Unchecked:Qt::Checked);
    }
  }
  bool editTime(int index,bool full=false){
    if(!review.apply || current()!=data.session || index<0 || index>=review.labels.size())return false;
    const auto original=review.labels.at(index);
    static const QRegularExpression clock(QStringLiteral(R"((?<![0-9])([01]?[0-9]|2[0-3])([:：])([0-5][0-9])(?:[:：]([0-5][0-9]))?(?![0-9]))"));
    const auto m=clock.match(original);
    if(quick && saveDraft)saveDraft();
    closeQuick();
    const auto initial=review.preview?review.preview(index,{}):QJsonObject{};
    if(initial.isEmpty()){status->setText("请重新识别或检查已有图层 / Check layers or rescan");return true;}
    const auto draft=drafts.value(index);
    suggestions->setCurrentRow(index);
    const auto owner=data.session;
    quick=new QDialog(this,Qt::Tool);
    auto& popup=*quick;
    popup.setAttribute(Qt::WA_DeleteOnClose);
    popup.setModal(false);
    popup.setWindowTitle("原位快改");
    popup.setObjectName("bangTimeEditor");
    auto* box=new QVBoxLayout(&popup);
    box->setContentsMargins(14,12,14,12);
    box->setSpacing(9);
    set_themed_style(popup,"QDialog#bangTimeEditor QPushButton, QDialog#bangTimeEditor QToolButton {min-height:24px; padding:2px 7px; border-radius:5px; border:1px solid palette(mid);}"
      "QDialog#bangTimeEditor QPushButton:hover,QDialog#bangTimeEditor QToolButton:hover {border-color:palette(highlight);}"
      "QDialog#bangTimeEditor QToolButton:checked,QDialog#bangTimeEditor QPushButton#bangCommit:enabled {background:@accent; color:@text_on_accent;border-color:@accent;}"
      "QDialog#bangTimeEditor QComboBox,QDialog#bangTimeEditor QSpinBox {min-height:26px;}");
    auto* time=new QTimeEdit(QTime(m.captured(1).toInt(),m.captured(3).toInt(),m.captured(4).toInt()),&popup);
    const auto format=QString(m.captured(1).size()==1?"H:mm":"HH:mm")+(m.captured(4).isEmpty()?"":":ss");
    time->setDisplayFormat(format);
    auto* input=new QLineEdit(draft.value("timeText").toString(original),&popup);
    input->setObjectName("bangDraft");
    if(!draft.isEmpty()){
      const auto changed=clock.match(input->text());
      if(changed.hasMatch())time->setTime(QTime(changed.captured(1).toInt(),changed.captured(3).toInt(),changed.captured(4).toInt()));
    }
    static const QRegularExpression datePattern(QStringLiteral(R"((?<![0-9])([12][0-9]{3})([-./年])([0-9]{1,2})([-./月])([0-9]{1,2})(?![0-9]))"));
    const QString base=input->text();
    const auto dateMatch=datePattern.match(base);
    const QDate parsed(dateMatch.captured(1).toInt(),dateMatch.captured(3).toInt(),dateMatch.captured(5).toInt());
    auto* date=new QDateEdit(&popup);
    date->setObjectName("bangDate");
    date->setDateRange(QDate(1000,1,1),QDate(2999,12,31));
    if(parsed.isValid())date->setDate(parsed);
    const QString pattern=QString("yyyy")+dateMatch.captured(2)+(dateMatch.captured(3).size()==2?"MM":"M")
        +dateMatch.captured(4)+(dateMatch.captured(5).size()==2?"dd":"d");
    if(parsed.isValid())date->setDisplayFormat(pattern);
    auto* whole=new QPushButton("整行 / Full line",&popup);
    whole->setAutoDefault(false);
    auto* fields=new QHBoxLayout;
    fields->addWidget(time,1);fields->addWidget(date,1);fields->addWidget(whole);
    box->addLayout(fields);
    box->addWidget(input);
    input->setMinimumHeight(32);
    auto* origRow=new QHBoxLayout;
    auto* caption=new QLabel(&popup);
    caption->setTextFormat(Qt::PlainText);
    caption->setToolTip(original);
    caption->setText("原文   "+caption->fontMetrics().elidedText(original,Qt::ElideRight,224));
    set_themed_style(*caption,"color:@text_secondary");
    origRow->addWidget(caption,1);
    auto* reset=new QPushButton("还原",&popup);
    reset->setAutoDefault(false);
    origRow->addWidget(reset);
    box->addLayout(origRow);
    const auto stamp=clock.match(base);
    const bool clockOnly=!full && stamp.hasMatch() && m.hasMatch();
    const bool dateOnly=!full && !clockOnly && parsed.isValid();
    date->setVisible(dateOnly);time->setVisible(clockOnly);
    whole->setVisible(dateOnly||clockOnly);
    input->setVisible(!dateOnly&&!clockOnly);
    input->selectAll();
    auto syncText=[=]{
      QString line=base;
      if(!time->isHidden())
        line.replace(stamp.capturedStart(),stamp.capturedLength(),time->time().toString(format).replace(":",stamp.captured(2)));
      else if(!date->isHidden())
        line.replace(dateMatch.capturedStart(),dateMatch.capturedLength(),date->date().toString(pattern));
      else return;
      input->setText(line);
    };
    connect(time,&QTimeEdit::timeChanged,&popup,syncText);
    connect(date,&QDateEdit::dateChanged,&popup,syncText);
    connect(whole,&QPushButton::clicked,&popup,[=]{
      date->hide();time->hide();whole->hide();input->show();input->selectAll();input->setFocus();
    });
    auto *styleRow=new QHBoxLayout;
    auto *swatch=new QPushButton(&popup);
    swatch->setObjectName("bangInkColor");
    swatch->setFixedSize(82,30);swatch->setAutoDefault(false);
    auto paintColor=[swatch](QColor color){
      swatch->setText(color.name());
      swatch->setStyleSheet(QString("QPushButton {background:%1;color:%2;border:1px solid palette(mid);border-radius:4px;}").arg(color.name(),color.lightness()<128?"white":"black"));
    };
    paintColor(QColor(draft["color"].toString(initial["color"].toString())));

    auto* px=new QSpinBox(&popup);
    px->setRange(1,4096);px->setSuffix(" px");
    const int savedSize=draft["pixelSize"].toInt();
    px->setValue(savedSize>0?savedSize:initial["size"].toInt(16));
    px->setFixedWidth(87);
    box->addLayout(styleRow);
    auto* align=new QComboBox(&popup);
    align->addItem("左对齐","left");align->addItem("居中","center");align->addItem("右对齐","right");
    align->setCurrentIndex(std::max(0,align->findData(draft["defaultAlign"].toString(review.alignments.value(index)))));
    align->hide();
    auto* weight=new QComboBox(&popup);
    weight->setObjectName("bangWeight");
    for(auto name:{"Thin","Extra Light","Light","Regular","Medium","Semibold","Bold","Heavy","Black"}){
      int n=(weight->count()+1)*100;
      weight->addItem(QString::number(n)+"   "+name,n);
    }
    weight->setCurrentIndex(std::clamp(qRound(draft["weight"].toDouble(initial["weight"].toInt(400))/100.)-1,0,8));
    auto* autoFit=new QPushButton("自动匹配",&popup);
    autoFit->setAutoDefault(false);
    auto* weights=new QHBoxLayout;
    weights->addWidget(new QLabel("字重",&popup));weights->addWidget(weight,1);weights->addWidget(autoFit);
    box->addLayout(weights);
    auto* alignment=new QHBoxLayout;
    alignment->addWidget(new QLabel("对齐",&popup));
    auto* group=new QButtonGroup(&popup);
    for(int i=0;i<3;++i){
      auto* icon=new QToolButton(&popup);
      icon->setObjectName("bangAlignment"+QString::number(i));
      icon->setCheckable(true);
      icon->setToolTip(align->itemText(i));icon->setAccessibleName(icon->toolTip());
      auto paint=[icon,i]{
        QPixmap pm(40,40);pm.fill(Qt::transparent);QPainter pen(&pm);
        pen.setPen(QPen(icon->palette().color(icon->isChecked()?QPalette::HighlightedText:QPalette::ButtonText),3));
        for(int j=0;j<4;++j){
          int width=j%2?18:30,start=5+i*(30-width)/2;
          pen.drawLine(start,7+8*j,start+width,7+8*j);
        }
        pen.end();pm.setDevicePixelRatio(2);icon->setIcon(QIcon(pm));
      };
      group->addButton(icon,i);alignment->addWidget(icon);
      icon->setChecked(i==align->currentIndex());paint();
      connect(icon,&QToolButton::toggled,&popup,[=](bool on){paint();if(on)align->setCurrentIndex(i);});
    }
    alignment->addStretch();
    box->addLayout(alignment);
    auto* iosMixed=new QCheckBox("iOS 混排",&popup);
    auto* sfText=new QRadioButton("苹方 + SF Pro Text",&popup);
    auto* sfDisplay=new QRadioButton("苹方 + SF Pro Display",&popup);
    const bool pf=QFontDatabase::hasFamily("PingFang SC");
    sfText->setEnabled(pf && QFontDatabase::hasFamily("SF Pro Text"));
    sfDisplay->setEnabled(pf && QFontDatabase::hasFamily("SF Pro Display"));
    (sfText->isEnabled()?sfText:sfDisplay)->setChecked(true);
    iosMixed->setEnabled(sfText->isEnabled()||sfDisplay->isEnabled());
    iosMixed->setChecked(iosMixed->isEnabled() && initial["mixed"].toBool());
    alignment->addWidget(iosMixed);
    sfText->hide();sfDisplay->hide();
    auto* variant=new QComboBox(&popup);variant->addItems({"Text","Display"});
    alignment->addWidget(variant);
    auto* useFont=new QCheckBox("指定字体 / Font",&popup);
    for(auto* radio:{sfText,sfDisplay})connect(radio,&QRadioButton::clicked,&popup,[iosMixed]{iosMixed->setChecked(true);});
    connect(useFont,&QCheckBox::toggled,&popup,[iosMixed](bool on){if(on)iosMixed->setChecked(false);});
    connect(iosMixed,&QCheckBox::toggled,&popup,[useFont](bool on){if(on)useFont->setChecked(false);});
    auto* font=new QFontComboBox(&popup);
    const auto savedFamily=draft["western"].toString();
    font->setCurrentFont(QFont(savedFamily.isEmpty()?initial["family"].toString():savedFamily));
    font->setMinimumWidth(130);
    font->setMinimumHeight(30);
    font->setMaxVisibleItems(18);
    auto* fontSuggestions = new QStringListModel(font);
    auto* search = new QCompleter(fontSuggestions,font);
    search->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    search->setMaxVisibleItems(18);
    font->setCompleter(nullptr);
    search->setWidget(font->lineEdit());
    connect(font->lineEdit(),&QLineEdit::textEdited,font,[font,fontSuggestions,search](const QString& input){
      const auto query=input.trimmed();
      QStringList matches;
      const auto aliases=font_app_search_families(query);
      const auto brand=font_brand_search_family(query);
      for(int i=0;i<font->count();++i){
        const auto family=font->itemText(i);
        if (family.contains(query,Qt::CaseInsensitive) ||
            (!brand.isEmpty() && font_brand_family_matches(family,brand)) ||
            std::any_of(aliases.cbegin(),aliases.cend(),[&](const auto& alias){return font_brand_family_matches(family,alias);}))
          matches.append(family);
      }
      fontSuggestions->setStringList(matches);
      if(matches.isEmpty()) search->popup()->hide();
      else search->complete();
    });
    connect(search,qOverload<const QString&>(&QCompleter::activated),font,[font,useFont](const QString& family){
      font->setCurrentFont(QFont(family));
      useFont->setChecked(true);
    });
    font->view()->setMinimumHeight(std::min(320,screen()->availableGeometry().height()/3));
    if(draft["iosVariant"]=="display")sfDisplay->setChecked(true);
    if(!draft.isEmpty())iosMixed->setChecked(draft["iosMixed"].toBool());
    if(!draft["western"].toString().isEmpty())useFont->setChecked(true);
    font->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    connect(font,&QFontComboBox::currentFontChanged,&popup,[useFont]{useFont->setChecked(true);});
    useFont->hide();
    variant->setEnabled(iosMixed->isEnabled());
    variant->setCurrentIndex(sfDisplay->isChecked()?1:0);
    connect(variant,&QComboBox::activated,&popup,[=](int i){(i?sfDisplay:sfText)->click();});
    auto* recentButton=new QToolButton(&popup);
    recentButton->setText("⋯");recentButton->setToolTip("最近使用的字体");
    recentButton->setPopupMode(QToolButton::InstantPopup);
    auto* fontsMenu=new QMenu(recentButton);recentButton->setMenu(fontsMenu);
    const auto recent=stored_recent_font_families();
    for(const auto& family:recent)fontsMenu->addAction(family,[=]{font->setCurrentFont(QFont(family));useFont->setChecked(true);});
    styleRow->addWidget(font,1);if(!recent.isEmpty())styleRow->addWidget(recentButton);else recentButton->hide();
    styleRow->addWidget(px);styleRow->addWidget(swatch);
    auto* coverRow=new QHBoxLayout;
    coverRow->addWidget(new QLabel("原字覆盖",&popup));
    auto* originalBox=new QToolButton(&popup);originalBox->setText("原文范围");
    auto* custom=new QToolButton(&popup);custom->setText("手动框选");
    auto* covers=new QButtonGroup(&popup);
    for(auto* item:{originalBox,custom}){item->setCheckable(true);covers->addButton(item);coverRow->addWidget(item);}
    custom->setProperty("box",draft["cover"].toArray());
    (draft["cover"].toArray().isEmpty()?originalBox:custom)->setChecked(true);
    custom->setToolTip("在画布上拖出需要覆盖的矩形");
    coverRow->addStretch();box->addLayout(coverRow);
    auto* compare=new QPushButton("按住看原图",&popup);
    compare->setToolTip("Hold for original");
    compare->setAutoDefault(false);
    auto* bottom=new QHBoxLayout;bottom->addWidget(compare);bottom->addStretch();
    auto* actions=new QDialogButtonBox(QDialogButtonBox::Cancel,&popup);
    auto* write=actions->addButton("写入图层",QDialogButtonBox::AcceptRole);
    write->setObjectName("bangCommit");
    write->setDefault(true);
    set_themed_style(*write,"QPushButton:enabled{background:@accent;color:@text_on_accent;border:1px solid @accent;border-radius:5px;padding:4px 12px;}QPushButton:hover{background:@accent_pressed_bg;}");
    actions->button(QDialogButtonBox::Cancel)->setText("取消");
    bottom->addWidget(actions);box->addLayout(bottom);
    auto match=[=]{
      font->setCurrentFont(QFont(initial["family"].toString()));
      useFont->setChecked(false);
      iosMixed->setChecked(iosMixed->isEnabled() && initial["mixed"].toBool());
      px->setValue(initial["size"].toInt(16));px->setProperty("manual",false);
      weight->setCurrentIndex(std::clamp(initial["weight"].toInt(400)/100-1,0,8));
      paintColor(QColor(initial["color"].toString()));
    };
    px->setProperty("manual",draft["pixelSize"].toInt()>0);
    connect(px,&QSpinBox::valueChanged,&popup,[px]{px->setProperty("manual",true);});
    auto options=[=,this](){
      auto text=input->text();
      return QJsonObject{{"limited",review.limited},{"color",swatch->text()},{"pixelSize",px->property("manual").toBool()?px->value():0},
        {"weight",weight->currentData().toInt()},{"cover",custom->isChecked()?custom->property("box").toJsonArray():QJsonArray{}},
        {"western",useFont->isChecked()?font->currentFont().family():QString()},
        {"iosMixed",iosMixed->isChecked()},{"iosVariant",sfDisplay->isChecked()?"display":"text"},
        {"timeText",text},{"defaultAlign",align->currentData().toString()}};
    };
    auto active=[this,owner,index,original,dialog=&popup]{
      return quick==dialog && reviewIsCurrent() && current()==owner && review.labels.value(index)==original;
    };
    auto preview=[=,this]{
      if(!active() || !review.preview)return;
      const auto values=options();
      const bool empty=values["timeText"].toString().trimmed().isEmpty();
      write->setEnabled(!empty);
      review.preview(empty||compare->isDown()?-1:index,values);
    };
    saveDraft=[=,this]{
      if(!active())return;
      auto values=options();
      if(values["timeText"].toString().trimmed().isEmpty())return;
      drafts[index]=values;
      if(auto* item=suggestions->item(index)){
        item->setText(QString::number(index+1)+"    "+values["timeText"].toString());
        item->setCheckState(Qt::Checked);
      }
    };
    auto* timer=new QTimer(&popup);
    timer->setSingleShot(true);
    connect(timer,&QTimer::timeout,&popup,preview);
    auto changed=[timer]{timer->start(32);};
    connect(input,&QLineEdit::textChanged,&popup,changed);
    if(auto* inlineEdit=findChild<QLineEdit*>("bangInline"))connect(input,&QLineEdit::textChanged,inlineEdit,&QLineEdit::setText);

    connect(weight,&QComboBox::currentIndexChanged,&popup,changed);
    connect(autoFit,&QPushButton::clicked,&popup,[=]{match();changed();});
    connect(reset,&QPushButton::clicked,&popup,[=,this]{input->setText(original);match();originalBox->click();group->button(std::max(0,align->findData(review.alignments.value(index))))->click();changed();});
    connect(originalBox,&QToolButton::clicked,&popup,[=,this]{if(review.pick)review.pick({});changed();});
    connect(custom,&QToolButton::clicked,&popup,[=,this]{
      if(review.pick)review.pick([guard=QPointer<QToolButton>(custom),changed](QJsonArray a){
        if(guard){guard->setProperty("box",a);changed();}
      });
    });
    connect(align,&QComboBox::currentIndexChanged,&popup,changed);
    connect(px,&QSpinBox::valueChanged,&popup,changed);
    connect(font,&QFontComboBox::currentFontChanged,&popup,changed);
    connect(useFont,&QCheckBox::toggled,&popup,changed);
    connect(iosMixed,&QCheckBox::toggled,&popup,changed);
    connect(sfDisplay,&QRadioButton::toggled,&popup,changed);
    connect(compare,&QPushButton::pressed,&popup,preview);
    connect(compare,&QPushButton::released,&popup,preview);
    connect(swatch,&QPushButton::clicked,&popup,[=,dialog=&popup]{
      auto color=request_patchy_color(dialog,QColor(swatch->text()),"HSB");
      if(color){paintColor(*color);preview();}
    });
    connect(actions,&QDialogButtonBox::rejected,&popup,&QDialog::reject);
    connect(actions,&QDialogButtonBox::accepted,&popup,[=,this,dialog=&popup]{
      if(!active() || !review.apply)return;
      saveDraft();
      generate->click();
      if(active() && !drafts.contains(index))dialog->accept();
    });
    connect(&popup,&QDialog::finished,this,[this,dialog=&popup,index](int result){
      if(result==QDialog::Rejected && suggestions->currentRow()==index)
        if(auto* inlineEdit=findChild<QLineEdit*>("bangInline"))
          inlineEdit->setText(drafts.value(index)["timeText"].toString(review.labels.value(index)));
      app_settings().setValue("studio/bangQuickPosition",dialog->pos());
      if(quick!=dialog)return;
      quick=nullptr;
      saveDraft={};
      if(review.pick)review.pick({});
      if(review.preview)review.preview(-1,{});
    });
    popup.setMinimumWidth(358);
    popup.adjustSize();
    const auto pos=app_settings().value("studio/bangQuickPosition",QCursor::pos()+QPoint(18,14)).toPoint();
    auto* display=QGuiApplication::screenAt(pos);
    const auto area=(display?display:screen())->availableGeometry().adjusted(6,25,-6,-6);
    popup.move(std::clamp(pos.x(),area.left(),std::max(area.left(),area.right()-popup.width())),
               std::clamp(pos.y(),area.top(),std::max(area.top(),area.bottom()-popup.height())));
    popup.show();
    if(time->isVisible())time->setFocus();else if(date->isVisible())date->setFocus();else input->setFocus();
    preview();
    return true;
  }
  void markWritten(int i){
    drafts.remove(i);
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
    root->setMinimumWidth(310);
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(8,6,8,6);
    layout->setSpacing(6);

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
      if(scanner && current()>=0){
        scanner->setProperty("stationFreshScan",true);
        scanner->trigger();
        if(scanner)scanner->setProperty("stationFreshScan",false);
      }
    };
    auto* frames=new QToolButton(root);
    frames->setCheckable(true);frames->setText("隐藏识别框");
    head->insertWidget(0,frames);
    connect(frames,&QToolButton::toggled,this,[this,frames](bool hide){
      frames->setText(hide?"显示识别框":"隐藏识别框");
      if(review.boxes)review.boxes(!hide);
    });
    frames->setObjectName("bangFrames");
    auto* repeat=button(head, tr("Analyze again"),rescan);
    repeat->setText("重新识别");
    repeat->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    auto* advanced=new QToolButton(root);advanced->setText("⋯");advanced->setToolTip("更多选项");
    head->addWidget(advanced);
    auto* extra=new QWidget(root);
    extra->hide();layout->addWidget(extra);
    auto* detailBox=new QVBoxLayout(extra);detailBox->setContentsMargins(0,0,0,0);
    connect(advanced,&QToolButton::clicked,this,[extra]{extra->setVisible(!extra->isVisible());});
    button(detailBox,"导入训练库",[this]{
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
    scope->setWordWrap(true);
    box->setContentsMargins(3,2,3,2);
    box->setSpacing(8);
    auto *bulk=new QHBoxLayout;
    bulk->addWidget(scope,1);
    auto mark=[this](Qt::CheckState wanted){
      for(int i=0;i<suggestions->count();++i)suggestions->item(i)->setCheckState(wanted);
    };
    button(bulk,"全选",[mark]{mark(Qt::Checked);});
    button(bulk,"取消全选",[mark]{mark(Qt::Unchecked);});
    box->addLayout(bulk);
    suggestions->setObjectName("bangSuggestions");
    suggestions->setSelectionMode(QAbstractItemView::ExtendedSelection);
    connect(suggestions,&QListWidget::itemSelectionChanged,this,[this]{
      if(suggestions->selectedItems().size()>1)
        for(auto* item:suggestions->selectedItems())item->setCheckState(Qt::Checked);
    });
    suggestions->setFrameShape(QFrame::NoFrame);
    set_themed_style(*suggestions,"QListWidget#bangSuggestions {background:@list_surface_bg; color:@text_primary;outline:0; border:1px solid @list_surface_border;border-radius:6px;}"
      "QListWidget#bangSuggestions::item{padding:7px 5px;border-radius:5px;}"
      "QListWidget#bangSuggestions::item:hover {background:@button_hover_bg;color:@text_primary;}"
      "QListWidget#bangSuggestions::item:selected{background:@accent;color:@text_on_accent;}");
    suggestions->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    suggestions->setTextElideMode(Qt::ElideRight);
    box->addWidget(suggestions,1);
    auto* lineBar=new QHBoxLayout;
    auto* label=new QLabel("双击文字进入原位快改");
    lineBar->addWidget(label,1);
    auto* resetLine=button(lineBar,"还原",[]{});
    box->addLayout(lineBar);
    auto* editor=new QLineEdit(reviewBox);resetLine->setEnabled(false);
    editor->setObjectName("bangInline");editor->setMinimumHeight(34);
    editor->setPlaceholderText("选择一行文字进行编辑");editor->setEnabled(false);
    box->addWidget(editor);
    connect(suggestions,&QListWidget::currentRowChanged,this,[=,this](int i){
      editor->setEnabled(i>=0);resetLine->setEnabled(i>=0);
      label->setText(i<0?"双击文字进入原位快改":QString("编辑第 %1 行").arg(i+1));
      editor->setText(drafts.value(i)["timeText"].toString(review.labels.value(i)));
    });
    connect(editor,&QLineEdit::textEdited,this,[this](const QString& text){
      const auto i=suggestions->currentRow();
      if(i<0)return;
      if(quick)quick->reject();
      if(text.trimmed().isEmpty()){suggestions->item(i)->setCheckState(Qt::Unchecked);drafts.remove(i);return;}
      drafts[i]["timeText"]=text;
      suggestions->item(i)->setCheckState(Qt::Checked);
      if(review.preview)review.preview(i,drafts[i]);
    });
    connect(resetLine,&QPushButton::clicked,this,[this,editor]{
      const auto i=suggestions->currentRow();if(i<0)return;
      if(quick)quick->reject();
      drafts.remove(i);editor->setText(review.labels.value(i));
      auto* item=suggestions->item(i);
      item->setText(QString::number(i+1)+"    "+editor->text());item->setCheckState(Qt::Unchecked);
      if(review.preview)review.preview(-1,{});
    });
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
    detailBox->addLayout(colors);
    auto *western=new QComboBox;
    western->addItems({"自动匹配 / Auto","SF Pro Text","SF Pro Display"});
    western->setObjectName("bangWestern");
    detailBox->addWidget(western);
    auto* footer=new QHBoxLayout;
    box->addLayout(footer);
    auto* selected=new QLabel("已选 0 行");footer->addWidget(selected,1);
    button(footer,"完成",[this]{leaveReview();refresh();});
    generate=button(footer,"写入图层",[this,western]{
      if(searching||!review.apply||current()!=data.session)return;
      if(quick && saveDraft)saveDraft();
      int made=0;
      QList<QPair<int,QJsonObject>> pending;
      const auto apply=review.apply;
      for(int i=0;i<suggestions->count();++i){
        if(suggestions->item(i)->checkState()!=Qt::Checked)continue;

        QJsonObject options{{"batch",true},{"first",pending.isEmpty()},{"limited",review.limited},
          {"overlay",overlay->isChecked()},{"tint",tint.name()},
          {"western",western->currentIndex()?western->currentText():QString()}};
        const auto draft=drafts.value(i);
        for(auto it=draft.begin();it!=draft.end();++it)options[it.key()]=it.value();
        pending.append({i,options});
      }
      const auto requested=pending.size();
      if(requested>1){
        for(const auto& [i,options]:std::as_const(pending)){
          auto check=options;check["preflight"]=true;
          if(!apply(i,check)){
            status->setText(QString("第 %1 项不可写，未写入本批，请重新识别").arg(i+1));
            return;
          }
        }
      }
      for(const auto& [i,options]:std::as_const(pending)){
        const auto draft=drafts.value(i);
        if(apply(i,options)){
          ++made;markWritten(i);
          if(!draft["western"].toString().isEmpty())record_recent_font_family(draft["western"].toString());
        }
      }
      if(made==requested && made && quick)quick->accept();
      status->setText(QString(made==requested?"已写入 %1 / %2 个图层":"已写入 %1 / %2，请检查已有图层或重新识别").arg(made).arg(requested));
    });
    generate->setObjectName("bangGenerate");
    generate->setStyleSheet("QPushButton:enabled{background:palette(highlight);color:palette(highlighted-text);padding:6px 14px;border-radius:5px;}"
      "QPushButton:hover{border:1px solid palette(mid);}");
    connect(suggestions->model(),&QAbstractItemModel::modelReset,this,[selected]{selected->setText("已选 0 行");});
    connect(suggestions,&QListWidget::itemChanged,this,[this,selected](QListWidgetItem* row){
      if(review.highlight)review.highlight(suggestions->row(row),row->checkState()==Qt::Checked);
      int n=0;
      for(int i=0;i<suggestions->count();++i)n+=suggestions->item(i)->checkState()==Qt::Checked;
      generate->setEnabled(n>0);
      selected->setText(QString("已选 %1 行").arg(n));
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
        suggestions->setMinimumHeight(76);
        suggestions->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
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
      const int w=std::min(area.width(),std::max({360,dock->width(),root->minimumSizeHint().width()+18}));
      const int wanted=reviewing()?std::max(500,310+std::min(14,int(suggestions->count()))*36):root->layout()->totalMinimumSize().height()+chrome+20;
      dock->resize(w,std::min(area.height()-32,wanted));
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
