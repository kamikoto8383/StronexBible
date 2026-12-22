#include "TouchpadScroll.h"

#include <QAbstractScrollArea>
#include <QCoreApplication>
#include <QDateTime>
#include <QEvent>
#include <QInputDevice>
#include <QPointingDevice>
#include <QScrollBar>
#include <QWheelEvent>
#include <QWidget>
#include <QtMath>

namespace {

constexpr double kPixelSensitivity = 0.75;
constexpr double kAngleSensitivity = 0.35;

bool deviceLooksLikeTouchpad(const QWheelEvent *e)
{
    if (!e)
        return false;
    if (e->phase() != Qt::NoScrollPhase)
        return true;
    if (!e->pixelDelta().isNull())
        return true;
    const QPoint ad = e->angleDelta();
    if (ad.y() != 0 && (qAbs(ad.y()) % 120) != 0)
        return true;
    if (ad.x() != 0 && (qAbs(ad.x()) % 120) != 0)
        return true;
    if (const QInputDevice *dev = e->device()) {
        const QString name = dev->name().toLower();
        if (name.contains(QLatin1String("touchpad"))
            || name.contains(QLatin1String("trackpad"))
            || name.contains(QLatin1String("clickpad"))
            || name.contains(QLatin1String("synaptics"))
            || name.contains(QLatin1String("glidepoint")))
            return true;
    }
    return false;
}

QAbstractScrollArea *findScrollArea(QObject *watched)
{
    QWidget *w = qobject_cast<QWidget *>(watched);
    while (w) {
        if (auto *area = qobject_cast<QAbstractScrollArea *>(w))
            return area;
        w = w->parentWidget();
    }
    return nullptr;
}

} // namespace

TouchpadScrollFilter::TouchpadScrollFilter(QObject *parent)
    : QObject(parent)
{
}

bool TouchpadScrollFilter::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::Wheel)
        return false;

    auto *we = static_cast<QWheelEvent *>(event);
    // Ctrl+колесо (масштаб текста и т.п.) не перехватываем.
    if (we->modifiers() & Qt::ControlModifier)
        return false;
    if (we->angleDelta().isNull() && we->pixelDelta().isNull())
        return false;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_lastWheelMs > 0 && now - m_lastWheelMs <= 30)
        ++m_burst;
    else
        m_burst = 0;
    const bool rapid = m_burst >= 2;
    m_lastWheelMs = now;

    const bool touchpad = deviceLooksLikeTouchpad(we) || rapid;
    if (!touchpad)
        return false;

    QAbstractScrollArea *area = findScrollArea(watched);
    if (!area)
        return false;
    // Список найденных мест сам обрабатывает колесо и тачпад.
    if (area->property("smoothList").toBool())
        return false;

    const QPoint pd = we->pixelDelta();
    double dx = 0.0;
    double dy = 0.0;
    if (!pd.isNull()) {
        dx = pd.x() * kPixelSensitivity;
        dy = pd.y() * kPixelSensitivity;
    } else {
        const int adx = we->angleDelta().x();
        const int ady = we->angleDelta().y();
        QScrollBar *vbar = area->verticalScrollBar();
        QScrollBar *hbar = area->horizontalScrollBar();
        const int vstep = (vbar && vbar->singleStep() > 0) ? vbar->singleStep() : 24;
        const int hstep = (hbar && hbar->singleStep() > 0) ? hbar->singleStep() : 24;
        dx = (adx / 120.0) * hstep * kAngleSensitivity;
        dy = (ady / 120.0) * vstep * kAngleSensitivity;
    }

    const bool vertical = qAbs(dy) >= qAbs(dx);
    if (vertical) {
        QScrollBar *bar = area->verticalScrollBar();
        if (!bar || bar->maximum() <= bar->minimum() || qAbs(dy) < 0.01)
            return false;
        const int maxValue = bar->maximum();
        const int minValue = bar->minimum();
        const int value = qBound(minValue, bar->value() - qRound(dy), maxValue);
        bar->setValue(value);
        return true;
    }

    QScrollBar *bar = area->horizontalScrollBar();
    if (!bar || bar->maximum() <= bar->minimum() || qAbs(dx) < 0.01)
        return false;
    const int value = qBound(bar->minimum(), bar->value() - qRound(dx), bar->maximum());
    bar->setValue(value);
    return true;
}
