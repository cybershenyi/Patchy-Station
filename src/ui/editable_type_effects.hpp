#pragma once
#include "core/layer_metadata.hpp"
#include "core/smart_filter.hpp"
#include <QTransform>
#include <QStringList>
#include <cmath>

namespace patchy::ui {
// A projective residual in glyph-raster coordinates. The type engine keeps
// its editable affine placement. Moving the layer translates both together.
struct TypePerspective {
  QTransform map;
  QSizeF source;
  QPointF offset;
};

inline std::optional<TypePerspective> type_perspective(const Layer& layer) {
  const auto it = layer.metadata().find("ptxt");
  if (it == layer.metadata().end()) return {};
  const auto parts = QString::fromStdString(it->second).split(' ');
  if (parts.size() != 13) return {};
  double v[13];
  for (int i = 0; i < 13; ++i) {
    bool ok;
    v[i] = parts[i].toDouble(&ok);
    if (!ok || !std::isfinite(v[i])) return {};
  }
  QTransform m(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8]);
  if (!m.isInvertible() || v[9] <= 0 || v[10] <= 0) return {};
  return TypePerspective{m, QSizeF(v[9],v[10]), QPointF(v[11],v[12])};
}

inline void store_type_perspective(Layer& layer, const TypePerspective& p) {
  const auto& m = p.map;
  QStringList parts;
  for (double v : {m.m11(), m.m12(), m.m13(), m.m21(), m.m22(), m.m23(), m.m31(), m.m32(),
                   m.m33(), p.source.width(), p.source.height(), p.offset.x(), p.offset.y()})
    parts << QString::number(v, 'g', 17);
  layer.metadata()["ptxt"] = parts.join(' ').toStdString();
}

// A filter may pad or trim its raster without moving the underlying type.
inline void rebase_type_filter_frame(Layer& layer, Rect before, Rect after, bool custom = true) {
  const QPointF delta(double(after.x) - before.x, double(after.y) - before.y);
  if (delta.isNull()) return;
  if (auto p = type_perspective(layer)) {
    p->offset += delta;
    store_type_perspective(layer, *p);
  }
  if (!custom) return;
  const auto it = layer.metadata().find("pfrm");
  if (it == layer.metadata().end()) return;
  auto parts = QString::fromStdString(it->second).split(' ');
  if (parts.size() != 8) return;
  for (int i = 0; i < 8; ++i) {
    bool ok;
    const double v = parts[i].toDouble(&ok);
    if (!ok || !std::isfinite(v)) return;
    parts[i] = QString::number(v - (i % 2 ? delta.y() : delta.x()), 'g', 17);
  }
  it->second = parts.join(' ').toStdString();
}

inline void transform_type_perspective(Layer& layer, Rect old, const QTransform& delta) {
  auto p = type_perspective(layer).value_or(TypePerspective{QTransform(), QSizeF(old.width, old.height), {}});
  const auto origin = QPointF(old.x, old.y) - p.offset;
  p.map = p.map * QTransform::fromTranslate(origin.x(), origin.y()) * delta *
          QTransform::fromTranslate(-origin.x(), -origin.y());
  store_type_perspective(layer, p);
}

bool render_type_effects(Layer& layer, int width = 0, int height = 0);
}  // namespace patchy::ui
