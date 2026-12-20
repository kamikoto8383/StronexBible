#include "Theme.h"

#include <QApplication>
#include <QPalette>
#include <QStyleFactory>
#include <QSettings>
#include <QDir>
#include <QRegularExpression>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QEnterEvent>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QToolTip>
#include <QSignalBlocker>
#include <QtMath>

static QSettings &themeSettings()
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

Theme &Theme::instance()
{
    static Theme t;
    return t;
}

Theme::Theme()
{
    const QString saved = themeSettings().value(QStringLiteral("ui/theme")).toString();
    m_mode = (saved.compare(QLatin1String("dark"), Qt::CaseInsensitive) == 0) ? Dark : Light;
}

void Theme::setDark(bool dark)
{
    const Mode next = dark ? Dark : Light;
    if (m_mode == next)
        return;
    m_mode = next;
    themeSettings().setValue(QStringLiteral("ui/theme"),
                             dark ? QStringLiteral("dark") : QStringLiteral("light"));
    themeSettings().sync();
    apply();
    emit changed(dark);
}

void Theme::loadAndApply()
{
    apply();
}

// --- Цвета -----------------------------------------------------------------

QColor Theme::window() const
{
    return isDark() ? QColor(0x2c, 0x26, 0x20) : QColor(0xf3, 0xed, 0xe1);
}

QColor Theme::base() const
{
    return isDark() ? QColor(0x1e, 0x1a, 0x16) : QColor(0xff, 0xfa, 0xf0);
}

QColor Theme::card() const
{
    return isDark() ? QColor(0x2a, 0x24, 0x1e) : QColor(0xff, 0xf8, 0xe8);
}

QColor Theme::text() const
{
    return isDark() ? QColor(0xf0, 0xe6, 0xd6) : QColor(0x2a, 0x1f, 0x14);
}

QColor Theme::muted() const
{
    return isDark() ? QColor(0xa8, 0x98, 0x82) : QColor(0x7a, 0x6a, 0x56);
}

QColor Theme::accent() const
{
    return isDark() ? QColor(0xe0, 0x90, 0x00) : QColor(0xc4, 0x7a, 0x20);
}

QColor Theme::border() const
{
    return isDark() ? QColor(0x5a, 0x4e, 0x40) : QColor(0xd2, 0xc2, 0xa8);
}

QColor Theme::selection() const
{
    return isDark() ? QColor(0x4a, 0x40, 0x34) : QColor(0xec, 0xdc, 0xc0);
}

QColor Theme::selectionText() const
{
    return isDark() ? QColor(0xff, 0xf8, 0xe8) : QColor(0x2a, 0x1f, 0x14);
}

QColor Theme::inputBg() const
{
    return isDark() ? QColor(0x1e, 0x1a, 0x16) : QColor(0xff, 0xfd, 0xf8);
}

QColor Theme::hover() const
{
    return isDark() ? QColor(0x3a, 0x32, 0x2c) : QColor(0xf0, 0xe4, 0xce);
}

QColor Theme::buttonBg() const
{
    return isDark() ? QColor(0x4a, 0x40, 0x34) : QColor(0xe9, 0xdc, 0xc4);
}

QColor Theme::menuBg() const
{
    return isDark() ? QColor(0x2c, 0x26, 0x20) : QColor(0xff, 0xfc, 0xf5);
}

QColor Theme::menuText() const
{
    return isDark() ? QColor(0xf0, 0xe6, 0xd6) : QColor(0x2a, 0x1f, 0x14);
}

QColor Theme::menuBorder() const
{
    return isDark() ? QColor(0x6a, 0x5a, 0x48) : QColor(0xd2, 0xc2, 0xa8);
}

QColor Theme::scrollTrack() const
{
    return isDark() ? QColor(0x24, 0x1f, 0x1a) : QColor(0xf0, 0xe6, 0xd0);
}

QColor Theme::scrollHandle() const
{
    return isDark() ? QColor(0x6a, 0x5a, 0x48) : QColor(0xc4, 0xb0, 0x90);
}

QColor Theme::paper() const
{
    return isDark() ? QColor(0x1e, 0x1a, 0x16) : QColor(0xf7, 0xf0, 0xe0);
}

QColor Theme::paperBorder() const
{
    return isDark() ? QColor(0x4a, 0x40, 0x38) : QColor(0xd4, 0xc4, 0xa8);
}

QColor Theme::link() const
{
    return isDark() ? QColor(0xe0, 0xb0, 0x70) : QColor(0x6b, 0x3a, 0x1a);
}

QColor Theme::softHighlight() const
{
    // Мягкая заливка активного стиха: тёплый приглушённый тон, без «жёлтого».
    // Область чтения всегда пергаментная (светлая), поэтому в тёмной теме
    // заливка тоже должна быть светлой, иначе текст становится нечитаемым.
    return isDark() ? QColor(0xd9, 0xc9, 0xa8) : QColor(0xd9, 0xc9, 0xa8);
}

QColor Theme::highlightMark() const
{
    // Подсветка поиска/параллелей — спокойный серо-синий, без «жёлтого»
    return isDark() ? QColor(0x3a, 0x42, 0x4c) : QColor(0xd8, 0xe0, 0xea);
}

QColor Theme::highlightMarkText() const
{
    return isDark() ? QColor(0xf0, 0xe6, 0xd6) : QColor(0x2a, 0x1f, 0x14);
}

// --- Стили ----------------------------------------------------------------

QString Theme::menuStyleSheet() const
{
    return QStringLiteral(
        "QMenu {"
        "  background-color: %1;"
        "  color: %2;"
        "  border: 1px solid %3;"
        "  border-radius: 10px;"
        "  padding: 6px 4px;"
        "}"
        "QMenu::item {"
        "  background: transparent;"
        "  color: %2;"
        "  padding: 8px 22px 8px 18px;"
        "  border-radius: 6px;"
        "  margin: 2px 6px;"
        "}"
        "QMenu::item:selected {"
        "  background-color: %4;"
        "  color: %5;"
        "}"
        "QMenu::item:disabled { color: %6; }"
        "QMenu::separator {"
        "  height: 1px;"
        "  background: %3;"
        "  margin: 4px 10px;"
        "}"
    )
        .arg(menuBg().name(), menuText().name(), menuBorder().name(),
             selection().name(), selectionText().name(), muted().name());
}

QString Theme::dialogStyleSheet() const
{
    return QStringLiteral(
        "QDialog { background-color: %1; color: %2; }"
        "QLabel { background-color: transparent; color: %2; }"
        "QListWidget {"
        "  background-color: %3; color: %2; border: 1px solid %4;"
        "  border-radius: 6px; outline: 0; font-size: 13px; padding: 4px;"
        "}"
        "QListWidget::item {"
        "  background-color: %3; color: %2; padding: 8px 10px; margin: 0;"
        "  border: none; border-bottom: 1px solid %5;"
        "}"
        "QListWidget::item:selected, QListWidget::item:selected:active,"
        "QListWidget::item:selected:!active {"
        "  background-color: %6; color: %7;"
        "}"
        "QListWidget::item:hover { background-color: %5; color: %7; }"
        "QScrollBar:vertical { background: %1; width: 14px; margin: 0; border: none; }"
        "QScrollBar::handle:vertical {"
        "  background: %8; min-height: 30px; border-radius: 7px; border: 1px solid %4;"
        "}"
        "QScrollBar::handle:vertical:hover { background: %4; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; background: none; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: %1; }"
        "QScrollBar:horizontal { background: %1; height: 12px; }"
        "QScrollBar::handle:horizontal { background: %8; border-radius: 5px; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; background: none; }"
        "QPushButton {"
        "  background-color: %9; color: %2; border: 1px solid %4;"
        "  border-radius: 6px; padding: 6px 14px; font-weight: 600;"
        "}"
        "QPushButton:hover { background-color: %6; color: %7; }"
        "QPushButton:pressed { background-color: %5; color: %7; }"
        "QPushButton:disabled { color: %10; background: %1; border-color: %5; }"
        "QPushButton:checked { background-color: %11; color: #1a120a; border: 1px solid %11; }"
        "QLineEdit, QTextEdit, QPlainTextEdit {"
        "  background-color: %3; color: %2; border: 1px solid %4; border-radius: 5px;"
        "  selection-background-color: %6; selection-color: %7; padding: 3px 6px;"
        "}"
        "QProgressBar { background: %3; color: %2; border: 1px solid %4; border-radius: 5px; text-align: center; }"
        "QProgressBar::chunk { background: %11; border-radius: 4px; }"
    )
        .arg(window().name(), text().name(), base().name(), border().name(),
             hover().name(), selection().name(), selectionText().name(),
             scrollHandle().name(), buttonBg().name(), muted().name(),
             accent().name());
}

void Theme::apply()
{
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    const QColor win = window();
    const QColor baseBg = base();
    const QColor fg = text();
    const QColor mutedFg = muted();
    const QColor sel = selection();
    const QColor borderC = border();

    QPalette p;
    p.setColor(QPalette::Window, win);
    p.setColor(QPalette::WindowText, fg);
    p.setColor(QPalette::Base, baseBg);
    p.setColor(QPalette::AlternateBase, hover());
    p.setColor(QPalette::ToolTipBase, menuBg());
    p.setColor(QPalette::ToolTipText, menuText());
    p.setColor(QPalette::Text, fg);
    p.setColor(QPalette::Button, buttonBg());
    p.setColor(QPalette::ButtonText, fg);
    p.setColor(QPalette::BrightText, isDark() ? QColor(0xff, 0xf8, 0xe8) : QColor(0xff, 0xff, 0xff));
    p.setColor(QPalette::Link, link());
    p.setColor(QPalette::LinkVisited, accent());
    p.setColor(QPalette::Highlight, sel);
    p.setColor(QPalette::HighlightedText, selectionText());
    p.setColor(QPalette::PlaceholderText, mutedFg);
    p.setColor(QPalette::Mid, borderC);
    p.setColor(QPalette::Dark, isDark() ? QColor(0x14, 0x11, 0x0e) : QColor(0xc4, 0xb4, 0x98));
    p.setColor(QPalette::Light, isDark() ? QColor(0x5a, 0x50, 0x44) : QColor(0xff, 0xff, 0xfc));
    for (int role = QPalette::Window; role <= QPalette::PlaceholderText; ++role) {
        const auto r = static_cast<QPalette::ColorRole>(role);
        const QColor c = p.color(QPalette::Active, r);
        p.setColor(QPalette::Inactive, r, c);
        p.setColor(QPalette::Disabled, r,
                   (role == QPalette::WindowText || role == QPalette::Text
                    || role == QPalette::ButtonText) ? mutedFg : c);
    }
    QApplication::setPalette(p);

    const QString css = QStringLiteral(
        "QMainWindow, QDialog { background-color: %1; color: %2; }"
        "QMenuBar { background-color: %1; color: %2; padding: 2px 4px; border: none; }"
        "QMenuBar::item { background: transparent; color: %2; padding: 5px 10px; border: 1px solid %7; border-radius: 5px; margin: 2px 3px; }"
        "QMenuBar::item:hover { background-color: %4; border-color: %13; }"
        "QMenuBar::item:selected { background-color: %4; border-color: %13; }"
        "QMenuBar::item:pressed { background-color: %3; border-color: %13; }"
        "QToolTip { background-color: %5; color: %6; border: 1px solid %7; padding: 4px 6px; }"
        "QStatusBar { background-color: %1; color: %8; }"
        "QStatusBar::item { border: none; }"
        "QWidget#centralRoot { background-color: %1; }"
        "QPushButton {"
        "  background-color: %9; color: %2; border: 1px solid %7;"
        "  border-radius: 6px; padding: 5px 12px;"
        "}"
        "QPushButton[compact=\"true\"] { padding: 0; min-width: 0; }"
        "QPushButton:hover { background-color: %4; color: %10; }"
        "QPushButton:pressed { background-color: %3; }"
        "QPushButton:disabled { color: %8; background-color: %1; border-color: %3; }"
        "QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox {"
        "  background-color: %11; color: %2; border: 1px solid %7;"
        "  border-radius: 5px; padding: 3px 7px;"
        "  selection-background-color: %12; selection-color: %10;"
        "}"
        "QLineEdit:focus, QComboBox:focus { border: 1px solid %13; }"
        "QComboBox QAbstractItemView {"
        "  background-color: %11; color: %2; border: 1px solid %7;"
        "  selection-background-color: %12; selection-color: %10; outline: 0;"
        "}"
        "QListWidget, QListView, QTreeWidget, QTableWidget, QTextEdit, QPlainTextEdit {"
        "  background-color: %11; color: %2; border: 1px solid %7;"
        "  border-radius: 5px; selection-background-color: %12; selection-color: %10;"
        "}"
        "QListWidget::item { padding: 5px 6px; border-radius: 4px; }"
        "QListWidget::item:selected { background-color: %12; color: %10; }"
        "QListWidget::item:hover { background-color: %4; }"
        "QTabWidget::pane { border: 1px solid %7; border-radius: 5px; background-color: %1; }"
        "QTabBar::tab {"
        "  background-color: %3; color: %2; border: 1px solid %7;"
        "  padding: 5px 12px; border-top-left-radius: 5px; border-top-right-radius: 5px;"
        "  margin-right: 2px;"
        "}"
        "QTabBar::tab:selected { background-color: %9; color: %2; border-bottom-color: %9; }"
        "QTabBar::tab:hover { background-color: %4; }"
        "QScrollBar:vertical { background: %14; width: 12px; margin: 0; border-radius: 6px; }"
        "QScrollBar::handle:vertical { background: %15; min-height: 28px; border-radius: 6px; }"
        "QScrollBar::handle:vertical:hover { background: %7; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; background: none; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: %14; }"
        "QScrollBar:horizontal { background: %14; height: 12px; margin: 0; border-radius: 6px; }"
        "QScrollBar::handle:horizontal { background: %15; min-width: 28px; border-radius: 6px; }"
        "QScrollBar::handle:horizontal:hover { background: %7; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; background: none; }"
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: %14; }"
        "QSplitter::handle { background-color: %8; width: 2px; }"
        "QSplitter::handle:hover { background-color: %8; }"
        "QGroupBox { border: 1px solid %7; border-radius: 6px; margin-top: 8px; padding-top: 8px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: %8; }"
        "QCheckBox, QRadioButton { color: %2; spacing: 6px; }"
        "QToolBar { background-color: %1; border: none; spacing: 4px; }"
        "QMenu { background-color: %5; color: %6; border: 1px solid %7; padding: 5px 4px; }"
        "QMenu::item { background: transparent; color: %6; padding: 7px 22px 7px 18px; border-radius: 6px; margin: 2px 4px; }"
        "QMenu::item:selected { background-color: %12; color: %10; }"
        "QMenu::item:disabled { color: %8; }"
        "QMenu::separator { height: 1px; background: %7; margin: 4px 10px; }"
    )
        .arg(window().name(), text().name(), base().name(), hover().name(),
             menuBg().name(), menuText().name(), menuBorder().name(), muted().name(),
             buttonBg().name(), selectionText().name(), inputBg().name(),
             selection().name(), accent().name(), scrollTrack().name(),
             scrollHandle().name());
    qApp->setStyleSheet(css);
}

QString Theme::adaptHtml(const QString &html) const
{
    if (!isDark() || html.isEmpty())
        return html;

    // Светлая «бумажная» разметка → тёмная палитра.
    static const QHash<QString, QString> map = {
        // фоны
        { QStringLiteral("#f7f0e0"), QStringLiteral("#1e1a16") },
        { QStringLiteral("#f7f0e4"), QStringLiteral("#1e1a16") },
        { QStringLiteral("#f6f1e6"), QStringLiteral("#1e1a16") },
        { QStringLiteral("#f0e6d0"), QStringLiteral("#241f1a") },
        { QStringLiteral("#fff8e8"), QStringLiteral("#2a241e") },
        { QStringLiteral("#fffaf0"), QStringLiteral("#2a241e") },
        { QStringLiteral("#fffdf8"), QStringLiteral("#2a241e") },
        { QStringLiteral("#f5efe4"), QStringLiteral("#2a241e") },
        { QStringLiteral("#f3e5f5"), QStringLiteral("#2b2133") },
        { QStringLiteral("#ede7f6"), QStringLiteral("#352a40") },
        { QStringLiteral("#e8dcc8"), QStringLiteral("#3a322c") },
        { QStringLiteral("#e8d5b5"), QStringLiteral("#3a322c") },
        { QStringLiteral("#e0c090"), QStringLiteral("#4a3d2a") },
        { QStringLiteral("#e0d0a0"), QStringLiteral("#4a4034") },
        { QStringLiteral("#e0d0b0"), QStringLiteral("#4a4038") },
        { QStringLiteral("#e0d2b8"), QStringLiteral("#4a4038") },
        { QStringLiteral("#eadcbe"), QStringLiteral("#4a4038") },
        { QStringLiteral("#d4c4a8"), QStringLiteral("#4a4038") },
        { QStringLiteral("#ddd0b8"), QStringLiteral("#4a4038") },
        { QStringLiteral("#ce93d8"), QStringLiteral("#6b4a7a") },
        // основной текст
        { QStringLiteral("#2c1810"), QStringLiteral("#e8dcc8") },
        { QStringLiteral("#1a120a"), QStringLiteral("#e8dcc8") },
        { QStringLiteral("#1c140c"), QStringLiteral("#e8dcc8") },
        { QStringLiteral("#3a2410"), QStringLiteral("#e8dcc8") },
        { QStringLiteral("#2a1a0c"), QStringLiteral("#e8dcc8") },
        { QStringLiteral("#4a2c0a"), QStringLiteral("#f0dcc0") },
        { QStringLiteral("#3a2a1a"), QStringLiteral("#d8c8b4") },
        { QStringLiteral("#5a3a14"), QStringLiteral("#e8c89a") },
        { QStringLiteral("#2a1f14"), QStringLiteral("#e8dcc8") },
        { QStringLiteral("#3a3228"), QStringLiteral("#cfc1ae") },
        { QStringLiteral("#311b92"), QStringLiteral("#d1c4e9") },
        // приглушённый текст
        { QStringLiteral("#6a5a40"), QStringLiteral("#a89882") },
        { QStringLiteral("#6a5a42"), QStringLiteral("#a89882") },
        { QStringLiteral("#6a5a4a"), QStringLiteral("#a89882") },
        { QStringLiteral("#8a7a68"), QStringLiteral("#9a8a76") },
        { QStringLiteral("#5a4a3a"), QStringLiteral("#b3a48e") },
        { QStringLiteral("#5a4030"), QStringLiteral("#c9b091") },
        { QStringLiteral("#666"), QStringLiteral("#a89882") },
        { QStringLiteral("#999"), QStringLiteral("#8a7a68") },
        { QStringLiteral("#333"), QStringLiteral("#c8b9a4") },
        { QStringLiteral("#444"), QStringLiteral("#b8a992") },
        { QStringLiteral("#888"), QStringLiteral("#9a8a76") },
        // акценты и ссылки
        { QStringLiteral("#8a5a2b"), QStringLiteral("#e0a45a") },
        { QStringLiteral("#6b3a1a"), QStringLiteral("#e0b070") },
        { QStringLiteral("#8a4a20"), QStringLiteral("#e8bc80") },
        { QStringLiteral("#a67c3d"), QStringLiteral("#c9964e") },
        { QStringLiteral("#8a7050"), QStringLiteral("#8a6a48") },
        { QStringLiteral("#6a1b9a"), QStringLiteral("#ce93d8") },
        // смысловые цвета
        { QStringLiteral("#8B0000"), QStringLiteral("#ff8a80") },
        { QStringLiteral("#b71c1c"), QStringLiteral("#ff8a80") },
        { QStringLiteral("#c62828"), QStringLiteral("#ff8a80") },
        { QStringLiteral("#2e7d32"), QStringLiteral("#81c784") },
        { QStringLiteral("#1565c0"), QStringLiteral("#64b5f6") },
    };

    static const QRegularExpression re(QStringLiteral("#([0-9a-fA-F]{6}|[0-9a-fA-F]{3})\\b"));
    QString out;
    out.reserve(html.size() + 64);
    int pos = 0;
    auto it = re.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        const int s = int(m.capturedStart());
        const int e = int(m.capturedEnd());
        out += html.mid(pos, s - pos);
        const QString key = m.captured(0).toLower();
        out += map.value(key, m.captured(0));
        pos = e;
    }
    out += html.mid(pos);
    return out;
}

// --- ThemeSwitch ------------------------------------------------------------

ThemeSwitch::ThemeSwitch(QWidget *parent)
    : QAbstractButton(parent)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setFixedSize(60, 28);
    setToolTip(QString::fromUtf8("Переключить тему: светлая / тёмная"));
    setAccessibleName(QString::fromUtf8("Переключатель темы"));
    setAccessibleDescription(QString::fromUtf8("Светлая и тёмная тема"));

    m_offset = Theme::instance().isDark() ? 1.0 : 0.0;
    {
        const QSignalBlocker block(this);
        setChecked(Theme::instance().isDark());
    }

    m_animation = new QVariantAnimation(this);
    m_animation->setDuration(180);
    m_animation->setEasingCurve(QEasingCurve::InOutCubic);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_offset = v.toReal();
        update();
    });

    connect(this, &QAbstractButton::toggled, this, [this](bool dark) {
        if (Theme::instance().isDark() != dark)
            Theme::instance().setDark(dark);
    });
    connect(&Theme::instance(), &Theme::changed, this, &ThemeSwitch::onThemeChanged);
}

QSize ThemeSwitch::sizeHint() const
{
    return QSize(60, 28);
}

void ThemeSwitch::onThemeChanged(bool dark)
{
    if (isChecked() != dark) {
        const QSignalBlocker block(this);
        setChecked(dark);
    }
    animateTo(dark ? 1.0 : 0.0);
    update();
}

void ThemeSwitch::animateTo(qreal target)
{
    if (!m_animation)
        return;
    m_animation->stop();
    m_animation->setStartValue(m_offset);
    m_animation->setEndValue(target);
    m_animation->start();
}

void ThemeSwitch::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    update();
    QAbstractButton::enterEvent(event);
}

void ThemeSwitch::leaveEvent(QEvent *event)
{
    m_hovered = false;
    update();
    QAbstractButton::leaveEvent(event);
}

void ThemeSwitch::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const bool dark = Theme::instance().isDark();
    const qreal t = qBound(0.0, m_offset, 1.0);
    const QRectF track(1.0, 2.0, width() - 2.0, height() - 4.0);
    const qreal radius = track.height() / 2.0;

    // Дорожка: тёплая светлая ↔ глубокий тёмный
    auto mix = [t](const QColor &a, const QColor &b) {
        return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                                a.greenF() + (b.greenF() - a.greenF()) * t,
                                a.blueF() + (b.blueF() - a.blueF()) * t);
    };
    const QColor trackLight(0xe6, 0xd8, 0xbe);
    const QColor trackDark(0x1a, 0x16, 0x12);
    QColor trackColor = mix(trackLight, trackDark);
    if (m_hovered)
        trackColor = trackColor.lighter(dark ? 118 : 104);
    const QColor edge = mix(QColor(0xc4, 0xa8, 0x7a), QColor(0x6a, 0x5a, 0x48));

    p.setPen(QPen(edge, 1.0));
    p.setBrush(trackColor);
    p.drawRoundedRect(track, radius, radius);

    // Лёгкий внутренний блик дорожки
    QLinearGradient shine(track.topLeft(), track.bottomLeft());
    shine.setColorAt(0.0, QColor(255, 255, 255, dark ? 10 : 55));
    shine.setColorAt(1.0, QColor(0, 0, 0, dark ? 28 : 8));
    p.setPen(Qt::NoPen);
    p.setBrush(shine);
    p.drawRoundedRect(track.adjusted(1.5, 1.5, -1.5, -1.5), radius - 1.5, radius - 1.5);

    // Ползунок
    const qreal knobD = track.height() - 6.0;
    const qreal knobX = track.left() + 3.0 + t * (track.width() - knobD - 6.0);
    const QRectF knob(knobX, track.top() + 3.0, knobD, knobD);

    // Мягкая тень под ползунком
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, dark ? 90 : 40));
    p.drawEllipse(knob.translated(0.0, 1.2));

    const QColor knobColor = mix(QColor(0xff, 0xfa, 0xf0), QColor(0x3d, 0x34, 0x2c));
    QRadialGradient grad(knob.center() - QPointF(knob.width() * 0.25, knob.height() * 0.3),
                         knob.width() * 0.85);
    grad.setColorAt(0.0, knobColor.lighter(dark ? 135 : 104));
    grad.setColorAt(1.0, knobColor);
    p.setBrush(grad);
    p.setPen(QPen(mix(QColor(0xd2, 0xc2, 0xa8), QColor(0x5a, 0x4e, 0x40)), 1.0));
    p.drawEllipse(knob);

    // Значок внутри ползунка: солнце ↔ месяц
    p.save();
    p.setClipRect(knob);
    const QPointF c = knob.center();
    const qreal sunAlpha = 1.0 - t;
    const qreal moonAlpha = t;
    const qreal iconPen = qMax(1.3, knobD * 0.075);

    if (sunAlpha > 0.01) {
        QColor sun(0xc4, 0x7a, 0x20);
        sun.setAlphaF(sunAlpha);
        QPen pen(sun, iconPen);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const qreal r = knobD * 0.16;
        p.drawEllipse(c, r, r);
        for (int i = 0; i < 8; ++i) {
            const qreal a = i * M_PI / 4.0;
            const QPointF d(qCos(a), qSin(a));
            p.drawLine(c + d * (r + knobD * 0.07), c + d * (r + knobD * 0.155));
        }
    }
    if (moonAlpha > 0.01) {
        QColor moon(0xf2, 0xd8, 0x9a);
        moon.setAlphaF(moonAlpha);
        p.setPen(Qt::NoPen);
        p.setBrush(moon);
        const qreal r = knobD * 0.22;
        QPainterPath moonPath;
        moonPath.addEllipse(c, r, r);
        QPainterPath cut;
        cut.addEllipse(c + QPointF(r * 0.55, -r * 0.42), r * 0.88, r * 0.88);
        p.drawPath(moonPath.subtracted(cut));
    }
    p.restore();

    // Тонкое золотое свечение фокуса
    if (hasFocus()) {
        QPen focus(Theme::instance().accent(), 1.6);
        p.setPen(focus);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(track.adjusted(-0.5, -0.5, 0.5, 0.5), radius + 0.5, radius + 0.5);
    }
}
