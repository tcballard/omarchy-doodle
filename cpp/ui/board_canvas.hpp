#pragma once

#include "doodle_bridge.hpp"

#include <QImage>
#include <QPointF>
#include <QQuickPaintedItem>

namespace doodle::ui {

class BoardCanvas : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(doodle::ui::DoodleBridge* bridge READ bridge WRITE setBridge NOTIFY bridgeChanged)

public:
    explicit BoardCanvas(QQuickItem* parent = nullptr);

    DoodleBridge* bridge() const { return bridge_; }
    void setBridge(DoodleBridge* b);

    void paint(QPainter* painter) override;

signals:
    void bridgeChanged();

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    DoodleBridge* bridge_ = nullptr;
    QPointF pan_{0.0, 0.0};
    bool drawing_ = false;
    QPoint last_pt_{-1, -1};

    QRectF boardRect() const;
    QPoint toBoardCoords(const QPointF& pos) const;
};

}  // namespace doodle::ui
