#pragma once

#include "core/geometry.hpp"

#include <QImage>
#include <QWidget>
#include <optional>
#include <vector>

class CanvasWidget final : public QWidget {
    Q_OBJECT

public:
    explicit CanvasWidget(QWidget* parent = nullptr);
    void setPaths(std::vector<laser::Path> paths);
    void scalePaths(double scale);
    const std::vector<laser::Path>& paths() const { return paths_; }
    void setImage(const QImage& image, double dpi);

signals:
    void geometryChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    QPointF toScreen(const QPointF& point) const;
    QPointF toWorld(const QPointF& point) const;
    QRectF boardRect() const;
    std::optional<std::pair<std::size_t, std::size_t>> nearestNode(
        const QPointF& position, double maximumDistance) const;
    void addNodeNear(const QPointF& position);

    std::vector<laser::Path> paths_;
    QImage image_;
    double imageDpi_ = 96.0;
    double boardWidthMm_ = 300.0;
    double boardHeightMm_ = 200.0;
    std::optional<std::pair<std::size_t, std::size_t>> selectedNode_;
    bool dragging_ = false;
};
