#define MA_IMPLEMENTATION
#include "miniaudio.h"
#include "AudioPlayer.h"
#include <QFileInfo>
#include <algorithm>

struct AudioPlayer::Impl {
    ma_engine engine;
    ma_sound sound;
    bool hasSound = false;
    bool inited = false;
    float volume = 0.8f;
    float speed = 1.0f;
    QString file;
    bool wasPlaying = false;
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
    d->wasPlaying = false;
    if (path.isEmpty()) return;
    if (ma_sound_init_from_file(&d->engine, path.toUtf8().constData(),
                                MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_ASYNC, NULL, NULL, &d->sound) == MA_SUCCESS) {
        d->hasSound = true;
        ma_sound_set_volume(&d->sound, d->volume);
        ma_sound_set_pitch(&d->sound, d->speed);
    }
}

void AudioPlayer::play() {
    if (!d->hasSound) return;
    ma_sound_start(&d->sound);
    d->wasPlaying = true;
}

void AudioPlayer::pause() {
    if (!d->hasSound) return;
    ma_sound_stop(&d->sound);
    d->wasPlaying = false;
}

void AudioPlayer::stop() {
    if (!d->hasSound) return;
    ma_sound_stop(&d->sound);
    ma_sound_seek_to_pcm_frame(&d->sound, 0);
    d->wasPlaying = false;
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

double AudioPlayer::durationSec() const {
    if (!d->hasSound) return 0.0;
    ma_uint64 len = 0;
    if (ma_sound_get_length_in_pcm_frames(&d->sound, &len) != MA_SUCCESS || len == 0)
        return 0.0;
    const ma_uint32 sr = ma_engine_get_sample_rate(&d->engine);
    if (sr == 0) return 0.0;
    return static_cast<double>(len) / static_cast<double>(sr);
}

double AudioPlayer::positionSec() const {
    if (!d->hasSound) return 0.0;
    ma_uint64 cur = 0;
    if (ma_sound_get_cursor_in_pcm_frames(&d->sound, &cur) != MA_SUCCESS)
        return 0.0;
    const ma_uint32 sr = ma_engine_get_sample_rate(&d->engine);
    if (sr == 0) return 0.0;
    return static_cast<double>(cur) / static_cast<double>(sr);
}

double AudioPlayer::progress() const {
    const double dur = durationSec();
    if (dur <= 0.0) return 0.0;
    double r = positionSec() / dur;
    if (r < 0.0) r = 0.0;
    if (r > 1.0) r = 1.0;
    return r;
}

void AudioPlayer::seekRatio(double ratio) {
    if (!d->hasSound) return;
    if (ratio < 0.0) ratio = 0.0;
    if (ratio > 1.0) ratio = 1.0;
    ma_uint64 len = 0;
    if (ma_sound_get_length_in_pcm_frames(&d->sound, &len) != MA_SUCCESS || len == 0)
        return;
    const ma_uint64 frame = static_cast<ma_uint64>(ratio * static_cast<double>(len));
    ma_sound_seek_to_pcm_frame(&d->sound, frame);
}
