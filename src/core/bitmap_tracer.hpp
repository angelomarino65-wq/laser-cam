#pragma once

#include "core/geometry.hpp"

#include <QImage>
#include <QString>
#include <vector>

namespace laser {

struct TraceOptions {
    int threshold = 128;
    bool invert = false;
    int minimumComponentPixels = 4;
    double dpi = 96.0;
    double simplifyTolerancePixels = 1.0;
};

struct TraceResult {
    std::vector<Path> paths;
    QString error;
    explicit operator bool() const { return error.isEmpty(); }
};

TraceResult traceBitmap(const QImage& image, const TraceOptions& options);

} // namespace laser
