#include "board_canvas.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace doodle::ui {

namespace {

static const char* kNightPalette[6] = {
    "#e2e8fa", "#82b1ff", "#bb9af7", "#f58098", "#ffc078", "#9bd8a2",
};
static const char* kDayPalette[6] = {
    "#273047", "#295fc0", "#7545be", "#c02e54", "#bd5a12", "#247854",
};

void drawStroke(QPainter& p, const doodle::Stroke& s, bool isDay) {
    if (s.tool == "clear" || s.p.size() < 2) return;
    p.save();
    bool isEraser = (s.tool == "eraser");
    p.setCompositionMode(isEraser ? QPainter::CompositionMode_DestinationOut
                                  : QPainter::CompositionMode_SourceOver);
    p.setOpacity(s.tool == "marker" ? 0.38 : 1.0);
    int ci = std::clamp(s.color, 0, 5);
    QColor col(isDay ? kDayPalette[ci] : kNightPalette[ci]);

    if (s.p.size() == 2) {
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        double r = static_cast<double>(s.width) / 2.0;
        p.drawEllipse(QPointF(s.p[0], s.p[1]), r, r);
    } else {
        QPen pen(col, static_cast<double>(s.width), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        QPainterPath path;
        path.moveTo(s.p[0], s.p[1]);
        for (size_t i = 2; i + 2 < s.p.size(); i += 2) {
            double mx = (static_cast<double>(s.p[i]) + static_cast<double>(s.p[i + 2])) * 0.5;
            double my = (static_cast<double>(s.p[i + 1]) + static_cast<double>(s.p[i + 3])) * 0.5;
            path.quadTo(s.p[i], s.p[i + 1], mx, my);
        }
        path.lineTo(s.p[s.p.size() - 2], s.p[s.p.size() - 1]);
        p.drawPath(path);
    }
    p.restore();
}

}  // namespace

BoardCanvas::BoardCanvas(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton);
    setAntialiasing(true);
    setOpaquePainting(false);
}

void BoardCanvas::setBridge(DoodleBridge* b) {
    if (bridge_ == b) return;
    if (bridge_) disconnect(bridge_, nullptr, this, nullptr);
    bridge_ = b;
    if (bridge_) {
        connect(bridge_, &DoodleBridge::canvasDirty, this, [this]() { update(); });
        connect(bridge_, &DoodleBridge::viewChanged, this, [this]() {
            if (bridge_->zoom() <= 1.001) pan_ = QPointF(0.0, 0.0);
            update();
        });
    }
    emit bridgeChanged();
    update();
}

QRectF BoardCanvas::boardRect() const {
    double w = width();
    double h = height();
    if (w <= 0 || h <= 0) return QRectF(0, 0, 1600, 1000);
    double z = bridge_ ? bridge_->zoom() : 1.0;
    double scale = std::min(w / doodle::kBoardWidth, h / doodle::kBoardHeight) * z;
    double bw = doodle::kBoardWidth * scale;
    double bh = doodle::kBoardHeight * scale;
    double maxDx = std::max(0.0, (bw - w) * 0.5);
    double maxDy = std::max(0.0, (bh - h) * 0.5);
    double dx = std::clamp(pan_.x(), -maxDx, maxDx);
    double dy = std::clamp(pan_.y(), -maxDy, maxDy);
    return QRectF((w - bw) * 0.5 + dx, (h - bh) * 0.5 + dy, bw, bh);
}

QPoint BoardCanvas::toBoardCoords(const QPointF& pos) const {
    QRectF r = boardRect();
    int x = static_cast<int>(std::lround((pos.x() - r.left()) * doodle::kBoardWidth / r.width()));
    int y = static_cast<int>(std::lround((pos.y() - r.top()) * doodle::kBoardHeight / r.height()));
    return QPoint(std::clamp(x, 0, doodle::kBoardWidth), std::clamp(y, 0, doodle::kBoardHeight));
}

void BoardCanvas::paint(QPainter* painter) {
    if (!bridge_) return;
    auto snap = bridge_->renderSnapshot();
    bool isDay = (snap.paper == "day");

    QRectF r = boardRect();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    // Paper background + subtle dot grid
    painter->save();
    painter->setClipRect(r);
    painter->fillRect(r, QColor(isDay ? "#f8f6f1" : "#14161f"));

    double sx = r.width() / doodle::kBoardWidth;
    double sy = r.height() / doodle::kBoardHeight;
    QColor dotCol = isDay ? QColor(39, 48, 71, 32) : QColor(226, 232, 250, 26);
    painter->setPen(Qt::NoPen);
    painter->setBrush(dotCol);
    for (int gy = 32; gy < doodle::kBoardHeight; gy += 32) {
        double py = r.top() + gy * sy;
        for (int gx = 32; gx < doodle::kBoardWidth; gx += 32) {
            painter->drawEllipse(QPointF(r.left() + gx * sx, py), 1.1, 1.1);
        }
    }

    // Background underlay image
    if (!snap.bg_image.isNull()) {
        double f = std::min(static_cast<double>(doodle::kBoardWidth) / snap.bg_image.width(),
                            static_cast<double>(doodle::kBoardHeight) / snap.bg_image.height());
        double iw = snap.bg_image.width() * f * sx;
        double ih = snap.bg_image.height() * f * sy;
        painter->drawImage(QRectF(r.left() + (r.width() - iw) * 0.5,
                                  r.top() + (r.height() - ih) * 0.5, iw, ih),
                           snap.bg_image);
    }

    // Render ink layer onto an offscreen 1600x1000 surface so eraser DestinationOut
    // reveals the paper/background cleanly without punching through the window.
    QImage inkLayer(doodle::kBoardWidth, doodle::kBoardHeight, QImage::Format_ARGB32_Premultiplied);
    inkLayer.fill(Qt::transparent);
    QPainter ip(&inkLayer);
    ip.setRenderHint(QPainter::Antialiasing, true);
    for (const auto& s : snap.committed) drawStroke(ip, s, isDay);
    for (const auto& s : snap.live) drawStroke(ip, s, isDay);
    ip.end();
    painter->drawImage(r, inkLayer);

    // Laser pointer
    if (snap.has_laser) {
        QPointF lp(r.left() + snap.laser_pos.x() * sx, r.top() + snap.laser_pos.y() * sy);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(245, 128, 152, 95));
        painter->drawEllipse(lp, 14.0, 14.0);
        painter->setBrush(QColor("#f58098"));
        painter->drawEllipse(lp, 5.0, 5.0);
    }

    // Agent / Local pen tip indicator
    if (snap.has_agent_tip) {
        QPointF ap(r.left() + snap.agent_tip_pos.x() * sx, r.top() + snap.agent_tip_pos.y() * sy);
        painter->setPen(QPen(QColor(isDay ? "#ffffff" : "#14161f"), 1.5));
        painter->setBrush(QColor("#82b1ff"));
        QPolygonF arrow;
        arrow << ap << (ap + QPointF(5, 18)) << (ap + QPointF(9, 10)) << (ap + QPointF(17, 8));
        painter->drawPolygon(arrow);
    }

    // Subtle paper border
    painter->setPen(QPen(isDay ? QColor(39, 48, 71, 45) : QColor(226, 232, 250, 35), 1.0));
    painter->setBrush(Qt::NoBrush);
    painter->drawRect(r.adjusted(0.5, 0.5, -0.5, -0.5));
    painter->restore();
}

void BoardCanvas::mousePressEvent(QMouseEvent* event) {
    if (!bridge_ || event->button() != Qt::LeftButton) return;
    if (bridge_->presenting()) {
        bridge_->togglePresent();
        return;
    }
    QPoint pt = toBoardCoords(event->position());
    drawing_ = true;
    last_pt_ = pt;
    bridge_->localStartStroke(pt.x(), pt.y());
    event->accept();
}

void BoardCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (!bridge_ || !drawing_) return;
    QPoint pt = toBoardCoords(event->position());
    if (pt == last_pt_) return;
    last_pt_ = pt;
    bridge_->localMoveStroke(pt.x(), pt.y());
    event->accept();
}

void BoardCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (!bridge_ || !drawing_) return;
    drawing_ = false;
    QPoint pt = toBoardCoords(event->position());
    if (pt != last_pt_) bridge_->localMoveStroke(pt.x(), pt.y());
    bridge_->localEndStroke();
    event->accept();
}

void BoardCanvas::wheelEvent(QWheelEvent* event) {
    if (!bridge_ || bridge_->presenting()) return;
    if (event->modifiers() & Qt::ControlModifier) {
        double factor = std::exp(event->angleDelta().y() * 0.002);
        bridge_->setZoom(bridge_->zoom() * factor);
        event->accept();
    } else if (bridge_->zoom() > 1.0) {
        pan_ += QPointF(event->angleDelta().x() * 0.5, event->angleDelta().y() * 0.5);
        update();
        event->accept();
    }
}

}  // namespace doodle::ui
