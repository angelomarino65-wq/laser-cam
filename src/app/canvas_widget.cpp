#include "app/canvas_widget.hpp"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <algorithm>
#include <cmath>
#include <limits>

CanvasWidget::CanvasWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(520, 360);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
}

void CanvasWidget::setPaths(std::vector<laser::Path> paths) {
    paths_ = std::move(paths);
    selectedNode_.reset();
    update();
}

void CanvasWidget::scalePaths(double scale) {
    for (laser::Path& path : paths_) {
        for (QPointF& point : path.points) {
            point *= scale;
        }
    }
    update();
    emit geometryChanged();
}

void CanvasWidget::setImage(const QImage& image, double dpi) {
    image_ = image;
    imageDpi_ = dpi > 0.0 ? dpi : 96.0;
    update();
}

QRectF CanvasWidget::boardRect() const {
    constexpr double margin = 28.0;
    const double scale = std::min((width() - margin * 2.0) / boardWidthMm_,
                                  (height() - margin * 2.0) / boardHeightMm_);
    const QSizeF size(boardWidthMm_ * scale, boardHeightMm_ * scale);
    return QRectF((width() - size.width()) / 2.0,
                  (height() - size.height()) / 2.0,
                  size.width(), size.height());
}

QPointF CanvasWidget::toScreen(const QPointF& point) const {
    const QRectF board = boardRect();
    const double scale = board.width() / boardWidthMm_;
    return {board.left() + point.x() * scale,
            board.bottom() - point.y() * scale};
}

QPointF CanvasWidget::toWorld(const QPointF& point) const {
    const QRectF board = boardRect();
    const double scale = board.width() / boardWidthMm_;
    return {(point.x() - board.left()) / scale,
            (board.bottom() - point.y()) / scale};
}

void CanvasWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(35, 39, 45));

    const QRectF board = boardRect();
    painter.fillRect(board, QColor(250, 250, 248));
    painter.setPen(QPen(QColor(210, 214, 218), 1));
    const double scale = board.width() / boardWidthMm_;
    for (int x = 0; x <= static_cast<int>(boardWidthMm_); x += 10) {
        const double px = board.left() + x * scale;
        painter.drawLine(QPointF(px, board.top()), QPointF(px, board.bottom()));
    }
    for (int y = 0; y <= static_cast<int>(boardHeightMm_); y += 10) {
        const double py = board.bottom() - y * scale;
        painter.drawLine(QPointF(board.left(), py), QPointF(board.right(), py));
    }
    painter.setPen(QPen(QColor(72, 78, 84), 1));
    painter.drawRect(board);
    painter.setPen(QColor(220, 224, 228));
    painter.drawText(QPointF(board.left(), board.top() - 8),
                     QStringLiteral("Work area 300 × 200 mm"));

    painter.save();
    painter.setClipRect(board);
    if (!image_.isNull()) {
        const double mmPerPixel = 25.4 / imageDpi_;
        const QPointF topLeft = toScreen(QPointF(0.0, image_.height() * mmPerPixel));
        const QPointF bottomRight = toScreen(QPointF(image_.width() * mmPerPixel, 0.0));
        painter.setOpacity(0.28);
        painter.drawImage(QRectF(topLeft, bottomRight).normalized(), image_);
        painter.setOpacity(1.0);
    }

    painter.setPen(QPen(QColor(0, 145, 220), 1.8));
    painter.setBrush(Qt::NoBrush);
    for (const laser::Path& path : paths_) {
        if (path.points.size() < 2) {
            continue;
        }
        QPainterPath line;
        line.moveTo(toScreen(path.points.front()));
        for (std::size_t i = 1; i < path.points.size(); ++i) {
            line.lineTo(toScreen(path.points[i]));
        }
        if (path.closed) {
            line.closeSubpath();
        }
        painter.drawPath(line);
        for (std::size_t i = 0; i < path.points.size(); ++i) {
            const QPointF point = toScreen(path.points[i]);
            painter.setBrush(selectedNode_ &&
                                     selectedNode_->first < paths_.size() &&
                                     selectedNode_->first ==
                                         static_cast<std::size_t>(&path - paths_.data()) &&
                                     selectedNode_->second == i
                                 ? QColor(245, 130, 35)
                                 : QColor(255, 255, 255));
            painter.drawEllipse(point, 3.5, 3.5);
        }
    }
    painter.restore();
}

std::optional<std::pair<std::size_t, std::size_t>> CanvasWidget::nearestNode(
    const QPointF& position, double maximumDistance) const {
    double nearest = maximumDistance;
    std::optional<std::pair<std::size_t, std::size_t>> result;
    for (std::size_t pathIndex = 0; pathIndex < paths_.size(); ++pathIndex) {
        for (std::size_t nodeIndex = 0;
             nodeIndex < paths_[pathIndex].points.size(); ++nodeIndex) {
            const QPointF delta = toScreen(paths_[pathIndex].points[nodeIndex]) -
                                  position;
            const double distance = std::hypot(delta.x(), delta.y());
            if (distance < nearest) {
                nearest = distance;
                result = std::pair{pathIndex, nodeIndex};
            }
        }
    }
    return result;
}

void CanvasWidget::addNodeNear(const QPointF& position) {
    if (paths_.empty()) {
        return;
    }
    const QPointF world = toWorld(position);
    double nearest = std::numeric_limits<double>::max();
    std::size_t bestPath = 0;
    std::size_t bestSegment = 0;
    double bestT = 0.0;
    for (std::size_t pathIndex = 0; pathIndex < paths_.size(); ++pathIndex) {
        const laser::Path& path = paths_[pathIndex];
        const std::size_t segmentCount = path.closed ? path.points.size()
                                                     : path.points.size() - 1;
        for (std::size_t i = 0; i < segmentCount; ++i) {
            const QPointF start = path.points[i];
            const QPointF end = path.points[(i + 1) % path.points.size()];
            const QPointF segment = end - start;
            const double lengthSquared = QPointF::dotProduct(segment, segment);
            const double t = lengthSquared > 0.0
                                 ? std::clamp(QPointF::dotProduct(world - start, segment) /
                                                  lengthSquared,
                                              0.0, 1.0)
                                 : 0.0;
            const QPointF projected = start + segment * t;
            const QPointF delta = toScreen(projected) - position;
            const double distance = std::hypot(delta.x(), delta.y());
            if (distance < nearest) {
                nearest = distance;
                bestPath = pathIndex;
                bestSegment = i;
                bestT = t;
            }
        }
    }
    if (nearest > 18.0) {
        return;
    }
    const laser::Path& path = paths_[bestPath];
    const QPointF start = path.points[bestSegment];
    const QPointF end = path.points[(bestSegment + 1) % path.points.size()];
    paths_[bestPath].points.insert(
        paths_[bestPath].points.begin() + static_cast<std::ptrdiff_t>(bestSegment + 1),
        start + (end - start) * bestT);
    selectedNode_ = std::pair{bestPath, bestSegment + 1};
    update();
    emit geometryChanged();
}

void CanvasWidget::mousePressEvent(QMouseEvent* event) {
    setFocus();
    if (event->button() == Qt::LeftButton &&
        event->modifiers().testFlag(Qt::ShiftModifier)) {
        addNodeNear(event->position());
        return;
    }
    if (event->button() == Qt::LeftButton) {
        selectedNode_ = nearestNode(event->position(), 12.0);
        dragging_ = selectedNode_.has_value();
        update();
    }
}

void CanvasWidget::mouseMoveEvent(QMouseEvent* event) {
    if (!dragging_ || !selectedNode_) {
        return;
    }
    QPointF point = toWorld(event->position());
    point.setX(std::clamp(point.x(), 0.0, boardWidthMm_));
    point.setY(std::clamp(point.y(), 0.0, boardHeightMm_));
    paths_[selectedNode_->first].points[selectedNode_->second] = point;
    update();
    emit geometryChanged();
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent*) {
    dragging_ = false;
}

void CanvasWidget::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Delete && selectedNode_) {
        laser::Path& path = paths_[selectedNode_->first];
        if (path.points.size() > (path.closed ? 3U : 2U)) {
            path.points.erase(path.points.begin() +
                              static_cast<std::ptrdiff_t>(selectedNode_->second));
            selectedNode_.reset();
            update();
            emit geometryChanged();
        }
        return;
    }
    QWidget::keyPressEvent(event);
}
