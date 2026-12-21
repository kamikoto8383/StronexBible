#pragma once
#include <QString>
#include <QObject>

class AudioPlayer : public QObject {
    Q_OBJECT
public:
    explicit AudioPlayer(QObject *parent = nullptr);
    ~AudioPlayer();
    void setFile(const QString &path);
    void play();
    void pause();
    void stop();
    void setVolume(float v);
    void setSpeed(float s);
    bool isPlaying() const;
    /** Длительность в секундах; 0 если неизвестна. */
    double durationSec() const;
    /** Текущая позиция в секундах. */
    double positionSec() const;
    /** 0..1 прогресс. */
    double progress() const;
    void seekRatio(double ratio); // 0..1
signals:
    void finished();
private:
    struct Impl;
    Impl *d;
};
