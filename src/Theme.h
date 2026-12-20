#ifndef THEME_H
#define THEME_H

#include <QObject>
#include <QColor>
#include <QString>
#include <QAbstractButton>

class QVariantAnimation;

/** Светлая и тёмная тема приложения.
 *  Хранит настройку в ~/.config/bibleapp/ui.ini (ui/theme),
 *  применяет палитру и общий стиль, перекрашивает HTML текста. */
class Theme : public QObject
{
    Q_OBJECT
public:
    enum Mode { Light, Dark };

    static Theme &instance();

    Mode mode() const { return m_mode; }
    bool isDark() const { return m_mode == Dark; }
    void setDark(bool dark);
    void toggle() { setDark(!isDark()); }

    /** Загрузить сохранённую тему и применить её ко всему приложению. */
    void loadAndApply();
    /** Применить текущую тему к QApplication. */
    void apply();

    // Основные цвета интерфейса
    QColor window() const;
    QColor base() const;
    QColor card() const;
    QColor text() const;
    QColor muted() const;
    QColor accent() const;
    QColor border() const;
    QColor selection() const;
    QColor selectionText() const;
    QColor inputBg() const;
    QColor hover() const;
    QColor buttonBg() const;
    QColor menuBg() const;
    QColor menuText() const;
    QColor menuBorder() const;
    QColor scrollTrack() const;
    QColor scrollHandle() const;
    QColor paper() const;
    QColor paperBorder() const;
    QColor link() const;
    QColor softHighlight() const;
    QColor highlightMark() const;
    QColor highlightMarkText() const;

    /** Стиль всплывающих меню (лупа, контекстное меню, меню-бар). */
    QString menuStyleSheet() const;
    /** Стиль диалогов (фильтр, менеджер модулей). */
    QString dialogStyleSheet() const;

    /** Перекрашивает светлую «бумажную» HTML-разметку под тёмную тему.
     *  В светлой теме возвращает строку без изменений. */
    QString adaptHtml(const QString &html) const;

signals:
    void changed(bool dark);

private:
    Theme();
    Mode m_mode = Light;
};

/** Красивый переключатель темы: солнце / луна, плавная анимация. */
class ThemeSwitch : public QAbstractButton
{
    Q_OBJECT
public:
    explicit ThemeSwitch(QWidget *parent = nullptr);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void onThemeChanged(bool dark);
    void animateTo(qreal target);

    qreal m_offset = 0.0; // 0 — светлая, 1 — тёмная
    bool m_hovered = false;
    QVariantAnimation *m_animation = nullptr;
};

#endif
