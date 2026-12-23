#include "core/gcode.hpp"

#include <QByteArray>
#include <QTextStream>
#include <cmath>

namespace laser {
namespace {

bool inside(const QPointF& point, const WorkArea& area) {
    return std::isfinite(point.x()) && std::isfinite(point.y()) &&
           point.x() >= 0.0 && point.y() >= 0.0 &&
           point.x() <= area.widthMm && point.y() <= area.heightMm;
}

QString coordinate(double value) {
    return QString::number(value, 'f', 3);
}

} // namespace

GcodeResult compileGcode(const std::vector<Path>& paths, const Layer& layer,
                         const GcodeOptions& options) {
    if (options.workArea.widthMm <= 0.0 || options.workArea.heightMm <= 0.0) {
        return {{}, QStringLiteral("Work area dimensions must be positive.")};
    }
    if (layer.power < 0 || layer.power > 1000 ||
        !std::isfinite(layer.feedMmPerMinute) || layer.feedMmPerMinute <= 0.0 ||
        layer.passes < 1) {
        return {{}, QStringLiteral("Layer power, feed or pass count is invalid.")};
    }
    if (paths.empty()) {
        return {{}, QStringLiteral("There are no paths to compile.")};
    }
    for (const Path& path : paths) {
        if (path.points.size() < 2) {
            return {{}, QStringLiteral("Every path must contain at least two points.")};
        }
        for (const QPointF& point : path.points) {
            if (!inside(point, options.workArea)) {
                return {{}, QStringLiteral("A path exceeds the configured work area.")};
            }
        }
    }

    QString program;
    QTextStream out(&program);
    out << "G21\nG90\nM5\n";
    for (const Path& path : paths) {
        for (int pass = 0; pass < layer.passes; ++pass) {
            const QPointF& start = path.points.front();
            out << "G0 X" << coordinate(start.x()) << " Y"
                << coordinate(start.y()) << '\n';
            out << (layer.dynamicMode ? "M4" : "M3") << " S" << layer.power << '\n';
            out << "G1 F" << coordinate(layer.feedMmPerMinute) << '\n';
            for (std::size_t i = 1; i < path.points.size(); ++i) {
                const QPointF& point = path.points[i];
                out << "G1 X" << coordinate(point.x()) << " Y"
                    << coordinate(point.y()) << '\n';
            }
            if (path.closed && path.points.back() != start) {
                out << "G1 X" << coordinate(start.x()) << " Y"
                    << coordinate(start.y()) << '\n';
            }
            out << "M5\n";
        }
    }
    out << "M5\n";
    return {program, {}};
}

} // namespace laser
