#include "psd/psd_document_io.hpp"
#include "ui/zoom_status_bar.hpp"
#include <QDockWidget>
#include "ui/studio_prompt_menu.hpp"
#include <QButtonGroup>
#include "ui/studio_result_preview.hpp"
// OpenAI Image Tools (docs/openai-images.md): request sizing and bodies, response parsing, the
// reference file reader, and the dialog end to end against a local stand-in for the API.
// Nothing here reaches the network or the system key store.
#include "formats/gif_document_io.hpp"
#include <QStackedWidget>
#include "formats/miniz/miniz.h"
#include "ui/dealer_card_artwork.hpp"
#include "test_harness.hpp"
#include "test_scratch_remove.hpp"
#include "ui/edit_conversions.hpp"
#include "ui/canvas_widget.hpp"
#include "ui/zoomable_image_preview.hpp"
#include "ui/companion_apps.hpp"
#include "ui/main_window.hpp"
#include "ui/model_portraits.hpp"
#include "ui/openai_images.hpp"
#include "ui/openai_images_dialog.hpp"
#include "ui/qt_paths.hpp"
#include "ui_test_access.hpp"
#include "ui_test_groups.hpp"
#include "ui_test_support.hpp"
#include "unicode_path_names.hpp"
#include "ui/ui_text_size.hpp"
#include "ui/theme_manager.hpp"
#include "canvas_assistant_composer_tests.hpp"

#include <QAction>
#include <QApplication>
#include <QBuffer>
#include <QTemporaryDir>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFrame>
#include <QUrl>
#include <QDropEvent>
#include <QDockWidget>
#include <QScrollArea>
#include <QScrollBar>
#include <QDragEnterEvent>
#include <QImageWriter>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPlainTextEdit>
#include "ui/localization.hpp"
#include <QPushButton>
#include <QScopeGuard>
#include <QListWidget>
#include <QVBoxLayout>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QSlider>
#include <QSpinBox>
#include <QStyleOptionSlider>
#include <QTabWidget>
#include <QTest>
#include <QToolButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QScreen>
#include <QFile>

#include <chrono>
#include <cmath>
#include <memory>
#include <thread>
#include <vector>

namespace patchy::ui {
class DealerCostTest {
 public:
  static void configureStrip(OpenAiImagesDialog& dock) {
    if (dock.provider_combo_->count() < 4)
      dock.add_account_profile("test-compact-panel",2,"Long account name");
    for (int i=1;i<4;++i) dock.service_keys_[i]="local-fixture";
    dock.provider_combo_->setItemText(3,"Long account name");
    dock.refresh_key_state();
    dock.show_operation(OpenAiImagesDialog::EditTab);
  }
  static QStringList simulate(OpenAiImagesDialog& dock) {
    auto* board = new QDialog(&dock);
    dock.dispatch_results_ = board;
    new QVBoxLayout(board);
    auto* receipt = new QLabel(board);
    receipt->setObjectName("dealerGroupReceipt");
    QStringList labels;
    for (int i=0; i<2; ++i) {
      auto& lane = dock.lanes_.emplace_back(std::make_unique<OpenAiImagesDialog::DispatchLane>());
      openai::GenerateResult result;
      result.output_tokens = result.total_tokens = 1306;
      dock.task_provider_ = openai::Provider::OpenAI;
      dock.task_model_ = "gpt-image-2.6-flare";
      dock.remember_image_cost(result);
      lane->currency = dock.task_currency_;
      lane->cost_low = dock.task_cost_low_;
      lane->cost_high = dock.task_cost_high_;
      lane->estimated = dock.task_estimated_;
      lane->finished = true;
      auto* card = new QWidget(board);
      (new QWidget(card))->setObjectName("dealerResultActions");
      lane->progress = new QLabel(card);
      lane->previews = new QListWidget(card);
      lane->previews->addItem("Test");
      dock.update_dispatch();
      labels << lane->progress->text();
    }
    return labels << receipt->text();
  }
};
}

namespace {
using namespace patchy::test::ui;
namespace openai = patchy::ui::openai;

template <typename Predicate> bool wait_until(Predicate ready, int timeout_ms = 10000) {
  QElapsedTimer deadline;
  deadline.start();
  while (!ready() && deadline.elapsed() < timeout_ms) {
    QApplication::processEvents(QEventLoop::AllEvents, 10);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return ready();
}

// 32x16: the left half opaque red, the right half green at alpha 128.
QImage half_transparent_image() {
  QImage image(32, 16, QImage::Format_RGBA8888);
  for (int y = 0; y < image.height(); ++y) {
    auto* row = image.scanLine(y);
    for (int x = 0; x < image.width(); ++x) {
      const bool left = x < 16;
      row[x * 4 + 0] = left ? 255 : 0;
      row[x * 4 + 1] = left ? 0 : 255;
      row[x * 4 + 2] = 0;
      row[x * 4 + 3] = left ? 255 : 128;
    }
  }
  return image;
}

QByteArray png_of(const QImage& image) {
  QByteArray bytes;
  QBuffer buffer(&bytes);
  buffer.open(QIODevice::WriteOnly);
  QImageWriter writer(&buffer, "png");
  (void)writer.write(image);
  return bytes;
}

// Variation 1 is half_transparent_image; later ones have a blue left half instead of red.
QImage variation_image(int index) {
  auto image = half_transparent_image();
  if (index > 0) {
    for (int y = 0; y < image.height(); ++y) {
      for (int x = 0; x < 16; ++x) {
        image.setPixelColor(x, y, QColor(0, 0, 255, 255));
      }
    }
  }
  return image;
}

QByteArray images_response(int count) {
  QJsonArray data;
  for (int index = 0; index < count; ++index) {
    data.append(QJsonObject{{"b64_json", QString::fromLatin1(png_of(variation_image(index)).toBase64())}});
  }
  return QJsonDocument(QJsonObject{{"created", 1},
                                   {"data", data},
                                   {"usage", QJsonObject{{"input_tokens", 12}, {"output_tokens", 800}, {"total_tokens", 812}}}})
      .toJson(QJsonDocument::Compact);
}

// Opaque 8 px checkerboards, the second variation inverted: a pattern the tone match's mean
// shift cannot flatten away.
QByteArray checker_response(int count) {
  QJsonArray data;
  for (int index = 0; index < count; ++index) {
    QImage image(32, 16, QImage::Format_RGBA8888);
    for (int y = 0; y < 16; ++y) {
      for (int x = 0; x < 32; ++x) {
        const bool dark = ((x / 8 + y / 8) % 2 == 1) != (index > 0);
        image.setPixelColor(x, y, dark ? QColor(0, 0, 0, 255) : QColor(255, 255, 255, 255));
      }
    }
    data.append(QJsonObject{{"b64_json", QString::fromLatin1(png_of(image).toBase64())}});
  }
  return QJsonDocument(QJsonObject{{"created", 1}, {"data", data}}).toJson(QJsonDocument::Compact);
}

// A 16x8 three-frame GIF (frame delays 0.1, 0.2 and 0.3 s), as Patchy's own encoder writes it.
QByteArray three_frame_gif() {
  std::vector<patchy::gif::GifFrame> frames;
  for (int index = 0; index < 3; ++index) {
    patchy::gif::GifFrame frame;
    frame.palette = {patchy::RgbColor{0, 0, 0}, patchy::RgbColor{255, 0, 0}};
    frame.transparent_index = 0;
    frame.delay_cs = static_cast<std::uint16_t>(10 * (index + 1));
    frame.indexes.assign(16 * 8, 0);
    for (int y = 0; y < 8; ++y) {
      frame.indexes[static_cast<std::size_t>(y * 16 + index * 4)] = 1;  // a red column that moves
    }
    frames.push_back(std::move(frame));
  }
  const auto bytes = patchy::gif::encode_animation(16, 8, frames);
  return QByteArray(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(bytes.size()));
}

QByteArray gif_response() {
  QJsonArray data;
  data.append(QJsonObject{{"b64_json", QString::fromLatin1(three_frame_gif().toBase64())}});
  return QJsonDocument(QJsonObject{{"created", 1}, {"output_format", "gif"}, {"data", data}}).toJson(QJsonDocument::Compact);
}

// A one-request-per-connection HTTP/1.1 stand-in for api.openai.com.
struct FakeApi {
  struct Request {
    QByteArray method;
    QByteArray path;
    QByteArray headers;
    QByteArray body;
  };
  QTcpServer server;
  std::vector<Request> requests;
  int status{200};
  QByteArray reply_body;

  bool start() {
    if (!server.listen(QHostAddress::LocalHost, 0)) {
      return false;
    }
    QObject::connect(&server, &QTcpServer::newConnection, &server, [this] {
      while (auto* socket = server.nextPendingConnection()) {
        auto buffer = std::make_shared<QByteArray>();
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket, buffer] {
          buffer->append(socket->readAll());
          const auto header_end = buffer->indexOf("\r\n\r\n");
          if (header_end < 0) {
            return;
          }
          const auto headers = buffer->left(header_end);
          qsizetype length = 0;
          for (const auto& line : headers.split('\n')) {
            if (line.toLower().startsWith("content-length:")) {
              length = line.mid(15).trimmed().toLongLong();
            }
          }
          if (buffer->size() < header_end + 4 + length) {
            return;
          }
          const auto request_line = headers.left(headers.indexOf("\r\n")).split(' ');
          requests.push_back({request_line.value(0), request_line.value(1), headers, buffer->mid(header_end + 4, length)});
          const QByteArray reason = status == 200 ? "OK" : "Error";
          socket->write("HTTP/1.1 " + QByteArray::number(status) + " " + reason +
                        "\r\nContent-Type: application/json\r\nContent-Length: " + QByteArray::number(reply_body.size()) +
                        "\r\nConnection: close\r\n\r\n" + reply_body);
          socket->disconnectFromHost();
        });
        QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
      }
    });
    return true;
  }
  [[nodiscard]] QUrl base_url() const {
    return QUrl(QStringLiteral("http://127.0.0.1:%1/v1").arg(server.serverPort()));
  }
};

struct MemoryKeyStore final : openai::KeyStore {
  std::shared_ptr<QString> value;
  explicit MemoryKeyStore(std::shared_ptr<QString> shared) : value(std::move(shared)) {}
  [[nodiscard]] bool available() const override { return true; }
  [[nodiscard]] QString load() const override { return *value; }
  bool save(const QString& key) override {
    *value = key;
    return true;
  }
  bool clear() override {
    value->clear();
    return true;
  }
};

const patchy::Layer* find_layer_named(const patchy::Document& document, const std::string& name) {
  for (const auto& layer : document.layers()) {
    if (layer.name() == name) {
      return &layer;
    }
  }
  return nullptr;
}

// Request sizes stay inside the API's rules for any canvas: edges on the 16 px grid, aspect
// 1:3..3:1, the pixel floor and the long-edge ceiling.
void ui_openai_request_size_follows_the_canvas_within_api_limits() {
  const QSize canvases[] = {{64, 48},    {1920, 1080}, {1080, 1920}, {100, 1000}, {4000, 200},
                            {10, 10},    {8000, 8000}, {0, 0},       {1, 4000},   {2560, 1440}};
  for (const auto canvas : canvases) {
    const auto size = openai::fit_request_size(canvas);
    CHECK(size.width() % openai::kRequestSizeStep == 0 && size.height() % openai::kRequestSizeStep == 0);
    CHECK(size.width() <= 3 * size.height() && size.height() <= 3 * size.width());
    const auto pixels = static_cast<std::int64_t>(size.width()) * size.height();
    CHECK(pixels >= openai::kMinRequestPixels);
    CHECK(pixels <= openai::kMaxRequestPixels);
    CHECK(size.width() <= openai::kMaxRequestEdge && size.height() <= openai::kMaxRequestEdge);
  }
  CHECK(openai::fit_request_size({1024, 1024}) == QSize(1024, 1024));
  QImage chart(552,467,QImage::Format_RGBA8888);
  for (int y = 0; y < chart.height(); ++y)
    for (int x = 0; x < chart.width(); ++x) chart.setPixelColor(x,y,(x+y)%2 ? Qt::black : Qt::white);
  QImage mask(chart.size(),QImage::Format_Grayscale8);
  mask.fill(255);
  const auto aligned = openai::masked_edit_images(chart, mask, openai::markup_edge_pad(chart.size()), true, true);
  CHECK(openai::result_for_region(aligned.image,aligned)==chart);
  const auto wide = openai::fit_request_size({1920, 1080});
  CHECK(wide.width() == 1920);
  CHECK(openai::fit_request_size({3840, 2160}) == QSize(3840, 2160));
  CHECK(openai::fit_request_size({2560, 1440}) == QSize(2560, 1440));
  CHECK(std::abs(static_cast<double>(wide.width()) / wide.height() - 16.0 / 9.0) < 0.05);
  const auto clamped = openai::fit_request_size({4000, 200});
  CHECK(clamped.width() == 3 * clamped.height());
  CHECK(openai::size_parameter(QSize()) == QStringLiteral("auto"));
  CHECK(openai::size_parameter({1536, 1024}) == QStringLiteral("1536x1024"));
}

// The generations body carries the dialog's choices; the edits body carries each reference
// as an "image[]" PNG part and never a mask (docs/legal-constraints.md, "Prompt-driven image
// generation"); uploads carry no metadata from their source.
void ui_openai_request_bodies_send_references_without_a_mask() {
  openai::GenerateRequest request;
  request.model = QStringLiteral("gpt-image-2.6-flare");
  request.prompt = QStringLiteral("a cactus");
  request.size = QSize(1024, 1536);
  request.quality = QStringLiteral("low");
  request.background = QStringLiteral("transparent");
  request.count = 9;  // clamped to the dialog's ceiling
  const auto json = openai::generation_request_json(request);
  CHECK(json.value(QStringLiteral("model")).toString() == QStringLiteral("gpt-image-2.6-flare"));
  CHECK(json.value(QStringLiteral("prompt")).toString() == QStringLiteral("a cactus"));
  CHECK(json.value(QStringLiteral("size")).toString() == QStringLiteral("1024x1536"));
  CHECK(json.value(QStringLiteral("quality")).toString() == QStringLiteral("low"));
  CHECK(json.value(QStringLiteral("background")).toString() == QStringLiteral("transparent"));
  CHECK(json.value(QStringLiteral("output_format")).toString() == QStringLiteral("png"));
  CHECK(json.value(QStringLiteral("n")).toInt() == openai::kMaxImagesPerRequest);
  CHECK(!json.contains(QStringLiteral("mask")));

  auto tagged = half_transparent_image();
  tagged.setText(QStringLiteral("Comment"), QStringLiteral("camera-setting-canary"));
  CHECK(png_of(tagged).contains("camera-setting-canary"));  // the canary does reach a plain PNG
  const auto upload = openai::png_bytes(tagged);
  CHECK(upload.startsWith("\x89PNG"));
  CHECK(!upload.contains("camera-setting-canary"));
  CHECK(!upload.contains("tEXt") && !upload.contains("iTXt") && !upload.contains("eXIf"));

  {
    openai::GenerateRequest large;
    large.model = QStringLiteral("gpt-image-2");
    QImage photo(1536, 1024, QImage::Format_ARGB32);
    unsigned seed = 42;
    for (int y = 0; y < photo.height(); ++y) {
      for (int x = 0; x < photo.width(); ++x) {
        seed = seed * 1664525u + 1013904223u;
        photo.setPixel(x, y, qRgb(x / 8, y / 8, seed >> 24));
      }
    }
    photo.setText("Comment", "camera-setting-canary");
    large.edit_image = photo;
    const auto compact = openai::edits_multipart_body(large, "b", true);
    CHECK(compact.contains("image/jpeg"));
    CHECK(!compact.contains("camera-setting-canary"));
    CHECK(compact.size() < openai::edits_multipart_body(large, "b").size());
    large.edit_mask = QImage(photo.size(), QImage::Format_ARGB32);
    large.edit_mask.fill(Qt::transparent);
    CHECK(openai::edits_multipart_body(large, "b", true) == openai::edits_multipart_body(large, "b"));
    large.edit_mask = {};
    large.edit_image.setPixel(0, 0, 0);
    CHECK(openai::edits_multipart_body(large, "b", true) == openai::edits_multipart_body(large, "b"));
  }

  request.references = {tagged, half_transparent_image()};
  const QByteArray boundary = "patchy-test-boundary";
  const auto body = openai::edits_multipart_body(request, boundary);
  CHECK(body.count("name=\"image[]\"") == 2);
  CHECK(!body.contains("name=\"mask\""));
  CHECK(!body.contains("name=\"markup\""));
  CHECK(body.contains("name=\"moderation\"\r\n\r\nlow\r\n"));  // always the lowest filtering level
  CHECK(!body.contains("name=\"complexity\""));                    // Create keeps the model default
  CHECK(openai::generation_request_json(request).value(QStringLiteral("moderation")).toString() == QStringLiteral("low"));
  CHECK(!body.contains("camera-setting-canary"));
  CHECK(body.contains("name=\"prompt\"\r\n\r\na cactus\r\n"));
  CHECK(body.contains("name=\"size\"\r\n\r\n1024x1536\r\n"));
  CHECK(body.endsWith("--patchy-test-boundary--\r\n"));
}

// Returned PNGs keep their alpha; usage, API error bodies and the model list are read.
void ui_openai_responses_keep_alpha_usage_and_errors() {
  QString error;
  const auto result = openai::parse_images_response(images_response(2), &error);
  CHECK(error.isEmpty());
  CHECK(result.images.size() == 2);
  CHECK(result.images.front().format() == QImage::Format_RGBA8888);
  CHECK(result.images.front().pixelColor(2, 2) == QColor(255, 0, 0, 255));
  CHECK(result.images.front().pixelColor(30, 2).alpha() == 128);
  CHECK(result.total_tokens == 812 && result.output_tokens == 800 && result.input_tokens == 12);

  QString bad_error;
  CHECK(openai::parse_images_response("not json", &bad_error).images.empty());
  CHECK(!bad_error.isEmpty());
  QString empty_error;
  CHECK(openai::parse_images_response(R"({"data": []})", &empty_error).images.empty());
  CHECK(!empty_error.isEmpty());

  const QByteArray api_error = R"({"error": {"message": "Invalid size '1024x512'.", "type": "image_generation_user_error"}})";
  CHECK(openai::api_error_message(api_error, 400) == QStringLiteral("Invalid size '1024x512'."));
  // Plain-language errors, with a link where an OpenAI page fixes it.
  const QByteArray bad_key = R"({"error": {"message": "Incorrect API key provided: sk-ab***yz.", "code": "invalid_api_key"}})";
  CHECK(openai::api_error_message(bad_key, 401).contains(QStringLiteral("did not accept this API key")));
  CHECK(openai::api_error_help(bad_key, 401).url == QStringLiteral("https://platform.openai.com/api-keys"));
  const QByteArray quota =
      R"({"error": {"message": "You exceeded your current quota.", "type": "insufficient_quota", "code": "insufficient_quota"}})";
  CHECK(openai::api_error_message(quota, 429).contains(QStringLiteral("out of credit")));
  CHECK(openai::api_error_help(quota, 429).url.contains(QStringLiteral("billing")));
  const QByteArray limit = R"({"error": {"message": "Billing hard limit has been reached", "code": "billing_hard_limit_reached"}})";
  CHECK(openai::api_error_message(limit, 400).contains(QStringLiteral("spending limit")));
  CHECK(openai::api_error_help(limit, 400).url.contains(QStringLiteral("limits")));
  const QByteArray busy = R"({"error": {"message": "Rate limit reached", "code": "rate_limit_exceeded"}})";
  CHECK(openai::api_error_message(busy, 429).contains(QStringLiteral("Wait a moment")));
  CHECK(openai::api_error_help(busy, 429).url.isEmpty());
  const QByteArray safety = R"({"error": {"message": "Your request was rejected by the safety system.", "code": "moderation_blocked"}})";
  CHECK(openai::api_error_message(safety, 400).contains(QStringLiteral("safety system declined")));
  const QByteArray verify = R"({"error": {"message": "Your organization must be verified to use the model."}})";
  CHECK(openai::api_error_message(verify, 403).contains(QStringLiteral("verified OpenAI organization")));
  CHECK(openai::api_error_help(verify, 403).url.contains(QStringLiteral("organization/general")));
  CHECK(openai::api_error_message("", 503).contains(QStringLiteral("503")));
  CHECK(openai::api_error_message(R"({"error": {"message": "The model does not exist", "code": "model_not_found"}})", 404)
            .contains(QStringLiteral("cannot use the chosen model")));
  CHECK(openai::api_error_message("", 500).contains(QStringLiteral("500")));

  QString models_error;
  CHECK(openai::image_model_ids(R"({"output":{"models":[{"model":"qwen-image-3.5"},{"model":"qwen3.5"}]}})", &models_error)
        == QStringList{"qwen-image-3.5"});
  CHECK(openai::image_model_ids(R"({"data":[{"id":"doubao-seedream-new"},{"id":"doubao-seedream-new"}]})", &models_error)
        == QStringList{"doubao-seedream-new"});
  const auto models = openai::image_model_ids(
      R"({"data": [{"id": "gpt-5"}, {"id": "gpt-image-2"}, {"id": "gpt-image-2.6-flare"}, {"id": "chatgpt-image-latest"}]})",
      &models_error);
  CHECK(models_error.isEmpty());
  CHECK(models == QStringList({QStringLiteral("gpt-image-2.6-flare"), QStringLiteral("gpt-image-2"),
                               QStringLiteral("chatgpt-image-latest")}));
}

// A reference image file with a Unicode name opens; a large one is scaled to 3840 px.
void ui_openai_reference_files_open_from_unicode_paths() {
  const auto directory = patchy::test::unicode_artifact_dir(u8"openai-references");
  const auto cleanup = qScopeGuard([&] { patchy::test::remove_test_scratch_tree(directory.parent_path()); });
  for (const auto stem : patchy::test::kUnicodePathStems) {
    auto path = directory / patchy::test::unicode_path_piece(stem);
    path += ".png";
    CHECK(half_transparent_image().save(patchy::ui::to_qstring(path), "PNG"));
    QString error;
    const auto image = openai::load_reference_image_file(patchy::ui::to_qstring(path), &error);
    CHECK(error.isEmpty());
    CHECK(image.size() == QSize(32, 16));
    CHECK(image.pixelColor(30, 2).alpha() == 128);
  }
  QImage big(4096, 1024, QImage::Format_RGBA8888);
  big.fill(Qt::blue);
  CHECK(openai::prepare_reference_image(big).size() == QSize(3840, 960));
  QString missing_error;
  CHECK(openai::load_reference_image_file(patchy::ui::to_qstring(directory / "missing.png"), &missing_error).isNull());
  CHECK(!missing_error.isEmpty());
}

// Edit and Remove: the context is the whole canvas when it fits the request, else a wide
// area around the selection grown toward the API's aspect range; the request images keep the
// 16 px grid, the mask opens only where the selection is, Edit's markup rings it, padding is
// kept, and the result comes back at the region's size.
void ui_openai_masked_edit_images_follow_the_selection() {
  const QSize canvas(400, 300);
  CHECK(openai::context_region(QRect(100, 100, 40, 20), canvas) == QRect(QPoint(0, 0), canvas));
  CHECK(openai::context_region(QRect(500, 500, 10, 10), canvas).isEmpty());
  CHECK(openai::context_region(QRect(900, 600, 181, 144), QSize(2000, 1500)) == QRect(0, 0, 2000, 1500));
  // Edit (tight): a crop of the selection grown by its longer side (at least 160 px) each way,
  // unless that would cover half the canvas.
  CHECK(openai::context_region(QRect(859, 593, 181, 144), QSize(2000, 1500), true) == QRect(678, 412, 543, 506));
  CHECK(openai::context_region(QRect(900, 700, 40, 20), QSize(2000, 1500), true) == QRect(740, 540, 360, 340));
  CHECK(openai::context_region(QRect(100, 100, 40, 20), canvas, true) == QRect(QPoint(0, 0), canvas));
  // A large canvas: the selection's surroundings, a quarter of the canvas's longer side each way.
  const QSize large(8000, 6000);
  const auto region = openai::context_region(QRect(4000, 3000, 100, 50), large);
  CHECK(region.contains(QRect(4000, 3000, 100, 50)));
  CHECK(QRect(QPoint(0, 0), large).contains(region));
  CHECK(region.left() <= 4000 - 2000 && region.right() >= 4100 + 2000 - 1 && region.top() <= 3000 - 2000);
  CHECK(region.width() < 8000);
  // Grown past half the canvas, it is the whole canvas.
  CHECK(openai::context_region(QRect(1000, 1000, 5000, 3000), large) == QRect(QPoint(0, 0), large));
  // A wide strip on a tall-enough large canvas grows to 3:1.
  const auto strip = openai::context_region(QRect(0, 3000, 8000, 4), QSize(8000, 30000));
  CHECK(strip.width() <= 3 * strip.height());
  // On a strip-shaped canvas the region stays inside it and the request is padded instead.
  const auto thin = openai::context_region(QRect(0, 0, 1200, 20), QSize(1200, 100));
  CHECK(thin.height() <= 100);

  QImage context(300, 60, QImage::Format_RGBA8888);
  context.fill(QColor(10, 200, 30, 255));
  QImage coverage(300, 60, QImage::Format_Grayscale8);
  coverage.fill(0);
  for (int y = 20; y < 40; ++y) {
    for (int x = 100; x < 200; ++x) {
      coverage.scanLine(y)[x] = x == 100 ? 1 : 255;  // a soft edge still opens the mask
    }
  }
  const auto sent = openai::masked_edit_images(context, coverage);
  CHECK(sent.padded_size == QSize(300, 100));
  CHECK(sent.content_rect == QRect(0, 20, 300, 60));
  CHECK(sent.image.size() == sent.mask.size());
  CHECK(sent.image.width() % openai::kRequestSizeStep == 0 && sent.image.height() % openai::kRequestSizeStep == 0);
  CHECK(static_cast<std::int64_t>(sent.image.width()) * sent.image.height() >= openai::kMinRequestPixels);
  const auto at = [&](double x, double y) {
    return QPoint(static_cast<int>(x * sent.mask.width() / 300.0), static_cast<int>(y * sent.mask.height() / 100.0));
  };
  CHECK(sent.mask.pixelColor(at(150, 50)).alpha() == 0);    // selected: edit
  CHECK(sent.mask.pixelColor(at(20, 50)).alpha() == 255);   // outside: keep
  CHECK(sent.mask.pixelColor(at(150, 5)).alpha() == 255);   // padding: keep
  CHECK(sent.image.pixelColor(at(150, 5)).alpha() == 0);    // padding is transparent
  CHECK(sent.image.pixelColor(at(20, 50)).green() > 150);
  const auto back = openai::result_for_region(sent.image, sent);
  CHECK(back.size() == QSize(300, 60));
  CHECK(back.pixelColor(20, 30).green() > 150);
  // A selection reaching the context's left edge: Edit pads that side, so the ring lies off
  // the picture, and the result still comes back at the region's size.
  {
    QImage edge_cover(300, 60, QImage::Format_Grayscale8);
    edge_cover.fill(0);
    for (int y = 10; y < 50; ++y) {
      std::memset(edge_cover.scanLine(y), 255, 120);  // x 0..119, touching the left edge
    }
    const auto padded = openai::masked_edit_images(context, edge_cover, 12);
    CHECK(padded.content_rect.size() == QSize(300, 60));
    CHECK(padded.content_rect.x() >= 12);                       // padding on the left only
    CHECK(padded.padded_size.width() - padded.content_rect.right() - 1 >= 0);
    const auto edge_markup = openai::markup_overlay(edge_cover, padded);
    const double scale = static_cast<double>(edge_markup.width()) / padded.padded_size.width();
    bool red_left_of_picture = false;
    for (int x = 0; x < static_cast<int>(padded.content_rect.x() * scale); ++x) {
      const auto color = edge_markup.pixelColor(x, static_cast<int>((padded.content_rect.y() + 30) * scale));
      red_left_of_picture = red_left_of_picture || (color.alpha() == 255 && color.red() > 200);
    }
    CHECK(red_left_of_picture);
    CHECK(openai::result_for_region(padded.image, padded).size() == QSize(300, 60));
    CHECK(!openai::coverage_is_full(edge_cover));
    QImage all(4, 4, QImage::Format_Grayscale8);
    all.fill(255);
    CHECK(openai::coverage_is_full(all));
    CHECK(openai::markup_edge_pad(QSize(1000, 400)) == 20 && openai::markup_edge_pad(QSize(100, 40)) == 8);
  }
  // Edit's markup: the request's size, red just outside the selection, transparent on it and
  // away from it (so the API sees transparent pixels and the selected content stays visible).
  const auto markup = openai::markup_overlay(coverage, sent);
  CHECK(markup.size() == sent.image.size());
  CHECK(markup.pixelColor(at(150, 50)).alpha() == 0);
  CHECK(markup.pixelColor(at(20, 50)).alpha() == 0);
  bool red_above = false;
  for (int y = 0; y < 20 + 20; ++y) {  // the column above the selection's middle, in padded rows
    const auto color = markup.pixelColor(at(150, y));
    red_above = red_above || (color.alpha() == 255 && color.red() > 200 && color.green() < 60);
  }
  CHECK(red_above);

  // The edits body carries the image and its mask, and never reference images with them.
  openai::GenerateRequest request;
  request.model = openai::default_model();
  request.prompt = QString::fromLatin1(openai::kRemovePrompt);
  request.background = QStringLiteral("opaque");
  request.size = sent.image.size();
  request.edit_image = sent.image;
  request.edit_mask = sent.mask;
  request.complexity = QString::fromLatin1(openai::kMaskedEditComplexity);
  const auto body = openai::edits_multipart_body(request, "b");
  CHECK(body.count("name=\"image[]\"") == 1);
  CHECK(body.count("name=\"mask\"") == 1);
  CHECK(!body.contains("name=\"markup\""));
  CHECK(body.contains("name=\"background\"\r\n\r\nopaque\r\n"));
  CHECK(body.contains("name=\"complexity\"\r\n\r\nlow\r\n"));
  // Edit: the markup instead of the mask (the API refuses both together).
  request.edit_mask = QImage();
  request.edit_markup = markup;
  const auto markup_body = openai::edits_multipart_body(request, "b");
  CHECK(markup_body.count("name=\"markup\"") == 1);
  CHECK(!markup_body.contains("name=\"mask\""));
  // A generated, translated patch with one deliberate edit should regain its original landmarks.
  QImage reference(230,190,QImage::Format_RGBA8888);
  reference.fill(Qt::white);
  {
    QPainter brush(&reference);
    for (int dot=1; dot<=220; ++dot)
      brush.fillRect((dot*37+dot*dot)%220,(dot*71+dot*dot/5)%180,2+dot%7,3+dot%9,Qt::black);
  }
  QImage shifted(reference.size(),reference.format());
  shifted.fill(Qt::white);
  {
    QPainter brush(&shifted);
    brush.drawImage(5,-4,reference);
    brush.fillRect(96,70,18,21,Qt::red);
  }
  openai::MaskedEditImages geometry;
  geometry.padded_size=reference.size();
  geometry.content_rect=reference.rect();
  const auto registered=openai::aligned_edit_result(shifted,geometry,reference);
  CHECK(registered.copy(14,14,65,140)==reference.copy(14,14,65,140));
  CHECK(registered.pixelColor(96,80)==QColor(Qt::red));
  CHECK(openai::aligned_edit_result(reference,geometry,reference)==reference);
  QImage flat=reference; flat.fill(Qt::gray);
  CHECK(openai::aligned_edit_result(shifted,geometry,flat)==shifted);
}

// Describe: the request carries the fixed instruction and the image scaled down to the cap
// as a data URL, asks OpenAI not to store it, and the reply's text parts are joined; a
// refusal or an empty reply is an error.
void ui_openai_describe_request_and_reply() {
  QImage big(3000, 1500, QImage::Format_RGBA8888);
  big.fill(QColor(20, 120, 220, 255));
  const auto json = openai::describe_request_json(big, QStringLiteral("gpt-test"));
  CHECK(json.value(QStringLiteral("model")).toString() == QStringLiteral("gpt-test"));
  CHECK(json.value(QStringLiteral("store")).toBool(true) == false);
  const auto content = json.value(QStringLiteral("input")).toArray().at(0).toObject().value(QStringLiteral("content")).toArray();
  CHECK(content.size() == 2);
  CHECK(content.at(0).toObject().value(QStringLiteral("text")).toString() == QString::fromLatin1(openai::kDescribeInstructions));
  const auto url = content.at(1).toObject().value(QStringLiteral("image_url")).toString();
  CHECK(url.startsWith(QStringLiteral("data:image/png;base64,")));
  const auto sent = QImage::fromData(QByteArray::fromBase64(url.mid(22).toLatin1()));
  CHECK(sent.size() == QSize(openai::kDescribeMaxEdge, openai::kDescribeMaxEdge / 2));
  QImage small(40, 20, QImage::Format_RGBA8888);
  small.fill(Qt::red);
  const auto small_url = openai::describe_request_json(small, QStringLiteral("m"))
                             .value(QStringLiteral("input")).toArray().at(0).toObject()
                             .value(QStringLiteral("content")).toArray().at(1).toObject()
                             .value(QStringLiteral("image_url")).toString();
  CHECK(QImage::fromData(QByteArray::fromBase64(small_url.mid(22).toLatin1())).size() == QSize(40, 20));  // never scaled up

  QString error;
  const auto reply = openai::parse_describe_response(
      R"({"output": [{"type": "reasoning"}, {"type": "message", "content": [{"type": "output_text", "text": "First."},
          {"type": "output_text", "text": "Second."}]}], "usage": {"total_tokens": 42}})", &error);
  CHECK(error.isEmpty());
  CHECK(reply.text == QStringLiteral("First.\n\nSecond."));
  CHECK(reply.total_tokens == 42);
  QString refusal_error;
  CHECK(openai::parse_describe_response(
            R"({"output": [{"type": "message", "content": [{"type": "refusal", "refusal": "I can't help with that."}]}]})",
            &refusal_error)
            .text.isEmpty());
  CHECK(refusal_error.contains(QStringLiteral("I can't help with that.")));
  QString empty_error;
  (void)openai::parse_describe_response(R"({"output": []})", &empty_error);
  CHECK(!empty_error.isEmpty());
  QString junk_error;
  (void)openai::parse_describe_response("not json", &junk_error);
  CHECK(!junk_error.isEmpty());
}

// Seams: dilation grows the mask, the feather softens it, the tone match moves the result's
// mean onto the original over the ring, and the weighted blend composes like a masked layer.
void ui_openai_seam_helpers_dilate_feather_and_match_tone() {
  CHECK(openai::seam_band(QSize(10, 8)) == 4);
  CHECK(openai::seam_band(QSize(500, 200)) == 20);
  CHECK(openai::seam_band(QSize(4000, 100)) == 32);
  QImage dot(21, 21, QImage::Format_Grayscale8);
  dot.fill(0);
  dot.setPixel(10, 10, qRgb(255, 255, 255));
  const auto grown = openai::dilate_coverage(dot, 3);
  CHECK(openai::coverage_bounds(grown) == QRect(7, 7, 7, 7));
  CHECK(openai::coverage_bounds(dot) == QRect(10, 10, 1, 1));
  QImage empty(8, 8, QImage::Format_Grayscale8);
  empty.fill(0);
  CHECK(openai::coverage_bounds(empty).isEmpty());
  const auto soft = openai::feather_coverage(grown, 2.0);
  CHECK(soft.pixelColor(10, 10).red() > 128);
  CHECK(soft.pixelColor(5, 10).red() > 0 && soft.pixelColor(5, 10).red() < 128);
  CHECK(soft.pixelColor(0, 0).red() == 0);
  // The ring sits outside three bands and the tone match shifts by the ring's mean difference.
  QImage cover(60, 60, QImage::Format_Grayscale8);
  cover.fill(0);
  for (int y = 28; y < 32; ++y) {
    for (int x = 28; x < 32; ++x) {
      cover.setPixel(x, y, qRgb(255, 255, 255));
    }
  }
  const auto ring = openai::tone_ring(cover, 4);
  CHECK(ring.pixelColor(30, 30).red() == 0);       // inside the changed area
  CHECK(ring.pixelColor(30, 28 - 14).red() == 255);  // just past 3 bands (12 px) above the top edge
  CHECK(ring.pixelColor(2, 2).red() == 0);
  QImage original(60, 60, QImage::Format_RGBA8888);
  original.fill(QColor(120, 100, 80, 255));
  QImage result(60, 60, QImage::Format_RGBA8888);
  result.fill(QColor(100, 110, 60, 255));
  const auto matched = openai::match_tone(result, original, ring);
  CHECK(matched.pixelColor(30, 30) == QColor(120, 100, 80, 255));
  CHECK(openai::match_tone(result, original, QImage(60, 60, QImage::Format_Grayscale8)).size() == QSize(60, 60));
  QImage weight(60, 60, QImage::Format_Grayscale8);
  weight.fill(0);
  weight.setPixel(5, 5, qRgb(255, 255, 255));
  const auto blended = openai::blend_with_weight(original, result, weight);
  CHECK(blended.pixelColor(5, 5) == QColor(100, 110, 60, 255));
  CHECK(blended.pixelColor(6, 5) == QColor(120, 100, 80, 255));
  const auto prompt = openai::animation_prompt(QStringLiteral("the flag waves"), 6, true);
  CHECK(prompt.contains(QStringLiteral("exactly 6 sequential frames")));
  CHECK(prompt.contains(QStringLiteral("Animate the provided image")));
  CHECK(prompt.endsWith(QStringLiteral("Motion: the flag waves")));
  CHECK(!openai::animation_prompt(QStringLiteral("x"), 6, false).contains(QStringLiteral("provided image")));
  CHECK(openai::animation_prompt(QStringLiteral("x"), 6, true, 2).contains(QStringLiteral("Animate the first provided image")));
  CHECK(openai::animation_prompt(QStringLiteral("x"), 6, false, 2).startsWith(QStringLiteral("Use the provided images as references")));
}

void ui_openai_deep_blend() {
  QImage selection(256, 160, QImage::Format_Grayscale8);
  selection.fill(255);
  for (int y = 50; y < 80; ++y) std::fill_n(selection.scanLine(y) + 50, 20, uchar{0});
  const auto total_alpha = [](const QImage& mask) {
    double total = 0;
    for (int y = 0; y < mask.height(); ++y)
      for (int x = 0; x < mask.width(); ++x) total += mask.constScanLine(y)[x];
    return total;
  };
  auto alpha = [](const QImage& mask, int x, int y) { return mask.constScanLine(y)[x]; };
  CHECK(openai::deep_blend_coverage(selection, 0) == selection);
  const auto start = openai::deep_blend_coverage(selection, 1);
  const auto full = openai::deep_blend_coverage(selection, 100);
  CHECK(std::abs(total_alpha(start) / total_alpha(selection) - 0.92) < 0.005);
  CHECK(std::abs(total_alpha(full) / total_alpha(selection) - 0.50) < 0.005);
  CHECK(alpha(full, 200, 1) == 0);
  CHECK(alpha(full, 200, 20) > 0 && alpha(full, 200, 20) < 255);
  CHECK(alpha(full, 200, 80) == 255);
  CHECK(alpha(full, 59, 60) == 0 && alpha(full, 70, 60) < alpha(start, 70, 60));
}

void ui_openai_deep_blend_in_dialog() {
  SettingsGroupRestorer settings(QStringLiteral("imageServices"));
  patchy::ui::app_settings().setValue("imageServices/provider", 0);
  patchy::ui::app_settings().setValue("imageServices/delaySubmission", false);
  auto key = std::make_shared<QString>(QStringLiteral("fixture"));
  openai::set_key_store_factory_for_testing([key] { return std::make_unique<MemoryKeyStore>(key); });
  const auto store = qScopeGuard([] { openai::set_key_store_factory_for_testing(nullptr); });
  FakeApi api;
  CHECK(api.start());
  api.reply_body = images_response(1);
  patchy::ui::MainWindow window;
  show_window(window);
  patchy::Document document(128, 96, patchy::PixelFormat::rgba8());
  document.add_pixel_layer("Base", solid_pixels(128, 96, patchy::PixelFormat::rgba8(), Qt::white));
  window.add_document_session(std::move(document), QStringLiteral("Deep blend"));
  patchy::ui::OpenAiImagesDialog dialog(&window);
  dialog.show_operation(patchy::ui::OpenAiImagesDialog::EditTab);
  dialog.show();
  QApplication::processEvents();
  dialog.client().set_base_url(api.base_url());
  auto* deep = dialog.findChild<QSlider*>("openAiImagesDeepBlendSlider");
  auto* edge = dialog.findChild<QSlider*>("openAiImagesEdgeBlendSlider");
  CHECK(deep && edge && deep->value() == 0 && deep->isVisible());
  CHECK(edge->mapToGlobal(QPoint()).y() < deep->mapToGlobal(QPoint()).y());
  dialog.findChild<QComboBox*>("openAiImagesTargetCombo")->setCurrentIndex(0);
  dialog.findChild<QPlainTextEdit*>("openAiImagesEditPromptEdit")->setPlainText(QStringLiteral("Make it warm"));
  dialog.findChild<QPushButton*>("openAiImagesGenerateButton")->click();
  CHECK(wait_until([&] { return !dialog.busy() && dialog.result_count() == 1; }));
  CHECK(api.requests.size() == 1);
  const auto displayed = [&]() {
    return find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)), "gpt-Make it warm");
  };
  CHECK(displayed() && !displayed()->mask());
  deep->setValue(100);
  CHECK(wait_until([&] { return displayed()->mask().has_value(); }));
  CHECK(displayed()->mask()->pixels.row(0)[0] == 0 && displayed()->mask()->pixels.row(48)[64] == 255);
  deep->setValue(0);
  CHECK(wait_until([&] { return !displayed()->mask(); }));
  CHECK(api.requests.size() == 1);

  auto* canvas = patchy::ui::MainWindowTestAccess::canvas(window);
  patchy::PixelBuffer selection(48, 36, patchy::PixelFormat::gray8());
  std::fill(selection.data().begin(), selection.data().end(), std::uint8_t{255});
  canvas->set_selection_from_coverage(QRect(20, 16, 48, 36), selection);
  dialog.findChild<QCheckBox*>("aiIncludeSurroundings")->setChecked(true);
  edge->setValue(30);
  dialog.findChild<QPlainTextEdit*>("openAiImagesEditPromptEdit")->setPlainText(QStringLiteral("New tone"));
  dialog.findChild<QPushButton*>("openAiImagesGenerateButton")->click();
  CHECK(wait_until([&] { return !dialog.busy() && api.requests.size() == 2; }));
  const auto current_mask = [&]() -> const patchy::LayerMask& {
    const auto* layer = find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)),
                                         "gpt-New tone");
    CHECK(layer && layer->mask());
    return *layer->mask();
  };
  const double initial_feather = current_mask().feather;
  CHECK(initial_feather > 0.0);
  deep->setValue(100);
  CHECK(wait_until([&] { return current_mask().feather == 0.0; }));
  auto& theme = patchy::ui::ThemeManager::instance();
  const auto previous_theme = theme.preference();
  const auto restore_theme = qScopeGuard([&] { theme.set_preference(previous_theme, false); });
  for (const auto scheme : {patchy::ui::ColorSchemePreference::Light, patchy::ui::ColorSchemePreference::Dark}) {
    theme.set_preference(scheme, false);
    QApplication::processEvents();
    CHECK(edge->isVisible() && deep->isVisible() && deep->value() == 100);
    (void)capture_widget_artifact(scheme == patchy::ui::ColorSchemePreference::Light ?
                                 "deep_blend_light" : "deep_blend_dark", dialog);
  }
  deep->setValue(0);
  CHECK(wait_until([&] { return current_mask().feather == initial_feather; }));
  CHECK(api.requests.size() == 2);
}

// Animate: the GIF request fields, and the returned GIF's frames with their delays.
void ui_openai_gif_requests_and_frames() {
  // Full color: the grid for each frame count (fewest spare cells, columns >= rows, at most
  // 3:1), slicing in reading order, and the fixed sheet wording around the motion.
  const auto layout_of = [](int frames) {
    const auto layout = openai::sheet_layout(frames);
    return QSize(layout.columns, layout.rows);
  };
  CHECK(layout_of(2) == QSize(2, 1));
  CHECK(layout_of(4) == QSize(2, 2));
  CHECK(layout_of(5) == QSize(3, 2));  // rounds up to 6
  CHECK(layout_of(7) == QSize(4, 2));
  CHECK(layout_of(9) == QSize(3, 3));
  CHECK(layout_of(10) == QSize(5, 2));
  CHECK(layout_of(11) == QSize(4, 3));
  CHECK(layout_of(13) == QSize(5, 3));
  CHECK(layout_of(16) == QSize(4, 4));
  for (int frames = openai::kMinGifFrames; frames <= openai::kMaxGifFrames; ++frames) {
    const auto layout = openai::sheet_layout(frames);
    CHECK(layout.frames() >= frames && layout.columns >= layout.rows && layout.columns <= 3 * layout.rows);
    // The sheet at the largest frame size the count allows stays within the API's limits.
    const int edge = openai::max_gif_frame_edge(frames);
    CHECK(layout.columns * edge <= 3840);
    CHECK(static_cast<std::int64_t>(layout.columns) * edge * layout.rows * edge <= 3840LL * 2160LL);
  }
  QImage sheet(30, 20, QImage::Format_RGBA8888);
  const QColor panel_colors[] = {Qt::red, Qt::green, Qt::blue, Qt::yellow, Qt::cyan, Qt::magenta};
  for (int index = 0; index < 6; ++index) {
    QPainter painter(&sheet);
    painter.fillRect(QRect((index % 3) * 10, (index / 3) * 10, 10, 10), panel_colors[index]);
  }
  const auto sliced = openai::sheet_frames(sheet, openai::sheet_layout(5), 150);
  CHECK(sliced.size() == 6);
  for (std::size_t index = 0; index < sliced.size() && index < 6; ++index) {
    CHECK(sliced[index].image.size() == QSize(10, 10) && sliced[index].delay_ms == 150);
    CHECK(sliced[index].image.pixelColor(5, 5) == panel_colors[index]);
  }
  // Two 512 px frames would make a 1024 x 512 sheet, under the API's smallest image: the request
  // is enlarged (same shape) and the frames scale back to 512 px.
  const auto small_request = openai::sheet_request_size(openai::sheet_layout(2), 512);
  CHECK(static_cast<std::int64_t>(small_request.width()) * small_request.height() >= openai::kMinRequestPixels);
  CHECK(small_request.width() == 2 * small_request.height());
  CHECK(openai::sheet_request_size(openai::sheet_layout(9), 512) == QSize(1536, 1536));
  QImage big_sheet(small_request, QImage::Format_RGBA8888);
  big_sheet.fill(Qt::red);
  const auto scaled = openai::sheet_frames(big_sheet, openai::sheet_layout(2), 100, QSize(512, 512));
  CHECK(scaled.size() == 2 && scaled.front().image.size() == QSize(512, 512));
  const auto sheet_prompt = openai::sheet_animation_prompt(QStringLiteral("the flag waves"), openai::sheet_layout(9), false);
  CHECK(sheet_prompt.contains(QStringLiteral("exactly 9 sequential frames")));
  CHECK(sheet_prompt.contains(QStringLiteral("3 columns and 3 rows")));
  CHECK(sheet_prompt.endsWith(QStringLiteral("Motion: the flag waves")));
  openai::GenerateRequest request;
  request.model = openai::default_model();
  request.prompt = QStringLiteral("a waving flag");
  request.size = QSize(512, 512);
  request.animated_gif = true;
  request.frame_count = 40;          // clamped to 16
  request.frame_duration_ms = 5;     // clamped to 20
  const auto json = openai::generation_request_json(request);
  CHECK(json.value(QStringLiteral("output_format")).toString() == QStringLiteral("gif"));
  CHECK(json.value(QStringLiteral("frame_count")).toInt() == openai::kMaxGifFrames);
  CHECK(json.value(QStringLiteral("frame_duration_ms")).toInt() == openai::kMinGifFrameMs);
  request.references = {half_transparent_image()};
  request.frame_count = 6;
  const auto body = openai::edits_multipart_body(request, "b");
  CHECK(body.contains("name=\"output_format\"\r\n\r\ngif\r\n"));
  CHECK(body.contains("name=\"frame_count\"\r\n\r\n6\r\n"));
  CHECK(body.count("name=\"image[]\"") == 1);
  CHECK(!body.contains("name=\"mask\""));

  CHECK(openai::max_gif_frame_edge(2) == 960 && openai::max_gif_frame_edge(9) == 960);
  CHECK(openai::max_gif_frame_edge(10) == 720 && openai::max_gif_frame_edge(16) == 720);
  QString error;
  const auto frames = openai::gif_frames(three_frame_gif(), &error);
  CHECK(error.isEmpty());
  CHECK(frames.size() == 3);
  if (frames.size() == 3) {
    CHECK(frames[0].delay_ms == 100 && frames[1].delay_ms == 200 && frames[2].delay_ms == 300);
    CHECK(frames[0].image.size() == QSize(16, 8));
    CHECK(frames[1].image.pixelColor(4, 2) == QColor(255, 0, 0, 255));
    CHECK(frames[1].image.pixelColor(0, 2).alpha() == 0);
  }
  QString still_error;
  CHECK(openai::gif_frames(png_of(half_transparent_image()), &still_error).empty());
  CHECK(!still_error.isEmpty());
}

// Expand: the frame holds the visible image at (left, top) of the grown canvas, the coverage
// opens only the new area, and a large canvas is scaled down to the frame budget.
void ui_openai_expand_frame_marks_only_the_new_area() {
  QImage visible(100, 60, QImage::Format_RGBA8888);
  visible.fill(QColor(200, 30, 30, 255));
  const auto frame = openai::expand_frame(visible, QMargins(50, 0, 50, 10));
  CHECK(frame.context.size() == QSize(200, 70));
  CHECK(frame.coverage.size() == QSize(200, 70));
  CHECK(frame.context.pixelColor(100, 30) == QColor(200, 30, 30, 255));
  CHECK(frame.context.pixelColor(10, 30).alpha() == 0);
  CHECK(frame.coverage.pixelColor(10, 30).red() == 255);   // new: edit
  CHECK(frame.coverage.pixelColor(190, 30).red() == 255);  // new: edit
  CHECK(frame.coverage.pixelColor(100, 65).red() == 255);  // new bottom: edit
  CHECK(frame.coverage.pixelColor(100, 30).red() == 0);    // original: keep
  QImage big(4000, 3000, QImage::Format_RGBA8888);
  big.fill(Qt::gray);
  const auto scaled = openai::expand_frame(big, QMargins(1000, 0, 1000, 0));
  CHECK(static_cast<std::int64_t>(scaled.context.width()) * scaled.context.height() <= openai::kExpandFramePixels + 4096);
  CHECK(std::abs(static_cast<double>(scaled.context.width()) / scaled.context.height() - 2.0) < 0.01);
  CHECK(openai::expand_frame(visible, QMargins(-1, 0, 0, 0)).context.isNull());
}

// The plain-file key store (Linux, the Flatpak): a Unicode path works, the file is owner-only
// where the file system has permissions, and clear() deletes it.
void ui_openai_file_key_store_keeps_the_key_owner_only() {
  const auto directory = patchy::test::unicode_artifact_dir(u8"openai-key-store");
  const auto cleanup = qScopeGuard([&] { patchy::test::remove_test_scratch_tree(directory.parent_path()); });
  const auto path = patchy::ui::to_qstring(directory / patchy::test::unicode_path_piece(patchy::test::kUnicodeCombinedStem));
  auto store = openai::make_file_key_store(path);
  CHECK(store->available() && store->unencrypted_file());
  CHECK(store->load().isEmpty());
  CHECK(store->save(QStringLiteral("sk-file-key\n")));
  CHECK(QFile::exists(path));
  CHECK(store->load() == QStringLiteral("sk-file-key"));
#if !defined(Q_OS_WIN)
  const auto permissions = QFile::permissions(path);
  CHECK((permissions & (QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ReadOther |
                        QFileDevice::WriteOther)) == 0);
  CHECK((permissions & QFileDevice::ReadOwner) != 0 && (permissions & QFileDevice::WriteOwner) != 0);
#endif
  CHECK(store->save(QStringLiteral("sk-second")));
  CHECK(store->load() == QStringLiteral("sk-second"));
  CHECK(store->clear());
  CHECK(!QFile::exists(path));
  CHECK(store->clear());
  CHECK(openai::key_file_path().endsWith(QStringLiteral("/openai-api-key")));
}

// The dialog's own steps, run inside run_non_modal_dialog's loop; they end by closing it.
void run_openai_dialog_steps(patchy::ui::MainWindow& window, FakeApi& api, const std::shared_ptr<QString>& stored_key,
                             std::size_t layers_before) {
  auto* dialog = window.findChild<patchy::ui::OpenAiImagesDialog*>("openAiImagesDialog");
  CHECK(dialog != nullptr);
  if (dialog == nullptr) {
    return;
  }
  dialog->client().set_base_url(api.base_url());
  auto* key_edit = dialog->findChild<QLineEdit*>(QStringLiteral("openAiImagesKeyEdit"));
  auto* remember = dialog->findChild<QCheckBox*>(QStringLiteral("openAiImagesRememberCheck"));
  auto* prompt = dialog->findChild<QPlainTextEdit*>(QStringLiteral("openAiImagesPromptEdit"));
  auto* generate = dialog->findChild<QPushButton*>(QStringLiteral("openAiImagesGenerateButton"));
  auto* status = dialog->findChild<QLabel*>(QStringLiteral("openAiImagesStatusLabel"));
  auto* count_two = dialog->findChild<QToolButton*>(QStringLiteral("openAiImagesCount2"));
  auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("openAiImagesModeTabs"));
  auto* models = dialog->findChild<QComboBox*>(QStringLiteral("openAiImagesModelCombo"));
  auto* references = dialog->findChild<QListWidget*>(QStringLiteral("openAiImagesReferenceList"));
  auto* paste = dialog->findChild<QPushButton*>(QStringLiteral("openAiImagesPasteReferenceButton"));
  auto* remove = dialog->findChild<QPushButton*>(QStringLiteral("openAiImagesRemoveReferenceButton"));
  const bool found = key_edit != nullptr && remember != nullptr && prompt != nullptr && generate != nullptr &&
                     status != nullptr && count_two != nullptr && tabs != nullptr && models != nullptr &&
                     references != nullptr && paste != nullptr && remove != nullptr;
  CHECK(found);
  if (!found) {
    dialog->reject();
    return;
  }
  CHECK(key_edit->echoMode() == QLineEdit::Password);
  CHECK(dialog->findChild<QToolButton*>(QStringLiteral("openAiImagesKeyStorageInfoButton")) != nullptr);
  (void)capture_widget_artifact("ui_openai_images_dialog", *dialog);
  auto* dock = window.findChild<QDockWidget*>("studio.openAiToolsDock");
  CHECK(dock && dock->isVisible() && dock->findChild<QScrollArea*>());
  CHECK(tabs->currentIndex() == patchy::ui::OpenAiImagesDialog::RemoveTab);
  auto* removal = dialog->findChild<QPlainTextEdit*>("openAiImagesRemovePromptEdit");
  CHECK(removal && removal->isVisible());
  if (removal) {
    removal->setPlainText(QStringLiteral("keep the shadow"));
    tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::EditTab);
    tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::RemoveTab);
    CHECK(removal->toPlainText() == QStringLiteral("keep the shadow"));
    removal->clear();
  }
  for (int i = 0; i < tabs->count(); ++i) {
    auto* operation = dialog->findChild<QToolButton*>(QStringLiteral("openAiOperation%1").arg(i));
    CHECK(operation && operation->isVisible());
    operation->click();
    CHECK(tabs->currentIndex() == i);
  }
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::CreateTab);

  // One tab per operation, all enabled; the action button is named after the current one.
  CHECK(tabs->count() == 7);
  // The key, model and quality live on the last tab, Config, which has no action button.
  CHECK(tabs->tabText(patchy::ui::OpenAiImagesDialog::ConfigTab) == QStringLiteral("Config"));
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::ConfigTab);
  CHECK(key_edit->isVisible() && !generate->isVisible());
  CHECK(dialog->findChild<QComboBox*>(QStringLiteral("openAiImagesModelCombo"))->isVisible());
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::CreateTab);
  CHECK(!key_edit->isVisible() && generate->isVisible());
  for (int index = 0; index < tabs->count(); ++index) {
    CHECK(tabs->isTabEnabled(index));
  }
  CHECK(generate->text() == QStringLiteral("Create"));
  // Only the GPT Image 2.6 models, and a saved older model falls back to the default.
  CHECK(models->count() == 2);
  for (int row = 0; row < models->count(); ++row) {
    CHECK(models->itemData(row).toString().startsWith(QStringLiteral("gpt-image-2.6-")));
  }
  CHECK(models->currentData().toString() == openai::default_model());

  // Paste: greyed out without an image; the button and Ctrl+V add one; the prompt keeps text
  // paste and hands an image-only clipboard to the references.
  auto* clipboard = QApplication::clipboard();
  clipboard->clear();
  QApplication::processEvents();
  CHECK(!paste->isEnabled());
  CHECK(!dialog->paste_references_from_clipboard());
  clipboard->setImage(half_transparent_image());
  QApplication::processEvents();
  CHECK(paste->isEnabled());
  paste->click();
  CHECK(dialog->reference_count() == 1);
  // Window shortcuts fire only in the active window.
  dialog->activateWindow();
  CHECK(QTest::qWaitForWindowActive(dialog));
  references->setFocus();
  QTest::keyClick(references, Qt::Key_V, Qt::ControlModifier);
  CHECK(dialog->reference_count() == 2);
  // Patchy's hotkeys are application-wide; the dialog claims Paste, so nothing lands in the
  // document.
  CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before);
  prompt->setFocus();
  prompt->paste();
  CHECK(dialog->reference_count() == 3);
  CHECK(prompt->toPlainText().isEmpty());
  clipboard->setText(QStringLiteral("a red ball"));
  prompt->paste();
  CHECK(prompt->toPlainText() == QStringLiteral("a red ball"));
  CHECK(dialog->reference_count() == 3);
  references->selectAll();
  remove->click();
  CHECK(dialog->reference_count() == 0);
  clipboard->clear();
  prompt->clear();

  // References are numbered as the request sends them (the prompt says "image 2"), and the
  // numbers close up when one is removed.
  dialog->add_reference_for_testing(half_transparent_image(), QStringLiteral("Cat"));
  dialog->add_reference_for_testing(half_transparent_image(), QStringLiteral("Hat"));
  CHECK(references->item(0)->text() == QStringLiteral("1. Cat") && references->item(1)->text() == QStringLiteral("2. Hat"));
  CHECK(references->item(1)->toolTip().startsWith(QStringLiteral("Image 2: Hat")));
  references->clearSelection();
  references->item(0)->setSelected(true);
  remove->click();
  CHECK(dialog->reference_count() == 1 && references->item(0)->text() == QStringLiteral("1. Hat"));
  // The X in a thumbnail's top-right corner removes that reference.
  QApplication::processEvents();
  const auto hat_rect = references->visualItemRect(references->item(0));
  QTest::mouseClick(references->viewport(), Qt::LeftButton, Qt::NoModifier,
                    QPoint(hat_rect.right() - 9, hat_rect.top() + 10));
  CHECK(wait_until([&] { return dialog->reference_count() == 0; }, 2000));
  references->selectAll();
  remove->click();

  // Dropping image files from outside adds them in order (Unicode paths included); image data
  // dragged from a browser adds one; a text drag is refused.
  {
    const auto drop_directory = patchy::test::unicode_artifact_dir(u8"openai-reference-drops");
    const auto drop_cleanup = qScopeGuard([&] { patchy::test::remove_test_scratch_tree(drop_directory.parent_path()); });
    QList<QUrl> urls;
    for (const auto stem : patchy::test::kUnicodePathStems) {
      auto path = drop_directory / patchy::test::unicode_path_piece(stem);
      path += ".png";
      CHECK(half_transparent_image().save(patchy::ui::to_qstring(path), "PNG"));
      urls.push_back(QUrl::fromLocalFile(patchy::ui::to_qstring(path)));
    }
    const auto drop = [&](QMimeData& mime) {
      QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(references->viewport(), &enter);
      if (!enter.isAccepted()) {
        return false;
      }
      QDropEvent dropped(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(references->viewport(), &dropped);
      return dropped.isAccepted();
    };
    QMimeData files;
    files.setUrls(urls);
    CHECK(drop(files));
    CHECK(dialog->reference_count() == static_cast<int>(urls.size()));
    CHECK(references->item(0)->text().startsWith(QStringLiteral("1. ")));
    QMimeData image_data;
    image_data.setImageData(half_transparent_image());
    CHECK(drop(image_data));
    CHECK(dialog->reference_count() == static_cast<int>(urls.size()) + 1);
    QMimeData text_only;
    text_only.setText(QStringLiteral("not an image"));
    CHECK(!drop(text_only));
    CHECK(dialog->reference_count() == static_cast<int>(urls.size()) + 1);
    CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before);
  }
  references->selectAll();
  remove->click();
  CHECK(dialog->reference_count() == 0);

  // Nothing is sent without a prompt.
  key_edit->setText(QStringLiteral("sk-test-key"));
  generate->click();
  CHECK(api.requests.empty() && !dialog->busy());

  remember->setChecked(true);
  prompt->setPlainText(QStringLiteral("a red ball"));
  generate->click();
  // While the request runs, the action button says so and spins; it is back afterwards.
  CHECK(dialog->busy());
  CHECK(generate->text() == QStringLiteral("Creating...") && !generate->icon().isNull());
  (void)capture_widget_artifact("ui_openai_images_dialog_busy", *dialog);
  CHECK(wait_until([&] { return !dialog->busy() && !api.requests.empty(); }));
  CHECK(generate->text() == QStringLiteral("Create") && generate->icon().isNull());
  CHECK(*stored_key == QStringLiteral("sk-test-key"));
  CHECK(api.requests.size() == 1);
  auto* lastTask = dialog->findChild<QLabel*>("aiLastTaskSummary");
  CHECK(lastTask && lastTask->text().contains("Completed") && lastTask->text().contains("1/1"));
  CHECK(lastTask->text().contains("Returned 32x16"));
  const auto& first = api.requests.front();
  CHECK(first.method == "POST" && first.path == "/v1/images/generations");
  CHECK(first.headers.toLower().contains("authorization: bearer sk-test-key"));
  const auto body = QJsonDocument::fromJson(first.body).object();
  CHECK(body.value(QStringLiteral("prompt")).toString() == QStringLiteral("a red ball"));
  CHECK(body.value(QStringLiteral("background")).toString() == QStringLiteral("transparent"));
  CHECK(body.value(QStringLiteral("size")).toString() == openai::size_parameter(openai::fit_request_size({64, 48})));

  const auto& doc = std::as_const(patchy::ui::MainWindowTestAccess::document(window));
  CHECK(doc.layers().size() == layers_before + 1);
  const auto* added = find_layer_named(doc, "gpt-a red ball");
  CHECK(added != nullptr);
  if (added != nullptr) {
    // 32x16 scaled to fit 64x48 is 64x32, centered vertically.
    CHECK(added->bounds().x == 0 && added->bounds().y == 8 && added->bounds().width == 64 && added->bounds().height == 32);
    const auto image = patchy::ui::display_qimage_from_pixel_buffer(added->pixels());
    CHECK(image.pixelColor(4, 16) == QColor(255, 0, 0, 255));
    CHECK(std::abs(image.pixelColor(60, 16).alpha() - 128) <= 1);
    CHECK(doc.active_layer_id() == added->id());
  }
  CHECK(status->text().contains(QStringLiteral("812")));
  patchy::ui::MainWindowTestAccess::undo(window);
  CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before);

  // References go to the edits endpoint as image[] parts, and no mask goes with them.
  dialog->add_reference_for_testing(half_transparent_image(), QStringLiteral("One"));
  dialog->add_reference_for_testing(half_transparent_image(), QStringLiteral("Two"));
  CHECK(dialog->reference_count() == 2);
  count_two->click();
  CHECK(dialog->image_count() == 2);
  api.reply_body = images_response(2);
  generate->click();
  CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == 2; }));
  const auto& edit = api.requests.back();
  CHECK(edit.path == "/v1/images/edits");
  CHECK(edit.headers.toLower().contains("content-type: multipart/form-data; boundary="));
  CHECK(edit.body.count("name=\"image[]\"") == 2);
  CHECK(!edit.body.contains("name=\"mask\""));
  CHECK(edit.body.contains("name=\"n\"\r\n\r\n2\r\n"));
  // Two variations make ONE layer; the Results row offers both and swaps the layer's pixels.
  CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before + 1);
  CHECK(dialog->result_count() == 2 && dialog->shown_variation() == 0);
  auto* second = window.findChild<QToolButton*>(QStringLiteral("openAiResult2"));
  CHECK(second != nullptr && second->isVisible() && !second->icon().isNull());
  const auto shown_pixel = [&] {
    const auto* layer = find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)), "gpt-a red ball");
    return layer == nullptr ? QColor() : patchy::ui::display_qimage_from_pixel_buffer(layer->pixels()).pixelColor(4, 16);
  };
  CHECK(shown_pixel() == QColor(255, 0, 0, 255));
  const auto bounds_before_swap = [&] {
    const auto* layer = find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)), "gpt-a red ball");
    return layer == nullptr ? patchy::Rect{} : layer->bounds();
  }();
  if (second != nullptr) {
    second->click();
  }
  // The swap keeps the layer where it was (set_pixels alone would move it to 0, 0).
  if (const auto* swapped = find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)), "gpt-a red ball");
      swapped != nullptr) {
    CHECK(swapped->bounds().x == bounds_before_swap.x && swapped->bounds().y == bounds_before_swap.y);
    CHECK(swapped->bounds().y == 8);
  }
  CHECK(dialog->shown_variation() == 1);
  CHECK(shown_pixel() == QColor(0, 0, 255, 255));
  CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before + 1);
  CHECK(dialog->image_count() == 2);  // picking a variation leaves the count alone
  // First undo selects the previous result, then undo removes the result layer.
  patchy::ui::MainWindowTestAccess::undo(window);
  CHECK(shown_pixel() == QColor(255, 0, 0, 255));
  patchy::ui::MainWindowTestAccess::undo(window);
  CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before);
  CHECK(!dialog->show_variation(0));
  CHECK(dialog->result_count() == 0);

  // Edit: needs a selection; sends the region with a mask and no references (the Create tab
  // still holds two); the result is a new layer at the region, masked to the selection grown
  // and feathered as Edge blend says.
  CHECK(dialog->reference_count() == 2);
  if (auto* count_one = dialog->findChild<QToolButton*>(QStringLiteral("openAiImagesCount1")); count_one != nullptr) {
    count_one->click();
  }
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::EditTab);
  CHECK(dialog->image_count() == 1);
  // The references show on Edit too, numbered from 2: the picture being edited is image 1.
  CHECK(references->isVisible());
  CHECK(references->item(0)->text() == QStringLiteral("2. One") && references->item(1)->text() == QStringLiteral("3. Two"));
  (void)capture_widget_artifact("ui_openai_images_dialog_edit_references", *dialog);
  // The thumbnail row keeps its full height: the theme's list rule would let it be squeezed.
  CHECK(references->height() >= 80);
  // The prompt field keeps a fixed height of a few lines; longer text scrolls.
  if (auto* edit_prompt = dialog->findChild<QPlainTextEdit*>(QStringLiteral("openAiImagesEditPromptEdit"));
      edit_prompt != nullptr) {
    CHECK(edit_prompt->minimumHeight() == edit_prompt->maximumHeight());
    CHECK(edit_prompt->height() < 12 * edit_prompt->fontMetrics().lineSpacing());
  } else {
    CHECK(!"no Edit prompt field");
  }
  CHECK(generate->text() == QStringLiteral("Edit"));
  auto* edge = dialog->findChild<QSlider*>(QStringLiteral("openAiImagesEdgeBlendSlider"));
  CHECK(edge != nullptr && edge->isVisible());
  if (edge != nullptr) {
    edge->setValue(50);
  }
  const auto requests_before_fill = api.requests.size();
  generate->click();
  // With nothing selected Edit takes the whole picture, but it needs a prompt then; the
  // button, which showed "Editing..." at the click, is back.
  CHECK(api.requests.size() == requests_before_fill && !dialog->busy());
  CHECK(status->text().contains(QStringLiteral("whole picture")));
  CHECK(generate->text() == QStringLiteral("Edit") && generate->icon().isNull());
  auto* canvas = patchy::ui::MainWindowTestAccess::canvas(window);
  patchy::PixelBuffer selection(10, 8, patchy::PixelFormat::gray8());
  std::fill(selection.data().begin(), selection.data().end(), std::uint8_t{255});
  selection.row(3)[4] = 0;
  canvas->set_selection_from_coverage(QRect(20, 16, 10, 8), selection);
  QImage selectedImage, selectedMask;
  QRect selectedArea;
  QString sourceError;
  std::int64_t sourceSession;
  CHECK(window.openai_masked_source(&sourceSession, &selectedArea, &selectedImage, &selectedMask, &sourceError, true));
  CHECK(selectedArea == QRect(20,16,10,8));
  CHECK(selectedImage.pixel(4,3) == 0 && selectedImage.pixelColor(2,2).alpha() == 255);
  CHECK(openai::inward_edge_coverage(selectedMask,4,.97).pixelColor(4,3).red()==0);
  auto* surroundings = dialog->findChild<QCheckBox*>("aiIncludeSurroundings");
  CHECK(surroundings && !surroundings->isChecked());
  surroundings->setChecked(true);
  selection.row(3)[4] = 255;
  canvas->set_selection_from_coverage(QRect(20, 16, 10, 8), selection);
  api.reply_body = images_response(1);
  const auto layers_before_fill = std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size();
  generate->click();
  CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_fill + 1; }));
  const auto& fill = api.requests.back();
  CHECK(fill.path == "/v1/images/edits");
  // The picture, then the two references (Seth allowed references on Edit, 2026-11-06).
  CHECK(fill.body.count("name=\"image[]\"") == 3);
  CHECK(fill.body.contains(openai::kEditReferencesNote));
  CHECK(fill.body.indexOf("filename=\"image.png\"") < fill.body.indexOf("filename=\"reference-1.png\""));
  // Edit marks the selection with markup (OpenAI's markup-guided edit), not a mask.
  CHECK(fill.body.count("name=\"markup\"") == 1);
  CHECK(!fill.body.contains("name=\"mask\""));
  CHECK(fill.body.contains("name=\"complexity\"\r\n\r\nlow\r\n"));
  CHECK(fill.body.contains("name=\"background\"\r\n\r\nopaque\r\n"));
  CHECK(fill.body.contains(QByteArray("name=\"prompt\"\r\n\r\n") + openai::kEditPromptWhenEmpty));
  const auto& filled_doc = std::as_const(patchy::ui::MainWindowTestAccess::document(window));
  CHECK(filled_doc.layers().size() == layers_before_fill + 1);
  const auto edited_layer = [&] {
    return find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)), "gpt-Edit");
  };
  // The mask's value just right of the selection (its right edge is x = 29) at document x.
  const auto mask_at = [&](int x) {
    const auto* layer = edited_layer();
    if (layer == nullptr || !layer->mask().has_value()) {
      return -1;
    }
    const auto& mask = *layer->mask();
    return static_cast<int>(mask.pixels.row(19 - mask.bounds.y)[static_cast<std::size_t>(x - mask.bounds.x)]);
  };
  const auto mask_feather = [&] {
    const auto* layer = edited_layer();
    return layer == nullptr || !layer->mask().has_value() ? -1.0 : layer->mask()->feather;
  };
  if (const auto* edited = edited_layer(); edited != nullptr) {
    // The layer covers what Edge blend can show: three 4 px bands past the selection.
    CHECK(edited->bounds().x == 20 - 12 && edited->bounds().y == 16 - 12 && edited->bounds().width == 10 + 24 &&
          edited->bounds().height == 8 + 24);
    CHECK(edited->mask().has_value() && edited->mask()->default_color == 0);
    // Edge blend 50%: the selection grown by one 4 px band, feathered by half a band.
    CHECK(mask_feather() == 2.0);
    CHECK(mask_at(29) == 255 && mask_at(33) == 255 && mask_at(35) == 0);
  } else {
    CHECK(!"no OpenAI Edit layer");
  }
  if (edge != nullptr) {
    // 0% is the selection as it is with no feather; 100% two bands with a one band feather.
    // The slider rewrites the mask in place, with no history step.
    const auto layer_count = patchy::ui::MainWindowTestAccess::document(window).layers().size();
    edge->setValue(0);
    CHECK(wait_until([&] { return mask_feather() == 0.0; }));
    CHECK(mask_at(29) == 255 && mask_at(30) == 0);
    edge->setValue(100);
    CHECK(wait_until([&] { return mask_feather() == 4.0; }));
    CHECK(mask_at(37) == 255 && mask_at(38) == 0);
    CHECK(patchy::ui::MainWindowTestAccess::document(window).layers().size() == layer_count);
    CHECK(patchy::ui::app_settings().value(QStringLiteral("openAiImages/edgeBlend")).toInt() == 100);
    edge->setValue(50);
    CHECK(wait_until([&] { return mask_feather() == 2.0; }));
  }

  // Remove: the fixed instruction, a layer named for it.
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::RemoveTab);
  CHECK(generate->text() == QStringLiteral("Remove"));
  CHECK(!references->isVisible());  // Remove sends a mask, and never references with one
  generate->click();
  CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_fill + 2; }));
  CHECK(api.requests.back().body.contains(QByteArray("name=\"prompt\"\r\n\r\n") + openai::kRemovePrompt));
  CHECK(api.requests.back().body.count("name=\"mask\"") == 1 && !api.requests.back().body.contains("name=\"markup\""));
  CHECK(api.requests.back().body.count("name=\"image[]\"") == 1);
  CHECK(find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)), "gpt-Remove") != nullptr);
  CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before_fill + 2);

  // Target Active layer: the result goes into the Base layer inside the selection, as one undo
  // step, no new layer; its variations swap there too.
  auto* target = dialog->findChild<QComboBox*>(QStringLiteral("openAiImagesTargetCombo"));
  CHECK(target != nullptr && target->isVisible());
  if (target != nullptr) {
    target->setCurrentIndex(target->findData(QStringLiteral("active")));
    auto& live = patchy::ui::MainWindowTestAccess::document(window);
    const auto* base = find_layer_named(std::as_const(live), "Base");
    CHECK(base != nullptr);
    if (base != nullptr) {
      live.set_active_layer(base->id());
      const auto base_pixel = [&] {
        const auto* layer = find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)), "Base");
        return layer == nullptr ? QColor() : patchy::ui::display_qimage_from_pixel_buffer(layer->pixels()).pixelColor(24, 19);
      };
      CHECK(base_pixel() == QColor(255, 255, 255, 255));
      const auto layers_before_active = std::as_const(live).layers().size();
      if (auto* count_two_again = dialog->findChild<QToolButton*>(QStringLiteral("openAiImagesCount2"));
          count_two_again != nullptr) {
        count_two_again->click();
      }
      api.reply_body = checker_response(2);
      const auto requests_before_active = api.requests.size();
      generate->click();
      CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_active + 1; }));
      CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before_active);
      const auto first_pixel = base_pixel();
      CHECK(first_pixel != QColor(255, 255, 255, 255));
      CHECK(dialog->result_count() == 2);
      CHECK(dialog->show_variation(1));
      CHECK(base_pixel() != first_pixel);
      // Edge blend recomposes the active layer: at 0% a pixel 2 px below the selection is the
      // original again, at 100% the result (a dark checker square there) reaches it.
      const auto beside_pixel = [&] {
        const auto* layer = find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)), "Base");
        return layer == nullptr ? QColor() : patchy::ui::display_qimage_from_pixel_buffer(layer->pixels()).pixelColor(24, 25);
      };
      if (edge != nullptr) {
        const auto inside_pixel = base_pixel();  // inside the selection the result shows at any amount
        edge->setValue(0);
        CHECK(wait_until([&] { return beside_pixel() == QColor(255, 255, 255, 255); }));
        CHECK(base_pixel() == inside_pixel);
        edge->setValue(100);
        CHECK(wait_until([&] { return beside_pixel() != QColor(255, 255, 255, 255); }));
        edge->setValue(50);
      }
      patchy::ui::MainWindowTestAccess::undo(window);
      CHECK(base_pixel() == first_pixel);
      patchy::ui::MainWindowTestAccess::undo(window);
      CHECK(base_pixel() == QColor(255, 255, 255, 255));
      if (auto* count_one_again = dialog->findChild<QToolButton*>(QStringLiteral("openAiImagesCount1"));
          count_one_again != nullptr) {
        count_one_again->click();
      }
    }
    target->setCurrentIndex(target->findData(QStringLiteral("new")));
  }
  // Expand: needs pixels on a side; grows the canvas and adds a layer over it masked to the
  // new area only, both undone in one step.
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::ExpandTab);
  CHECK(generate->text() == QStringLiteral("Expand"));
  const auto requests_before_expand = api.requests.size();
  generate->click();
  CHECK(api.requests.size() == requests_before_expand && status->text().contains(QStringLiteral("at least one side")));
  auto* left = dialog->findChild<QSpinBox*>(QStringLiteral("openAiImagesExpandLeft"));
  auto* right = dialog->findChild<QSpinBox*>(QStringLiteral("openAiImagesExpandRight"));
  auto* readout = dialog->findChild<QLabel*>(QStringLiteral("openAiImagesExpandReadout"));
  CHECK(left != nullptr && right != nullptr && readout != nullptr);
  auto* view = dynamic_cast<patchy::ui::OpenAiExpandFrameView*>(dialog->findChild<QWidget*>(QStringLiteral("openAiImagesExpandView")));
  CHECK(view != nullptr);
  if (left != nullptr && right != nullptr && readout != nullptr && view != nullptr) {
    // Dragging the right edge outward adds pixels on the right; dragging it inward stops at
    // the image (Expand never crops).
    QApplication::processEvents();  // lay out the newly shown tab
    const auto frame = view->frame_rect();
    const QPoint right_edge(static_cast<int>(frame.right()), static_cast<int>(frame.center().y()));
    QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier, right_edge);
    QTest::mouseMove(view, right_edge + QPoint(30, 0));
    QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, right_edge + QPoint(30, 0));
    CHECK(right->value() > 0 && left->value() == 0);
    QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier,
                      QPoint(static_cast<int>(view->frame_rect().right()), static_cast<int>(frame.center().y())));
    QTest::mouseMove(view, QPoint(5, static_cast<int>(frame.center().y())));
    QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, QPoint(5, static_cast<int>(frame.center().y())));
    CHECK(right->value() == 0);
    left->setValue(16);
    right->setValue(16);
    CHECK(view->margins() == QMargins(16, 0, 16, 0));
    CHECK(readout->text().contains(QStringLiteral("96 x 48")));
    (void)capture_widget_artifact("ui_openai_images_dialog_expand", *dialog);
    const auto layers_before_expand = std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size();
    generate->click();
    CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_expand + 1; }));
    const auto& expand = api.requests.back();
    CHECK(expand.path == "/v1/images/edits");
    // The frame alone at low complexity: no mask (2.6 drew an unrelated strip with one).
    CHECK(!expand.body.contains("name=\"mask\"") && !expand.body.contains("name=\"markup\""));
    CHECK(expand.body.count("name=\"image[]\"") == 1);
    CHECK(expand.body.contains("name=\"complexity\"\r\n\r\nlow\r\n"));
    CHECK(expand.body.contains(QByteArray("name=\"prompt\"\r\n\r\n") + openai::kExpandPromptWhenEmpty));
    const auto& grown = std::as_const(patchy::ui::MainWindowTestAccess::document(window));
    CHECK(grown.width() == 96 && grown.height() == 48);
    // Applied: the side fields clear, so the frame shows the grown canvas with no new area.
    CHECK(left->value() == 0 && right->value() == 0);
    CHECK(view->margins() == QMargins());
    CHECK(readout->text().contains(QStringLiteral("96 x 48")));
    CHECK(grown.layers().size() == layers_before_expand + 1);
    if (const auto* expanded = find_layer_named(grown, "gpt-Expand"); expanded != nullptr) {
      CHECK(expanded->bounds().x == 0 && expanded->bounds().width == 96 && expanded->bounds().height == 48);
      // No mask: the original's area of the layer is transparent, so it shows through.
      CHECK(!expanded->mask().has_value());
      const auto pixels = patchy::ui::display_qimage_from_pixel_buffer(expanded->pixels());
      CHECK(pixels.pixelColor(5, 10).alpha() == 255);   // the new left strip
      CHECK(pixels.pixelColor(48, 10).alpha() == 0);    // the original stays as it was
      // Blend 25%: OpenAI's version covers a quarter of the deepest an original pixel can lie
      // from new area (32 px here, both sides grew), so 8 px, then fades over 8 px.
      CHECK(pixels.pixelColor(16, 10).alpha() == 255);
      CHECK(pixels.pixelColor(20, 10).alpha() == 255);
      CHECK(pixels.pixelColor(28, 10).alpha() > 60 && pixels.pixelColor(28, 10).alpha() < 200);
      CHECK(pixels.pixelColor(32, 10).alpha() == 0);
      CHECK(pixels.pixelColor(90, 10).alpha() == 255);  // the new right strip
    } else {
      CHECK(!"no OpenAI Expand layer");
    }
    // The Blend slider re-prepares the result in place: 0% fades right at the old edge, 100%
    // is OpenAI's whole picture.
    const auto expanded_alpha = [&](int x) {
      const auto* layer = find_layer_named(std::as_const(patchy::ui::MainWindowTestAccess::document(window)), "gpt-Expand");
      return layer == nullptr ? -1 : patchy::ui::display_qimage_from_pixel_buffer(layer->pixels()).pixelColor(x, 10).alpha();
    };
    auto* expand_blend = dialog->findChild<QSlider*>(QStringLiteral("openAiImagesExpandBlendSlider"));
    CHECK(expand_blend != nullptr && expand_blend->value() == 25);
    if (expand_blend != nullptr) {
      expand_blend->setValue(0);
      CHECK(wait_until([&] { return expanded_alpha(20) > 60 && expanded_alpha(20) < 200; }));
      CHECK(expanded_alpha(28) == 0);
      expand_blend->setValue(100);
      CHECK(wait_until([&] { return expanded_alpha(48) == 255; }));
      expand_blend->setValue(25);
    }
    patchy::ui::MainWindowTestAccess::undo(window);
    const auto& undone = std::as_const(patchy::ui::MainWindowTestAccess::document(window));
    CHECK(undone.width() == 64 && undone.height() == 48);
    CHECK(undone.layers().size() == layers_before_expand);
    left->setValue(0);
    right->setValue(0);
  }
  // Animate: needs a prompt; from the prompt alone it posts a GIF generation, and the GIF
  // opens as a new document with a layer per frame, frame 1 on top, delays in the names.
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::AnimateTab);
  CHECK(generate->text() == QStringLiteral("Animate"));
  auto* animate_prompt = dialog->findChild<QPlainTextEdit*>(QStringLiteral("openAiImagesAnimatePromptEdit"));
  auto* frames_spin = dialog->findChild<QSpinBox*>(QStringLiteral("openAiImagesAnimateFramesSpin"));
  auto* delay_spin = dialog->findChild<QSpinBox*>(QStringLiteral("openAiImagesAnimateDelaySpin"));
  auto* source = dialog->findChild<QComboBox*>(QStringLiteral("openAiImagesAnimateSourceCombo"));
  CHECK(animate_prompt != nullptr && frames_spin != nullptr && delay_spin != nullptr && source != nullptr);
  if (animate_prompt != nullptr && frames_spin != nullptr && delay_spin != nullptr && source != nullptr) {
    CHECK(references->isVisible());
    references->selectAll();
    remove->click();
    CHECK(dialog->reference_count() == 0);
    const auto requests_before_animate = api.requests.size();
    generate->click();
    CHECK(api.requests.size() == requests_before_animate);
    animate_prompt->setPlainText(QStringLiteral("a moving red line"));
    // More than 9 frames grey out the largest size and step down from it.
    auto* size_combo = dialog->findChild<QComboBox*>(QStringLiteral("openAiImagesAnimateSizeCombo"));
    CHECK(size_combo != nullptr);
    if (size_combo != nullptr) {
      size_combo->setCurrentIndex(size_combo->findData(960));
      frames_spin->setValue(12);
      CHECK(size_combo->currentData().toInt() == 720);
      frames_spin->setValue(9);
      size_combo->setCurrentIndex(size_combo->findData(960));
      CHECK(size_combo->currentData().toInt() == 960);
      size_combo->setCurrentIndex(0);
    }
    frames_spin->setValue(3);
    delay_spin->setValue(100);
    (void)capture_widget_artifact("ui_openai_images_dialog_animate", *dialog);
    api.reply_body = gif_response();
    generate->click();
    CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_animate + 1; }));
    const auto gif_body = QJsonDocument::fromJson(api.requests.back().body).object();
    CHECK(api.requests.back().path == "/v1/images/generations");
    CHECK(gif_body.value(QStringLiteral("output_format")).toString() == QStringLiteral("gif"));
    CHECK(gif_body.value(QStringLiteral("frame_count")).toInt() == 3);
    CHECK(gif_body.value(QStringLiteral("frame_duration_ms")).toInt() == 100);
    CHECK(gif_body.value(QStringLiteral("size")).toString() == QStringLiteral("512x512"));
    // The prompt goes inside fixed sprite-sheet instructions, as OpenAI's own GIF examples write.
    const auto sent_prompt = gif_body.value(QStringLiteral("prompt")).toString();
    CHECK(sent_prompt.contains(QStringLiteral("exactly 3 sequential frames")));
    CHECK(sent_prompt.endsWith(QStringLiteral("a moving red line")));
    const auto& animation = std::as_const(patchy::ui::MainWindowTestAccess::document(window));
    CHECK(animation.width() == 16 && animation.height() == 8);
    CHECK(animation.layers().size() == 3);
    if (animation.layers().size() == 3) {
      // Frame 1 is the top layer (the last in the bottom-to-top list).
      CHECK(animation.layers().back().name() == "Frame 1 0.1s");
      CHECK(animation.layers().front().name() == "Frame 3 0.3s");
      for (const auto& frame_layer : animation.layers()) {
        CHECK(frame_layer.visible());
      }
    }
    // From the active layer with a reference: a GIF edit with that layer first, the reference
    // after it (numbered 2 on the tab), and no mask.
    dialog->add_reference_for_testing(half_transparent_image(), QStringLiteral("Style"));
    CHECK(references->item(0)->text() == QStringLiteral("1. Style"));
    source->setCurrentIndex(source->findData(QStringLiteral("layer")));
    CHECK(references->item(0)->text() == QStringLiteral("2. Style"));
    generate->click();
    CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_animate + 2; }));
    const auto& from_layer = api.requests.back();
    CHECK(from_layer.path == "/v1/images/edits");
    CHECK(from_layer.body.count("name=\"image[]\"") == 2);
    CHECK(from_layer.body.contains("Animate the first provided image"));
    CHECK(!from_layer.body.contains("name=\"mask\""));
    CHECK(from_layer.body.contains("name=\"output_format\"\r\n\r\ngif\r\n"));
    source->setCurrentIndex(0);
    CHECK(references->item(0)->text() == QStringLiteral("1. Style"));
    references->selectAll();
    remove->click();

    // Full color: an ordinary PNG request for a 2 x 2 sheet of 512 px frames, cut into a new
    // document with one layer per frame, frame 1 on top. GIF stays the default.
    auto* colors = dialog->findChild<QComboBox*>(QStringLiteral("openAiImagesAnimateColorsCombo"));
    auto* frame_size = dialog->findChild<QComboBox*>(QStringLiteral("openAiImagesAnimateSizeCombo"));
    CHECK(colors != nullptr && frame_size != nullptr);
    if (colors != nullptr && frame_size != nullptr) {
      CHECK(colors->currentData().toString() == QStringLiteral("gif"));
      colors->setCurrentIndex(colors->findData(QStringLiteral("sheet")));
      frames_spin->setValue(4);
      frame_size->setCurrentIndex(frame_size->findData(512));
      QImage sheet(1024, 1024, QImage::Format_RGBA8888);
      const QColor quadrant[] = {Qt::red, Qt::green, Qt::blue, Qt::yellow};
      {
        QPainter painter(&sheet);
        for (int index = 0; index < 4; ++index) {
          painter.fillRect(QRect((index % 2) * 512, (index / 2) * 512, 512, 512), quadrant[index]);
        }
      }
      api.reply_body = QJsonDocument(QJsonObject{{"created", 1},
                                                 {"data", QJsonArray{QJsonObject{
                                                              {"b64_json", QString::fromLatin1(png_of(sheet).toBase64())}}}}})
                           .toJson(QJsonDocument::Compact);
      const auto requests_before_sheet = api.requests.size();
      generate->click();
      CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_sheet + 1; }));
      const auto sheet_request = QJsonDocument::fromJson(api.requests.back().body).object();
      CHECK(api.requests.back().path == "/v1/images/generations");
      CHECK(sheet_request.value(QStringLiteral("output_format")).toString() == QStringLiteral("png"));
      CHECK(sheet_request.value(QStringLiteral("size")).toString() == QStringLiteral("1024x1024"));
      CHECK(!sheet_request.contains(QStringLiteral("frame_count")));
      CHECK(sheet_request.value(QStringLiteral("prompt")).toString().contains(QStringLiteral("2 columns and 2 rows")));
      const auto& sheet_doc = std::as_const(patchy::ui::MainWindowTestAccess::document(window));
      CHECK(sheet_doc.width() == 512 && sheet_doc.height() == 512);
      CHECK(sheet_doc.layers().size() == 4);
      if (sheet_doc.layers().size() == 4) {
        CHECK(sheet_doc.layers().back().name().rfind("Frame 1", 0) == 0);  // frame 1 on top
        const auto top = patchy::ui::display_qimage_from_pixel_buffer(sheet_doc.layers().back().pixels());
        CHECK(top.pixelColor(10, 10) == QColor(Qt::red));
        const auto bottom = patchy::ui::display_qimage_from_pixel_buffer(sheet_doc.layers().front().pixels());
        CHECK(bottom.pixelColor(10, 10) == QColor(Qt::yellow));
      }
      colors->setCurrentIndex(colors->findData(QStringLiteral("gif")));
      frames_spin->setValue(3);
    }
  }

  // Describe: the visible image (previewed on the tab) goes to the text model through the
  // Responses API, and the reply fills the tab's read-only box; nothing reaches the document
  // or any prompt field. The image model, quality and variations rows hide on this tab.
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::DescribeTab);
  CHECK(generate->text() == QStringLiteral("Describe Image"));
  CHECK(!references->isVisible());
  auto* model_combo = dialog->findChild<QComboBox*>(QStringLiteral("openAiImagesModelCombo"));
  CHECK(model_combo != nullptr && !model_combo->isVisible());  // on the Config tab
  auto* preview = dialog->findChild<QLabel*>(QStringLiteral("openAiImagesDescribePreview"));
  CHECK(preview != nullptr && !preview->pixmap().isNull());
  auto* described = dialog->findChild<QPlainTextEdit*>(QStringLiteral("openAiImagesDescribeText"));
  CHECK(described != nullptr && described->isReadOnly());
  const auto create_prompt_before = prompt->toPlainText();
  const auto layers_before_describe = std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size();
  api.reply_body = R"({"status": "completed", "output": [{"type": "reasoning", "summary": []},
      {"type": "message", "role": "assistant", "content": [{"type": "output_text", "text": "A small room with a red ball."}]}],
      "usage": {"input_tokens": 900, "output_tokens": 100, "total_tokens": 1000}})";
  const auto requests_before_describe = api.requests.size();
  generate->click();
  CHECK(generate->text() == QStringLiteral("Describing..."));
  CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_describe + 1; }));
  const auto& describe_request = api.requests.back();
  CHECK(describe_request.path == "/v1/responses");
  const auto describe_json = QJsonDocument::fromJson(describe_request.body).object();
  CHECK(describe_json.value(QStringLiteral("model")).toString() == QString::fromLatin1(openai::kDescribeModel));
  CHECK(describe_json.value(QStringLiteral("store")).toBool(true) == false);
  CHECK(describe_request.body.contains("data:image/png;base64,"));
  if (described != nullptr) {
    CHECK(described->toPlainText() == QStringLiteral("A small room with a red ball."));
  }
  CHECK(status->text().contains(QStringLiteral("1,000")) || status->text().contains(QStringLiteral("1000")) ||
        status->text().contains(QStringLiteral("tokens")));
  CHECK(prompt->toPlainText() == create_prompt_before);
  CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before_describe);
  CHECK(generate->text() == QStringLiteral("Describe Image"));
  (void)capture_widget_artifact("ui_openai_images_dialog_describe", *dialog);
  // Ctrl+A then Ctrl+C in the read-only box copy its text, not the canvas (Patchy's hotkeys
  // are application-wide), and Ctrl+V in the Create prompt pastes that text, not an image.
  dialog->activateWindow();
  CHECK(QTest::qWaitForWindowActive(dialog));
  const auto selection_before_keys = canvas->selected_document_rect();
  clipboard->clear();
  if (described != nullptr) {
    described->setFocus();
    QTest::keyClick(described, Qt::Key_A, Qt::ControlModifier);
    CHECK(described->textCursor().selectedText() == QStringLiteral("A small room with a red ball."));
    QTest::keyClick(described, Qt::Key_C, Qt::ControlModifier);
  }
  CHECK(clipboard->text() == QStringLiteral("A small room with a red ball."));
  CHECK(clipboard->mimeData() != nullptr && !clipboard->mimeData()->hasImage());
  CHECK(canvas->selected_document_rect() == selection_before_keys);
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::CreateTab);
  CHECK(model_combo != nullptr && !model_combo->isVisible());
  const auto references_before_paste = dialog->reference_count();
  prompt->clear();
  prompt->setFocus();
  QTest::keyClick(prompt, Qt::Key_V, Qt::ControlModifier);
  CHECK(prompt->toPlainText() == QStringLiteral("A small room with a red ball."));
  CHECK(dialog->reference_count() == references_before_paste);
  CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before_describe);
  prompt->setPlainText(create_prompt_before);
  clipboard->clear();

  // Edit with nothing selected: the whole picture and the prompt, with no outline or mask;
  // the result is a plain layer over the whole canvas.
  canvas->clear_selection();
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::EditTab);
  auto* edit_prompt_field = dialog->findChild<QPlainTextEdit*>(QStringLiteral("openAiImagesEditPromptEdit"));
  CHECK(edit_prompt_field != nullptr);
  if (edit_prompt_field != nullptr) {
    edit_prompt_field->setPlainText(QStringLiteral("make it night"));
    api.reply_body = images_response(1);
    const auto requests_before_whole = api.requests.size();
    const auto layers_before_whole = std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size();
    generate->click();
    CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_whole + 1; }));
    const auto& whole = api.requests.back();
    CHECK(whole.path == "/v1/images/edits");
    CHECK(!whole.body.contains("name=\"markup\"") && !whole.body.contains("name=\"mask\""));
    CHECK(whole.body.contains(QByteArray("make it night\n\n") + openai::kEditWholeInstructions));
    const auto& whole_doc = std::as_const(patchy::ui::MainWindowTestAccess::document(window));
    CHECK(whole_doc.layers().size() == layers_before_whole + 1);
    if (const auto* layer = find_layer_named(whole_doc, "gpt-make it night"); layer != nullptr) {
      CHECK(layer->bounds().x == 0 && layer->bounds().y == 0 && layer->bounds().width == whole_doc.width() &&
            layer->bounds().height == whole_doc.height());
      CHECK(!layer->mask().has_value());
    } else {
      CHECK(!"no whole-picture OpenAI Edit layer");
    }
    patchy::ui::MainWindowTestAccess::undo(window);
    edit_prompt_field->clear();
  }
  tabs->setCurrentIndex(patchy::ui::OpenAiImagesDialog::CreateTab);

  // Stop while the request is still being prepared (its body is built on a worker thread):
  // nothing is sent and the dialog is free again.
  {
    auto* stop = dialog->findChild<QPushButton*>(QStringLiteral("openAiImagesStopButton"));
    CHECK(stop != nullptr);
    if (stop != nullptr) {
      const auto requests_before_stop = api.requests.size();
      generate->click();
      CHECK(dialog->busy() && generate->text() == QStringLiteral("Creating..."));
      stop->click();
      CHECK(!dialog->busy());
      QTest::qWait(300);
      CHECK(api.requests.size() == requests_before_stop);
      CHECK(generate->text() == QStringLiteral("Create"));
    }
  }

  // An API error is shown in the dialog and adds nothing.
  api.status = 401;
  api.reply_body = R"({"error": {"message": "Incorrect API key provided.", "code": "invalid_api_key"}})";
  const auto requests_before_error = api.requests.size();
  const auto layers_before_error = std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size();
  generate->click();
  CHECK(wait_until([&] { return !dialog->busy() && api.requests.size() == requests_before_error + 1; }));
  CHECK(status->text().contains(QStringLiteral("did not accept this API key")));
  CHECK(status->text().contains(QStringLiteral("https://platform.openai.com/api-keys")));
  CHECK(generate->text() == QStringLiteral("Create"));
  CHECK(std::as_const(patchy::ui::MainWindowTestAccess::document(window)).layers().size() == layers_before_error);

  // Unticking Remember forgets the stored key.
  remember->setChecked(false);
  CHECK(stored_key->isEmpty());
  CHECK(lastTask->text().contains("Failed"));
  const auto savedSummary = lastTask->text();
  auto* provider = dialog->findChild<QComboBox*>("imageServiceProvider");
  auto* endpoint = dialog->findChild<QLineEdit*>("imageServiceBaseUrl");
  auto* serviceModel = dialog->findChild<QLineEdit*>("imageServiceModel");
  CHECK(provider && endpoint && serviceModel);
  provider->setCurrentIndex(1);
  CHECK(endpoint->isReadOnly() && serviceModel->text() == openai::kSeedreamModel);
  CHECK(!tabs->isTabEnabled(patchy::ui::OpenAiImagesDialog::DescribeTab));
  auto& client = dialog->client();
  client.set_base_url(api.base_url());
  client.set_api_key("ark-test");
  openai::GenerateRequest ark;
  ark.model = openai::kSeedreamModel;
  ark.prompt = "test";
  ark.references.push_back(half_transparent_image());
  ark.size = {1024,1024};
  ark.count = 2;
  api.status = 200;
  api.reply_body = images_response(1);
  int received = -1;
  const auto beforeArk = api.requests.size();
  client.generate(ark, [&](auto r) { received = int(r.images.size()); }, [&](QString) { received = 0; });
  CHECK(wait_until([&]{ return received >= 0; }) && received == 2 && api.requests.size() == beforeArk + 2);
  const auto arkBody = QJsonDocument::fromJson(api.requests.back().body).object();
  CHECK(arkBody.value("model").toString() == openai::kSeedreamModel && arkBody.value("image").toString().startsWith("data:image/png;base64,"));
  CHECK(arkBody.value("watermark").isBool() && !arkBody.value("watermark").toBool());
  CHECK(api.requests.back().headers.contains("Bearer ark-test") && !arkBody.contains("quality"));
  provider->setCurrentIndex(2);
  endpoint->setText(api.base_url().toString());
  serviceModel->setText("my-model");
  key_edit->setText("compat-test");
  dialog->show_operation(patchy::ui::OpenAiImagesDialog::CreateTab);
  prompt->setPlainText("another test");
  generate->click();
  CHECK(wait_until([&]{ return !dialog->busy(); }));
  CHECK(api.requests.back().headers.contains("Bearer compat-test") && api.requests.back().body.contains("my-model"));
  endpoint->setText("https://example.invalid/v1");
  CHECK(key_edit->text().isEmpty());
  CHECK(savedSummary.contains("Failed") && lastTask->text().contains("Completed"));
  dialog->reject();
}

// The whole path: the menu opens the dialog, Generate posts to the API with the key, and the
// returned images land as layers (scaled to the canvas, alpha kept) in one undo step. With
// references the request goes to the edits endpoint without a mask; an error shows in the
// dialog; the key is remembered through the store.
void ui_station_prompt_library() {
  using namespace patchy::ui;
  SettingsGroupRestorer restore(QStringLiteral("studio"));
  app_settings().remove("studio/promptLibrary");
  app_settings().setValue("studio/customPrompts", QStringList{"old"});
  auto items = prompt_library();
  CHECK(items.size() == 4);
  items[0] = "updated";
  items[1] = "multi\nline";
  items.removeLast();
  items << " updated " << " ";
  save_prompt_library(items);
  CHECK(prompt_library() == items.mid(0, 3));
  QTimer::singleShot(0, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    CHECK(dialog);
    if (!dialog) return;
    const auto cancel = qScopeGuard([&] { dialog->reject(); });
    auto* list = dialog->findChild<QListWidget*>();
    CHECK(list && list->count() == 3);
    if (!list) return;
    if (const auto dir = qEnvironmentVariable("PATCHY_CARD_QA"); !dir.isEmpty()) {
      auto& theme = ThemeManager::instance();
      const auto before = theme.preference();
      const auto restoreTheme = qScopeGuard([&] { theme.set_preference(before, false); });
      for (auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
        theme.set_preference(scheme, false);
        QApplication::processEvents();
        CHECK(dialog->grab().save(dir + (scheme == ColorSchemePreference::Light ? "/prompts-light.png" : "/prompts-dark.png")));
      }
    }
    list->clear();
  });
  MainWindow owner;
  manage_prompt_library(&owner);
  CHECK(prompt_library() == items.mid(0, 3));
  save_prompt_library({});
  CHECK(prompt_library().isEmpty());
}

void ui_dealer_crop_uploads() {
  SettingsGroupRestorer settings(QStringLiteral("imageServices"));
  patchy::ui::app_settings().setValue("imageServices/delaySubmission", false);
  FakeApi api;
  CHECK(api.start());
  QObject owner;
  QImage source(1479, 670, QImage::Format_RGBA8888);
  source.fill(Qt::white);
  source.setPixelColor(501, 301, QColor(Qt::blue));
  QImage coverage(source.size(), QImage::Format_Grayscale8);
  coverage.fill(255);
  CHECK(openai::coverage_is_full(coverage));
  for (const auto provider : {openai::Provider::OpenAI, openai::Provider::Seedream}) {
    const bool native = provider == openai::Provider::OpenAI;
    openai::Client client(&owner);
    client.set_provider(provider);
    client.set_base_url(api.base_url());
    client.set_api_key("local-fixture");
    openai::GenerateRequest request;
    request.model = native ? "gpt-image-2.6-sunburst" : openai::kSeedreamModel;
    request.prompt = "Edit the first image in place";
    request.count = native ? 2 : 1;
    auto sent = openai::masked_edit_images(source,coverage,native ? 0 : openai::markup_edge_pad(source.size()),native,true);
    request.edit_image = sent.image;
    if (!native) {
      QPainter painter(&request.edit_image);
      painter.drawImage(0,0,openai::markup_overlay(coverage,sent));
    }
    request.size = request.edit_image.size();
    api.reply_body = images_response(request.count);
    int received = -1;
    client.generate(request,[&](auto result){ received = int(result.images.size()); },[&](QString){received=0;});
    CHECK(wait_until([&]{return received>=0;}));
    CHECK(received == request.count);
    const auto& wire = api.requests.back();
    const auto png = openai::png_bytes(request.edit_image);
    CHECK(!png.isEmpty());
    if (native) {
      CHECK(wire.path == "/v1/images/edits");
      CHECK(wire.body.contains(png));
      CHECK(wire.body.contains("name=\"n\"\r\n\r\n2\r\n"));
      CHECK(!wire.body.contains("name=\"mask\"") && !wire.body.contains("name=\"markup\""));
    } else {
      CHECK(wire.path == "/v1/images/generations");
      CHECK(wire.body.contains(png.toBase64()));
    }
  }
}

void ui_openai_plan_presets() {
  using namespace patchy::ui;
  SettingsGroupRestorer services(QStringLiteral("imageServices"));
  SettingsGroupRestorer profiles(QStringLiteral("imageAccounts"));
  const auto stored=std::make_shared<QString>();
  openai::set_key_store_factory_for_testing([stored]{return std::make_unique<MemoryKeyStore>(stored);});
  const auto restore=qScopeGuard([]{openai::set_key_store_factory_for_testing(nullptr);});
  MainWindow parent;
  OpenAiImagesDialog console(&parent,&parent,false);
  console.set_account_page_only(true);
  console.resize(1040,760);
  console.show();
  auto* provider=console.findChild<QComboBox*>("imageServiceProvider");
  auto* address=console.findChild<QLineEdit*>("imageServiceBaseUrl");
  auto* model=console.findChild<QLineEdit*>("imageServiceModel");
  auto* picker=console.findChild<QToolButton*>("imageEndpointPresets");
  auto* portrait=console.findChild<QToolButton*>("accountPortraitPicker");
  auto* key=console.findChild<QLineEdit*>("openAiImagesKeyEdit");
  CHECK(provider && address && model && picker && portrait && key);
  if (!provider || !address || !model || !picker || !portrait || !key) return;
  provider->setCurrentIndex(1);
  CHECK(picker->isVisible() && portrait->isVisible());
  CHECK(portrait->menu()->actions().size()>10);
  portrait->menu()->actions().last()->trigger();
  CHECK(app_settings().value("imageAccounts/1/portraitOverride").toString()=="flux");
  auto* menu=picker->menu();
  QMetaObject::invokeMethod(menu,"aboutToShow");
  CHECK(menu->actions().size()==4);
  if (menu->actions().size()!=4) return;
  key->setText("fixture-metered");
  menu->actions().at(1)->trigger();
  CHECK(key->text().isEmpty());
  CHECK(address->text()==openai::kArkPlan);
  CHECK(model->text()=="doubao-seedream-5.5");
  key->setText("fixture-plan");
  for (int n=1;n<=3;++n) {
    menu->actions().at(n)->trigger();
    CHECK(model->text()==openai::ark_plan_models().at(n-1));
    CHECK(key->text()=="fixture-plan");
  }
  provider->setCurrentIndex(0);
  provider->setCurrentIndex(1);
  CHECK(model->text()=="doubao-seedream-5.0-flash");
  CHECK(address->text()==openai::kArkPlan);
  CHECK(key->text()=="fixture-plan");
  const QString full=QString::fromLatin1(openai::kArkPlan)+"/images/generations";
  CHECK(openai::image_base(full+"/")==openai::kArkPlan);
  CHECK(openai::image_model(full,openai::kSeedreamModel)=="doubao-seedream-5.5");
  CHECK(openai::image_model(openai::kArkBaseUrl,"doubao-seedream-5.5")==openai::kSeedreamModel);
  CHECK(openai::image_model(openai::kArkBaseUrl,"ep-custom")=="ep-custom");
  CHECK(openai::image_model(openai::kArkBaseUrl,openai::kSeedreamModel)==openai::kSeedreamModel);
  CHECK(openai::image_base("https://example.org/images/generations")=="https://example.org/images/generations");
  if (const auto dir=qEnvironmentVariable("PATCHY_CARD_QA");!dir.isEmpty()) {
    auto& theme=ThemeManager::instance();
    const auto before=theme.preference();
    const auto restoreTheme=qScopeGuard([&]{theme.set_preference(before,false);});
    for (auto scheme:{ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      theme.set_preference(scheme,false);
      QApplication::processEvents();
      CHECK(console.grab().save(dir+(scheme==ColorSchemePreference::Light?"/plan-light.png":"/plan-dark.png")));
    }
  }
  menu->actions().first()->trigger();
  CHECK(key->text().isEmpty());
  CHECK(address->text()==openai::kArkBaseUrl);
  provider->setCurrentIndex(2);
  address->setText(full);
  model->setText(openai::kSeedreamModel);
  QMetaObject::invokeMethod(menu,"aboutToShow");
  menu->actions().at(1)->trigger();
  CHECK(model->text()=="doubao-seedream-5.5");
  CHECK(openai::image_base(address->text())==openai::kArkPlan);
}

void ui_openai_quick_model_switch() {
  SettingsGroupRestorer accountSettings(QStringLiteral("imageAccounts"));
  SettingsGroupRestorer imageSettings(QStringLiteral("openAiImages"));
  SettingsGroupRestorer serviceSettings(QStringLiteral("imageServices"));
  auto settings = patchy::ui::app_settings();
  settings.setValue("imageAccounts/0/imageModelChoices", QStringList{openai::default_model()});
  settings.setValue("openAiImages/model",openai::default_model());
  patchy::ui::MainWindow window;
  patchy::ui::OpenAiImagesDialog dock(&window,nullptr,true);
  dock.findChild<QComboBox*>("imageServiceProvider")->setCurrentIndex(0);
  dock.findChild<QLineEdit*>("openAiImagesKeyEdit")->setText("local-fixture");
  dock.resize(282,810);
  dock.show();
  auto* box = dock.findChild<QCheckBox*>("imageAccountCheck0");
  CHECK(box);
  if (!box) return;
  auto* arrow = box->parentWidget()->findChild<QToolButton*>("imageModelSwitch");
  CHECK(arrow);
  if (!arrow) return;
  const bool enabled = box->isChecked();
  auto& theme = patchy::ui::ThemeManager::instance();
  const auto previous = theme.preference();
  const auto restore = qScopeGuard([&]{ theme.set_preference(previous,false); });
  for (auto scheme : {patchy::ui::ColorSchemePreference::Light,patchy::ui::ColorSchemePreference::Dark}) {
    theme.set_preference(scheme,false);
    QApplication::processEvents();
    CHECK(arrow->isVisible() && arrow->width() >= 20);
    CHECK(arrow->geometry().center().y() == box->geometry().center().y());
    save_widget_artifact(scheme == patchy::ui::ColorSchemePreference::Light ? "arrow_light" : "arrow_dark", *box->parentWidget());
    arrow->clearFocus();
    arrow->setAttribute(Qt::WA_UnderMouse,false);
    const auto normal = arrow->grab().toImage();
    arrow->setAttribute(Qt::WA_UnderMouse,true);
    CHECK(normal != arrow->grab().toImage());
    arrow->setAttribute(Qt::WA_UnderMouse,false);
    arrow->setEnabled(false);
    CHECK(normal != arrow->grab().toImage());
    arrow->setEnabled(true);
    arrow->click();
    auto* menu = arrow->findChild<QMenu*>();
    CHECK(menu && menu->isVisible());
    if (!menu) return;
    CHECK(normal != arrow->grab().toImage());
    const auto target = scheme == patchy::ui::ColorSchemePreference::Light ? QStringLiteral("gpt-image-2.6-flare") : openai::default_model();
    for (auto* a: menu->actions()) if (a->text()==target) a->trigger();
    menu->close();
    QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    CHECK(settings.value("openAiImages/model").toString()==target);
    CHECK(box->isChecked()==enabled && !arrow->isChecked());
  }
  patchy::ui::DealerCostTest::configureStrip(dock);
  auto& language=patchy::ui::LocalizationManager::instance();
  const auto previousLanguage=language.current_language();
  const auto restoreLanguage=qScopeGuard([&]{language.set_language(previousLanguage,false);});
  for (const auto& lang : {QStringLiteral("en"),QStringLiteral("zh_CN")}) {
    language.set_language(lang,false);
    for (auto scheme : {patchy::ui::ColorSchemePreference::Light,patchy::ui::ColorSchemePreference::Dark}) {
      theme.set_preference(scheme,false);
      QApplication::processEvents();
      // This isolated panel normally inherits the main window's style through its dock.
      dock.setStyleSheet(window.styleSheet());
      patchy::test::ui::process_events_for(120);
      CHECK(arrow->height()==box->height());
      CHECK(arrow->geometry().center().y()==box->geometry().center().y());
      auto* include=dock.findChild<QCheckBox*>("aiIncludeSurroundings");
      auto* ranges=dock.findChild<QButtonGroup*>("aiReferenceRanges");
      CHECK(include && ranges && ranges->button(0));
      CHECK(ranges->button(0)->x() - include->x() <= include->sizeHint().width() + 4);
      for (auto* button : ranges->buttons()) {
        CHECK(button->isVisible() && button->x()>=include->geometry().right());
        CHECK(qAbs(button->geometry().center().y()-include->geometry().center().y())<=1);
      }
      auto* strip=dock.findChild<QWidget*>("imageToolsServiceStrip");
      auto* second=dock.findChild<QCheckBox*>("imageAccountCheck2");
      CHECK(second->isVisible() && strip->height()<=2*box->height()+3);
      if (const auto dir=qEnvironmentVariable("PATCHY_CARD_QA");!dir.isEmpty())
        CHECK(dock.grab().save(dir+"/panel-"+lang+(scheme==patchy::ui::ColorSchemePreference::Light?"-light.png":"-dark.png")));
    }
  }
  const auto prices = patchy::ui::DealerCostTest::simulate(dock);
  CHECK(prices[0].contains("US$0.03918") && prices[1].contains("US$0.03918"));
  CHECK(prices[2].contains("US$0.07836"));
  CHECK(!prices.join(" ").contains("¥"));
}

void ui_openai_single_currency_reference_cost() {
  const auto exact = openai::estimated_cost_summary(63290, 63290);
  CHECK(exact.endsWith("US$0.06329"));
  CHECK(!exact.contains("¥") && !exact.contains("USD/CNY"));
  CHECK(openai::estimated_cost_summary(5000, 30000).endsWith("US$0.00500–0.03000"));
  CHECK(openai::estimated_cost_summary(5, 5).endsWith("US$0.00001"));
}

void ui_ai_first_submission_timestamp() {
  SettingsGroupRestorer settings(QStringLiteral("imageServices"));
  patchy::ui::app_settings().setValue("imageServices/delaySubmission", true);
  patchy::ui::app_settings().setValue("imageServices/delaySeconds", 2);
  FakeApi api;
  CHECK(api.start());
  api.reply_body = images_response(1);
  QObject owner;
  openai::Client client(&owner);
  client.set_base_url(api.base_url());
  client.set_api_key(QStringLiteral("local-fixture"));
  openai::GenerateRequest request;
  request.prompt = QStringLiteral("test");
  request.model = openai::default_model();
  bool finished = false;
  const auto done = [&](openai::GenerateResult) { finished = true; };
  const auto failed = [&](const QString&) { CHECK(false); finished = true; };
  client.generate(request,done,failed);
  client.cancel();
  CHECK(!client.submitted_at().isValid() && api.requests.empty());
  const auto queued = QDateTime::currentDateTimeUtc();
  client.generate(request,done,failed);
  CHECK(!client.submitted_at().isValid());
  CHECK(wait_until([&] { return finished; }));
  CHECK(api.requests.size() == 1);
  CHECK(queued.msecsTo(client.submitted_at()) >= 1900);
}

void ui_status_message_is_plain_text() {
  using namespace patchy::ui;
  MainWindow window;
  patchy::Document doc(64, 48, patchy::PixelFormat::rgba8());
  doc.add_pixel_layer("Base", solid_pixels(64, 48, doc.format(), Qt::red));
  window.add_document_session(std::move(doc), QStringLiteral("History"));
  show_window(window);
  window.resize(1680, 900);
  auto* bar = qobject_cast<ZoomStatusBar*>(window.statusBar());
  auto* controls = window.findChild<QWidget*>("statusZoomControls");
  auto* history = window.findChild<QDockWidget*>("studio.historyDock");
  CHECK(bar && controls);
  if (!bar || !controls) return;
  if (history) history->hide();
  bar->showMessage("Copied selection to a new layer");
  QApplication::processEvents();
  bar->repaint();
  const QPoint at(controls->geometry().right() + 19, bar->height()/2);
  QTest::mouseMove(bar, at);
  CHECK(bar->cursor().shape() != Qt::PointingHandCursor);
  for (auto button : {Qt::RightButton, Qt::LeftButton}) {
    QTest::mouseClick(bar, button, Qt::NoModifier, at);
    QApplication::processEvents();
    CHECK(!history || !history->isVisible());
    CHECK(bar->currentMessage() == "Copied selection to a new layer");
  }
}

void ui_compare_reopened_psd() {
  using namespace patchy::ui;
  MainWindow window;
  show_window(window);
  const auto format = patchy::PixelFormat::rgba8();
  patchy::Document doc(64, 48, format);
  doc.add_pixel_layer("source.PNG", solid_pixels(64, 48, format, Qt::red)).set_visible(false);
  doc.add_pixel_layer("Saved edit", solid_pixels(64, 48, format, Qt::green));
  auto reopened = patchy::psd::DocumentIo::read(patchy::psd::DocumentIo::write_layered_rgb8(doc));
  window.add_document_session(std::move(reopened), QStringLiteral("Compare.psd"));
  QApplication::processEvents();
  auto* canvas = MainWindowTestAccess::canvas(window);
  auto* button = canvas->findChild<QPushButton*>("canvasCompareLaunch");
  CHECK(button && button->text().isEmpty() && !button->accessibleName().isEmpty());
  if (!button) return;
  button->click();
  QApplication::processEvents();
  auto* left = dynamic_cast<ZoomableImagePreview*>(canvas->findChild<QWidget*>("compareBefore"));
  auto* right = dynamic_cast<ZoomableImagePreview*>(canvas->findChild<QWidget*>("compareAfter"));
  CHECK(left && left->image().pixelColor(5,5) == QColor(Qt::red));
  CHECK(right && right->image().pixelColor(5,5) == QColor(Qt::green));
  CHECK(!MainWindowTestAccess::document(window).layers().front().visible());
}

void ui_canvas_compare_and_pin_clipboard() {
  using namespace patchy::ui;
  MainWindow window;
  show_window(window);
  patchy::Document doc(640,480,patchy::PixelFormat::rgba8());
  doc.add_pixel_layer("Original", solid_pixels(640,480,patchy::PixelFormat::rgba8(),Qt::red));
  window.add_document_session(std::move(doc), QStringLiteral("Compare"));
  QApplication::processEvents();
  auto* canvas = MainWindowTestAccess::canvas(window);
  auto* compare = canvas->findChild<QPushButton*>("canvasCompareLaunch");
  auto* ai = canvas->findChild<QPushButton*>("canvasAssistantLaunch");
  CHECK(compare && ai && compare->isVisible() && ai->geometry().right() < compare->x());
  if (!compare || !ai) return;
  CHECK(canvas->childAt(ai->geometry().center()) == ai);
  const auto comparePosition = compare->pos();
  QTest::mouseClick(ai, Qt::LeftButton);
  auto* composer = canvas->findChild<QWidget*>("assistantComposer");
  CHECK(composer && composer->isVisible() && composer->geometry().right() < compare->x());
  CHECK(compare->pos() == comparePosition);
  if (!composer) return;
  QTest::keyClick(composer->findChild<QPlainTextEdit*>(), Qt::Key_Escape);
  CHECK(!composer->isVisible());
  auto& document = MainWindowTestAccess::document(window);
  document.add_pixel_layer("Edit", solid_pixels(640,480,patchy::PixelFormat::rgba8(),Qt::blue));
  const auto zoom = canvas->zoom();
  compare->click();
  QApplication::processEvents();
  auto* view = canvas->findChild<QDialog*>("canvasComparison");
  CHECK(view && view->isVisible());
  if (!view) return;
  auto* left = dynamic_cast<ZoomableImagePreview*>(view->findChild<QWidget*>("compareBefore"));
  auto* right = dynamic_cast<ZoomableImagePreview*>(view->findChild<QWidget*>("compareAfter"));
  CHECK(left && right);
  if (!left || !right) return;
  CHECK(left->image().pixelColor(5,5) == QColor(Qt::red));
  CHECK(right->image().pixelColor(5,5) == QColor(Qt::blue));
  left->zoom_to(4.0, QPointF(120,100));
  CHECK(right->zoom() == 4.0 && left->view_state().pan == right->view_state().pan);
  right->set_view_state({false, 3.0, QPointF(65,47)});
  CHECK(left->zoom() == 3.0 && left->view_state().pan == QPointF(65,47));
  QTest::keyPress(view, Qt::Key_Space);
  CHECK(right->image().pixelColor(5,5) == QColor(Qt::red));
  CHECK(right->zoom() == 3.0 && right->view_state().pan == QPointF(65,47));
  QTest::keyRelease(view, Qt::Key_Space);
  CHECK(right->image().pixelColor(5,5) == QColor(Qt::blue));
  CHECK(right->zoom() == 3.0 && right->view_state().pan == QPointF(65,47));
  const QPoint anchor(60, 70);
  QWheelEvent wheel(anchor, left->mapToGlobal(anchor), {}, QPoint(0,120),
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
  QApplication::sendEvent(left, &wheel);
  CHECK(left->zoom() > 3.0 && left->zoom() == right->zoom());
  const auto pan = left->view_state().pan;
  const auto destination = anchor + QPoint(15, 22);
  QTest::mousePress(right, Qt::LeftButton, Qt::NoModifier, anchor);
  QMouseEvent drag(QEvent::MouseMove, destination, right->mapToGlobal(destination),
                   Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(right, &drag);
  QTest::mouseRelease(right, Qt::LeftButton, Qt::NoModifier, destination);
  CHECK(left->view_state().pan == pan + QPointF(15,22));
  CHECK(left->view_state().pan == right->view_state().pan);
  auto& theme = ThemeManager::instance();
  const auto previous = theme.preference();
  const auto restore = qScopeGuard([&] { theme.set_preference(previous, false); });
  for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
    theme.set_preference(scheme, false);
    QApplication::processEvents();
    const std::string key = scheme == ColorSchemePreference::Light ? "compare_light" : "compare_dark";
    save_widget_artifact(key, *view);
    save_widget_artifact(key + "_button", *compare);
    ai->setAttribute(Qt::WA_UnderMouse, true);
    QImage hidden(ai->size(), QImage::Format_ARGB32_Premultiplied);
    hidden.fill(Qt::transparent);
    ai->render(&hidden, QPoint(), QRegion(), QWidget::DrawChildren);
    QImage clear(hidden.size(), hidden.format());
    clear.fill(Qt::transparent);
    CHECK(hidden == clear);
    ai->setAttribute(Qt::WA_UnderMouse, false);
    compare->setAttribute(Qt::WA_UnderMouse, true);
    save_widget_artifact(key + "_hover", *compare);
    compare->setDown(true);
    save_widget_artifact(key + "_pressed", *compare);
    compare->setDown(false);
    compare->setAttribute(Qt::WA_UnderMouse, false);
    compare->setEnabled(false);
    save_widget_artifact(key + "_disabled", *compare);
    compare->setEnabled(true);
  }
  QTest::keyClick(view, Qt::Key_Escape);
  CHECK(!view->isVisible() && canvas->zoom() == zoom && document.layers().size() == 2);

  auto* pin = window.findChild<QToolButton*>("studioPinReference");
  CHECK(pin);
  if (!pin) return;
  auto* menu = pin->findChild<QMenu*>("pinReferenceMenu");
  auto* paste = pin->findChild<QAction*>("pinPasteReference");
  CHECK(menu && paste);
  if (!menu || !paste) return;
  QApplication::clipboard()->setText(QStringLiteral("text only"));
  pin->customContextMenuRequested(QPoint(4,4));
  CHECK(!paste->isEnabled());
  menu->hide();
  QImage image(120,90,QImage::Format_ARGB32);
  image.fill(Qt::green);
  QApplication::clipboard()->setImage(image);
  pin->customContextMenuRequested(QPoint(4,4));
  CHECK(paste->isEnabled());
  menu->hide();
  paste->trigger();
  auto* pinned = window.findChild<QWidget*>("studioPinnedReference");
  CHECK(pinned && pinned->isVisible() && document.layers().size() == 2);
  if (pinned) pinned->close();
}

void ui_layer_png_alignment() {
  using namespace patchy::ui;
  MainWindow window;
  show_window(window);
  auto* cut = window.findChild<QToolButton*>("channelCutoutButton");
  auto* png = window.findChild<QToolButton*>("layerQuickExportPngButton");
  CHECK(cut && png);
  auto& theme = ThemeManager::instance();
  const auto old = theme.preference();
  const auto restore = qScopeGuard([&]{ theme.set_preference(old,false); });
  for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
    theme.set_preference(scheme,false);
    QApplication::processEvents();
    const std::string name = scheme==ColorSchemePreference::Light ? "png_light" : "png_dark";
    for(auto* btn : {cut,png}) btn->setEnabled(true);
    save_widget_artifact(name,*png->parentWidget());
    QTest::mouseMove(png);
    save_widget_artifact(name+"_hover",*png);
    png->setEnabled(false);
    save_widget_artifact(name+"_disabled",*png);
    CHECK(cut->geometry().center().y()==png->geometry().center().y());
    CHECK(cut->size()==png->size());
  }
}

void ui_studio_reference_drop() {
  using namespace patchy::ui;
  MainWindow window;
  show_window(window);
  window.open_image_generation_studio();
  auto* strip = window.findChild<QListWidget*>("imageStudioReferenceStrip");
  CHECK(strip);
  QTemporaryDir dir;
  auto& theme = ThemeManager::instance();
  const auto old = theme.preference();
  const auto restore = qScopeGuard([&]{ theme.set_preference(old,false); });
  for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
    theme.set_preference(scheme,false);
    QApplication::processEvents();
    CHECK(strip->isVisible() && strip->height() >= 132);
    const int before = strip->count();
    QMimeData mime;
    QList<QUrl> urls;
    for (int i=0;i<2;++i) {
      QImage image(80,50,QImage::Format_ARGB32);
      image.fill(i ? Qt::red : Qt::blue);
      const auto path = dir.filePath(QString("ref %1.png").arg(before+i));
      CHECK(image.save(path));
      urls.append(QUrl::fromLocalFile(path));
    }
    mime.setUrls(urls);
    auto* target = strip->viewport();
    const auto at = target->rect().center();
    QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(target,&enter);
    CHECK(enter.isAccepted());
    QDropEvent drop(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(target,&drop);
    CHECK(drop.isAccepted() && strip->count()==before+2);
    CHECK(!strip->grab().isNull() && !strip->item(before)->icon().isNull());
  }
}

void ui_studio_picker_preview() {
  using namespace patchy::ui;
  SettingsGroupRestorer settings(QStringLiteral("imageServices"));
  MainWindow window;
  show_window(window);
  window.open_image_generation_studio();
  auto* picker = window.findChild<QComboBox*>("imageStudioService");
  CHECK(picker && picker->count() >= 2);
  auto& theme = ThemeManager::instance();
  const auto old = theme.preference();
  const auto restore = qScopeGuard([&]{ theme.set_preference(old,false); });
  for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
    theme.set_preference(scheme,false);
    QApplication::processEvents();
    const std::string name = scheme==ColorSchemePreference::Light ? "studio_light" : "studio_dark";
    picker->showPopup();
    QApplication::processEvents();
    auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
    CHECK(menu && menu->actions().size() >= 2);
    auto* second = menu->actions()[1];
    QTest::mouseClick(menu,Qt::LeftButton,Qt::NoModifier,menu->actionGeometry(second).center());
    CHECK(menu->isVisible() && second->isChecked());
    menu->setActiveAction(second);
    save_widget_artifact(name+"_menu",*menu);
    QTest::mouseClick(menu,Qt::LeftButton,Qt::NoModifier,menu->actionGeometry(second).center());
    CHECK(menu->isVisible());
    CHECK(!second->isChecked());
    QTest::mouseClick(menu,Qt::LeftButton,Qt::NoModifier,menu->actionGeometry(second).center());
    QTest::keyClick(menu,Qt::Key_Escape);
    CHECK(!menu->isVisible());
    auto* rows = window.findChild<QWidget*>("imageStudioSelectedModels");
    QApplication::processEvents();
    save_widget_artifact(name+"_rows",*rows);
    for (auto* check : rows->findChildren<QCheckBox*>()) {
      if (check->isVisible() && check->property("accountId")==picker->itemData(1)) check->click();
    }
    CHECK(picker->itemData(1,Qt::CheckStateRole).toInt()==Qt::Unchecked);
    QImage image(900,600,QImage::Format_RGB32);
    image.fill(Qt::blue);
    for (int i=0;i<3;++i) {
      show_studio_result(picker, image, {}, {}, {}, {}, {}, {}, {});
      QApplication::processEvents();
      auto* popup = qobject_cast<QDialog*>(QApplication::activeWindow());
      CHECK(popup && popup->objectName()=="imageStudioQuickLook");
      auto* view = dynamic_cast<ZoomableImagePreview*>(popup->findChild<QWidget*>(QString(), Qt::FindDirectChildrenOnly));
      CHECK(view);
      const auto zoom = view->zoom();
      QWheelEvent wheel(QPointF(50,50),QPointF(50,50),{},QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
      QApplication::sendEvent(view,&wheel);
      CHECK(view->zoom() > zoom);
      auto* close = popup->findChild<QToolButton*>("studioResultClose");
      if (i==2) {
        close->setAttribute(Qt::WA_UnderMouse,true);
        save_widget_artifact(name+"_close",*close);
        close->click();
      } else QTest::keyClick(view,i ? Qt::Key_Escape : Qt::Key_Space);
      CHECK(!popup->isVisible());
      QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    }
  }
}

void ui_ai_panel_scope_preview() {
  using namespace patchy::ui;
  SettingsGroupRestorer settings(QStringLiteral("imageServices"));
  MainWindow window;
  patchy::Document doc(320,200,patchy::PixelFormat::rgba8());
  doc.add_pixel_layer("Base", solid_pixels(320,200,patchy::PixelFormat::rgba8(),Qt::blue));
  window.add_document_session(std::move(doc),QStringLiteral("Scope"));
  show_window(window);
  auto* canvas = MainWindowTestAccess::canvas(window);
  patchy::PixelBuffer mask(80,60,patchy::PixelFormat::gray8());
  std::fill(mask.data().begin(), mask.data().end(), std::uint8_t{255});
  canvas->set_selection_from_coverage({90,60,80,60},mask);
  window.open_openai_images_dialog(true);
  auto* preview = window.findChild<QLabel*>("aiSelectionPreview");
  auto* ranges = window.findChild<QButtonGroup*>("aiReferenceRanges");
  auto* include = window.findChild<QCheckBox*>("aiIncludeSurroundings");
  CHECK(preview && ranges && include);
  const auto image = [&] { return preview->pixmap().toImage(); };
  CHECK(wait_until([&]{ return !image().isNull(); }));
  const auto original = image();
  auto& theme = ThemeManager::instance();
  const auto previous = theme.preference();
  const auto restore = qScopeGuard([&]{ theme.set_preference(previous,false); });
  for (const auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
    theme.set_preference(scheme,false);
    for (int i=0; i<3; ++i) {
      const auto before = image();
      ranges->button(i)->click();
      CHECK(include->isChecked());
      CHECK(wait_until([&]{ return image()!=before; }));
      save_widget_artifact(std::string(scheme==ColorSchemePreference::Light?"scope_light":"scope_dark")+std::to_string(i), *preview);
    }
    include->setChecked(false);
    CHECK(wait_until([&]{ return image()==original; }));
    CHECK(canvas->selected_document_rect()==QRect(90,60,80,60));
  }
}

void ui_ai_expansion_and_remembered_key() {
  const auto ark = qgetenv("ARK_API_KEY");
  const auto resetArk = qScopeGuard([&] {
    if (ark.isNull()) qunsetenv("ARK_API_KEY"); else qputenv("ARK_API_KEY", ark);
  });
  qputenv("ARK_API_KEY", "fixture-only");
  SettingsGroupRestorer accountSettings(QStringLiteral("imageAccounts"));
  SettingsGroupRestorer settings(QStringLiteral("imageServices"));
  patchy::ui::app_settings().setValue("imageServices/provider", 0);
  const auto stored = std::make_shared<QString>(QStringLiteral("old"));
  openai::set_key_store_factory_for_testing([stored] { return std::make_unique<MemoryKeyStore>(stored); });
  const auto restore = qScopeGuard([] { openai::set_key_store_factory_for_testing(nullptr); });
  const QString replacement = QStringLiteral("fixture-") + QString(190, 'x');
  patchy::ui::MainWindow window;
  {
    patchy::ui::OpenAiImagesDialog dock(&window,nullptr,true);
    auto* field = dock.findChild<QLineEdit*>("openAiImagesKeyEdit");
    CHECK(field && field->text() == *stored);
    if (!field) return;
    field->selectAll();
    // insert() follows QLineEdit's editing path including its modified flag.
    field->insert(replacement);
    field->editingFinished();
    CHECK(*stored == replacement);
  }
  patchy::ui::OpenAiImagesDialog dock(&window,nullptr,true);
  CHECK(dock.findChild<QLineEdit*>("openAiImagesKeyEdit")->text() == replacement);
  CHECK(dock.selection_expansion() == 0);
  dock.resize(375,750);
  dock.show();
  QApplication::processEvents();
  CHECK(dock.findChild<QPushButton*>("imageDispatchModels") == nullptr);
  auto* config = dock.findChild<QToolButton*>("openAiOperation6");
  auto* create = dock.findChild<QToolButton*>("openAiOperation2");
  CHECK(config && create);
  if (config && create) {
    const auto rightEdge = [](QWidget* w) { return w->mapToGlobal(w->rect().topRight()); };
    CHECK(std::abs(rightEdge(config).x() - rightEdge(create).x()) <= 2);
  }
  CHECK(openai::selection_expansion_pixels({500,40},1) == QSize(35,3));
  CHECK(openai::selection_expansion_pixels({500,40},2) == QSize(60,5));
  CHECK(openai::selection_expansion_pixels({400,600},2) == QSize(48,72));
  patchy::Document doc(80,60,patchy::PixelFormat::rgba8());
  doc.add_pixel_layer("Base", solid_pixels(80,60,patchy::PixelFormat::rgba8(),Qt::white));
  window.add_document_session(std::move(doc),QStringLiteral("Expansion"));
  auto* canvas = patchy::ui::MainWindowTestAccess::canvas(window);
  patchy::PixelBuffer mask(30,20,patchy::PixelFormat::gray8());
  std::fill(mask.data().begin(), mask.data().end(), std::uint8_t{255});
  canvas->set_selection_from_coverage({1,4,30,20},mask);
  for (int mode = 0; mode < 3; ++mode) {
    const auto radius = openai::selection_expansion_pixels(QSize(30,20),mode);
    QRect region;
    QImage image, cover;
    QString error;
    std::int64_t session{};
    CHECK(window.openai_masked_source(&session,&region,&image,&cover,&error,false,false,-1,mode));
    CHECK(region == QRect(1,4,30,20).adjusted(-radius.width(),-radius.height(),radius.width(),radius.height()).intersected(QRect(0,0,80,60)));
    CHECK(cover.size() == region.size() && openai::coverage_is_full(cover));
    CHECK(canvas->selected_document_rect() == QRect(1,4,30,20));
  }
  dock.show_operation(patchy::ui::OpenAiImagesDialog::EditTab);
  auto& language = patchy::ui::LocalizationManager::instance();
  const auto previousLanguage = language.current_language();
  const auto restoreLanguage = qScopeGuard([&] { language.set_language(previousLanguage, false); });
  language.set_language(QStringLiteral("zh_CN"), false);
  dock.open_dealer();
  auto* board = dock.findChild<QDialog*>("studioDealer");
  CHECK(board && !board->isModal());
  if (!board) return;
  auto* preview = board->findChild<QLabel*>("dealerRangePreview");
  auto* small = board->findChild<QPushButton*>("dealerExpansion1");
  auto* large = board->findChild<QPushButton*>("dealerExpansion2");
  auto* none = board->findChild<QPushButton*>("dealerExpansion0");
  auto* scope = board->findChild<QButtonGroup*>("dealerReferenceScope");
  CHECK(preview && small && large && none && none->isChecked());
  CHECK(scope && scope->checkedId() == 0);
  CHECK(none && scope && none->mapTo(board, QPoint()).y() < scope->button(0)->mapTo(board, QPoint()).y());
  if (!preview || !small || !large || !none || !scope) return;
  const auto checkExpansionRow = [&] {
    CHECK(none->y() == small->y() && small->y() == large->y());
    CHECK(none->geometry().right() < small->x() && small->geometry().right() < large->x());
    CHECK(large->geometry().right() < large->parentWidget()->width());
    CHECK(large->mapTo(board, large->rect().bottomLeft()).y() < scope->button(0)->mapTo(board, QPoint()).y());
    CHECK(!none->toolTip().isEmpty() && !small->toolTip().isEmpty() && !large->toolTip().isEmpty());
  };
  checkExpansionRow();
  small->click();
  const auto smallImage = preview->pixmap().toImage();
  large->click();
  CHECK(!smallImage.isNull() && preview->pixmap().toImage()!=smallImage);
  auto* configButton = board->findChild<QPushButton*>("dealerApiSettings");
  CHECK(configButton);
  if (!configButton) return;
  configButton->click();
  auto* accounts = window.findChild<QDialog*>("studioImageGenerationWindow");
  CHECK(accounts && accounts->isVisible() && accounts->property("returnToCaller").toBool());
  auto* pages = accounts->findChild<QStackedWidget*>("imageStudioPages");
  CHECK(pages && pages->currentIndex() == 1);
  accounts->close();
  CHECK(!accounts->isVisible());
  CHECK(board->isVisible() && large->isChecked());
  auto* refresh = board->findChild<QToolButton*>("dealerRefreshSelection");
  auto* prompt = board->findChild<QPlainTextEdit*>("dealerPrompt");
  CHECK(refresh && prompt);
  if (!refresh || !prompt) return;
  prompt->setPlainText(QStringLiteral("Keep this prompt"));
  const auto oldSession = board->property("dealerSession").toLongLong();
  patchy::Document other(200,100,patchy::PixelFormat::rgba8());
  other.add_pixel_layer("Other", solid_pixels(200,100,patchy::PixelFormat::rgba8(),Qt::blue));
  window.add_document_session(std::move(other),QStringLiteral("Refresh"));
  refresh->click();
  CHECK(oldSession != board->property("dealerSession").toLongLong());
  CHECK(board->property("dealerSession").toLongLong() == window.openai_target_session_id());
  CHECK(preview->pixmap().toImage().pixelColor(5,5) == QColor(Qt::blue));
  const auto fullPreview = preview->pixmap().size();
  auto* nextCanvas = patchy::ui::MainWindowTestAccess::canvas(window);
  nextCanvas->set_selection_from_coverage({150,70,30,20},mask);
  refresh->click();
  CHECK(preview->pixmap().size() != fullPreview);
  // Manual attempts to stretch the board cannot disturb the preview.
  auto* deckScroll = board->findChild<QScrollArea*>();
  CHECK(deckScroll);
  const auto originalSize = board->size();
  const int testWidth = board->minimumWidth() + 46;
  const auto settle = [] { for (int i = 0; i < 6; ++i) QApplication::processEvents(); };
  board->resize(testWidth, 1400);
  settle();
  const auto tallPreview = preview->size();
  CHECK(board->minimumHeight() == board->maximumHeight());
  const int lockedHeight = board->height();
  board->resize(testWidth, 520);
  settle();
  CHECK(board->height() == lockedHeight);
  CHECK(preview->size() == tallPreview);
  board->resize(originalSize);
  settle();
  CHECK(refresh->isVisible() && refresh->width() >= refresh->fontMetrics().horizontalAdvance(refresh->text()));
  auto& theme = patchy::ui::ThemeManager::instance();
  const auto previousTheme = theme.preference();
  const auto restoreTheme = qScopeGuard([&] { theme.set_preference(previousTheme, false); });
  auto* seatCount = board->findChild<QComboBox*>("dealerSeatCount");
  CHECK(seatCount);
  const int savedCount = seatCount->currentIndex();
  const auto restoreSeats = qScopeGuard([&] { seatCount->setCurrentIndex(savedCount); });
  for (const auto scheme : {patchy::ui::ColorSchemePreference::Light, patchy::ui::ColorSchemePreference::Dark}) {
    theme.set_preference(scheme, false);
    QApplication::processEvents();
    const std::string name = scheme == patchy::ui::ColorSchemePreference::Light ? "dealer_refresh_light" : "dealer_refresh_dark";
    auto* sample = refresh->parentWidget();
    CHECK(sample->rect().contains(refresh->geometry()));
    auto* title = sample->findChild<QLabel*>("dealerSelectionTitle");
    CHECK(title && title->width() >= title->sizeHint().width());
    checkExpansionRow();
    CHECK(!seatCount->isVisible());
    for (int count : {8, 6, 4, 4}) {
      auto* preset = board->findChild<QPushButton*>(QStringLiteral("dealerSeats%1").arg(count));
      CHECK(preset && preset->isVisible());
      preset->click();
      settle();
      CHECK(preset->isChecked() && seatCount->currentData().toInt() == count);
    }
    auto* referenceFrame = board->findChild<QWidget*>("dealerReferenceFrame");
    CHECK(referenceFrame && prompt->height() >= 96 && referenceFrame->height() == prompt->height());
    int visibleSeats = 0;
    for (auto* seat : sample->parentWidget()->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
      if (!seat->isVisible() || !seat->property("dealerSeatId").isValid()) continue;
      CHECK(std::abs(seat->geometry().center().y() - sample->geometry().center().y()) <= 1);
      ++visibleSeats;
    }
    CHECK(visibleSeats > 0 && visibleSeats <= 4);
    auto* references = board->findChild<QListView*>("dealerReferences");
    CHECK(references && references->model()->rowCount() == 0);
    const int emptyHeight = board->height();
    QImage reference(32, 32, QImage::Format_RGB32);
    reference.fill(Qt::blue);
    dock.add_reference_for_testing(reference, QStringLiteral("Reference"));
    settle();
    CHECK(references->isVisible());
    CHECK(referenceFrame->height() == prompt->height());
    CHECK(deckScroll->geometry().bottom() < referenceFrame->geometry().top());
    CHECK(board->height() >= emptyHeight);
    if (board->height() < board->screen()->availableGeometry().height() - 46) {
      CHECK(deckScroll->viewport()->height() >= sample->height());
      for (auto* card : board->findChildren<QFrame*>("dealerModel")) {
        if (!card->isVisible()) continue;
        CHECK(card->mapTo(board, card->rect().bottomLeft()).y() < referenceFrame->y());
      }
    }
    CHECK(references->model()->removeRow(0));
    settle();
    CHECK(board->height() == emptyHeight);
    const int baseline = board->height();
    const int deckHeight = deckScroll->height();
    const auto savedPrompt = prompt->toPlainText();
    prompt->setPlainText(QStringLiteral("Long prompt\n").repeated(30));
    settle();
    CHECK(board->height() >= baseline && board->height() <= baseline + 4 * prompt->fontMetrics().lineSpacing());
    if (baseline + 4 * prompt->fontMetrics().lineSpacing() < board->screen()->availableGeometry().height() - 46)
      CHECK(board->height() > baseline);
    CHECK(deckScroll->height() == deckHeight);
    save_widget_artifact(name + "_long", *board);
    CHECK(board->minimumHeight() == board->maximumHeight());
    prompt->setPlainText(savedPrompt);
    settle();
    CHECK(board->height() == baseline);
    auto* heading = board->findChild<QLabel*>("dealerHeading");
    auto* hint = board->findChild<QLabel*>("dealerHeadingHint");
    CHECK(heading && hint && heading->geometry().right() < hint->x());
    CHECK(hint->geometry().right() < board->findChild<QPushButton*>("dealerSeats4")->x());
    CHECK(!dock.findChild<QLabel*>("openAiImagesNoticeLabel"));
    save_widget_artifact(name + "_panel", dock);
    save_widget_artifact(name + "_header", *heading->parentWidget());
    CHECK(!board->findChild<QLabel*>("dealerRangeLegend"));
    bool legendVisible = false;
    QTimer::singleShot(0, board, [&] {
      auto* zoom = board->findChild<QDialog*>("dealerSelectionZoom");
      if (!zoom) return;
      auto* legend = zoom->findChild<QLabel*>("dealerRangeLegend");
      legendVisible = legend && legend->isVisible() && !legend->text().isEmpty();
      save_widget_artifact(name + "_zoom", *zoom);
      zoom->reject();
    });
    QTest::mouseClick(preview, Qt::LeftButton);
    settle();
    CHECK(legendVisible);
    save_widget_artifact(name + "_short", *board);
    save_widget_artifact(name + "_deck", *sample->parentWidget());
    save_widget_artifact(name, *sample);
    refresh->setAttribute(Qt::WA_UnderMouse, true);
    save_widget_artifact(name + "_hover", *sample);
    refresh->setDown(true);
    save_widget_artifact(name + "_pressed", *sample);
    refresh->setDown(false);
    refresh->setAttribute(Qt::WA_UnderMouse, false);
    refresh->setEnabled(false);
    save_widget_artifact(name + "_disabled", *sample);
    refresh->setEnabled(true);
  }
  CHECK(!preview->pixmap().isNull());
  CHECK(prompt->toPlainText() == QStringLiteral("Keep this prompt") && large->isChecked());

  seatCount->setCurrentIndex(0);
  board->hide();
  for (auto* box : dock.findChildren<QCheckBox*>()) {
    if (box->objectName().startsWith("imageAccountCheck"))
      box->setChecked(box->objectName()=="imageAccountCheck0" || box->objectName()=="imageAccountCheck1");
  }
  for (int i : {0, 1}) {
    auto* box = dock.findChild<QCheckBox*>(QString("imageAccountCheck%1").arg(i));
    CHECK(box && !box->isHidden() && box->isChecked());
    if (!box || box->isHidden() || !box->isChecked()) return;
  }
  dock.findChild<QPushButton*>("openAiImagesGenerateButton")->click();
  CHECK(wait_until([&] { return board->isVisible(); }, 5000));
  settle();
  CHECK(seatCount->currentData().toInt() == 2);
  int checkedCards = 0;
  for (auto* card : board->findChildren<QWidget*>("dealerModel")) {
    if (!card->isVisible()) continue;
    auto* choice = card->findChild<QCheckBox*>();
    CHECK(choice && choice->isChecked());
    auto* status = card->findChild<QLabel*>("dealerResultStatus");
    auto* cancel = card->findChild<QPushButton*>("dealerCancelTask");
    CHECK(status && cancel);
    cancel->show();
    status->setText(QStringLiteral("等待返图…  3 s\n1088x1920\n提交时间 2026-12-19 15:17:23"));
    ++checkedCards;
  }
  CHECK(checkedCards == 2);
  QTest::qWait(550);
  save_widget_artifact("dealer_panel_waiting", *deckScroll->widget());
  for (auto* status : board->findChildren<QLabel*>("dealerResultStatus")) {
    if (status->isVisible()) CHECK(status->height() >= status->heightForWidth(status->width()));
  }
}

// Sample the real QSS subcontrols, not the template or Qt palette. A stale or overridden
// stylesheet can resolve to valid tokens yet paint the wrong rail after a live theme change.
void check_panel_slider_colors(QSlider& slider, const patchy::ui::ThemePalette& palette,
                               const QString& theme_name, bool gradient = false) {
  CHECK(slider.isVisible() && slider.isEnabled());
  QStyleOptionSlider option;
  option.initFrom(&slider);
  option.orientation = slider.orientation();
  option.minimum = slider.minimum();
  option.maximum = slider.maximum();
  option.sliderPosition = slider.sliderPosition();
  option.sliderValue = slider.value();
  option.upsideDown = slider.invertedAppearance() != (slider.layoutDirection() == Qt::RightToLeft);
  option.direction = Qt::LeftToRight;
  const auto rect = [&](QStyle::SubControl control) {
    return slider.style()->subControlRect(QStyle::CC_Slider, &option, control, &slider);
  };
  const QRect groove = rect(QStyle::SC_SliderGroove);
  const QRect handle = rect(QStyle::SC_SliderHandle);
  CHECK(groove.isValid() && handle.isValid());
  CHECK(handle.left() - groove.left() >= 6 && groove.right() - handle.right() >= 6);
  const QPoint left((groove.left() + handle.left()) / 2, groove.center().y());
  const QPoint right((groove.right() + handle.right()) / 2, groove.center().y());

  QImage image(slider.size(), QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  slider.render(&image);
  const auto expect_color = [&](const QPoint& point, const QColor& color, const char* role) {
    CHECK(image.rect().contains(point));
    const auto actual = image.pixelColor(point);
    if (actual.rgb() != color.rgb() || actual.alpha() != 255) {
      const auto label = slider.objectName().isEmpty() ? slider.accessibleName() : slider.objectName();
      throw std::runtime_error(QStringLiteral("%1 / %2 / %3: expected %4, rendered %5")
                                   .arg(theme_name, label, QString::fromLatin1(role), color.name(),
                                        actual.name(QColor::HexArgb)).toStdString());
    }
  };
  if (gradient) {
    // Live adjustments have a continuous color ramp instead of a fill bar.
    CHECK(slider.styleSheet().contains(QStringLiteral("qlineargradient")));
    CHECK(image.pixelColor(left).alpha() == 255 && image.pixelColor(right).alpha() == 255);
    CHECK(image.pixelColor(left) != image.pixelColor(right));
  } else {
    expect_color(option.upsideDown ? right : left, palette.accent, "filled rail");
    expect_color(option.upsideDown ? left : right, palette.slider_groove_bg, "unfilled rail");
  }
  expect_color(handle.center(), palette.slider_handle_bg, "handle");
}

void ui_panel_sliders_follow_every_builtin_theme() {
  using namespace patchy::ui;
  SettingsGroupRestorer ai_settings(QStringLiteral("openAiImages"));
  app_settings().remove(QStringLiteral("openAiImages/edgeBlend"));
  const auto stored = std::make_shared<QString>();
  openai::set_key_store_factory_for_testing([stored] { return std::make_unique<MemoryKeyStore>(stored); });
  const auto restore_store = qScopeGuard([] { openai::set_key_store_factory_for_testing(nullptr); });

  auto& manager = ThemeManager::instance();
  const auto old_preference = manager.preference();
  const auto old_id = manager.active_custom_theme_id();
  const auto old_theme = old_id ? load_theme_by_id(*old_id) : ThemeLoadResult{};
  const auto restore_theme = qScopeGuard([&] {
    manager.set_preference(old_preference, false);
    if (old_id && old_theme.theme) manager.set_custom_theme(*old_id, *old_theme.theme, false);
  });
  manager.set_preference(ColorSchemePreference::Dark, false);

  MainWindow window;
  patchy::Document document(80, 60, patchy::PixelFormat::rgba8());
  document.add_pixel_layer("Base", solid_pixels(80, 60, patchy::PixelFormat::rgba8(), Qt::white));
  window.add_document_session(std::move(document), QStringLiteral("Slider themes"));
  show_window(window);
  auto* properties = window.findChild<QDockWidget*>(QStringLiteral("studio.figmaPropertiesDock"));
  auto* master_action = window.findChild<QAction*>(QStringLiteral("layerNewColorMasterAction"));
  auto* vibrance_action = window.findChild<QAction*>(QStringLiteral("layerNewVibranceAdjustmentAction"));
  CHECK(properties && master_action && vibrance_action);
  OpenAiImagesDialog dock(&window, nullptr, true);
  dock.resize(480, 750);
  dock.show();
  dock.show_operation(OpenAiImagesDialog::EditTab);
  QApplication::processEvents();
  auto* edge = dock.findChild<QSlider*>(QStringLiteral("openAiImagesEdgeBlendSlider"));
  CHECK(edge && edge->minimum() == 0 && edge->maximum() == 100 && edge->value() == 80);

  // The dealer has its own widgets bound to the AI pane. Open it once and keep all
  // the controls alive across the switches below.
  auto* canvas = MainWindowTestAccess::canvas(window);
  patchy::PixelBuffer mask(30, 20, patchy::PixelFormat::gray8());
  std::fill(mask.data().begin(), mask.data().end(), std::uint8_t{255});
  canvas->set_selection_from_coverage({1, 4, 30, 20}, mask);
  dock.open_dealer();
  auto* board = dock.findChild<QDialog*>(QStringLiteral("studioDealer"));
  CHECK(board && board->isVisible());
  QSlider* dealer_edge = nullptr;
  for (auto* slider : board->findChildren<QSlider*>()) {
    if (slider->value() == edge->value()) dealer_edge = slider;
  }
  CHECK(dealer_edge && dealer_edge->minimum() == 0 && dealer_edge->maximum() == 100);
  dealer_edge->setValue(50);
  CHECK(edge->value() == 50);
  properties->show();
  properties->raise();
  master_action->trigger();
  QApplication::processEvents();
  auto* panel = properties->findChild<QWidget*>(QStringLiteral("studioAdjustmentProperties"));
  CHECK(panel && panel->isVisible());
  const auto adjustment_sliders = panel->findChildren<QSlider*>();
  CHECK(adjustment_sliders.size() == 9);
  for (auto* slider : adjustment_sliders) CHECK(slider->isVisible() && slider->value() == 0 && slider->hasTracking());

  const auto check_colors = [&](const QString& name, const ThemePalette& palette) {
    QApplication::processEvents();
    CHECK(dealer_edge->value() == 50 && edge->value() == 50);
    check_panel_slider_colors(*edge, palette, name);
    check_panel_slider_colors(*dealer_edge, palette, name);
    for (auto* slider : adjustment_sliders) {
      CHECK(slider->value() == 0);
      check_panel_slider_colors(*slider, palette, name, true);
    }
  };
  check_colors(QStringLiteral("Dark"), dark_palette());
  manager.set_preference(ColorSchemePreference::Light, false);
  check_colors(QStringLiteral("Light"), light_palette());
  for (const auto& file : bundled_theme_file_names()) {
    const auto id = kBundledThemeIdPrefix + file;
    const auto loaded = load_theme_by_id(id);
    CHECK(loaded.theme.has_value());
    manager.set_custom_theme(id, *loaded.theme, false);
    check_colors(id, loaded.theme->palette);
  }
  manager.set_preference(ColorSchemePreference::Dark, false);
  check_colors(QStringLiteral("Dark (restored)"), dark_palette());

  vibrance_action->trigger();
  QApplication::processEvents();
  int visible_sliders = 0;
  for (auto* slider : adjustment_sliders) {
    if (!slider->isVisible()) continue;
    ++visible_sliders;
    CHECK(slider->minimum() == -100 && slider->maximum() == 100 && slider->value() == 0);
    check_panel_slider_colors(*slider, dark_palette(), QStringLiteral("Vibrance / Dark"), true);
  }
  CHECK(visible_sliders == 2);
}

void ui_openai_images_dialog_adds_generated_layers() {
  SettingsGroupRestorer settings_restore(QStringLiteral("openAiImages"));
  // At a text size other than 100% dialogs grow to their layout's height after each layout
  // change; the per-tab height must hold there too (the stale duplicated controls Seth saw).
  patchy::ui::set_ui_text_size_percent(115);
  const auto restore_text_size = qScopeGuard([] { patchy::ui::set_ui_text_size_percent(100); });
  auto stored_key = std::make_shared<QString>();
  openai::set_key_store_factory_for_testing([stored_key] { return std::make_unique<MemoryKeyStore>(stored_key); });
  const auto restore_store = qScopeGuard([] { openai::set_key_store_factory_for_testing(nullptr); });
  FakeApi api;
  CHECK(api.start());
  api.reply_body = images_response(1);

  patchy::ui::MainWindow window;
  show_window(window);
  patchy::Document document(64, 48, patchy::PixelFormat::rgba8());
  document.add_pixel_layer("Base", solid_pixels(64, 48, patchy::PixelFormat::rgba8(), QColor(255, 255, 255, 255)));
  window.add_document_session(std::move(document), QStringLiteral("OpenAI"));
  const auto layers_before = patchy::ui::MainWindowTestAccess::document(window).layers().size();

  auto* action = window.findChild<QAction*>(QStringLiteral("pluginsOpenAiImagesAction"));
  CHECK(action != nullptr);
  if (action == nullptr) {
    return;
  }
  // The built-in command heads Plugins > Companions and survives the submenu's rebuild.
  auto* companions = window.findChild<patchy::ui::CompanionMenu*>();
  CHECK(companions != nullptr);
  if (companions != nullptr) {
    emit companions->menu()->aboutToShow();
    CHECK(!companions->menu()->actions().isEmpty() && companions->menu()->actions().front() == action);
    CHECK(action->text() == QStringLiteral("AI Image Tools"));
  }
  // A model saved by an older build, which the dialog no longer offers.
  patchy::ui::app_settings().setValue(QStringLiteral("openAiImages/model"), QStringLiteral("gpt-image-2"));
  action->trigger();
  QApplication::processEvents();
  run_openai_dialog_steps(window, api, stored_key, layers_before);
}

// The info mark's note names where this platform keeps a remembered key.
void ui_openai_key_storage_note_names_the_platform_store() {
  const auto note = patchy::ui::OpenAiImagesDialog::key_storage_note();
#if defined(Q_OS_WIN)
  CHECK(note.contains(QStringLiteral("Credential Manager")));
#elif defined(Q_OS_MACOS)
  CHECK(note.contains(QStringLiteral("keychain")));
#else
  CHECK(note.contains(QStringLiteral("OPENAI_API_KEY")));
#endif
  CHECK(note.contains(QStringLiteral("settings file")));
}

QByteArray synthetic_dealer_zip(const std::vector<std::pair<QString, QByteArray>>& entries) {
  mz_zip_archive zip{};
  CHECK(mz_zip_writer_init_heap(&zip, 0, 0) == MZ_TRUE);
  const auto cleanup = qScopeGuard([&] { mz_zip_writer_end(&zip); });
  for (const auto& [path, data] : entries) {
    CHECK(mz_zip_writer_add_mem(&zip, path.toUtf8().constData(), data.constData(), data.size(), MZ_NO_COMPRESSION) == MZ_TRUE);
  }
  void* raw = nullptr;
  std::size_t size = 0;
  CHECK(mz_zip_writer_finalize_heap_archive(&zip, &raw, &size) == MZ_TRUE);
  const auto release = qScopeGuard([&] { mz_free(raw); });
  return QByteArray(static_cast<const char*>(raw), size);
}

void ui_dealer_supplemental_pack_zip_and_folder() {
  namespace artwork = patchy::ui::dealer_card;
  const QString seed = QStringLiteral("图包/01 豆包 Seedream/C 绒布剪影/旧版/seed-C.png");
  const QString gpt = QStringLiteral("图包/02 GPT/A/openai-A.png");
  QImage image(20, 28, QImage::Format_ARGB32);
  image.fill(qRgba(11, 22, 33, 255));
  QByteArray png;
  QBuffer raster(&png);
  CHECK(raster.open(QIODevice::WriteOnly));
  CHECK(image.save(&raster, "PNG"));
  const std::vector<std::pair<QString, QByteArray>> entries{
      {QStringLiteral("CREDITS.md"), "Artwork credits"},
      {seed, png}, {gpt, png}, {QStringLiteral("图包/02 GPT/A/openai.gif"), "ignored"},
      {QStringLiteral("图包/04 Wrong Claude/A/claude.png"), png},
      {QStringLiteral("图包/16 DeepSeek 与 Claude 合影/deepseek.png"), png},
      {QStringLiteral("图包/17 发牌手与创作台动图/openai.png"), png},
      {QStringLiteral("图包/18 创作台横图/welcome.png"), png},
      {QStringLiteral("图包/打开卡牌总览.html"), "<img src='https://example.invalid/never'>"}};
  const auto zip = synthetic_dealer_zip(entries);
  artwork::CardPack validation(zip);
  CHECK(validation.verify_zip_cards());
  artwork::CardPack packed(zip);
  QTemporaryDir folder;
  CHECK(folder.isValid());
  for (const auto& [path, bytes] : entries) {
    QFile file(QDir(folder.path()).filePath(path));
    CHECK(QDir().mkpath(QFileInfo(file).absolutePath()));
    CHECK(file.open(QIODevice::WriteOnly));
    CHECK(file.write(bytes) == bytes.size());
  }
  artwork::CardPack loose(folder.path());
  artwork::CardPack selected_root(QDir(folder.path()).filePath(QStringLiteral("图包")));
  CHECK(packed.paths_for("seed") == QStringList{seed});
  CHECK((packed.all_paths() == QStringList{seed, gpt}));
  CHECK(loose.all_paths() == packed.all_paths());
  CHECK(packed.candidate_label(seed) == QStringLiteral("C 绒布剪影/旧版/seed-C.png"));
  CHECK(selected_root.candidate_label(seed.section(u'/', 1)) == packed.candidate_label(seed));
  CHECK(loose.paths_for("seed") == packed.paths_for("seed"));
  CHECK(selected_root.paths_for("seed") == QStringList{seed.section(u'/', 1)});
  CHECK(packed.paths_for("openai") == QStringList{gpt});
  CHECK(loose.paths_for("openai") == packed.paths_for("openai"));
  CHECK(packed.paths_for("claude").isEmpty());
  CHECK(packed.paths_for("deepseek").isEmpty());
  CHECK(packed.paths_for(QString()).isEmpty());
  const auto from_zip = packed.preview(seed);
  const auto from_folder = loose.preview(seed);
  CHECK(from_zip.size() == image.size());
  CHECK(!from_folder.isNull());
  CHECK(from_zip.pixel(0, 0) == from_folder.pixel(0, 0));
  CHECK(packed.preview(QStringLiteral("图包/打开卡牌总览.html")).isNull());
  CHECK(packed.preview(QStringLiteral("CREDITS.md")).isNull());

  // Saving a verified library saves exactly its ZIP, not a card or extracted member.
  const auto path = artwork::library_path(folder.path());
  CHECK(!QFileInfo::exists(path));
  CHECK(artwork::save_library(path, zip));
  CHECK(artwork::read_local_payload(path, artwork::max_pack_bytes) == zip);
  CHECK(!QFileInfo::exists(artwork::custom_path(folder.path(), QStringLiteral("seat"))));
}

void ui_dealer_card_theme_menu_filters_and_previews_local_art() {
  using namespace patchy::ui;
  SettingsGroupRestorer studio_settings(QStringLiteral("imageServices"));
  SettingsGroupRestorer account_settings(QStringLiteral("imageAccounts"));
  const auto stored_key = std::make_shared<QString>();
  openai::set_key_store_factory_for_testing([stored_key] { return std::make_unique<MemoryKeyStore>(stored_key); });
  const auto restore_store = qScopeGuard([] { openai::set_key_store_factory_for_testing(nullptr); });
  QTemporaryDir temp;
  CHECK(temp.isValid());
  const auto root = QDir(temp.path()).filePath(to_qstring(std::filesystem::path(patchy::test::kUnicodeDirName)));
  const auto seedPath = QStringLiteral("01 豆包 Seedream/B/替代卡&测试.png");
  const auto gptPath = QStringLiteral("02 GPT/A/Custom.png");
  QImage art(20, 28, QImage::Format_RGB32);
  art.fill(Qt::blue);
  for (const auto& path : {seedPath, gptPath}) {
    const auto full = QDir(root).filePath(path);
    CHECK(QDir().mkpath(QFileInfo(full).absolutePath()));
    CHECK(art.save(full, "PNG"));
  }
  app_settings().setValue("imageServices/dealerCardThemeFolder", root);

  MainWindow window;
  patchy::Document document(72, 54, patchy::PixelFormat::rgba8());
  document.add_pixel_layer("Base", solid_pixels(72, 54, patchy::PixelFormat::rgba8(), Qt::white));
  window.add_document_session(std::move(document), QStringLiteral("Dealer themes"));
  show_window(window);
  OpenAiImagesDialog dock(&window, nullptr, true);
  dock.show();
  dock.show_operation(OpenAiImagesDialog::CreateTab);
  QApplication::processEvents();
  dock.open_dealer();
  auto* board = dock.findChild<QDialog*>("studioDealer");
  CHECK(board && board->isVisible());
  auto* themes = board->findChild<QPushButton*>("dealerCardThemes");
  CHECK(themes && themes->isVisible() && themes->menu());
  CHECK(themes->menu()->findChild<QAction*>("dealerImportCardThemeFolder"));
  CHECK(themes->menu()->findChild<QAction*>("dealerImportCardThemeZip"));
  CHECK(!themes->menu()->findChild<QAction*>("dealerDownloadCardTheme"));
  auto* clear = themes->menu()->findChild<QAction*>("dealerClearCardThemes");
  CHECK(clear);
  QTimer::singleShot(0, board, [] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->reject();
  });
  clear->trigger();
  CHECK(app_settings().value("imageServices/dealerCardThemeFolder").toString()==root);
  const auto sandbox = QDir(root).filePath("private-test");
  const auto back = dealer_card::custom_path(sandbox, "one");
  const auto archive = dealer_card::library_path(sandbox);
  CHECK(dealer_card::save_library(archive,"test"));
  CHECK(dealer_card::save_custom(back,art));
  const auto other = QFileInfo(back).dir().filePath("keep.png");
  CHECK(art.save(other));
  CHECK(dealer_card::clear_imports(sandbox));
  CHECK(!QFileInfo::exists(back) && !QFileInfo::exists(archive));
  CHECK(QFileInfo::exists(other) && QFileInfo::exists(QDir(root).filePath(seedPath)));

  const auto checkCard = [&](const QString& brand, const QString& expected, bool preview) {
    QFrame* card = nullptr;
    for (auto* frame : board->findChildren<QFrame*>("dealerModel")) {
      const auto id = model_brand(frame->property("brandIdentity").toString()).id;
      if (frame->isVisible() && id && QString::fromLatin1(id) == brand) { card = frame; break; }
    }
    CHECK(card);
    auto* cover = card->findChild<QWidget*>("dealerCardBack");
    CHECK(cover && cover->property("juniorAsset").toString()==brand+"-junior.webp");
    bool modelMatched = false;
    bool manualActions = false;
    bool showedPreview = false;
    QTimer::singleShot(0, board, [&] {
      auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
      if (!menu) return;
      auto* faces = menu->findChild<QMenu*>("dealerReplaceCardFace");
      if (faces) {
        faces->popup(menu->mapToGlobal(menu->rect().topRight()));
        const auto local = faces->findChildren<QAction*>("dealerLocalCardCandidate");
        modelMatched = local.size() == 1 && local.front()->data().toString() == expected;
        const auto* restore = faces->findChild<QAction*>("dealerRestoreDefaultCard");
        manualActions = faces->findChild<QAction*>("dealerSeedPurpleDoll") &&
                        faces->findChild<QAction*>("dealerAddCustomCard") &&
                        faces->findChild<QAction*>("dealerChooseLocalArtworkFolder") && restore &&
                        faces->findChild<QMenu*>("dealerJuniorCards") && faces->findChild<QMenu*>("dealerJuniorCards")->actions().size()==10;
        if (preview && modelMatched) {
          faces->hide();
          menu->hide();
          QTimer::singleShot(0, board, [&] {
            if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
              showedPreview = !box->iconPixmap().isNull() && box->text().contains(QStringLiteral("替代卡&测试.png"));
              box->reject();
            }
          });
          local.front()->trigger();
          if (auto* purple = faces->findChild<QAction*>("dealerSeedPurpleDoll")) {
            auto& theme = ThemeManager::instance();
            const auto previous = theme.preference();
            const auto restore = qScopeGuard([&] { theme.set_preference(previous, false); });
            for (const auto scheme : {ColorSchemePreference::Light, ColorSchemePreference::Dark}) {
              theme.set_preference(scheme, false);
              bool rendered = false;
              QTimer::singleShot(0, board, [&] {
                if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                  rendered = !box->iconPixmap().isNull() && box->text().contains(purple->text().chopped(1));
                  save_widget_artifact(scheme == ColorSchemePreference::Light ? "purple_light" : "purple_dark", *box);
                  box->reject();
                }
              });
              purple->trigger();
              showedPreview = showedPreview && rendered;
            }
          }
        }
        faces->close();
      }
      menu->close();
    });
    card->customContextMenuRequested(card->rect().center());
    CHECK(modelMatched && manualActions && (!preview || showedPreview));
    auto* title = card->findChild<QLabel*>("dealerDisplayName");
    CHECK(title);
    const auto original = title->text();
    const auto seatId = card->property("dealerSeatId");
    for (auto alias : {QStringLiteral("工作室 8"), QString()}) {
      bool opened = false;
      QTimer::singleShot(0, board, [&] {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!menu) return;
        auto* rename = menu->findChild<QAction*>("dealerRenameCard");
        menu->close();
        if (!rename) return;
        QTimer::singleShot(0, board, [&] {
          if (auto* editor = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
            editor->setTextValue(alias);
            opened = true;
            editor->accept();
          }
        });
        rename->trigger();
      });
      card->customContextMenuRequested(card->rect().center());
      CHECK(opened && title->text() == (alias.isEmpty() ? original : alias));
      CHECK(card->property("dealerSeatId") == seatId);
    }
  };
  checkCard(QStringLiteral("seed"), seedPath, true);
  checkCard(QStringLiteral("openai"), gptPath, false);
  if (const auto output=qEnvironmentVariable("PATCHY_CARD_QA"); !output.isEmpty()) {
    board->resize(1460, 1080);
    auto& theme = ThemeManager::instance();
    const auto previous = theme.preference();
    const auto restore = qScopeGuard([&]{theme.set_preference(previous,false);});
    for (auto scheme : {ColorSchemePreference::Light,ColorSchemePreference::Dark}) {
      theme.set_preference(scheme,false);
      QApplication::processEvents();
      for (auto* frame : board->findChildren<QFrame*>("dealerModel")) {
        if (!frame->isVisible()) continue;
        if (auto* back = frame->findChild<QWidget*>("dealerCardBack")) back->hide();
      }
      CHECK(board->grab().save(output+(scheme==ColorSchemePreference::Light?"/light.png":"/dark.png")));
    }
  }
  board->close();
}

void ui_dealer_refreshes_live_board_after_compatible_account_save() {
  using namespace patchy::ui;
  SettingsGroupRestorer services(QStringLiteral("imageServices"));
  SettingsGroupRestorer profiles(QStringLiteral("imageAccounts"));
  SettingsGroupRestorer studio(QStringLiteral("studio"));
  const auto stored = std::make_shared<QString>(QStringLiteral("fixture-existing-key"));
  openai::set_key_store_factory_for_testing([stored] { return std::make_unique<MemoryKeyStore>(stored); });
  const auto restore_store = qScopeGuard([] { openai::set_key_store_factory_for_testing(nullptr); });

  MainWindow window;
  patchy::Document document(72, 54, patchy::PixelFormat::rgba8());
  document.add_pixel_layer("Base", solid_pixels(72, 54, patchy::PixelFormat::rgba8(), Qt::white));
  window.add_document_session(std::move(document), QStringLiteral("Dealer live accounts"));
  show_window(window);
  OpenAiImagesDialog dock(&window, nullptr, true);
  OpenAiImagesDialog donor(nullptr, nullptr, true);
  donor.set_account_page_only(true);
  QObject::connect(&donor, &OpenAiImagesDialog::account_configuration_saved, &dock, [&] {
    dock.sync_saved_accounts_from(donor);
  });

  dock.show();
  dock.show_operation(OpenAiImagesDialog::CreateTab);
  CHECK(dock.findChild<QPushButton*>("imageDispatchModels") == nullptr);
  auto* receiver = dock.findChild<QComboBox*>("imageServiceProvider");
  auto* preset = donor.findChild<QAction*>("imageAccountPreset2");
  auto* save = donor.findChild<QPushButton*>("apiAccountSave");
  auto* endpoint = donor.findChild<QLineEdit*>("imageServiceBaseUrl");
  auto* model = donor.findChild<QLineEdit*>("imageServiceModel");
  auto* key = donor.findChild<QLineEdit*>("openAiImagesKeyEdit");
  CHECK(receiver && preset && save && endpoint && model && key);
  if (!receiver || !preset || !save || !endpoint || !model || !key) return;
  dock.open_dealer();
  QPointer<QDialog> board = dock.findChild<QDialog*>("studioDealer");
  CHECK(board && board->isVisible());
  if (!board) return;
  auto* prompt = board->findChild<QPlainTextEdit*>("dealerPrompt");
  QList<QFrame*> seated;
  for (auto* card : board->findChildren<QFrame*>("dealerModel")) if (card->isVisible()) seated.append(card);
  CHECK(prompt && seated.size() >= 2);
  if (!prompt || seated.size() < 2) return;
  prompt->setPlainText(QStringLiteral("Keep this shared prompt"));
  auto* keep = seated[0];
  auto* replace = seated[1];
  const auto replacedId = replace->property("dealerSeatId").toString();
  auto* results = keep->findChild<QListWidget*>("dealerModelPreviews");
  auto* variant = keep->findChild<QPushButton*>("dealerVersion");
  CHECK(results && variant);
  if (!results || !variant) return;
  results->addItem(QStringLiteral("Local result fixture"));
  const auto oldVariant = variant->text();
  const int oldCount = receiver->count();
  const int oldSelection = receiver->currentIndex();

  const QString modelId = QStringLiteral("local-supplier/Exact-Image-v2");
  preset->trigger();
  endpoint->selectAll();
  endpoint->insert(QStringLiteral("http://127.0.0.1:9/v1"));
  model->selectAll();
  model->insert(modelId);
  key->insert(QStringLiteral("fixture-compatible-key"));
  save->click();
  CHECK(receiver->count() == oldCount + 1 && receiver->currentIndex() == oldSelection);
  const auto accountId = receiver->itemData(receiver->count() - 1).toString();
  CHECK(!accountId.isEmpty());
  const auto accountPath = QStringLiteral("imageAccounts/") + accountId + '/';
  const auto seatId = accountPath + modelId;

  // The same board stays live. Inspect its actual right-click submenu and select
  // the model without submitting a request or loading a system credential.
  bool offered = false;
  QTimer::singleShot(0, board.data(), [&] {
    auto* candidates = board->findChild<QMenu*>("dealerReplaceModel");
    auto* menu = candidates ? candidates->parentWidget() : QApplication::activePopupWidget();
    if (candidates) {
      for (auto* candidate : candidates->actions()) {
        if (candidate->data().toString() != seatId) continue;
        offered = true;
        candidate->trigger();
        break;
      }
    }
    if (menu) menu->close();
  });
  replace->customContextMenuRequested(replace->rect().center());
  CHECK(offered);
  // Distinguish the action updating the deck from the widget becoming visible.
  const auto savedSeats = app_settings().value("imageServices/dealerSeatOrder").toStringList();
  CHECK(savedSeats.contains(seatId) && !savedSeats.contains(replacedId));
  QFrame* added = nullptr;
  for (auto* card : board->findChildren<QFrame*>("dealerModel"))
    if (card->property("dealerSeatId").toString() == seatId) added = card;
  CHECK(added);
  if (!added) return;
  CHECK(!replace->isVisible());
  CHECK(added->isVisible());
  int brands = 0;
  QTimer::singleShot(0, board.data(), [&] {
    auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
    if (!menu) return;
    if (auto* faces = menu->findChild<QMenu*>("dealerReplaceCardFace")) {
      faces->popup(menu->mapToGlobal(menu->rect().topRight()));
      brands = faces->findChildren<QAction*>("dealerBrandDefault").size();
      faces->close();
    }
    menu->close();
  });
  added->customContextMenuRequested(added->rect().center());
  CHECK(brands == 8 && added->property("dealerSeatId").toString() == seatId);
  QCheckBox* configured = nullptr;
  for (auto* check : added->findChildren<QCheckBox*>())
    if (check->accessibleName() == modelId) { configured = check; break; }
  CHECK(configured && configured->isEnabled());
  CHECK(keep->isVisible() && results->count() == 1 && variant->text() == oldVariant);
  CHECK(prompt->toPlainText() == QStringLiteral("Keep this shared prompt"));
  board->hide();
  // Another editor can update the endpoint before the in-memory key is synced.
  // The old key must not make that changed destination ready to submit.
  app_settings().setValue(accountPath + "url", QStringLiteral("http://127.0.0.1:10/v1"));
  dock.open_dealer();
  CHECK(board && board->isVisible() && dock.findChild<QDialog*>("studioDealer") == board.data());
  if (board) {
    CHECK(prompt->toPlainText() == QStringLiteral("Keep this shared prompt"));
    CHECK(configured && !configured->isEnabled());
  }
}

void ui_dealer_small_avatars_use_model_ids_and_preserve_account_override() {
  using namespace patchy::ui;
  for (const auto* brand : {"openai", "seed", "grok", "claude", "deepseek", "mimo", "qwen", "hunyuan", "gemini",
                            "kimi", "glm", "minimax", "flux", "baidu", "relay"}) {
    const auto id = QString::fromLatin1(brand);
    CHECK(model_avatar_filename(id) == id + QStringLiteral(".webp"));
    CHECK(model_icon_filename(id) == QStringLiteral("icon-") + id + QStringLiteral(".png"));
    CHECK(model_app_icon_filename(id) == QStringLiteral("appicon-") + id + QStringLiteral(".png"));
    CHECK(!model_portrait(id).pixmap(32, 32).isNull());
    if (id != "relay" && model_artwork_directory().exists()) {
      const auto art = load_model_artwork(model_avatar_filename(id));
      CHECK(!art.isNull());
      const auto portrait = model_portrait(id).pixmap(96,96).toImage();
      QPixmap expected(96,96);
      expected.fill(Qt::transparent);
      QPainter paint(&expected);
      paint.setRenderHint(QPainter::SmoothPixmapTransform);
      paint.drawPixmap(expected.rect(), art);
      paint.end();
      CHECK(portrait.copy(32,32,32,32) == expected.toImage().copy(32,32,32,32));
    }
  }
  CHECK(model_avatar_filename(QStringLiteral("unknown model")).isEmpty());
  CHECK(model_icon_filename(QStringLiteral("unknown model")).isEmpty());
  SettingsGroupRestorer settings(QStringLiteral("dealerAvatarTest"));
  OpenAiImagesDialog::GenerationAccount account{QStringLiteral("dealerAvatarTest/"), QStringLiteral("My account"),
      QStringLiteral("gpt-image-1"), {}, {}, openai::Provider::OpenAI};
  CHECK(model_avatar_filename(account.artwork_identity()) == QStringLiteral("openai.webp"));
  app_settings().setValue(account.id + "portraitOverride", QStringLiteral("gemini"));
  CHECK(model_avatar_filename(account.artwork_identity()) == QStringLiteral("gemini.webp"));
  CHECK(model_icon_filename(account.artwork_identity()) == QStringLiteral("icon-gemini.png"));
  CHECK(app_settings().value(account.id + "portraitOverride").toString() == QStringLiteral("gemini"));
}

// A3 regression: closing a reference/result zoom preview must never close the
// docked dealer board. The board reimplements done() to hide its QDockWidget,
// so a stray Esc routed to the dealer (instead of the preview) used to drop
// the user back to the editor. The preview now owns keyboard focus while open
// and the dealer forwards Esc to it; done() also refuses to hide the dock
// while a preview is alive.
void ui_dealer_preview_close_keeps_docked_board_open() {
  using namespace patchy::ui;
  patchy::ui::MainWindow window;
  window.show();
  auto* dock = new QDockWidget(QStringLiteral("Dealer"), &window);
  dock->setObjectName(QStringLiteral("dealerPreviewRegressionDock"));
  auto* dealer = new OpenAiImagesDialog(&window, dock, true);
  dock->setWidget(dealer);
  window.addDockWidget(Qt::RightDockWidgetArea, dock);
  dock->show();
  dealer->show();
  QApplication::processEvents();
  CHECK(dock->isVisible());
  if (!dock->isVisible()) return;

  dealer->add_reference_for_testing(half_transparent_image(), QStringLiteral("Preview Me"));
  CHECK(dealer->reference_count() == 1);
  auto* refs = dealer->findChild<QListWidget*>(QStringLiteral("openAiImagesReferenceList"));
  CHECK(refs != nullptr && refs->count() == 1);
  if (!refs || refs->count() < 1) return;

  // Click the thumbnail: opens the zoom preview (show_reference_preview).
  const QRect item_rect = refs->visualItemRect(refs->item(0));
  QTest::mouseClick(refs->viewport(), Qt::LeftButton, {}, item_rect.center());
  QApplication::processEvents();
  auto* preview = dealer->findChild<QDialog*>(QStringLiteral("referencePreview"));
  if (!preview) preview = window.findChild<QDialog*>(QStringLiteral("referencePreview"));
  CHECK(preview != nullptr && preview->isVisible());
  if (!preview || !preview->isVisible()) return;

  // While the preview is alive, even a direct done() must not hide the dock.
  dealer->done(QDialog::Rejected);
  QApplication::processEvents();
  CHECK(dock->isVisible());

  // Esc delivered to the dealer must go to the preview, not reject the board.
  // The preview closes itself on Esc (WA_DeleteOnClose), so track it with a
  // QPointer and only close it here if it somehow survived.
  QPointer<QDialog> live_preview = preview;
  QTest::keyClick(dealer, Qt::Key_Escape);
  QApplication::processEvents();
  CHECK(dock->isVisible());
  CHECK(!dealer->isHidden());
  if (live_preview && live_preview->isVisible()) live_preview->close();
  QApplication::processEvents();
}

void ui_dealer_paste_routes_into_open_board_references() {
  using namespace patchy::ui;
  patchy::ui::MainWindow window;
  window.resize(1100, 750);
  window.show();
  {
    patchy::Document document(72, 54, patchy::PixelFormat::rgba8());
    document.add_pixel_layer("Base", solid_pixels(72, 54, patchy::PixelFormat::rgba8(), Qt::white));
    window.add_document_session(std::move(document), QStringLiteral("Dealer paste"));
  }
  OpenAiImagesDialog dealer(&window, nullptr, true);
  dealer.show();
  dealer.show_operation(OpenAiImagesDialog::CreateTab);
  QApplication::processEvents();

  // With the board closed, a dealer paste must decline so the canvas handles it.
  CHECK(!dealer.dealer_board_open());
  auto* clipboard = QApplication::clipboard();
  clipboard->clear();
  clipboard->setImage(half_transparent_image());
  QApplication::processEvents();
  CHECK(!dealer.paste_into_open_dealer_board());
  CHECK(dealer.reference_count() == 0);

  // Open the Poker Dealer board.
  dealer.open_dealer();
  QApplication::processEvents();
  auto* board = dealer.findChild<QDialog*>(QStringLiteral("studioDealer"));
  CHECK(board != nullptr && board->isVisible());
  if (!board) return;
  CHECK(dealer.dealer_board_open());

  // The paste button must be enabled with a copied image even though Patchy's
  // own clipboard write blocked QClipboard::dataChanged: showing/focusing the
  // board refreshes it.
  auto* paste = board->findChild<QPushButton*>(QStringLiteral("dealerPasteReference"));
  CHECK(paste != nullptr);
  board->show();
  QApplication::processEvents();
  CHECK(paste->isEnabled());

  // Routing a paste while the board is open adds a reference, not a canvas layer.
  CHECK(dealer.paste_into_open_dealer_board());
  CHECK(dealer.reference_count() == 1);

  // Closing the board restores canvas-paste behaviour.
  board->close();
  QApplication::processEvents();
  CHECK(!dealer.dealer_board_open());
  CHECK(!dealer.paste_into_open_dealer_board());
  CHECK(dealer.reference_count() == 1);
}

void ui_dealer_supplemental_pack_rejects_unsafe_zip() {
  namespace artwork = patchy::ui::dealer_card;
  const auto throws_on_scan = [](const QByteArray& bytes) {
    try {
      artwork::CardPack pack(bytes);
    } catch (const std::runtime_error&) {
      return true;
    }
    return false;
  };
  const auto safe = synthetic_dealer_zip({{QStringLiteral("root/aa/ignored.html"), "ignored"}});
  auto traversal = safe;
  traversal.replace("/aa/", "/../");
  CHECK(throws_on_scan(traversal));
  auto embedded_nul = safe;
  embedded_nul.replace("/aa/", QByteArray("/a\0/", 4));
  CHECK(throws_on_scan(embedded_nul));
  auto invalid_utf8 = safe;
  invalid_utf8.replace("/aa/", QByteArray("/a\xff/", 4));
  CHECK(throws_on_scan(invalid_utf8));
  CHECK(throws_on_scan(synthetic_dealer_zip({{QString(1025, u'a'), "x"}})));
  std::vector<std::pair<QString, QByteArray>> too_many;
  for (std::size_t i = 0; i <= artwork::max_pack_entries; ++i)
    too_many.emplace_back(QString::number(static_cast<qulonglong>(i)) + QStringLiteral(".html"), "x");
  CHECK(throws_on_scan(synthetic_dealer_zip(too_many)));

  const auto member = QStringLiteral("01 豆包 Seedream/C/oversized.png");
  artwork::CardPack oversized(synthetic_dealer_zip({{member, QByteArray(artwork::max_bytes + 1, 'x')}}));
  CHECK(oversized.paths_for("seed") == QStringList{member});
  CHECK(oversized.preview(member).isNull());

  auto corrupt = synthetic_dealer_zip({{QStringLiteral("01 豆包 Seedream/C/bad.bmp"), "BM-unique-payload"}});
  corrupt.replace("BM-unique-payload", "BM-broken-payload");
  artwork::CardPack damaged(corrupt);
  bool rejected = false;
  try {
    rejected = !damaged.verify_zip_cards();
  } catch (const std::runtime_error&) {
    rejected = true;
  }
  CHECK(rejected);
}

void ui_dealer_supplemental_assets_github_redirect() {
  namespace artwork = patchy::ui::dealer_card;
  const auto from = artwork::download_url(QStringLiteral("https://github.com/owner/repo/releases/download/v1/cards.zip"));
  const auto target = artwork::download_url(QStringLiteral(
      "https://release-assets.githubusercontent.com/github-production-release-asset/123/ab12-cd34?sig=asset"));
  CHECK(!target.isEmpty());
  CHECK(artwork::github_asset_redirect(from, target, 0) == target);
  CHECK(artwork::github_asset_redirect(from, target, 1).isEmpty());
  CHECK(artwork::github_asset_redirect(QUrl("https://example.com/owner/repo/releases/download/v1/cards.zip"), target, 0).isEmpty());
  CHECK(artwork::github_asset_redirect(QUrl("https://github.com/owner/repo/archive/v1.zip"), target, 0).isEmpty());
  for (const auto& rejected : {"http://release-assets.githubusercontent.com/github-production-release-asset/123/abcd",
                               "https://release-assets.githubusercontent.com.evil.test/github-production-release-asset/123/abcd",
                               "https://release-assets.githubusercontent.com:8443/github-production-release-asset/123/abcd",
                               "https://user@release-assets.githubusercontent.com/github-production-release-asset/123/abcd",
                               "https://release-assets.githubusercontent.com/github-production-release-asset/123/abcd#fragment",
                               "https://release-assets.githubusercontent.com/other/path", "/github-production-release-asset/123/abcd"}) {
    CHECK(artwork::github_asset_redirect(from, QUrl(QString::fromLatin1(rejected)), 0).isEmpty());
  }
}

}  // namespace

std::vector<patchy::test::TestCase> openai_images_tests() {
  using namespace patchy::test::assistant_composer;
  return {
      {"ui_canvas_assistant_composer_wraps_coalesces_and_shrinks", wraps_coalesces_and_shrinks},
      {"ui_canvas_assistant_composer_long_paste_stays_editable_in_a_short_canvas",
       long_paste_stays_editable_in_a_short_canvas},
      {"ui_canvas_assistant_composer_ime_newline_and_send_keep_the_draft", ime_newline_and_send_keep_the_draft},
      {"ui_openai_request_size_follows_the_canvas_within_api_limits",
       ui_openai_request_size_follows_the_canvas_within_api_limits},
      {"ui_openai_request_bodies_send_references_without_a_mask", ui_openai_request_bodies_send_references_without_a_mask},
      {"ui_openai_responses_keep_alpha_usage_and_errors", ui_openai_responses_keep_alpha_usage_and_errors},
      {"ui_openai_reference_files_open_from_unicode_paths", ui_openai_reference_files_open_from_unicode_paths},
      {"ui_station_prompt_library", ui_station_prompt_library},
      {"ui_dealer_crop_uploads",ui_dealer_crop_uploads},
      {"ui_openai_plan_presets",ui_openai_plan_presets},
      {"ui_openai_quick_model_switch",ui_openai_quick_model_switch},
      {"ui_openai_single_currency_reference_cost", ui_openai_single_currency_reference_cost},
      {"ui_dealer_supplemental_pack_zip_and_folder", ui_dealer_supplemental_pack_zip_and_folder},
      {"ui_dealer_card_theme_menu_filters_and_previews_local_art", ui_dealer_card_theme_menu_filters_and_previews_local_art},
      {"ui_dealer_refreshes_live_board_after_compatible_account_save", ui_dealer_refreshes_live_board_after_compatible_account_save},
      {"ui_dealer_small_avatars_use_model_ids_and_preserve_account_override", ui_dealer_small_avatars_use_model_ids_and_preserve_account_override},
      {"ui_dealer_supplemental_pack_rejects_unsafe_zip", ui_dealer_supplemental_pack_rejects_unsafe_zip},
      {"ui_dealer_supplemental_assets_github_redirect", ui_dealer_supplemental_assets_github_redirect},
      {"ui_dealer_preview_close_keeps_docked_board_open", ui_dealer_preview_close_keeps_docked_board_open},
      {"ui_dealer_paste_routes_into_open_board_references", ui_dealer_paste_routes_into_open_board_references},
      {"ui_ai_first_submission_timestamp", ui_ai_first_submission_timestamp},
      {"ui_status_message_is_plain_text", ui_status_message_is_plain_text},
      {"ui_compare_reopened_psd", ui_compare_reopened_psd},
      {"ui_canvas_compare_and_pin_clipboard", ui_canvas_compare_and_pin_clipboard},
      {"ui_layer_png_alignment", ui_layer_png_alignment},
      {"ui_studio_reference_drop",ui_studio_reference_drop},
      {"ui_studio_picker_preview", ui_studio_picker_preview},
      {"ui_ai_panel_scope_preview", ui_ai_panel_scope_preview},
      {"ui_ai_expansion_and_remembered_key", ui_ai_expansion_and_remembered_key},
      {"ui_panel_sliders_follow_every_builtin_theme", ui_panel_sliders_follow_every_builtin_theme},
      {"ui_openai_images_dialog_adds_generated_layers", ui_openai_images_dialog_adds_generated_layers},
      {"ui_openai_key_storage_note_names_the_platform_store", ui_openai_key_storage_note_names_the_platform_store},
      {"ui_openai_masked_edit_images_follow_the_selection", ui_openai_masked_edit_images_follow_the_selection},
      {"ui_openai_describe_request_and_reply", ui_openai_describe_request_and_reply},
      {"ui_openai_file_key_store_keeps_the_key_owner_only", ui_openai_file_key_store_keeps_the_key_owner_only},
      {"ui_openai_expand_frame_marks_only_the_new_area", ui_openai_expand_frame_marks_only_the_new_area},
      {"ui_openai_gif_requests_and_frames", ui_openai_gif_requests_and_frames},
      {"ui_openai_seam_helpers_dilate_feather_and_match_tone", ui_openai_seam_helpers_dilate_feather_and_match_tone},
      {"ui_openai_deep_blend", ui_openai_deep_blend},
      {"ui_openai_deep_blend_in_dialog", ui_openai_deep_blend_in_dialog},
  };
}
