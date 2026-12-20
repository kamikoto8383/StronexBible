#define MA_IMPLEMENTATION
#include "miniaudio.h"
#include "AudioPlayer.h"
#include <QFileInfo>

struct AudioPlayer::Impl {
    ma_engine engine;
    ma_sound sound;
    bool hasSound = false;
    bool inited = false;
    float volume = 0.8f;
    float speed = 1.0f;
    QString file;
};

AudioPlayer::AudioPlayer(QObject *parent) : QObject(parent) {
    d = new Impl();
    if (ma_engine_init(NULL, &d->engine) == MA_SUCCESS) {
        d->inited = true;
    }
}

AudioPlayer::~AudioPlayer() {
    if (d->hasSound) ma_sound_uninit(&d->sound);
    if (d->inited) ma_engine_uninit(&d->engine);
    delete d;
}

void AudioPlayer::setFile(const QString &path) {
    if (!d->inited) return;
    if (d->hasSound) { ma_sound_uninit(&d->sound); d->hasSound = false; }
    d->file = path;
    if (path.isEmpty()) return;
    if (ma_sound_init_from_file(&d->engine, path.toUtf8().constData(), MA_SOUND_FLAG_DECODE, NULL, NULL, &d->sound) == MA_SUCCESS) {
        d->hasSound = true;
        ma_sound_set_volume(&d->sound, d->volume);
        ma_sound_set_pitch(&d->sound, d->speed);
    }
}

void AudioPlayer::play() {
    if (d->hasSound) ma_sound_start(&d->sound);
}

void AudioPlayer::pause() {
    if (d->hasSound) ma_sound_stop(&d->sound);
}

void AudioPlayer::stop() {
    if (d->hasSound) { ma_sound_stop(&d->sound); ma_sound_seek_to_pcm_frame(&d->sound, 0); }
}

void AudioPlayer::setVolume(float v) {
    d->volume = v;
    if (d->hasSound) ma_sound_set_volume(&d->sound, v);
}

void AudioPlayer::setSpeed(float s) {
    d->speed = s;
    if (d->hasSound) ma_sound_set_pitch(&d->sound, s);
}

bool AudioPlayer::isPlaying() const {
    return d->hasSound && ma_sound_is_playing(&d->sound);
}