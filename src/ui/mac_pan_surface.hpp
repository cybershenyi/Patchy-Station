#pragma once
#include <QImage>
#include <functional>
class QWidget;
namespace patchy::ui {
bool present_pan_surface(QWidget&, QRect, QRectF, const QImage&, bool, QColor, QColor, QColor, std::function<void()>);
bool present_brush_surface(QWidget&, QRect clip, QRectF target, const QImage&, bool smooth,
                           QColor background, QColor light, QColor dark, QPoint center, qreal radius);
void note_brush_patch(QWidget&, qint64 before, qint64 after, QRect region);
bool brush_surface_active(const QWidget&);
bool translate_pan_surface(QWidget&, QPointF);
bool pan_chrome_due(QWidget&);
void discard_pan_surface(QWidget&);
}
