#pragma once
// Plugins > OpenAI Image Tools (docs/openai-images.md): a non-modal dialog that sends the user's
// prompt, and optional reference images, to OpenAI's Images API with the user's own API key
// and adds each returned image to the document as a new pixel layer.
#include "ui/openai_images.hpp"
#include "ui/canvas_types.hpp"

#include <QDialog>
#include <QSet>
#include <QElapsedTimer>
#include <QMargins>
#include <QHash>
#include <QIcon>
#include <QPointer>
#include <QWidget>

#include <functional>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLayout;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QButtonGroup;
class QMimeData;
class QAction;
class QSlider;
class QSpinBox;
class QTabWidget;
class QTimer;

namespace patchy::ui {
class MainWindow;

// Expand's frame: a thumbnail of the image inside the grown canvas. Dragging an edge or a
// corner outward adds pixels on that side; the frame never goes inside the image (Expand
// only grows the canvas). The four pixel fields and this view stay in step.
class OpenAiExpandFrameView final : public QWidget {
 public:
  explicit OpenAiExpandFrameView(QWidget* parent);
  void set_image(const QImage& thumbnail, QSize canvas);
  void set_margins(QMargins margins);
  [[nodiscard]] QMargins margins() const { return margins_; }
  // Called with the new margins while a drag changes them.
  void set_on_margins_changed(std::function<void(QMargins)> callback) { on_changed_ = std::move(callback); }
  // The frame's rectangle in widget coordinates (tests drag its edges).
  [[nodiscard]] QRectF frame_rect() const;

 protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;
  void leaveEvent(QEvent* event) override;

 private:
  enum Edge { None = 0, Left = 1, Top = 2, Right = 4, Bottom = 8 };
  [[nodiscard]] double layout_scale() const;
  [[nodiscard]] int edges_at(QPointF position) const;
  void update_cursor(int edges);

  QImage thumbnail_;
  QSize canvas_;
  QMargins margins_;
  std::function<void(QMargins)> on_changed_;
  int drag_edges_{None};
  QPointF drag_start_;
  QMargins drag_start_margins_;
  double drag_scale_{1.0};
};

class OpenAiImagesDialog final : public QDialog {
  friend class StudioActionTest;
  friend class DealerCostTest;
  Q_OBJECT
 public:
  // The operation tabs, in order.
  enum Tab { RemoveTab = 0, EditTab = 1, CreateTab = 2, ExpandTab = 3, AnimateTab = 4, DescribeTab = 5, ConfigTab = 6 };
  // `window` may be null (the offscreen dialog sweep): the reference buttons and results
  // then have nowhere to go.
  explicit OpenAiImagesDialog(MainWindow* window, QWidget* parent = nullptr, bool docked = false);
  void show_operation(Tab tab, bool focus_prompt = true);
  [[nodiscard]] int operation() const;
  void set_account_page_only(bool enabled);

 Q_SIGNALS:
  void account_verification_changed();
  void account_configuration_saved();
  void account_catalog_changed();
  void dealer_panel_selection_requested();

 public:
  struct GenerationAccount {
    QString id, name, model, key;
    QUrl endpoint;
    openai::Provider provider;
    bool custom_gateway() const;
    QString artwork_identity() const;
  };
  [[nodiscard]] QList<GenerationAccount> generation_accounts() const;
  void sync_saved_accounts_from(const OpenAiImagesDialog& source);

  bool stage_assistant_request(Tab tab, const QString& prompt, const QList<QImage>& references, bool dealer);
  bool wants_selection_preview() const;
  void set_selection_preview(const QImage& image, QSize bounds = {});
  int selection_expansion() const;
  int reference_scope() const;
  void selected_result_changed(std::int64_t session_id, std::uint64_t layer_id, int index, std::uint64_t revision);
  ~OpenAiImagesDialog() override;

  void done(int result) override;

 protected:
  // Claims the Paste keys from Patchy's application-wide hotkeys while this dialog is active
  // and the focus is not in a text field, so Ctrl+V adds a reference instead of pasting into
  // the document.
  bool eventFilter(QObject* watched, QEvent* event) override;
  void changeEvent(QEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;

 public:

  // Tests.
  [[nodiscard]] openai::Client& client() { return *client_; }
  [[nodiscard]] int reference_count() const;
  // The Variations choice: images per request.
  [[nodiscard]] int image_count() const;
  void add_reference_for_testing(const QImage& image, const QString& label);
  // Adds the clipboard's image (or its copied image files) as references. False when it
  // holds none. Paste and Ctrl+V outside the text fields call it.
  bool paste_references_from_clipboard();
  // True while the Poker Dealer board is open and visible. MainWindow asks this
  // before a canvas paste: while the board is up, an image paste belongs in its
  // shared reference area instead of on the canvas.
  void open_dealer();
  [[nodiscard]] bool dealer_board_open() const;
  // Routes a clipboard image into the open dealer board's references. Returns
  // false (so the caller falls through to the canvas) when the board is closed
  // or the clipboard holds no image/reference files.
  bool paste_into_open_dealer_board();
  // The platform's note on where a remembered key is kept (the info mark beside Remember).
  [[nodiscard]] static QString key_storage_note();
  [[nodiscard]] bool busy() const;
  // The Results row: how many variations it holds (0 without a current result) and which one
  // the result layer shows; show_variation swaps another in (tests click its buttons too).
  [[nodiscard]] int result_count() const;
  [[nodiscard]] int shown_variation() const;
  bool show_variation(int index);

 private:
  bool docked_;
  std::function<void()> retranslate_panel_;
  bool key_storage_failed_{};
  struct DealerHistory {
    QSize size;
    QList<SelectionSnapshot> masks;
    int index = -1;
  };
  QHash<qint64, DealerHistory> dealer_history_;
  QSize selection_preview_bounds_;
  QImage selection_zoom_image_;
  void build_ui();
  void report_key_storage_failure();
  void load_settings();
  void save_settings() const;
  // The key in the field, remembered in (or cleared from) the system store as the
  // checkbox says. Empty with a status message when there is none.
  [[nodiscard]] QString take_api_key(bool listing = false);
  void check_key();
  void generate();
  struct DispatchLane;
  void start_request(DispatchLane* lane = nullptr);  // the current tab's request, after the click's feedback
  [[nodiscard]] QString busy_button_text() const;
  bool high_detail() const;
  enum class Currency : unsigned char { Usd, Cny, Eur };
  static QString format_charge(Currency currency, double low, double high);
  struct DispatchLane {
    QObject owner;
    openai::Client client{&owner};
    QString model;
    int count{1};
    int scope{-1};
    int expansion{1};
    QElapsedTimer elapsed;
    qint64 finished_ms{};
    double cost_low{-1}, cost_high{-1};
    Currency currency{Currency::Usd};
    bool estimated{};
    QSize request_size;
    bool finished{};
    QString status;
    QLabel* progress{};
    QPushButton* cancel_button{};
    QPushButton* preview_cancel{};
    QListWidget* previews{};
    std::int64_t result_session{-1};
    std::uint64_t result_layer{};
  };
  QDialog* dispatch_results_{};

  std::vector<std::unique_ptr<DispatchLane>> lanes_;
  bool dispatching_{};
  QLabel* dispatch_status_{};
  QString latest_status_;
  void dispatch_models();
  void update_dispatch();
  void cancel_lane(DispatchLane& lane);
  static QString submission_status(const openai::Client& client, const QString& fallback);
  void send_image_request(DispatchLane*, const openai::GenerateRequest&,
                          std::function<void(openai::GenerateResult)>, std::function<void(QString)>);
  void generate_masked(bool remove, DispatchLane* lane = nullptr);
  // The last request also retains its input images for live blend adjustments.
  struct ResultSet {
    openai::ResultTreatment treatment;
    std::int64_t session_id{-1};
    std::uint64_t layer_id{0};
    std::uint64_t revision{0};
    std::vector<QImage> images;                     // as the API returned them (prepared per kind)
    std::function<QImage(const QImage&)> prepare;   // to the pixels the layer gets
    bool embedded{false};
    QImage active_base;
    QPoint patch_offset;
    bool into_active_layer{false};
    QRect region;                                   // the active layer write's region
    int shown{0};
    // Edit and Remove: the selection over the region and the seam band, for Edge blend.
    QImage selection;
    int band{0};
    bool selection_only{false};
    bool edge_adjustable{false};
    bool whole_image{false};
    bool expand_adjustable{false};  // Expand: the Blend slider re-prepares the pixels
  };
  struct SelectionAttempt {
    std::optional<ResultSet> placed;
    QObject owner;
    openai::Client client{&owner};
    QString prompt, status;
    QElapsedTimer elapsed;
    std::optional<openai::GenerateResult> pending;
    std::vector<QImage> images;
    bool running{true};
  };
  SelectionAttempt* placing_attempt_{};
  struct SelectionGroup {
    int number{1};  // Display only. Recall and cancellation use the global id.
    QString providerLabel;
    int id{};
    std::int64_t session{};
    QRect bounds;
    SelectionSnapshot snapshot;
    int expansion{1};
    QImage original_preview;
    std::vector<LayerId> output_layers;
    QIcon thumbnail;
    openai::Provider provider{};
    QUrl endpoint;
    QString key;
    bool remove{}, whole{};
    openai::GenerateRequest request;
    std::function<void(openai::GenerateResult, const QString&, bool)> apply;
    std::vector<std::unique_ptr<SelectionAttempt>> attempts;
  };
  std::vector<std::unique_ptr<SelectionGroup>> selections_;
  int next_selection_{1};
  QPushButton* selection_history_{};
  QWidget* wait_bar_{};
  QLabel* wait_label_{};
  QPointer<QLabel> layer_progress_;
  void stop_latest_selection();
  QPointer<QWidget> history_dialog_;
  std::int64_t history_session_{-1};
  // The reference/result zoom popup. Tracked so a preview close can never
  // bubble a reject/done back into this dialog and hide the dealer dock.
  QPointer<QDialog> preview_dialog_;
  // Creates a QDialog parented to the neutral main window (never `this`), so
  // closing it cannot chain into OpenAiImagesDialog::done(). Installs a
  // WindowShortcut Space->close and centralizes the popup lifecycle.
  QDialog* make_preview_popup(QWidget* popup_parent, const QString& object_name);
  void open_selection_history();
  void remove_selection_group(int id);
  int recalled_group_{};
  void refresh_selection_tasks();
  void send_selection(SelectionGroup&, QString);
 signals:
  void selection_history_changed();
 private:
  void generate_expand();
  void generate_animation();
  void generate_description();
  // Describe: the image the chosen source gives now (null with `error` when there is none),
  // and the preview of it on the tab.
  [[nodiscard]] QImage describe_source_image(QString* error) const;
  void refresh_describe_preview();
  void update_expand_readout();
  bool embed_results(const ResultSet& results);
  void present_results(ResultSet results);
  void clear_results();
  void report_added(int added, std::int64_t tokens, const QString& partialError, int count);
  // Edge blend: the slider's amount (0 to 1), and its application to the current result.
  [[nodiscard]] double edge_amount() const;
  void apply_edge_blend();
  [[nodiscard]] double expand_blend_amount() const;
  void apply_expand_blend();
  void update_action_button();
  void cancel_request();
  void set_busy(bool busy, const QString& message = {}, const QString& button_text = {});
  void advance_spinner();
  void show_error(const QString& message, const openai::ErrorHelp& help);
  void show_status(const QString& message, bool error = false);
  void add_reference(const QImage& image, const QString& label);
  // References from dropped or pasted data: image files (in order) or image data. False when
  // it holds neither.
  bool add_references_from_mime(const QMimeData* mime);
  // "1. Label", "2. Label"...: the numbers the prompt uses, in the order the request sends them.
  void number_references();
  void fit_tabs_to_current_page();
  void fit_height_to_current_tab();
  // What the first reference is numbered on the current tab: 2 when the picture being edited
  // (Edit) or the starting image (Animate) goes first, else 1.
  [[nodiscard]] int first_reference_number() const;
  [[nodiscard]] std::vector<QImage> reference_images(int max) const;
  void remove_reference(int row);
  void show_reference_preview(int row, QWidget* owner = nullptr);
  void add_reference_from_layer();
  void add_reference_from_visible();
  void add_reference_from_file();
  void update_reference_buttons();
  void paste_or_report();
  void select_available_models(const QStringList& available);
  [[nodiscard]] openai::GenerateRequest build_request(bool* fit_to_canvas) const;

  QPointer<MainWindow> window_;
  std::unique_ptr<openai::Client> client_;
  std::unique_ptr<openai::KeyStore> key_store_;
  QString stored_key_;
  std::int64_t target_session_id_{-1};
  QElapsedTimer elapsed_;
  QElapsedTimer task_timer_;
  QDateTime selection_submitted_at_;
  enum class TaskOutcome { Completed, Partial, Failed, Stopped };
  bool task_sent_{false};
  int task_operation_{0};
  int task_requested_{0};
  QString task_model_;
  openai::Provider task_provider_{openai::Provider::OpenAI};
  int task_input_images_{0};
  QString task_cost_;
  double task_cost_low_{-1}, task_cost_high_{-1};
  Currency task_currency_{Currency::Usd};
  bool task_estimated_{};
  void remember_image_cost(const openai::GenerateResult& result);
  QString task_quality_;
  QString task_dimensions_;
  QSize task_returned_;
  void remember_request(const openai::GenerateRequest& request);
  void finish_task(TaskOutcome outcome, int completed = 0);
  void refresh_last_task();
  QLabel* last_task_label_{nullptr};
  QLabel* selection_caption_{nullptr};
  QWidget* selection_row_{};
  QButtonGroup* expansion_group_{};
  QButtonGroup* reference_ranges_{};
  QLabel* expansion_hint_{};
  QLabel* selection_preview_{nullptr};

  QComboBox* provider_combo_{nullptr};
  QLineEdit* endpoint_edit_{nullptr};
  QLineEdit* service_model_{nullptr};
  QHash<int,QString> service_keys_;
  QHash<int,QUrl> service_key_urls_;
  QLayout* account_strip_layout_{};
  struct SavedAccounts {
    QList<GenerationAccount> accounts;
    QString openai_key, active_account_id;
  };
  std::optional<SavedAccounts> pending_accounts_;
  void apply_saved_accounts();
  void add_account_check(int index);
  int add_account_profile(const QString& id, int family, const QString& name);
  void set_account_profile(int index, int family, const QString& name);
  void cache_account_key(int index, const QString& key, const QUrl& endpoint);
  QString cached_account_key(int index, const QUrl& endpoint) const;
  QHash<int,std::shared_ptr<openai::KeyStore>> account_stores_;
  QButtonGroup* account_checks_{};
  int active_account_{};
  bool selecting_from_strip_{};
  openai::Provider account_provider(int index) const;
  QString account_path(int index) const;
  std::unique_ptr<openai::KeyStore> ark_store_{openai::make_seedream_key_store()};
  bool remember_openai_{};
  void save_remembered_key();
  std::function<void(bool)> account_workbench_;
  QSet<int> verified_accounts_;
  bool account_workbench_visible_{};
  QUrl openai_url_;
  QLineEdit* key_edit_{nullptr};
  QLabel* key_state_{nullptr};
  void refresh_key_state();
  QCheckBox* remember_check_{nullptr};
  QCheckBox* include_surroundings_{nullptr};
  QPushButton* check_button_{nullptr};
  QPlainTextEdit* prompt_edit_{nullptr};
  QPlainTextEdit* remove_prompt_edit_{nullptr};
  QPlainTextEdit* edit_prompt_edit_{nullptr};
  QPlainTextEdit* expand_prompt_edit_{nullptr};
  QSpinBox* expand_left_{nullptr};
  QSpinBox* expand_top_{nullptr};
  QSpinBox* expand_right_{nullptr};
  QSpinBox* expand_bottom_{nullptr};
  QLabel* expand_readout_{nullptr};
  OpenAiExpandFrameView* expand_view_{nullptr};
  QPlainTextEdit* animate_prompt_edit_{nullptr};
  QComboBox* animate_source_combo_{nullptr};
  QSpinBox* animate_frames_spin_{nullptr};
  QSpinBox* animate_delay_spin_{nullptr};
  QComboBox* animate_size_combo_{nullptr};
  QComboBox* animate_background_combo_{nullptr};
  QComboBox* animate_colors_combo_{nullptr};
  QComboBox* describe_source_combo_{nullptr};
  QLabel* describe_preview_{nullptr};
  QPlainTextEdit* describe_text_edit_{nullptr};
  QWidget* references_box_{nullptr};
  QListWidget* references_list_{nullptr};
  QAction* add_layer_button_{nullptr};
  QAction* add_visible_button_{nullptr};
  QAction* add_file_button_{nullptr};
  QPushButton* paste_reference_button_{nullptr};
  QPushButton* remove_reference_button_{nullptr};
  QComboBox* model_combo_{nullptr};
  QComboBox* size_combo_{nullptr};
  QComboBox* quality_combo_{nullptr};
  QComboBox* background_combo_{nullptr};
  QButtonGroup* count_group_{nullptr};
  QWidget* results_row_{nullptr};
  QLabel* results_label_{nullptr};
  QButtonGroup* results_group_{nullptr};
  QComboBox* target_combo_{nullptr};
  QSlider* edge_slider_{nullptr};
  QSlider* deep_blend_slider_{nullptr};
  QSlider* expand_blend_slider_{nullptr};
  QLabel* expand_blend_label_{nullptr};
  QTimer* expand_blend_timer_{nullptr};
  QLabel* edge_value_label_{nullptr};
  QTimer* edge_timer_{nullptr};
  QLabel* target_label_{nullptr};
  std::optional<ResultSet> results_;
  QTabWidget* mode_tabs_{nullptr};
  QLabel* status_label_{nullptr};
  QPushButton* generate_button_{nullptr};
  QPushButton* stop_button_{nullptr};
  QTimer* busy_timer_{nullptr};
  QTimer* spinner_timer_{nullptr};
  int spinner_angle_{0};
  QString busy_message_;
};

}  // namespace patchy::ui
