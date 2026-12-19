#pragma once
#include "ui/file_info_dialog.hpp"
#include "ui/edit_session_clock.hpp"
#include "ui/ui_text_size.hpp"
#include "ui/theme_qss.hpp"
#include <QToolButton>
#include <QMenu>
#include <QScreen>
#include "ui/localization.hpp"
#include "formats/metadata/exif_tags.hpp"
#include "formats/metadata/tiff_ifd.hpp"
#include "formats/metadata/metadata_view.hpp"
#include "formats/metadata/xmp.hpp"
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QDialog>
#include <QLabel>
#include <QDateTime>
#include <cmath>
#include <array>
#include <QCheckBox>

namespace patchy::ui {
inline bool edit_export_metadata(QWidget* parent, Document& doc, QSize size, QString bytes, bool* exportAll = nullptr) {
  namespace md = metadata;
  using md::IfdKind;
  const bool zh = LocalizationManager::instance().current_language().startsWith("zh");
  auto title = [zh](const char* cn, const char* en) { return QString::fromUtf8(zh ? cn : en); };
  QDialog panel(parent);
  panel.setWindowTitle(title("修改元数据", "Edit metadata"));
  QFormLayout form(&panel);
  form.setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  auto& info = doc.file_info();
  const auto camera = md::summarize_camera(info);
  const auto parsed = info.exif ? md::parse_tiff(*info.exif) : std::nullopt;
  auto stream = parsed.value_or(md::TiffStream{});
  auto packet = info.xmp ? md::parse_xmp(*info.xmp).value_or(md::XmpPacket{}) : md::XmpPacket{};
  const auto field = [&](QString label, QString value) {
    auto* edit = new QLineEdit(value, &panel);
    form.addRow(label, edit);
    return edit;
  };
  form.addRow(new QLabel(QStringLiteral("%1 × %2 px   ·   %3").arg(size.width()).arg(size.height()).arg(bytes), &panel));
  if (const auto editTime = EditSessionClock::read(packet); editTime > 0)
    form.addRow(title("累计编辑时间", "Total editing time"), new QLabel(EditSessionClock::duration(editTime), &panel));
  struct TagField { QLineEdit* box; IfdKind kind; uint16_t tag; std::string_view ns, key; };
  std::vector<TagField> tags;
  auto tag = [&](QString label, const std::string& value, IfdKind kind, uint16_t id, std::string_view ns, std::string_view key) {
    tags.push_back({field(label, QString::fromStdString(value)), kind,id,ns,key});
  };
  auto* presets = new QToolButton(&panel);
  presets->setObjectName("exportCameraPreset");
  presets->setText(title("选择机型…", "Choose a camera…"));
  presets->setPopupMode(QToolButton::InstantPopup);
  presets->setToolButtonStyle(Qt::ToolButtonTextOnly);
  presets->setCursor(Qt::PointingHandCursor);
  set_themed_style(*presets, QStringLiteral(R"(
    QToolButton#exportCameraPreset {
      padding: 4px 23px 4px 8px;
      text-align: left;
      color: @text_primary;
      background: @field_bg;
      border: 1px solid @field_border;
      border-radius: 4px;
    }
    QToolButton#exportCameraPreset:hover, QToolButton#exportCameraPreset:focus {
      border-color: @icon_accent;
    }
    QToolButton#exportCameraPreset::menu-indicator {
      image: url(@icon(chevron-down));
      subcontrol-origin: border;
      subcontrol-position: right center;
      right: 6px;
      width: 14px;
      height: 14px;
    }
  )"));
  auto* cameraMenu = new QMenu(presets);
  presets->setMenu(cameraMenu);
  form.addRow(title("机型预设", "Camera preset"), presets);
  tag(title("相机厂商","Camera make"), camera.make, IfdKind::Ifd0, md::exif_tag::kMake, md::xmp_ns::kTiff, "Make");
  tag(title("相机型号","Camera model"), camera.model, IfdKind::Ifd0, md::exif_tag::kModel, md::xmp_ns::kTiff, "Model");
  tag(title("镜头型号","Lens model"), camera.lens, IfdKind::Exif, md::exif_tag::kLensModel, md::xmp_ns::kAux, "Lens");
  tag(title("编辑软件","Editing software"), camera.software, IfdKind::Ifd0, md::exif_tag::kSoftware, md::xmp_ns::kXmp, "CreatorTool");
  // Use manufacturer specifications for descriptions, including the equivalent
  // focal length where published. These are editable presets, not EXIF detection.
  const auto addCamera = [&](QMenu* brand, const char* make, const char* model, const char* lens) {
    const std::array<QString,3> values{QString::fromLatin1(make),QString::fromLatin1(model),QString::fromLatin1(lens)};
    auto* action=brand->addAction(values[1]);
    QObject::connect(action,&QAction::triggered,&panel,[&,values] {
      for (std::size_t i=0; i<values.size(); ++i) {
        auto* input=tags[i].box;
        const bool modified=input->isModified() || input->text()!=values[i];
        input->setText(values[i]);
        input->setModified(modified);
      }
    });
  };
  auto* apple=cameraMenu->addMenu("Apple");
  for (auto legacy : {"iPhone 17 Pro","iPhone 17 Pro Max","iPhone 16 Pro","iPhone 16 Pro Max",
                      "iPhone 15 Pro","iPhone 15 Pro Max"})
    addCamera(apple,"Apple",legacy,"Main 24 mm eq. f/1.78");
  for (auto latest : {"iPhone 18 Pro","iPhone 18 Pro Max"})
    addCamera(apple,"Apple",latest,"Fusion Main 24 mm eq.");
  for (auto model : {"iPhone 17", "iPhone Air", "iPhone 16e", "iPhone 16",
                     "iPhone 16 Plus", "iPhone 15", "iPhone 15 Plus", "iPhone 14",
                     "iPhone 14 Plus", "iPhone 14 Pro", "iPhone 14 Pro Max"})
    addCamera(apple, "Apple", model, "");
  auto* older = apple->addMenu("iPhone 13 / 12 / 11 / X / 8 / 7 / SE");
  for (auto model : {"iPhone 13 mini", "iPhone 13", "iPhone 13 Pro", "iPhone 13 Pro Max",
                     "iPhone 12 mini", "iPhone 12", "iPhone 12 Pro", "iPhone 12 Pro Max",
                     "iPhone 11", "iPhone 11 Pro", "iPhone 11 Pro Max", "iPhone XS",
                     "iPhone XS Max", "iPhone XR", "iPhone X", "iPhone 8",
                     "iPhone 8 Plus", "iPhone 7", "iPhone 7 Plus", "iPhone SE"})
    addCamera(older, "Apple", model, "");
  auto* xiaomi=cameraMenu->addMenu("Xiaomi");
  addCamera(xiaomi,"Xiaomi","Xiaomi 17 Ultra","Leica Main 23 mm eq. f/1.67");
  addCamera(xiaomi,"Xiaomi","Xiaomi 15 Ultra","Leica Main 23 mm eq. f/1.63");
  for (auto model : {"Xiaomi 15", "Xiaomi 15 Pro", "Xiaomi 14", "Xiaomi 14 Pro",
                     "Xiaomi 14 Ultra", "Xiaomi 14T", "Xiaomi 14T Pro", "Xiaomi 13",
                     "Xiaomi 13 Pro", "Xiaomi 13 Ultra", "Xiaomi 13T", "Xiaomi 13T Pro",
                     "Xiaomi 12", "Xiaomi 12 Pro", "Xiaomi 12S Ultra"})
    addCamera(xiaomi, "Xiaomi", model, "");
  auto* vivo=cameraMenu->addMenu("vivo");
  addCamera(vivo,"vivo","vivo X300 Ultra","ZEISS Main 35 mm eq.");
  addCamera(vivo,"vivo","vivo X300 Pro","ZEISS Main 24 mm eq.");
  addCamera(vivo,"vivo","vivo X200 Pro","ZEISS Main 23 mm eq. f/1.57");
  for (auto model : {"vivo X300", "vivo X200", "vivo X200 Ultra", "vivo X100",
                     "vivo X100 Pro", "vivo X100 Ultra", "vivo X90", "vivo X90 Pro",
                     "vivo X90 Pro+", "vivo X80", "vivo X80 Pro", "vivo X70 Pro+",
                     "vivo X Fold3 Pro"})
    addCamera(vivo, "vivo", model, "");
  auto* oppo=cameraMenu->addMenu("OPPO");
  addCamera(oppo,"OPPO","OPPO Find X9 Ultra","Hasselblad Main 23 mm eq. f/1.5");
  addCamera(oppo,"OPPO","OPPO Find X9 Pro","Main 23 mm eq.");
  addCamera(oppo,"OPPO","OPPO Find X8 Ultra","Main 23 mm eq. f/1.8");
  for (auto model : {"OPPO Find X9", "OPPO Find X8", "OPPO Find X8 Pro", "OPPO Find X7",
                     "OPPO Find X7 Ultra", "OPPO Find X6", "OPPO Find X6 Pro", "OPPO Find X5 Pro",
                     "OPPO Find N5", "OPPO Find N3", "OPPO Reno13 Pro", "OPPO Reno12 Pro"})
    addCamera(oppo, "OPPO", model, "");
  auto* samsung=cameraMenu->addMenu("Samsung");
  addCamera(samsung,"Samsung","Galaxy S26 Ultra","Wide 200 MP f/1.4");
  addCamera(samsung,"Samsung","Galaxy S25 Ultra","Wide 200 MP f/1.7");
  for (auto model : {"Galaxy S25", "Galaxy S25+", "Galaxy S24", "Galaxy S24+",
                     "Galaxy S24 Ultra", "Galaxy S23", "Galaxy S23+", "Galaxy S23 Ultra",
                     "Galaxy S22", "Galaxy S22+", "Galaxy S22 Ultra", "Galaxy S21 Ultra 5G",
                     "Galaxy Z Fold6", "Galaxy Z Flip6", "Galaxy Z Fold5", "Galaxy Z Flip5"})
    addCamera(samsung, "Samsung", model, "");
  auto* huawei = cameraMenu->addMenu("HUAWEI");
  for (auto model : {"HUAWEI Mate 70", "HUAWEI Mate 70 Pro", "HUAWEI Mate 70 Pro+", "HUAWEI Mate 60",
                     "HUAWEI Mate 60 Pro", "HUAWEI Mate 60 Pro+", "HUAWEI Mate 50", "HUAWEI Mate 50 Pro",
                     "HUAWEI Mate 40 Pro", "HUAWEI Mate X5", "HUAWEI Pura 70", "HUAWEI Pura 70 Pro",
                     "HUAWEI Pura 70 Pro+", "HUAWEI Pura 70 Ultra", "HUAWEI P60", "HUAWEI P60 Pro",
                     "HUAWEI P60 Art", "HUAWEI P50 Pro", "HUAWEI P40 Pro"})
    addCamera(huawei, "HUAWEI", model, "");
  auto* honor = cameraMenu->addMenu("HONOR");
  for (auto model : {"HONOR Magic7", "HONOR Magic7 Pro", "HONOR Magic6", "HONOR Magic6 Pro",
                     "HONOR Magic5", "HONOR Magic5 Pro", "HONOR Magic V3", "HONOR 400",
                     "HONOR 400 Pro", "HONOR 300 Pro", "HONOR 200", "HONOR 200 Pro",
                     "HONOR 100 Pro"})
    addCamera(honor, "HONOR", model, "");
  auto* oneplus = cameraMenu->addMenu("OnePlus");
  for (auto model : {"OnePlus 13", "OnePlus 13R", "OnePlus 12", "OnePlus 12R",
                     "OnePlus 11", "OnePlus 10 Pro", "OnePlus 9 Pro", "OnePlus Open"})
    addCamera(oneplus, "OnePlus", model, "");
  auto* google = cameraMenu->addMenu("Google");
  for (auto model : {"Pixel 9", "Pixel 9 Pro", "Pixel 9 Pro XL", "Pixel 9 Pro Fold",
                     "Pixel 9a", "Pixel 8", "Pixel 8 Pro", "Pixel 8a",
                     "Pixel 7", "Pixel 7 Pro", "Pixel 7a", "Pixel 6",
                     "Pixel 6 Pro", "Pixel 6a", "Pixel Fold"})
    addCamera(google, "Google", model, "");
  auto* redmi = cameraMenu->addMenu("Redmi");
  for (auto model : {"Redmi K80", "Redmi K80 Pro", "Redmi K70", "Redmi K70 Pro",
                     "Redmi K60", "Redmi K60 Pro", "Redmi Note 14 Pro 5G", "Redmi Note 13 Pro 5G",
                     "Redmi Note 12 Pro 5G"})
    addCamera(redmi, "Redmi", model, "");
  auto* iqoo = cameraMenu->addMenu("iQOO");
  for (auto model : {"iQOO 13", "iQOO 12", "iQOO 12 Pro", "iQOO 11",
                     "iQOO 11 Pro", "iQOO Neo10", "iQOO Neo9", "iQOO Neo9 Pro"})
    addCamera(iqoo, "iQOO", model, "");
  auto* realme = cameraMenu->addMenu("realme");
  for (auto model : {"realme GT 7 Pro", "realme GT 6", "realme GT5 Pro", "realme 13 Pro+",
                     "realme 12 Pro+", "realme 11 Pro+"})
    addCamera(realme, "realme", model, "");
  auto* dji = cameraMenu->addMenu("DJI");
  addCamera(dji,"DJI","Osmo Pocket 4","20 mm eq. f/2.0");
  addCamera(dji,"DJI","Osmo Pocket 3","20 mm eq. f/2.0");
  addCamera(dji,"DJI","Osmo Action 6","155 deg f/2.0-4.0");
  for (auto model : {"DJI Pocket 2", "Osmo Pocket", "Osmo Action 5 Pro", "Osmo Action 4",
                     "Osmo Action 3", "Mavic 3 Pro", "Mavic 3 Classic", "Air 3S",
                     "Air 3", "Mini 4 Pro", "Mini 3 Pro", "Avata 2"})
    addCamera(dji, "DJI", model, "");
  auto* insta = cameraMenu->addMenu("Insta360");
  addCamera(insta,"Insta360","Insta360 X6","Dual fisheye 7.78 mm eq.");
  addCamera(insta,"Insta360","Insta360 X5","Dual fisheye 6 mm eq.");
  addCamera(insta,"Insta360","Insta360 X4","Dual fisheye 6.7 mm eq.");
  addCamera(insta,"Insta360","Insta360 Ace Pro 2","13 mm eq. f/2.6");
  for (auto model : {"Insta360 X3", "Insta360 ONE X2", "Insta360 GO 3S",
                     "Insta360 GO 3", "Insta360 Ace Pro", "Insta360 Ace", "Insta360 ONE RS"})
    addCamera(insta, "Insta360", model, "");
  auto* gopro = cameraMenu->addMenu("GoPro");
  for (auto model : {"HERO13 Black", "HERO12 Black", "HERO11 Black", "HERO10 Black",
                     "HERO9 Black", "HERO8 Black", "MAX"})
    addCamera(gopro, "GoPro", model, "");
  auto* cameras=cameraMenu->addMenu(title("数码相机", "Digital cameras"));
  auto* canon = cameras->addMenu("Canon");
  addCamera(canon,"Canon","Canon EOS R6 Mark III","");
  for (auto model : {"Canon EOS R1", "Canon EOS R3", "Canon EOS R5 Mark II", "Canon EOS R5",
                     "Canon EOS R6 Mark II", "Canon EOS R6", "Canon EOS R7", "Canon EOS R8",
                     "Canon EOS R10", "Canon EOS R50", "Canon EOS R100", "Canon EOS R",
                     "Canon EOS RP", "Canon EOS 5D Mark IV", "Canon EOS 5D Mark III", "Canon EOS 6D Mark II",
                     "Canon EOS 90D", "Canon EOS 80D"})
    addCamera(canon, "Canon", model, "");
  auto* sony = cameras->addMenu("SONY");
  addCamera(sony,"SONY","ILCE-7M4","");
  for (auto model : {"ILCE-1", "ILCE-1M2", "ILCE-9M3", "ILCE-7RM5",
                     "ILCE-7RM4", "ILCE-7SM3", "ILCE-7M3", "ILCE-7C",
                     "ILCE-7CM2", "ILCE-7CR", "ILCE-6700", "ILCE-6400",
                     "ZV-E10", "ZV-E10M2", "ZV-1", "DSC-RX100M7"})
    addCamera(sony, "SONY", model, "");
  auto* nikon = cameras->addMenu("Nikon");
  for (auto model : {"NIKON Z 9", "NIKON Z 8", "NIKON Z 7_2", "NIKON Z 7",
                     "NIKON Z 6_3", "NIKON Z 6_2", "NIKON Z 6", "NIKON Z 5",
                     "NIKON Z f", "NIKON Z fc", "NIKON Z 50", "NIKON Z 30",
                     "NIKON D850", "NIKON D810", "NIKON D780", "NIKON D750",
                     "NIKON D500", "NIKON D7500"})
    addCamera(nikon, "NIKON CORPORATION", model, "");
  auto* fuji = cameras->addMenu("FUJIFILM");
  addCamera(fuji,"FUJIFILM","X100VI","FUJINON 23 mm f/2");
  for (auto model : {"X100V", "X100F", "X-T5", "X-T4",
                     "X-T3", "X-T50", "X-T30 II", "X-S20",
                     "X-S10", "X-H2", "X-H2S", "X-Pro3",
                     "X-M5", "GFX100 II", "GFX100S", "GFX 50S II"})
    addCamera(fuji, "FUJIFILM", model, "");
  auto* ricoh = cameras->addMenu("RICOH");
  addCamera(ricoh,"RICOH IMAGING COMPANY, LTD.","RICOH GR IV","GR LENS 18.3 mm f/2.8");
  for (auto model : {"RICOH GR III", "RICOH GR IIIx", "RICOH GR II", "RICOH GR"})
    addCamera(ricoh, "RICOH IMAGING COMPANY, LTD.", model, "");
  auto* panasonic = cameras->addMenu("Panasonic");
  for (auto model : {"DC-S5M2", "DC-S5M2X", "DC-S5", "DC-S9",
                     "DC-GH7", "DC-GH6", "DC-GH5", "DC-G9M2"})
    addCamera(panasonic, "Panasonic", model, "");
  auto* leica = cameras->addMenu("Leica");
  for (auto model : {"LEICA Q3", "LEICA Q2", "LEICA M11", "LEICA M10",
                     "LEICA SL3", "LEICA SL2"})
    addCamera(leica, "Leica Camera AG", model, "");
  auto* om = cameras->addMenu("OM SYSTEM");
  for (auto model : {"OM-1", "OM-1MarkII", "OM-5"})
    addCamera(om, "OM Digital Solutions", model, "");
  const auto* base = stream.find(IfdKind::Ifd0);
  auto* entry = base ? base->find(md::exif_tag::kDateTime) : nullptr;
  tag(title("编辑日期","Modified"), entry ? stream.string_value(*entry) : std::string{}, IfdKind::Ifd0,
      md::exif_tag::kDateTime, md::xmp_ns::kXmp, "ModifyDate");
  tags.back().box->setPlaceholderText("yyyy:MM:dd HH:mm:ss");
  auto coordinate = [&](QString name, std::optional<double> v) { return field(name, v ? QString::number(*v,'f',7) : QString()); };
  auto* lat = coordinate(title("纬度","Latitude"), camera.latitude);
  auto* lon = coordinate(title("经度","Longitude"), camera.longitude);
  auto ppi = [&](QString name, double value) {
    auto* spin = new QDoubleSpinBox(&panel); spin->setRange(0.01, 65535); spin->setValue(value); form.addRow(name,spin); return spin;
  };
  auto* x = ppi(title("水平 DPI","Horizontal DPI"),doc.print_settings().horizontal_ppi);
  auto* y = ppi(title("垂直 DPI","Vertical DPI"),doc.print_settings().vertical_ppi);
  auto* include = new QCheckBox(title("导出全部元数据（含位置）", "Export all metadata, including location"), &panel);
  if (exportAll) { include->setChecked(*exportAll); form.addRow(include); }
  else include->hide();
  QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &panel);
  form.addRow(&buttons);
  QObject::connect(&buttons,&QDialogButtonBox::rejected,&panel,&QDialog::reject);
  QObject::connect(&buttons,&QDialogButtonBox::accepted,&panel,[&] {
    const bool gpsChanged = lat->isModified() || lon->isModified();
    bool a,b;
    double latitude = lat->text().toDouble(&a), longitude = lon->text().toDouble(&b);
    if (gpsChanged && !(lat->text().isEmpty() && lon->text().isEmpty()) &&
        (!a || !b || !std::isfinite(latitude) || !std::isfinite(longitude) || std::abs(latitude)>90 || std::abs(longitude)>180)) {
      QMessageBox::information(&panel,panel.windowTitle(), title("请输入有效的经纬度，或同时清空两项。","Enter valid coordinates or clear both fields.")); return;
    }
    const auto date = QDateTime::fromString(tags.back().box->text(), "yyyy:MM:dd HH:mm:ss");
    if (tags.back().box->isModified() && !tags.back().box->text().isEmpty() && !date.isValid()) {
      tags.back().box->setFocus(); tags.back().box->selectAll(); return;
    }
    bool edited = gpsChanged;
    for (const auto& t : tags) {
      if (!t.box->isModified()) continue;
      edited = true;
      auto value = t.box->text().trimmed().toStdString();
      if (value.empty()) {
        stream.find_or_add(t.kind).erase(t.tag);
        packet.erase(t.ns,t.key);
      } else {
        stream.set_ascii(t.kind,t.tag,value);
        packet.set_simple(t.ns,t.key,t.tag == md::exif_tag::kDateTime ? date.toString("yyyy-MM-ddTHH:mm:ss").toStdString() : value);
      }
    }
    if (gpsChanged) {
      auto coord = [&](int tag, double v, const char* ref) {
        auto& gps = stream.find_or_add(IfdKind::Gps);
        gps.erase(tag); gps.erase(tag+1);
        if (lat->text().isEmpty()) return;
        stream.set_ascii(IfdKind::Gps,tag,ref);
        const auto micro = std::llround(std::abs(v)*3600000000.0);
        std::vector<uint8_t> data;
        for (const auto& part : std::array<std::pair<uint32_t,uint32_t>,3>{{{uint32_t(micro/3600000000LL),1},{uint32_t(micro/60000000%60),1},{uint32_t(micro%60000000),1000000}}}) {
          stream.set_rational(IfdKind::Gps,tag+1,part.first,part.second);
          const auto& bytes = gps.find(tag+1)->data;
          data.insert(data.end(),bytes.begin(),bytes.end());
        }
        auto* out = gps.find(tag+1); out->data=std::move(data); out->count=3;
      };
      coord(1,latitude,latitude<0?"S":"N"); coord(3,longitude,longitude<0?"W":"E");
      packet.erase(md::xmp_ns::kExif,"GPSLatitude"); packet.erase(md::xmp_ns::kExif,"GPSLongitude");
    }
    const bool dpiChanged = x->value() != doc.print_settings().horizontal_ppi || y->value() != doc.print_settings().vertical_ppi;
    if (dpiChanged) {
      stream.set_rational(IfdKind::Ifd0, md::exif_tag::kXResolution, uint32_t(std::lround(x->value()*100)),100);
      stream.set_rational(IfdKind::Ifd0, md::exif_tag::kYResolution, uint32_t(std::lround(y->value()*100)),100);
      stream.set_short(IfdKind::Ifd0, md::exif_tag::kResolutionUnit, 2);
    }
    if (edited || dpiChanged) {
      if (info.exif && (!parsed || parsed->truncated)) {
        QMessageBox::information(&panel,panel.windowTitle(),title("原 EXIF 数据不完整，无法安全更新。","The existing EXIF block is incomplete.")); return;
      }
      info.exif=make_metadata_bytes(md::write_tiff(stream));
      const auto xml=md::serialize_xmp(packet);
      info.xmp=make_metadata_bytes({xml.begin(),xml.end()});
    }
    doc.print_settings().horizontal_ppi=x->value();
    doc.print_settings().vertical_ppi=y->value();
    if (exportAll) *exportAll = include->isChecked();
    panel.accept();
  });
  const int screenWidth = panel.screen()->availableGeometry().width();
  const auto* software = tags[3].box;
  const int textWidth = software->fontMetrics().horizontalAdvance(software->text());
  panel.resize(std::min(screenWidth - 32, std::max(ui_text_length(580), textWidth + ui_text_length(160))),
               panel.sizeHint().height());
  return panel.exec()==QDialog::Accepted;
}
}
