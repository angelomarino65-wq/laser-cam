#pragma once

#include "app/grbl_controller.hpp"
#include "core/bitmap_tracer.hpp"
#include "core/gcode.hpp"

#include <QMainWindow>
#include <QFutureWatcher>
#include <QString>

class CanvasWidget;
class QCheckBox;
class QDoubleSpinBox;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void importImage();
    void traceImage();
    void saveGcode();
    void connectGrbl();
    void streamGcode();

private:
    void appendLog(const QString& text);
    laser::Layer currentLayer() const;

    CanvasWidget* canvas_ = nullptr;
    QPushButton* importButton_ = nullptr;
    QPushButton* traceButton_ = nullptr;
    QSpinBox* threshold_ = nullptr;
    QSpinBox* minimumComponent_ = nullptr;
    QSpinBox* power_ = nullptr;
    QSpinBox* passes_ = nullptr;
    QDoubleSpinBox* dpi_ = nullptr;
    QDoubleSpinBox* feed_ = nullptr;
    QDoubleSpinBox* jogDistance_ = nullptr;
    QDoubleSpinBox* jogFeed_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    QCheckBox* invert_ = nullptr;
    QCheckBox* dynamicMode_ = nullptr;
    GrblController grbl_;
    QImage importedImage_;
    double geometryDpi_ = 96.0;
    QFutureWatcher<laser::TraceResult> traceWatcher_;
};
