#include "core/bitmap_tracer.hpp"
#include "core/gcode.hpp"
#include "core/geometry.hpp"

#include <QImage>
#include <QtTest>

class CoreTests final : public QObject {
    Q_OBJECT

private slots:
    void tracesRectangleAndPreservesHole() {
        QImage image(12, 12, QImage::Format_RGB32);
        image.fill(Qt::white);
        for (int y = 2; y < 10; ++y) {
            for (int x = 2; x < 10; ++x) {
                if (x < 5 || x > 6 || y < 5 || y > 6) {
                    image.setPixelColor(x, y, Qt::black);
                }
            }
        }
        laser::TraceOptions options;
        options.dpi = 25.4;
        options.minimumComponentPixels = 1;
        options.simplifyTolerancePixels = 0.25;
        const laser::TraceResult result = laser::traceBitmap(image, options);
        QVERIFY2(result, qPrintable(result.error));
        QCOMPARE(result.paths.size(), std::size_t(2));
        for (const auto& path : result.paths) {
            QVERIFY(path.closed);
            QCOMPARE(path.points.size(), std::size_t(4));
        }
    }

    void removesSmallComponentsAndConvertsDpi() {
        QImage image(8, 8, QImage::Format_RGB32);
        image.fill(Qt::white);
        image.setPixelColor(1, 1, Qt::black);
        for (int y = 4; y < 7; ++y) {
            for (int x = 4; x < 7; ++x) {
                image.setPixelColor(x, y, Qt::black);
            }
        }
        laser::TraceOptions options;
        options.dpi = 25.4;
        options.minimumComponentPixels = 2;
        options.simplifyTolerancePixels = 0.0;
        const auto result = laser::traceBitmap(image, options);
        QVERIFY(result);
        QCOMPARE(result.paths.size(), std::size_t(1));
        QCOMPARE(result.paths.front().points.front().x(), 4.0);
    }

    void treatsTransparentPixelsAsBackground() {
        QImage image(4, 4, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        image.setPixelColor(1, 1, Qt::black);
        laser::TraceOptions options;
        options.dpi = 25.4;
        options.minimumComponentPixels = 1;
        options.simplifyTolerancePixels = 0.0;
        const auto result = laser::traceBitmap(image, options);
        QVERIFY(result);
        QCOMPARE(result.paths.size(), std::size_t(1));
        QCOMPARE(result.paths.front().points.size(), std::size_t(4));
    }

    void gcodeChecksBoundsAndUsesLayerSettings() {
        laser::Path path{{{10.0, 15.0}, {20.0, 15.0}, {20.0, 25.0}}, true};
        laser::Layer layer;
        layer.power = 321;
        layer.feedMmPerMinute = 750.0;
        layer.passes = 2;
        layer.dynamicMode = false;
        const auto result = laser::compileGcode({path}, layer,
                                                {{100.0, 100.0}});
        QVERIFY(result);
        QVERIFY(result.program.contains(QStringLiteral("M3 S321")));
        QVERIFY(result.program.contains(QStringLiteral("G1 F750.000")));
        QCOMPARE(result.program.count(QStringLiteral("M3 S321")), 2);

        path.points[1].setX(101.0);
        const auto rejected = laser::compileGcode({path}, layer,
                                                  {{100.0, 100.0}});
        QVERIFY(!rejected);
        QVERIFY(rejected.error.contains(QStringLiteral("work area")));

        const auto empty = laser::compileGcode({}, layer, {{100.0, 100.0}});
        QVERIFY(!empty);
    }

    void simplifiesStraightLines() {
        laser::Path path{{{0, 0}, {1, 0.01}, {2, 0}, {3, 0}}, false};
        const auto simplified = laser::simplifyPath(path, 0.1);
        QCOMPARE(simplified.points.size(), std::size_t(2));
    }
};

QTEST_GUILESS_MAIN(CoreTests)
#include "core_tests.moc"
