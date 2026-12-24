#include "SearchDialog.h"
#include "ModuleManager.h"
#include "Module.h"
#include "Theme.h"

#include <QLineEdit>
#include <QRadioButton>
#include <QCheckBox>
#include <QPushButton>
#include <QListWidget>
#include <QAbstractItemView>
#include <QPropertyAnimation>
#include <QEasingCurve>
#include <QScrollBar>
#include <QWheelEvent>
#include <QAbstractAnimation>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QScrollArea>
#include <QSizePolicy>
#include <QTextBrowser>
#include <QTextCursor>
#include <QApplication>
#include <QClipboard>
#include <QPalette>
#include <QVector>
#include <QMap>
#include <QSettings>
#include <functional>
#include <algorithm>
#include <QDir>
#include <QTimer>
#include <QEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QFontMetrics>
#include <QResizeEvent>
#include <QStyledItemDelegate>
#include <QTextDocument>
#include <QStyleOptionViewItem>
#include <QStyle>
#include <QMessageBox>
#include <QRegularExpression>
#include <QButtonGroup>
#include <QIcon>
#include <QPixmap>
#include <QPainterPath>
#include <cmath>

static QSettings &searchSettings()
{
    static QSettings *s = nullptr;
    if (!s) {
        const QString dir = QDir::homePath() + QStringLiteral("/.config/bibleapp");
        QDir().mkpath(dir);
        s = new QSettings(dir + QStringLiteral("/ui.ini"), QSettings::IniFormat);
        s->setFallbacksEnabled(false);
    }
    return *s;
}

static QString plainFromHtml(QString s)
{
    static const QRegularExpression reBr(QStringLiteral("<\\s*br\\s*/?\\s*>"),
                                         QRegularExpression::CaseInsensitiveOption);
    s.replace(reBr, QStringLiteral("\n"));
    static const QRegularExpression reSup(QStringLiteral("<sup\\b[^>]*>.*?</sup>"),
                                         QRegularExpression::CaseInsensitiveOption
                                             | QRegularExpression::DotMatchesEverythingOption);
    s.replace(reSup, QStringLiteral(" "));
    static const QRegularExpression reTags(QStringLiteral("<[^>]+>"));
    s.replace(reTags, QStringLiteral(" "));
    s.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    s.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    s.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    s.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    s.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    s.replace(QChar(0x00A0), QLatin1Char(' '));
    // Номера Стронга (H430, G26 и т.п.) в тексте не показываем
    static const QRegularExpression reStrong(
        QStringLiteral("\\b[GHgh]\\s*\\d{1,5}[a-z]?\\b"));
    s.replace(reStrong, QString());
    s = s.simplified();
    s.remove(QStringLiteral(" ,"));
    s.remove(QStringLiteral(" ."));
    return s;
}

static QPixmap renderStatsModeIcon(bool donut, const QColor &color)
{
    QPixmap pm(44, 44);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    if (!donut) {
        // Значок «столбики»: три столбца разной высоты.
        const double base = 17.0;
        const double w = 3.2;
        p.drawRoundedRect(QRectF(3.0, base - 7.0, w, 7.0), 0.8, 0.8);
        p.drawRoundedRect(QRectF(8.4, base - 13.0, w, 13.0), 0.8, 0.8);
        p.drawRoundedRect(QRectF(13.8, base - 10.0, w, 10.0), 0.8, 0.8);
        p.drawRoundedRect(QRectF(1.6, base + 1.0, 18.8, 1.0), 0.5, 0.5);
    } else {
        // Значок «круговая диаграмма»: круг с вынутой долей.
        const QPointF c(9.2, 10.8);
        const double r = 7.2;
        QPainterPath main;
        main.moveTo(c);
        main.arcTo(QRectF(c.x() - r, c.y() - r, 2.0 * r, 2.0 * r), 95.0, 270.0);
        main.closeSubpath();
        p.drawPath(main);
        const QPointF wc(10.6, 9.4);
        const double rw = 6.6;
        QPainterPath wedge;
        wedge.moveTo(QPointF(wc.x(), wc.y()));
        wedge.arcTo(QRectF(wc.x() - rw, wc.y() - rw, 2.0 * rw, 2.0 * rw), 5.0, 80.0);
        wedge.closeSubpath();
        p.drawPath(wedge);
    }
    p.end();
    return pm;
}

static QIcon statsModeIcon(bool donut, const QColor &offColor, const QColor &onColor)
{
    QIcon icon;
    icon.addPixmap(renderStatsModeIcon(donut, offColor), QIcon::Normal, QIcon::Off);
    icon.addPixmap(renderStatsModeIcon(donut, onColor), QIcon::Normal, QIcon::On);
    return icon;
}

static QString bookKey(const QString &s)
{
    QString r = s.toLower();
    r.replace(QChar(0x0451), QChar(0x0435)); // ё -> е
    r.remove(QRegularExpression(QStringLiteral("[\\s.\\-–—]")));
    return r;
}

static QString resultBookLabel(const Module *m, int bookId)
{
    QString abbr;
    int canon = m->canonicalBookNumber(bookId);
    if (canon < 1)
        canon = bookId;
    if (canon >= 1 && canon <= 66)
        abbr = Module::bookAbbr(canon);
    if (abbr.isEmpty() || abbr == QString::number(canon))
        abbr = m->bookNameById(bookId);
    return abbr;
}

static int bookCanonicalIndex(const QString &label)
{
    for (int c = 1; c <= 66; ++c) {
        if (Module::bookAbbr(c) == label)
            return c;
    }
    return 1000; // нестандартные книги — после канонических
}

class StatsBarWidget : public QWidget
{
public:
    struct Bar { QString label; int count; };
    enum class Mode { Bars, Donut };
    explicit StatsBarWidget(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(400, 180);
        setAutoFillBackground(true);
        setMouseTracking(true);
    }
    void setBars(const QVector<Bar> &bars) {
        m_bars = bars;
        if (m_hBar)
            m_hBar->setValue(m_hBar->minimum());
        updateMinWidth();
        setMinimumHeight(180);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        updateGeometry();
        update();
    }
    void setMode(Mode m) {
        if (m_mode == m)
            return;
        m_mode = m;
        updateMinWidth();
        updateGeometry();
        update();
    }
    Mode mode() const { return m_mode; }
    void setHorizontalScrollBar(QScrollBar *bar) { m_hBar = bar; }
    void setQueryText(const QString &q) { m_queryText = q.trimmed(); update(); }
    void setFilterLabel(const QString &l) { m_filterLabel = l; update(); }
    QSize sizeHint() const override { return QSize(qMax(m_minWidth, 100), 200); }
    const QVector<Bar> &bars() const { return m_bars; }
    void setOnClick(std::function<void(int)> fn) { m_onClick = std::move(fn); }
protected:
    void resizeEvent(QResizeEvent *) override { update(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), palette().base());
        m_slices.clear();
        m_legendHits.clear();
        if (m_bars.isEmpty()) {
            QColor hint = palette().text().color();
            hint.setAlpha(150);
            p.setPen(hint);
            p.drawText(rect(), Qt::AlignCenter,
                       QString::fromUtf8("Найдите слово — здесь появится диаграмма по книгам."));
            return;
        }
        qint64 total = 0;
        for (const auto &b : m_bars)
            total += qMax(0, b.count);
        if (total <= 0)
            return;
        if (m_mode == Mode::Donut)
            paintDonut(p, total);
        else
            paintBars(p);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        const int idx = (m_mode == Mode::Donut) ? sliceAt(e->pos()) : barAt(e->pos());
        if (idx >= 0 && m_onClick)
            m_onClick(idx);
        QWidget::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_mode == Mode::Donut) {
            const bool over = sliceAt(e->pos()) >= 0;
            if (over != (cursor().shape() == Qt::PointingHandCursor))
                setCursor(over ? Qt::PointingHandCursor : Qt::ArrowCursor);
        }
        QWidget::mouseMoveEvent(e);
    }
    void wheelEvent(QWheelEvent *e) override
    {
        if (m_mode == Mode::Bars && m_hBar && m_hBar->maximum() > m_hBar->minimum()) {
            int delta = 0;
            const QPoint pd = e->pixelDelta();
            if (!pd.isNull())
                delta = pd.x() != 0 ? pd.x() : -pd.y();
            else
                delta = e->angleDelta().x() != 0 ? e->angleDelta().x() : e->angleDelta().y();
            if (delta != 0) {
                m_hBar->setValue(m_hBar->value() - delta);
                e->accept();
                return;
            }
        }
        QWidget::wheelEvent(e);
    }
private:
    static constexpr int kMargin = 8;
    static constexpr int kGap = 14;
    static constexpr int kMinBarW = 48;
    static constexpr int kLabelH = 20;
    static constexpr int kCountH = 20;
    struct Metrics { double x0; double barW; };
    struct SliceHit { double start; double end; int barIndex; };
    struct LegendHit { QRect rect; int barIndex; };

    void updateMinWidth()
    {
        const int n = m_bars.size();
        if (m_mode == Mode::Donut)
            m_minWidth = n == 0 ? 400 : 560;
        else if (n == 0)
            m_minWidth = 400;
        else
            m_minWidth = kMargin * 2 + n * kMinBarW + (n - 1) * kGap;
        setMinimumWidth(qMax(m_minWidth, 100));
    }
    void paintBars(QPainter &p)
    {
        int maxCount = 1;
        for (const auto &b : m_bars)
            maxCount = qMax(maxCount, b.count);
        const Metrics m = metrics();
        const int plotH = qMax(2, height() - kMargin * 2 - kLabelH);
        const QFontMetrics fm(font());
        const int numH = qMin(kCountH, fm.height() + 2);
        // Столбик всегда не ниже числа, чтобы число лежало на нём, а не над ним.
        const int minBarH = qMin(plotH, numH + 4);
        for (int i = 0; i < m_bars.size(); ++i) {
            const double xd = m.x0 + i * (m.barW + kGap);
            const int x = qRound(xd);
            const int bw = qMax(1, qRound(xd + m.barW) - x);
            const int h = qMin(plotH, qMax(minBarH,
                int((double)m_bars[i].count / maxCount * plotH)));
            const int y = kMargin + (plotH - h);
            p.fillRect(QRect(x, y, bw, h), QColor(0xe6, 0x7e, 0x22));
            // Число лежит на самом столбике, у его верхнего края.
            const QString num = fm.elidedText(QString::number(m_bars[i].count),
                                              Qt::ElideRight, bw);
            p.setPen(Qt::white);
            p.drawText(QRect(x, y + 2, bw, numH), Qt::AlignCenter, num);
            // подпись книги; при узком столбике текст аккуратно сокращается
            p.setPen(palette().text().color());
            const QString lbl = fm.elidedText(m_bars[i].label, Qt::ElideRight, bw);
            p.drawText(QRect(x, height() - kLabelH - kMargin, bw, kLabelH),
                       Qt::AlignCenter, lbl);
        }
    }
    void paintDonut(QPainter &p, qint64 total)
    {
        // Крупнейшие книги — цветными долями, остальные — «Прочие».
        QVector<int> order;
        order.reserve(m_bars.size());
        for (int i = 0; i < m_bars.size(); ++i)
            order.append(i);
        std::sort(order.begin(), order.end(), [this](int a, int b) {
            if (m_bars[a].count != m_bars[b].count)
                return m_bars[a].count > m_bars[b].count;
            return a < b;
        });
        struct Slice { QString label; qint64 count; int barIndex; QColor color; };
        const int maxSlices = 7;
        const int take = qMin(maxSlices, order.size());
        QVector<Slice> slices;
        qint64 shown = 0;
        for (int k = 0; k < take; ++k) {
            const int bi = order[k];
            if (m_bars[bi].count <= 0)
                continue;
            slices.append({m_bars[bi].label, m_bars[bi].count, bi, sliceColor(slices.size())});
            shown += m_bars[bi].count;
        }
        if (order.size() > take && total - shown > 0) {
            slices.append({QString::fromUtf8("Прочие"), total - shown, -1,
                           QColor(0x7d, 0x86, 0x90)});
        }

        const int margin = 10;
        const double side = qBound(140.0, double(height() - 2 * margin), 210.0);
        // Круглая диаграмма — ровно посередине окна.
        const QPointF c(width() / 2.0, height() / 2.0);
        const double r = side / 2.0 - 4.0;
        const double rHole = r * 0.58;
        const QRectF pieRect(c.x() - r, c.y() - r, 2.0 * r, 2.0 * r);
        double start = -90.0;
        for (const auto &s : slices) {
            const double sweep = 360.0 * double(s.count) / double(total);
            const double gap = qMin(0.8, sweep * 0.12);
            p.setPen(Qt::NoPen);
            p.setBrush(s.color);
            p.drawPie(pieRect, qRound((start + gap / 2.0) * 16.0),
                      qRound((sweep - gap) * 16.0));
            m_slices.append({start, start + sweep, s.barIndex});
            start += sweep;
        }
        m_center = c;
        m_radius = r;
        m_hole = rHole;

        // Отверстие кольца и подпись в центре: слово и общее число стихов.
        p.setPen(Qt::NoPen);
        p.setBrush(palette().base());
        p.drawEllipse(c, rHole, rHole);
        const QString word = m_queryText.isEmpty()
            ? QString::fromUtf8("Найдено") : m_queryText;
        QFont f = font();
        p.setFont(f);
        const QFontMetrics fmWord(f);
        p.setPen(palette().text().color());
        p.drawText(QRectF(c.x() - rHole * 0.86, c.y() - 20.0, rHole * 1.72, 18.0),
                   Qt::AlignHCenter | Qt::AlignBottom,
                   fmWord.elidedText(word, Qt::ElideRight, int(rHole * 1.7)));
        QFont fBig = font();
        fBig.setBold(true);
        fBig.setPointSizeF(fBig.pointSizeF() * 1.25);
        p.setFont(fBig);
        p.drawText(QRectF(c.x() - rHole * 0.86, c.y() - 1.0, rHole * 1.72, 24.0),
                   Qt::AlignHCenter | Qt::AlignTop, QString::number(total));

        // Легенда сразу справа от диаграммы: название книги и доля в процентах.
        const int legendX = qRound(c.x() + r + 16.0);
        const int legendW = qMax(60, width() - legendX - margin);
        const int rows = slices.size();
        const int rowH = qBound(20, (height() - 2 * margin) / qMax(1, rows), 30);
        const int legendTop = (height() - rows * rowH) / 2;
        const QFontMetrics fm(font());
        for (int i = 0; i < rows; ++i) {
            const Slice &s = slices[i];
            const QRect rowRect(legendX, legendTop + i * rowH, legendW, rowH);
            if (s.barIndex >= 0 && s.label == m_filterLabel) {
                QColor hl = palette().highlight().color();
                hl.setAlpha(45);
                p.fillRect(rowRect.adjusted(-4, 1, 4, -1), hl);
            }
            const QRect swatch(legendX, rowRect.center().y() - 5, 10, 10);
            p.setPen(Qt::NoPen);
            p.setBrush(s.color);
            p.drawRoundedRect(swatch, 2, 2);
            const QString pct = percentText(s.count, total);
            const int pctW = fm.horizontalAdvance(QStringLiteral("100.0%")) + 4;
            const int labelW = qMax(40, qMin(legendW - 18 - pctW - 6, 150));
            const QRect textRect(legendX + 18, rowRect.top(), labelW, rowH);
            p.setPen(palette().text().color());
            p.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                       fm.elidedText(s.label, Qt::ElideRight, textRect.width()));
            p.drawText(QRect(legendX + 18 + labelW + 6, rowRect.top(), pctW, rowH),
                       Qt::AlignVCenter | Qt::AlignLeft, pct);
            m_legendHits.append({rowRect, s.barIndex});
        }
    }
    Metrics metrics() const
    {
        const int n = m_bars.size();
        if (n <= 0)
            return { double(kMargin), 0.0 };
        const double avail = qMax(1, width() - kMargin * 2);
        const double gaps = (n - 1) * kGap;
        const double barW = qMax(double(kMinBarW), (avail - gaps) / n);
        const double totalW = n * barW + gaps;
        const double x0 = kMargin + qMax(0.0, (avail - totalW) / 2.0);
        return { x0, barW };
    }
    int barAt(const QPoint &p) const
    {
        if (m_bars.isEmpty())
            return -1;
        const Metrics m = metrics();
        for (int i = 0; i < m_bars.size(); ++i) {
            const double xd = m.x0 + i * (m.barW + kGap);
            const double xNext = xd + m.barW + kGap;
            if (p.x() >= qRound(xd - kGap / 2.0) && p.x() < qRound(xNext - kGap / 2.0))
                return i;
        }
        return -1;
    }

    static QColor sliceColor(int i)
    {
        static const QColor colors[] = {
            QColor(0xe2, 0x57, 0x4c), QColor(0xe8, 0xa3, 0x3d),
            QColor(0x4a, 0x9e, 0xdb), QColor(0x58, 0xb3, 0x68),
            QColor(0x9b, 0x6b, 0xd6), QColor(0xd9, 0x7c, 0xa8),
            QColor(0x3f, 0xb8, 0xb0)
        };
        const int n = int(sizeof(colors) / sizeof(colors[0]));
        return colors[((i % n) + n) % n];
    }
    static QString percentText(qint64 count, qint64 total)
    {
        const double v = total > 0 ? 100.0 * double(count) / double(total) : 0.0;
        if (v >= 99.95)
            return QStringLiteral("100%");
        return QString::number(v, 'f', 1) + QLatin1Char('%');
    }
    int sliceAt(const QPoint &pos) const
    {
        for (const auto &lh : m_legendHits) {
            if (lh.rect.contains(pos))
                return lh.barIndex;
        }
        if (m_slices.isEmpty() || m_radius <= 0.0)
            return -1;
        const double dx = pos.x() - m_center.x();
        const double dy = pos.y() - m_center.y();
        const double dist = std::sqrt(dx * dx + dy * dy);
        if (dist < m_hole || dist > m_radius)
            return -1;
        double ang = std::atan2(dy, dx) * 180.0 / 3.14159265358979323846;
        if (ang < -90.0)
            ang += 360.0;
        if (ang >= 270.0)
            ang -= 360.0;
        for (const auto &sh : m_slices) {
            if (ang >= sh.start && ang < sh.end)
                return sh.barIndex;
        }
        return -1;
    }
    QVector<Bar> m_bars;
    QScrollBar *m_hBar = nullptr;
    Mode m_mode = Mode::Bars;
    int m_minWidth = 0;
    QString m_queryText;
    QString m_filterLabel;
    QVector<SliceHit> m_slices;
    QVector<LegendHit> m_legendHits;
    QPointF m_center;
    double m_radius = 0.0;
    double m_hole = 0.0;
    std::function<void(int)> m_onClick;
};

class SearchListWheelFilter : public QObject
{
public:
    explicit SearchListWheelFilter(QListWidget *list, QObject *parent = nullptr)
        : QObject(parent)
        , m_list(list)
        , m_bar(list ? list->verticalScrollBar() : nullptr)
    {
        if (m_bar) {
            m_anim = new QPropertyAnimation(m_bar, "value", this);
            m_anim->setDuration(150);
            m_anim->setEasingCurve(QEasingCurve::OutCubic);
        }
    }

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        Q_UNUSED(obj);
        if (!m_list || !m_bar || event->type() != QEvent::Wheel)
            return QObject::eventFilter(obj, event);

        auto *we = static_cast<QWheelEvent *>(event);
        const QPoint pd = we->pixelDelta();
        const bool touchpad = !pd.isNull() || we->phase() != Qt::NoScrollPhase
            || (we->angleDelta().y() != 0 && (qAbs(we->angleDelta().y()) % 120) != 0);

        // Тачпад: плавная, замедленная прокрутка без рывков.
        if (touchpad && !pd.isNull()) {
            if (m_anim && m_anim->state() == QAbstractAnimation::Running)
                m_anim->stop();
            const double sens = 0.35;
            int dy = qRound(pd.y() * sens);
            const int cap = 48;
            if (dy > cap) dy = cap;
            if (dy < -cap) dy = -cap;
            if (dy == 0)
                return true;
            const int target = qBound(m_bar->minimum(), m_bar->value() - dy, m_bar->maximum());
            m_bar->setValue(target);
            return true;
        }

        // Колёсико мыши: ровно один элемент списка за один щелчок.
        const int angle = we->angleDelta().y();
        if (angle == 0)
            return QObject::eventFilter(obj, event);

        if (m_list->count() <= 0)
            return QObject::eventFilter(obj, event);

        const int dir = (angle < 0) ? 1 : -1; // вниз увеличивает value
        QListWidgetItem *topItem = m_list->itemAt(0, 2);
        int targetRow = 0;
        if (topItem) {
            const int row = m_list->row(topItem);
            const QRect r = m_list->visualItemRect(topItem);
            if (dir > 0)
                targetRow = row + 1;
            else if (r.top() < -2)
                targetRow = row;
            else
                targetRow = row - 1;
        } else {
            targetRow = (dir > 0) ? 0 : m_list->count() - 1;
        }
        targetRow = qBound(0, targetRow, m_list->count() - 1);
        QListWidgetItem *targetItem = m_list->item(targetRow);
        if (!targetItem)
            return true;

        const QRect vr = m_list->visualItemRect(targetItem);
        const int contentTop = m_bar->value() + vr.top();
        const int target = qBound(m_bar->minimum(), contentTop, m_bar->maximum());

        if (m_anim) {
            if (m_anim->state() == QAbstractAnimation::Running)
                m_anim->stop();
            m_anim->setStartValue(m_bar->value());
            m_anim->setEndValue(target);
            m_anim->start();
        } else {
            m_bar->setValue(target);
        }
        return true;
    }

private:
    QListWidget *m_list = nullptr;
    QScrollBar *m_bar = nullptr;
    QPropertyAnimation *m_anim = nullptr;
};

static QString searchMarkOpen()
{
    return QStringLiteral(
        "<mark style=\"background:#fff3a0;color:#1a2a3a;padding:0 2px;"
        "border-radius:2px;font-weight:600;\">");
}

/** Подсветить найденное (слово, фразу или формы слова) в обычном тексте. */
static QString highlightPlainHtml(const QString &plainText, const QString &query,
                                  bool caseSensitive, bool exactPhrase,
                                  bool wholeWord, bool allForms)
{
    if (plainText.isEmpty() || query.trimmed().isEmpty())
        return plainText.toHtmlEscaped();
    const QString q = query.trimmed().simplified();
    const QStringList words = q.split(QRegularExpression(QStringLiteral("\\s+")),
                                      Qt::SkipEmptyParts);
    if (words.isEmpty())
        return plainText.toHtmlEscaped();

    struct Span { int start; int end; };
    QList<Span> spans;
    const QRegularExpression::PatternOptions baseOpts =
        QRegularExpression::UseUnicodePropertiesOption
        | (caseSensitive ? QRegularExpression::NoPatternOption
                         : QRegularExpression::CaseInsensitiveOption);
    auto addPattern = [&](const QString &pat) {
        QRegularExpression re(pat, baseOpts);
        auto it = re.globalMatch(plainText);
        while (it.hasNext()) {
            const auto m = it.next();
            if (m.capturedEnd() > m.capturedStart())
                spans.append({int(m.capturedStart()), int(m.capturedEnd())});
        }
    };
    auto wordPat = [&](const QString &w) {
        QString p = allForms ? Module::wordFormsPattern(w) : QRegularExpression::escape(w);
        if (wholeWord || allForms || exactPhrase)
            p = QStringLiteral("(?<!\\p{L})") + p + QStringLiteral("(?!\\p{L})");
        return p;
    };

    if (exactPhrase || allForms) {
        if (exactPhrase && words.size() > 1) {
            QStringList parts;
            for (const QString &w : words)
                parts << (allForms ? Module::wordFormsPattern(w)
                                   : QRegularExpression::escape(w));
            addPattern(QStringLiteral("(?<!\\p{L})")
                       + parts.join(QStringLiteral("\\s+"))
                       + QStringLiteral("(?!\\p{L})"));
        } else {
            for (const QString &w : words) {
                if (words.size() > 1 && w.length() < 2)
                    continue;
                addPattern(wordPat(w));
            }
        }
    } else {
        // Сначала пробуем всю фразу, затем отдельные слова.
        if (words.size() > 1) {
            QStringList parts;
            for (const QString &w : words)
                parts << QRegularExpression::escape(w);
            addPattern(QStringLiteral("(?<!\\p{L})")
                       + parts.join(QStringLiteral("\\s+"))
                       + QStringLiteral("(?!\\p{L})"));
        }
        if (spans.isEmpty()) {
            for (const QString &w : words) {
                if (words.size() > 1 && w.length() < 2)
                    continue;
                addPattern(wordPat(w));
            }
        }
    }

    if (spans.isEmpty())
        return plainText.toHtmlEscaped();
    std::sort(spans.begin(), spans.end(), [](const Span &a, const Span &b) {
        return a.start < b.start;
    });
    QList<Span> merged;
    for (const Span &s : spans) {
        if (merged.isEmpty() || s.start > merged.last().end)
            merged.append(s);
        else if (s.end > merged.last().end)
            merged.last().end = s.end;
    }
    QString out;
    int pos = 0;
    for (const Span &s : merged) {
        if (s.start > pos)
            out += plainText.mid(pos, s.start - pos).toHtmlEscaped();
        out += searchMarkOpen();
        out += plainText.mid(s.start, s.end - s.start).toHtmlEscaped();
        out += QStringLiteral("</mark>");
        pos = s.end;
    }
    if (pos < plainText.size())
        out += plainText.mid(pos).toHtmlEscaped();
    return out;
}

/** Строка списка «Найденные места» с подсветкой найденного. */
static QString resultItemHtml(const QString &moduleName, const QString &place,
                              const QString &snippet, const QString &query,
                              bool caseSensitive, bool exactPhrase,
                              bool wholeWord, bool allForms)
{
    QString out = QStringLiteral("%1 · <b>%2</b> — ")
                      .arg(moduleName.toHtmlEscaped(), place.toHtmlEscaped());
    out += highlightPlainHtml(snippet, query, caseSensitive, exactPhrase,
                              wholeWord, allForms);
    return out;
}

/** Рисует строку списка с подсветкой (HTML), размеры берёт из обычного текста. */
class SearchResultDelegate : public QStyledItemDelegate
{
public:
    explicit SearchResultDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent) {}
    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        const QString html = index.data(Qt::UserRole + 9).toString();
        if (html.isEmpty()) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        opt.text.clear();
        QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);

        const Theme &th = Theme::instance();
        const bool selected = option.state & QStyle::State_Selected;
        const QColor fg = selected ? th.selectionText() : th.text();
        const QRect textRect = option.rect.adjusted(10, 9, -10, -9);
        if (textRect.width() <= 0 || textRect.height() <= 0)
            return;
        QTextDocument doc;
        doc.setDefaultFont(option.font);
        doc.setDocumentMargin(0);
        doc.setTextWidth(textRect.width());
        doc.setHtml(QStringLiteral("<div style=\"color:%1;\">%2</div>")
                        .arg(fg.name(), html));
        painter->save();
        painter->setClipRect(option.rect);
        painter->translate(textRect.topLeft());
        doc.drawContents(painter, QRectF(0, 0, textRect.width(), textRect.height()));
        painter->restore();
    }
};

SearchDialog::SearchDialog(ModuleManager *manager, Module *current, QWidget *parent)
    : QDialog(parent)
    , m_manager(manager)
    , m_current(current)
{
    setWindowTitle(QString::fromUtf8("Поиск по Библии"));
    // Самостоятельное окно: можно свернуть, развернуть и закрыть.
    setWindowFlags(Qt::Window | Qt::WindowMinimizeButtonHint
                   | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
    setModal(false);
    setMinimumSize(920, 560);
    resize(1320, 820);

    // Палитра и стиль по текущей теме приложения
    {
        QPalette pal = palette();
        const Theme &t = Theme::instance();
        for (int gi = 0; gi < 3; ++gi) {
            const auto g = static_cast<QPalette::ColorGroup>(gi);
            pal.setColor(g, QPalette::Window, t.window());
            pal.setColor(g, QPalette::Base, t.base());
            pal.setColor(g, QPalette::AlternateBase, t.hover());
            pal.setColor(g, QPalette::Text, t.text());
            pal.setColor(g, QPalette::WindowText, t.text());
            pal.setColor(g, QPalette::ButtonText, t.text());
            pal.setColor(g, QPalette::BrightText, t.selectionText());
            pal.setColor(g, QPalette::Button, t.buttonBg());
            pal.setColor(g, QPalette::Highlight, t.selection());
            pal.setColor(g, QPalette::HighlightedText, t.selectionText());
        }
        setPalette(pal);
        setAutoFillBackground(true);
    }

    const Theme &th = Theme::instance();
    QString css = th.dialogStyleSheet();
    // Увеличенный шрифт для окна поиска
    css += QStringLiteral(
               "QDialog { font-size: 15px; }"
               "QLabel { font-size: 15px; }"
               "QLineEdit { font-size: 17px; padding: 6px 8px; }"
               "QPushButton { font-size: 14px; padding: 7px 16px; }"
               "QRadioButton, QCheckBox { font-size: 14px; spacing: 6px; }"
               "QListWidget { font-size: 15px; }"
               "QListWidget::item { padding: 9px 10px; }"
               "QTextBrowser { background-color: %1; color: %2;"
               "  border: 1px solid %3; border-radius: 6px; padding: 8px;"
               "  font-size: 16px; }"
               "QSplitter::handle { background-color: transparent; width: 6px;"
               "  margin: 0; border: none; }"
               "QSplitter::handle:hover { background-color: transparent; }"
               "QPushButton:checked { background-color: %4; color: #1a120a;"
               "  border: 1px solid %4; }"
               "QPushButton:checked:hover { background-color: %4; color: #1a120a;"
               "  border: 1px solid %4; }"
               "QPushButton#statsModeBtn { padding: 4px; min-width: 32px;"
               "  max-width: 36px; min-height: 28px; background-color: %1;"
               "  border: 1px solid %3; border-radius: 6px; }"
               "QPushButton#statsModeBtn:hover { background-color: %5;"
               "  border-color: %4; }"
               "QPushButton#statsModeBtn:checked { background-color: %4;"
               "  border: 1px solid %4; }"
               "QPushButton#statsModeBtn:checked:hover { background-color: %4;"
               "  border: 1px solid %4; }"
               "QRadioButton::indicator { width: 14px; height: 14px;"
               "  border-radius: 9px; border: 2px solid %3; background-color: %1; }"
               "QRadioButton::indicator:hover { border-color: %4; }"
               "QRadioButton::indicator:checked { border: 2px solid %4;"
               "  background-color: %4; }"
               "QCheckBox::indicator { width: 16px; height: 16px;"
               "  border-radius: 4px; border: 2px solid %3; background-color: %1; }"
               "QCheckBox::indicator:hover { border-color: %4; }"
               "QCheckBox::indicator:checked { border: 2px solid %4;"
               "  background-color: %4; }")
               .arg(th.base().name(), th.text().name(), th.border().name(),
                    QStringLiteral("#e67e22"), th.hover().name());
    setStyleSheet(css);

    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(8);

    auto *queryRow = new QHBoxLayout;
    queryRow->addWidget(new QLabel(QString::fromUtf8("Слово, фраза или ссылка:"), this));
    m_query = new QLineEdit(this);
    m_query->setClearButtonEnabled(true);
    m_query->setPlaceholderText(QString::fromUtf8(
        "Например: любовь, «ибо так возлюбил» или Ин 3:16"));
    queryRow->addWidget(m_query, 1);
    m_searchBtn = new QPushButton(QString::fromUtf8("Найти"), this);
    m_searchBtn->setDefault(true);
    queryRow->addWidget(m_searchBtn);
    layout->addLayout(queryRow);

    auto *scopeBox = new QWidget(this);
    auto *scopeLay = new QHBoxLayout(scopeBox);
    scopeLay->setContentsMargins(0, 0, 0, 0);
    scopeLay->setSpacing(14);
    m_scopeModule = new QRadioButton(QString::fromUtf8("Искать в модуле"), scopeBox);
    m_scopeAll = new QRadioButton(QString::fromUtf8("Искать во всех модулях"), scopeBox);
    m_scopeBible = new QRadioButton(QString::fromUtf8("Искать в библейских модулях"), scopeBox);
    m_scopeModule->setChecked(true);
    scopeLay->addWidget(m_scopeModule);
    scopeLay->addWidget(m_scopeAll);
    scopeLay->addWidget(m_scopeBible);
    scopeLay->addStretch(1);
    layout->addWidget(scopeBox);

    auto *optionsRow = new QHBoxLayout;
    m_wholePhrase = new QCheckBox(QString::fromUtf8("Искать фразу целиком (слова подряд)"), this);
    m_caseSensitive = new QCheckBox(QString::fromUtf8("Искать с учётом регистра"), this);
    m_wholeWord = new QCheckBox(QString::fromUtf8("Искать слово целиком"), this);
    m_allForms = new QCheckBox(QString::fromUtf8("Искать все формы слова"), this);
    m_allForms->setToolTip(QString::fromUtf8(
        "Например, «любовь» найдёт также «любви» и «любовью»."));
    m_wholePhrase->setToolTip(QString::fromUtf8(
        "Ищет слова строго подряд и целиком: «Бог есть любовь» найдёт именно эту фразу."));
    m_wholeWord->setToolTip(QString::fromUtf8(
        "Ищет слово целиком: «Бог» не найдёт «Бога»."));
    // Режимы поиска взаимоисключающие: фраза, слово целиком или все формы слова.
    // «С учётом регистра» — отдельная настройка, её можно включить с любым режимом.
    {
        const QList<QCheckBox *> modes = {m_wholePhrase, m_wholeWord, m_allForms};
        for (QCheckBox *box : modes) {
            connect(box, &QCheckBox::toggled, this, [modes, box](bool on) {
                if (!on)
                    return;
                for (QCheckBox *other : modes) {
                    if (other != box && other->isChecked())
                        other->setChecked(false);
                }
            });
        }
    }
    optionsRow->addWidget(m_wholePhrase);
    optionsRow->addSpacing(14);
    optionsRow->addWidget(m_caseSensitive);
    optionsRow->addSpacing(14);
    optionsRow->addWidget(m_wholeWord);
    optionsRow->addSpacing(14);
    optionsRow->addWidget(m_allForms);
    optionsRow->addStretch(1);
    layout->addLayout(optionsRow);

    const QString curName = (m_current && m_current->isValid())
        ? m_current->name() : QString::fromUtf8("модуль не выбран");
    m_currentLabel = new QLabel(QString::fromUtf8("Текущий модуль: %1").arg(curName), this);
    m_currentLabel->setStyleSheet(QStringLiteral("color:%1;").arg(th.muted().name()));
    layout->addWidget(m_currentLabel);

    m_status = new QLabel(this);
    m_status->setStyleSheet(QStringLiteral("color:%1;").arg(th.muted().name()));
    m_status->setText(QString::fromUtf8("Введите слово или фразу и нажмите «Найти»."));
    layout->addWidget(m_status);

    // Панель статистики поиска: круговая диаграмма по книгам в процентах.
    auto *statsRow = new QHBoxLayout;
    statsRow->addWidget(new QLabel(QString::fromUtf8("Статистика поиска:"), this));
    m_statsInfo = new QLabel(this);
    m_statsInfo->setStyleSheet(QStringLiteral("color:%1;").arg(th.muted().name()));
    statsRow->addSpacing(12);
    statsRow->addWidget(m_statsInfo);
    statsRow->addStretch(1);
    m_statsBarsBtn = new QPushButton(this);
    m_statsDonutBtn = new QPushButton(this);
    m_statsBarsBtn->setCheckable(true);
    m_statsDonutBtn->setCheckable(true);
    m_statsBarsBtn->setChecked(true);
    m_statsBarsBtn->setObjectName(QStringLiteral("statsModeBtn"));
    m_statsDonutBtn->setObjectName(QStringLiteral("statsModeBtn"));
    const QColor modeOffColor = th.muted();
    const QColor modeOnColor(0x1a, 0x12, 0x0a);
    m_statsBarsBtn->setIcon(statsModeIcon(false, modeOffColor, modeOnColor));
    m_statsDonutBtn->setIcon(statsModeIcon(true, modeOffColor, modeOnColor));
    m_statsBarsBtn->setIconSize(QSize(22, 22));
    m_statsDonutBtn->setIconSize(QSize(22, 22));
    m_statsBarsBtn->setToolTip(QString::fromUtf8("Столбики по книгам"));
    m_statsDonutBtn->setToolTip(QString::fromUtf8("Круговая диаграмма с процентами"));
    m_statsBarsBtn->setAccessibleName(QString::fromUtf8("Столбики по книгам"));
    m_statsDonutBtn->setAccessibleName(QString::fromUtf8("Круговая диаграмма с процентами"));
    auto *statsModeGroup = new QButtonGroup(this);
    statsModeGroup->setExclusive(true);
    statsModeGroup->addButton(m_statsBarsBtn);
    statsModeGroup->addButton(m_statsDonutBtn);
    statsRow->addWidget(m_statsBarsBtn);
    statsRow->addWidget(m_statsDonutBtn);
    statsRow->addSpacing(8);
    m_detailsBtn = new QPushButton(QString::fromUtf8("Детали"), this);
    m_detailsBtn->setEnabled(false);
    statsRow->addWidget(m_detailsBtn);
    layout->addLayout(statsRow);

    m_statsScroll = new QScrollArea(this);
    m_statsScroll->setWidgetResizable(true);
    m_statsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_statsScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_statsScroll->viewport()->setAutoFillBackground(true);
    m_statsScroll->setStyleSheet(QStringLiteral("QScrollArea { background: %1; border: none; }").arg(th.base().name()));
    m_stats = new StatsBarWidget();
    static_cast<StatsBarWidget *>(m_stats)->setHorizontalScrollBar(
        m_statsScroll->horizontalScrollBar());
    m_statsScroll->setWidget(m_stats);
    m_statsScroll->setMinimumHeight(200);
    m_statsScroll->setMaximumHeight(280);
    layout->addWidget(m_statsScroll);

    // Список найденных мест и соседняя панель просмотра.
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    auto *leftPanel = new QWidget(splitter);
    auto *leftLay = new QVBoxLayout(leftPanel);
    leftLay->setContentsMargins(0, 0, 0, 0);
    leftLay->setSpacing(4);
    leftLay->addWidget(new QLabel(QString::fromUtf8("Найденные места"), leftPanel));
    m_results = new QListWidget(leftPanel);
    m_results->setAlternatingRowColors(true);
    m_results->setWordWrap(true);
    m_results->setItemDelegate(new SearchResultDelegate(m_results));
    m_results->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_results->verticalScrollBar()->setSingleStep(24);
    m_results->setProperty("smoothList", true);
    auto *smooth = new SearchListWheelFilter(m_results, m_results);
    m_results->viewport()->installEventFilter(smooth);
    leftLay->addWidget(m_results, 1);

    auto *rightPanel = new QWidget(splitter);
    auto *rightLay = new QVBoxLayout(rightPanel);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(4);
    rightLay->addWidget(new QLabel(QString::fromUtf8("Просмотр места"), rightPanel));
    m_preview = new QTextBrowser(rightPanel);
    m_preview->setReadOnly(true);
    m_preview->setOpenLinks(false);
    m_preview->setToolTip(QString::fromUtf8(
        "Кликните по тексту, чтобы открыть это место в основном окне."));
    m_preview->viewport()->setCursor(Qt::PointingHandCursor);
    m_preview->viewport()->installEventFilter(this);
    m_preview->setPlainText(QString::fromUtf8(
        "Выберите место в списке слева — здесь появится текст.\n"
        "Кликните по этому тексту, чтобы открыть место в основном окне."));
    rightLay->addWidget(m_preview, 1);

    splitter->addWidget(leftPanel);
    splitter->addWidget(rightPanel);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes(QList<int>() << 520 << 520);
    layout->addWidget(splitter, 1);

    auto *btnRow = new QHBoxLayout;
    auto *copyBtn = new QPushButton(QString::fromUtf8("Копировать"), this);
    copyBtn->setEnabled(false);
    auto *gotoBtn = new QPushButton(QString::fromUtf8("Открыть в основном окне"), this);
    gotoBtn->setEnabled(false);
    auto *closeBtn = new QPushButton(QString::fromUtf8("Закрыть"), this);
    btnRow->addStretch(1);
    btnRow->addWidget(copyBtn);
    btnRow->addWidget(gotoBtn);
    btnRow->addWidget(closeBtn);
    layout->addLayout(btnRow);

    connect(m_searchBtn, &QPushButton::clicked, this, &SearchDialog::runSearch);
    connect(m_query, &QLineEdit::returnPressed, this, &SearchDialog::runSearch);
    connect(m_query, &QLineEdit::textChanged, this, [this](const QString &t) {
        if (t.trimmed().isEmpty())
            runSearch();
    });
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(gotoBtn, &QPushButton::clicked, this, &SearchDialog::onActivate);
    connect(copyBtn, &QPushButton::clicked, this, [this]() {
        auto *it = m_results ? m_results->currentItem() : nullptr;
        if (!it || !it->data(Qt::UserRole).isValid())
            return;
        Module *mod = reinterpret_cast<Module *>(it->data(Qt::UserRole).toULongLong());
        const int book = it->data(Qt::UserRole + 1).toInt();
        const int chapter = it->data(Qt::UserRole + 2).toInt();
        const int verse = it->data(Qt::UserRole + 3).toInt();
        if (!mod || !mod->isValid())
            return;
        const QString abbr = resultBookLabel(mod, book);
        const QString header = QString::fromUtf8("%1 · %2 %3:%4")
                                   .arg(mod->name(), abbr).arg(chapter).arg(verse);
        QString text = plainFromHtml(mod->getVerseText(book, chapter, verse));
        if (text.isEmpty())
            text = QString::fromUtf8("Текст места не найден.");
        QApplication::clipboard()->setText(header + QStringLiteral("\n") + text);
        if (m_status)
            m_status->setText(QString::fromUtf8("Скопировано в буфер обмена."));
    });
    connect(m_results, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) { onActivate(); });
    connect(m_results, &QListWidget::currentItemChanged, this,
            [this, gotoBtn, copyBtn](QListWidgetItem *cur, QListWidgetItem *) {
                const bool ok = cur && cur->data(Qt::UserRole).isValid();
                gotoBtn->setEnabled(ok);
                copyBtn->setEnabled(ok);
                updatePreview();
            });

    if (m_detailsBtn) {
        connect(m_detailsBtn, &QPushButton::clicked, this, [this]() {
            if (m_statsData.isEmpty()) {
                QMessageBox::information(this, QString::fromUtf8("Статистика поиска"),
                                        QString::fromUtf8("Нет данных."));
                return;
            }
            qint64 sum = 0;
            for (const auto &p : m_statsData)
                sum += p.second;
            QString txt;
            for (const auto &p : m_statsData) {
                const double v = sum > 0 ? 100.0 * double(p.second) / double(sum) : 0.0;
                txt += QString::fromUtf8("%1 — %2 (%3%)\n")
                           .arg(p.first).arg(p.second)
                           .arg(QString::number(v, 'f', 1));
            }
            QMessageBox::information(this, QString::fromUtf8("Статистика поиска"), txt);
        });
    }
    connect(m_statsBarsBtn, &QPushButton::clicked, this, [this]() {
        if (m_stats)
            static_cast<StatsBarWidget *>(m_stats)->setMode(StatsBarWidget::Mode::Bars);
        searchSettings().setValue(QStringLiteral("search/statsMode"), QStringLiteral("bars"));
    });
    connect(m_statsDonutBtn, &QPushButton::clicked, this, [this]() {
        if (m_stats)
            static_cast<StatsBarWidget *>(m_stats)->setMode(StatsBarWidget::Mode::Donut);
        searchSettings().setValue(QStringLiteral("search/statsMode"), QStringLiteral("donut"));
    });
    if (m_stats) {
        static_cast<StatsBarWidget *>(m_stats)->setOnClick([this](int idx) {
            const auto &bars = static_cast<StatsBarWidget *>(m_stats)->bars();
            if (idx < 0 || idx >= bars.size())
                return;
            const QString lbl = bars[idx].label;
            if (m_statsFilter == lbl)
                m_statsFilter.clear();
            else
                m_statsFilter = lbl;
            applyStatsFilter();
        });
    }

    restoreSearchState();
    m_query->setFocus();
}

void SearchDialog::setCurrentModule(Module *current)
{
    m_current = current;
    if (!m_currentLabel)
        return;
    const QString curName = (m_current && m_current->isValid())
        ? m_current->name() : QString::fromUtf8("модуль не выбран");
    m_currentLabel->setText(QString::fromUtf8("Текущий модуль: %1").arg(curName));
}

void SearchDialog::saveSearchState()
{
    QSettings &st = searchSettings();
    const QString q = m_query ? m_query->text().trimmed() : QString();
    if (q.isEmpty())
        return;
    st.setValue(QStringLiteral("search/query"), q);
    QString scope = QStringLiteral("module");
    if (m_scopeAll && m_scopeAll->isChecked())
        scope = QStringLiteral("all");
    else if (m_scopeBible && m_scopeBible->isChecked())
        scope = QStringLiteral("bible");
    st.setValue(QStringLiteral("search/scope"), scope);
    st.setValue(QStringLiteral("search/case"), m_caseSensitive && m_caseSensitive->isChecked());
    st.setValue(QStringLiteral("search/wholePhrase"), m_wholePhrase && m_wholePhrase->isChecked());
    st.setValue(QStringLiteral("search/wholeWord"), m_wholeWord && m_wholeWord->isChecked());
    st.setValue(QStringLiteral("search/allForms"), m_allForms && m_allForms->isChecked());
    const bool donutMode = m_stats
        && static_cast<StatsBarWidget *>(m_stats)->mode() == StatsBarWidget::Mode::Donut;
    st.setValue(QStringLiteral("search/statsMode"),
                donutMode ? QStringLiteral("donut") : QStringLiteral("bars"));
    st.sync();
}

void SearchDialog::restoreSearchState()
{
    QSettings &st = searchSettings();
    const QString scope = st.value(QStringLiteral("search/scope"), QStringLiteral("module")).toString();
    if (scope == QLatin1String("all") && m_scopeAll)
        m_scopeAll->setChecked(true);
    else if (scope == QLatin1String("bible") && m_scopeBible)
        m_scopeBible->setChecked(true);
    else if (m_scopeModule)
        m_scopeModule->setChecked(true);
    if (m_caseSensitive)
        m_caseSensitive->setChecked(st.value(QStringLiteral("search/case"), false).toBool());
    if (m_wholePhrase)
        m_wholePhrase->setChecked(st.value(QStringLiteral("search/wholePhrase"), false).toBool());
    if (m_wholeWord)
        m_wholeWord->setChecked(st.value(QStringLiteral("search/wholeWord"), false).toBool());
    if (m_allForms)
        m_allForms->setChecked(st.value(QStringLiteral("search/allForms"), false).toBool());
    // В сохранённых настройках могло остаться несколько режимов — оставляем один.
    {
        const QList<QCheckBox *> modes = {m_allForms, m_wholeWord, m_wholePhrase};
        bool kept = false;
        for (QCheckBox *box : modes) {
            if (!box || !box->isChecked())
                continue;
            if (kept)
                box->setChecked(false);
            else
                kept = true;
        }
    }
    const bool donutMode = st.value(QStringLiteral("search/statsMode"), QStringLiteral("bars"))
                               .toString() == QLatin1String("donut");
    if (m_statsDonutBtn)
        m_statsDonutBtn->setChecked(donutMode);
    if (m_statsBarsBtn)
        m_statsBarsBtn->setChecked(!donutMode);
    if (m_stats)
        static_cast<StatsBarWidget *>(m_stats)->setMode(
            donutMode ? StatsBarWidget::Mode::Donut : StatsBarWidget::Mode::Bars);
    const QString q = st.value(QStringLiteral("search/query")).toString();
    if (!q.isEmpty() && m_query) {
        m_query->setText(q);
        // Не запускаем поиск автоматически — окно должно открываться быстро.
    }
}

bool SearchDialog::parseReference(const QString &q, QString *bookOut, int *chapterOut,
                                  int *verseOut, int *verseEndOut)
{
    static const QRegularExpression re(QStringLiteral(
        "^\\s*((?:[1-3]\\s*)?[A-Za-zА-Яа-яЁё][A-Za-zА-Яа-яЁё.\\-\\s]*?)\\s+(\\d+)"
        "(?:\\s*[:.,]\\s*(\\d+)(?:\\s*[-–—]\\s*(\\d+))?)?\\s*$"));
    const auto m = re.match(q);
    if (!m.hasMatch())
        return false;
    *bookOut = m.captured(1).trimmed();
    *chapterOut = m.captured(2).toInt();
    *verseOut = m.captured(3).toInt();
    *verseEndOut = m.captured(4).toInt();
    if (*verseEndOut < *verseOut)
        *verseEndOut = *verseOut;
    return !bookOut->isEmpty() && *chapterOut > 0;
}

int SearchDialog::findBookForAlias(const Module *mod, const QString &alias)
{
    if (!mod)
        return -1;
    const QString a = bookKey(alias);
    if (a.isEmpty())
        return -1;
    int bestId = -1;
    int bestScore = -1;
    for (const BookInfo &bi : mod->books()) {
        const QString fullK = bookKey(bi.fullName);
        const QString shortK = bookKey(bi.shortName);
        QString abbrK;
        const int canon = mod->canonicalBookNumber(bi.id);
        if (canon >= 1 && canon <= 66)
            abbrK = bookKey(Module::bookAbbr(canon));
        int score = -1;
        if ((!abbrK.isEmpty() && abbrK == a) || fullK == a || shortK == a)
            score = 3;
        else if (a.size() >= 2
                 && ((!abbrK.isEmpty() && abbrK.startsWith(a))
                     || fullK.startsWith(a) || shortK.startsWith(a)))
            score = 2;
        else if (a.size() >= 3 && (fullK.contains(a) || shortK.contains(a)))
            score = 1;
        if (score > bestScore) {
            bestScore = score;
            bestId = bi.id;
        }
    }
    return bestId;
}

bool SearchDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (m_preview && watched == m_preview->viewport()
        && event->type() == QEvent::MouseButtonRelease) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton) {
            onActivate();
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}


void SearchDialog::updatePreview()
{
    if (!m_preview)
        return;
    auto *it = m_results ? m_results->currentItem() : nullptr;
    if (!it || !it->data(Qt::UserRole).isValid()) {
        m_preview->setPlainText(QString::fromUtf8(
            "Выберите место в списке слева — здесь появится текст.\n"
            "Кликните по этому тексту, чтобы открыть место в основном окне."));
        return;
    }
    Module *mod = reinterpret_cast<Module *>(it->data(Qt::UserRole).toULongLong());
    const int book = it->data(Qt::UserRole + 1).toInt();
    const int chapter = it->data(Qt::UserRole + 2).toInt();
    const int verse = it->data(Qt::UserRole + 3).toInt();
    if (!mod || !mod->isValid())
        return;
    const QString abbr = resultBookLabel(mod, book);
    const QString header = QString::fromUtf8("%1 · %2 %3:%4")
                               .arg(mod->name(), abbr).arg(chapter).arg(verse);
    QString text = plainFromHtml(mod->getVerseText(book, chapter, verse));
    if (text.isEmpty())
        text = QString::fromUtf8("Текст места не найден.");
    const Theme &th = Theme::instance();
    const bool caseSensitive = m_caseSensitive && m_caseSensitive->isChecked();
    const bool exactPhrase = m_wholePhrase && m_wholePhrase->isChecked();
    const bool wholeWord = m_wholeWord && m_wholeWord->isChecked();
    const bool allForms = m_allForms && m_allForms->isChecked();
    QString body = highlightPlainHtml(text, m_query ? m_query->text() : QString(),
                                      caseSensitive, exactPhrase, wholeWord, allForms);
    body.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    m_preview->setHtml(QStringLiteral(
        "<div style='color:%1; font-weight:700; margin-bottom:6px;'>%2</div>"
        "<div style='line-height:1.5;'>%3</div>")
        .arg(th.muted().name(), header.toHtmlEscaped(), body));
    m_preview->moveCursor(QTextCursor::Start);
}

void SearchDialog::runSearch()
{
    const QString q = m_query->text().trimmed();
    if (q.isEmpty()) {
        m_status->setText(QString::fromUtf8("Введите слово или фразу для поиска."));
        m_results->clear();
        m_target = SearchTarget();
        m_statsFilter.clear();
        m_statsData.clear();
        if (m_stats) {
            auto *w = static_cast<StatsBarWidget *>(m_stats);
            w->setBars({});
            w->setQueryText(QString());
        }
        if (m_statsInfo)
            m_statsInfo->clear();
        if (m_detailsBtn)
            m_detailsBtn->setEnabled(false);
        if (m_preview)
            m_preview->setPlainText(QString::fromUtf8(
                "Выберите место в списке слева — здесь появится текст.\n"
                "Кликните по этому тексту, чтобы открыть место в основном окне."));
        return;
    }
    if (!m_manager) {
        m_status->setText(QString::fromUtf8("Менеджер модулей недоступен."));
        return;
    }

    saveSearchState();

    QVector<Module *> mods;
    if (m_scopeModule && m_scopeModule->isChecked()) {
        if (m_current && m_current->isValid())
            mods.append(m_current);
    } else if (m_scopeBible && m_scopeBible->isChecked()) {
        for (Module *m : m_manager->modules())
            if (m && m->isValid() && m->isBibleText())
                mods.append(m);
    } else {
        for (Module *m : m_manager->modules())
            if (m && m->isValid())
                mods.append(m);
    }
    if (mods.isEmpty()) {
        m_status->setText(QString::fromUtf8("Нет подходящих модулей для поиска."));
        m_results->clear();
        return;
    }

    m_results->clear();
    m_statsFilter.clear();
    m_statsData.clear();
    if (m_stats) {
        auto *w = static_cast<StatsBarWidget *>(m_stats);
        w->setBars({});
        w->setQueryText(q);
    }
    if (m_statsInfo)
        m_statsInfo->clear();
    m_status->setText(QString::fromUtf8("Идёт поиск…"));
    QApplication::setOverrideCursor(Qt::WaitCursor);

    const bool cs = m_caseSensitive && m_caseSensitive->isChecked();
    const bool exact = m_wholePhrase && m_wholePhrase->isChecked();
    const bool wholeWord = m_wholeWord && m_wholeWord->isChecked();
    const bool allForms = m_allForms && m_allForms->isChecked();
    const int perModule = 300;
    const int totalCap = 1000;
    int total = 0;
    int modsHit = 0;
    bool capped = false;
    m_results->setUpdatesEnabled(false);

    QMap<QString, int> counts;
    auto addHit = [&](Module *m, const SearchHit &h, const QString &hlQuery) {
        const QString abbr = resultBookLabel(m, h.book);
        counts[abbr]++;
        if (total >= totalCap)
            return;
        const QString place = QString::fromUtf8("%1 %2:%3").arg(abbr).arg(h.chapter).arg(h.verse);
        const QString label = QString::fromUtf8("%1 · %2 — %3").arg(m->name(), place, h.snippet);
        auto *it = new QListWidgetItem(label, m_results);
        it->setData(Qt::UserRole + 9,
                    resultItemHtml(m->name(), place, h.snippet, hlQuery,
                                   cs, exact, wholeWord, allForms));
        it->setData(Qt::UserRole,
                    static_cast<qulonglong>(reinterpret_cast<quintptr>(m)));
        it->setData(Qt::UserRole + 1, h.book);
        it->setData(Qt::UserRole + 2, h.chapter);
        it->setData(Qt::UserRole + 3, h.verse);
        it->setData(Qt::UserRole + 4, hlQuery);
        it->setData(Qt::UserRole + 5, place);
        it->setData(Qt::UserRole + 6, abbr);
        it->setData(Qt::UserRole + 7, wholeWord);
        it->setData(Qt::UserRole + 8, allForms);
        it->setToolTip(QString::fromUtf8("%1\n%2").arg(m->name(), place));
        ++total;
    };

    // Ссылка с сокращением книги: «Ин 3:16», «1 Кор 13:4», «Пс 22».
    QString refBook;
    int refChapter = 0;
    int refVerse = 0;
    int refVerseEnd = 0;
    bool refMatched = false;
    if (parseReference(q, &refBook, &refChapter, &refVerse, &refVerseEnd)) {
        for (Module *m : mods) {
            if (capped)
                break;
            const int bookId = findBookForAlias(m, refBook);
            if (bookId < 0)
                continue;
            QVector<int> verses;
            if (refVerse > 0) {
                for (int v = refVerse; v <= refVerseEnd; ++v)
                    verses.append(v);
            } else {
                verses = m->verseNumbers(bookId, refChapter);
            }
            int perMod = 0;
            bool added = false;
            for (int v : verses) {
                QString text = plainFromHtml(m->getVerseText(bookId, refChapter, v));
                if (text.isEmpty())
                    continue;
                SearchHit h;
                h.book = bookId;
                h.chapter = refChapter;
                h.verse = v;
                h.bookName = m->bookNameById(bookId);
                h.snippet = text.length() > 140 ? text.left(137) + QStringLiteral("…") : text;
                addHit(m, h, QString());
                added = true;
                if (total >= totalCap) {
                    capped = true;
                    break;
                }
                if (++perMod >= perModule)
                    break;
            }
            if (added) {
                refMatched = true;
                ++modsHit;
            }
        }
    }

    if (!refMatched) {
        for (Module *m : mods) {
            const auto hits = m->search(q, 0, cs, exact, wholeWord, allForms);
            if (hits.isEmpty())
                continue;
            ++modsHit;
            for (const auto &h : hits) {
                addHit(m, h, q);
            }
            if (total >= totalCap)
                capped = true;
        }
    }

    // Статистика по книгам
    m_statsData.clear();
    for (auto it = counts.begin(); it != counts.end(); ++it)
        m_statsData.append(qMakePair(it.key(), it.value()));
    std::sort(m_statsData.begin(), m_statsData.end(),
              [](const QPair<QString, int> &a, const QPair<QString, int> &b) {
                  const int ia = bookCanonicalIndex(a.first);
                  const int ib = bookCanonicalIndex(b.first);
                  if (ia != ib)
                      return ia < ib;
                  return a.second > b.second;
              });
    if (m_stats) {
        QVector<StatsBarWidget::Bar> bars;
        qint64 sum = 0;
        for (const auto &p : m_statsData) {
            StatsBarWidget::Bar b;
            b.label = p.first;
            b.count = p.second;
            bars.append(b);
            sum += p.second;
        }
        auto *w = static_cast<StatsBarWidget *>(m_stats);
        w->setQueryText(q);
        w->setBars(bars);
        if (m_statsInfo)
            m_statsInfo->setText(QString::fromUtf8("Стихов: %1 · Книг: %2")
                                     .arg(sum).arg(m_statsData.size()));
    }
    if (m_detailsBtn)
        m_detailsBtn->setEnabled(!m_statsData.isEmpty());

    m_results->setUpdatesEnabled(true);
    QApplication::restoreOverrideCursor();

    if (total == 0) {
        m_status->setText(QString::fromUtf8("Ничего не найдено (модулей: %1).").arg(mods.size()));
    } else if (refMatched) {
        m_status->setText(QString::fromUtf8("Найдено по ссылке: %1.").arg(total));
    } else if (capped) {
        m_status->setText(QString::fromUtf8(
            "Показано %1 результатов — достигнут предел. Уточните запрос.").arg(total));
    } else {
        m_status->setText(QString::fromUtf8("Найдено %1 в %2 модулях (из %3).")
                              .arg(total).arg(modsHit).arg(mods.size()));
    }
    applyStatsFilter();
    if (m_results->count() > 0)
        m_results->setCurrentRow(0);
    updatePreview();
}

void SearchDialog::applyStatsFilter()
{
    if (!m_results)
        return;
    for (int i = 0; i < m_results->count(); ++i) {
        auto *it = m_results->item(i);
        if (!it)
            continue;
        const QString book = it->data(Qt::UserRole + 6).toString();
        bool visible = m_statsFilter.isEmpty() || book == m_statsFilter;
        it->setHidden(!visible);
    }
    if (m_stats)
        static_cast<StatsBarWidget *>(m_stats)->setFilterLabel(m_statsFilter);
}

void SearchDialog::onActivate()
{
    auto *it = m_results ? m_results->currentItem() : nullptr;
    if (!it || !it->data(Qt::UserRole).isValid())
        return;
    m_target.module = reinterpret_cast<Module *>(it->data(Qt::UserRole).toULongLong());
    m_target.book = it->data(Qt::UserRole + 1).toInt();
    m_target.chapter = it->data(Qt::UserRole + 2).toInt();
    m_target.verse = it->data(Qt::UserRole + 3).toInt();
    m_target.query = it->data(Qt::UserRole + 4).toString();
    m_target.wholeWord = it->data(Qt::UserRole + 7).toBool();
    m_target.allForms = it->data(Qt::UserRole + 8).toBool();
    emit navigateRequested(m_target);
}
