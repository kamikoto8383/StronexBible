#pragma once

#include <QObject>
#include <QtGlobal>

/** Общий фильтр прокрутки для тачпада и трекпада.
 *
 *  Колёсико мыши не трогает: его по-прежнему обрабатывают виджеты.
 *  События тачпада (pixelDelta, фаза жеста, fractional angleDelta,
 *  устройство TouchPad, а также очень частый поток событий) прокручивают
 *  ближайшую область прокрутки плавно и с умеренной скоростью, чтобы
 *  список и текст не «летали».
 */
class TouchpadScrollFilter : public QObject
{
public:
    explicit TouchpadScrollFilter(QObject *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    qint64 m_lastWheelMs = 0;
    int m_burst = 0;
};
