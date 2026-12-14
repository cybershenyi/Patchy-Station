#pragma once
#include "core/document.hpp"
#include <QJsonObject>
#include <functional>
#include <QPoint>
namespace patchy::ui {
// Both settings travel with the layer in a Patchy PSD image resource.
QJsonObject studio_layer_settings(const Layer &, const char *key);
void set_studio_layer_settings(Layer &, const char *key, const QJsonObject &);
const Layer *studio_component_master(const Document &, const QString &family);
void resize_studio_vector(Document&, Layer&, const std::array<double,6>&, Rect);
int studio_resize_anchor(const QJsonObject &settings, bool horizontal);
QString studio_text_alignment(const Layer&);
void move_studio_frames(Document&, const std::vector<std::pair<LayerId, QPoint>>&);
void initialize_studio_layout(Document &, Layer &);
bool reorder_studio_items(Document &, const std::vector<LayerId>&, bool vertical, bool forward,
                          const std::function<void()>& beforeMove);
bool drop_studio_items(Document&, const std::vector<LayerId>&, QPoint cursor, QPoint delta,
                       const std::function<void()>& beforeMove);
void install_reordered_layers(Document &doc, std::vector<Layer> layers);
bool reflow_studio_group(Document &, Layer &);
bool inherit_component_properties(Document& instance, const Document& previous, const Document& current);
void ensure_component_layer_ids(Document&,bool newLayers);
bool update_component_overrides(Document& draft,const QString& family,const std::string& previousSource,
                                const std::string& nextSource,const Document& base,const Document& current,
                                const std::function<bool(const std::string&,const SmartObjectSource&)>& refresh);
bool reflow_text_owner(Document &, LayerId);
} // namespace patchy::ui
