#include "core/bitmap_tracer.hpp"

#include <QPainter>
#include <QPoint>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

namespace laser {
namespace {

struct Vertex {
    int x;
    int y;
    bool operator==(const Vertex&) const = default;
};

struct VertexHash {
    std::size_t operator()(const Vertex& vertex) const noexcept {
        const auto x = static_cast<std::uint32_t>(vertex.x);
        const auto y = static_cast<std::uint32_t>(vertex.y);
        return (static_cast<std::size_t>(x) << 32U) ^ y;
    }
};

struct Edge {
    Vertex start;
    Vertex end;
    bool used = false;
};

using EdgeMap = std::unordered_map<Vertex, std::vector<std::size_t>, VertexHash>;

bool foreground(const QImage& grayscale, int x, int y,
                const TraceOptions& options) {
    const int value = qGray(grayscale.pixel(x, y));
    return options.invert ? value >= options.threshold : value < options.threshold;
}

void addEdge(std::vector<Edge>& edges, EdgeMap& outgoing,
             Vertex start, Vertex end) {
    const std::size_t index = edges.size();
    edges.push_back({start, end, false});
    outgoing[start].push_back(index);
}

} // namespace

TraceResult traceBitmap(const QImage& image, const TraceOptions& options) {
    if (image.isNull()) {
        return {{}, QStringLiteral("The source image is empty.")};
    }
    if (options.dpi <= 0.0 || options.minimumComponentPixels < 1 ||
        options.threshold < 0 || options.threshold > 255 ||
        options.simplifyTolerancePixels < 0.0) {
        return {{}, QStringLiteral("Trace settings are outside their valid range.")};
    }

    QImage opaque(image.size(), QImage::Format_RGB32);
    opaque.fill(Qt::white);
    {
        QPainter painter(&opaque);
        painter.drawImage(0, 0, image);
    }
    const QImage grayscale = opaque.convertToFormat(QImage::Format_Grayscale8);
    const int width = grayscale.width();
    const int height = grayscale.height();
    std::vector<std::uint8_t> mask(static_cast<std::size_t>(width) * height, 0);
    std::vector<std::uint8_t> visited(mask.size(), 0);
    const auto at = [width](int x, int y) {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
               static_cast<std::size_t>(x);
    };
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            mask[at(x, y)] = foreground(grayscale, x, y, options) ? 1 : 0;
        }
    }

    const int dx[] = {1, -1, 0, 0};
    const int dy[] = {0, 0, 1, -1};
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!mask[at(x, y)] || visited[at(x, y)]) {
                continue;
            }
            std::vector<QPoint> component;
            std::vector<QPoint> stack{{x, y}};
            visited[at(x, y)] = 1;
            while (!stack.empty()) {
                const QPoint current = stack.back();
                stack.pop_back();
                component.push_back(current);
                for (int direction = 0; direction < 4; ++direction) {
                    const int nx = current.x() + dx[direction];
                    const int ny = current.y() + dy[direction];
                    if (nx >= 0 && nx < width && ny >= 0 && ny < height &&
                        mask[at(nx, ny)] && !visited[at(nx, ny)]) {
                        visited[at(nx, ny)] = 1;
                        stack.emplace_back(nx, ny);
                    }
                }
            }
            if (static_cast<int>(component.size()) < options.minimumComponentPixels) {
                for (const QPoint& pixel : component) {
                    mask[at(pixel.x(), pixel.y())] = 0;
                }
            }
        }
    }

    std::vector<Edge> edges;
    EdgeMap outgoing;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!mask[at(x, y)]) {
                continue;
            }
            if (y == 0 || !mask[at(x, y - 1)]) {
                addEdge(edges, outgoing, {x, y}, {x + 1, y});
            }
            if (x == width - 1 || !mask[at(x + 1, y)]) {
                addEdge(edges, outgoing, {x + 1, y}, {x + 1, y + 1});
            }
            if (y == height - 1 || !mask[at(x, y + 1)]) {
                addEdge(edges, outgoing, {x + 1, y + 1}, {x, y + 1});
            }
            if (x == 0 || !mask[at(x - 1, y)]) {
                addEdge(edges, outgoing, {x, y + 1}, {x, y});
            }
        }
    }

    const double mmPerPixel = 25.4 / options.dpi;
    std::vector<Path> paths;
    for (std::size_t seed = 0; seed < edges.size(); ++seed) {
        if (edges[seed].used) {
            continue;
        }
        Path path;
        Vertex current = edges[seed].start;
        const Vertex first = current;
        std::size_t edgeIndex = seed;
        bool closed = false;
        for (std::size_t count = 0; count <= edges.size(); ++count) {
            Edge& edge = edges[edgeIndex];
            if (edge.used) {
                break;
            }
            edge.used = true;
            path.points.emplace_back(current.x * mmPerPixel,
                                     (height - current.y) * mmPerPixel);
            current = edge.end;
            if (current == first) {
                closed = true;
                break;
            }

            const auto found = outgoing.find(current);
            if (found == outgoing.end()) {
                break;
            }
            const auto next = std::find_if(found->second.begin(), found->second.end(),
                                           [&edges](std::size_t index) {
                                               return !edges[index].used;
                                           });
            if (next == found->second.end()) {
                break;
            }
            edgeIndex = *next;
        }
        if (closed && path.points.size() >= 3) {
            path.closed = true;
            path = simplifyPath(path, options.simplifyTolerancePixels * mmPerPixel);
            if (path.points.size() >= 3) {
                paths.push_back(std::move(path));
            }
        }
    }
    return {std::move(paths), {}};
}

} // namespace laser
