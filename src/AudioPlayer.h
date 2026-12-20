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
signals:
    void finished();
private:
    struct Impl;
    Impl *d;
};