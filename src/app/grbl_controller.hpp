#pragma once

#include <QObject>
#include <QQueue>
#include <QSerialPort>
#include <QStringList>
#include <QTimer>

class GrblController final : public QObject {
    Q_OBJECT

public:
    explicit GrblController(QObject* parent = nullptr);
    QStringList availablePorts() const;
    bool isConnected() const;
    void connectPort(const QString& portName);
    void streamProgram(const QString& program);
    void home();
    void jog(double xMm, double yMm, double feedMmPerMinute);
    void queryStatus();
    void hold();
    void resume();
    void abort();

signals:
    void message(const QString& text);
    void connectionChanged(bool connected);
    void alarmReceived(const QString& alarm);

private slots:
    void readAvailable();

private:
    void processLine(const QByteArray& line);
    void pumpQueue();
    void sendRealtime(char command);

    QSerialPort port_;
    QByteArray receiveBuffer_;
    QQueue<QByteArray> pending_;
    QQueue<int> inFlightBytes_;
    int inFlightCount_ = 0;
    int byteWindow_ = 120;
    bool streaming_ = false;
    bool paused_ = false;
    QTimer watchdog_;
};
