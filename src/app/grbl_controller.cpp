#include "app/grbl_controller.hpp"

#include <QSerialPortInfo>

GrblController::GrblController(QObject* parent) : QObject(parent) {
    watchdog_.setSingleShot(true);
    watchdog_.setInterval(10000);
    connect(&watchdog_, &QTimer::timeout, this, [this] {
        if (!streaming_ || paused_ || inFlightBytes_.isEmpty()) {
            return;
        }
        streaming_ = false;
        paused_ = false;
        pending_.clear();
        inFlightBytes_.clear();
        inFlightCount_ = 0;
        sendRealtime('!');
        emit message(QStringLiteral("GRBL acknowledgement timeout: feed hold requested. "
                                   "Verify the machine and hardware laser interlock."));
    });
    connect(&port_, &QSerialPort::readyRead, this, &GrblController::readAvailable);
    connect(&port_, &QSerialPort::errorOccurred, this,
            [this](QSerialPort::SerialPortError error) {
                if (error == QSerialPort::NoError) {
                    return;
                }
                emit message(QStringLiteral("Serial error: %1").arg(port_.errorString()));
                if (error == QSerialPort::ResourceError) {
                    port_.close();
                    pending_.clear();
                    inFlightBytes_.clear();
                    inFlightCount_ = 0;
                    streaming_ = false;
                    paused_ = false;
                    watchdog_.stop();
                    emit connectionChanged(false);
                }
            });
}

QStringList GrblController::availablePorts() const {
    QStringList names;
    for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
        names.push_back(info.portName());
    }
    return names;
}

bool GrblController::isConnected() const {
    return port_.isOpen();
}

void GrblController::connectPort(const QString& portName) {
    if (port_.isOpen()) {
        if (streaming_) {
            sendRealtime('!');
            emit message(QStringLiteral("Streaming stopped before changing serial ports."));
        }
        streaming_ = false;
        paused_ = false;
        pending_.clear();
        inFlightBytes_.clear();
        inFlightCount_ = 0;
        watchdog_.stop();
        port_.close();
        emit connectionChanged(false);
    }
    port_.setPortName(portName);
    port_.setBaudRate(QSerialPort::Baud115200);
    port_.setDataBits(QSerialPort::Data8);
    port_.setParity(QSerialPort::NoParity);
    port_.setStopBits(QSerialPort::OneStop);
    port_.setFlowControl(QSerialPort::NoFlowControl);
    if (!port_.open(QIODevice::ReadWrite)) {
        emit message(QStringLiteral("Cannot open %1: %2")
                         .arg(portName, port_.errorString()));
        return;
    }
    receiveBuffer_.clear();
    pending_.clear();
    inFlightBytes_.clear();
    inFlightCount_ = 0;
    streaming_ = false;
    paused_ = false;
    watchdog_.stop();
    emit connectionChanged(true);
    emit message(QStringLiteral("Connected to %1 at 115200 baud.")
                     .arg(portName));
}

void GrblController::streamProgram(const QString& program) {
    if (!port_.isOpen()) {
        emit message(QStringLiteral("Connect to a GRBL controller before streaming."));
        return;
    }
    if (streaming_) {
        emit message(QStringLiteral("A job is already streaming."));
        return;
    }
    const QStringList lines = program.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    pending_.clear();
    for (const QString& line : lines) {
        const QByteArray bytes = line.trimmed().toUtf8() + '\n';
        if (bytes.size() > byteWindow_) {
            emit message(QStringLiteral("A G-code line exceeds the serial buffer window."));
            pending_.clear();
            return;
        }
        pending_.enqueue(bytes);
    }
    inFlightBytes_.clear();
    inFlightCount_ = 0;
    streaming_ = true;
    paused_ = false;
    emit message(QStringLiteral("Streaming %1 lines.")
                     .arg(pending_.size()));
    pumpQueue();
}

void GrblController::pumpQueue() {
    if (!streaming_ || paused_ || !port_.isOpen()) {
        return;
    }
    while (!pending_.isEmpty() &&
           inFlightCount_ + pending_.head().size() <= byteWindow_) {
        const QByteArray line = pending_.dequeue();
        const qint64 written = port_.write(line);
        if (written != line.size()) {
            emit message(QStringLiteral("Serial write failed: %1")
                             .arg(port_.errorString()));
            streaming_ = false;
            pending_.clear();
            inFlightBytes_.clear();
            inFlightCount_ = 0;
            watchdog_.stop();
            return;
        }
        inFlightBytes_.enqueue(line.size());
        inFlightCount_ += line.size();
    }
    if (pending_.isEmpty() && inFlightBytes_.isEmpty()) {
        streaming_ = false;
        watchdog_.stop();
        emit message(QStringLiteral("Job complete."));
    } else if (!inFlightBytes_.isEmpty() && !watchdog_.isActive()) {
        watchdog_.start();
    }
}

void GrblController::home() {
    if (!port_.isOpen() || streaming_) {
        emit message(QStringLiteral("Connect to GRBL and stop streaming before homing."));
        return;
    }
    if (port_.write("$H\n") < 0) {
        emit message(QStringLiteral("Homing command could not be sent: %1")
                         .arg(port_.errorString()));
        return;
    }
    emit message(QStringLiteral("Homing cycle requested."));
}

void GrblController::jog(double xMm, double yMm, double feedMmPerMinute) {
    if (!port_.isOpen() || streaming_) {
        emit message(QStringLiteral("Connect to GRBL and stop streaming before jogging."));
        return;
    }
    if ((!qIsFinite(xMm) || !qIsFinite(yMm) || !qIsFinite(feedMmPerMinute)) ||
        (xMm == 0.0 && yMm == 0.0) || feedMmPerMinute <= 0.0 ||
        qAbs(xMm) > 100.0 || qAbs(yMm) > 100.0 || feedMmPerMinute > 30000.0) {
        emit message(QStringLiteral("Jog step or feed is outside the allowed range."));
        return;
    }
    const QByteArray command =
        QStringLiteral("$J=G91 X%1 Y%2 F%3\n")
            .arg(xMm, 0, 'f', 3)
            .arg(yMm, 0, 'f', 3)
            .arg(feedMmPerMinute, 0, 'f', 1)
            .toUtf8();
    if (port_.write(command) != command.size()) {
        emit message(QStringLiteral("Jog command could not be sent: %1")
                         .arg(port_.errorString()));
    }
}

void GrblController::queryStatus() {
    sendRealtime('?');
}

void GrblController::readAvailable() {
    receiveBuffer_.append(port_.readAll());
    int newline = -1;
    while ((newline = receiveBuffer_.indexOf('\n')) >= 0) {
        const QByteArray line = receiveBuffer_.left(newline).trimmed();
        receiveBuffer_.remove(0, newline + 1);
        if (!line.isEmpty()) {
            processLine(line);
        }
    }
}

void GrblController::processLine(const QByteArray& line) {
    const QString text = QString::fromUtf8(line);
    emit message(QStringLiteral("GRBL: %1").arg(text));
    if (line == "ok" || line.startsWith("error:")) {
        if (!inFlightBytes_.isEmpty()) {
            inFlightCount_ -= inFlightBytes_.dequeue();
        }
        if (line.startsWith("error:")) {
            emit message(QStringLiteral("Controller rejected a G-code command."));
            streaming_ = false;
            paused_ = false;
            pending_.clear();
            inFlightBytes_.clear();
            inFlightCount_ = 0;
            watchdog_.stop();
            return;
        }
        if (!paused_ && !inFlightBytes_.isEmpty()) {
            watchdog_.start();
        }
        pumpQueue();
    } else if (line.startsWith("ALARM:")) {
        streaming_ = false;
        paused_ = false;
        pending_.clear();
        inFlightBytes_.clear();
        inFlightCount_ = 0;
        watchdog_.stop();
        emit alarmReceived(text);
        emit message(QStringLiteral("Streaming stopped because GRBL reported an alarm."));
    }
}

void GrblController::sendRealtime(char command) {
    if (port_.isOpen()) {
        if (port_.write(&command, 1) != 1) {
            emit message(QStringLiteral("Realtime command could not be sent: %1")
                             .arg(port_.errorString()));
        }
    } else {
        emit message(QStringLiteral("GRBL is not connected."));
    }
}

void GrblController::hold() {
    paused_ = streaming_;
    watchdog_.stop();
    sendRealtime('!');
    emit message(QStringLiteral("Feed hold requested. Use a hardware laser interlock."));
}

void GrblController::resume() {
    sendRealtime('~');
    if (streaming_) {
        paused_ = false;
        pumpQueue();
    }
}

void GrblController::abort() {
    sendRealtime(char(0x18));
    streaming_ = false;
    paused_ = false;
    watchdog_.stop();
    pending_.clear();
    inFlightBytes_.clear();
    inFlightCount_ = 0;
    emit message(QStringLiteral("GRBL soft reset requested; verify machine state before reuse."));
}
