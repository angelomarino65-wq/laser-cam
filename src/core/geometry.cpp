#include "core/geometry.hpp"

#include <algorithm>
#include <cmath>

namespace laser {
namespace {

void simplifyRange(const std::vector<QPointF>& points, std::size_t first,
                   std::size_t last, double toleranceSquared,
                   std::vector<bool>& keep) {
    if (last <= first + 1) {
        return;
    }

    const QPointF start = points[first];
    const QPointF end = points[last];
    double maxDistanceSquared = 0.0;
    std::size_t farthest = first;
    for (std::size_t i = first + 1; i < last; ++i) {
        const double distance = distanceToSegment(points[i], start, end);
        if (distance * distance > maxDistanceSquared) {
            maxDistanceSquared = distance * distance;
            farthest = i;
        }
    }

    if (maxDistanceSquared > toleranceSquared) {
        keep[farthest] = true;
        simplifyRange(points, first, farthest, toleranceSquared, keep);
        simplifyRange(points, farthest, last, toleranceSquared, keep);
    }
}

std::vector<QPointF> simplifyOpen(const std::vector<QPointF>& points,
                                  double toleranceSquared) {
    if (points.size() < 3) {
        return points;
    }
    std::vector<bool> keep(points.size(), false);
    keep.front() = true;
    keep.back() = true;
    simplifyRange(points, 0, points.size() - 1, toleranceSquared, keep);
    std::vector<QPointF> result;
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (keep[i]) {
            result.push_back(points[i]);
        }
    }
    return result;
}

} // namespace

double distanceToSegment(const QPointF& point, const QPointF& start,
                         const QPointF& end) {
    const QPointF segment = end - start;
    const double lengthSquared = QPointF::dotProduct(segment, segment);
    if (lengthSquared <= 1e-18) {
        return std::hypot(point.x() - start.x(), point.y() - start.y());
    }
    const QPointF relative = point - start;
    const double t = std::clamp(QPointF::dotProduct(relative, segment) /
                                    lengthSquared,
                                0.0, 1.0);
    const QPointF nearest = start + segment * t;
    return std::hypot(point.x() - nearest.x(), point.y() - nearest.y());
}

Path simplifyPath(const Path& path, double tolerance) {
    if (path.points.size() < 3 || tolerance <= 0.0) {
        return path;
    }

    Path result;
    result.closed = path.closed;
    const double toleranceSquared = tolerance * tolerance;
    if (!path.closed) {
        result.points = simplifyOpen(path.points, toleranceSquared);
        return result;
    }

    std::vector<QPointF> points = path.points;
    if (points.front() == points.back()) {
        points.pop_back();
    }
    if (points.size() < 3) {
        return path;
    }

    std::size_t farthest = 1;
    double farthestDistance = 0.0;
    for (std::size_t i = 1; i < points.size(); ++i) {
        const QPointF delta = points[i] - points.front();
        const double distance = QPointF::dotProduct(delta, delta);
        if (distance > farthestDistance) {
            farthestDistance = distance;
            farthest = i;
        }
    }

    std::vector<QPointF> firstArc(points.begin(), points.begin() +
                                                    static_cast<std::ptrdiff_t>(farthest + 1));
    std::vector<QPointF> secondArc(points.begin() +
                                       static_cast<std::ptrdiff_t>(farthest),
                                   points.end());
    secondArc.push_back(points.front());
    result.points = simplifyOpen(firstArc, toleranceSquared);
    const std::vector<QPointF> simplifiedSecond =
        simplifyOpen(secondArc, toleranceSquared);
    for (std::size_t i = 1; i + 1 < simplifiedSecond.size(); ++i) {
        result.points.push_back(simplifiedSecond[i]);
    }
    bool removedPoint = true;
    while (removedPoint && result.points.size() > 3) {
        removedPoint = false;
        for (std::size_t i = 0; i < result.points.size(); ++i) {
            const QPointF& previous =
                result.points[(i + result.points.size() - 1) % result.points.size()];
            const QPointF& current = result.points[i];
            const QPointF& next = result.points[(i + 1) % result.points.size()];
            if (distanceToSegment(current, previous, next) <= tolerance) {
                result.points.erase(result.points.begin() +
                                    static_cast<std::ptrdiff_t>(i));
                removedPoint = true;
                break;
            }
        }
    }
    return result;
}

} // namespace laser
