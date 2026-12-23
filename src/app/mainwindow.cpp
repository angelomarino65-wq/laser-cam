#include "app/mainwindow.hpp"

#include "app/canvas_widget.hpp"

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QImageReader>
#include <QInputDialog>
#include <QLabel>
#include <QGridLayout>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QSvgRenderer>
#include <QVBoxLayout>
#include <QWidget>
#include <QtConcurrent/QtConcurrentRun>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("Laser CAM[*] — GRBL"));
    resize(1120, 760);

    auto* root = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(root);
    auto* splitter = new QSplitter(Qt::Horizontal, root);
    auto* controls = new QWidget(splitter);
    controls->setMinimumWidth(250);
    auto* controlsLayout = new QVBoxLayout(controls);

    importButton_ = new QPushButton(QStringLiteral("Import image / SVG"), controls);
    traceButton_ = new QPushButton(QStringLiteral("Trace bitmap"), controls);
    auto* saveButton = new QPushButton(QStringLiteral("Generate / save G-code"), controls);
    controlsLayout->addWidget(importButton_);
    controlsLayout->addWidget(traceButton_);
    controlsLayout->addWidget(saveButton);

    auto* form = new QFormLayout();
    threshold_ = new QSpinBox(controls);
    threshold_->setRange(0, 255);
    threshold_->setValue(128);
    invert_ = new QCheckBox(QStringLiteral("Invert foreground"), controls);
    minimumComponent_ = new QSpinBox(controls);
    minimumComponent_->setRange(1, 1000000);
    minimumComponent_->setValue(4);
    dpi_ = new QDoubleSpinBox(controls);
    dpi_->setRange(1.0, 2400.0);
    dpi_->setValue(96.0);
    dpi_->setSuffix(QStringLiteral(" DPI"));
    power_ = new QSpinBox(controls);
    power_->setRange(0, 1000);
    power_->setValue(500);
    feed_ = new QDoubleSpinBox(controls);
    feed_->setRange(1.0, 30000.0);
    feed_->setValue(600.0);
    feed_->setSuffix(QStringLiteral(" mm/min"));
    passes_ = new QSpinBox(controls);
    passes_->setRange(1, 100);
    dynamicMode_ = new QCheckBox(QStringLiteral("Dynamic laser (M4)"), controls);
    dynamicMode_->setChecked(true);
    form->addRow(QStringLiteral("Trace threshold"), threshold_);
    form->addRow(QString(), invert_);
    form->addRow(QStringLiteral("Minimum island (px)"), minimumComponent_);
    form->addRow(QStringLiteral("Image resolution"), dpi_);
    form->addRow(QStringLiteral("Power (S)"), power_);
    form->addRow(QStringLiteral("Feed (F)"), feed_);
    form->addRow(QStringLiteral("Passes"), passes_);
    form->addRow(QString(), dynamicMode_);
    controlsLayout->addLayout(form);

    auto* connectButton = new QPushButton(QStringLiteral("Connect GRBL"), controls);
    auto* streamButton = new QPushButton(QStringLiteral("Stream job"), controls);
    auto* holdButton = new QPushButton(QStringLiteral("Feed hold"), controls);
    auto* resumeButton = new QPushButton(QStringLiteral("Resume"), controls);
    auto* abortButton = new QPushButton(QStringLiteral("Abort / reset"), controls);
    auto* homeButton = new QPushButton(QStringLiteral("Home ($H)"), controls);
    auto* statusButton = new QPushButton(QStringLiteral("Query status (?)"), controls);
    jogDistance_ = new QDoubleSpinBox(controls);
    jogDistance_->setRange(0.1, 100.0);
    jogDistance_->setValue(1.0);
    jogDistance_->setSuffix(QStringLiteral(" mm"));
    jogFeed_ = new QDoubleSpinBox(controls);
    jogFeed_->setRange(1.0, 30000.0);
    jogFeed_->setValue(600.0);
    jogFeed_->setSuffix(QStringLiteral(" mm/min"));
    auto* jogGrid = new QGridLayout();
    auto* jogUp = new QPushButton(QStringLiteral("Y+"), controls);
    auto* jogLeft = new QPushButton(QStringLiteral("X-"), controls);
    auto* jogRight = new QPushButton(QStringLiteral("X+"), controls);
    auto* jogDown = new QPushButton(QStringLiteral("Y-"), controls);
    jogGrid->addWidget(jogUp, 0, 1);
    jogGrid->addWidget(jogLeft, 1, 0);
    jogGrid->addWidget(jogRight, 1, 2);
    jogGrid->addWidget(jogDown, 2, 1);
    controlsLayout->addSpacing(12);
    controlsLayout->addWidget(connectButton);
    controlsLayout->addWidget(homeButton);
    controlsLayout->addWidget(statusButton);
    controlsLayout->addWidget(new QLabel(QStringLiteral("Jog step"), controls));
    controlsLayout->addWidget(jogDistance_);
    controlsLayout->addWidget(new QLabel(QStringLiteral("Jog feed"), controls));
    controlsLayout->addWidget(jogFeed_);
    controlsLayout->addLayout(jogGrid);
    controlsLayout->addWidget(streamButton);
    controlsLayout->addWidget(holdButton);
    controlsLayout->addWidget(resumeButton);
    controlsLayout->addWidget(abortButton);
    controlsLayout->addStretch();
    controlsLayout->addWidget(new QLabel(
        QStringLiteral("Verify bounds and test with the laser disabled. "
                       "Feed hold is not a safety interlock."), controls));

    auto* rightPanel = new QWidget(splitter);
    auto* rightLayout = new QVBoxLayout(rightPanel);
    canvas_ = new CanvasWidget(rightPanel);
    log_ = new QPlainTextEdit(rightPanel);
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(500);
    log_->setMaximumHeight(150);
    rightLayout->addWidget(canvas_, 1);
    rightLayout->addWidget(log_);
    splitter->addWidget(controls);
    splitter->addWidget(rightPanel);
    splitter->setStretchFactor(1, 1);
    rootLayout->addWidget(splitter);
    setCentralWidget(root);

    connect(importButton_, &QPushButton::clicked, this, &MainWindow::importImage);
    connect(traceButton_, &QPushButton::clicked, this, &MainWindow::traceImage);
    connect(saveButton, &QPushButton::clicked, this, &MainWindow::saveGcode);
    connect(connectButton, &QPushButton::clicked, this, &MainWindow::connectGrbl);
    connect(streamButton, &QPushButton::clicked, this, &MainWindow::streamGcode);
    connect(holdButton, &QPushButton::clicked, &grbl_, &GrblController::hold);
    connect(resumeButton, &QPushButton::clicked, &grbl_, &GrblController::resume);
    connect(abortButton, &QPushButton::clicked, &grbl_, &GrblController::abort);
    connect(homeButton, &QPushButton::clicked, &grbl_, &GrblController::home);
    connect(statusButton, &QPushButton::clicked, &grbl_, &GrblController::queryStatus);
    connect(jogLeft, &QPushButton::clicked, this, [this] {
        grbl_.jog(-jogDistance_->value(), 0.0, jogFeed_->value());
    });
    connect(jogRight, &QPushButton::clicked, this, [this] {
        grbl_.jog(jogDistance_->value(), 0.0, jogFeed_->value());
    });
    connect(jogUp, &QPushButton::clicked, this, [this] {
        grbl_.jog(0.0, jogDistance_->value(), jogFeed_->value());
    });
    connect(jogDown, &QPushButton::clicked, this, [this] {
        grbl_.jog(0.0, -jogDistance_->value(), jogFeed_->value());
    });
    connect(&grbl_, &GrblController::message, this, &MainWindow::appendLog);
    connect(&grbl_, &GrblController::alarmReceived, this,
            [this](const QString& alarm) {
                QMessageBox::warning(this, QStringLiteral("GRBL alarm"), alarm);
            });
    connect(canvas_, &CanvasWidget::geometryChanged, this,
            [this] { setWindowModified(true); });
    connect(&traceWatcher_, &QFutureWatcher<laser::TraceResult>::finished, this,
            [this] {
                importButton_->setEnabled(true);
                traceButton_->setEnabled(true);
                dpi_->setEnabled(true);
                const laser::TraceResult result = traceWatcher_.result();
                if (!result) {
                    QMessageBox::warning(this, QStringLiteral("Trace failed"),
                                         result.error);
                    return;
                }
                canvas_->setPaths(result.paths);
                geometryDpi_ = dpi_->value();
                appendLog(QStringLiteral("Trace complete: %1 contours. Shift-click adds a node; "
                                         "drag moves it; Delete removes it.")
                              .arg(result.paths.size()));
            });
    connect(dpi_, &QDoubleSpinBox::valueChanged, this, [this](double dpi) {
        if (!importedImage_.isNull()) {
            if (geometryDpi_ > 0.0) {
                canvas_->scalePaths(geometryDpi_ / dpi);
            }
            geometryDpi_ = dpi;
            canvas_->setImage(importedImage_, dpi);
        }
    });

    appendLog(QStringLiteral("Ready. Import an image, trace, inspect, then generate G-code."));
}

void MainWindow::appendLog(const QString& text) {
    log_->appendPlainText(text);
}

void MainWindow::importImage() {
    const QString filename = QFileDialog::getOpenFileName(
        this, QStringLiteral("Import artwork"), {},
        QStringLiteral("Artwork (*.png *.jpg *.jpeg *.bmp *.svg)"));
    if (filename.isEmpty()) {
        return;
    }
    QImage image;
    if (filename.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) {
        QSvgRenderer renderer(filename);
        if (!renderer.isValid()) {
            QMessageBox::warning(this, QStringLiteral("Import failed"),
                                 QStringLiteral("The SVG file could not be rendered."));
            return;
        }
        QSize size = renderer.defaultSize();
        if (!size.isValid() || size.isEmpty()) {
            size = QSize(1000, 1000);
        }
        size.scale(QSize(4096, 4096), Qt::KeepAspectRatio);
        image = QImage(size, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        QPainter painter(&image);
        renderer.render(&painter);
    } else {
        QImageReader reader(filename);
        reader.setAutoTransform(true);
        image = reader.read();
    }
    if (image.isNull()) {
        QMessageBox::warning(this, QStringLiteral("Import failed"),
                             QStringLiteral("The image could not be decoded."));
        return;
    }
    importedImage_ = image;
    canvas_->setPaths({});
    geometryDpi_ = dpi_->value();
    canvas_->setImage(image, dpi_->value());
    appendLog(QStringLiteral("Imported %1 × %2 px from %3")
                  .arg(image.width()).arg(image.height()).arg(filename));
}

void MainWindow::traceImage() {
    if (importedImage_.isNull()) {
        QMessageBox::information(this, QStringLiteral("No image"),
                                 QStringLiteral("Import a raster image or SVG first."));
        return;
    }
    laser::TraceOptions options;
    options.threshold = threshold_->value();
    options.invert = invert_->isChecked();
    options.dpi = dpi_->value();
    options.minimumComponentPixels = minimumComponent_->value();
    options.simplifyTolerancePixels = 1.0;
    const QImage source = importedImage_;
    importButton_->setEnabled(false);
    traceButton_->setEnabled(false);
    dpi_->setEnabled(false);
    traceWatcher_.setFuture(QtConcurrent::run([source, options] {
        return laser::traceBitmap(source, options);
    }));
}

laser::Layer MainWindow::currentLayer() const {
    laser::Layer layer;
    layer.power = power_->value();
    layer.feedMmPerMinute = feed_->value();
    layer.passes = passes_->value();
    layer.dynamicMode = dynamicMode_->isChecked();
    return layer;
}

void MainWindow::saveGcode() {
    const laser::GcodeResult result = laser::compileGcode(
        canvas_->paths(), currentLayer(), {{300.0, 200.0}});
    if (!result) {
        QMessageBox::warning(this, QStringLiteral("G-code validation failed"),
                             result.error);
        return;
    }
    const QString filename = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save G-code"), QStringLiteral("laser-job.gcode"),
        QStringLiteral("G-code (*.gcode *.nc *.tap)"));
    if (filename.isEmpty()) {
        return;
    }
    QFile file(filename);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("Save failed"), file.errorString());
        return;
    }
    const QByteArray bytes = result.program.toUtf8();
    if (file.write(bytes) != bytes.size()) {
        QMessageBox::warning(this, QStringLiteral("Save failed"), file.errorString());
        return;
    }
    file.close();
    appendLog(QStringLiteral("Saved validated G-code to %1").arg(filename));
}

void MainWindow::connectGrbl() {
    const QStringList ports = grbl_.availablePorts();
    if (ports.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("No serial ports"),
                                 QStringLiteral("No serial ports are available."));
        return;
    }
    bool accepted = false;
    const QString port = QInputDialog::getItem(
        this, QStringLiteral("Connect to GRBL"), QStringLiteral("Serial port"),
        ports, 0, false, &accepted);
    if (accepted) {
        grbl_.connectPort(port);
    }
}

void MainWindow::streamGcode() {
    const laser::GcodeResult result = laser::compileGcode(
        canvas_->paths(), currentLayer(), {{300.0, 200.0}});
    if (!result) {
        QMessageBox::warning(this, QStringLiteral("G-code validation failed"),
                             result.error);
        return;
    }
    if (QMessageBox::warning(
            this, QStringLiteral("Confirm machine operation"),
            QStringLiteral("Stream the validated job now? Confirm that the work area "
                           "is clear and a hardware laser interlock is active."),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    grbl_.streamProgram(result.program);
}
