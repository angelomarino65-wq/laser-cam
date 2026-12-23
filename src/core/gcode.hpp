#pragma once

#include "core/geometry.hpp"

#include <QString>
#include <vector>

namespace laser {

struct GcodeOptions {
    WorkArea workArea;
};

struct GcodeResult {
    QString program;
    QString error;
    explicit operator bool() const { return error.isEmpty(); }
};

GcodeResult compileGcode(const std::vector<Path>& paths, const Layer& layer,
                         const GcodeOptions& options);

} // namespace laser
