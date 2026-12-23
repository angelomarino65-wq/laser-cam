#pragma once

#include <QPointF>
#include <QString>
#include <vector>

namespace laser {

struct Path {
    std::vector<QPointF> points;
    bool closed = true;
};

struct Layer {
    QString name = QStringLiteral("Cut");
    int power = 500;
    double feedMmPerMinute = 600.0;
    int passes = 1;
    bool dynamicMode = true;
};

struct WorkArea {
    double widthMm = 300.0;
    double heightMm = 200.0;
};

double distanceToSegment(const QPointF& point, const QPointF& start,
                         const QPointF& end);
Path simplifyPath(const Path& path, double tolerance);

} // namespace laser
