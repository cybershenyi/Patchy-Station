#include "ui/studio_layout.hpp"
#include "core/layer_metadata.hpp"
#include "core/rect_utils.hpp"
#include <QJsonArray>
#include "core/pixel_tools.hpp"
#include "core/vector_live_shapes.hpp"
#include "core/vector_raster.hpp"
#include "core/vector_shape.hpp"
#include "ui/main_window_shared.hpp"
#include <QJsonDocument>
#include <QRectF>
#include <algorithm>
#include <map>
#include <set>
#include <QRandomGenerator>
#include "ui/appearance_properties.hpp"
#include "core/smart_object.hpp"
#include "psd/psd_document_io.hpp"
namespace patchy::ui {
int studio_resize_anchor(const QJsonObject &settings, bool horizontal) {
  // A stack grows along its flow. Across it, hold the aligned edge still
  // when one child becomes wider/taller. Explicit resize constraints win.
  const bool column = settings["flow"].toInt() == 1;
  const bool follow = settings["contentFrame"].toBool() && horizontal == column &&
                      !settings.contains("asset") && !settings.contains("runGaps");
  const int fallback = follow ? settings[horizontal ? "alignX" : "alignY"].toInt(1) : 0;
  return std::clamp(settings[horizontal ? "anchorX" : "anchorY"].toInt(fallback), 0, 2);
}

void resize_studio_vector(Document &doc, Layer &layer,
                          const std::array<double, 6> &matrix, Rect canvas) {
  std::vector<LiveShapeParams> rectangles;
  if (const auto *shape = std::as_const(layer).vector_shape();
      shape && matrix[0] > 0 && matrix[3] > 0 &&
      std::abs(matrix[1]) + std::abs(matrix[2]) < 1e-8 &&
      std::abs(matrix[0] - matrix[3]) > 1e-8) {
    for (const auto &entry : shape->origination) {
      if (entry.kind != LiveShapeKind::RoundedRectangle)
        continue;
      auto p = resolve_live_shape_group(shape->path, shape->origination,
                                        entry.index);
      if (!p)
        continue;
      const auto radii = p->corner_radii;
      scale_live_shape_params(*p, matrix[0], matrix[3], matrix[4], matrix[5]);
      p->corner_radii = radii;
      for (auto &r : p->corner_radii)
        r = std::min(r, .5 * std::min(p->right - p->left, p->bottom - p->top));
      populate_live_shape_box_corners(*p);
      rectangles.push_back(*p);
    }
  }
  transform_layer_vector_data(doc, layer, matrix, canvas);
  if (rectangles.empty())
    return;
  auto shape = *std::as_const(layer).vector_shape();
  for (auto &entry : shape.origination)
    for (const auto &p : rectangles)
      if (p.index == entry.index && replace_live_shape_group(shape.path, p))
        entry = p;
  layer.set_vector_shape(std::move(shape));
  update_vector_shape_raster(layer, canvas, &doc.metadata().patterns);
}
QJsonObject studio_layer_settings(const Layer &layer, const char *key) {
  auto found = layer.metadata().find(key);
  return found == layer.metadata().end()
             ? QJsonObject{}
             : QJsonDocument::fromJson(QByteArray::fromStdString(found->second))
                   .object();
}
void set_studio_layer_settings(Layer &layer, const char *key,
                               const QJsonObject &settings) {
  if (settings.isEmpty())
    layer.metadata().erase(key);
  else
    layer.metadata()[key] =
        QJsonDocument(settings).toJson(QJsonDocument::Compact).toStdString();
}
const Layer *studio_component_master(const Document &doc,
                                     const QString &family) {
  if (family.isEmpty())
    return nullptr;
  const auto find = [&](const auto &self, const auto &layers) -> const Layer * {
    for (const auto &layer : layers) {
      const auto s = studio_layer_settings(layer, "pcmp");
      if (s["family"] == family && s["master"].toBool())
        return &layer;
      if (auto *child = self(self, layer.children()))
        return child;
    }
    return nullptr;
  };
  return find(find, doc.layers());
}
namespace {
bool layout_frame(const Layer &layer) {
  const auto cfg=studio_layer_settings(layer,"paut");
  return layer.kind()==LayerKind::Group && !layer.children().empty() && !cfg.isEmpty() &&
         (cfg["contentFrame"].toBool() || layer.children().front().vector_shape());
}
size_t first_item(const Layer& group) {
  return studio_layer_settings(group,"paut")["contentFrame"].toBool() ? 0 : 1;
}
Rect item_bounds(const Layer &layer) {
  if (layout_frame(layer) && first_item(layer)) return layer.children().front().bounds();
  if (layer.kind()!=LayerKind::Group || !layer.bounds().empty()) return layer.bounds();
  Rect bounds;
  for (const auto& child:layer.children()) bounds=unite_rect(bounds,item_bounds(child));
  return bounds;
}
// OCR runs retain their measured inter-glyph spacing as an offset from the
// user-editable gap, including overlap between glyph raster envelopes.
int gap_before(const QJsonObject& cfg, size_t index, bool column) {
  const auto gaps=cfg["runGaps"].toArray();
  return cfg["gap"].toInt(8) + (!column && index>0 && index<=size_t(gaps.size()) ? gaps.at(index-1).toInt() : 0);
}
struct FrameMetrics {
  QSize size;
  bool fillWidth{};
  bool fillHeight{};
};
using Measured = std::map<LayerId, FrameMetrics>;
FrameMetrics measure_frame(const Layer &layer, Measured &measured) {
  if (!layout_frame(layer)) {
    const auto b = item_bounds(layer);
    return {QSize(b.width, b.height)};
  }
  const auto settings = studio_layer_settings(layer, "paut");
  const bool column = settings["flow"].toInt() == 1;
  int run = 0, cross = 0, count = 0;
  for (size_t i = first_item(layer); i < layer.children().size(); ++i) {
    const auto &child = layer.children()[i];
    if (!child.visible())
      continue;
    const auto size = measure_frame(child, measured).size;
    if (size.isEmpty())
      continue;
    run += (count++ ? gap_before(settings,i,column) : 0) +
           (column ? size.height() : size.width());
    cross = std::max(cross, column ? size.width() : size.height());
  }
  const auto b = item_bounds(layer);
  const int wm = settings["widthMode"].toInt(),
            hm = settings["heightMode"].toInt();
  FrameMetrics m{
      {std::clamp(wm == 1
                      ? settings["width"].toInt(b.width)
                      : (column ? cross : run) + settings["left"].toInt(16) +
                            settings["right"].toInt(16),
                  1, 32768),
       std::clamp(hm == 1 ? settings["height"].toInt(b.height)
                          : (column ? run : cross) + settings["top"].toInt(8) +
                                settings["bottom"].toInt(8),
                  1, 32768)},
      wm == 2,
      hm == 2};
  measured[layer.id()] = m;
  return m;
}
bool arrange_frame(Document &doc, Layer &group, const Measured &measured,
                   QSize available) {
  const auto settings = studio_layer_settings(group, "paut");
  const auto &children = std::as_const(group).children();
  const auto first=first_item(group);
  const auto box=item_bounds(group);
  QRectF old(box.x,box.y,box.width,box.height);
  if (first) {
    const auto bounds=children.front().vector_shape()->path.bounds();
    if (!bounds) return false;
    old=QRectF(bounds->left,bounds->top,bounds->right-bounds->left,bounds->bottom-bounds->top);
  }
  if (old.isEmpty())
    return false;
  const auto n = [&](const char *key, int fallback) {
    return std::clamp(settings[key].toInt(fallback), 0, 16384);
  };
  const int left = n("left", 16), right = n("right", 16), top = n("top", 8),
            bottom = n("bottom", 8);
  const bool column = settings["flow"].toInt() == 1;
  const auto &frame = measured.at(group.id());
  const int w = frame.fillWidth ? std::clamp(available.width(), 1, 32768)
                                : frame.size.width();
  const int h = frame.fillHeight ? std::clamp(available.height(), 1, 32768)
                                 : frame.size.height();
  int fills = 0, fixed = 0, count = 0, gaps = 0;
  for (size_t i = first; i < children.size(); ++i) {
    const auto &l = children[i];
    if (!l.visible())
      continue;
    const auto f = measured.find(l.id());
    const auto b = item_bounds(l);
    if (f == measured.end() && b.empty())
      continue;
    if (count++) gaps+=gap_before(settings,i,column);
    if (f != measured.end() &&
        (column ? f->second.fillHeight : f->second.fillWidth))
      ++fills;
    else if (f != measured.end())
      fixed += column ? f->second.size.height() : f->second.size.width();
    else
      fixed += column ? b.height : b.width;
  }
  int remaining =
      std::max(fills, (column ? h - top - bottom : w - left - right) - fixed -
                          gaps);
  int run = gaps;
  bool changed = false;
  for (size_t i = first; i < children.size(); ++i) {
    auto &l = group.children()[i];
    if (!l.visible())
      continue;
    const auto f = measured.find(l.id());
    if (f != measured.end()) {
      QSize allocation(std::max(1, w - left - right),
                       std::max(1, h - top - bottom));
      if (column ? f->second.fillHeight : f->second.fillWidth) {
        const int share = remaining / fills--;
        remaining -= share;
        if (column)
          allocation.setHeight(share);
        else
          allocation.setWidth(share);
      }
      changed |= arrange_frame(doc, l, measured, allocation);
    }
    const auto b = item_bounds(l);
    if (!b.empty())
      run += column ? b.height : b.width;
  }
  const double x = old.x() + (old.width() - w) * studio_resize_anchor(settings, true) / 2.;
  const double y = old.y() + (old.height() - h) * studio_resize_anchor(settings, false) / 2.;
  const double ax = n("alignX", 1) / 2., ay = n("alignY", 1) / 2.;
  double pos = column ? y + top + (h - top - bottom - run) * ay
                      : x + left + (w - left - right - run) * ax;
  auto &layers = group.children();
  const auto offsets=settings["baselineOffsets"].toArray();
  bool placed=false;
  // New columns have panel-first order. Older files keep their original flow.
  const bool reverse = column && settings["panelOrder"].toBool();
  for (size_t slot = first; slot < layers.size(); ++slot) {
    const auto i = reverse ? layers.size() - 1 - (slot - first) : slot;
    const auto b = item_bounds(layers[i]);
    if (!layers[i].visible() || b.empty())
      continue;
    if (placed) pos+=gap_before(settings,i,column);
    placed=true;
    int dx =
        qRound(column ? x + left + (w - left - right - b.width) * ax : pos) -
        b.x;
    int dy =
        qRound(column ? pos : y + top + (h - top - bottom - b.height) * ay) -
        b.y;
    if (!column && i<size_t(offsets.size())) dy+=offsets.at(i).toInt();
    if (dx || dy) {
      offset_copied_layer_tree(layers[i], dx, dy, doc.width(), doc.height());
      changed = true;
    }
    pos += (column ? b.height : b.width);
  }
  if (!first) {
    const Rect frame{qRound(x),qRound(y),w,h};
    if (group.bounds()!=frame) { group.set_bounds(frame); changed=true; }
    return changed;
  }
  const Rect updated{qRound(x),qRound(y),w,h};
  if(group.bounds()!=updated){ group.set_bounds(updated); changed=true; }
  if (qAbs(old.width() - w) > .01 || qAbs(old.height() - h) > .01) {
    const auto sx = w / old.width(), sy = h / old.height();
    resize_studio_vector(doc, layers.front(),
                         {sx, 0, 0, sy, x - old.x() * sx, y - old.y() * sy},
                         Rect::from_size(doc.width(), doc.height()));
    changed = true;
  }
  return changed;
}
} // namespace
bool reflow_studio_group(Document &doc, Layer &group) {
  if (!layout_frame(group))
    return false;
  Measured measured;
  measure_frame(group, measured);
  return arrange_frame(doc, group, measured, QSize(doc.width(), doc.height()));
}
// The panel presents the stack top-first. Keep the same backing order as
// arrow moves and compare direct children so unrelated frames stay untouched.
void install_reordered_layers(Document &doc, std::vector<Layer> layers) {
  std::map<LayerId, const Layer *> frames;
  const auto collect = [&](auto &self, const std::vector<Layer> &items) -> void {
    for (const auto &item : items) {
      if (item.kind() != LayerKind::Group) continue;
      if (layout_frame(item)) frames.emplace(item.id(), &item);
      self(self, item.children());
    }
  };
  collect(collect, std::as_const(doc).layers());
  std::set<LayerId> dirty;
  const auto compare = [&](auto &self, std::vector<Layer> &items, LayerId outer) -> void {
    for (auto &item : items) {
      if (item.kind() != LayerKind::Group) continue;
      auto root = outer;
      if (const auto it = frames.find(item.id()); it != frames.end()) {
        const auto &old = *it->second;
        const auto cfg = studio_layer_settings(old, "paut");
        if (cfg.contains("asset") || cfg.contains("runGaps") || cfg.contains("baselineOffsets")) continue;
        if (!root) root = item.id();
        auto &children = item.children();
        // A button's vector base must never become a flow item on Send to Back.
        if (first_item(old)) {
          const auto base = std::ranges::find(children, old.children().front().id(), &Layer::id);
          if (base == children.end()) {
            auto content = cfg;
            content["contentFrame"] = true;
            set_studio_layer_settings(item, "paut", content);
            dirty.insert(root);
            continue;
          }
          std::rotate(children.begin(), base, base + 1);
        }
        if (!std::ranges::equal(old.children(), children, {}, &Layer::id, &Layer::id))
          dirty.insert(root);
      }
      self(self, item.children(), root);
    }
  };
  if (!frames.empty()) compare(compare, layers, 0);
  doc.layers() = std::move(layers);
  for (const auto id : dirty)
    if (auto *frame = doc.find_layer(id)) reflow_studio_group(doc, *frame);
}

// The move tool translates leaves. Translate each fully moved layout's saved
// frame too, so its next reflow anchors to the new location.
void move_studio_frames(Document& doc, const std::vector<std::pair<LayerId, QPoint>>& moves) {
  std::map<LayerId, QPoint> offsets(moves.begin(), moves.end());
  std::vector<std::pair<LayerId,QPoint>> frames;
  const auto visit = [&](auto& self, const Layer& layer) -> std::optional<QPoint> {
    if (auto it = offsets.find(layer.id()); it != offsets.end()) return it->second;
    if (layer.kind() != LayerKind::Group) return std::nullopt;
    std::optional<QPoint> offset;
    bool uniform = true;
    for (const auto& child : layer.children()) {
      const auto delta = self(self, child);
      if (!delta && !child.visible()) continue;
      if (!delta || (offset && offset != delta)) uniform = false;
      if (delta) offset = delta;
    }
    if (!uniform) return std::nullopt;
    if (offset && layout_frame(layer)) frames.emplace_back(layer.id(), *offset);
    return offset;
  };
  for (const auto& root : std::as_const(doc).layers()) visit(visit, root);
  for (const auto& [id, delta] : frames) {
    auto* frame = doc.find_layer(id);
    auto box = frame->bounds();
    box.x += delta.x();
    box.y += delta.y();
    frame->set_bounds(box);
  }
}

void initialize_studio_layout(Document &doc, Layer &group) {
  auto &items = group.children();
  if (items.size() < 2)
    return;
  auto rect = [](const Layer &layer) {
    const auto b = item_bounds(layer);
    return QRect(b.x, b.y, b.width, b.height);
  };
  // Use the actual vector outline, not the raster's antialias bleed.
  QRect box;
  const bool labelPair = items.size()==2 && std::ranges::count_if(items, [](const Layer& l){ return layer_is_text(l); })==1;
  bool button = false;
  auto background =
      std::find_if(items.begin(), items.end(), [&](const Layer &candidate) {
        if (!candidate.vector_shape())
          return false;
        const auto b = candidate.vector_shape()->path.bounds();
        if (!b)
          return false;
        box = QRectF(b->left, b->top, b->right - b->left, b->bottom - b->top)
                  .toRect();
        const auto& shapes = candidate.vector_shape()->origination;
        if (labelPair && !layer_is_text(candidate) && shapes.size()==1 &&
            (shapes.front().kind==LiveShapeKind::Rectangle || shapes.front().kind==LiveShapeKind::RoundedRectangle)) {
          button = true;
          return true;
        }
        return std::ranges::all_of(items, [&](const Layer &l) {
          return l.id() == candidate.id() || box.contains(rect(l));
        });
      });
  const bool hasBackground = background != items.end();
  if (hasBackground)
    std::rotate(items.begin(), background, background + 1);
  const auto start = items.begin() + (hasBackground ? 1 : 0);
  QRect content, centers;
  for (auto it = start; it != items.end(); ++it) {
    auto b = rect(*it);
    if (b.isEmpty())
      continue;
    content |= b;
    centers |= QRect(b.center(), QSize(1, 1));
  }
  if (content.isEmpty())
    return;
  const bool column = centers.height() > centers.width();
  std::stable_sort(start, items.end(), [&](const Layer &a, const Layer &b) {
    return column ? rect(a).center().y() < rect(b).center().y()
                  : rect(a).center().x() < rect(b).center().x();
  });
  if (!hasBackground)
    box = content;
  auto margins =
      QMargins(content.left() - box.left(), content.top() - box.top(),
               box.right() - content.right(), box.bottom() - content.bottom());
  if (button) {
    const int dx = std::max(0, box.width()-content.width());
    const int dy = std::max(0, box.height()-content.height());
    margins = QMargins(dx/2,dy/2,dx-dx/2,dy-dy/2);
  }
  int gap = 0;
  if (items.end() - start > 1) {
    int sum = 0;
    for (auto it = start + 1; it != items.end(); ++it) {
      auto a = rect(*(it - 1)), b = rect(*it);
      sum += column ? b.top() - a.bottom() - 1 : b.left() - a.right() - 1;
    }
    gap = std::clamp(qRound(double(sum) / (items.end() - start - 1)), 0, 16384);
  }
  std::optional<int> align;
  for (auto it = start; it != items.end(); ++it) {
    if (!layer_is_text(*it)) continue;
    const auto name = studio_text_alignment(*it);
    const int value = name == "left" ? 0 : name == "right" ? 2 : 1;
    if (align && *align != value) { align.reset(); break; }
    align = value;
  }
  if (column) std::reverse(start, items.end());
  group.set_bounds({box.x(), box.y(), box.width(), box.height()});
  set_studio_layer_settings(group, "paut",
                            {{"version", 1},
                             {"contentFrame", !hasBackground},
                             {"width", box.width()},
                             {"height", box.height()},
                             {"flow", int(column)},
                             {"panelOrder", column},
                             {"alignX", button ? 1 : align.value_or(1)},
                             {"gap", gap},
                             {"left", margins.left()},
                             {"right", margins.right()},
                             {"top", margins.top()},
                             {"bottom", margins.bottom()}});
  reflow_studio_group(doc, group);
}

static LayerId studio_move_parent(const Document& doc, const std::vector<LayerId>& ids) {
  auto findParent = [&](auto &self, const auto &layers) -> LayerId {
    for (const auto &l : layers) {
      if (l.kind() != LayerKind::Group)
        continue;
      if (std::ranges::any_of(l.children(), [&](const Layer &c) {
            return c.id() == ids.front();
          }))
        return l.id();
      if (auto id = self(self, l.children()))
        return id;
    }
    return 0;
  };
  const auto parent = findParent(findParent, doc.layers());
  if (!parent)
    return 0;
  const auto &g = *doc.find_layer(parent);
  const auto cfg = studio_layer_settings(g, "paut");
  if (!layout_frame(g) || cfg.contains("runGaps") || cfg.contains("asset") ||
      cfg.contains("baselineOffsets"))
    return 0;
  return parent;
}

bool drop_studio_items(Document& doc, const std::vector<LayerId>& ids, QPoint cursor, QPoint delta,
                       const std::function<void()>& beforeMove) {
  if (ids.empty()) return false;
  const auto parent = studio_move_parent(doc, ids);
  if (!parent) return false;
  const auto& frame = *std::as_const(doc).find_layer(parent);
  const auto& items = frame.children();
  const auto first = first_item(frame);
  const auto b = item_bounds(frame);
  const bool detach = !QRect(b.x,b.y,b.width,b.height).contains(cursor);
  const auto cfg = studio_layer_settings(frame,"paut");
  const bool column = cfg["flow"].toInt() == 1;
  const bool reverse = column && cfg["panelOrder"].toBool();
  const std::set<LayerId> selected(ids.begin(), ids.end());
  std::vector<LayerId> ordered, moving;
  size_t insert = first;
  for (size_t i = 0; i < items.size(); ++i) {
    const auto& item = items[i];
    if (selected.contains(item.id())) {
      if (i < first || layer_effectively_locks_position(std::as_const(doc).layers(), item.id())) return true;
      moving.push_back(item.id());
    } else {
      ordered.push_back(item.id());
      if (i < first || !item.visible()) continue;
      const auto r = item_bounds(item);
      if ((column ? cursor.y() >= r.y + r.height/2 : cursor.x() >= r.x + r.width/2) != reverse)
        insert = ordered.size();
    }
  }
  if (moving.size() != selected.size() || delta.isNull()) return true;
  if (!detach) {
    ordered.insert(ordered.begin()+insert, moving.begin(), moving.end());
    if (std::ranges::equal(items,ordered,{},&Layer::id)) return true;
    for (size_t i = first; i < items.size(); ++i)
      if (items[i].id()!=ordered[i] && layer_effectively_locks_position(std::as_const(doc).layers(),items[i].id()))
        return true;
  }
  // Prepare the new tree before recording history. Never translate a child
  // freely within a layout, even when the drop stays in its original slot.
  auto layers = std::as_const(doc).layers();
  auto apply = [&](auto& self, std::vector<Layer>& siblings) -> bool {
    for (auto it = siblings.begin(); it != siblings.end(); ++it) {
      if (it->kind()!=LayerKind::Group) continue;
      if (it->id()!=parent) {
        if (self(self,it->children())) return true;
        continue;
      }
      auto& children = it->children();
      std::vector<Layer> rest, block;
      for (auto& child : children) {
        if (selected.contains(child.id())) {
          if (detach) offset_copied_layer_tree(child,delta.x(),delta.y(),doc.width(),doc.height());
          block.push_back(std::move(child));
        } else rest.push_back(std::move(child));
      }
      children = std::move(rest);
      if (detach)
        siblings.insert(it+1,std::make_move_iterator(block.begin()),std::make_move_iterator(block.end()));
      else
        children.insert(children.begin()+insert,std::make_move_iterator(block.begin()),std::make_move_iterator(block.end()));
      return true;
    }
    return false;
  };
  if (!apply(apply,layers)) return true;
  beforeMove();
  install_reordered_layers(doc,std::move(layers));
  return true;
}

bool reorder_studio_items(Document &doc, const std::vector<LayerId> &ids,
                          bool vertical, bool forward,
                          const std::function<void()> &beforeMove) {
  if (ids.empty())
    return false;
  const std::set<LayerId> selected(ids.begin(), ids.end());
  const auto parent = studio_move_parent(doc, ids);
  if (!parent) return false;
  const auto& g = *std::as_const(doc).find_layer(parent);
  const auto cfg = studio_layer_settings(g,"paut");
  if (first_item(g) && selected.contains(g.children().front().id())) return true;
  std::vector<size_t> positions;
  size_t count = 0;
  for (size_t i = first_item(g); i < g.children().size(); ++i) {
    const auto &child = g.children()[i];
    if (!child.visible() || item_bounds(child).empty())
      continue;
    positions.push_back(i);
    count += selected.contains(child.id());
  }
  if (count != selected.size())
    return false;
  if (vertical != (cfg["flow"].toInt() == 1))
    return true;
  if (forward != (vertical && cfg["panelOrder"].toBool()))
    std::reverse(positions.begin(), positions.end());
  std::vector<size_t> swaps;
  bool available = false;
  for (size_t i = 0; i < positions.size(); ++i) {
    const auto &l = g.children()[positions[i]];
    if (layer_effectively_locks_position(std::as_const(doc).layers(), l.id()))
      available = false;
    else if (!selected.contains(l.id()))
      available = true;
    else if (available)
      swaps.push_back(i);
  }
  if (swaps.empty())
    return true;
  beforeMove();
  auto &group = *doc.find_layer(parent);
  auto &items = group.children();
  for (auto i : swaps)
    std::swap(items[positions[i]], items[positions[i - 1]]);
  reflow_studio_group(doc, group);
  reflow_text_owner(doc, parent);
  return true;
}

// Match persistent Photoshop layer identifiers where available. For older
// sources without them, only use a runtime ID if its kind and name also match
// the base.
bool inherit_component_properties(Document &instance, const Document &previous,
                                  const Document &current) {
  using Index = std::map<uint32_t, const Layer *>;
  const auto index = [](const Document &document) {
    Index ids;
    auto add = [&](auto &&self, const auto &layers) -> void {
      for (const auto &layer : layers) {
        if (auto id = photoshop_layer_id(layer))
          ids.emplace(*id, &layer);
        self(self, layer.children());
      }
    };
    add(add, document.layers());
    return ids;
  };
  const auto before = index(previous), after = index(current);
  auto match = [](const Layer &layer, const Document &doc,
                  const Index &ids) -> const Layer * {
    if (auto id = photoshop_layer_id(layer)) {
      auto it = ids.find(*id);
      if (it != ids.end())
        return it->second;
    }
    const auto *found = doc.find_layer(layer.id());
    return found && found->name() == layer.name() &&
                   found->kind() == layer.kind()
               ? found
               : nullptr;
  };
  bool changed = false;
  auto walk = [&](auto &&self, auto &layers) -> void {
    for (auto &l : layers) {
      self(self, l.children());
      auto *a = match(l, previous, before);
      auto *b = match(l, current, after);
      if (!a || !b || a->kind() != l.kind() || b->kind() != l.kind())
        continue;
      auto inherit = [&](const auto &oldValue, const auto &newValue,
                         const auto &own, auto set) {
        if (own == oldValue && !(oldValue == newValue)) {
          set(newValue);
          changed = true;
        }
      };
      inherit(a->name(), b->name(), l.name(), [&](auto v) { l.set_name(v); });
      inherit(a->opacity(), b->opacity(), l.opacity(),
              [&](auto v) { l.set_opacity(v); });
      inherit(a->fill_opacity(), b->fill_opacity(), l.fill_opacity(),
              [&](auto v) { l.set_fill_opacity(v); });
      inherit(a->visible(), b->visible(), l.visible(),
              [&](auto v) { l.set_visible(v); });
      inherit(a->blend_mode(), b->blend_mode(), l.blend_mode(),
              [&](auto v) { l.set_blend_mode(v); });
      LayerStyleSettings previousFx,currentFx,localFx;
      previousFx.style=a->layer_style();currentFx.style=b->layer_style();localFx.style=std::as_const(l).layer_style();
      if(!layer_style_settings_equal(previousFx,currentFx) && layer_style_settings_equal(previousFx,localFx)){
        l.layer_style()=b->layer_style();changed=true;
      }
      // Text content, runs, geometry and raster form one coherent editable type layer.
      // Preserve a local type override as a unit, independently of the other layers and effects.
      if(a->metadata().contains(kLayerMetadataText) && b->metadata().contains(kLayerMetadataText)){
        auto typeData=[](const Layer& layer){
          std::map<std::string,std::string> result;
          for(const auto& [key,value]:layer.metadata())
            if(key.starts_with("patchy.text") || key.starts_with("patchy.psd.text"))result.emplace(key,value);
          return result;
        };
        auto before=typeData(*a),after=typeData(*b);
        if(before!=after && before==typeData(l)){
          for(const auto& [key,value]:before)l.metadata().erase(key);
          l.metadata().insert(after.begin(),after.end());l.set_pixels(b->pixels());l.set_bounds(b->bounds());changed=true;
        }
      }
      const auto *av = a->vector_shape();
      const auto *bv = b->vector_shape();
      const auto *lv = l.vector_shape();
      if (!av || !bv || !lv)
        continue;
      auto paint = *lv;
      bool redraw = false;
      inherit(av->fill, bv->fill, lv->fill, [&](auto v) {
        paint.fill = v;
        redraw = true;
      });
      inherit(av->stroke, bv->stroke, lv->stroke, [&](auto v) {
        paint.stroke = v;
        redraw = true;
      });
      if (redraw) {
        for (const auto &pattern : current.metadata().patterns.patterns)
          instance.metadata().patterns.adopt(pattern);
        l.set_vector_shape(std::move(paint));
        update_vector_shape_raster(
            l, Rect::from_size(instance.width(), instance.height()),
            &instance.metadata().patterns);
      }
    }
  };
  walk(walk, instance.layers());
  // Reconcile children in master order while retaining layers added only in this instance.
  auto equivalent=[](const Layer& a,const Layer& b){
    const auto left=photoshop_layer_id(a),right=photoshop_layer_id(b);
    if(left && right)return left==right;
    return a.kind()==b.kind() && (a.id()==b.id() || a.name()==b.name());
  };
  const auto cloneNew=[&](const Layer& source){
    std::vector<SmartFilterEffectsRecord> records;
    const auto collect=[&](auto&& self,const Layer& item)->void{
      if(item.smart_filter_stack()){
        if(const auto* record=current.metadata().smart_filter_effects.find_unique(smart_object_placed_uuid(item)))records.push_back(*record);
      }
      for(const auto& child:item.children())self(self,child);
    };
    collect(collect,source);
    auto clone=clone_layer_tree_with_document_ids(instance,source,&records);
    if(!clone)throw std::runtime_error("Could not copy component layer");
    std::vector<SmartObjectSource> sources;
    collect_referenced_smart_object_sources(source,current.metadata().smart_objects,sources);
    for(const auto& s:sources)instance.metadata().smart_objects.adopt(s);
    std::vector<PatternResource> patterns;
    collect_referenced_pattern_resources(source,current.metadata().patterns,patterns);
    for(auto& p:patterns){p.provenance=PatternProvenance::Authored;instance.metadata().patterns.adopt(p);}
    return *clone;
  };
  auto reconcile=[&](auto&& self,std::vector<Layer>& local,const std::vector<Layer>& old,const std::vector<Layer>& fresh)->void{
    auto find=[&](auto& seq,const Layer& target){return std::ranges::find_if(seq,[&](const Layer& l){return equivalent(l,target);});};
    const auto removed=std::erase_if(local,[&](const Layer& l){return find(old,l)!=old.end() && find(fresh,l)==fresh.end();});
    changed|=removed!=0;
    size_t start=0;
    for(const auto& master:fresh){
      const auto previousIt=find(old,master);
      auto own=find(local,master);
      if(previousIt==old.end() && (own==local.end() || own->name()!=master.name())){
        auto clone=cloneNew(master);
        auto identities=[&](auto&& sync,Layer& copy,const Layer& original)->void{
          if(auto id=photoshop_layer_id(original)){
            auto existing=index(instance);
            if(!existing.contains(*id))set_photoshop_layer_id(copy,*id);
          }
          for(size_t c=0;c<original.children().size();++c)sync(sync,copy.children()[c],original.children()[c]);
        };
        identities(identities,clone,master);
        local.insert(local.begin()+start,std::move(clone));++start;changed=true;continue;
      }
      if(own==local.end())continue;
      auto pos=size_t(own-local.begin());
      if(pos<start)continue;
      if(previousIt!=old.end() && master.kind()==LayerKind::Group)self(self,own->children(),previousIt->children(),master.children());
      // Move only if an inherited sibling is out of order; local-only siblings keep their slots.
      auto misplaced=std::find_if(local.begin()+start,own,[&](const Layer& l){return find(fresh,l)!=fresh.end();});
      if(misplaced!=own){start=misplaced-local.begin();std::rotate(misplaced,own,own+1);changed=true;}
      else start=pos;
      ++start;
    }
  };
  reconcile(reconcile,instance.layers(),previous.layers(),current.layers());
  return changed;
}
void ensure_component_layer_ids(Document& doc,bool newLayers){
  std::set<uint32_t> used;
  auto visit=[](auto&& self,auto& layers,const auto& fn)->void{
    for(auto& l:layers){fn(l);self(self,l.children(),fn);}
  };
  visit(visit,std::as_const(doc).layers(),[&](const Layer& l){if(auto id=photoshop_layer_id(l))used.insert(*id);});
  visit(visit,doc.layers(),[&](Layer& l){
    if(photoshop_layer_id(l))return;
    // Legacy component sources share the same layer IDs on read. New insertions in
    // two separately edited instances need independent persistent Photoshop IDs.
    uint32_t id=newLayers ? QRandomGenerator::global()->bounded(0x40000000u,0x7fffffffu) :
                           0x20000000u+(uint32_t(l.id())&0x0fffffffu);
    while(!used.insert(id).second)++id;
    set_photoshop_layer_id(l,id);
  });
}
bool update_component_overrides(Document& draft,const QString& family,const std::string& previousSource,
                                const std::string& nextSource,const Document& base,const Document& current,
                                const std::function<bool(const std::string&,const SmartObjectSource&)>& refresh) {
  std::set<std::string> independent;
  auto collect=[&](auto&& self,const auto& layers)->void {
    for(const auto& layer:layers){
      const auto cfg=studio_layer_settings(layer,"pcmp");
      if(cfg["family"]==family && !cfg["master"].toBool()){
        const auto uuid=smart_object_source_uuid(layer);
        if(!uuid.empty() && uuid!=previousSource && uuid!=nextSource)independent.insert(uuid);
      }
      self(self,layer.children());
    }
  };
  collect(collect,std::as_const(draft).layers());
  for(const auto& uuid:independent){
    auto* source=draft.metadata().smart_objects.find(uuid);
    if(!source || !source->file_bytes)return false;
    auto local=psd::DocumentIo::read(*source->file_bytes);
    ensure_component_layer_ids(local,false);
    if(!inherit_component_properties(local,base,current))continue;
    psd::WriteOptions options;options.large_document=source->filetype=="8BPB";
    source->file_bytes=std::make_shared<const std::vector<std::uint8_t>>(psd::DocumentIo::write_layered_rgb8(local,options));
    source->original_element_bytes=nullptr;source->dirty=true;
    for(auto& block:draft.metadata().smart_objects.blocks)
      if(std::ranges::any_of(block.sources,[&](const auto& entry){return entry.uuid==uuid;}))block.original_payload.reset();
    if(!refresh(uuid,*source))return false;
  }
  return true;
}
bool reflow_text_owner(Document &doc, LayerId id) {
  LayerId root{};
  auto visit = [&](const auto &self, const auto &layers,
                   LayerId ancestor) -> bool {
    for (const auto &layer : layers) {
      if (layer.id() == id) {
        root = ancestor;
        return true;
      }
      if (self(self, layer.children(),
               ancestor              ? ancestor
               : layout_frame(layer) ? layer.id()
                                     : 0))
        return true;
    }
    return false;
  };
  visit(visit, std::as_const(doc).layers(), 0);
  return root && reflow_studio_group(doc, *doc.find_layer(root));
}
} // namespace patchy::ui
