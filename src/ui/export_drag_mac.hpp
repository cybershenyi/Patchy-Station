#pragma once
#include <functional>
#include <memory>
#include <QImage>
#include <QUrl>

class QWidget;
namespace patchy::ui {
enum class ReceiptMouse { Press, Drag, Release };
std::shared_ptr<void> background_receipt(QWidget* image, std::function<void(ReceiptMouse)> handler);
bool begin_export_drag(const QList<QUrl>& urls, const QImage& thumbnail, std::function<void(bool)> finish);
}
