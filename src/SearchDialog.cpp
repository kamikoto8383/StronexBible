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
#include <QMessageBox>
#include <QRegularExpression>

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
    explicit StatsBarWidget(QWidget *parent = nullptr) : QWidget(parent) { setMinimumSize(400, 180); setAutoFillBackground(true); }
    void setBars(const QVector<Bar> &bars) {
        m_bars = bars;
        const int n = m_bars.size();
        if (n == 0)
            m_minWidth = 400;
        else
            m_minWidth = kMargin * 2 + n * kMinBarW + (n - 1) * kGap;
        setMinimumWidth(qMax(m_minWidth, 100));
        setMinimumHeight(180);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        updateGeometry();
        update();
    }
    QSize sizeHint() const override { return QSize(qMax(m_minWidth, 100), 200); }
    const QVector<Bar> &bars() const { return m_bars; }
    void setOnClick(std::function<void(int)> fn) { m_onClick = std::move(fn); }
protected:
    void resizeEvent(QResizeEvent *) override { update(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), palette().base());
        if (m_bars.isEmpty())
            return;
        int maxCount = 1;
        for (const auto &b : m_bars)
            maxCount = qMax(maxCount, b.count);
        const Metrics m = metrics();
        const int plotH = qMax(2, height() - kMargin * 2 - kLabelH - kCountH);
        const QFontMetrics fm(font());
        p.setPen(palette().text().color());
        for (int i = 0; i < m_bars.size(); ++i) {
            const double xd = m.x0 + i * (m.barW + kGap);
            const int x = qRound(xd);
            const int bw = qMax(1, qRound(xd + m.barW) - x);
            const int h = qMax(2, int((double)m_bars[i].count / maxCount * plotH));
            const int y = kMargin + kCountH + (plotH - h);
            p.fillRect(QRect(x, y, bw, h), QColor(0xe6, 0x7e, 0x22));
            const QString num = fm.elidedText(QString::number(m_bars[i].count),
                                              Qt::ElideRight, bw);
            p.drawText(QRect(x, kMargin, bw, kCountH), Qt::AlignCenter, num);
            // подпись книги; при узком столбике текст аккуратно сокращается
            const QString lbl = fm.elidedText(m_bars[i].label, Qt::ElideRight, bw);
            p.drawText(QRect(x, height() - kLabelH - kMargin, bw, kLabelH),
                       Qt::AlignCenter, lbl);
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (m_onClick) {
            const int idx = barAt(e->pos());
            if (idx >= 0)
                m_onClick(idx);
        }
        QWidget::mousePressEvent(e);
    }
private:
    static constexpr int kMargin = 8;
    static constexpr int kGap = 8;
    static constexpr int kMinBarW = 18;
    static constexpr int kLabelH = 20;
    static constexpr int kCountH = 20;

    struct Metrics { double x0; double barW; };
    // Столбики делят всю ширину окна поровну: пустых полей по краям нет.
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
    QVector<Bar> m_bars;
    int m_minWidth = 0;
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
               "QSplitter::handle:hover { background-color: transparent; }")
               .arg(th.base().name(), th.text().name(), th.border().name());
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
    optionsRow->addWidget(m_wholePhrase);
    optionsRow->addSpacing(14);
    optionsRow->addWidget(m_caseSensitive);
    optionsRow->addSpacing(14);
    optionsRow->addWidget(m_wholeWord);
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

    // Панель статистики поиска: столбики по книгам.
    auto *statsRow = new QHBoxLayout;
    statsRow->addWidget(new QLabel(QString::fromUtf8("Статистика поиска:"), this));
    statsRow->addStretch(1);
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
            QString txt;
            for (const auto &p : m_statsData)
                txt += QString::fromUtf8("%1 — %2\n").arg(p.first).arg(p.second);
            QMessageBox::information(this, QString::fromUtf8("Статистика поиска"), txt);
        });
    }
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

static QString highlightPreviewText(const QString &escapedText, const QString &query, bool wholeWord)
{
    if (query.trimmed().isEmpty() || escapedText.isEmpty())
        return escapedText;
    struct Span { int start; int end; };
    QList<Span> spans;
    auto addMatches = [&](const QString &term) {
        if (term.isEmpty()) return;
        QString pattern = QRegularExpression::escape(term);
        if (wholeWord && !term.contains(QLatin1Char(' ')))
            pattern = QStringLiteral("(?<!\\p{L})") + pattern + QStringLiteral("(?!\\p{L})");
        QRegularExpression re(pattern,
                              QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
        auto it = re.globalMatch(escapedText);
        while (it.hasNext()) {
            auto m = it.next();
            spans.append({(int)m.capturedStart(), (int)m.capturedEnd()});
        }
    };
    const QString q = query.trimmed().simplified().toHtmlEscaped();
    if (q.contains(QLatin1Char(' '))) {
        addMatches(q);
    }
    if (spans.isEmpty()) {
        const QStringList words = q.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        for (const QString &w : words) {
            if (w.length() < 2) continue;
            addMatches(w);
        }
    }
    if (spans.isEmpty() && !q.contains(QLatin1Char(' ')) && q.length() >= 2)
        addMatches(q);
    if (spans.isEmpty())
        return escapedText;
    std::sort(spans.begin(), spans.end(), [](const Span &a, const Span &b){ return a.start < b.start; });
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
            out += escapedText.mid(pos, s.start - pos);
        out += QStringLiteral("<mark style=\"background:#fff3a0;color:#1a2a3a;padding:0 2px;border-radius:2px;font-weight:600;\">");
        out += escapedText.mid(s.start, s.end - s.start);
        out += QStringLiteral("</mark>");
        pos = s.end;
    }
    if (pos < escapedText.size())
        out += escapedText.mid(pos);
    return out;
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
    QString body = text.toHtmlEscaped();
    const bool wholeWord = m_wholeWord && m_wholeWord->isChecked();
    body = highlightPreviewText(body, m_query ? m_query->text() : QString(), wholeWord);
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
        if (m_stats)
            static_cast<StatsBarWidget *>(m_stats)->setBars({});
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
    if (m_stats)
        static_cast<StatsBarWidget *>(m_stats)->setBars({});
    m_status->setText(QString::fromUtf8("Идёт поиск…"));
    QApplication::setOverrideCursor(Qt::WaitCursor);

    const bool cs = m_caseSensitive && m_caseSensitive->isChecked();
    const bool exact = m_wholePhrase && m_wholePhrase->isChecked();
    const bool wholeWord = m_wholeWord && m_wholeWord->isChecked();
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
        it->setData(Qt::UserRole,
                    static_cast<qulonglong>(reinterpret_cast<quintptr>(m)));
        it->setData(Qt::UserRole + 1, h.book);
        it->setData(Qt::UserRole + 2, h.chapter);
        it->setData(Qt::UserRole + 3, h.verse);
        it->setData(Qt::UserRole + 4, hlQuery);
        it->setData(Qt::UserRole + 5, place);
        it->setData(Qt::UserRole + 6, abbr);
        it->setData(Qt::UserRole + 7, wholeWord);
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
            const auto hits = m->search(q, 0, cs, exact, wholeWord);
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
        for (const auto &p : m_statsData) {
            StatsBarWidget::Bar b;
            b.label = p.first;
            b.count = p.second;
            bars.append(b);
        }
        static_cast<StatsBarWidget *>(m_stats)->setBars(bars);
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
    emit navigateRequested(m_target);
}
