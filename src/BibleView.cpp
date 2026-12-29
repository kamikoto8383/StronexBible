#include <QUrl>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QPixmap>
#include <QIcon>
#include <QImage>
#include <QPair>
#include <functional>
#include <QApplication>
#include <QClipboard>
#include <QToolTip>
#include <QStatusBar>
#include <QTextDocument>
#include <QAbstractTextDocumentLayout>
#include <QCursor>
#include <QCoreApplication>
#include <QEventLoop>
#include <QStandardPaths>
#include <QDir>
#include <QDateTime>
#include <QHash>
#include <QFile>
#include <QTextStream>
#include <QUrlQuery>
#include <algorithm>
#include <QVector>
#include "BibleView.h"
#include "Theme.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QComboBox>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QListView>
#include <QStandardItem>
#include <QFrame>
#include <QAbstractItemView>
#include <QFontComboBox>
#include <QStyle>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <QPaintEvent>
#include <QTabWidget>
#include <QFontDatabase>
#include <QTextBrowser>
#include "AudioPlayer.h"
#include <QAudioOutput>
#include <QSlider>
#include <QFileInfo>
#include <QToolBar>
#include <QToolButton>
#include <QMainWindow>
#include <QSize>
#include <QWidget>
#include <QEasingCurve>
#include <QWheelEvent>
#include <QPropertyAnimation>
#include <QAbstractAnimation>
#include <QGraphicsOpacityEffect>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsPixmapItem>
#include <QImageReader>
#include <QFontMetrics>
#include <QShowEvent>
#include <QScrollBar>
#include <QScroller>
#include <QScrollerProperties>
#include <QLabel>
#include <QSizePolicy>
#include <QPushButton>
#include <QLineEdit>
#include <QEvent>
#include <QResizeEvent>
#include <QPalette>
#include <QColor>
#include <QListWidget>
#include <QSet>
#include <QSplitter>
#include <QTimer>
#include <QMetaObject>
#include <QPointer>
#include <QThread>
#include <QMenu>
#include <QListWidgetItem>
#include <QDialogButtonBox>
#include <QDialog>
#include <QCursor>
#include <QClipboard>
#include <QApplication>
#include <QGuiApplication>
#include <QAction>
#include <QTextCursor>
#include <QTextFragment>
#include <QTextBlock>
#include <QScrollBar>
#include <QScreen>
#include <QTextEdit>
#include <QColor>
#include <QHash>
#include <QSettings>
#include <QStandardPaths>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>


static QSettings &appSettings()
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

static void savePanelState(BibleView *view);

static void savePanelState(BibleView *view)
{
    if (!view || view->settingsSaveBlocked())
        return;
    QString key = QStringLiteral("panel/left");
    if (view->objectName() == QLatin1String("panelRight"))
        key = QStringLiteral("panel/right");
    QSettings &st = appSettings();
    st.setValue(key + QStringLiteral("/fontSize"), view->fontSize());
    st.setValue(key + QStringLiteral("/fontFamily"), view->fontFamily());
    if (view->module()) {
        st.setValue(key + QStringLiteral("/module"), view->module()->name());
        st.setValue(key + QStringLiteral("/book"), view->currentBook());
        st.setValue(key + QStringLiteral("/chapter"), view->currentChapter());
    }
    if (view->contentSplitter()) {
        const QList<int> sizes = view->contentSplitter()->sizes();
        if (sizes.size() >= 2 && sizes[0] + sizes[1] > 100) {
            st.setValue(key + QStringLiteral("/splitText"), sizes[0]);
            st.setValue(key + QStringLiteral("/splitSide"), sizes[1]);
        }
    }
    st.sync();
}

#include <QKeyEvent>
#include <QMouseEvent>
#include <QCloseEvent>
#include <QTextCursor>
#include <QTextFragment>
#include <QTextBlock>
#include <QScrollBar>
#include <QScreen>
#include <QTextEdit>
#include <QColor>
#include <QMessageBox>

static QStringList parallelRefs(int book, int chapter, int verse)
{
    QString key = QString("%1:%2:%3").arg(book).arg(chapter).arg(verse);
    static QHash<QString, QStringList> map;
    if (map.isEmpty()) {
        map["1:1:1"] = {QString::fromUtf8("Ин 1:1–3"), QString::fromUtf8("Евр 11:3")};
        map["1:1:3"] = {QString::fromUtf8("2 Кор 4:6")};
        map["43:1:1"] = {QString::fromUtf8("Быт 1:1"), QString::fromUtf8("1 Ин 1:1–2")};
        map["43:1:12"] = {QString::fromUtf8("Рим 8:14–16"), QString::fromUtf8("Гал 3:26")};
        map["19:1:1"] = {QString::fromUtf8("Иер 17:7–8")};
        map["19:1:3"] = {QString::fromUtf8("Иер 17:8")};
    }
    return map.value(key);
}


/** QComboBox, который всегда открывает список прямо под собой */
class AnchoredComboBox : public QComboBox
{
public:
    using QComboBox::QComboBox;

protected:
    void showPopup() override
    {
        // Больше видимых строк — длинный список книг / стихов
        if (maxVisibleItems() < 25)
            setMaxVisibleItems(25);

        QComboBox::showPopup();

        QAbstractItemView *v = view();
        if (v) {
            v->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
            v->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            // Не обрезать «10», «12»… до «…» (Qt 6 / Mint 22)
            v->setTextElideMode(Qt::ElideNone);
        }

        // Ширина popup по самому длинному пункту (+ запас под скролл), не уже комбобокса
        int contentW = width();
        {
            const QFontMetrics fm(v ? v->font() : font());
            for (int i = 0; i < count(); ++i)
                contentW = qMax(contentW, fm.horizontalAdvance(itemText(i)) + 8);
            contentW += 28; // padding + полоса прокрутки
            contentW = qMax(contentW, 72);
            // не раздувать на весь экран для длинных названий книг
            contentW = qMin(contentW, 420);
        }

        if (v)
            v->setMinimumWidth(contentW);

        QWidget *popup = this->findChild<QFrame *>();
        if (!popup) {
            if (v)
                popup = v->window();
        }
        if (!popup)
            return;

        if (popup->width() < contentW)
            popup->resize(contentW, popup->height());

        // Всегда открываем список вниз, под полем, и начинаем с первого пункта
        // (книги — с Ветхого Завета, главы — с 1-й), даже если выбрана середина.
        if (QScreen *scr = screen() ? screen() : QGuiApplication::primaryScreen()) {
            const QRect avail = scr->availableGeometry();
            const QPoint below = mapToGlobal(QPoint(0, height() + 2));
            int w = qMax(contentW, popup->width());
            int h = popup->height();
            int x = below.x();
            if (x + w > avail.right() - 4)
                x = avail.right() - 4 - w;
            if (x < avail.left() + 4)
                x = avail.left() + 4;
            const int roomBelow = avail.bottom() - below.y() - 4;
            if (roomBelow >= 80) {
                h = qMin(h, roomBelow);
                popup->setGeometry(x, below.y(), w, h);
            } else {
                // Снизу места нет — всё равно вниз, прижимаем к экрану
                h = qMin(h, qMax(80, avail.height() - 20));
                popup->setGeometry(x, avail.top() + 4, w, h);
            }
        }

        if (v) {
            v->scrollToTop();
            QPointer<QAbstractItemView> vp(v);
            QTimer::singleShot(0, this, [vp]() {
                if (vp)
                    vp->scrollToTop();
            });
        }
    }
};


// Плавная прокрутка колёсиком мыши для QTextBrowser

// ---------------------------------------------------------------------------
// Ссылки на стихи в сносках → все переводы
// ---------------------------------------------------------------------------

static QString normalizeRuBookAlias(QString s)
{
    // Кэш результатов (один и тот же алиас повторяется тысячами раз).
    static QHash<QString, QString> cache;
    const QString orig = s;
    if (cache.contains(orig))
        return cache.value(orig);
    s = s.trimmed();
    s.replace(QChar(0x00A0), QLatin1Char(' '));
    s.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    // звёздочка у второканонических книг: «Товит*», «Сирах*»
    s.remove(QLatin1Char('*'));
    // убрать точку в конце «Притч.» / «Ин.»
    while (s.endsWith(QLatin1Char('.')) || s.endsWith(QLatin1Char(',')))
        s.chop(1);
    s = s.trimmed();
    // «1-е», «1-я», «I », римские редко — унификация номера в начале
    {
        static const QRegularExpression reNum(
            QString::fromUtf8(R"(^([1-4])\s*[-–—.]?\s*(?:е|я|й|ой|ый|ое|ая)?\s+)"),
            QRegularExpression::CaseInsensitiveOption);
        s.replace(reNum, QStringLiteral("\\1 "));
    }
    // «2 кн. Ездры», «1 кн. Маккавейская» → «2 Ездры», «1 Маккавейская»
    {
        static const QRegularExpression reKn(
            QString::fromUtf8(R"(^([1-4])\s*кн\.?\s+)"),
            QRegularExpression::CaseInsensitiveOption);
        s.replace(reKn, QStringLiteral("\\1 "));
    }
    const QString low = s.toLower();

    // Ключи — нижний регистр; длинные первыми при поиске.
    // Источники сокращений: Синодальный, MyBible/BibleQuote (ph4), типичные комментарии/словари.
    static const struct { const char *key; const char *name; } kMap[] = {
        // --- Пятикнижие ---
        {"быт", "Бытие"}, {"бытие", "Бытие"}, {"gen", "Бытие"}, {"genesis", "Бытие"},
        {"исх", "Исход"}, {"исход", "Исход"}, {"ex", "Исход"}, {"exod", "Исход"}, {"exodus", "Исход"},
        {"лев", "Левит"}, {"левит", "Левит"}, {"lev", "Левит"}, {"levit", "Левит"},
        {"чис", "Числа"}, {"числ", "Числа"}, {"числа", "Числа"}, {"num", "Числа"}, {"numb", "Числа"},
        {"втор", "Второзаконие"}, {"второз", "Второзаконие"}, {"второзаконие", "Второзаконие"},
        {"deut", "Второзаконие"}, {"deuteronomy", "Второзаконие"},
        // --- Исторические ---
        {"нав", "Иисус Навин"}, {"ис.нав", "Иисус Навин"}, {"ис нав", "Иисус Навин"},
        {"иис нав", "Иисус Навин"}, {"иисус навин", "Иисус Навин"}, {"josh", "Иисус Навин"}, {"joshua", "Иисус Навин"},
        {"суд", "Судьи"}, {"судьи", "Судьи"}, {"judg", "Судьи"}, {"judges", "Судьи"},
        {"руф", "Руфь"}, {"руфь", "Руфь"}, {"ruth", "Руфь"},
        {"1 цар", "1 Царств"}, {"2 цар", "2 Царств"}, {"3 цар", "3 Царств"}, {"4 цар", "4 Царств"},
        {"1цар", "1 Царств"}, {"2цар", "2 Царств"}, {"3цар", "3 Царств"}, {"4цар", "4 Царств"},
        {"1 сам", "1 Царств"}, {"2 сам", "2 Царств"}, {"1sam", "1 Царств"}, {"2sam", "2 Царств"},
        {"1 царств", "1 Царств"}, {"2 царств", "2 Царств"}, {"3 царств", "3 Царств"}, {"4 царств", "4 Царств"},
        {"1 пар", "1 Паралипоменон"}, {"2 пар", "2 Паралипоменон"},
        {"1пар", "1 Паралипоменон"}, {"2пар", "2 Паралипоменон"},
        {"1 хр", "1 Паралипоменон"}, {"2 хр", "2 Паралипоменон"},
        {"1chron", "1 Паралипоменон"}, {"2chron", "2 Паралипоменон"},
        {"1 паралипоменон", "1 Паралипоменон"}, {"2 паралипоменон", "2 Паралипоменон"},
        {"езд", "Ездра"}, {"ездр", "Ездра"}, {"ездра", "Ездра"}, {"ezra", "Ездра"},
        {"неем", "Неемия"}, {"неемія", "Неемия"}, {"неемия", "Неемия"}, {"neh", "Неемия"}, {"nehemiah", "Неемия"},
        {"есф", "Есфирь"}, {"есфирь", "Есфирь"}, {"esth", "Есфирь"}, {"esther", "Есфирь"},
        // --- Учительные ---
        {"иов", "Иов"}, {"job", "Иов"},
        {"пс", "Псалтирь"}, {"псалом", "Псалтирь"}, {"псалм", "Псалтирь"}, {"псалтирь", "Псалтирь"},
        {"псалмы", "Псалтирь"}, {"ps", "Псалтирь"}, {"psa", "Псалтирь"}, {"psalm", "Псалтирь"}, {"psalms", "Псалтирь"},
        {"притч", "Притчи"}, {"прит", "Притчи"}, {"притчи", "Притчи"}, {"prov", "Притчи"}, {"proverbs", "Притчи"},
        {"еккл", "Екклесиаст"}, {"екклес", "Екклесиаст"}, {"екклесиаст", "Екклесиаст"},
        {"ecc", "Екклесиаст"}, {"eccl", "Екклесиаст"}, {"eccles", "Екклесиаст"},
        {"песн", "Песнь Песней"}, {"песнь", "Песнь Песней"}, {"песн п", "Песнь Песней"},
        {"song", "Песнь Песней"}, {"cant", "Песнь Песней"},
        // --- Пророки ---
        {"ис", "Исаия"}, {"исаия", "Исаия"}, {"исаія", "Исаия"}, {"isa", "Исаия"}, {"isaiah", "Исаия"},
        {"иер", "Иеремия"}, {"иерем", "Иеремия"}, {"иеремия", "Иеремия"}, {"jer", "Иеремия"}, {"jeremiah", "Иеремия"},
        {"плач", "Плач Иеремии"}, {"плач иер", "Плач Иеремии"}, {"плач иеремии", "Плач Иеремии"},
        {"lam", "Плач Иеремии"}, {"lamentations", "Плач Иеремии"},
        {"иез", "Иезекииль"}, {"иезек", "Иезекииль"}, {"иезекииль", "Иезекииль"}, {"ezek", "Иезекииль"},
        {"дан", "Даниил"}, {"даниил", "Даниил"}, {"dan", "Даниил"}, {"daniel", "Даниил"},
        {"ос", "Осия"}, {"осия", "Осия"}, {"hos", "Осия"}, {"hosea", "Осия"},
        {"иоил", "Иоиль"}, {"иоиль", "Иоиль"}, {"joel", "Иоиль"},
        {"ам", "Амос"}, {"амос", "Амос"}, {"amos", "Амос"},
        {"авд", "Авдий"}, {"авдий", "Авдий"}, {"obad", "Авдий"},
        {"ион", "Иона"}, {"иона", "Иона"}, {"jonah", "Иона"},
        {"мих", "Михей"}, {"михей", "Михей"}, {"mic", "Михей"}, {"micah", "Михей"},
        {"наум", "Наум"}, {"nah", "Наум"}, {"nahum", "Наум"},
        {"авв", "Аввакум"}, {"аввак", "Аввакум"}, {"аввакум", "Аввакум"}, {"hab", "Аввакум"},
        {"соф", "Софония"}, {"софон", "Софония"}, {"софония", "Софония"}, {"zeph", "Софония"},
        {"агг", "Аггей"}, {"аггей", "Аггей"}, {"hag", "Аггей"}, {"haggai", "Аггей"},
        {"зах", "Захария"}, {"захар", "Захария"}, {"захария", "Захария"}, {"zech", "Захария"},
        {"мал", "Малахия"}, {"малах", "Малахия"}, {"малахия", "Малахия"}, {"mal", "Малахия"},
        // --- Евангелия и Деяния ---
        {"мф", "От Матфея"}, {"мат", "От Матфея"}, {"матф", "От Матфея"}, {"матфея", "От Матфея"},
        {"матфей", "От Матфея"}, {"от матфея", "От Матфея"}, {"mt", "От Матфея"}, {"matt", "От Матфея"}, {"matthew", "От Матфея"},
        {"мк", "От Марка"}, {"мр", "От Марка"}, {"марк", "От Марка"}, {"марка", "От Марка"},
        {"от марка", "От Марка"}, {"mk", "От Марка"}, {"mrk", "От Марка"}, {"mark", "От Марка"},
        {"лк", "От Луки"}, {"лук", "От Луки"}, {"луки", "От Луки"}, {"лука", "От Луки"},
        {"от луки", "От Луки"}, {"lk", "От Луки"}, {"luke", "От Луки"},
        {"ин", "От Иоанна"}, {"иоан", "От Иоанна"}, {"иоанн", "От Иоанна"}, {"иоанна", "От Иоанна"}, {"от иоанна", "От Иоанна"},
        {"jn", "От Иоанна"}, {"joh", "От Иоанна"}, {"john", "От Иоанна"},
        {"деян", "Деяния"}, {"деяния", "Деяния"}, {"дея", "Деяния"}, {"acts", "Деяния"}, {"act", "Деяния"},
        // --- Соборные (имена как в kCanonicalBookNames) ---
        {"иак", "Иакова"}, {"иаков", "Иакова"}, {"иакова", "Иакова"}, {"jas", "Иакова"}, {"james", "Иакова"},
        {"1 пет", "1-е Петра"}, {"2 пет", "2-е Петра"}, {"1пет", "1-е Петра"}, {"2пет", "2-е Петра"},
        {"1 петра", "1-е Петра"}, {"2 петра", "2-е Петра"}, {"1pe", "1-е Петра"}, {"2pe", "2-е Петра"},
        {"1 ин", "1-е Иоанна"}, {"2 ин", "2-е Иоанна"}, {"3 ин", "3-е Иоанна"},
        {"1ин", "1-е Иоанна"}, {"2ин", "2-е Иоанна"}, {"3ин", "3-е Иоанна"},
        {"1 иоанна", "1-е Иоанна"}, {"2 иоанна", "2-е Иоанна"}, {"3 иоанна", "3-е Иоанна"},
        {"1jn", "1-е Иоанна"}, {"2jn", "2-е Иоанна"}, {"3jn", "3-е Иоанна"},
        {"иуд", "Иуды"}, {"иуда", "Иуды"}, {"иуды", "Иуды"}, {"jude", "Иуды"},
        // --- Павел ---
        {"рим", "К Римлянам"}, {"римл", "К Римлянам"}, {"римлянам", "К Римлянам"}, {"rom", "К Римлянам"}, {"romans", "К Римлянам"},
        {"1 кор", "1-е Коринфянам"}, {"2 кор", "2-е Коринфянам"}, {"1кор", "1-е Коринфянам"}, {"2кор", "2-е Коринфянам"},
        {"1 коринф", "1-е Коринфянам"}, {"2 коринф", "2-е Коринфянам"},
        {"1cor", "1-е Коринфянам"}, {"2cor", "2-е Коринфянам"},
        {"кор", "1-е Коринфянам"},
        {"гал", "К Галатам"}, {"галат", "К Галатам"}, {"галатам", "К Галатам"}, {"gal", "К Галатам"},
        {"еф", "К Ефесянам"}, {"ефес", "К Ефесянам"}, {"ефесянам", "К Ефесянам"}, {"eph", "К Ефесянам"}, {"ephesians", "К Ефесянам"},
        {"флп", "К Филиппийцам"}, {"филип", "К Филиппийцам"}, {"филиппийцам", "К Филиппийцам"}, {"phil", "К Филиппийцам"},
        {"кол", "К Колоссянам"}, {"колос", "К Колоссянам"}, {"колоссянам", "К Колоссянам"}, {"col", "К Колоссянам"},
        {"1 фес", "1-е Фессалоникийцам"}, {"2 фес", "2-е Фессалоникийцам"},
        {"1фес", "1-е Фессалоникийцам"}, {"2фес", "2-е Фессалоникийцам"},
        {"1 сол", "1-е Фессалоникийцам"}, {"2 сол", "2-е Фессалоникийцам"},
        {"1thess", "1-е Фессалоникийцам"}, {"2thess", "2-е Фессалоникийцам"},
        {"1 тим", "1-е Тимофею"}, {"2 тим", "2-е Тимофею"}, {"1тим", "1-е Тимофею"}, {"2тим", "2-е Тимофею"},
        {"1 тимоф", "1-е Тимофею"}, {"2 тимоф", "2-е Тимофею"}, {"1tim", "1-е Тимофею"}, {"2tim", "2-е Тимофею"},
        {"тит", "К Титу"}, {"титу", "К Титу"}, {"tit", "К Титу"}, {"titus", "К Титу"},
        {"флм", "К Филимону"}, {"филимон", "К Филимону"}, {"филимону", "К Филимону"}, {"phlm", "К Филимону"},
        {"евр", "К Евреям"}, {"евреям", "К Евреям"}, {"heb", "К Евреям"}, {"hebrews", "К Евреям"},
        {"откр", "Откровение"}, {"откровение", "Откровение"}, {"апок", "Откровение"}, {"apoc", "Откровение"},
        {"rev", "Откровение"}, {"revelation", "Откровение"},
        // --- Второканон / апокрифы (имена для ссылок; откроются, если есть в модуле) ---
        {"тов", "Товит"}, {"товит", "Товит"}, {"tob", "Товит"}, {"tobit", "Товит"},
        {"иудиф", "Иудифь"}, {"иудифь", "Иудифь"}, {"jdt", "Иудифь"}, {"judith", "Иудифь"},
        {"прем", "Премудрость Соломона"}, {"прем сол", "Премудрость Соломона"}, {"премудрость соломона", "Премудрость Соломона"},
        {"wis", "Премудрость Соломона"}, {"wisdom", "Премудрость Соломона"},
        {"сир", "Премудрость Сираха"}, {"сирах", "Премудрость Сираха"}, {"прем сир", "Премудрость Сираха"},
        {"sir", "Премудрость Сираха"}, {"sirach", "Премудрость Сираха"}, {"ecclus", "Премудрость Сираха"},
        {"вар", "Варух"}, {"варух", "Варух"}, {"bar", "Варух"}, {"baruch", "Варух"},
        {"посл иер", "Послание Иеремии"}, {"послание иеремии", "Послание Иеремии"},
        {"1 макк", "1 Маккавейская"}, {"2 макк", "2 Маккавейская"}, {"3 макк", "3 Маккавейская"},
        {"1макк", "1 Маккавейская"}, {"2макк", "2 Маккавейская"}, {"3макк", "3 Маккавейская"},
        {"1 маккав", "1 Маккавейская"}, {"2 маккав", "2 Маккавейская"}, {"3 маккав", "3 Маккавейская"},
        {"1macc", "1 Маккавейская"}, {"2macc", "2 Маккавейская"}, {"3macc", "3 Маккавейская"},
        {"1 езд", "2 Ездры"}, {"2 езд", "2 Ездры"}, {"3 езд", "3 Ездры"},
        {"2езд", "2 Ездры"}, {"3езд", "3 Ездры"},
        {"ман", "Молитва Манассии"}, {"молитва манассии", "Молитва Манассии"},
        {"дан греч", "Даниил"}, // греческие добавления часто ссылаются как Дан
    };

    struct Pair { QString key; QString name; };
    static QVector<Pair> entries;
    if (entries.isEmpty()) {
        entries.reserve(int(sizeof(kMap) / sizeof(kMap[0])));
        for (const auto &e : kMap)
            entries.append({QString::fromUtf8(e.key), QString::fromUtf8(e.name)});
        std::sort(entries.begin(), entries.end(),
                  [](const Pair &a, const Pair &b) { return a.key.size() > b.key.size(); });
    }

    auto compactify = [](QString t) {
        t.remove(QLatin1Char(' '));
        t.remove(QLatin1Char('.'));
        t.remove(QLatin1Char('-'));
        t.remove(QChar(0x2013));
        t.remove(QChar(0x2014));
        return t;
    };

    // 1) Точное совпадение
    for (const auto &e : entries) {
        if (low == e.key) {
            cache.insert(orig, e.name);
            return e.name;
        }
    }
    const QString compact = compactify(low);
    for (const auto &e : entries) {
        if (compact == compactify(e.key)) {
            cache.insert(orig, e.name);
            return e.name;
        }
    }
    // 2) Безопасные окончания: Матф/Матфея, Иоан/Иоанна, Кор/Коринфянам —
    //    без «иоанн»→«ион» и «тимофею»→«тит».
    static const char *const kSuffixes[] = {
        "", "а", "я", "е", "у", "ы", "и", "ов", "ев", "ин", "на", "ну", "ны",
        "ия", "ии", "ию", "ей", "ом", "ам", "ям", "ах", "ях",
        "фея", "фей", "фею", "ка", "ки", "ку",
        "ифянам", "инфянам", "ониям", "онийцам", "олоникийцам",
        "имофею", "илиппийцам", "илимону", "фесянам", "латам", "олосянам",
        "аралипоменон", "арств", "амкавейская", "аккавейская", "ейская",
    };
    for (const auto &e : entries) {
        if (e.key.size() < 3)
            continue;
        const QString k = compactify(e.key);
        if (k.size() < 3)
            continue;
        for (const char *suf : kSuffixes) {
            if (compact == k + QString::fromUtf8(suf)) {
                cache.insert(orig, e.name);
                return e.name;
            }
        }
    }
    cache.insert(orig, s);
    return s; // как есть
}



/** Иконка лупы для меню стиха — через QTextDocument::ImageResource (без emoji). */
static QImage makeLupaImage(int size = 32)
{
    QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor orange(0xc4, 0x78, 0x00);
    QPen pen(orange, qMax(2.0, size * 0.12));
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    const qreal m = size * 0.12;
    const qreal d = size * 0.58;
    p.drawEllipse(QRectF(m, m, d, d));
    const QPointF c(m + d * 0.5, m + d * 0.5);
    const qreal r = d * 0.5;
    const qreal ang = 0.785398; // 45°
    QPointF start(c.x() + r * qCos(ang), c.y() + r * qSin(ang));
    QPointF end(size * 0.88, size * 0.88);
    p.drawLine(start, end);
    p.end();
    return img;
}

/** Ссылки на пергаменте всегда тёмные: Qt иначе берёт светлый цвет ссылок
 *  из тёмной темы приложения, и текст на бумаге плохо читается. */
static QString ensureDarkAnchorColors(QString html)
{
    static const QRegularExpression reTag(
        QStringLiteral("<a\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reStyle(
        QStringLiteral("style\\s*=\\s*(['\"])(.*?)\\1"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression reColor(
        QStringLiteral("(?<![-a-zA-Z])color\\s*:\\s*([^;'\"]+)"), QRegularExpression::CaseInsensitiveOption);
    QString out;
    out.reserve(html.size() + 64);
    int pos = 0;
    auto it = reTag.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        out += html.mid(pos, int(m.capturedStart()) - pos);
        QString tag = m.captured(0);
        const auto sm = reStyle.match(tag);
        if (sm.hasMatch()) {
            QString style = sm.captured(2);
            const auto cm = reColor.match(style);
            bool needFix = true;
            if (cm.hasMatch()) {
                const QColor c(cm.captured(1).trimmed());
                if (c.isValid()) {
                    const double lum = (0.299 * c.red() + 0.587 * c.green()
                                        + 0.114 * c.blue()) / 255.0;
                    if (lum < 0.5)
                        needFix = false;
                }
            }
            if (needFix) {
                if (cm.hasMatch())
                    style.replace(int(cm.capturedStart()), int(cm.capturedLength()),
                                  QStringLiteral("color:#6b3a1a"));
                else
                    style = QStringLiteral("color:#6b3a1a;") + style;
                const QString quote = sm.captured(1);
                tag.replace(int(sm.capturedStart()), int(sm.capturedLength()),
                            QStringLiteral("style=%1%2%1").arg(quote, style));
            }
        } else {
            const int gt = tag.lastIndexOf(QLatin1Char('>'));
            if (gt >= 0)
                tag.insert(gt, QStringLiteral(" style=\"color:#6b3a1a;text-decoration:underline;\""));
        }
        out += tag;
        pos = int(m.capturedEnd());
    }
    out += html.mid(pos);
    return out;
}

static void setBrowserHtml(QTextBrowser *browser, const QString &html)
{
    if (!browser)
        return;
    // Ресурс до setHtml — надёжный показ <img src="lupa://icon">
    QTextDocument *doc = browser->document();
    doc->addResource(QTextDocument::ImageResource,
                     QUrl(QStringLiteral("lupa://icon")),
                     QVariant::fromValue(makeLupaImage(48)));
    browser->setHtml(ensureDarkAnchorColors(html));
    // setHtml иногда сбрасывает ресурсы — регистрируем снова
    browser->document()->addResource(QTextDocument::ImageResource,
                                     QUrl(QStringLiteral("lupa://icon")),
                                     QVariant::fromValue(makeLupaImage(48)));
}

template <typename Fn>
static QString replaceByRegex(const QString &input, const QRegularExpression &re, Fn fn)
{
    QString out;
    out.reserve(input.size());
    int pos = 0;
    auto it = re.globalMatch(input);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        out += input.mid(pos, int(m.capturedStart()) - pos);
        out += fn(m);
        pos = int(m.capturedEnd());
    }
    out += input.mid(pos);
    return out;
}

// Уникальные якоря для непрерывной ленты глав:
//   vb<book>c<chapter>v<verse> — стих, cb<book>c<chapter> — начало главы,
//   cfb<book>c<chapter> — подвал главы.
static QString verseAnchorName(int book, int chapter, int verse)
{
    return QStringLiteral("vb%1c%2v%3").arg(book).arg(chapter).arg(verse);
}

static QString chapterStartAnchorName(int book, int chapter)
{
    return QStringLiteral("cb%1c%2").arg(book).arg(chapter);
}

static QString chapterFooterAnchorName(int book, int chapter)
{
    return QStringLiteral("cfb%1c%2").arg(book).arg(chapter);
}

static bool parseVerseAnchorName(QString name, int *book, int *chapter, int *verse)
{
    if (name.startsWith(QLatin1Char('#')))
        name = name.mid(1);
    static const QRegularExpression re(QStringLiteral("^vb(\\d+)c(\\d+)v(\\d+)$"));
    const auto m = re.match(name);
    if (!m.hasMatch())
        return false;
    if (book) *book = m.captured(1).toInt();
    if (chapter) *chapter = m.captured(2).toInt();
    if (verse) *verse = m.captured(3).toInt();
    return true;
}

static bool parseChapterAnchorName(QString name, int *book, int *chapter)
{
    if (name.startsWith(QLatin1Char('#')))
        name = name.mid(1);
    static const QRegularExpression re(QStringLiteral("^cb(\\d+)c(\\d+)$"));
    const auto m = re.match(name);
    if (!m.hasMatch())
        return false;
    if (book) *book = m.captured(1).toInt();
    if (chapter) *chapter = m.captured(2).toInt();
    return true;
}

static QString rewriteChapterAnchors(const QString &html, int book, int chapter)
{
    QString out = html;
    static const QRegularExpression reAttr(
        QStringLiteral("((?:name|id)\\s*=\\s*['\"])v(\\d+)(['\"])"));
    out = replaceByRegex(out, reAttr, [book, chapter](const QRegularExpressionMatch &m) {
        return m.captured(1) + verseAnchorName(book, chapter, m.captured(2).toInt()) + m.captured(3);
    });
    static const QRegularExpression reHref(
        QStringLiteral("(href\\s*=\\s*['\"])#v(\\d+)(['\"])"));
    out = replaceByRegex(out, reHref, [book, chapter](const QRegularExpressionMatch &m) {
        return m.captured(1) + QLatin1Char('#') + verseAnchorName(book, chapter, m.captured(2).toInt())
               + m.captured(3);
    });
    static const QRegularExpression reChFooter(
        QStringLiteral("(name\\s*=\\s*['\"])chfooter(['\"])"));
    const QString footerName = chapterFooterAnchorName(book, chapter);
    out = replaceByRegex(out, reChFooter, [footerName](const QRegularExpressionMatch &m) {
        return m.captured(1) + footerName + m.captured(2);
    });
    // Сноски: note://n/<verse>/<marker> -> note://nb/<book>/<chapter>/<verse>/<marker>,
    // чтобы сноска из соседней загруженной главы открывалась по своей главе.
    static const QRegularExpression reNote(
        QStringLiteral("(href\\s*=\\s*['\"])note://n/(\\d+)/([^'\"]*)(['\"])"));
    out = replaceByRegex(out, reNote, [book, chapter](const QRegularExpressionMatch &m) {
        return m.captured(1) + QStringLiteral("note://nb/%1/%2/").arg(book).arg(chapter)
               + m.captured(2) + QLatin1Char('/') + m.captured(3) + m.captured(4);
    });
    return out;
}

static bool booksMatch(const QString &a, const QString &b)
{
    if (a.isEmpty() || b.isEmpty())
        return false;
    const QString ca = normalizeRuBookAlias(a).toLower().simplified();
    const QString cb = normalizeRuBookAlias(b).toLower().simplified();
    if (ca == cb)
        return true;
    auto strip = [](QString s) {
        s = s.toLower().simplified();
        if (s.startsWith(QString::fromUtf8("к ")))
            s = s.mid(2).trimmed();
        if (s.startsWith(QString::fromUtf8("от ")))
            s = s.mid(3).trimmed();
        s.replace(QString::fromUtf8("ё"), QString::fromUtf8("е"));
        s.remove(QLatin1Char('.'));
        return s.simplified();
    };
    return strip(a) == strip(b);
}

/** Если в «стихе» лежит вся глава — оставляем только нужный номер. */
static QString clipToSingleVerse(QString text, int verse)
{
    if (text.trimmed().isEmpty() || verse <= 0)
        return text;

    text.replace(QRegularExpression(
                     QStringLiteral(R"(^\s*(?:<sup\b[^>]*>\s*)?%1(?:\s*</sup>)?\s*)").arg(verse),
                     QRegularExpression::CaseInsensitiveOption),
                 QString());

    const int next = verse + 1;
    const QRegularExpression reNext(
        QStringLiteral(
            R"((?:^|[\s>\[])(?:<sup\b[^>]*>\s*)?%1(?:\s*</sup>)?(?:\s*[\]:]|\s+(?=[«"(\[А-ЯA-Z])))")
            .arg(next),
        QRegularExpression::CaseInsensitiveOption);

    const auto m = reNext.match(text);
    if (m.hasMatch())
        text = text.left(int(m.capturedStart())).trimmed();

    if (text.length() > 600) {
        const QRegularExpression reHard(QStringLiteral(R"(\s%1\s+)").arg(next));
        const auto mh = reHard.match(text);
        if (mh.hasMatch())
            text = text.left(int(mh.capturedStart())).trimmed();
    }
    return text.trimmed();
}

static bool isSynodalLikeName(const QString &name)
{
    const QString n = name.toLower();
    return n.contains(QString::fromUtf8("синодальн"))
        || n.contains(QLatin1String("synodal"));
}

/** Собирает стих во всех переводах: книга через findBookIdMatching (без путаницы Иоанна). */
static QString htmlAllTranslations(Module *sourceMod, int sourceBookId,
                                   int chapter, int verseFrom, int verseTo)
{
    if (verseTo < verseFrom)
        verseTo = verseFrom;
    if (!sourceMod || sourceBookId <= 0 || chapter <= 0)
        return QString::fromUtf8("<p style='color:#666'>Некорректная ссылка на стих.</p>");

    const QString bookName = sourceMod->bookNameById(sourceBookId);
    const QString sourceName = sourceMod->name();
    const bool sourceIsSynodal = isSynodalLikeName(sourceName);

    QString refLabel = bookName;
    if (verseFrom == verseTo)
        refLabel += QStringLiteral(" %1:%2").arg(chapter).arg(verseFrom);
    else
        refLabel += QStringLiteral(" %1:%2–%3").arg(chapter).arg(verseFrom).arg(verseTo);

    QStringList roots;
    roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modules");
    roots << QDir::homePath() + QStringLiteral("/.config/bibleapp/modules");
    roots << QDir::homePath() + QStringLiteral("/.local/share/bibleapp/modules");
    roots << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules");
    roots << QStringLiteral("/usr/share/bibleapp/modules");

    QString body;
    int found = 0;
    QSet<QString> seenNames;

    for (const QString &root : roots) {
        QDir dir(root);
        if (!dir.exists())
            continue;
        for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            Module mod(dir.absoluteFilePath(folder));
            if (!mod.isValid() || !mod.isBibleText())
                continue;
            const QString modName = mod.name();
            if (seenNames.contains(modName))
                continue;
            seenNames.insert(modName);

            if (modName == sourceName)
                continue;
            if (sourceIsSynodal && isSynodalLikeName(modName))
                continue;

            const int bookId = mod.findBookIdMatching(sourceMod, sourceBookId);
            if (bookId < 0)
                continue;

            QString versesHtml;
            for (int v = verseFrom; v <= verseTo; ++v) {
                QString vt = mod.getVerseText(bookId, chapter, v);
                if (vt.trimmed().isEmpty())
                    continue;
                vt.replace(QRegularExpression(QStringLiteral("<br\\s*/?>"),
                                              QRegularExpression::CaseInsensitiveOption),
                           QStringLiteral(" "));
                if (verseFrom == verseTo)
                    vt = clipToSingleVerse(vt, v);
                versesHtml += QStringLiteral(
                    "<div style='margin:0.25em 0'><sup style='color:#8a5a2b;font-weight:700'>%1</sup> %2</div>")
                                  .arg(v)
                                  .arg(vt);
            }
            if (versesHtml.isEmpty())
                continue;

            ++found;
            body += QStringLiteral(
                "<div style='margin:0 0 1.1em 0;'>"
                "<div style='font-weight:700; color:#6b3a1a; margin-bottom:0.3em; font-size:0.95em'>%1</div>"
                "<div style='color:#1a120a; line-height:1.5'>%2</div></div>")
                            .arg(modName.toHtmlEscaped(), versesHtml);
        }
    }

    QString html = QStringLiteral(
        "<div style='font-size:1.05em; font-weight:700; color:#2c1810; margin-bottom:0.6em'>%1</div>")
                       .arg(refLabel.toHtmlEscaped());
    if (found == 0) {
        html += QString::fromUtf8(
            "<p style='color:#666'>Стих не найден ни в одном установленном переводе Библии. "
            "Добавьте модули через «Моя библиотека».</p>");
    } else {
        html += QString::fromUtf8(
            "<p style='color:#6a5a40; font-size:12px; margin:0 0 0.6em 0'>Переводов: %1</p>")
                    .arg(found);
        html += body;
    }
    return html;
}

/** По имени книги: находим модуль-источник и делегируем в findBookIdMatching. */
static QString htmlAllTranslations(const QString &bookName, int chapter, int verseFrom, int verseTo)
{
    if (bookName.trimmed().isEmpty() || chapter <= 0)
        return QString::fromUtf8("<p style='color:#666'>Некорректная ссылка на стих.</p>");

    QStringList roots;
    roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modules");
    roots << QDir::homePath() + QStringLiteral("/.config/bibleapp/modules");
    roots << QDir::homePath() + QStringLiteral("/.local/share/bibleapp/modules");
    roots << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules");
    roots << QStringLiteral("/usr/share/bibleapp/modules");

    for (const QString &root : roots) {
        QDir dir(root);
        if (!dir.exists())
            continue;
        for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            Module mod(dir.absoluteFilePath(folder));
            if (!mod.isValid() || !mod.isBibleText())
                continue;
            for (const auto &bi : mod.books()) {
                if (booksMatch(bi.fullName, bookName) || booksMatch(bi.shortName, bookName)) {
                    return htmlAllTranslations(&mod, bi.id, chapter, verseFrom, verseTo);
                }
            }
        }
    }
    return QString::fromUtf8(
        "<p style='color:#666'>Книга «%1» не найдена ни в одном установленном переводе.</p>")
        .arg(bookName.toHtmlEscaped());
}


/** Канонические имена книг Библии (1..66). */
static const char *const kCanonicalBookNames[66] = {
    "Бытие","Исход","Левит","Числа","Второзаконие",
    "Иисус Навин","Судьи","Руфь","1 Царств","2 Царств",
    "3 Царств","4 Царств","1 Паралипоменон","2 Паралипоменон","Ездра",
    "Неемия","Есфирь","Иов","Псалтирь","Притчи",
    "Екклесиаст","Песнь Песней","Исаия","Иеремия","Плач Иеремии",
    "Иезекииль","Даниил","Осия","Иоиль","Амос",
    "Авдий","Иона","Михей","Наум","Аввакум",
    "Софония","Аггей","Захария","Малахия",
    // НЗ: протестантский порядок 40–66 (как Module::bookAbbr / crossrefs)
    "От Матфея","От Марка","От Луки","От Иоанна","Деяния",
    "К Римлянам","1-е Коринфянам","2-е Коринфянам",
    "К Галатам","К Ефесянам","К Филиппийцам","К Колоссянам",
    "1-е Фессалоникийцам","2-е Фессалоникийцам","1-е Тимофею","2-е Тимофею",
    "К Титу","К Филимону","К Евреям",
    "Иакова","1-е Петра","2-е Петра","1-е Иоанна","2-е Иоанна",
    "3-е Иоанна","Иуды","Откровение"
};

static QString canonicalBookNameByNum(int num)
{
    if (num < 1 || num > 66)
        return {};
    return QString::fromUtf8(kCanonicalBookNames[num - 1]);
}

static int canonicalBookNumber(const QString &alias)
{
    const QString name = normalizeRuBookAlias(alias);
    const QString want = name.toLower().simplified();
    for (int i = 0; i < 66; ++i) {
        if (QString::fromUtf8(kCanonicalBookNames[i]).toLower().simplified() == want)
            return i + 1;
    }
    for (int i = 0; i < 66; ++i) {
        const QString n = QString::fromUtf8(kCanonicalBookNames[i]);
        if (booksMatch(n, name) || booksMatch(n, alias))
            return i + 1;
    }
    return 0;
}

/** Соборные послания: 0 Иаков, 1 1Пет, 2 2Пет, 3 1Ин, 4 2Ин, 5 3Ин, 6 Иуда. */
static int generalEpistleIndex(const BookInfo &b)
{
    const QString n = (b.fullName + QLatin1Char(' ') + b.shortName).toLower();
    if (n.contains(QString::fromUtf8("иудиф")) || n.contains(QString::fromUtf8("маккав")))
        return -1;
    if (n.contains(QString::fromUtf8("иаков")) || n.contains(QString::fromUtf8("иак.")))
        return 0;
    if (n.contains(QString::fromUtf8("петра")) || n.contains(QString::fromUtf8("петр."))) {
        if (n.contains(QLatin1Char('1')) || n.contains(QString::fromUtf8("первое")))
            return 1;
        if (n.contains(QLatin1Char('2')) || n.contains(QString::fromUtf8("второе")))
            return 2;
    }
    if (n.contains(QString::fromUtf8("иоанна"))) {
        if (n.contains(QLatin1Char('1'))) return 3;
        if (n.contains(QLatin1Char('2'))) return 4;
        if (n.contains(QLatin1Char('3'))) return 5;
    }
    if (n.contains(QString::fromUtf8("иуды")) || n.contains(QString::fromUtf8("иуда "))
        || n.startsWith(QString::fromUtf8("иуд")))
        return 6;
    return -1;
}

/** Порядок книг как в русском Синодальном издании: Соборные послания
 *  (Иаков … Иуда) стоят сразу после Деяний, перед посланиями Павла.
 *  Остальные книги сохраняют исходный порядок модуля. */
static void applySynodalBookOrder(QVector<BookInfo> &books)
{
    QVector<BookInfo> general(7);
    QVector<bool> has(7, false);
    QVector<BookInfo> rest;
    rest.reserve(books.size());
    for (const BookInfo &b : books) {
        const int g = generalEpistleIndex(b);
        if (g >= 0 && !has[g]) {
            general[g] = b;
            has[g] = true;
        } else {
            rest.append(b);
        }
    }
    bool any = false;
    for (bool h : has)
        any = any || h;
    if (!any)
        return;

    // Вставляем после Деяний; если их нет — после последнего Евангелия.
    int insertAt = -1;
    for (int i = 0; i < rest.size(); ++i) {
        const QString n = (rest.at(i).fullName + QLatin1Char(' ')
                           + rest.at(i).shortName).toLower();
        if (n.contains(QString::fromUtf8("деян"))) {
            insertAt = i + 1;
            break;
        }
    }
    if (insertAt < 0) {
        for (int i = 0; i < rest.size(); ++i) {
            const QString n = (rest.at(i).fullName + QLatin1Char(' ')
                               + rest.at(i).shortName).toLower();
            if (n.contains(QString::fromUtf8("матфе"))
                || n.contains(QString::fromUtf8("марк"))
                || n.contains(QString::fromUtf8("лук"))
                || n.contains(QString::fromUtf8("иоанна")))
                insertAt = i + 1;
        }
    }
    if (insertAt < 0)
        insertAt = 0;
    for (int g = 6; g >= 0; --g) {
        if (has[g])
            rest.insert(insertAt, general[g]);
    }
    books = rest;
}

static bool parseBibleRefUrl(const QUrl &url, QString *bookOut, int *chOut, int *v1Out, int *v2Out)
{
    if (!bookOut || !chOut || !v1Out || !v2Out)
        return false;
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("synref") && scheme != QLatin1String("ref"))
        return false;

    QUrlQuery q(url);
    if (q.hasQueryItem(QStringLiteral("c"))) {
        *chOut = q.queryItemValue(QStringLiteral("c")).toInt();
        *v1Out = q.queryItemValue(QStringLiteral("v")).toInt();
        if (*v1Out <= 0)
            *v1Out = 1;
        *v2Out = q.hasQueryItem(QStringLiteral("v2"))
                     ? q.queryItemValue(QStringLiteral("v2")).toInt()
                     : *v1Out;
        if (*v2Out < *v1Out)
            *v2Out = *v1Out;
        if (q.hasQueryItem(QStringLiteral("b")))
            *bookOut = canonicalBookNameByNum(q.queryItemValue(QStringLiteral("b")).toInt());
        if (bookOut->isEmpty() && q.hasQueryItem(QStringLiteral("n")))
            *bookOut = QUrl::fromPercentEncoding(q.queryItemValue(QStringLiteral("n")).toUtf8());
        return *chOut > 0 && !bookOut->isEmpty();
    }

    QStringList parts;
    QString path = url.path();
    if (path.startsWith(QLatin1Char('/')))
        path = path.mid(1);
    if (!path.isEmpty())
        parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (!url.host().isEmpty()
        && url.host() != QLatin1String("x")
        && url.host() != QLatin1String("verse")
        && !url.host().contains(QLatin1Char('.'))) {
        parts.prepend(url.host());
    }
    int i = 0;
    if (!parts.isEmpty() && (parts.at(0) == QLatin1String("x") || parts.at(0) == QLatin1String("verse")))
        ++i;
    if (parts.size() - i < 3)
        return false;
    bool ok = false;
    const int bn = parts.at(i).toInt(&ok);
    if (ok && bn >= 1 && bn <= 66)
        *bookOut = canonicalBookNameByNum(bn);
    else
        *bookOut = QUrl::fromPercentEncoding(parts.at(i).toUtf8()).trimmed();
    *chOut = parts.at(i + 1).toInt();
    *v1Out = parts.at(i + 2).toInt();
    *v2Out = (parts.size() > i + 3) ? parts.at(i + 3).toInt() : *v1Out;
    if (*v2Out < *v1Out)
        *v2Out = *v1Out;
    return !bookOut->isEmpty() && *chOut > 0 && *v1Out > 0;
}

static QString htmlSynodalOnly(const QString &bookName, int chapter, int verseFrom, int verseTo)
{
    // verseTo < 0 — ссылка на всю главу («B:230 2»)
    const bool wholeChapter = verseTo < 0;
    if (wholeChapter)
        verseTo = verseFrom;
    if (verseTo < verseFrom)
        verseTo = verseFrom;
    if (bookName.trimmed().isEmpty() || chapter <= 0 || verseFrom <= 0)
        return QString::fromUtf8("<p style='color:#666'>Некорректная ссылка.</p>");

    const int canon = canonicalBookNumber(bookName);
    const QString want = canon > 0 ? canonicalBookNameByNum(canon) : normalizeRuBookAlias(bookName);

    // Только пользовательские модули (без вшитых). Ищем «синодальный» среди установленных.
    QStringList roots;
    roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modules");
    // старые и альтернативные пути установки
    roots << QDir::homePath() + QStringLiteral("/.local/share/ModulariuM/modules");
    roots << QDir::homePath() + QStringLiteral("/.local/share/StronexBible/StronexBible/modules");
    roots << QDir::homePath() + QStringLiteral("/.local/share/StronexBible/modules");
    roots << QDir::homePath() + QStringLiteral("/.local/share/ModulariuM/ModulariuM/modules");
    roots << QDir::homePath() + QStringLiteral("/.local/share/bibleapp/modules");
    roots << QDir::homePath() + QStringLiteral("/.config/bibleapp/modules");
    roots << QDir::homePath() + QStringLiteral("/.config/ModulariuM/modules");
    roots << QDir::homePath() + QStringLiteral("/.config/StronexBible/modules");
    roots << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules");
    roots << QStringLiteral("/usr/share/bibleapp/modules");

    // Все подходящие модули: сначала самый «синодальный», но текст берём из
    // первого, где этот стих реально есть (иначе ложное «не найден»).
    // Кэш по книге: сканирование диска один раз на книгу.
    static QHash<QString, QVector<QPair<int, QString>>> cachedCandsByBook;
    static QHash<QString, QString> cachedAnyByBook;
    const QString cacheKey = want;

    QVector<QPair<int, QString>> candidates;
    QString anyBibleWithBook;

    if (cachedCandsByBook.contains(cacheKey)) {
        candidates = cachedCandsByBook.value(cacheKey);
        anyBibleWithBook = cachedAnyByBook.value(cacheKey);
    } else {
    for (const QString &root : roots) {
        QDir dir(root);
        if (!dir.exists())
            continue;
        for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString folderPath = dir.absoluteFilePath(folder);
            Module mod(folderPath);
            if (!mod.isValid() || !mod.isBibleText())
                continue;

            const QString n = mod.name().toLower();
            int score = 0;
            if (n.contains(QString::fromUtf8("синодальн")) || n.contains(QLatin1String("synodal")))
                score += 100;
            if (n.contains(QString::fromUtf8("рсп")) || n.contains(QLatin1String("rsp")))
                score += 40;
            if (n.contains(QString::fromUtf8("синод")))
                score += 30;
            if (folder.toLower().contains(QLatin1String("synodal"))
                || folder.toLower().contains(QString::fromUtf8("синод")))
                score += 20;
            // полный канон предпочтительнее
            if (mod.books().size() >= 66)
                score += 15;
            else if (mod.books().size() >= 39)
                score += 5;
            // стронг — запасной вариант
            if (n.contains(QLatin1String("strong")) || n.contains(QString::fromUtf8("стронг")))
                score -= 25;

            // есть ли нужная книга
            bool hasBook = false;
            for (const auto &bi : mod.books()) {
                if (booksMatch(bi.fullName, want) || booksMatch(bi.shortName, want)) {
                    hasBook = true;
                    break;
                }
            }
            if (!hasBook)
                continue;

            if (anyBibleWithBook.isEmpty())
                anyBibleWithBook = folderPath;

            candidates.append({score, folderPath});
        }
    }
    cachedCandsByBook.insert(cacheKey, candidates);
    cachedAnyByBook.insert(cacheKey, anyBibleWithBook);
    }
    // если по имени «синодальный» не нашли — берём любой библейский модуль с этой книгой
    if (candidates.isEmpty() && !anyBibleWithBook.isEmpty())
        candidates.append({0, anyBibleWithBook});
    if (candidates.isEmpty())
        return QString::fromUtf8(
            "<p style='color:#666'>Не найден установленный модуль с этой книгой. "
            "Добавьте синодальный (или другой) перевод через «Моя библиотека».</p>");
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const QPair<int, QString> &a, const QPair<int, QString> &b) {
                         return a.first > b.first;
                     });

    QString modName;
    QString resolvedName = want;
    QString body;
    bool anyBookFound = false;
    for (const auto &cand : candidates) {
        Module mod(cand.second);
        if (!mod.isValid())
            continue;

        int bookId = -1;
        QString candName = want;
        for (const auto &bi : mod.books()) {
            if (booksMatch(bi.fullName, want) || booksMatch(bi.shortName, want)) {
                bookId = bi.id;
                candName = !bi.fullName.isEmpty() ? bi.fullName : bi.shortName;
                break;
            }
        }
        if (bookId < 0)
            continue;
        anyBookFound = true;

        // Псалтирь: LXX/еврейская нумерация расходится — подбираем главу.
        int effChapter = chapter;
        if (canon == 19) {
            if (mod.getVerseText(bookId, chapter, verseFrom).trimmed().isEmpty()) {
                if (chapter > 1 && !mod.getVerseText(bookId, chapter - 1, verseFrom).trimmed().isEmpty())
                    effChapter = chapter - 1;
                else if (!mod.getVerseText(bookId, chapter + 1, verseFrom).trimmed().isEmpty())
                    effChapter = chapter + 1;
            }
        }
        int effVerseTo = verseTo;
        if (wholeChapter) {
            const int maxV = mod.verseCount(bookId, effChapter);
            if (maxV >= verseFrom)
                effVerseTo = maxV;
        }
        QString candBody;
        for (int v = verseFrom; v <= effVerseTo; ++v) {
            QString vt = mod.getVerseText(bookId, effChapter, v);
            if (vt.trimmed().isEmpty()) continue;
            vt = clipToSingleVerse(vt, v);
            vt.replace(QRegularExpression(QStringLiteral("<br\\s*/?>"), QRegularExpression::CaseInsensitiveOption), QStringLiteral(" "));
            vt.replace(QRegularExpression(QStringLiteral("<a\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption), QString());
            vt.replace(QStringLiteral("</a>"), QString());
            candBody += QStringLiteral(
                "<div style='margin:0.35em 0; line-height:1.55'>"
                "<sup style='color:#8a5a2b;font-weight:700'>%1</sup> %2</div>")
                        .arg(v).arg(vt);
        }
        if (!candBody.isEmpty()) {
            body = candBody;
            resolvedName = candName;
            modName = mod.name();
            break;
        }
    }
    // «B:550 11» = «гл 1» (сдвоенные цифры в данных) — пробуем первую цифру
    if (body.isEmpty() && wholeChapter && chapter >= 11 && chapter % 11 == 0)
        return htmlSynodalOnly(bookName, chapter / 10, verseFrom, -1);
    if (body.isEmpty()) {
        if (!anyBookFound) {
            return QString::fromUtf8(
                "<p style='color:#666'>В синодальном переводе не найдена книга «%1».</p>")
                .arg(want.toHtmlEscaped());
        }
        return QString::fromUtf8(
            "<p style='color:#666'>Стих %1 %2:%3 в синодальном переводе не найден.</p>")
            .arg(resolvedName.toHtmlEscaped()).arg(chapter).arg(verseFrom);
    }

    QString refLabel = resolvedName;
    if (wholeChapter)
        refLabel += QStringLiteral(" %1").arg(chapter);
    else if (verseFrom == verseTo)
        refLabel += QStringLiteral(" %1:%2").arg(chapter).arg(verseFrom);
    else
        refLabel += QStringLiteral(" %1:%2–%3").arg(chapter).arg(verseFrom).arg(verseTo);

    return QStringLiteral(
               "<div style='font-size:1.1em; font-weight:700; color:#2c1810; margin-bottom:0.45em'>%1</div>"
               "<div style='color:#6a5a40; font-size:12px; margin:0 0 0.6em 0'>%2</div>"
               "<div style='color:#1a120a; line-height:1.5'>%3</div>")
        .arg(refLabel.toHtmlEscaped(), modName.toHtmlEscaped(), body);
}

/** Делает кликабельными полные ссылки: «2 Цар 22:16», «Иов 37:10», «Исх 3:2-6; 13:21-22». */
static QString linkifyBibleRefs(const QString &html)
{
    QString work = html;

    // Убрать уже стоящие ссылки только на «гл:ст» — чтобы собрать полную «книга гл:ст».
    // Но ссылки с настоящим адресом B:/mbible: не трогаем: иначе короткие
    // ссылки в толкованиях и словарях вроде «(1:1-9)» теряют переход.
    {
        static const QRegularExpression reUnwrap(
            QStringLiteral(
                R"((<a\b[^>]*>)\s*(\d{1,3}\s*:\s*\d{1,3}(?:\s*[-–—]\s*\d{1,3})?)\s*</a>)"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression reGoodHref(
            QStringLiteral("href\\s*=\\s*[\'\"](?:B:|mbible:)"),
            QRegularExpression::CaseInsensitiveOption);
        QString unwrapped;
        int pos = 0;
        auto it = reUnwrap.globalMatch(work);
        while (it.hasNext()) {
            const auto m = it.next();
            unwrapped += work.mid(pos, int(m.capturedStart()) - pos);
            if (reGoodHref.match(m.captured(1)).hasMatch())
                unwrapped += m.captured(0);
            else
                unwrapped += m.captured(2);
            pos = int(m.capturedEnd());
        }
        unwrapped += work.mid(pos);
        work = unwrapped;
    }

    // Полная ссылка: [N] Книга гл:ст[-ст]
    // «2 Цар 22:16», «Лк 21:25», «Мат 3:11», «1 Кор 1:30»
        static const QRegularExpression reFull(
        QStringLiteral(
            "(?<![\\w#/=])"
            "("
              "(?:\\d{1,2}(?:[-–—]?е|[-–—]?oe)?\\s*)?"   // 1 / 2 / 3 / 1-е перед книгой
              // «Ин», «Матф.», «1Кор», «Ис.Нав»
              "(?:[А-Яа-яЁёA-Za-z]{2,}(?:\\.[А-Яа-яЁёA-Za-z]+)?)\\.?"
              // второе слово только для составных книг
              "(?:\\s+(?:Нав(?:ин)?|Цар(?:ств)?|Пар(?:алипоменон)?|Хр|Сам|"
                "Песн(?:ей)?|Иер(?:емии)?|Сол(?:омона)?|Сир(?:аха)?|"
                "Макк(?:ав(?:ейская)?)?|Езд(?:ры)?|Пет(?:ра)?|"
                "Иоан(?:на)?|Кор(?:инфянам)?|Фес(?:салоникийцам)?|"
                "Тим(?:офею)?|Флм|Флп)\\.?)?"
            ")"
            "(?:\\s*|\\s*\\.\\s*|\\.\\s*)"
            "(\\d{1,3})\\s*:\\s*(\\d{1,3})"
            "(?:\\s*[-–—]\\s*(\\d{1,3}))?"),
        QRegularExpression::UseUnicodePropertiesOption);

    // Продолжение без книги: «; 13:21-22» после уже известной книги
    static const QRegularExpression reCont(
        QStringLiteral(
            "([;,]\\s*)(\\d{1,3})\\s*:\\s*(\\d{1,3})(?:\\s*[-–—]\\s*(\\d{1,3}))?"),
        QRegularExpression::UseUnicodePropertiesOption);

    auto makeLink = [](const QString &book, int ch, int v1, int v2, const QString &visible) -> QString {
        const int bn = canonicalBookNumber(book);
        const int vv2 = v2 > 0 ? v2 : v1;
        QString href;
        if (bn > 0) {
            href = QStringLiteral("synref://verse?b=%1&c=%2&v=%3&v2=%4")
                       .arg(bn).arg(ch).arg(v1).arg(vv2);
        } else {
            href = QStringLiteral("synref://verse?n=%1&c=%2&v=%3&v2=%4")
                       .arg(QString::fromUtf8(QUrl::toPercentEncoding(book)))
                       .arg(ch).arg(v1).arg(vv2);
        }
        return QStringLiteral(
                   "<a href=\"%1\" style=\"color:#6b3a1a; font-weight:600; text-decoration:underline;\" "
                   "title=\"Открыть в синодальном переводе\">%2</a>")
            .arg(href.toHtmlEscaped(), visible.toHtmlEscaped());
    };

    struct Hit {
        int from = 0;
        int to = 0;
        QString book;
        int ch = 0, v1 = 0, v2 = 0;
        QString vis;
    };
    // Границы уже существующих ссылок: внутрь <a>…</a> новые не вставляем,
    // иначе теряется настоящий адрес (например, «B:560 5:2,8,15» → «Кол 5:2»).
    QVector<QPair<int, int>> anchorRanges;
    {
        static const QRegularExpression reAnchor(
            QStringLiteral("<a\\b[^>]*>.*?</a>"),
            QRegularExpression::CaseInsensitiveOption
                | QRegularExpression::DotMatchesEverythingOption);
        auto ai = reAnchor.globalMatch(work);
        while (ai.hasNext()) {
            const auto am = ai.next();
            anchorRanges.append({int(am.capturedStart()), int(am.capturedEnd())});
        }
    }
    auto overlapsAnchor = [&anchorRanges](int from, int to) {
        for (const auto &r : anchorRanges) {
            if (from < r.second && to > r.first)
                return true;
        }
        return false;
    };
    QList<Hit> hits;

    auto it = reFull.globalMatch(work);
    while (it.hasNext()) {
        const auto m = it.next();
        const int from = int(m.capturedStart());
        if (overlapsAnchor(from, int(m.capturedEnd())))
            continue;
        const QString before = work.mid(qMax(0, from - 20), 20);
        if (before.contains(QLatin1String("href=")) || before.contains(QLatin1String("<a ")))
            continue;
        // отсечь ложные «от G1096» и т.п.
        QString bookRaw = m.captured(1).trimmed();
        if (bookRaw.size() <= 1)
            continue;
        if (bookRaw.at(0) == QLatin1Char('G') || bookRaw.at(0) == QLatin1Char('H'))
            continue;
        // «См. Быт 1:1» / «Ср. Ин 3:16» — отбросить вводное слово
        {
            static const QRegularExpression reSee(
                QString::fromUtf8(R"(^(?:см|ср|см\.|ср\.|see|cf)\s+)"),
                QRegularExpression::CaseInsensitiveOption);
            bookRaw.replace(reSee, QString());
            bookRaw = bookRaw.trimmed();
        }
        if (bookRaw.size() <= 1)
            continue;
        const QString low = bookRaw.toLower();
        if (low == QLatin1String("от") || low == QLatin1String("см") || low == QLatin1String("ср")
            || low == QLatin1String("рг") || low == QLatin1String("part") || low == QLatin1String("gen")
            || low == QLatin1String("aor") || low == QLatin1String("ind") || low == QLatin1String("med")
            || low == QLatin1String("act") || low == QLatin1String("pass") || low == QLatin1String("dep")
            || low == QLatin1String("vs") || low == QLatin1String("и"))
            continue;

        auto stripPrefix = [](QString s) {
            s = s.trimmed();
            static const QStringList prefs = {
                QStringLiteral("см."), QStringLiteral("ср."), QStringLiteral("ст."), QStringLiteral("с."),
                QStringLiteral("см"), QStringLiteral("ср"), QStringLiteral("ст"), QStringLiteral("с")};
            for (const QString &p : prefs) {
                const QString low = s.toLower();
                if (low.startsWith(p.toLower()) && p.size() < s.size()
                    && (s.at(p.size()) == QLatin1Char('.') || s.at(p.size()) == QLatin1Char(' '))) {
                    int pos = p.size();
                    while (pos < s.size() && (s.at(pos) == QLatin1Char('.') || s.at(pos) == QLatin1Char(' ')))
                        ++pos;
                    if (pos < s.size())
                        return s.mid(pos).trimmed();
                }
            }
            return s;
        };
        const QString cleanBookRaw = stripPrefix(bookRaw);

        // Только настоящие названия книг: «до 6:10», «см. 3:17», «Стихи 4:1» — не ссылки.
        {
            static const QStringList kExtraBooks = {
                QString::fromUtf8("Премудрость Соломона"),
                QString::fromUtf8("Премудрость Сираха"),
                QString::fromUtf8("Товит"), QString::fromUtf8("Иудифь"),
                QString::fromUtf8("Варух"), QString::fromUtf8("Послание Иеремии"),
                QString::fromUtf8("3 Маккавейская")
            };
            const QString normBook = normalizeRuBookAlias(cleanBookRaw);
            bool knownBook = canonicalBookNumber(cleanBookRaw) > 0;
            if (!knownBook) {
                for (const QString &n : kExtraBooks) {
                    if (normBook.trimmed().compare(n, Qt::CaseInsensitive) == 0) {
                        knownBook = true;
                        break;
                    }
                }
            }
            if (!knownBook)
                continue;
        }

        Hit h;
        h.from = from;
        h.to = int(m.capturedEnd());
        h.book = normalizeRuBookAlias(cleanBookRaw);
        h.ch = m.captured(2).toInt();
        h.v1 = m.captured(3).toInt();
        h.v2 = m.captured(4).isEmpty() ? h.v1 : m.captured(4).toInt();
        h.vis = m.captured(0); // вся «2 Цар 22:16»
        if (h.ch > 0 && h.v1 > 0)
            hits.append(h);
    }

    auto itc = reCont.globalMatch(work);
    while (itc.hasNext()) {
        const auto m = itc.next();
        const int from = int(m.capturedStart());
        if (overlapsAnchor(from, int(m.capturedEnd())))
            continue;
        bool overlap = false;
        for (const Hit &h : hits) {
            if (from < h.to && int(m.capturedEnd()) > h.from) {
                overlap = true;
                break;
            }
        }
        if (overlap)
            continue;
        QString book;
        int best = -1;
        for (const Hit &h : hits) {
            if (h.to <= from && h.to > best) {
                best = h.to;
                book = h.book;
            }
        }
        if (book.isEmpty())
            continue;
        Hit h;
        h.from = from + m.captured(1).size();
        h.to = int(m.capturedEnd());
        h.book = book;
        h.ch = m.captured(2).toInt();
        h.v1 = m.captured(3).toInt();
        h.v2 = m.captured(4).isEmpty() ? h.v1 : m.captured(4).toInt();
        h.vis = work.mid(h.from, h.to - h.from);
        if (h.ch > 0 && h.v1 > 0)
            hits.append(h);
    }

    std::sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) { return a.from < b.from; });
    QList<Hit> clean;
    int lastEnd = -1;
    for (const Hit &h : hits) {
        if (h.from < lastEnd)
            continue;
        clean.append(h);
        lastEnd = h.to;
    }

    QString result;
    int cursor = 0;
    for (const Hit &h : clean) {
        result += work.mid(cursor, h.from - cursor);
        result += makeLink(h.book, h.ch, h.v1, h.v2, h.vis);
        cursor = h.to;
    }
    result += work.mid(cursor);
    return result;
}




/** Убирает номера Стронга из HTML (для режима «Σ выкл.»). */
static QString stripStrongNums(const QString &html)
{
    if (html.isEmpty())
        return html;
    QString out = html;

    // ВАЖНО: никогда не трогаем голые цифры и <sup>1</sup> — это номера стихов.
    // Удаляем только номера Стронга: G/H + цифры, ссылки strong, теги <S>.

    // 1) ссылки на Стронг (strong.local / strong: / s:)
    {
        static const QRegularExpression reLink(
            QStringLiteral(R"(<a\b[^>]*href\s*=\s*['"][^'"]*(?:strong\.local|strong:|/strong)[^'"]*['"][^>]*>.*?</a>)"),
            QRegularExpression::CaseInsensitiveOption
                | QRegularExpression::DotMatchesEverythingOption);
        out.replace(reLink, QString());
    }

    // 2) MyBible <S>G1234</S> или <S>1234</S> — только тег S (не <sup>)
    {
        static const QRegularExpression reS(
            QStringLiteral(R"(<S\b[^>]*>\s*[GHgh]?\s*[0-9]{1,5}[a-z]?\s*</S\s*>)"),
            QRegularExpression::CaseInsensitiveOption);
        out.replace(reS, QString());
    }

    // 3) span/sup/font ТОЛЬКО если внутри есть буква G или H + номер
    //    (без буквы — это номер стиха в <sup>1</sup>, не трогаем)
    {
        static const QRegularExpression reSup(
            QStringLiteral(R"(<(?:span|sup|font)\b[^>]*>\s*[GHgh]\s*[0-9]{1,5}[a-z]?\s*</(?:span|sup|font)\s*>)"),
            QRegularExpression::CaseInsensitiveOption);
        out.replace(reSup, QString());
    }

    // 4) S:G1234 / S:H7225 (не голые цифры)
    out.replace(QRegularExpression(
                    QStringLiteral(R"(\bS:\s*[GHgh]\s*[0-9]{1,5}[a-z]?\b)"),
                    QRegularExpression::CaseInsensitiveOption),
                QString());

    // 5) голые G1234 / H7225 и (G5319) / [H7225] — буква G/H обязательна
    {
        static const QRegularExpression reBare(
            QStringLiteral(R"((?:\[\s*|\(\s*)?([GHgh])\s*([0-9]{1,5})([a-z](?![0-9]))?(?:\s*\]|\s*\))?)"),
            QRegularExpression::UseUnicodePropertiesOption);
        QString rebuilt;
        int pos = 0;
        auto it = reBare.globalMatch(out);
        while (it.hasNext()) {
            const auto m = it.next();
            const int from = int(m.capturedStart());
            const int to = int(m.capturedEnd());
            if (from < pos)
                continue;
            // не трогаем внутри атрибутов тегов
            const int lastLt = out.lastIndexOf(QLatin1Char('<'), from);
            const int lastGt = out.lastIndexOf(QLatin1Char('>'), from);
            if (lastLt > lastGt) {
                rebuilt += out.mid(pos, to - pos);
                pos = to;
                continue;
            }
            rebuilt += out.mid(pos, from - pos);
            pos = to;
        }
        rebuilt += out.mid(pos);
        out = rebuilt;
    }

    // пустые скобки после вырезания — только совсем пустые
    out.replace(QRegularExpression(QStringLiteral(R"(\(\s*\))")), QString());
    out.replace(QRegularExpression(QStringLiteral(R"(\[\s*\])")), QString());
    out.replace(QRegularExpression(QStringLiteral(R"( {2,})")), QStringLiteral(" "));
    return out;
}


/** HTML стиха → обычный текст; keepStrong=false убирает номера Стронга. */
static QString plainFromVerseHtml(const QString &html, bool keepStrong)
{
    QString s = html;
    if (!keepStrong)
        s = stripStrongNums(s);
    s.replace(QRegularExpression(QStringLiteral("<[^>]+>")), QStringLiteral(" "));
    if (!keepStrong) {
        static const QRegularExpression reGH(
            QStringLiteral(R"(\b[GHgh]\s*\d{1,5}[a-z]?\b)"));
        s.replace(reGH, QString());
    }
    s.replace(QChar(0x2029), QChar(' '));
    s.replace(QRegularExpression(QStringLiteral(R"(\s+)")), QStringLiteral(" "));
    return s.trimmed();
}

static QString makeVerseRef(const QString &bookName, int chapter, int v1, int v2 = 0)
{
    if (v2 > v1 && v1 > 0)
        return QStringLiteral("%1 %2:%3–%4").arg(bookName).arg(chapter).arg(v1).arg(v2);
    if (v1 > 0)
        return QStringLiteral("%1 %2:%3").arg(bookName).arg(chapter).arg(v1);
    return QStringLiteral("%1 %2").arg(bookName).arg(chapter);
}

static void notifyCopied(QWidget *ctx, const QString &ref)
{
    const QString msg = QString::fromUtf8("Скопировано: %1").arg(ref);
    if (auto *mw = qobject_cast<QMainWindow *>(ctx ? ctx->window() : nullptr)) {
        if (QStatusBar *sb = mw->statusBar()) {
            sb->showMessage(msg, 2800);
            return;
        }
    }
    QToolTip::showText(QCursor::pos(), msg, ctx, QRect(), 2800);
}

/** Скрыть греческий/еврейский оригинал в подстрочнике (класс il-greek). */
static QString stripGreekInterlinear(const QString &html)
{
    QString out = html;
    static const QRegularExpression re(
        QString::fromUtf8(R"(<span\s+class=['"]il-greek['"][^>]*>.*?</span>\s*)"),
        QRegularExpression::CaseInsensitiveOption
            | QRegularExpression::DotMatchesEverythingOption);
    out.replace(re, QString());
    return out;
}

/** Делает кликабельными греческие и еврейские слова в «Справке».
 *  Клик открывает статью слова/Стронга в том же окне (w://word). */
static QString linkifyOrigLangWords(const QString &html)
{
    if (html.isEmpty())
        return html;

    // Границы уже существующих ссылок: внутрь <a> новые вставлять нельзя
    QVector<QPair<int, int>> anchorRanges;
    {
        static const QRegularExpression reAnchor(
            QStringLiteral("<a\\b[^>]*>.*?</a>"),
            QRegularExpression::CaseInsensitiveOption
                | QRegularExpression::DotMatchesEverythingOption);
        auto ai = reAnchor.globalMatch(html);
        while (ai.hasNext()) {
            const auto am = ai.next();
            anchorRanges.append({int(am.capturedStart()), int(am.capturedEnd())});
        }
    }
    // Шапка словаря/Стронга не должна становиться ссылками
    {
        static const QRegularExpression reProt(
            QStringLiteral("<(?:span|div)\\b[^>]*class\\s*=\\s*['\"][^'\"]*\\b(?:dict-strong|dict-module|dict-lemma|dict-forms)\\b[^'\"]*['\"][^>]*>.*?</(?:span|div)>"),
            QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
        auto pi = reProt.globalMatch(html);
        while (pi.hasNext()) {
            const auto pm = pi.next();
            anchorRanges.append({int(pm.capturedStart()), int(pm.capturedEnd())});
        }
    }
    auto insideAnchor = [&](int p) {
        for (const auto &r : anchorRanges) {
            if (p >= r.first && p < r.second)
                return true;
        }
        return false;
    };

    // Греческий (в т.ч. Extended) и иврит; диакритика/огласовки идут в продолжение
    static const QRegularExpression reWord(
        QString::fromUtf8(
            R"(([\x{0370}-\x{03FF}\x{1F00}-\x{1FFF}\x{0590}-\x{05FF}][\x{0370}-\x{03FF}\x{1F00}-\x{1FFF}\x{0590}-\x{05FF}\x{0300}-\x{036F}\x{05B0}-\x{05C7}]*))"),
        QRegularExpression::UseUnicodePropertiesOption);

    QString out;
    int pos = 0;
    auto it = reWord.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        const int from = int(m.capturedStart());
        const int to = int(m.capturedEnd());
        if (from < pos)
            continue;
        // не трогать теги и атрибуты
        const int lastLt = html.lastIndexOf(QLatin1Char('<'), from);
        const int lastGt = html.lastIndexOf(QLatin1Char('>'), from);
        if (lastLt > lastGt)
            continue;
        if (insideAnchor(from))
            continue;
        const QString word = m.captured(1);
        if (word.size() < 2)
            continue;
        const QString href = QStringLiteral("w://word?g=%1&m=&s=&morph=")
                                 .arg(QString::fromUtf8(QUrl::toPercentEncoding(word)));
        out += html.mid(pos, from - pos);
        out += QStringLiteral(
                   "<a href='%1' title='Статья: %2' style='text-decoration:none;"
                   "border-bottom:1px dotted #b09070;cursor:pointer;'>%3</a>")
                   .arg(href.toHtmlEscaped(), word.toHtmlEscaped(), word.toHtmlEscaped());
        pos = to;
    }
    out += html.mid(pos);
    return out;
}

/** Делает кликабельными номера Стронга: G1247, (G5319), H7225. */
static QString linkifyStrongNums(const QString &html)
{
    // G/H + 1–5 цифр. Суффикс (H7225a) — только строчная буква, за которой нет цифры,
    // иначе в «H7225H1254» второе число теряло бы свой префикс.
    static const QRegularExpression re(
        QStringLiteral(R"(([GHgh])\s*([0-9]{1,5})([a-z](?![0-9]))?)"),
        QRegularExpression::UseUnicodePropertiesOption);

    // Границы уже существующих ссылок: внутрь них вставлять новые <a> нельзя
    // (вложенные якоря ломают разметку подстрочника).
    QVector<QPair<int, int>> anchorRanges;
    {
        static const QRegularExpression reAnchor(
            QStringLiteral("<a\\b[^>]*>.*?</a>"),
            QRegularExpression::CaseInsensitiveOption
                | QRegularExpression::DotMatchesEverythingOption);
        auto ai = reAnchor.globalMatch(html);
        while (ai.hasNext()) {
            const auto am = ai.next();
            anchorRanges.append({int(am.capturedStart()), int(am.capturedEnd())});
        }
    }
    // Шапка словаря/Стронга не должна становиться ссылками
    {
        static const QRegularExpression reProt(
            QStringLiteral("<(?:span|div)\\b[^>]*class\\s*=\\s*['\"][^'\"]*\\b(?:dict-strong|dict-module|dict-lemma|dict-forms)\\b[^'\"]*['\"][^>]*>.*?</(?:span|div)>"),
            QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
        auto pi = reProt.globalMatch(html);
        while (pi.hasNext()) {
            const auto pm = pi.next();
            anchorRanges.append({int(pm.capturedStart()), int(pm.capturedEnd())});
        }
    }
    auto insideAnchor = [&](int p) {
        for (const auto &r : anchorRanges) {
            if (p >= r.first && p < r.second)
                return true;
        }
        return false;
    };

    QString out;
    int pos = 0;
    auto it = re.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        const int from = int(m.capturedStart());
        const int to = int(m.capturedEnd());
        if (from < pos)
            continue;

        // не трогать атрибуты тегов и уже готовые ссылки
        const int lastLt = html.lastIndexOf(QLatin1Char('<'), from);
        const int lastGt = html.lastIndexOf(QLatin1Char('>'), from);
        if (lastLt > lastGt)
            continue;
        if (insideAnchor(from))
            continue;
        const QString before = html.mid(qMax(0, from - 64), 64);
        if (before.contains(QLatin1String("href=")) || before.contains(QLatin1String("strong.local")))
            continue;

        // не матчить куски внутри слов латиницы (редко)
        if (from > 0) {
            const QChar prev = html.at(from - 1);
            if (prev.isLetter() && prev.unicode() < 0x80)
                continue;
        }

        out += html.mid(pos, from - pos);
        const QString letter = m.captured(1).toUpper();
        const QString digits = m.captured(2);
        const QString suffix = m.captured(3);
        const QString num = letter + digits + suffix;
        // Захватить соседние скобки в видимую ссылку
        int visFrom = from;
        int visTo = to;
        if (visFrom > 0 && (html.at(visFrom - 1) == QLatin1Char('(')
                            || html.at(visFrom - 1) == QChar(0xFF08))) {
            --visFrom;
        }
        if (visTo < html.size() && (html.at(visTo) == QLatin1Char(')')
                                    || html.at(visTo) == QChar(0xFF09))) {
            ++visTo;
        }
        const QString visible = html.mid(visFrom, visTo - visFrom);
        // http-ссылка — QTextBrowser гарантированно шлёт anchorClicked
        const QString href = QStringLiteral("http://strong.local/%1").arg(num);
        out += QStringLiteral(
                   "<a href=\"%1\" style=\"color:#8B0000;font-weight:700;"
                   "text-decoration:underline;cursor:pointer;margin-right:4px;\">%2</a>")
                   .arg(href.toHtmlEscaped(), visible.toHtmlEscaped());
        pos = visTo;
        // если скобки захватили, pos уже visTo; иначе to
        if (pos < to)
            pos = to;
    }
    out += html.mid(pos);
    return out;
}

// Объявление есть ниже, после загрузки базы мест.
static int findPlaceIdByName(const QString &name);

// ───────── Просмотр карты: полный размер, масштаб и метки мест ─────────
// Метки берутся из таблиц maps/areas модулей-атласов (координаты в пикселях
// исходного изображения). Клик по метке открывает статью о месте.
class MapMarkerItem : public QGraphicsItem
{
public:
    MapMarkerItem(const MapArea &area, bool highlighted, QGraphicsItem *parent = nullptr)
        : QGraphicsItem(parent), m_area(area), m_hl(highlighted)
    {
        setAcceptHoverEvents(true);
        setCursor(Qt::PointingHandCursor);
        setToolTip(area.title);
        setZValue(highlighted ? 20 : 10);
    }
    const QString &topic() const { return m_area.topic; }
    const QString &title() const { return m_area.title; }
    bool isHighlighted() const { return m_hl; }
    QPointF anchorPoint() const { return m_area.center; }

    QRectF boundingRect() const override
    {
        QRectF r = m_area.rect;
        if (m_area.isCircle()) {
            const qreal rad = qMax<qreal>(m_area.radius * (m_hl ? 3.2 : 2.2),
                                         m_hl ? 36.0 : 24.0);
            r = QRectF(m_area.center.x() - rad, m_area.center.y() - rad, rad * 2.0, rad * 2.0);
        }
        const qreal pad = m_hl ? 110.0 : 20.0;
        return r.adjusted(-pad, -pad, pad, pad);
    }
    QPainterPath shape() const override
    {
        QPainterPath p;
        if (m_area.isCircle()) {
            const qreal rad = qMax<qreal>(m_area.radius * 1.9, 18.0);
            p.addEllipse(m_area.center, rad, rad);
        } else if (!m_area.polygon.isEmpty()) {
            p.addPolygon(m_area.polygon);
        } else {
            p.addRect(m_area.rect);
        }
        return p;
    }
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        const QColor red(198, 40, 40);
        if (m_area.isCircle()) {
            const qreal rad = m_hl ? qMax<qreal>(m_area.radius * 3.0, 34.0)
                                   : qMax<qreal>(m_area.radius * 1.9, 20.0);
            painter->setBrush(QColor(red.red(), red.green(), red.blue(), m_hl ? 85 : 28));
            QPen halo(QColor(255, 255, 255, m_hl ? 240 : 180));
            halo.setCosmetic(true);
            halo.setWidthF(m_hl ? 5.0 : 3.0);
            painter->setPen(halo);
            painter->drawEllipse(m_area.center, rad, rad);
            QPen ring(m_hl ? red : QColor(160, 50, 40, 200));
            ring.setCosmetic(true);
            ring.setWidthF(m_hl ? 3.0 : 2.0);
            painter->setPen(ring);
            painter->setBrush(Qt::NoBrush);
            painter->drawEllipse(m_area.center, rad, rad);
            if (m_hl) {
                painter->setBrush(red);
                painter->setPen(Qt::NoPen);
                painter->drawEllipse(m_area.center, 3.0, 3.0);
            }
        } else {
            QPainterPath path;
            if (!m_area.polygon.isEmpty()) {
                path.addPolygon(m_area.polygon);
                path.closeSubpath();
            } else {
                QRectF r = m_area.rect;
                r.adjust(-2.5, -2.5, 2.5, 2.5);
                path.addRoundedRect(r, 6.0, 6.0);
            }
            painter->setBrush(QColor(red.red(), red.green(), red.blue(), m_hl ? 70 : 22));
            QPen halo(QColor(255, 255, 255, m_hl ? 235 : 170));
            halo.setCosmetic(true);
            halo.setWidthF(m_hl ? 4.5 : 2.5);
            painter->setPen(halo);
            painter->drawPath(path);
            QPen ring(m_hl ? red : QColor(160, 50, 40, 190));
            ring.setCosmetic(true);
            ring.setWidthF(m_hl ? 2.8 : 1.8);
            painter->setPen(ring);
            painter->setBrush(Qt::NoBrush);
            painter->drawPath(path);
        }
        if (m_hl) {
            // Подпись рисуем в экранных пикселях, чтобы она не росла с картой.
            const qreal scale = painter->worldTransform().m11();
            const qreal inv = scale > 0.001 ? 1.0 / scale : 1.0;
            QPointF anchor = m_area.center;
            if (m_area.isCircle()) {
                const qreal rad = qMax<qreal>(m_area.radius * 3.0, 34.0);
                anchor = QPointF(m_area.center.x() + rad * 0.72, m_area.center.y() - rad * 0.72);
            }
            painter->save();
            painter->translate(anchor);
            painter->scale(inv, inv);
            QFont f(QStringLiteral("DejaVu Sans"));
            f.setPixelSize(14);
            f.setBold(true);
            painter->setFont(f);
            const QFontMetricsF fm(f);
            const QString text = QStringLiteral(" ") + m_area.title + QStringLiteral(" ");
            const qreal tw = fm.horizontalAdvance(text);
            const qreal th = fm.height();
            const QRectF box(0.0, -th - 6.0, tw + 12.0, th + 8.0);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(255, 250, 240, 240));
            painter->drawRoundedRect(box, 5.0, 5.0);
            QPen bp(red);
            bp.setWidthF(1.2);
            painter->setPen(bp);
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(box, 5.0, 5.0);
            painter->setPen(QColor(90, 20, 10));
            painter->drawText(box, Qt::AlignCenter, text);
            painter->restore();
        }
        painter->restore();
    }
private:
    MapArea m_area;
    bool m_hl = false;
};

class MapGraphicsView : public QGraphicsView
{
public:
    explicit MapGraphicsView(QWidget *parent = nullptr) : QGraphicsView(parent)
    {
        setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        setResizeAnchor(QGraphicsView::AnchorViewCenter);
        setDragMode(QGraphicsView::NoDrag);
        setFrameShape(QFrame::NoFrame);
        viewport()->setCursor(Qt::OpenHandCursor);
        viewport()->setMouseTracking(true);
        setBackgroundBrush(QColor(238, 228, 208));
        setStyleSheet(QStringLiteral("QGraphicsView { border:1px solid #c9a870; border-radius:4px; }"));
    }
    std::function<void(const QString &topic, const QString &title)> onMarkerActivated;
    std::function<void(qreal)> onScaleChanged;

    void setDocumentScale(qreal s)
    {
        resetTransform();
        scale(s, s);
        notifyScale();
    }
    void zoomBy(qreal factor)
    {
        const qreal cur = transform().m11();
        if (cur <= 0.0)
            return;
        const qreal next = qBound(0.1, cur * factor, 16.0);
        const qreal f = next / cur;
        if (qAbs(f - 1.0) < 1e-6)
            return;
        scale(f, f);
        notifyScale();
    }
    void zoomAtViewPos(const QPoint &pos, qreal factor)
    {
        const qreal cur = transform().m11();
        if (cur <= 0.0)
            return;
        const qreal next = qBound(0.1, cur * factor, 16.0);
        const qreal f = next / cur;
        if (qAbs(f - 1.0) < 1e-6)
            return;
        const QPointF scenePos = mapToScene(pos);
        scale(f, f);
        // Оставляем точку под курсором на том же месте экрана.
        const QPointF nowView = mapFromScene(scenePos);
        const QPointF d = nowView - QPointF(pos);
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() + qRound(d.x()));
        verticalScrollBar()->setValue(verticalScrollBar()->value() + qRound(d.y()));
        notifyScale();
    }
    void setZoomMode(bool on)
    {
        m_zoomMode = on;
        if (on) {
            if (m_zoomCursor.shape() != Qt::BitmapCursor)
                m_zoomCursor = makeZoomCursor();
            viewport()->setCursor(m_zoomCursor);
        } else {
            viewport()->setCursor(Qt::OpenHandCursor);
        }
    }
    bool zoomMode() const { return m_zoomMode; }
    void notifyScale()
    {
        if (onScaleChanged)
            onScaleChanged(transform().m11());
    }
protected:
    void wheelEvent(QWheelEvent *e) override
    {
        const int dy = e->angleDelta().y();
        if (dy == 0) {
            QGraphicsView::wheelEvent(e);
            return;
        }
        zoomBy(dy > 0 ? 1.18 : (1.0 / 1.18));
        e->accept();
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (m_zoomMode) {
            if (e->button() == Qt::LeftButton) {
                zoomAtViewPos(e->pos(), 1.4);
                e->accept();
                return;
            }
            if (e->button() == Qt::RightButton) {
                zoomAtViewPos(e->pos(), 1.0 / 1.4);
                e->accept();
                return;
            }
        }
        if (e->button() == Qt::LeftButton) {
            m_pressed = true;
            m_dragging = false;
            m_lastPos = e->pos();
            viewport()->setCursor(Qt::ClosedHandCursor);
            e->accept();
            return;
        }
        QGraphicsView::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_pressed && (e->buttons() & Qt::LeftButton)) {
            const QPoint d = e->pos() - m_lastPos;
            if (!m_dragging && d.manhattanLength() > 4)
                m_dragging = true;
            if (m_dragging) {
                m_lastPos = e->pos();
                horizontalScrollBar()->setValue(horizontalScrollBar()->value() - d.x());
                verticalScrollBar()->setValue(verticalScrollBar()->value() - d.y());
            }
            e->accept();
            return;
        }
        QGraphicsView::mouseMoveEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_zoomMode) {
            if (e->button() == Qt::LeftButton || e->button() == Qt::RightButton) {
                e->accept();
                return;
            }
        }
        if (e->button() == Qt::LeftButton && m_pressed) {
            const bool wasDrag = m_dragging;
            m_pressed = false;
            m_dragging = false;
            viewport()->setCursor(m_zoomMode ? m_zoomCursor : Qt::OpenHandCursor);
            if (!wasDrag) {
                QGraphicsItem *it = itemAt(e->pos());
                if (auto *marker = dynamic_cast<MapMarkerItem *>(it)) {
                    if (onMarkerActivated && !marker->topic().isEmpty())
                        onMarkerActivated(marker->topic(), marker->title());
                }
            }
            e->accept();
            return;
        }
        QGraphicsView::mouseReleaseEvent(e);
    }
private:
    static QCursor makeZoomCursor()
    {
        QPixmap pm(32, 32);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        // Ручка лупы.
        QPen hp(QColor(60, 40, 20));
        hp.setWidthF(3.2);
        hp.setCapStyle(Qt::RoundCap);
        p.setPen(hp);
        p.drawLine(QPointF(20.0, 20.0), QPointF(29.0, 29.0));
        // Стекло лупы.
        p.setPen(QPen(QColor(60, 40, 20), 2.0));
        p.setBrush(QColor(255, 255, 255, 110));
        p.drawEllipse(QPointF(12.0, 12.0), 9.0, 9.0);
        // Блик.
        p.setPen(QPen(QColor(255, 255, 255, 220), 1.4));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(6.0, 6.0, 10.0, 10.0), 45 * 16, 90 * 16);
        p.end();
        return QCursor(pm, 12, 12);
    }
    bool m_pressed = false;
    bool m_dragging = false;
    bool m_zoomMode = false;
    QCursor m_zoomCursor;
    QPoint m_lastPos;
};

class MapViewer : public QDialog
{
public:
    MapViewer(const QString &imagePath, const QString &highlightName,
              const QString &caption, QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowFlags(Qt::Window
                       | Qt::WindowTitleHint
                       | Qt::WindowSystemMenuHint
                       | Qt::WindowMinMaxButtonsHint
                       | Qt::WindowCloseButtonHint);
        setAttribute(Qt::WA_DeleteOnClose, true);
        setModal(false);
        resize(1100, 820);
        setMinimumSize(640, 480);
        setStyleSheet(QStringLiteral("QDialog { background:#f0e6d0; }"));
        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(8, 8, 8, 8);
        lay->setSpacing(6);

        const QFileInfo fi(imagePath);
        const MapInfo info = Module::mapInfoForImage(imagePath);
        const QString title = !info.title.isEmpty() ? info.title
                              : (!caption.isEmpty() ? caption : fi.fileName());
        m_title = title;

        auto *top = new QHBoxLayout;
        top->setSpacing(6);

        const QString btnCss = QStringLiteral(
            "QPushButton { background:#efe0c4; color:#2c1810; border:1px solid #c9a870; "
            "border-radius:6px; padding:4px 10px; font-weight:600; }"
            "QPushButton:hover { background:#e6d2ae; }"
            "QPushButton:checked { background:#e0c090; border-color:#a07030; }");
        auto makeBtn = [&](const QString &text, const QString &tip) {
            auto *b = new QPushButton(text, this);
            b->setCursor(Qt::PointingHandCursor);
            b->setFixedHeight(30);
            b->setStyleSheet(btnCss);
            b->setToolTip(tip);
            return b;
        };

        auto *titleLbl = new QLabel(title, this);
        titleLbl->setStyleSheet(QStringLiteral("color:#2c1810; font-weight:700; font-size:15px;"));
        titleLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        top->addWidget(titleLbl, 1);
        m_scaleLbl = new QLabel(QStringLiteral("100%"), this);
        m_scaleLbl->setStyleSheet(QStringLiteral("color:#5a4a3a; font-size:12px; min-width:44px;"));
        m_scaleLbl->setAlignment(Qt::AlignCenter);

        QPushButton *minus = makeBtn(QStringLiteral("−"), QString::fromUtf8("Уменьшить"));
        QPushButton *plus = makeBtn(QStringLiteral("+"), QString::fromUtf8("Увеличить"));
        QPushButton *one = makeBtn(QStringLiteral("1:1"), QString::fromUtf8("Реальный размер"));
        m_zoomBtn = makeBtn(QString(),
                            QString::fromUtf8("Лупа: клик по карте — увеличить, правый клик — уменьшить"));
        m_zoomBtn->setCheckable(true);
        m_zoomBtn->setIcon(QIcon(makeMagnifierIcon()));
        m_zoomBtn->setIconSize(QSize(18, 18));
        m_zoomBtn->setFixedWidth(34);
        m_zoomBtn->setStyleSheet(btnCss + QStringLiteral("QPushButton { padding:0; }"));
        top->addWidget(m_scaleLbl);
        top->addWidget(minus);
        top->addWidget(plus);
        top->addWidget(one);
        top->addWidget(m_zoomBtn);
        lay->addLayout(top);

        m_view = new MapGraphicsView(this);
        lay->addWidget(m_view, 1);

        QLabel *hint = new QLabel(QString::fromUtf8(
            "Колесо — масштаб · перетаскивание — сдвиг · лупа — клик по карте увеличивает · "
            "клик по метке — открыть место"), this);
        hint->setStyleSheet(QStringLiteral("color:#6a5a42; font-size:11px;"));
        lay->addWidget(hint);

        QImageReader reader(imagePath);
        reader.setAutoTransform(true);
        QImage img = reader.read();
        if (img.isNull()) {
            auto *err = new QLabel(QString::fromUtf8("Не удалось открыть изображение карты."), this);
            err->setAlignment(Qt::AlignCenter);
            lay->addWidget(err, 1);
            m_view->hide();
            setWindowTitle(QString::fromUtf8("Карта — %1").arg(title));
            return;
        }
        const QPixmap pm = QPixmap::fromImage(img);
        m_scene = new QGraphicsScene(this);
        m_scene->setSceneRect(0, 0, pm.width(), pm.height());
        m_view->setScene(m_scene);
        auto *pixItem = m_scene->addPixmap(pm);
        pixItem->setTransformationMode(Qt::SmoothTransformation);
        pixItem->setZValue(0);

        const MapArea *hl = (!highlightName.isEmpty() && info.isValid())
                                        ? info.findArea(highlightName) : nullptr;
        for (int i = 0; i < info.areas.size(); ++i) {
            const bool isHl = hl && (hl == &info.areas[i]);
            auto *marker = new MapMarkerItem(info.areas[i], isHl);
            m_scene->addItem(marker);
            if (isHl) {
                m_hlCenter = info.areas[i].center;
                m_hasHlCenter = true;
            }
        }

        QPointer<MapViewer> self(this);
        m_view->onMarkerActivated = [self](const QString &topic, const QString &) {
            if (self && self->m_onPlace)
                self->m_onPlace(topic);
        };
        m_view->onScaleChanged = [this](qreal s) {
            if (m_scaleLbl)
                m_scaleLbl->setText(QStringLiteral("%1%").arg(qRound(s * 100.0)));
        };
        connect(minus, &QPushButton::clicked, this, [this]() {
            if (m_view) m_view->zoomBy(1.0 / 1.25);
        });
        connect(plus, &QPushButton::clicked, this, [this]() {
            if (m_view) m_view->zoomBy(1.25);
        });
        connect(one, &QPushButton::clicked, this, [this]() {
            if (!m_view || !m_scene)
                return;
            const QPointF c = m_view->mapToScene(m_view->viewport()->rect().center());
            m_view->setDocumentScale(1.0);
            m_view->centerOn(c);
        });
        connect(m_zoomBtn, &QPushButton::toggled, this, [this](bool on) {
            if (m_view)
                m_view->setZoomMode(on);
        });
        setWindowTitle(QString::fromUtf8("Карта — %1").arg(title));
    }

    void setOnPlace(std::function<void(const QString &topic)> cb) { m_onPlace = std::move(cb); }
    void fitView()
    {
        if (!m_view || !m_scene)
            return;
        const QRectF sr = m_scene->sceneRect();
        if (sr.isEmpty())
            return;
        const QSize vp = m_view->viewport()->size();
        if (vp.isEmpty())
            return;
        const qreal fit = qMin(qreal(vp.width()) / sr.width(), qreal(vp.height()) / sr.height());
        m_view->setDocumentScale(fit * 0.98);
        m_view->centerOn(sr.center());
    }
protected:
    void showEvent(QShowEvent *e) override
    {
        QDialog::showEvent(e);
        if (m_firstShow) {
            m_firstShow = false;
            QTimer::singleShot(0, this, [this]() { initialView(); });
        }
    }
private:
    static QPixmap makeMagnifierIcon()
    {
        QPixmap pm(36, 36);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        // Ручка лупы.
        QPen hp(QColor(44, 24, 16));
        hp.setWidthF(5.0);
        hp.setCapStyle(Qt::RoundCap);
        p.setPen(hp);
        p.drawLine(QPointF(23.0, 23.0), QPointF(32.0, 32.0));
        // Стекло лупы.
        p.setPen(QPen(QColor(44, 24, 16), 3.2));
        p.setBrush(QColor(232, 246, 255));
        p.drawEllipse(QPointF(14.0, 14.0), 10.0, 10.0);
        // Блик.
        p.setPen(QPen(QColor(255, 255, 255), 2.0));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(7.0, 7.0, 12.0, 12.0), 45 * 16, 90 * 16);
        p.end();
        return pm;
    }
    void initialView()
    {
        if (!m_view || !m_scene)
            return;
        const QRectF sr = m_scene->sceneRect();
        if (sr.isEmpty())
            return;
        const QSize vp = m_view->viewport()->size();
        if (vp.isEmpty())
            return;
        const qreal fit = qMin(qreal(vp.width()) / sr.width(), qreal(vp.height()) / sr.height());
        if (m_hasHlCenter) {
            // Место показываем крупно, с запасом вокруг — как в бумажном атласе.
            qreal target = qMax(fit, qreal(1.5));
            const qreal cap = qMax(fit, qreal(2.6));
            if (target > cap)
                target = cap;
            m_view->setDocumentScale(target);
            m_view->centerOn(m_hlCenter);
        } else {
            fitView();
        }
    }
    QString m_title;
    MapGraphicsView *m_view = nullptr;
    QGraphicsScene *m_scene = nullptr;
    QLabel *m_scaleLbl = nullptr;
    QPushButton *m_zoomBtn = nullptr;
    std::function<void(const QString &)> m_onPlace;
    QPointF m_hlCenter;
    bool m_hasHlCenter = false;
    bool m_firstShow = true;
};

// Разбор ссылки mapview:<base64> (путь к картинке, место для подсветки, подпись).
static bool decodeMapViewHref(const QUrl &url, QString *imagePath, QString *highlight,
                              QString *caption)
{
    QString s = url.toString();
    const int colon = s.indexOf(QLatin1Char(':'));
    if (colon < 0)
        return false;
    s = s.mid(colon + 1);
    while (s.startsWith(QLatin1Char('/')))
        s.remove(0, 1);
    const int q = s.indexOf(QLatin1Char('?'));
    if (q >= 0)
        s = s.left(q);
    const QByteArray raw = QByteArray::fromBase64(s.toLatin1(), QByteArray::Base64UrlEncoding);
    if (raw.isEmpty())
        return false;
    const QStringList parts = QString::fromUtf8(raw).split(QChar(0x1f));
    if (parts.isEmpty() || parts.first().isEmpty())
        return false;
    *imagePath = parts.value(0);
    *highlight = parts.value(1);
    *caption = parts.value(2);
    return true;
}

class WordInfoWindow : public QMainWindow
{
    struct HistEntry {
        QString title;
        QString html;
        int scroll = 0;
        int scrollMax = 0;
        double ratio = 0.0;
        int charPos = 0;
    };
public:
    explicit WordInfoWindow(QWidget *parent = nullptr)
        : QMainWindow(parent)
    {
        setWindowTitle(QString::fromUtf8("Справка"));
        setAttribute(Qt::WA_DeleteOnClose, false);
        setWindowFlags(Qt::Window
                       | Qt::WindowTitleHint
                       | Qt::WindowSystemMenuHint
                       | Qt::WindowMinMaxButtonsHint
                       | Qt::WindowCloseButtonHint);
        resize(760, 640);
        setMinimumSize(480, 360);

        auto *central = new QWidget(this);
        auto *lay = new QVBoxLayout(central);
        lay->setContentsMargins(8, 8, 8, 8);
        lay->setSpacing(6);

        auto *topRow = new QHBoxLayout;
        topRow->setSpacing(6);

        const QString btnCss = QStringLiteral(
            "QPushButton { background:#efe4d0; color:#3a2410; border:1px solid #c4a882; "
            "border-radius:6px; padding:4px 12px; font-weight:600; }"
            "QPushButton:hover:enabled { background:#e8d5b5; }"
            "QPushButton:disabled { color:#a09080; background:#f5efe4; border-color:#ddd0b8; }"
            "QPushButton:checked { background:#e0c090; border-color:#a07030; }");

        m_backBtn = new QPushButton(QString::fromUtf8("← Назад"), central);
        m_backBtn->setEnabled(false);
        m_backBtn->setCursor(Qt::PointingHandCursor);
        m_backBtn->setFixedHeight(32);
        m_backBtn->setStyleSheet(btnCss);
        QObject::connect(m_backBtn, &QPushButton::clicked, [this]() { goBack(); });
        topRow->addWidget(m_backBtn, 0, Qt::AlignLeft);

        m_filterBtn = new QPushButton(QString::fromUtf8("Фильтр"), central);
        m_filterBtn->setCursor(Qt::PointingHandCursor);
        m_filterBtn->setFixedHeight(32);
        m_filterBtn->setStyleSheet(btnCss);
        m_filterBtn->setToolTip(QString::fromUtf8(
            "Показать только выбранные модули из категорий «Комментарии» и «Толкования»"));
        QObject::connect(m_filterBtn, &QPushButton::clicked, [this]() { showFilterMenu(); });
        topRow->addWidget(m_filterBtn, 0, Qt::AlignLeft);

        topRow->addStretch(1);

        m_fontMinus = new QPushButton(QStringLiteral("A-"), central);
        m_fontPlus = new QPushButton(QStringLiteral("A+"), central);
        {
            const int saved = appSettings().value(QStringLiteral("ui/wordInfoFontPt"), 14).toInt();
            m_fontPt = qBound(10, saved, 28);
        }
        m_fontLabel = new QLabel(QString::number(m_fontPt), central);
        m_fontLabel->setStyleSheet(QStringLiteral(
            "color:#1a120a; font-weight:700; min-width:28px; font-size:13px;"));
        m_fontLabel->setAlignment(Qt::AlignCenter);
        const QString fontBtnCss = QStringLiteral(
            "QPushButton { background:#efe4d0; color:#1a120a; border:1px solid #c4a882; "
            "border-radius:6px; padding:2px 8px; font-weight:700; font-size:14px; "
            "font-family: 'DejaVu Sans', 'Liberation Sans', Arial, sans-serif; }"
            "QPushButton:hover:enabled { background:#e8d5b5; }"
            "QPushButton:disabled { color:#a09080; background:#f5efe4; border-color:#ddd0b8; }"
            "QPushButton[compact=\"true\"] { padding: 0; }");
        for (QPushButton *b : {m_fontMinus, m_fontPlus}) {
            b->setCursor(Qt::PointingHandCursor);
            b->setFixedSize(40, 32);
            b->setProperty("compact", true);
            b->setStyleSheet(fontBtnCss);
            b->setToolTip(b == m_fontMinus
                              ? QString::fromUtf8("Уменьшить шрифт")
                              : QString::fromUtf8("Увеличить шрифт"));
        }
        QObject::connect(m_fontMinus, &QPushButton::clicked, [this]() { setFontPt(m_fontPt - 1); });
        QObject::connect(m_fontPlus, &QPushButton::clicked, [this]() { setFontPt(m_fontPt + 1); });
        topRow->addWidget(m_fontMinus);
        topRow->addWidget(m_fontLabel);
        topRow->addWidget(m_fontPlus);

        lay->addLayout(topRow);

        m_browser = new QTextBrowser(central);
        m_browser->setOpenLinks(false);
        m_browser->setOpenExternalLinks(false);
        m_browser->setReadOnly(true);
        m_browser->setTextInteractionFlags(Qt::TextBrowserInteraction);
        m_browser->installEventFilter(this);
        m_browser->viewport()->installEventFilter(this);
        lay->addWidget(m_browser, 1);

        // Аудио-панель (скрыта, если файла нет)
        m_audioPanel = new QWidget(central);
        auto *al = new QHBoxLayout(m_audioPanel);
        al->setContentsMargins(8, 6, 8, 6);
        al->setSpacing(8);
        // Контрастная панель: подписи читаются на светлой и тёмной теме
        m_audioPanel->setStyleSheet(QStringLiteral(
            "QWidget#wordAudioPanel { background:#f3ebe0; border-top:1px solid #c9b69a; }"
            "QWidget#wordAudioPanel QLabel { color:#1a120a; font-size:12px; font-weight:600; }"
            "QWidget#wordAudioPanel QSlider::groove:horizontal {"
            "  height:6px; background:#d4c4a8; border-radius:3px; }"
            "QWidget#wordAudioPanel QSlider::handle:horizontal {"
            "  width:14px; height:14px; margin:-5px 0; background:#6b3a1a;"
            "  border-radius:7px; border:1px solid #3a2410; }"
            "QWidget#wordAudioPanel QSlider::sub-page:horizontal {"
            "  background:#a67c3d; border-radius:3px; }"
        ));
        m_audioPanel->setObjectName(QStringLiteral("wordAudioPanel"));
        m_playBtn = new QPushButton(QString::fromUtf8("▶ Произнести"), m_audioPanel);
        m_playBtn->setFixedHeight(28);
        m_playBtn->setStyleSheet(btnCss);
        m_audioLabel = new QLabel(QString::fromUtf8(""), m_audioPanel);
        m_audioLabel->setStyleSheet(QStringLiteral("color:#1a120a;font-size:12px;font-weight:700;"));
        m_audioLabel->setMinimumWidth(80);
        m_progress = new QSlider(Qt::Horizontal, m_audioPanel);
        m_progress->setRange(0, 1000);
        m_progress->setValue(0);
        m_progress->setToolTip(QString::fromUtf8("Прогресс воспроизведения"));
        m_progressLbl = new QLabel(QString::fromUtf8("Прогресс"), m_audioPanel);
        m_volume = new QSlider(Qt::Horizontal, m_audioPanel);
        m_volume->setRange(0, 100);
        m_volume->setValue(80);
        m_volume->setFixedWidth(90);
        m_volume->setToolTip(QString::fromUtf8("Громкость"));
        m_volLbl = new QLabel(QString::fromUtf8("Громкость"), m_audioPanel);
        m_speed = new QSlider(Qt::Horizontal, m_audioPanel);
        m_speed->setRange(5, 20);
        m_speed->setValue(10);
        m_speed->setFixedWidth(70);
        m_speed->setToolTip(QString::fromUtf8("Скорость"));
        m_spdLbl = new QLabel(QString::fromUtf8("Скорость"), m_audioPanel);
        al->addWidget(m_playBtn);
        al->addWidget(m_audioLabel, 1);
        al->addWidget(m_progressLbl);
        al->addWidget(m_progress, 2);
        al->addWidget(m_volLbl);
        al->addWidget(m_volume);
        al->addWidget(m_spdLbl);
        al->addWidget(m_speed);
        m_audioPanel->setVisible(false);
        lay->addWidget(m_audioPanel, 0);

        // Аудиодвижок создаётся только при первом воспроизведении: его запуск
        // занимает время и не должен тормозить открытие окна.
        QObject::connect(m_playBtn, &QPushButton::clicked, [this]() {
            ensurePlayer();
            if (!m_player) return;
            if (m_player->isPlaying()) {
                m_player->pause();
                if (m_audioTick) m_audioTick->stop();
                if (m_playBtn)
                    m_playBtn->setText(QString::fromUtf8("▶ Произнести"));
            } else {
                if (m_volume) m_player->setVolume(m_volume->value() / 100.0f);
                if (m_speed) m_player->setSpeed(m_speed->value() / 10.0f);
                // повтор с начала, если уже доиграли
                if (m_progress && m_progress->value() >= 990) {
                    m_player->stop();
                    m_progress->setValue(0);
                }
                m_player->play();
                if (m_playBtn)
                    m_playBtn->setText(QString::fromUtf8("⏸ Пауза"));
                if (m_audioTick) m_audioTick->start();
            }
        });
        QObject::connect(m_progress, &QSlider::sliderMoved, [this](int v) {
            if (m_player) m_player->seekRatio(v / 1000.0);
        });
        QObject::connect(m_progress, &QSlider::sliderReleased, [this]() {
            if (m_player && m_progress)
                m_player->seekRatio(m_progress->value() / 1000.0);
        });
        QObject::connect(m_volume, &QSlider::valueChanged, [this](int v) {
            if (m_player) m_player->setVolume(v / 100.0f);
        });
        QObject::connect(m_speed, &QSlider::valueChanged, [this](int v) {
            if (m_player) m_player->setSpeed(v / 10.0f);
        });

        setCentralWidget(central);

        QObject::connect(m_browser, &QTextBrowser::anchorClicked, [this](const QUrl &url) {
            onPopupAnchorClicked(url);
        });

        applyPaperStyle();
        setAttribute(Qt::WA_StyledBackground, true);
        m_currentTitle = QString::fromUtf8("Справка");
        m_currentHtml = QString::fromUtf8(
            "<p class='hint'>Нажмите на греческое слово, номер Стронга или сноску в тексте — "
            "здесь появится информация.</p>");
        m_browser->setHtml(wrapHtml(m_currentHtml));
        updateFilterButtonState();
        updateHelpButtons();
        QObject::connect(&Theme::instance(), &Theme::changed, this, [this](bool) { refreshTheme(); });
    }

    QString documentCss() const
    {
        return QStringLiteral(
            "body { background-color:transparent; color:#1c140c; "
            "font-family:'Noto Serif','Liberation Serif','DejaVu Serif',serif; "
            "font-size:%1px; line-height:1.66; margin:0; padding:16px 20px 26px 20px; }"
            "a { color:#6b3a1a; text-decoration:underline; text-underline-offset:2px; }"
            "a:hover { color:#8a4a20; }"
            ".hint { color:#5a4a3a; font-size:0.95em; }"
            ".page-title { font-family:'Noto Serif','Liberation Serif',serif; "
            "font-size:1.18em; font-weight:700; color:#3a2410; margin:0 0 0.35em 0; "
            "letter-spacing:0.01em; line-height:1.3; }"
            ".meta { color:#6a5a42; font-size:0.86em; margin:0 0 0.9em 0; }"
            ".article-card { margin:0 0 1.35em 0; padding:0 0 0 0.9em; "
            "background:transparent; border-left:4px solid #a67c3d; }"
            ".article-title { font-family:'Noto Serif','Liberation Serif',serif; "
            "font-size:1.08em; font-weight:700; color:#4a2c0a; margin:0 0 0.4em 0; "
            "padding:0 0 0.35em 0; border-bottom:1px solid #c9a870; line-height:1.35; "
            "letter-spacing:0.01em; }"
            ".article-body { color:#1c140c; line-height:1.62; }"
            ".article-body p { margin:0.45em 0; }"
            ".syntax-tree { font-family:'DejaVu Sans Mono','Liberation Mono','FreeMono',monospace; "
            "font-size:0.92em; line-height:1.45; }"
            "div[style*='white-space:pre-wrap'], div[style*='white-space: pre-wrap'] { "
            "font-family:'DejaVu Sans Mono','Liberation Mono','FreeMono',monospace; "
            "font-size:0.92em; line-height:1.45; }"
            ".dict-hero { background:transparent; border:none; padding:0; "
            "margin:0 0 0.8em 0; }"
            ".dict-hero-top { margin:0 0 0.2em 0; }"
            ".dict-strong { font-family:'DejaVu Sans','Liberation Sans',sans-serif; "
            "font-size:0.88em; font-weight:700; color:#fffdf8; background:#6b3a1a; "
            "padding:2px 8px; border-radius:5px; letter-spacing:0.03em; }"
            ".dict-module { color:#6a5a42; font-size:0.84em; }"
            ".dict-lemma { font-family:'Noto Serif','Liberation Serif','DejaVu Serif',serif; "
            "font-size:1.6em; font-weight:700; color:#8a2f0f; margin:0.15em 0 0.05em 0; "
            "line-height:1.2; }"
            ".dict-forms { color:#6a5a42; font-size:0.92em; }"
            "b, strong { color:#2a1a0c; }"
            "i, em { color:#3a2a1a; }"
        ).arg(m_fontPt);
    }

    void applyPaperStyle()
    {
        // Бумага и цвета в справке всегда светлые — не зависят от темы.
        if (m_browser) {
            m_browser->setStyleSheet(QStringLiteral(
                "QTextBrowser { background-color:#f0e6d0; background-image:url(:/parchment.png); "
                "color:#2c1810; border:1px solid #c9a870; "
                "border-radius:6px; padding:0; selection-background-color:#e6cfa2; selection-color:#2c1810; }"
                "QTextBrowser QScrollBar:vertical { background:#ead6ae; width:12px; border-radius:6px; }"
                "QTextBrowser QScrollBar::handle:vertical { background:#c4a878; min-height:28px; border-radius:6px; }"
                "QTextBrowser QScrollBar::add-line:vertical, QTextBrowser QScrollBar::sub-line:vertical { height:0; }"));
        }
        const QString btnCss = QStringLiteral(
            "QPushButton { background:#efe0c4; color:#2c1810; border:1px solid #c9a870; "
            "border-radius:6px; padding:4px 12px; font-weight:600; }"
            "QPushButton:hover:enabled { background:#e6d2ae; }"
            "QPushButton:disabled { color:#8a7a68; background:#f3e7cf; border-color:#d4c4a8; }"
            "QPushButton:checked { background:#e6cfa2; color:#2c1810; border-color:#a07030; }"
            "QPushButton[compact=\"true\"] { padding: 0; }");
        for (QPushButton *b : {m_backBtn, m_filterBtn, m_fontMinus, m_fontPlus}) {
            if (b)
                b->setStyleSheet(btnCss);
        }
        if (m_fontLabel) {
            m_fontLabel->setStyleSheet(QStringLiteral(
                "color:#2c1810; font-weight:700; min-width:28px; font-size:13px;"));
        }
        setStyleSheet(QStringLiteral("QMainWindow { background-color:#f0e6d0; }"));
    }

    void refreshTheme()
    {
        applyPaperStyle();
        const int keep = m_browser && m_browser->verticalScrollBar()
                             ? m_browser->verticalScrollBar()->value() : 0;
        refreshContentOnly();
        if (m_browser) {
            QTimer::singleShot(0, m_browser, [this, keep]() {
                if (m_browser && m_browser->verticalScrollBar())
                    m_browser->verticalScrollBar()->setValue(keep);
            });
        }
    }

    QString wrapHtml(const QString &html) const
    {
        // Бумага в справке не меняется при смене темы — adaptHtml не нужен.
        return QStringLiteral(
            "<!DOCTYPE html><html><head><meta charset='utf-8'><style>%1</style></head>"
            "<body>%2</body></html>").arg(documentCss(), ensureDarkAnchorColors(html));
    }

    void onPopupAnchorClicked(const QUrl &url)
    {
        // Запомнить позицию ДО любой навигации (важно для s:/dict/w и async)
        takeClickSnapshot();

        const QString scheme = url.scheme().toLower();
        if (scheme == QLatin1String("mapview")) {
            QString img, hl, cap;
            if (decodeMapViewHref(url, &img, &hl, &cap))
                openMapViewer(img, hl, cap);
            return;
        }
        if (scheme == QLatin1String("ref") || scheme == QLatin1String("synref")
            || url.toString().startsWith(QLatin1String("ref:"), Qt::CaseInsensitive)
            || url.toString().startsWith(QLatin1String("synref:"), Qt::CaseInsensitive)) {
            QString book;
            int ch = 0, v1 = 0, v2 = 0;
            if (parseBibleRefUrl(url, &book, &ch, &v1, &v2)) {
                const QString title = QString::fromUtf8("Синодальный — %1 %2:%3")
                                          .arg(book).arg(ch).arg(v1);
                navigateTo(title, htmlSynodalOnly(book, ch, v1, v2));
            }
            return;
        }
        {
            QString strong;
            const QString host = url.host().toLower();
            if (host == QLatin1String("strong.local") || host == QLatin1String("strong")) {
                strong = url.path();
                if (strong.startsWith(QLatin1Char('/')))
                    strong = strong.mid(1);
            } else {
                const QString frag = url.fragment();
                if (frag.startsWith(QLatin1String("strong-"), Qt::CaseInsensitive))
                    strong = frag.mid(7);
                else if (scheme == QLatin1String("strong")) {
                    strong = url.path().isEmpty() ? url.toString().section(QLatin1Char(':'), 1)
                                                  : url.path();
                    if (strong.startsWith(QLatin1Char('/')))
                        strong = strong.mid(1);
                } else if (scheme == QLatin1String("w")) {
                    QUrlQuery q(url);
                    strong = QUrl::fromPercentEncoding(q.queryItemValue(QStringLiteral("s")).toUtf8());
                }
            }
            strong = strong.trimmed();
            if (strong.startsWith(QLatin1String("strong-"), Qt::CaseInsensitive))
                strong = strong.mid(7);
            if (!strong.isEmpty()) {
                QChar c0 = strong[0].toUpper();
                if (c0 == QLatin1Char('G') || c0 == QLatin1Char('H') || c0.isDigit()) {
                    if (c0.isDigit())
                        strong.prepend(QLatin1Char('G'));
                    QString article = Module::lookupStrongArticle(strong);
                    if (article.isEmpty()) {
                        article = QString::fromUtf8(
                            "<p style='color:#666'>Статья Стронга <b>%1</b> не найдена.<br>"
                            "Установите модуль словаря Стронга через «Моя библиотека».</p>")
                            .arg(strong.toHtmlEscaped());
                    }
                    navigateTo(QString::fromUtf8("Стронг %1").arg(strong.toUpper()), article);
                    setAudioForStrong(strong);
                    return;
                }
            }
        }
        if (m_externalAnchorHandler) {
            m_nestedRequest = true;
            m_externalAnchorHandler(url);
            m_nestedRequest = false;
        }
    }

    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if ((obj == m_browser || obj == m_browser->viewport())
            && event->type() == QEvent::MouseButtonRelease) {
            QMouseEvent *me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::LeftButton) {
                QPoint docPos = me->pos() + QPoint(m_browser->horizontalScrollBar()->value(),
                                                   m_browser->verticalScrollBar()->value());
                QString href = m_browser->document()->documentLayout()->anchorAt(docPos);
                if (!href.isEmpty()) {
                    onPopupAnchorClicked(QUrl(href));
                    return true;
                }
            }
        }
        return QMainWindow::eventFilter(obj, event);
    }

    void setExternalAnchorHandler(const std::function<void(const QUrl &)> &handler)
    {
        m_externalAnchorHandler = handler;
    }

    /** Открыть полноразмерную карту; клик по метке — переход к статье о месте. */
    void openMapViewer(const QString &imagePath, const QString &highlight,
                       const QString &caption)
    {
        if (m_mapViewer)
            m_mapViewer->close();
        auto *viewer = new MapViewer(imagePath, highlight, caption, this);
        viewer->setOnPlace([this](const QString &topic) {
            const int pid = findPlaceIdByName(topic);
            QUrl u;
            if (pid >= 0)
                u = QUrl(QStringLiteral("place:%1").arg(pid));
            else
                u = QUrl(QStringLiteral("s:")
                         + QString::fromLatin1(QUrl::toPercentEncoding(topic)));
            if (m_externalAnchorHandler) {
                m_nestedRequest = true;
                m_externalAnchorHandler(u);
                m_nestedRequest = false;
            }
            if (m_mapViewer)
                m_mapViewer->close();
        });
        m_mapViewer = viewer;
        viewer->show();
        viewer->raise();
        viewer->activateWindow();
    }

    void setOnClosed(const std::function<void()> &cb)
    {
        m_onClosed = cb;
    }

    void ensurePlayer()
    {
        if (m_player)
            return;
        m_player = new AudioPlayer(m_audioPanel);
        m_audioTick = new QTimer(m_audioPanel);
        m_audioTick->setInterval(50);
        QObject::connect(m_audioTick, &QTimer::timeout, [this]() {
            if (!m_player || !m_progress) return;
            if (!m_player->isPlaying()) {
                // доиграть до конца и остановить тикер
                if (m_progress->value() > 0 && m_progress->value() < 1000) {
                    const double pr = m_player->progress();
                    m_progress->setValue(int(pr * 1000.0));
                    if (pr >= 0.995 || !m_player->isPlaying()) {
                        m_progress->setValue(1000);
                        m_audioTick->stop();
                        if (m_playBtn)
                            m_playBtn->setText(QString::fromUtf8("▶ Произнести"));
                    }
                } else {
                    m_audioTick->stop();
                    if (m_playBtn)
                        m_playBtn->setText(QString::fromUtf8("▶ Произнести"));
                }
                return;
            }
            const double pr = m_player->progress();
            m_progress->blockSignals(true);
            m_progress->setValue(int(pr * 1000.0));
            m_progress->blockSignals(false);
            if (pr >= 0.995) {
                m_progress->setValue(1000);
                m_player->stop();
                m_audioTick->stop();
                if (m_playBtn)
                    m_playBtn->setText(QString::fromUtf8("▶ Произнести"));
            }
        });
    }

    void setAudioFile(const QString &path, const QString &caption = QString())
    {
        m_audioFile = path;
        if (m_audioPanel)
            m_audioPanel->setVisible(!path.isEmpty());
        if (!path.isEmpty())
            ensurePlayer();
        if (!path.isEmpty() && m_player) {
            m_player->stop();
            m_player->setFile(path);
            if (m_audioTick) m_audioTick->stop();
            if (m_progress) m_progress->setValue(0);
            if (m_playBtn) m_playBtn->setText(QString::fromUtf8("▶ Произнести"));
            if (m_audioLabel) {
                if (!caption.isEmpty())
                    m_audioLabel->setText(caption);
                else
                    m_audioLabel->setText(QFileInfo(path).fileName());
                QString tip = caption.isEmpty() ? path : (caption + QStringLiteral("\n") + path);
                m_audioLabel->setToolTip(tip);
            }
            if (m_playBtn) {
                m_playBtn->setToolTip(caption.isEmpty()
                    ? QString::fromUtf8("Произнести")
                    : QString::fromUtf8("Произнести: %1").arg(caption));
            }
        } else if (m_player) {
            m_player->stop();
            if (m_audioLabel)
                m_audioLabel->clear();
        }
    }

    /** Озвучка по номеру Стронга: файл + подпись «как написано — так произносится». */
    void setAudioForStrong(const QString &strongNum)
    {
        const QString s = strongNum.trimmed().toUpper();
        const QString path = Module::wordStudyAudioPath(s);
        const QString caption = Module::wordStudyAudioCaption(s);
        if (path.isEmpty()) {
            setAudioFile(QString());
            if (m_audioPanel && !s.isEmpty()) {
                const QString lemma = Module::wordStudyLemma(s);
                if (!lemma.isEmpty() || !caption.isEmpty()) {
                    m_audioPanel->setVisible(true);
                    if (m_audioLabel) {
                        m_audioLabel->setText(
                            QString::fromUtf8("Нет аудиофайла · %1")
                                .arg(caption.isEmpty() ? s : caption));
                    }
                    if (m_playBtn)
                        m_playBtn->setEnabled(false);
                }
            }
            return;
        }
        if (m_playBtn)
            m_playBtn->setEnabled(true);
        setAudioFile(path, caption.isEmpty() ? s : caption);
    }

    void closeEvent(QCloseEvent *event) override
    {
        if (m_onClosed)
            m_onClosed();
        QMainWindow::closeEvent(event);
    }

    bool takeNestedRequest()
    {
        const bool v = m_nestedRequest;
        return v;
    }

    bool isNestedRequest() const { return m_nestedRequest; }

    void setShowStrongNums(bool on)
    {
        m_showStrongNums = on;
        // Только обновить текст, если Справка УЖЕ открыта.
        // Не вызывать show/raise — иначе Σ снова всплывает закрытое окно.
        if (m_browser && isVisible())
            refreshContentOnly();
    }

    void refreshContentOnly()
    {
        if (!m_browser)
            return;
        // Новый текст — старые отложенные восстановления позиции отменяем.
        m_restoreGen++;
        m_restoreDone = true;
        if (m_rangeConn)
            disconnect(m_rangeConn);
        setWindowTitle(m_currentTitle.isEmpty() ? QString::fromUtf8("Справка") : m_currentTitle);
        applyPaperStyle();
        QString body = linkifyBibleRefs(m_currentHtml);
        if (m_showStrongNums)
            body = linkifyStrongNums(body);
        else
            body = stripStrongNums(body);
        // Греческие/еврейские слова в статьях тоже кликабельны
        body = linkifyOrigLangWords(body);
        // Убираем «карточки» модулей: фоны, рамки и отступы, чтобы текст лежал на фоне, как в основном окне.
        {
            static const QRegularExpression reBg(
                QStringLiteral("background(?:-color|-image)?:[^;]*;"),
                QRegularExpression::CaseInsensitiveOption);
            static const QRegularExpression reBorder(
                QStringLiteral("border(?:-[a-z]+)?:[^;]*;"),
                QRegularExpression::CaseInsensitiveOption);
            static const QRegularExpression reRadius(
                QStringLiteral("border-radius:[^;]*;"),
                QRegularExpression::CaseInsensitiveOption);
            static const QRegularExpression rePad(
                QStringLiteral("padding(?:-[a-z]+)?:[^;]*;"),
                QRegularExpression::CaseInsensitiveOption);
            body.replace(reBg, QString());
            body.replace(reBorder, QString());
            body.replace(reRadius, QString());
            body.replace(rePad, QString());
        }
        // Дерево синтаксиса: моноширинный шрифт, чтобы линии ├─ └─ совпадали.
        static const QRegularExpression rePreWrap(
            QStringLiteral("<div\\s+style='([^']*)'>"));
        // Помечаем только те div, в стиле которых есть white-space:pre-wrap.
        {
            QRegularExpressionMatchIterator it = rePreWrap.globalMatch(body);
            // Собираем замены справа налево, чтобы не сбивать индексы.
            QVector<QPair<int,int>> spans;
            QVector<QString> repls;
            while (it.hasNext()) {
                const auto m = it.next();
                const QString style = m.captured(1);
                if (!style.contains(QStringLiteral("white-space:pre-wrap"), Qt::CaseInsensitive))
                    continue;
                spans.append({m.capturedStart(0), m.capturedLength(0)});
                repls.append(QStringLiteral("<div class='syntax-tree' style='%1'>").arg(style));
            }
            for (int i = spans.size() - 1; i >= 0; --i) {
                body.replace(spans[i].first, spans[i].second, repls[i]);
            }
        }
        m_browser->setHtml(wrapHtml(body));
        if (m_backBtn)
            m_backBtn->setEnabled(!m_history.isEmpty());
    }

    void setDocTitle(const QString &t)
    {
        m_currentTitle = t;
        setWindowTitle(t);
    }

    void setHtml(const QString &html)
    {
        m_history.clear();
        m_hasClickSnapshot = false;
        m_pendingLookupId = 0;
        m_isCommentaryMode = false;
        m_commentSections.clear();
        m_commentHeader.clear();
        m_filterAllNames.clear();
        m_filterEnabled.clear();
        m_filterDialogTitle.clear();
        m_sectionLoader = {};
        m_placeFilterMode = false;
        m_placeFilterChanged = nullptr;
        m_currentTitle = QString::fromUtf8("Справка");
        m_currentHtml = html;
        m_helpMode = false;
        updateFilterButtonState();
        updateHelpButtons();
        applyPage();
    }

    /** Секции + список модулей категории для фильтра (комментарии или Библия).
     *  sectionLoader — подгрузка текста модуля по имени (когда включили в фильтре). */
    void setFilterableContent(const QString &title,
                              const QString &headerHtml,
                              const QVector<QPair<QString, QString>> &sections,
                              const QStringList &allCategoryModules,
                              const QString &filterDialogTitle,
                              const std::function<QString(const QString &)> &sectionLoader = {})
    {
        m_history.clear();
        m_hasClickSnapshot = false;
        m_isCommentaryMode = true;
        m_filterDialogTitle = filterDialogTitle;
        m_currentTitle = title;
        m_commentHeader = headerHtml;
        m_commentSections = sections;
        m_filterAllNames = allCategoryModules;
        m_sectionLoader = sectionLoader;
        m_placeFilterMode = false;
        m_placeFilterChanged = nullptr;
        loadFilterEnabledFromSettings();
        ensureSectionsForEnabled();
        rebuildCommentaryHtml();
        m_helpMode = true;
        updateFilterButtonState();
        updateHelpButtons();
        applyPage();
    }

    void setCommentaryContent(const QString &title,
                              const QString &headerHtml,
                              const QVector<QPair<QString, QString>> &sections,
                              const QStringList &allCategoryModules)
    {
        setFilterableContent(title, headerHtml, sections, allCategoryModules,
                             QString::fromUtf8("Фильтр — Комментарии и толкования"));
    }

    HistEntry captureHistoryEntry() const
    {
        HistEntry e;
        e.title = m_currentTitle;
        e.html = m_currentHtml;
        if (m_browser) {
            if (QScrollBar *bar = m_browser->verticalScrollBar()) {
                e.scroll = bar->value();
                e.scrollMax = bar->maximum();
                e.ratio = (bar->maximum() > 0)
                              ? double(bar->value()) / double(bar->maximum())
                              : 0.0;
            }
            // Верх видимой области
            const QPoint topLeft = m_browser->viewport()->rect().topLeft() + QPoint(6, 6);
            e.charPos = m_browser->cursorForPosition(topLeft).position();
            if (e.charPos <= 0 && e.scroll > 0) {
                const QPoint mid(qMax(6, m_browser->viewport()->width() / 2), 12);
                e.charPos = m_browser->cursorForPosition(mid).position();
            }
        }
        return e;
    }

    /** Снимок позиции прямо в момент клика — до navigateTo / async lookup. */
    void takeClickSnapshot()
    {
        if (m_currentHtml.isEmpty() && m_currentTitle.isEmpty()) {
            m_hasClickSnapshot = false;
            return;
        }
        m_clickSnapshot = captureHistoryEntry();
        m_hasClickSnapshot = true;
    }

    void restoreScroll(const HistEntry &e)
    {
        m_pendingRestore = e;
        m_restoreGen++;
        m_restoreDone = false;
        if (m_rangeConn)
            disconnect(m_rangeConn);
        if (!m_browser)
            return;
        QScrollBar *bar = m_browser->verticalScrollBar();
        if (!bar) {
            m_restoreDone = true;
            return;
        }
        const int gen = m_restoreGen;
        // QTextBrowser выставляет полный диапазон прокрутки не сразу после setHtml.
        // Ждём его родной сигнал и только тогда ставим позицию — без ручного
        // пересчёта размеров документа.
        m_rangeConn = connect(bar, &QScrollBar::rangeChanged, this,
                              [this, gen](int, int) { applyRestore(gen, false); });
        // Страховка: если окно или шрифт изменились и диапазон не совпал.
        QTimer::singleShot(350, this, [this, gen]() { applyRestore(gen, true); });
        QTimer::singleShot(1200, this, [this, gen]() { applyRestore(gen, true); });
        applyRestore(gen, false);
    }

    /** Поставить прокрутку, когда QTextBrowser закончит разметку.
     *  force=true — ширина/шрифт изменились, сохраняем долю текста. */
    void applyRestore(int gen, bool force)
    {
        if (gen != m_restoreGen || m_restoreDone || !m_browser)
            return;
        QScrollBar *bar = m_browser->verticalScrollBar();
        if (!bar)
            return;
        const HistEntry &e = m_pendingRestore;
        const int max = bar->maximum();
        int target = e.scroll;
        if (!force) {
            // Тот же текст и та же ширина окна → диапазон совпадёт.
            if (max != e.scrollMax)
                return;
        } else if (max > 0 && e.scrollMax > 0) {
            target = int(double(e.scroll) / double(e.scrollMax) * double(max) + 0.5);
        }
        bar->setValue(qBound(bar->minimum(), target, max));
        m_restoreDone = true;
        if (m_rangeConn)
            disconnect(m_rangeConn);
    }

    /** Начать фоновый поиск: заглушка «Идёт поиск…» уже показана.
     *  Возвращает id, по которому готовый результат заменит эту заглушку. */
    int beginPendingLookup()
    {
        m_pendingLookupId = ++m_lookupSeq;
        return m_pendingLookupId;
    }

    /** Пользователь ещё на заглушке этого поиска? Если ушёл — результат не нужен. */
    bool consumePendingLookup(int id)
    {
        if (id <= 0 || m_pendingLookupId != id)
            return false;
        m_pendingLookupId = 0;
        return true;
    }

    /** Заменить текущую страницу (заглушку) без записи в историю «Назад». */
    void replacePage(const QString &title, const QString &html)
    {
        m_hasClickSnapshot = false;
        m_pendingLookupId = 0;
        m_currentTitle = title;
        m_currentHtml = html;
        m_isCommentaryMode = title.contains(QString::fromUtf8("комментарии"), Qt::CaseInsensitive)
            || title.contains(QString::fromUtf8("толкован"), Qt::CaseInsensitive)
            || title.contains(QString::fromUtf8("Переводы"), Qt::CaseInsensitive);
        updateFilterButtonState();
        const int keepScroll = (m_browser && m_browser->verticalScrollBar())
                                   ? m_browser->verticalScrollBar()->value() : 0;
        applyPage();
        // Дополнение карточки (статьи словарей) не должно уводить прокрутку вверх.
        if (keepScroll > 0 && m_browser) {
            QPointer<QTextBrowser> b = m_browser;
            for (int delay : {0, 80}) {
                QTimer::singleShot(delay, m_browser, [b, keepScroll]() {
                    if (b && b->verticalScrollBar())
                        b->verticalScrollBar()->setValue(qMin(keepScroll, b->verticalScrollBar()->maximum()));
                });
            }
        }
    }

    void navigateTo(const QString &title, const QString &html) {
        m_pendingLookupId = 0;
        // Предпочитаем снимок с клика (корректный scroll даже после async / processEvents)
        if (m_hasClickSnapshot) {
            m_history.append(m_clickSnapshot);
            m_hasClickSnapshot = false;
        } else if (!m_currentHtml.isEmpty() || !m_currentTitle.isEmpty()) {
            m_history.append(captureHistoryEntry());
        }
        m_currentTitle = title;
        m_currentHtml = html;
        m_isCommentaryMode = title.contains(QString::fromUtf8("комментарии"), Qt::CaseInsensitive)
            || title.contains(QString::fromUtf8("толкован"), Qt::CaseInsensitive)
            || title.contains(QString::fromUtf8("Переводы"), Qt::CaseInsensitive);
        updateFilterButtonState();
        applyPage();
        // setHtml уже ставит в начало; явный setValue(0) не нужен
    }

    void goBack() {
        if (m_history.isEmpty()) return;
        m_hasClickSnapshot = false;
        m_pendingLookupId = 0;
        const HistEntry prev = m_history.takeLast();
        m_currentTitle = prev.title;
        m_currentHtml = prev.html;
        m_isCommentaryMode = prev.title.contains(QString::fromUtf8("комментарии"), Qt::CaseInsensitive)
            || prev.title.contains(QString::fromUtf8("толкован"), Qt::CaseInsensitive)
            || prev.title.contains(QString::fromUtf8("Переводы"), Qt::CaseInsensitive);
        updateFilterButtonState();
        applyPage();
        restoreScroll(prev);
    }

    void setFontPt(int pt)
    {
        m_fontPt = qBound(10, pt, 28);
        if (m_fontLabel)
            m_fontLabel->setText(QString::number(m_fontPt));
        appSettings().setValue(QStringLiteral("ui/wordInfoFontPt"), m_fontPt);
        appSettings().sync();
        applyPage();
    }

    QString filterSettingsKey() const
    {
        if (m_filterDialogTitle.contains(QString::fromUtf8("Библия"), Qt::CaseInsensitive))
            return QStringLiteral("filter/bible/enabled");
        if (m_filterDialogTitle.contains(QString::fromUtf8("Карты"), Qt::CaseInsensitive))
            return QStringLiteral("filter/maps/enabled");
        return QStringLiteral("filter/commentary/enabled");
    }

    void loadFilterEnabledFromSettings()
    {
        m_filterEnabled.clear();
        QSettings &st = appSettings();
        const QString key = filterSettingsKey();
        // Ещё ни разу не сохраняли — все имена категории (загрузка текста — отдельно)
        if (!st.contains(key)) {
            for (const QString &n : m_filterAllNames)
                m_filterEnabled.insert(n);
            return;
        }
        const QStringList saved = st.value(key).toStringList();
        // Пустой список — пользователь сам снял все галочки, так и оставляем.
        if (saved.isEmpty())
            return;
        QSet<QString> known;
        for (const QString &n : m_filterAllNames)
            known.insert(n);
        for (const QString &n : saved) {
            if (known.contains(n))
                m_filterEnabled.insert(n);
        }
        // Старое сохранённое значение не подходит к текущему списку
        // (например, осталось от карт/атласов) — включаем все модули.
        if (m_filterEnabled.isEmpty()) {
            for (const QString &n : m_filterAllNames)
                m_filterEnabled.insert(n);
        }
    }

    /** Подгрузить текст для включённых в фильтр модулей, которых ещё нет в секциях. */
    void ensureSectionsForEnabled()
    {
        if (!m_sectionLoader)
            return;
        QSet<QString> have;
        for (const auto &s : m_commentSections)
            have.insert(s.first);
        for (const QString &name : m_filterEnabled) {
            if (have.contains(name))
                continue;
            const QString html = m_sectionLoader(name);
            if (!html.trimmed().isEmpty()) {
                m_commentSections.append(qMakePair(name, html));
                have.insert(name);
            }
        }
    }

    void saveFilterEnabledToSettings()
    {
        QStringList list;
        for (const QString &n : m_filterEnabled)
            list.append(n);
        list.sort(Qt::CaseInsensitive);
        QSettings &st = appSettings();
        st.setValue(filterSettingsKey(), list);
        st.sync();
    }

    void updateHelpButtons()
    {
        if (m_backBtn)
            m_backBtn->setVisible(true); // «Назад» нужна и в словаре/Стронге
        if (m_filterBtn)
            m_filterBtn->setVisible(m_helpMode); // «Фильтр» — только в справке
    }

    void setMapsFilterContext(const QStringList &allNames, const std::function<void()> &onChanged)
    {
        m_placeFilterMode = true;
        m_filterAllNames = allNames;
        m_placeFilterChanged = onChanged;
        m_filterDialogTitle = QString::fromUtf8("Фильтр — Карты и атласы");
        m_helpMode = true;
        loadFilterEnabledFromSettings();
        updateFilterButtonState();
        updateHelpButtons();
    }

    void clearMapsFilterContext()
    {
        m_placeFilterMode = false;
        m_placeFilterChanged = nullptr;
        m_filterAllNames.clear();
        m_filterEnabled.clear();
        m_filterDialogTitle.clear();
        m_helpMode = false;
        updateFilterButtonState();
        updateHelpButtons();
    }

    void updateFilterButtonState()
    {
        if (!m_filterBtn)
            return;
        const bool filterMode = m_isCommentaryMode || m_placeFilterMode;
        m_filterBtn->setEnabled(filterMode && !m_filterAllNames.isEmpty());
        if (!filterMode) {
            m_filterBtn->setText(QString::fromUtf8("Фильтр"));
        } else {
            const int on = m_filterEnabled.size();
            const int all = m_filterAllNames.size();
            m_filterBtn->setText(QString::fromUtf8("Фильтр (%1/%2)").arg(on).arg(all));
        }
    }

    void rebuildCommentaryHtml()
    {
        QString body;
        int found = 0;
        for (const auto &sec : m_commentSections) {
            if (!m_filterEnabled.contains(sec.first))
                continue;
            ++found;
            // Qt rich text не знает теги <article>/<header> — используем обычные div,
            // иначе заголовок автора склеивается с текстом предыдущего.
            body += QStringLiteral(
                "<div class='article-card'>"
                "<div class='article-title'>%1</div>"
                "<div class='article-body'>%2</div>"
                "</div>"
                "<div style='font-size:6px; margin:0;'>&nbsp;</div>")
                        .arg(sec.first.toHtmlEscaped(), sec.second);
        }
        // Заголовок страницы из headerHtml — слегка приводим к единому стилю
        QString html = m_commentHeader;
        html.replace(QStringLiteral("font-weight:700; font-size:1.05em"),
                     QStringLiteral("class='page-title' style='font-weight:700'"));
        if (found == 0) {
            html += QString::fromUtf8(
                "<p class='hint'>Нет текста по выбранным в фильтре модулям.<br/>"
                "Откройте «Фильтр» и отметьте нужные модули.</p>");
        } else {
            html += QString::fromUtf8("<p class='meta'>Показано статей: %1</p>").arg(found);
            html += body;
        }
        m_currentHtml = html;
    }

    void showFilterMenu()
    {
        if (!m_isCommentaryMode && !m_placeFilterMode)
            return;

        QDialog dlg(this);
        dlg.setWindowTitle(m_filterDialogTitle.isEmpty()
                                 ? QString::fromUtf8("Фильтр")
                                 : m_filterDialogTitle);
        dlg.setModal(true);
        dlg.setMinimumSize(360, 420);
        dlg.resize(400, 480);
        dlg.setStyleSheet(Theme::instance().dialogStyleSheet()
            + QStringLiteral(
                "QListWidget::item { padding:6px 8px; border-radius:4px; }"
                /* Заметные квадраты галочек */
                "QListWidget::indicator { width:18px; height:18px; border:2px solid %1; "
                "border-radius:3px; background:%2; margin-right:8px; }"
                "QListWidget::indicator:unchecked { background:%2; border:2px solid %1; }"
                "QListWidget::indicator:checked { background:%3; border:2px solid %4; }"
                "QListWidget::indicator:checked:hover { background:%5; }")
                .arg(Theme::instance().accent().name(),
                     Theme::instance().inputBg().name(),
                     Theme::instance().accent().name(),
                     Theme::instance().accent().lighter(130).name(),
                     Theme::instance().accent().lighter(115).name()));

        auto *lay = new QVBoxLayout(&dlg);
        auto *hint = new QLabel(
            m_filterDialogTitle.contains(QString::fromUtf8("Библия"), Qt::CaseInsensitive)
                ? QString::fromUtf8("Только модули категории «Библия» (переводы):")
                : QString::fromUtf8("Только модули категорий «Комментарии» и «Толкования»:"),
            &dlg);
        hint->setWordWrap(true);
        lay->addWidget(hint);

        auto *list = new QListWidget(&dlg);
        list->setSelectionMode(QAbstractItemView::NoSelection);
        list->setUniformItemSizes(true);

        if (m_filterAllNames.isEmpty()) {
            auto *empty = new QListWidgetItem(
                (m_filterDialogTitle.contains(QString::fromUtf8("Библия"), Qt::CaseInsensitive)
                     ? QString::fromUtf8("Нет установленных модулей категории «Библия»")
                     : QString::fromUtf8("Нет установленных модулей «Комментарии» / «Толкования»")), list);
            empty->setFlags(Qt::ItemIsEnabled);
        } else {
            for (const QString &name : m_filterAllNames) {
                auto *item = new QListWidgetItem(name, list);
                item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
                item->setCheckState(m_filterEnabled.contains(name) ? Qt::Checked : Qt::Unchecked);
            }
        }
        lay->addWidget(list, 1);

        auto *btnRow = new QHBoxLayout;
        auto *btnAll = new QPushButton(QString::fromUtf8("Отметить все"), &dlg);
        auto *btnNone = new QPushButton(QString::fromUtf8("Снять все"), &dlg);
        btnRow->addWidget(btnAll);
        btnRow->addWidget(btnNone);
        btnRow->addStretch(1);
        lay->addLayout(btnRow);

        auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        box->button(QDialogButtonBox::Ok)->setText(QString::fromUtf8("Применить"));
        box->button(QDialogButtonBox::Cancel)->setText(QString::fromUtf8("Отмена"));
        lay->addWidget(box);
        QObject::connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        QObject::connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

        QObject::connect(btnAll, &QPushButton::clicked, list, [list]() {
            for (int i = 0; i < list->count(); ++i) {
                QListWidgetItem *it = list->item(i);
                if (it && (it->flags() & Qt::ItemIsUserCheckable))
                    it->setCheckState(Qt::Checked);
            }
        });
        QObject::connect(btnNone, &QPushButton::clicked, list, [list]() {
            for (int i = 0; i < list->count(); ++i) {
                QListWidgetItem *it = list->item(i);
                if (it && (it->flags() & Qt::ItemIsUserCheckable))
                    it->setCheckState(Qt::Unchecked);
            }
        });

        if (dlg.exec() != QDialog::Accepted)
            return;

        m_filterEnabled.clear();
        for (int i = 0; i < list->count(); ++i) {
            QListWidgetItem *it = list->item(i);
            if (it && (it->flags() & Qt::ItemIsUserCheckable) && it->checkState() == Qt::Checked)
                m_filterEnabled.insert(it->text());
        }
        saveFilterEnabledToSettings();
        Module::clearDictionaryLookupCache();
        if (m_sectionLoader)
            ensureSectionsForEnabled();
        if (m_sectionLoader)
            rebuildCommentaryHtml();
        if (m_placeFilterChanged)
            m_placeFilterChanged();
        updateFilterButtonState();
        applyPage();
    }

    void applyPage()
    {
        refreshContentOnly();
        if (!isVisible())
            show();
        raise();
        activateWindow();
    }

    QTextBrowser *m_browser = nullptr;
    QWidget *m_audioPanel = nullptr;
    AudioPlayer *m_player = nullptr;
    QPushButton *m_playBtn = nullptr;
    QSlider *m_progress = nullptr;
    QLabel *m_progressLbl = nullptr;
    QLabel *m_volLbl = nullptr;
    QLabel *m_spdLbl = nullptr;
    QTimer *m_audioTick = nullptr;
    QSlider *m_volume = nullptr;
    QSlider *m_speed = nullptr;
    QLabel *m_audioLabel = nullptr;
    QString m_audioFile;
    QPushButton *m_backBtn = nullptr;
    QPushButton *m_filterBtn = nullptr;
    QPushButton *m_fontMinus = nullptr;
    QPushButton *m_fontPlus = nullptr;
    QLabel *m_fontLabel = nullptr;
    int m_fontPt = 14;
    QList<HistEntry> m_history;
    QString m_currentTitle;
    QString m_currentHtml;
    bool m_showStrongNums = false;
    bool m_isCommentaryMode = false;
    bool m_helpMode = false;
    QString m_commentHeader;
    QVector<QPair<QString, QString>> m_commentSections;
    QStringList m_filterAllNames;
    QSet<QString> m_filterEnabled;
    QString m_filterDialogTitle;
    bool m_placeFilterMode = false;
    std::function<void()> m_placeFilterChanged;
    std::function<QString(const QString &)> m_sectionLoader;
    std::function<void(const QUrl &)> m_externalAnchorHandler;
    std::function<void()> m_onClosed;
    QPointer<MapViewer> m_mapViewer;
    bool m_nestedRequest = false;
    HistEntry m_pendingRestore;
    int m_restoreGen = 0;
    bool m_restoreDone = true;
    QMetaObject::Connection m_rangeConn;
    int m_lookupSeq = 0;
    int m_pendingLookupId = 0;
    // Снимок позиции в момент клика по ссылке (до любой навигации / async)
    bool m_hasClickSnapshot = false;
    HistEntry m_clickSnapshot;
};

class SmoothWheelFilter : public QObject
{
public:
    explicit SmoothWheelFilter(QScrollBar *bar, QObject *parent = nullptr)
        : QObject(parent)
        , m_bar(bar)
    {
        m_anim = new QPropertyAnimation(bar, "value", this);
        m_anim->setDuration(180);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
    }

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (!m_bar || event->type() != QEvent::Wheel)
            return QObject::eventFilter(obj, event);

        auto *we = static_cast<QWheelEvent *>(event);
        // Тачпад: точный пиксельный сдвиг без анимации и без «полёта».
        const QPoint pd = we->pixelDelta();
        if (!pd.isNull() && pd.y() != 0) {
            if (m_anim->state() == QAbstractAnimation::Running)
                m_anim->stop();
            m_bar->setValue(m_bar->value() - pd.y());
            return true;
        }
        // Тачпад / горизонталь / дробный шаг — не трогаем
        if (we->angleDelta().y() == 0
            || (qAbs(we->angleDelta().y()) % 120) != 0)
            return QObject::eventFilter(obj, event);

        const int delta = we->angleDelta().y();
        // Один «щелчок» ≈ 120; крутим примерно на 3 строки
        const int step = m_bar->singleStep() > 0 ? m_bar->singleStep() * 3 : 60;
        int target;
        if (m_anim->state() == QAbstractAnimation::Running) {
            target = m_anim->endValue().toInt();
            m_anim->stop();
        } else {
            target = m_bar->value();
        }
        target -= (delta / 120.0) * step;
        target = qBound(m_bar->minimum(), target, m_bar->maximum());

        m_anim->setStartValue(m_bar->value());
        m_anim->setEndValue(target);
        m_anim->start();
        return true; // съели событие
    }

private:
    QScrollBar *m_bar = nullptr;
    QPropertyAnimation *m_anim = nullptr;
};


static bool moduleLooksSynodal(const Module *m)
{
    if (!m)
        return false;
    const QString n = m->name().toLower();
    return n.contains(QString::fromUtf8("синод"))
        || n.contains(QLatin1String("synodal"))
        || n.contains(QString::fromUtf8("рсп"))
        || n.contains(QLatin1String("rsp"))
        || n.contains(QString::fromUtf8("синодальный"));
}

/** Начала абзацев Синодального текста (сняты с RST+, где сохранены <pb/>):
 *  канонический номер книги (1–66), глава → номера стихов. */

/** Простая монохромная иконка раскрытой книги (контур, высокая читаемость). */
/** Иконки пунктов меню лупы: контурные, светлые под тёмное меню. */
static QColor menuIconInk()
{
    return Theme::instance().menuText();
}

static QIcon makeMenuCompareIcon()
{
    QPixmap pm(18, 18);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(menuIconInk(), 1.5);
    pen.setJoinStyle(Qt::RoundJoin);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    // Два столбца-перевода рядом
    p.drawRoundedRect(QRectF(1.5, 2.5, 6.0, 13.0), 1.2, 1.2);
    p.drawRoundedRect(QRectF(10.5, 2.5, 6.0, 13.0), 1.2, 1.2);
    pen.setWidthF(1.1);
    p.setPen(pen);
    for (qreal y : {5.5, 8.0, 10.5}) {
        p.drawLine(QPointF(3.0, y), QPointF(6.0, y));
        p.drawLine(QPointF(12.0, y), QPointF(15.0, y));
    }
    return QIcon(pm);
}

static QIcon makeMenuParallelsIcon()
{
    QPixmap pm(18, 18);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(menuIconInk(), 1.6);
    pen.setJoinStyle(Qt::RoundJoin);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    // Два сцепленных звена — ссылка на параллельное место
    p.drawRoundedRect(QRectF(1.2, 5.5, 9.0, 7.0), 3.5, 3.5);
    p.drawRoundedRect(QRectF(7.8, 5.5, 9.0, 7.0), 3.5, 3.5);
    return QIcon(pm);
}

static QIcon makeMenuCopyIcon()
{
    QPixmap pm(18, 18);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(menuIconInk(), 1.5);
    pen.setJoinStyle(Qt::RoundJoin);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    // Задний лист
    p.drawRoundedRect(QRectF(2.0, 1.5, 9.5, 12.0), 1.5, 1.5);
    // Передний лист перекрывает задний фоном меню
    p.setBrush(Theme::instance().menuBg());
    p.drawRoundedRect(QRectF(6.0, 4.5, 9.8, 12.0), 1.5, 1.5);
    // Строки текста на переднем листе
    pen.setWidthF(1.1);
    p.setPen(pen);
    p.drawLine(QPointF(8.0, 8.0), QPointF(13.8, 8.0));
    p.drawLine(QPointF(8.0, 10.8), QPointF(13.8, 10.8));
    p.drawLine(QPointF(8.0, 13.6), QPointF(11.8, 13.6));
    return QIcon(pm);
}

static QIcon makeMenuBookmarkIcon()
{
    QPixmap pm(18, 18);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(menuIconInk(), 1.5);
    pen.setJoinStyle(Qt::RoundJoin);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    // Флажок-закладка
    p.drawLine(QPointF(5.0, 2.0), QPointF(5.0, 16.0));
    p.drawLine(QPointF(5.0, 2.0), QPointF(13.0, 2.0));
    p.drawLine(QPointF(13.0, 2.0), QPointF(13.0, 16.0));
    p.drawLine(QPointF(5.0, 16.0), QPointF(9.0, 12.0));
    p.drawLine(QPointF(9.0, 12.0), QPointF(13.0, 16.0));
    return QIcon(pm);
}

static QIcon makeMenuCommentIcon()
{
    QPixmap pm(18, 18);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(menuIconInk(), 1.5);
    pen.setJoinStyle(Qt::RoundJoin);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    // Облачко комментария с хвостиком
    p.drawRoundedRect(QRectF(1.5, 2.0, 15.0, 10.5), 2.5, 2.5);
    p.drawLine(QPointF(5.2, 12.5), QPointF(4.2, 15.8));
    p.drawLine(QPointF(4.2, 15.8), QPointF(8.6, 12.5));
    // Строки текста внутри
    pen.setWidthF(1.1);
    p.setPen(pen);
    p.drawLine(QPointF(4.2, 5.6), QPointF(13.8, 5.6));
    p.drawLine(QPointF(4.2, 8.6), QPointF(11.4, 8.6));
    return QIcon(pm);
}

/** Иконка «Моя библиотека»: полка с корешками книг (один наклонён). */
static QIcon makeLibraryIcon(int px = 30)
{
    const int d = qMax(16, px);
    const qreal scale = 2.0; // запас для чёткости на HiDPI
    QPixmap pm(qRound(d * scale), qRound(d * scale));
    pm.setDevicePixelRatio(scale);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QColor ink = Theme::instance().isDark() ? QColor(0xf5, 0xec, 0xd0)
                                                   : QColor(0x3a, 0x2a, 0x18);
    const qreal r = d * 0.02;
    const qreal baseY = 0.83 * d;

    // Корешки (заполненные)
    p.setPen(Qt::NoPen);
    p.setBrush(ink);
    auto book = [&](qreal bx, qreal bw, qreal top) {
        p.drawRoundedRect(QRectF(bx * d, top * d, bw * d, baseY - top * d), r, r);
    };
    book(0.12, 0.14, 0.40);
    book(0.29, 0.14, 0.24);
    book(0.46, 0.14, 0.34);
    // Наклонённый корешок
    p.save();
    p.translate(0.75 * d, baseY);
    p.rotate(9.0);
    p.drawRoundedRect(QRectF(-0.07 * d, -(baseY - 0.30 * d), 0.14 * d, baseY - 0.30 * d), r, r);
    p.restore();

    // Полка
    QPen pen(ink, qMax(1.8, d * 0.07));
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.drawLine(QPointF(0.10 * d, 0.885 * d), QPointF(0.90 * d, 0.885 * d));
    p.end();

    return QIcon(pm);
}

static const QHash<QPair<int, int>, QVector<int>> &synodalParagraphStarts()
{
    static QHash<QPair<int, int>, QVector<int>> index;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        QFile f(QStringLiteral(":/synodal_paragraphs.txt"));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QList<QByteArray> lines = f.readAll().split('\n');
            for (const QByteArray &line : lines) {
                const QList<QByteArray> parts = line.simplified().split(' ');
                if (parts.size() != 3)
                    continue;
                index[{parts.at(0).toInt(), parts.at(1).toInt()}].append(parts.at(2).toInt());
            }
        }
    }
    return index;
}

/** Диапазоны абзацев главы: сначала маркеры самого модуля (<pb/>),
 *  затем индекс Синодального текста. Пусто — абзацы неизвестны. */
static QVector<QPair<int, int>> paragraphRangesFor(const Module *m, int book, int chapter)
{
    if (!m)
        return {};
    const QVector<QPair<int, int>> own = m->paragraphRanges(book, chapter);
    if (!own.isEmpty())
        return own;

    int canon = canonicalBookNumber(m->bookShortNameById(book));
    if (canon <= 0)
        canon = canonicalBookNumber(m->bookNameById(book));
    if (canon <= 0 && m->books().size() == 66) {
        // канонический порядок книг в модуле
        for (int i = 0; i < m->books().size(); ++i) {
            if (m->books().at(i).id == book) {
                canon = i + 1;
                break;
            }
        }
    }
    if (canon <= 0)
        return {};
    const auto it = synodalParagraphStarts().constFind({canon, chapter});
    if (it == synodalParagraphStarts().constEnd())
        return {};
    const int maxV = m->verseCount(book, chapter);
    if (maxV <= 0)
        return {};

    QVector<QPair<int, int>> ranges;
    for (int i = 0; i < it->size(); ++i) {
        const int from = it->at(i);
        if (from > maxV)
            break;
        const int to = (i + 1 < it->size()) ? it->at(i + 1) - 1 : maxV;
        ranges.append({from, qMin(to, maxV)});
    }
    // Поэзия: в RST+ каждый стих отмечен как «абзац» (перенос строки).
    // Тогда абзац не имеет смысла дробить по стиху — берём главу целиком
    // (псалом/глава пророка как смысловая единица).
    if (ranges.size() >= 3) {
        int singles = 0;
        for (const auto &r : ranges)
            if (r.first == r.second)
                ++singles;
        if (singles * 5 >= ranges.size() * 4)
            return {{ranges.first().first, ranges.last().second}};
    }
    return ranges;
}

static QStringList russianStopWords()
{
    static const QStringList sw = {
        QString::fromUtf8("и"), QString::fromUtf8("в"), QString::fromUtf8("во"),
        QString::fromUtf8("на"), QString::fromUtf8("не"), QString::fromUtf8("что"),
        QString::fromUtf8("он"), QString::fromUtf8("она"), QString::fromUtf8("они"),
        QString::fromUtf8("оно"), QString::fromUtf8("я"), QString::fromUtf8("мы"),
        QString::fromUtf8("ты"), QString::fromUtf8("вы"), QString::fromUtf8("его"),
        QString::fromUtf8("её"), QString::fromUtf8("ее"), QString::fromUtf8("их"),
        QString::fromUtf8("с"), QString::fromUtf8("со"), QString::fromUtf8("к"),
        QString::fromUtf8("ко"), QString::fromUtf8("по"), QString::fromUtf8("за"),
        QString::fromUtf8("из"), QString::fromUtf8("у"), QString::fromUtf8("о"),
        QString::fromUtf8("об"), QString::fromUtf8("от"), QString::fromUtf8("до"),
        QString::fromUtf8("для"), QString::fromUtf8("как"), QString::fromUtf8("а"),
        QString::fromUtf8("но"), QString::fromUtf8("или"), QString::fromUtf8("же"),
        QString::fromUtf8("бы"), QString::fromUtf8("ли"), QString::fromUtf8("это"),
        QString::fromUtf8("то"), QString::fromUtf8("так"), QString::fromUtf8("уже"),
        QString::fromUtf8("есть"), QString::fromUtf8("был"), QString::fromUtf8("была"),
        QString::fromUtf8("были"), QString::fromUtf8("быть"), QString::fromUtf8("чтобы"),
        QString::fromUtf8("если"), QString::fromUtf8("когда"), QString::fromUtf8("где"),
        QString::fromUtf8("ни"), QString::fromUtf8("да"), QString::fromUtf8("нет"),
        QString::fromUtf8("все"), QString::fromUtf8("всё"), QString::fromUtf8("еще"),
        QString::fromUtf8("ещё"), QString::fromUtf8("только"), QString::fromUtf8("уже"),
        QString::fromUtf8("сего"), QString::fromUtf8("сей"), QString::fromUtf8("сия"),
        QString::fromUtf8("сии"), QString::fromUtf8("ибо"), QString::fromUtf8("яко"),
        QString::fromUtf8("дабы"), QString::fromUtf8("есть"), QString::fromUtf8("будет"),
        QString::fromUtf8("своей"), QString::fromUtf8("своего"), QString::fromUtf8("своих"),
        QString::fromUtf8("который"), QString::fromUtf8("которая"), QString::fromUtf8("которые"),
        QString::fromUtf8("который"), QString::fromUtf8("сему"), QString::fromUtf8("того"),
        QString::fromUtf8("тебе"), QString::fromUtf8("мне"), QString::fromUtf8("нам"),
        QString::fromUtf8("вам"), QString::fromUtf8("них"), QString::fromUtf8("него"),
        QString::fromUtf8("неё"), QString::fromUtf8("нее"), QString::fromUtf8("при")
    };
    return sw;
}

static QStringList extractKeywords(const QString &plain, int maxCount = 8)
{
    QHash<QString, int> freq;
    const QStringList stops = russianStopWords();
    static const QRegularExpression reWord(
        QString::fromUtf8("[А-Яа-яЁёA-Za-z]{4,}"),
        QRegularExpression::UseUnicodePropertiesOption);
    auto it = reWord.globalMatch(plain);
    while (it.hasNext()) {
        QString w = it.next().captured().toLower();
        w.replace(QString::fromUtf8("ё"), QString::fromUtf8("е"));
        if (stops.contains(w))
            continue;
        freq[w]++;
    }
    QList<QPair<int, QString>> ranked;
    for (auto it = freq.constBegin(); it != freq.constEnd(); ++it)
        ranked.append({it.value(), it.key()});
    std::sort(ranked.begin(), ranked.end(), [](const auto &a, const auto &b) {
        if (a.first != b.first)
            return a.first > b.first;
        return a.second < b.second;
    });
    QStringList out;
    for (const auto &p : ranked) {
        out << p.second;
        if (out.size() >= maxCount)
            break;
    }
    return out;
}

/** Боковая ¶-скобка вокруг блока стихов (границы включительно). */
static QString paragraphBraceBlock(const QString &body, int book, int chapter,
                                   int vFrom, int vTo)
{
    const QString refLabel = (vFrom == vTo)
        ? QString::number(vFrom)
        : QStringLiteral("%1–%2").arg(vFrom).arg(vTo);
    const QString href = QStringLiteral("para:%1:%2:%3-%4")
                             .arg(book).arg(chapter).arg(vFrom).arg(vTo);
    const QString tip = QStringLiteral("Разбор абзаца: ст. %1").arg(refLabel);
    return QStringLiteral(
        "<table style='width:100%;border-collapse:collapse;margin:10px 0 12px 0;'>"
        "<tr>"
        "<td style='width:30px;vertical-align:middle;padding:0;'>"
        "<a href='%1' title='%2' style='display:block;text-decoration:none;color:#6a1b9a;"
        "font-size:19px;font-weight:700;line-height:1.3;text-align:center;'>"
        "&nbsp;&#123;&nbsp;<br/>&nbsp;&#182;&nbsp;<br/>&nbsp;&#125;&nbsp;</a>"
        "</td>"
        "<td style='vertical-align:top;border-left:3px solid #8e24aa;"
        "padding:2px 0 2px 10px;background:rgba(142,36,170,0.04);'>"
        "%3"
        "</td></tr></table>")
        .arg(href, tip, body);
}

/** Группирует стихи главы в абзацы и добавляет боковую ¶-скобку.
 *  ranges — реальные границы абзацев (маркеры модуля или индекс Синодального
 *  текста); если пусто, используется прежняя разбивка по 4 стиха. */
static QString wrapSynodalParagraphs(const QString &html, int book, int chapter,
                                     const QVector<QPair<int, int>> &ranges)
{
    if (html.isEmpty())
        return html;

    static const QRegularExpression reVerse(
        QStringLiteral("(<a\\s+name=['\"]v(\\d+)['\"][^>]*>)"),
        QRegularExpression::CaseInsensitiveOption);

    struct Piece { int verse; int start; };
    QVector<Piece> pieces;
    auto it = reVerse.globalMatch(html);
    // Стих обёрнут в <div ... id='vN'>; резать надо по началу этого div,
    // иначе в ячейку таблицы попадёт незакрытый div и остаток абзаца
    // вывалится из скобки после первого стиха.
    static const QRegularExpression reVerseDiv(
        QStringLiteral("<div[^>]*\\bid=['\"]v(\\d+)['\"]"),
        QRegularExpression::CaseInsensitiveOption);
    QHash<int, int> divStart;
    auto dit = reVerseDiv.globalMatch(html);
    while (dit.hasNext()) {
        const auto m = dit.next();
        const int v = m.captured(1).toInt();
        if (!divStart.contains(v))
            divStart.insert(v, int(m.capturedStart()));
    }
    while (it.hasNext()) {
        const auto m = it.next();
        const int v = m.captured(2).toInt();
        pieces.append({v, divStart.value(v, int(m.capturedStart()))});
    }
    if (pieces.size() < 2)
        return html;

    // Без реальных границ абзацев скобки не рисуем: старая разбивка по 4 стиха
    // больше не используется.
    const QVector<QPair<int, int>> &groups = ranges;
    if (groups.isEmpty())
        return html;

    QString out;
    int pos = 0;
    int lastPiece = -1;
    for (const auto &range : groups) {
        int i0 = -1;
        int i1 = -1;
        for (int i = lastPiece + 1; i < pieces.size(); ++i) {
            if (pieces.at(i).verse < range.first)
                continue;
            if (pieces.at(i).verse > range.second)
                break;
            if (i0 < 0)
                i0 = i;
            i1 = i;
        }
        if (i0 < 0)
            continue;
        const int blockStart = pieces.at(i0).start;
        const int blockEnd = (i1 + 1 < pieces.size()) ? pieces.at(i1 + 1).start : html.size();
        out += html.mid(pos, blockStart - pos);
        out += paragraphBraceBlock(html.mid(blockStart, blockEnd - blockStart),
                                   book, chapter, range.first, range.second);
        pos = blockEnd;
        lastPiece = i1;
    }
    out += html.mid(pos);
    return out;
}

/** Монохромная кнопка-переключатель с векторным значком.
 *  Выключена — прозрачный фон и контурный значок; наведение — мягкая подсветка;
 *  включена — инверсная заливка, состояние видно сразу. */
class MonoIconButton : public QPushButton
{
public:
    enum Kind { Strong, Greek, Paragraphs, Lupa, Globe, Binocular };

    explicit MonoIconButton(Kind kind, QWidget *parent = nullptr)
        : QPushButton(parent), m_kind(kind)
    {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(32, 30);
        setMaximumWidth(32);
        setAttribute(Qt::WA_Hover, true);
        QObject::connect(&Theme::instance(), &Theme::changed, this, [this](bool) { update(); });
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const Theme &t = Theme::instance();
        const bool checked = isChecked() && isEnabled();
        const bool hover = (m_hovered || underMouse()) && isEnabled();

        QColor bg = t.buttonBg();
        QColor border = t.border();
        QColor ink = t.text();
        if (!isEnabled()) {
            bg = t.buttonBg().darker(115);
            border = t.border().darker(115);
            ink = t.text().darker(140);
        } else if (checked) {
            bg = t.isDark() ? t.accent() : t.accent().lighter(150);
            border = t.accent().darker(125);
            ink = QColor(0x1a, 0x12, 0x0a);
        } else if (hover) {
            bg = t.hover();
            border = t.accent();
        }

        const QRectF r = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
        p.setPen(QPen(border, 1.2));
        p.setBrush(bg);
        p.drawRoundedRect(r, 6.0, 6.0);

        const QRectF ir(width() / 2.0 - 11.0, height() / 2.0 - 11.0, 22.0, 22.0);
        drawIcon(p, ir, ink, bg);
    }

    void enterEvent(QEnterEvent *event) override
    {
        m_hovered = true;
        update();
        QPushButton::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        m_hovered = false;
        update();
        QPushButton::leaveEvent(event);
    }

private:
    void drawIcon(QPainter &p, const QRectF &r, const QColor &ink, const QColor &bg)
    {
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        if (m_kind == Lupa) {
            QPen pen(ink, 2.2);
            pen.setCapStyle(Qt::RoundCap);
            pen.setJoinStyle(Qt::RoundJoin);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            const QRectF circle(r.left() + 1.0, r.top() + 1.0, 14.0, 14.0);
            p.drawEllipse(circle);
            p.drawLine(QPointF(circle.right() - 2.2, circle.bottom() - 2.2),
                       QPointF(r.right() - 1.0, r.bottom() - 1.0));
        } else if (m_kind == Globe) {
            // Глобус: круг, меридиан, экватор и параллель.
            const QPointF ctr = r.center();
            const qreal rad = r.width() * 0.45;
            QPen pen(ink, 1.9);
            pen.setCapStyle(Qt::RoundCap);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(ctr, rad, rad);
            // Меридиан.
            p.save();
            p.translate(ctr);
            p.scale(0.5, 1.0);
            p.drawEllipse(QPointF(0.0, 0.0), rad, rad);
            p.restore();
            // Экватор.
            p.drawLine(QPointF(ctr.x() - rad, ctr.y()), QPointF(ctr.x() + rad, ctr.y()));
            // Параллель (северная дуга).
            p.drawArc(QRectF(ctr.x() - rad, ctr.y() - rad * 0.95, rad * 2.0, rad * 1.05),
                      35 * 16, 110 * 16);
            p.drawArc(QRectF(ctr.x() - rad, ctr.y() - rad * 0.10, rad * 2.0, rad * 1.05),
                      215 * 16, 110 * 16);
        } else if (m_kind == Binocular) {
            // Залитый силуэт бинокля: два ствола с большими объективами,
            // окуляры сверху, перемычка и винт фокусировки по центру.
            const qreal s = r.width() / 22.0;
            p.translate(r.left(), r.top());
            p.scale(s, s);

            QPainterPath body;
            body.addRoundedRect(QRectF(3.2, 1.3, 5.6, 6.2), 2.0, 2.0);
            body.addRoundedRect(QRectF(13.2, 1.3, 5.6, 6.2), 2.0, 2.0);
            body.addRoundedRect(QRectF(1.0, 7.0, 10.0, 13.4), 4.8, 4.8);
            body.addRoundedRect(QRectF(11.0, 7.0, 10.0, 13.4), 4.8, 4.8);
            body.addRoundedRect(QRectF(8.4, 4.4, 5.2, 5.4), 1.6, 1.6);
            body.addRoundedRect(QRectF(9.4, 2.2, 3.2, 4.0), 1.4, 1.4);
            body = body.simplified();

            p.setPen(Qt::NoPen);
            p.setBrush(ink);
            p.drawPath(body);

            // Стёкла объективов — цветом фона, чтобы читались как линзы
            p.setBrush(bg);
            p.drawEllipse(QPointF(6.0, 14.2), 3.5, 3.5);
            p.drawEllipse(QPointF(16.0, 14.2), 3.5, 3.5);

            // Блик на каждом объективе
            QPen glare(ink, 1.25);
            glare.setCapStyle(Qt::RoundCap);
            p.setPen(glare);
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(3.6, 11.8, 4.8, 4.8), 95 * 16, 75 * 16);
            p.drawArc(QRectF(13.6, 11.8, 4.8, 4.8), 95 * 16, 75 * 16);

            // насечки винта фокусировки
            QPen cut(bg, 1.1);
            cut.setCapStyle(Qt::RoundCap);
            p.setPen(cut);
            p.drawLine(QPointF(10.05, 4.0), QPointF(11.95, 4.0));
            p.drawLine(QPointF(10.05, 5.6), QPointF(11.95, 5.6));
        } else {
            QFont f(QStringLiteral("DejaVu Sans"));
            f.setBold(true);
            f.setPixelSize(m_kind == Strong ? 15 : 18);
            p.setFont(f);
            p.setPen(ink);
            QString text;
            if (m_kind == Strong)
                text = QStringLiteral("S#");
            else if (m_kind == Greek)
                text = QString::fromUtf8("Σ");
            else
                text = QString::fromUtf8("¶");
            p.drawText(r, Qt::AlignCenter, text);
        }
        p.restore();
    }

    Kind m_kind;
    bool m_hovered = false;
};

BibleView::BibleView(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 6, 0, 6);
    mainLayout->setSpacing(4);

    auto *topBar = new QWidget(this);
    topBar->setObjectName(QStringLiteral("panelTopBar"));
    topBar->setFixedHeight(28);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(8, 2, 6, 2);
    topLayout->setSpacing(6);
    m_moduleLabel = new QLabel(QString::fromUtf8("Модуль не выбран"), topBar);
    m_moduleLabel->setStyleSheet("font-weight: 600;");
    m_moduleLabel->setMinimumWidth(40);
    m_moduleLabel->setMaximumHeight(20);
    m_moduleLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_moduleLabel->setWordWrap(false);
    topLayout->addWidget(m_moduleLabel, 1);

    // «⇄» — включить/выключить синхронизацию этого окна
    m_syncBtn = new QPushButton(QString::fromUtf8("⇄"), topBar);
    m_syncBtn->setFixedSize(22, 22);
    m_syncBtn->setToolTip(QString::fromUtf8("Синхронизация этого окна с другими"));
    m_syncBtn->setCursor(Qt::PointingHandCursor);
    m_syncBtn->setObjectName(QStringLiteral("panelSyncBtn"));
    m_syncBtn->setCheckable(true);
    m_syncBtn->setChecked(false);
    m_syncBtn->setVisible(false);
    m_syncBtn->setEnabled(false);
    topLayout->addWidget(m_syncBtn, 0, Qt::AlignVCenter);
    connect(m_syncBtn, &QPushButton::toggled, this, [this](bool checked) {
        m_syncEnabled = checked;
        refreshSyncBtnStyle();
    });

    // «+» — добавить окно справа (только на крайней панели)
    m_addBtn = new QPushButton(QString::fromUtf8("+"), topBar);
    m_addBtn->setFixedSize(22, 22);
    m_addBtn->setToolTip(QString::fromUtf8("Добавить окно"));
    m_addBtn->setCursor(Qt::PointingHandCursor);
    m_addBtn->setObjectName(QStringLiteral("panelAddBtn"));
    m_addBtn->setEnabled(false);
    m_addBtn->setVisible(false);
    topLayout->addWidget(m_addBtn, 0, Qt::AlignVCenter);
    connect(m_addBtn, &QPushButton::clicked, this, &BibleView::requestAddPanel);

    // «×» — закрыть это окно
    m_closeBtn = new QPushButton(QString::fromUtf8("×"), topBar);
    m_closeBtn->setFixedSize(22, 22);
    m_closeBtn->setToolTip(QString::fromUtf8("Закрыть окно"));
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setObjectName(QStringLiteral("panelCloseBtn"));
    m_closeBtn->setEnabled(false);
    m_closeBtn->setVisible(false);
    topLayout->addWidget(m_closeBtn, 0, Qt::AlignVCenter);
    connect(m_closeBtn, &QPushButton::clicked, this, &BibleView::requestClosePanel);

    mainLayout->addWidget(topBar);
    refreshPanelChromeStyle();

    // Поиск + выбрать книгу + значки (порядок: книга, значки, поиск)
    auto *searchLayout = new QHBoxLayout;
    searchLayout->setSpacing(4);

    m_loadBtn = new QPushButton(this);
    m_loadBtn->setIcon(makeLibraryIcon(30));
    m_loadBtn->setIconSize(QSize(30, 30));
    m_loadBtn->setFixedSize(40, 32);
    m_loadBtn->setMaximumWidth(40);
    m_loadBtn->setToolTip(QString::fromUtf8("Моя библиотека"));
    if (Theme::instance().isDark()) {
        m_loadBtn->setStyleSheet(QStringLiteral(
            "QPushButton {"
            "  border-radius:6px;"
            "  border:1px solid #9a8060; background:#4a3a28;"
            "  padding: 2px;"
            "}"
            "QPushButton:hover { background:#6a5438; border:1px solid #c4a882; }"
            "QPushButton:pressed { background:#3a2e20; }"
            "}"));
    } else {
        m_loadBtn->setStyleSheet(QStringLiteral(
            "QPushButton {"
            "  border-radius:6px;"
            "  border:1px solid #c9a870; background:#efe0c4;"
            "  padding: 2px;"
            "}"
            "QPushButton:hover { background:#e6d2ae; border:1px solid #a07030; }"
            "QPushButton:pressed { background:#dcc8a0; }"
            "}"));
    }
    searchLayout->addWidget(m_loadBtn);
    connect(m_loadBtn, &QPushButton::clicked, this, &BibleView::requestLoadModule);

    searchLayout->addSpacing(4);
    m_strongBtn = new MonoIconButton(MonoIconButton::Strong, this);
    m_strongBtn->setChecked(false);
    m_strongBtn->setToolTip(QString::fromUtf8("S# — номера Стронга (G/H): показать / скрыть"));
    m_strongBtn->setAccessibleName(QString::fromUtf8("Номера Стронга"));
    searchLayout->addWidget(m_strongBtn);
    connect(m_strongBtn, &QPushButton::toggled, this, &BibleView::onToggleStrongNums);

    searchLayout->addSpacing(3);
    m_greekBtn = new MonoIconButton(MonoIconButton::Greek, this);
    m_greekBtn->setChecked(true);
    m_greekBtn->setToolTip(QString::fromUtf8(
        "Σ — греческий (и исходный) текст в подстрочниках: показать / скрыть"));
    m_greekBtn->setAccessibleName(QString::fromUtf8("Греческий текст"));
    searchLayout->addWidget(m_greekBtn);
    connect(m_greekBtn, &QPushButton::toggled, this, &BibleView::onToggleGreekText);

    searchLayout->addSpacing(3);
    m_paraBtn = new MonoIconButton(MonoIconButton::Paragraphs, this);
    m_paraBtn->setChecked(false);
    m_paraBtn->setToolTip(QString::fromUtf8(
        "¶ — абзацы: скобки у смысловых блоков (Синодальный). Клик по скобке — схема и смысл"));
    m_paraBtn->setAccessibleName(QString::fromUtf8("Абзацы"));
    searchLayout->addWidget(m_paraBtn);
    connect(m_paraBtn, &QPushButton::toggled, this, &BibleView::onToggleParagraphs);

    searchLayout->addSpacing(3);
    m_lupaBtn = new MonoIconButton(MonoIconButton::Lupa, this);
    m_lupaBtn->setChecked(false);
    m_lupaBtn->setToolTip(QString::fromUtf8(
        "Лупа у стихов: сравнение переводов, комментарии (Синодальный)"));
    m_lupaBtn->setAccessibleName(QString::fromUtf8("Лупа"));
    searchLayout->addWidget(m_lupaBtn);
    connect(m_lupaBtn, &QPushButton::toggled, this, &BibleView::onToggleLupa);

    searchLayout->addSpacing(3);
    m_globeBtn = new MonoIconButton(MonoIconButton::Globe, this);
    m_globeBtn->setChecked(true);
    m_globeBtn->setToolTip(QString::fromUtf8(
        "Глобус — названия городов, сёл, морей и других мест в тексте: показать / скрыть. "
        "Клик по названию открывает карточку места"));
    m_globeBtn->setAccessibleName(QString::fromUtf8("Географические названия"));
    searchLayout->addWidget(m_globeBtn);
    connect(m_globeBtn, &QPushButton::toggled, this, &BibleView::onTogglePlaces);

    searchLayout->addSpacing(3);
    m_searchBtn = new MonoIconButton(MonoIconButton::Binocular, this);
    m_searchBtn->setCheckable(false);
    m_searchBtn->setToolTip(QString::fromUtf8(
        "Поиск по словам и фразам: в модуле, во всех модулях, в библейских модулях"));
    m_searchBtn->setAccessibleName(QString::fromUtf8("Поиск"));
    searchLayout->addWidget(m_searchBtn);
    connect(m_searchBtn, &QPushButton::clicked, this, &BibleView::requestSearch);

    searchLayout->addStretch(1);
    mainLayout->addLayout(searchLayout);

    // Восстановить Σ / ¶ / 🔍 после создания кнопок
    {
        const bool show = appSettings().value(QStringLiteral("ui/showStrongNums"), false).toBool();
        m_showStrongNums = show;
        if (m_strongBtn) {
            m_strongBtn->blockSignals(true);
            m_strongBtn->setChecked(show);
            m_strongBtn->blockSignals(false);
        }
        const bool greek = appSettings().value(QStringLiteral("ui/showGreekText"), true).toBool();
        m_showGreekText = greek;
        if (m_greekBtn) {
            m_greekBtn->blockSignals(true);
            m_greekBtn->setChecked(greek);
            m_greekBtn->blockSignals(false);
        }


    // Навигация (адаптивная: 1 строка / 2 строки при узкой панели)
    auto makeNavLabel = [this](const QString &text) {
        auto *lb = new QLabel(text, this);
        lb->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
        lb->setMinimumWidth(lb->fontMetrics().horizontalAdvance(text) + 4);
        return lb;
    };

    m_bookNavLabel = makeNavLabel(QString::fromUtf8("Книга:"));
    m_bookNavLabel->setToolTip(QString::fromUtf8("Книга"));
    m_bookCombo = new AnchoredComboBox(this);
    m_bookCombo->setMinimumWidth(100);
    m_bookCombo->setMaximumWidth(220);
    m_bookCombo->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_bookCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_bookCombo->setMinimumContentsLength(6);
    if (m_bookCombo->view())
        m_bookCombo->view()->setTextElideMode(Qt::ElideRight);

    m_chapterNavLabel = makeNavLabel(QString::fromUtf8("Глава:"));
    m_chapterNavLabel->setToolTip(QString::fromUtf8("Глава"));
    m_chapterCombo = new AnchoredComboBox(this);
    m_chapterCombo->setMinimumWidth(52);
    m_chapterCombo->setMaximumWidth(88);
    m_chapterCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_chapterCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    m_prevBtn = new QPushButton(QString::fromUtf8("◀"), this);
    m_prevBtn->setToolTip(QString::fromUtf8("Предыдущая глава (←)"));
    m_prevBtn->setFixedSize(28, 28);
    m_prevBtn->setMaximumWidth(28);
    m_prevBtn->setProperty("compact", true);

    m_nextBtn = new QPushButton(QString::fromUtf8("▶"), this);
    m_nextBtn->setToolTip(QString::fromUtf8("Следующая глава (→)"));
    m_nextBtn->setFixedSize(28, 28);
    m_nextBtn->setMaximumWidth(28);
    m_nextBtn->setProperty("compact", true);

    m_chapterLabel = new QLabel(this);
    m_chapterLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    m_chapterLabel->setMinimumWidth(36);

    m_verseNavLabel = makeNavLabel(QString::fromUtf8("Стих:"));
    m_verseNavLabel->setToolTip(QString::fromUtf8("Стих"));
    m_verseCombo = new AnchoredComboBox(this);
    m_verseCombo->setMinimumWidth(52);
    m_verseCombo->setMaximumWidth(88);
    m_verseCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_verseCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_verseCombo->setToolTip(QString::fromUtf8("Выбор стиха"));

    m_fontNavLabel = nullptr;
    auto *fontMinus = new QPushButton(QString::fromUtf8("A−"), this);
    fontMinus->setFixedWidth(32);
    fontMinus->setProperty("compact", true);
    auto *fontPlus = new QPushButton("A+", this);
    fontPlus->setFixedWidth(32);
    fontPlus->setProperty("compact", true);
    m_fontLabel = new QLabel("13", this);
    m_fontLabel->setAlignment(Qt::AlignCenter);
    m_fontLabel->setFixedWidth(28);
    m_fontLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    auto *fontBox = new QWidget(this);
    fontBox->setObjectName(QStringLiteral("fontBox"));
    auto *fontLay = new QHBoxLayout(fontBox);
    fontLay->setContentsMargins(0, 0, 0, 0);
    fontLay->setSpacing(2);
    fontLay->addWidget(fontMinus);
    fontLay->addWidget(m_fontLabel);
    fontLay->addWidget(fontPlus);
    connect(fontMinus, &QPushButton::clicked, this, &BibleView::onFontSmaller);
    connect(fontPlus, &QPushButton::clicked, this, &BibleView::onFontBigger);

    auto *navOuter = new QVBoxLayout;
    navOuter->setContentsMargins(0, 0, 0, 0);
    navOuter->setSpacing(2);
    m_navRow1Lay = new QHBoxLayout;
    m_navRow1Lay->setSpacing(4);
    m_navRow1Lay->setContentsMargins(0, 0, 0, 0);
    m_navRow2Widget = new QWidget(this);
    m_navRow2Lay = new QHBoxLayout(m_navRow2Widget);
    m_navRow2Lay->setSpacing(4);
    m_navRow2Lay->setContentsMargins(0, 0, 0, 0);
    navOuter->addLayout(m_navRow1Lay);
    navOuter->addWidget(m_navRow2Widget);
    mainLayout->addLayout(navOuter);

    // Первичная раскладка — две строки (типичный режим 2–3 окон);
    // updateNavCompactMode() подстроит после первого resize.
    m_navCompact = true;
    m_navRow1Lay->addWidget(m_bookNavLabel);
    m_navRow1Lay->addWidget(m_bookCombo, 1);
    m_navRow1Lay->addWidget(m_chapterNavLabel);
    m_navRow1Lay->addWidget(m_chapterCombo);
    m_navRow1Lay->addWidget(m_prevBtn);
    m_navRow1Lay->addWidget(m_nextBtn);
    m_navRow1Lay->addWidget(m_chapterLabel);
    m_navRow2Lay->addWidget(m_verseNavLabel);
    m_navRow2Lay->addWidget(m_verseCombo);
    m_navRow2Lay->addSpacing(6);
    m_navRow2Lay->addWidget(fontBox);
    m_navRow2Lay->addStretch(1);
    m_navRow2Widget->setVisible(true);

    connect(m_prevBtn, &QPushButton::clicked, this, &BibleView::onPrevChapter);
    connect(m_nextBtn, &QPushButton::clicked, this, &BibleView::onNextChapter);
    connect(m_verseCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BibleView::onVerseChanged);

    // После показа панели — подогнать компактный режим
    QTimer::singleShot(0, this, [this]() { updateNavCompactMode(); });


        const bool para = appSettings().value(QStringLiteral("ui/showParagraphs"), false).toBool();
        m_showParagraphs = para;
        if (m_paraBtn) {
            m_paraBtn->blockSignals(true);
            m_paraBtn->setChecked(para);
            m_paraBtn->blockSignals(false);
        }
        const bool lupa = appSettings().value(QStringLiteral("ui/showLupa"), false).toBool();
        m_showLupa = lupa;
        if (m_lupaBtn) {
            m_lupaBtn->blockSignals(true);
            m_lupaBtn->setChecked(lupa);
            m_lupaBtn->blockSignals(false);
        }
        const bool places = appSettings().value(QStringLiteral("ui/showPlaces"), true).toBool();
        m_showPlaces = places;
        if (m_globeBtn) {
            m_globeBtn->blockSignals(true);
            m_globeBtn->setChecked(places);
            m_globeBtn->blockSignals(false);
        }
    }



    m_contentSplitter = new QSplitter(Qt::Horizontal, this);

    m_textView = new QTextBrowser(this);
    m_textView->setOpenLinks(false);
    m_textView->setOpenExternalLinks(false);
    connect(m_textView, &QTextBrowser::anchorClicked, this, &BibleView::onAnchorClicked);
    m_textView->installEventFilter(this);
    if (m_textView->viewport())
        m_textView->viewport()->installEventFilter(this);
    m_textView->setReadOnly(true);
    m_textView->setContextMenuPolicy(Qt::CustomContextMenu);
    // Плавная прокрутка
    {
        QScrollBar *vsb = m_textView->verticalScrollBar();
        vsb->setSingleStep(24); // мельче шаг — мягче ощущения
        auto *smooth = new SmoothWheelFilter(vsb, m_textView);
        m_textView->viewport()->installEventFilter(smooth);
    }
    // Синхронный скролл (программную прокрутку не транслируем другим окнам)
    connect(m_textView->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        const bool scrolledDown = (m_lastScrollValue >= 0 && value > m_lastScrollValue);
        m_lastScrollValue = value;
        // Программная прокрутка, перестройка документа и навигация не должны
        // рассылать синхронизацию и запускать прилипание.
        if (m_programmaticScroll || m_infiniteGuard || m_blockSettingsSave)
            return;
        ++m_scrollGen;
        if (!m_suppressSyncEmit) emit scrollRatioChanged(scrollRatio());
        syncVerseFromScroll();
        maybeExtendChaptersOnScroll();
        snapToNextChapterOnScroll(scrolledDown);
    });
    connect(m_textView, &QWidget::customContextMenuRequested,
            this, &BibleView::onTextContextMenu);
    m_contentSplitter->addWidget(m_textView);

    auto *side = new QWidget(this);
    auto *sideOuter = new QVBoxLayout(side);
    sideOuter->setContentsMargins(0, 0, 0, 0);

    // --- История чтения (единственное содержимое боковой панели) ---
    auto *histPage = new QWidget(side);
    auto *histLay = new QVBoxLayout(histPage);
    histLay->setContentsMargins(4, 0, 4, 4);
    histLay->addWidget(new QLabel(QString::fromUtf8(
        "История чтения (место · модуль):"), histPage));
    m_historyList = new QListWidget(histPage);
    histLay->addWidget(m_historyList, 1);
    connect(m_historyList, &QListWidget::itemDoubleClicked, this, &BibleView::onHistoryClicked);
    connect(m_historyList, &QListWidget::itemClicked, this, &BibleView::onHistoryClicked);

    auto *histBtnRow = new QHBoxLayout;
    auto *clearHist = new QPushButton(QString::fromUtf8("Очистить"), histPage);
    clearHist->setToolTip(QString::fromUtf8("Очистить всю историю чтения"));
    clearHist->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    histBtnRow->addWidget(clearHist);
    histLay->addLayout(histBtnRow);
    connect(clearHist, &QPushButton::clicked, this, &BibleView::onClearHistory);

    sideOuter->addWidget(histPage);
    m_fontCombo = nullptr;

    // Боковая панель не внутри окна текста — её размещает MainWindow справа
    m_sidePanel = side;
    m_sidePanel->setMinimumWidth(220);
    m_sidePanel->setMaximumWidth(420);
    m_sidePanel->hide(); // пока не вставили в общее место

    m_contentSplitter->setChildrenCollapsible(false);
    m_contentSplitter->setStretchFactor(0, 1);
    mainLayout->addWidget(m_contentSplitter, 1);

    connect(m_bookCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BibleView::onBookChanged);
    connect(m_chapterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) {
                if (!m_chapterCombo || m_chapterCombo->currentData().isNull())
                    return;
                onChapterChanged(m_chapterCombo->currentData().toInt());
            });

    applyTextStyle();
    loadHistory();
    connect(&Theme::instance(), &Theme::changed, this, [this](bool) { applyTheme(); });
}




void BibleView::setPanelChrome(bool canClose, bool canAdd)
{
    if (m_closeBtn) {
        m_closeBtn->setVisible(canClose);
        m_closeBtn->setEnabled(canClose);
    }
    if (m_addBtn) {
        m_addBtn->setVisible(canAdd);
        m_addBtn->setEnabled(canAdd);
    }
    if (m_syncBtn) {
        m_syncBtn->setVisible(canClose || canAdd);
        m_syncBtn->setEnabled(canClose || canAdd);
        refreshSyncBtnStyle();
    }
}

void BibleView::setSyncEnabled(bool enabled)
{
    m_syncEnabled = enabled;
    if (m_syncBtn) {
        m_syncBtn->setChecked(enabled);
        refreshSyncBtnStyle();
    }
}

void BibleView::refreshSyncBtnStyle()
{
    if (!m_syncBtn)
        return;
    const bool on = m_syncBtn->isChecked();
    if (on) {
        m_syncBtn->setStyleSheet(QStringLiteral(
            "QPushButton { font-size: 12px; border-radius: 4px; border: 1px solid #a03030; "
            "background: #c03030; color: #ffffff; padding: 0px; }"
            "QPushButton:hover { background: #d04040; }"));
    } else {
        m_syncBtn->setStyleSheet(QStringLiteral(
            "QPushButton { font-size: 12px; border-radius: 4px; border: 1px solid #6a5a48; "
            "background: #3a2e20; color: #8a7a68; padding: 0px; }"
            "QPushButton:hover { background: #4a3e30; }"));
    }
}

void BibleView::updateNavCompactMode()
{
    if (!m_navRow1Lay || !m_navRow2Lay || !m_navRow2Widget)
        return;

    // Ширина области текста надёжнее, чем width() всей панели (боковая колонка
    // может раздувать width и отключать компактный режим).
    int refW = width();
    if (m_textView && m_textView->isVisible() && m_textView->width() > 80)
        refW = m_textView->width();
    else if (m_contentSplitter && m_contentSplitter->width() > 80)
        refW = m_contentSplitter->width();

    // Две строки почти всегда при 2–3 окнах (FullHD ≈ 550–650 px на панель).
    // Одна строка — только на очень широкой одиночной панели.
    const bool twoRows = refW < 720;
    const bool shortLabels = refW < 820;

    const bool already =
        (twoRows == m_navCompact)
        && m_navRow1Lay->count() > 0
        && (twoRows ? m_navRow2Widget->isVisible() : !m_navRow2Widget->isVisible());
    // Подписи/лимиты книги всё равно обновляем при смене shortLabels
    static bool lastShort = false;
    if (already && lastShort == shortLabels)
        return;
    lastShort = shortLabels;
    m_navCompact = twoRows;

    auto *fontBox = findChild<QWidget *>(QStringLiteral("fontBox"));

    auto setLab = [](QLabel *lb, const QString &text, const QString &tip) {
        if (!lb)
            return;
        lb->setText(text);
        lb->setToolTip(tip);
        lb->setMinimumWidth(lb->fontMetrics().horizontalAdvance(text) + 4);
    };
    if (shortLabels) {
        setLab(m_bookNavLabel, QString::fromUtf8("Кн.:"), QString::fromUtf8("Книга"));
        setLab(m_chapterNavLabel, QString::fromUtf8("Гл.:"), QString::fromUtf8("Глава"));
        setLab(m_verseNavLabel, QString::fromUtf8("Ст.:"), QString::fromUtf8("Стих"));
        setLab(m_fontNavLabel, QString::fromUtf8("Шр.:"), QString::fromUtf8("Размер шрифта"));
    } else {
        setLab(m_bookNavLabel, QString::fromUtf8("Книга:"), QString::fromUtf8("Книга"));
        setLab(m_chapterNavLabel, QString::fromUtf8("Глава:"), QString::fromUtf8("Глава"));
        setLab(m_verseNavLabel, QString::fromUtf8("Стих:"), QString::fromUtf8("Стих"));
        setLab(m_fontNavLabel, QString::fromUtf8("Шрифт:"), QString::fromUtf8("Размер шрифта"));
    }

    if (m_bookCombo) {
        // Жёсткий потолок — длинные «Послание Иакова» не выталкивают соседей
        m_bookCombo->setMinimumWidth(twoRows ? 72 : 90);
        m_bookCombo->setMaximumWidth(twoRows ? 160 : 200);
        m_bookCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_bookCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_bookCombo->setMinimumContentsLength(twoRows ? 5 : 8);
        if (m_bookCombo->view())
            m_bookCombo->view()->setTextElideMode(Qt::ElideRight);
    }

    auto strip = [](QLayout *lay) {
        if (!lay)
            return;
        while (QLayoutItem *it = lay->takeAt(0))
            delete it;
    };
    strip(m_navRow1Lay);
    strip(m_navRow2Lay);

    // Всегда: строка 1 = книга + глава + стрелки; строка 2 = стих + шрифт
    // (при очень широкой панели можно собрать в одну — см. !twoRows)
    if (twoRows) {
        m_navRow1Lay->addWidget(m_bookNavLabel);
        m_navRow1Lay->addWidget(m_bookCombo, 1);
        m_navRow1Lay->addWidget(m_chapterNavLabel);
        m_navRow1Lay->addWidget(m_chapterCombo);
        m_navRow1Lay->addWidget(m_prevBtn);
        m_navRow1Lay->addWidget(m_nextBtn);
        m_navRow1Lay->addWidget(m_chapterLabel);
        m_navRow1Lay->addStretch(0);

        m_navRow2Lay->addWidget(m_verseNavLabel);
        m_navRow2Lay->addWidget(m_verseCombo);
        m_navRow2Lay->addSpacing(6);
        if (fontBox)
            m_navRow2Lay->addWidget(fontBox);
        m_navRow2Lay->addStretch(1);
        m_navRow2Widget->setVisible(true);
    } else {
        m_navRow1Lay->addWidget(m_bookNavLabel);
        m_navRow1Lay->addWidget(m_bookCombo, 1);
        m_navRow1Lay->addWidget(m_chapterNavLabel);
        m_navRow1Lay->addWidget(m_chapterCombo);
        m_navRow1Lay->addWidget(m_prevBtn);
        m_navRow1Lay->addWidget(m_nextBtn);
        m_navRow1Lay->addWidget(m_chapterLabel);
        m_navRow1Lay->addSpacing(6);
        m_navRow1Lay->addWidget(m_verseNavLabel);
        m_navRow1Lay->addWidget(m_verseCombo);
        m_navRow1Lay->addSpacing(6);
        if (fontBox)
            m_navRow1Lay->addWidget(fontBox);
        m_navRow1Lay->addStretch(1);
        m_navRow2Widget->setVisible(false);
    }
}

void BibleView::refreshPanelChromeStyle()
{
    const Theme &t = Theme::instance();
    const bool active = m_activeHighlight;
    const QColor activeBg = t.isDark() ? t.accent() : t.accent().lighter(150);
    const QColor bg = active ? activeBg : t.card();
    const QColor hoverBg = active ? activeBg.lighter(110) : t.hover();
    const QColor labelColor = active ? QColor(QStringLiteral("#1a120a")) : t.text();
    if (QWidget *topBar = findChild<QWidget *>(QStringLiteral("panelTopBar"))) {
        topBar->setStyleSheet(QStringLiteral(
            "QWidget#panelTopBar {"
            "  background-color: %1;"
            "  border-bottom: 1px solid %2;"
            "  border-top-left-radius: 6px;"
            "  border-top-right-radius: 6px;"
            "}"
            "QWidget#panelTopBar:hover {"
            "  background-color: %3;"
            "}" )
            .arg(bg.name(), t.border().name(), hoverBg.name()));
    }
    if (m_moduleLabel)
        m_moduleLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: %1;").arg(labelColor.name()));
    const QString btnStyle = t.isDark()
        ? QStringLiteral(
            "QPushButton { background-color: #4a4034; color: #f0e6d6; border: 1px solid #5a4e40; border-radius: 4px; padding: 0; font-weight: 700; font-size: 13px; }"
            "QPushButton:hover { background-color: #3a322c; border-color: #e09000; color: #f0e6d6; }"
            "QPushButton:pressed { background-color: #1e1a16; }"
        )
        : QStringLiteral(
            "QPushButton { background-color: #efe0c4; color: #2c1810; border: 1px solid #c9a870; border-radius: 4px; padding: 0; font-weight: 700; font-size: 13px; }"
            "QPushButton:hover { background-color: #e6d2ae; border-color: #a07030; color: #2c1810; }"
            "QPushButton:pressed { background-color: #dcc8a0; }"
        );
    if (m_addBtn)
        m_addBtn->setStyleSheet(btnStyle);
    if (m_closeBtn)
        m_closeBtn->setStyleSheet(btnStyle);
}

int BibleView::textTopOffset() const
{
    if (!m_textView)
        return 0;
    return m_textView->mapTo(const_cast<BibleView *>(this), QPoint(0, 0)).y();
}

void BibleView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateNavCompactMode();
}

bool BibleView::eventFilter(QObject *obj, QEvent *event)
{
    // Клик по тексту / viewport — снять заливку лупы и поисковую подсветку
    if (m_textView
        && (obj == m_textView || obj == m_textView->viewport())
        && event->type() == QEvent::MouseButtonPress) {
        auto *me = static_cast<QMouseEvent *>(event);
        QPoint pos = me ? me->pos() : QPoint();
        if (obj == m_textView && m_textView->viewport())
            pos = m_textView->viewport()->mapFrom(m_textView, pos);
        const QString a = m_textView->anchorAt(pos);
        const bool lupaIcon = a.startsWith(QLatin1String("verseact:"))
            || a.startsWith(QLatin1String("vm:"))
            || a.startsWith(QLatin1String("menu:"))
            || a.startsWith(QLatin1String("xref:"))
            || a.contains(QLatin1String("verseact"))
            || a.contains(QLatin1String("xref:"));
        if (!lupaIcon) {
            // Только снять заливки — НЕ перезагружать главу и не трогать selection,
            // иначе клик для копирования уносит в начало главы.
            clearLupaMark();
            if (m_textView && !m_textView->extraSelections().isEmpty())
                m_textView->setExtraSelections({});
            // Сбрасываем состояние поиска, чтобы подсветка слова не возвращалась
            // при перестройке текста (например, при смене размера шрифта).
            ++m_searchGen;
            m_highlightVerse = 0;
            m_lastSearchQuery.clear();
            m_searchWholeWord = false;
            m_searchAllForms = false;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void BibleView::mousePressEvent(QMouseEvent *event)
{
    // Клик по шапке/панели окна (не по тексту) тоже снимает заливку
    if (m_lupaActiveVerse > 0)
        clearLupaMark();
    QWidget::mousePressEvent(event);
}

void BibleView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Left) {
        onPrevChapter();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Right) {
        onNextChapter();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void BibleView::fillChapterCombo(int book, int selectChapter)
{
    if (!m_chapterCombo)
        return;

    m_chapterCombo->blockSignals(true);
    m_chapterCombo->clear();

    QVector<int> chapters;
    if (m_module)
        chapters = m_module->chapterNumbers(book);
    if (chapters.isEmpty())
        chapters << 1;

    for (int c : chapters) {
        const QString label = (c == 0) ? QString::fromUtf8("Введение")
                                       : QString::number(c);
        m_chapterCombo->addItem(label, c);
    }

    int ix = m_chapterCombo->findData(selectChapter);
    if (ix < 0)
        ix = 0;
    m_chapterCombo->setCurrentIndex(ix);
    m_chapterCombo->blockSignals(false);

    if (m_chapterLabel)
        m_chapterLabel->setText(QString::fromUtf8("из %1").arg(chapters.size()));
    if (m_chapterNavLabel) {
        const QString word = m_module ? m_module->chapterLabel(book)
                                      : QString::fromUtf8("Глава");
        m_chapterNavLabel->setText(word + QLatin1Char(':'));
    }
}

void BibleView::fillVerseCombo(int book, int chapter, int selectVerse)
{
    if (!m_verseCombo)
        return;

    m_verseCombo->blockSignals(true);
    m_verseCombo->clear();

    QVector<int> verses;
    if (m_module)
        verses = m_module->verseNumbers(book, chapter);
    if (verses.isEmpty())
        verses << 1;

    for (int v : verses) {
        const QString label = (v == 0) ? QString::fromUtf8("Вступление")
                                       : QString::number(v);
        m_verseCombo->addItem(label, v);
    }
    m_verseCombo->setToolTip(QString::fromUtf8("Выбор стиха"));
    if (m_verseCombo->view())
        m_verseCombo->view()->setTextElideMode(Qt::ElideNone);

    int ix = m_verseCombo->findData(selectVerse);
    if (ix < 0)
        ix = 0;
    m_verseCombo->setCurrentIndex(ix);
    m_verseCombo->blockSignals(false);
    m_currentVerse = m_verseCombo->currentData().toInt();
}


void BibleView::onPrevChapter()
{
    if (!m_module || m_bookCombo->count() == 0)
        return;

    const int idx = m_chapterCombo->currentIndex();
    if (idx > 0) {
        m_chapterCombo->blockSignals(true);
        m_chapterCombo->setCurrentIndex(idx - 1);
        m_chapterCombo->blockSignals(false);
        m_currentChapter = m_chapterCombo->currentData().toInt();
        m_currentVerse = 1;
        loadChapter();
        refillVerseCombo(1);
        addHistoryEntry(m_currentBook, m_currentChapter, 1);
        return;
    }

    int bookIdx = m_bookCombo->currentIndex() - 1;
    while (bookIdx >= 0 && m_bookCombo->itemData(bookIdx).toInt() <= 0)
        --bookIdx;
    if (bookIdx >= 0) {
        m_bookCombo->blockSignals(true);
        m_bookCombo->setCurrentIndex(bookIdx);
        m_bookCombo->blockSignals(false);
        m_currentBook = m_bookCombo->itemData(bookIdx).toInt();
        const QVector<int> chapters = m_module->chapterNumbers(m_currentBook);
        const int last = chapters.isEmpty() ? 1 : chapters.last();
        fillChapterCombo(m_currentBook, last);
        m_currentChapter = m_chapterCombo->currentData().toInt();
        m_currentVerse = 1;
        loadChapter();
        refillVerseCombo(1);
        addHistoryEntry(m_currentBook, m_currentChapter, 1);
    }
}

void BibleView::onNextChapter()
{
    if (!m_module || m_bookCombo->count() == 0)
        return;

    const int idx = m_chapterCombo->currentIndex();
    if (idx >= 0 && idx + 1 < m_chapterCombo->count()) {
        m_chapterCombo->blockSignals(true);
        m_chapterCombo->setCurrentIndex(idx + 1);
        m_chapterCombo->blockSignals(false);
        m_currentChapter = m_chapterCombo->currentData().toInt();
        m_currentVerse = 1;
        loadChapter();
        refillVerseCombo(1);
        addHistoryEntry(m_currentBook, m_currentChapter, 1);
        return;
    }

    int bookIdx = m_bookCombo->currentIndex() + 1;
    while (bookIdx < m_bookCombo->count() && m_bookCombo->itemData(bookIdx).toInt() <= 0)
        ++bookIdx;
    if (bookIdx < m_bookCombo->count()) {
        m_bookCombo->blockSignals(true);
        m_bookCombo->setCurrentIndex(bookIdx);
        m_bookCombo->blockSignals(false);
        m_currentBook = m_bookCombo->itemData(bookIdx).toInt();
        fillChapterCombo(m_currentBook, 1);
        m_currentChapter = m_chapterCombo->currentData().toInt();
        m_currentVerse = 1;
        loadChapter();
        refillVerseCombo(1);
        addHistoryEntry(m_currentBook, m_currentChapter, 1);
    }
}

QString BibleView::bookmarkKey() const
{
    if (!m_module) return "none";
    return m_module->name();
}

static QString bookmarksFilePath()
{
    const QString dir = QDir::homePath() + QStringLiteral("/.config/bibleapp");
    QDir().mkpath(dir);
    return dir + QStringLiteral("/bookmarks.json");
}

QVector<BookmarkRecord> BibleView::loadAllBookmarks()
{
    QVector<BookmarkRecord> result;
    QFile f(bookmarksFilePath());
    if (f.exists() && f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        f.close();
        if (doc.isArray()) {
            const QJsonArray arr = doc.array();
            for (const QJsonValue &v : arr) {
                const QJsonObject o = v.toObject();
                BookmarkRecord r;
                r.moduleName = o.value(QStringLiteral("module")).toString();
                r.moduleDir = o.value(QStringLiteral("moduleDir")).toString();
                r.bookName = o.value(QStringLiteral("bookName")).toString();
                r.canonicalBook = o.value(QStringLiteral("canonicalBook")).toInt(0);
                r.book = o.value(QStringLiteral("book")).toInt(0);
                r.chapter = qMax(1, o.value(QStringLiteral("chapter")).toInt(1));
                r.label = o.value(QStringLiteral("label")).toString();
                r.title = o.value(QStringLiteral("title")).toString();
                r.snippet = o.value(QStringLiteral("snippet")).toString();
                r.time = o.value(QStringLiteral("time")).toString();
                if (!r.moduleName.isEmpty() || r.book > 0)
                    result.append(r);
            }
            return result;
        }
    }

    // Первый запуск новой версии: переносим старые закладки из ui.ini
    QSettings &s = appSettings();
    if (!s.value(QStringLiteral("bookmarksMigrated2"), false).toBool()) {
        s.beginGroup(QStringLiteral("bookmarks"));
        const QStringList keys = s.childKeys();
        s.endGroup();
        for (const QString &modName : keys) {
            const QStringList list = s.value(QStringLiteral("bookmarks/") + modName).toStringList();
            for (const QString &entry : list) {
                const QStringList p = entry.split(QLatin1Char('|'));
                if (p.size() < 3)
                    continue;
                BookmarkRecord r;
                r.moduleName = modName;
                r.book = p.at(0).toInt();
                r.chapter = qMax(1, p.at(1).toInt());
                r.label = p.at(2);
                r.snippet = p.size() >= 4 ? p.at(3) : QString();
                r.time = p.size() >= 5 ? p.at(4) : QString();
                if (r.book > 0)
                    result.append(r);
            }
        }
        s.setValue(QStringLiteral("bookmarksMigrated2"), true);
        s.sync();
        if (!result.isEmpty())
            saveAllBookmarks(result);
    }
    return result;
}

void BibleView::saveAllBookmarks(const QVector<BookmarkRecord> &list)
{
    QJsonArray arr;
    for (const BookmarkRecord &r : list) {
        QJsonObject o;
        o.insert(QStringLiteral("module"), r.moduleName);
        o.insert(QStringLiteral("moduleDir"), r.moduleDir);
        o.insert(QStringLiteral("bookName"), r.bookName);
        o.insert(QStringLiteral("canonicalBook"), r.canonicalBook);
        o.insert(QStringLiteral("book"), r.book);
        o.insert(QStringLiteral("chapter"), r.chapter);
        o.insert(QStringLiteral("label"), r.label);
        o.insert(QStringLiteral("title"), r.title);
        o.insert(QStringLiteral("snippet"), r.snippet);
        o.insert(QStringLiteral("time"), r.time);
        arr.append(o);
    }
    QFile f(bookmarksFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
        f.close();
    }
}

void BibleView::addBookmarkWithLabel(const QString &label, const QString &snippet)
{
    if (!m_module || m_bookCombo->currentIndex() < 0)
        return;

    const int book = m_bookCombo->currentData().toInt();
    const int chapter = m_chapterCombo->currentData().toInt();
    BookmarkRecord r;
    r.moduleName = m_module->name();
    r.moduleDir = QFileInfo(m_module->path()).fileName();
    r.bookName = m_module->bookNameById(book);
    r.canonicalBook = m_module->canonicalBookNumber(book);
    r.book = book;
    r.chapter = chapter;
    r.label = label;
    r.snippet = snippet.simplified();
    if (r.snippet.length() > 200)
        r.snippet = r.snippet.left(200);
    r.time = QDateTime::currentDateTime().toString(QStringLiteral("dd.MM HH:mm"));

    QVector<BookmarkRecord> all = loadAllBookmarks();
    bool dup = false;
    for (const BookmarkRecord &b : all) {
        if (b.moduleName == r.moduleName && b.book == r.book && b.chapter == r.chapter
            && b.snippet == r.snippet && b.label == r.label) {
            dup = true;
            break;
        }
    }
    if (!dup) {
        all.append(r);
        saveAllBookmarks(all);
    }
}

void BibleView::onAddBookmark()
{
    if (!m_module || m_bookCombo->currentIndex() < 0) return;
    QString label = QString("%1 %2").arg(m_bookCombo->currentText()).arg(m_chapterCombo->currentData().toInt());
    addBookmarkWithLabel(label);
}

void BibleView::onTextContextMenu(const QPoint &pos)
{
    if (!m_textView)
        return;

    QString selected = m_textView->textCursor().selectedText();
    // QTextDocument may use U+2029 as paragraph separator
    selected.replace(QChar(0x2029), QChar(' '));
    selected = selected.trimmed();
    selected = selected.simplified();

    QMenu menu(m_textView);

    QAction *actBookmark = menu.addAction(QString::fromUtf8("В закладки"));
    if (!m_module) {
        actBookmark->setEnabled(false);
    } else if (selected.isEmpty()) {
        actBookmark->setText(QString::fromUtf8("В закладки (текущая глава)"));
    }

    QAction *actCopy = menu.addAction(QString::fromUtf8("Копировать"));
    actCopy->setEnabled(!selected.isEmpty());

    menu.addSeparator();
    QAction *actSelectAll = menu.addAction(QString::fromUtf8("Выделить всё"));

    QAction *chosen = menu.exec(m_textView->mapToGlobal(pos));
    if (!chosen)
        return;

    if (chosen == actBookmark) {
        if (!selected.isEmpty()) {
            QString snippet = selected;
            if (snippet.length() > 60)
                snippet = snippet.left(57) + QString::fromUtf8("…");
            QString label = QString::fromUtf8("%1 %2 — «%3»")
                                .arg(m_bookCombo->currentText())
                                .arg(m_chapterCombo->currentData().toInt())
                                .arg(snippet);
            addBookmarkWithLabel(label, selected);
        } else {
            onAddBookmark();
        }
    } else if (chosen == actCopy) {
        QString plain = selected;
        if (!m_showStrongNums) {
            static const QRegularExpression reGH(
                QStringLiteral(R"(\b[GHgh]\s*\d{1,5}[a-z]?\b)"));
            plain.replace(reGH, QString());
        }
        plain = plain.simplified();
        int v1 = 0, v2 = 0;
        {
            static const QRegularExpression reV2(
                QStringLiteral(R"((?:^|[\u2029])\s*(\d{1,3})(?=\D))"));
            auto it = reV2.globalMatch(selected);
            while (it.hasNext()) {
                const int vn = it.next().captured(1).toInt();
                if (vn <= 0 || vn > 200)
                    continue;
                if (v1 == 0)
                    v1 = vn;
                v2 = vn;
            }
        }
        if (v1 <= 0)
            v1 = v2 = (m_currentVerse > 0 ? m_currentVerse : 0);
        const QString bookName = m_bookCombo ? m_bookCombo->currentText() : QString();
        const int chapter = m_currentChapter > 0 ? m_currentChapter
            : (m_chapterCombo ? m_chapterCombo->currentData().toInt() : 0);
        const QString ref = makeVerseRef(bookName, chapter, v1, v2);
        const QString clip = plain.isEmpty() ? ref : (ref + QLatin1Char('\n') + plain);
        if (QClipboard *cb = QGuiApplication::clipboard())
            cb->setText(clip);
        notifyCopied(this, ref);
    } else if (chosen == actSelectAll) {

        m_textView->selectAll();
    }
}

void BibleView::revealTextSnippet(const QString &snippet)
{
    if (!m_textView || snippet.trimmed().isEmpty())
        return;

    // Только тот текст, который пользователь сохранил в закладку
    const QString needle = snippet.trimmed().simplified();
    QTextDocument *doc = m_textView->document();
    if (!doc)
        return;

    QTextCursor found = doc->find(needle, 0);
    if (found.isNull() && needle.length() > 30) {
        // допуск: первые 30 символов фразы, если в тексте чуть другая пунктуация
        found = doc->find(needle.left(30), 0);
        if (!found.isNull()) {
            // расширить выделение до длины needle по возможности
            int startPos = found.selectionStart();
            QTextCursor ext(doc);
            ext.setPosition(startPos);
            int endPos = qMin(startPos + needle.length(), doc->characterCount() - 1);
            ext.setPosition(endPos, QTextCursor::KeepAnchor);
            found = ext;
        }
    }
    if (found.isNull())
        return;

    // Подсветка только этого фрагмента
    QTextEdit::ExtraSelection sel;
    sel.cursor = found;
    sel.format.setBackground(Theme::instance().highlightMark());
    sel.format.setForeground(Theme::instance().highlightMarkText());
    m_textView->setExtraSelections({sel});

    m_textView->setTextCursor(found);
    m_textView->ensureCursorVisible();

    QScrollBar *sb = m_textView->verticalScrollBar();
    if (sb) {
        const QRect r = m_textView->cursorRect(found);
        const int viewH = m_textView->viewport()->height();
        if (r.top() < 20 || r.bottom() > viewH - 20) {
            const int delta = r.center().y() - viewH / 2;
            sb->setValue(sb->value() + delta);
        }
    }
}


void BibleView::markActiveVerseSoft(int verse, int book, int chapter)
{
    if (!m_textView || verse < 1)
        return;
    if (book <= 0)
        book = m_currentBook;
    if (chapter <= 0)
        chapter = m_currentChapter;

    m_lupaActiveVerse = verse;
    m_lupaActiveBook = book;
    m_lupaActiveChapter = chapter;

    QTextDocument *doc = m_textView->document();
    if (!doc)
        return;

    const QString anchorName = verseAnchorName(book, chapter, verse);
    const QString nextAnchor = verseAnchorName(book, chapter, verse + 1);

    int startPos = -1;
    int endPos = -1;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat fmt = frag.charFormat();
            if (!fmt.isAnchor())
                continue;
            for (QString n : fmt.anchorNames()) {
                if (n.startsWith(QLatin1Char('#')))
                    n = n.mid(1);
                if (n == anchorName && startPos < 0)
                    startPos = frag.position();
                if (n == nextAnchor && endPos < 0)
                    endPos = frag.position();
            }
            const QString href = fmt.anchorHref();
            if (!href.isEmpty() && href.contains(QStringLiteral("v://"))
                && href.endsWith(QStringLiteral("/%1/%2/%3").arg(book).arg(chapter).arg(verse))) {
                if (startPos < 0)
                    startPos = frag.position();
            }
            if (!href.isEmpty() && href.contains(QStringLiteral("v://"))
                && href.endsWith(QStringLiteral("/%1/%2/%3").arg(book).arg(chapter).arg(verse + 1))) {
                if (endPos < 0)
                    endPos = frag.position();
            }
        }
    }
    if (startPos < 0)
        return;

    // Жёсткий предел: подвал главы (навигация ◀ Глава N ▶) — не заливаем
    int footerPos = -1;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        const QString bt = block.text();
        if (bt.contains(QString::fromUtf8("Глава")) || bt.contains(QString::fromUtf8("ГЛАВА"))
            || bt.contains(QChar(0x25C0)) || bt.contains(QChar(0x25B6))
            || bt.contains(QChar(0x25C4)) || bt.contains(QChar(0x25BA))
            || bt.contains(QString::fromUtf8("Предыдущая"))
            || bt.contains(QString::fromUtf8("Следующая"))) {
            if (footerPos < 0)
                footerPos = block.position();
        }
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat fmt = frag.charFormat();
            for (QString n : fmt.anchorNames()) {
                if (n.startsWith(QLatin1Char('#')))
                    n = n.mid(1);
                if (n == chapterFooterAnchorName(book, chapter)
                    || n == QLatin1String("nav-footer")) {
                    if (footerPos < 0)
                        footerPos = frag.position();
                }
            }
            const QString href = fmt.anchorHref();
            if (!href.isEmpty() && href.contains(QStringLiteral("chnav:"))) {
                if (footerPos < 0)
                    footerPos = frag.position();
            }
        }
    }
    if (footerPos > startPos) {
        if (endPos < 0 || endPos > footerPos)
            endPos = footerPos;
    }

    // Конец стиха: до следующего якоря или до конца связанных блоков
    if (endPos <= startPos) {
        QTextCursor tmp(doc);
        tmp.setPosition(startPos);
        QTextBlock b = tmp.block();
        endPos = b.position() + b.length() - 1;
        b = b.next();
        int guard = 0;
        while (b.isValid() && guard++ < 12) {
            const QString _bt = b.text();
            if (_bt.contains(QString::fromUtf8("Глава")) || _bt.contains(QString::fromUtf8("ГЛАВА"))
                || _bt.contains(QChar(0x25C0)) || _bt.contains(QChar(0x25B6))
                || _bt.contains(QChar(0x25C4)) || _bt.contains(QChar(0x25BA))
                || _bt.contains(QString::fromUtf8("Предыдущая"))
                || _bt.contains(QString::fromUtf8("Следующая")))
                break;
            bool hitNext = false;
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment frag = it.fragment();
                if (!frag.isValid())
                    continue;
                const QTextCharFormat fmt = frag.charFormat();
                if (!fmt.isAnchor())
                    continue;
                for (QString n : fmt.anchorNames()) {
                    if (n.startsWith(QLatin1Char('#')))
                        n = n.mid(1);
                    int bb = 0, cc = 0, vn2 = 0;
                    if (parseVerseAnchorName(n, &bb, &cc, &vn2) && vn2 > verse
                        && bb == book && cc == chapter)
                        hitNext = true;
                }
                const QString href = fmt.anchorHref();
                if (!href.isEmpty() && href.contains(QStringLiteral("v://"))) {
                    const QString tail = href.section(QLatin1Char('/'), -1);
                    bool ok = false;
                    const int vn = tail.toInt(&ok);
                    if (ok && vn > verse)
                        hitNext = true;
                }
                // Подвал главы (Предыдущая / Следующая) — не часть стиха
                if (!href.isEmpty() && href.contains(QStringLiteral("chnav:")))
                    hitNext = true;
            }
            // Текст «Предыдущая» / «Следующая» без ссылки на стих
            const QString bt = b.text();
            if (bt.contains(QString::fromUtf8("Предыдущая"))
                || bt.contains(QString::fromUtf8("Следующая")))
                hitNext = true;
            if (hitNext)
                break;
            endPos = b.position() + b.length() - 1;
            b = b.next();
        }
    } else {
        // не включать номер следующего стиха
        endPos = qMax(startPos, endPos - 1);
    }
    if (footerPos > startPos && endPos > footerPos)
        endPos = footerPos - 1;
    if (endPos < startPos)
        endPos = startPos;

    // По одной FullWidthSelection на каждый блок — сплошная заливка без «дыр»
    // Блоки подвала (chnav) не заливаем
        auto blockIsFooter = [book, chapter](const QTextBlock &b) -> bool {
        if (!b.isValid())
            return false;
        const QString t = b.text();
        if (t.contains(QString::fromUtf8("Предыдущая"))
            || t.contains(QString::fromUtf8("Следующая"))
            || t.contains(QString::fromUtf8("Глава"))
            || t.contains(QString::fromUtf8("ГЛАВА"))
            || t.contains(QChar(0x25C0)) || t.contains(QChar(0x25B6))
            || t.contains(QChar(0x25C4)) || t.contains(QChar(0x25BA)))
            return true;
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QString href = frag.charFormat().anchorHref();
            if (!href.isEmpty() && href.contains(QStringLiteral("chnav:")))
                return true;
            for (QString n : frag.charFormat().anchorNames()) {
                if (n.startsWith(QLatin1Char('#')))
                    n = n.mid(1);
                if (n == chapterFooterAnchorName(book, chapter)
                    || n == QLatin1String("nav-footer"))
                    return true;
            }
        }
        return false;
    };

    const QColor softBg = Theme::instance().softHighlight();
    QList<QTextEdit::ExtraSelection> sels;
    QTextCursor sc(doc);
    sc.setPosition(startPos);
    QTextBlock block = sc.block();
    while (block.isValid() && block.position() <= endPos) {
        if (blockIsFooter(block))
            break;
        QTextCursor bc(block);
        bc.movePosition(QTextCursor::StartOfBlock);
        bc.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QTextEdit::ExtraSelection sel;
        sel.cursor = bc;
        sel.format.setBackground(softBg);
        sels.append(sel);
        if (block.contains(endPos))
            break;
        block = block.next();
    }
    // Снимаем нативное выделение текста (тёмный прямоугольник Qt),
    // иначе при клике по лупе стих становится нечитаемым.
    if (m_textView) {
        QTextCursor c = m_textView->textCursor();
        c.clearSelection();
        m_textView->setTextCursor(c);
        QTimer::singleShot(0, this, [this]() {
            if (m_textView) {
                QTextCursor c2 = m_textView->textCursor();
                c2.clearSelection();
                m_textView->setTextCursor(c2);
            }
        });
    }

    if (sels.isEmpty())
        return;
    m_textView->setExtraSelections(sels);
}

void BibleView::clearLupaMark()
{
    if (m_lupaActiveVerse == 0 && !(m_textView && !m_textView->extraSelections().isEmpty()))
        return;
    m_lupaActiveVerse = 0;
    m_lupaActiveBook = 0;
    m_lupaActiveChapter = 0;
    if (m_textView)
        m_textView->setExtraSelections({});
}

void BibleView::clearSearchHighlight(bool reloadChapter)
{
    ++m_searchGen; // гасим отложенные scrollToSearchMatch
    m_highlightVerse = 0;
    const bool hadQuery = !m_lastSearchQuery.isEmpty();
    m_lastSearchQuery.clear();
    m_searchWholeWord = false;
    m_searchAllForms = false;
    m_lupaActiveVerse = 0;
    const int keepVerse = m_currentVerse;
    const int keepBook = m_currentBook;
    const int keepChapter = m_currentChapter;
    int keepScroll = 0;
    if (m_textView) {
        m_textView->setExtraSelections({});
        if (QScrollBar *sb = m_textView->verticalScrollBar())
            keepScroll = sb->value();
    }
    if (reloadChapter && hadQuery) {
        // Без verseChanged — иначе sync зальёт соседние окна
        const bool prev = m_blockSettingsSave;
        m_blockSettingsSave = true;
        loadChapter();
        m_blockSettingsSave = prev;
        // Вернуться к тому же месту (loadChapter ставит курсор в начало)
        const int v = keepVerse;
        const int sc = keepScroll;
        QTimer::singleShot(0, this, [this, v, sc, keepBook, keepChapter]() {
            if (!m_textView)
                return;
            if (v > 0)
                m_textView->scrollToAnchor(verseAnchorName(keepBook, keepChapter, v));
            else if (QScrollBar *sb = m_textView->verticalScrollBar())
                sb->setValue(sc);
            m_textView->setExtraSelections({});
        });
        QTimer::singleShot(80, this, [this, v, sc, keepBook, keepChapter]() {
            if (!m_textView)
                return;
            if (v > 0)
                m_textView->scrollToAnchor(verseAnchorName(keepBook, keepChapter, v));
            else if (QScrollBar *sb = m_textView->verticalScrollBar())
                sb->setValue(sc);
        });
    }
    if (m_textView)
        m_textView->setExtraSelections({});
}

void BibleView::revealParallelVerse(int book, int chapter, int verse)
{
    if (!m_textView || verse < 1)
        return;

    QTextDocument *doc = m_textView->document();
    if (!doc)
        return;

    const QString anchorName = verseAnchorName(book, chapter, verse);
    const QString nextAnchor = verseAnchorName(book, chapter, verse + 1);

    // 1) Найти позицию якоря стиха в документе (не через getVerseText — там может быть Стронг)
    int startPos = -1;
    int endPos = -1;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat fmt = frag.charFormat();
            if (!fmt.isAnchor())
                continue;
            const QStringList names = fmt.anchorNames();
            for (QString n : names) {
                if (n.startsWith(QLatin1Char('#')))
                    n = n.mid(1);
                if (n == anchorName && startPos < 0)
                    startPos = frag.position();
                if (n == nextAnchor && endPos < 0)
                    endPos = frag.position();
            }
            // href v://book/ch/verse тоже бывает
            for (const QString &href : fmt.anchorHref().isEmpty()
                                          ? QStringList{}
                                          : QStringList{fmt.anchorHref()}) {
                if (href.contains(QStringLiteral("v://"))
                    && href.endsWith(QStringLiteral("/%1/%2/%3").arg(book).arg(chapter).arg(verse))) {
                    if (startPos < 0)
                        startPos = frag.position();
                }
            }
        }
    }

    // 2) Fallback: scrollToAnchor + текущий блок
    m_textView->scrollToAnchor(anchorName);

    QTextCursor found;
    if (startPos >= 0) {
        found = QTextCursor(doc);
        found.setPosition(startPos);
        if (endPos > startPos)
            found.setPosition(endPos, QTextCursor::KeepAnchor);
        else {
            // до конца абзаца / несколько блоков стиха
            found.movePosition(QTextCursor::StartOfBlock);
            QTextCursor endc(found);
            endc.movePosition(QTextCursor::EndOfBlock);
            // захватить соседние блоки, пока не встретим следующий номер-якорь
            QTextBlock b = endc.block().next();
            int guard = 0;
            while (b.isValid() && guard++ < 8) {
                const QString _bt = b.text();
                if (_bt.contains(QString::fromUtf8("Глава")) || _bt.contains(QString::fromUtf8("ГЛАВА"))
                    || _bt.contains(QChar(0x25C0)) || _bt.contains(QChar(0x25B6))
                    || _bt.contains(QChar(0x25C4)) || _bt.contains(QChar(0x25BA))
                    || _bt.contains(QString::fromUtf8("Предыдущая"))
                    || _bt.contains(QString::fromUtf8("Следующая")))
                    break;
                bool hitNext = false;
                for (auto it = b.begin(); !it.atEnd(); ++it) {
                    const QTextFragment frag = it.fragment();
                    if (!frag.isValid())
                        continue;
                    const QTextCharFormat fmt = frag.charFormat();
                    if (!fmt.isAnchor())
                        continue;
                    for (QString n : fmt.anchorNames()) {
                        if (n.startsWith(QLatin1Char('#')))
                            n = n.mid(1);
                        if (n.startsWith(QLatin1Char('v')) && n != anchorName) {
                            bool ok = false;
                            const int vn = n.mid(1).toInt(&ok);
                            if (ok && vn > verse)
                                hitNext = true;
                        }
                    }
                }
                if (hitNext)
                    break;
                endc.setPosition(b.position() + b.length() - 1);
                b = b.next();
            }
            found.setPosition(endc.position(), QTextCursor::KeepAnchor);
        }
    } else {
        // якорь не найден — подсветим блок под курсором после scrollToAnchor
        found = m_textView->textCursor();
        found.select(QTextCursor::BlockUnderCursor);
        if (!found.hasSelection())
            return;
    }

    QTextEdit::ExtraSelection sel;
    sel.cursor = found;
    sel.format.setBackground(Theme::instance().highlightMark());
    sel.format.setForeground(Theme::instance().highlightMarkText());
    // Не трогаем setTextCursor с выделением на всё — только ExtraSelections
    // (иначе QTextBrowser иногда «ломает» отрисовку номеров/ссылок)
    m_textView->setExtraSelections({sel});
    m_textView->ensureCursorVisible();

    QScrollBar *sb = m_textView->verticalScrollBar();
    if (sb) {
        const QRect r = m_textView->cursorRect(found);
        const int viewH = m_textView->viewport()->height();
        if (r.top() < 20 || r.bottom() > viewH - 20)
            sb->setValue(sb->value() + (r.center().y() - viewH / 2));
    }
}

QStringList BibleView::bookmarkEntries() const
{
    if (!m_module)
        return {};
    const QString dirName = QFileInfo(m_module->path()).fileName();
    QStringList out;
    const QVector<BookmarkRecord> all = loadAllBookmarks();
    for (const BookmarkRecord &r : all) {
        const bool sameModule = (r.moduleName == m_module->name())
                                || (!r.moduleDir.isEmpty() && r.moduleDir == dirName);
        if (!sameModule)
            continue;
        QString label = r.title.isEmpty() ? r.label : r.title;
        out.append(QStringLiteral("%1|%2|%3|%4|%5")
                       .arg(r.book).arg(r.chapter).arg(label, r.snippet, r.time));
    }
    return out;
}

void BibleView::jumpToBookmark(const BookmarkRecord &rec)
{
    if (!m_module)
        return;
    int book = 0;
    const QVector<BookInfo> books = m_module->books();
    if (rec.canonicalBook > 0) {
        for (const BookInfo &b : books) {
            if (m_module->canonicalBookNumber(b.id) == rec.canonicalBook) {
                book = b.id;
                break;
            }
        }
    }
    if (book < 1 && !rec.bookName.isEmpty()) {
        const QString want = rec.bookName.trimmed().toLower();
        for (const BookInfo &b : books) {
            if (b.fullName.trimmed().toLower() == want
                || b.shortName.trimmed().toLower() == want) {
                book = b.id;
                break;
            }
        }
    }
    if (book < 1) {
        for (const BookInfo &b : books) {
            if (b.id == rec.book) {
                book = b.id;
                break;
            }
        }
    }
    if (book < 1 && !books.isEmpty())
        book = books.first().id;
    if (book < 1)
        return;

    const QString snippet = rec.snippet.trimmed();
    m_pendingSnippet = snippet;
    // Не используем поиск по словам — только точная фраза закладки
    m_lastSearchQuery.clear();
    m_searchWholeWord = false;
    m_searchAllForms = false;

    goTo(book, qMax(1, rec.chapter), 1);

    if (!snippet.isEmpty()) {
        QTimer::singleShot(80, this, [this, snippet]() { revealTextSnippet(snippet); });
        QTimer::singleShot(250, this, [this, snippet]() { revealTextSnippet(snippet); });
    }
}

void BibleView::activateBookmark(int index)
{
    if (!m_module || index < 0)
        return;
    const QStringList list = bookmarkEntries();
    if (index >= list.size())
        return;
    const QStringList parts = list.at(index).split(QLatin1Char('|'));
    if (parts.size() < 3)
        return;
    BookmarkRecord rec;
    rec.book = parts.at(0).toInt();
    rec.chapter = qMax(1, parts.at(1).toInt());
    rec.label = parts.at(2);
    rec.snippet = parts.size() >= 4 ? parts.at(3) : QString();
    jumpToBookmark(rec);
}

void BibleView::clearBookmarksForCurrentModule()
{
    if (!m_module)
        return;
    const QString dirName = QFileInfo(m_module->path()).fileName();
    QVector<BookmarkRecord> all = loadAllBookmarks();
    for (int i = all.size() - 1; i >= 0; --i) {
        const bool sameModule = (all.at(i).moduleName == m_module->name())
                                || (!all.at(i).moduleDir.isEmpty() && all.at(i).moduleDir == dirName);
        if (sameModule)
            all.removeAt(i);
    }
    saveAllBookmarks(all);
    QSettings &s = appSettings();
    s.remove("bookmarks/" + bookmarkKey());
    s.sync();
    if (m_textView)
        m_textView->setExtraSelections({});
}


void BibleView::restoreContentSplitter()
{
    if (!m_contentSplitter)
        return;
    QString key = QStringLiteral("panel/left");
    if (objectName() == QLatin1String("panelRight"))
        key = QStringLiteral("panel/right");
    QSettings &st = appSettings();
    const int a = st.value(key + QStringLiteral("/splitText"), -1).toInt();
    const int b = st.value(key + QStringLiteral("/splitSide"), -1).toInt();
    if (a > 50 && b > 20)
        m_contentSplitter->setSizes(QList<int>() << a << b);
}




double BibleView::scrollRatio() const
{
    if (!m_textView)
        return 0.0;
    QScrollBar *sb = m_textView->verticalScrollBar();
    if (!sb)
        return 0.0;
    const int maxv = sb->maximum();
    if (maxv <= 0)
        return 0.0;
    return double(sb->value()) / double(maxv);
}

void BibleView::setScrollRatio(double ratio)
{
    if (!m_textView)
        return;
    QScrollBar *sb = m_textView->verticalScrollBar();
    if (!sb)
        return;
    const int maxv = sb->maximum();
    if (maxv <= 0)
        return;
    if (ratio < 0.0) ratio = 0.0;
    if (ratio > 1.0) ratio = 1.0;
    const int target = int(ratio * maxv + 0.5);
    if (sb->value() != target) {
        ++m_scrollGen; // отменяем отложенное восстановление якоря
        m_programmaticScroll = true;
        sb->setValue(target);
        m_programmaticScroll = false;
    }
}

void BibleView::setActiveHighlight(bool active)
{
    m_activeHighlight = active;
    // Никакого setStyleSheet на панель — иначе QComboBox открывается «в космос»
    setStyleSheet(QString());
    if (m_activeBanner) {
        if (active) {
            m_activeBanner->setText(QString::fromUtf8("● Активное окно"));
            const Theme &t = Theme::instance();
            m_activeBanner->setStyleSheet(QStringLiteral(
                "QLabel {"
                "  background-color: %1;"
                "  color: %2;"
                "  font-weight: 600;"
                "  font-size: 11px;"
                "  border: 1px solid %3;"
                "  border-radius: 4px;"
                "  padding: 2px 8px;"
                "}"
            ).arg(t.selection().name(), t.accent().name(), t.accent().name()));
            m_activeBanner->setVisible(true);
        } else {
            m_activeBanner->clear();
            m_activeBanner->setVisible(false);
        }
    }
    refreshPanelChromeStyle();
    update();
}

void BibleView::setFontSize(int points)
{
    m_fontSize = qBound(10, points, 28);
    if (m_fontLabel)
        m_fontLabel->setText(QString::number(m_fontSize));
    if (auto *lbl = findChild<QLabel*>(QStringLiteral("fontTabSizeLabel")))
        lbl->setText(QString::number(m_fontSize));
    // Запоминаем место в тексте, которое сейчас вверху окна: при смене
    // размера шрифта высота строк меняется, поэтому держимся за текст, а не за пиксели.
    // Сбрасываем состояние поиска, чтобы подсветка слова не возвращалась
    // при перестройке текста (например, при смене размера шрифта).
    ++m_searchGen;
    m_highlightVerse = 0;
    m_lastSearchQuery.clear();
    m_searchWholeWord = false;
    m_searchAllForms = false;
    if (m_textView)
        m_textView->setExtraSelections({});
    int anchorPos = -1;
    int anchorY = 0;
    if (m_textView && m_textView->document() && !m_textView->document()->isEmpty()
        && m_textView->verticalScrollBar() && m_textView->verticalScrollBar()->value() > 0) {
        const QTextCursor top = m_textView->cursorForPosition(QPoint(0, 0));
        anchorPos = top.position();
        anchorY = m_textView->cursorRect(top).top();
    }
    applyTextStyle();
    if (anchorPos >= 0)
        reloadChapterKeepingAnchor(anchorPos, anchorY);
    else
        loadChapter();
    savePanelState(this);
}

void BibleView::setFontFamily(const QString &family)
{
    if (family.trimmed().isEmpty())
        return;
    m_fontFamily = family.trimmed();
    if (m_fontCombo) {
        m_fontCombo->blockSignals(true);
        m_fontCombo->setCurrentFont(QFont(m_fontFamily));
        m_fontCombo->blockSignals(false);
    }
    ++m_searchGen;
    m_highlightVerse = 0;
    m_lastSearchQuery.clear();
    m_searchWholeWord = false;
    m_searchAllForms = false;
    if (m_textView)
        m_textView->setExtraSelections({});
    int anchorPos = -1;
    int anchorY = 0;
    if (m_textView && m_textView->document() && !m_textView->document()->isEmpty()
        && m_textView->verticalScrollBar() && m_textView->verticalScrollBar()->value() > 0) {
        const QTextCursor top = m_textView->cursorForPosition(QPoint(0, 0));
        anchorPos = top.position();
        anchorY = m_textView->cursorRect(top).top();
    }
    applyTextStyle();
    if (anchorPos >= 0)
        reloadChapterKeepingAnchor(anchorPos, anchorY);
    else
        loadChapter();
    savePanelState(this);
}

void BibleView::populateFontCombo()
{
    if (!m_fontCombo)
        return;
    // предпочитаемые в начале списка — через setCurrentFont
    m_fontCombo->setCurrentFont(QFont(m_fontFamily));
}

void BibleView::onFontBigger() { setFontSize(m_fontSize + 1); }
void BibleView::onFontSmaller() { setFontSize(m_fontSize - 1); }

void BibleView::applyTextStyle()
{
    if (!m_textView)
        return;
    const QString family = m_fontFamily.isEmpty() ? QStringLiteral("Noto Serif") : m_fontFamily;
    m_textView->setStyleSheet(
        QStringLiteral(
            "QTextBrowser {"
            "  background-color: #f0e6d0;"
            "  background-image: url(:/parchment.png);"
            "  color: %4;"
            "  border: 1px solid %5;"
            "  border-radius: 4px;"
            "  padding: 14px;"
            "  font-family: \"%1\", \"Noto Serif\", \"Gentium Plus\", \"Noto Serif Hebrew\", \"FreeSerif\", serif;"
            "  font-size: %2pt;"
            "  selection-background-color: %6;"
            "  selection-color: %7;"
            "}"
            "QTextBrowser QScrollBar:vertical {"
            "  background: %8; width: 14px; margin: 0; border-radius: 7px;"
            "}"
            "QTextBrowser QScrollBar::handle:vertical {"
            "  background: %9; min-height: 32px; border-radius: 7px; border: 1px solid %10;"
            "}"
            "QTextBrowser QScrollBar::handle:vertical:hover { background: %10; }"
            "QTextBrowser QScrollBar::add-line:vertical,"
            "QTextBrowser QScrollBar::sub-line:vertical { height: 0; background: none; }"
            "QTextBrowser QScrollBar::add-page:vertical,"
            "QTextBrowser QScrollBar::sub-page:vertical { background: %8; }"
            "QTextBrowser QScrollBar:horizontal {"
            "  background: %8; height: 14px; margin: 0; border-radius: 7px;"
            "}"
            "QTextBrowser QScrollBar::handle:horizontal {"
            "  background: %9; min-width: 32px; border-radius: 7px; border: 1px solid %10;"
            "}"
            "QTextBrowser QScrollBar::handle:horizontal:hover { background: %10; }"
            "QTextBrowser QScrollBar::add-line:horizontal,"
            "QTextBrowser QScrollBar::sub-line:horizontal { width: 0; background: none; }"
            "QTextBrowser QScrollBar::add-page:horizontal,"
            "QTextBrowser QScrollBar::sub-page:horizontal { background: %8; }"
        ).arg(family, QString::number(m_fontSize))
            .arg(QStringLiteral("#2c1810"),
                 QStringLiteral("#d4c4a8"), QStringLiteral("#e0d0a0"),
                 QStringLiteral("#2c1810"), QStringLiteral("#f0e6d0"),
                 QStringLiteral("#c4b090"), QStringLiteral("#a89070"))
    );
    QFont docFont(family, m_fontSize);
    m_textView->setFont(docFont);
    if (m_textView->document())
        m_textView->document()->setDefaultFont(docFont);
}

void BibleView::applyTheme()
{
    const Theme &t = Theme::instance();
    (void)t;

    refreshPanelChromeStyle();

    if (m_activeBanner)
        setActiveHighlight(m_activeHighlight);

    // Тема меняется быстро: не перезагружаем всю главу заново.
    if (m_textView)
        applyTextStyle();
    if (m_wordWindow)
        m_wordWindow->refreshTheme();
}

namespace {

bool isNewTestamentBookName(const QString &fullName, const QString &shortName = QString())
{
    auto norm = [](QString s) {
        s = s.trimmed().toLower();
        s.replace(QString::fromUtf8("ё"), QString::fromUtf8("е"));
        return s;
    };
    const QString n = norm(fullName);
    const QString s = norm(shortName);

    // Явно не НЗ (апокрифы / ВЗ, которые могут пересечься по подстроке)
    if (n.contains(QString::fromUtf8("иудиф")) || n.contains(QString::fromUtf8("сирах"))
        || n.contains(QString::fromUtf8("товий")) || n.contains(QString::fromUtf8("маткав"))
        || n.contains(QString::fromUtf8("маккав")))
        return false;

    // Короткие коды НЗ
    static const char *ntShort[] = {
        "мф", "мат", "mk", "мк", "мар", "лк", "лук", "ин", "иоан",
        "деян", "рим", "1кор", "2кор", "гал", "еф", "флп", "кол",
        "1фес", "2фес", "1тим", "2тим", "тит", "флм", "евр", "иак",
        "1пет", "2пет", "1ин", "2ин", "3ин", "иуд", "откр", "откровение"
    };
    for (const char *code : ntShort) {
        if (!s.isEmpty() && s == QString::fromUtf8(code))
            return true;
    }

    // Евангелия
    if (n.contains(QString::fromUtf8("от матфе")) || n.startsWith(QString::fromUtf8("матфе"))
        || n.contains(QString::fromUtf8("ев. от матф")) || n.contains(QString::fromUtf8("евангелие от матф")))
        return true;
    if (n.contains(QString::fromUtf8("от марк")) || n.startsWith(QString::fromUtf8("марк"))
        || n.contains(QString::fromUtf8("евангелие от марк")))
        return true;
    if (n.contains(QString::fromUtf8("от лук")) || n.startsWith(QString::fromUtf8("лук"))
        || n.contains(QString::fromUtf8("евангелие от лук")))
        return true;
    if (n.contains(QString::fromUtf8("от иоанн")) || n.contains(QString::fromUtf8("евангелие от иоанн")))
        return true;
    // Голое «Иоанна» / «Ин» без 1/2/3 — Евангелие
    if ((n == QString::fromUtf8("иоанна") || n == QString::fromUtf8("ин"))
        && !n.contains(QLatin1Char('1')) && !n.contains(QLatin1Char('2')) && !n.contains(QLatin1Char('3')))
        return true;

    if (n.startsWith(QString::fromUtf8("деяния")) || n.contains(QString::fromUtf8("деяния апостол")))
        return true;
    if (n.contains(QString::fromUtf8("римлян")))
        return true;
    if (n.contains(QString::fromUtf8("коринф")))
        return true;
    if (n.contains(QString::fromUtf8("галат")))
        return true;
    if (n.contains(QString::fromUtf8("ефес")))
        return true;
    if (n.contains(QString::fromUtf8("филиппи")))
        return true;
    if (n.contains(QString::fromUtf8("колосс")))
        return true;
    if (n.contains(QString::fromUtf8("фессалон")))
        return true;
    if (n.contains(QString::fromUtf8("тимоф")))
        return true;
    if (n.startsWith(QString::fromUtf8("титу")) || n.contains(QString::fromUtf8("к титу")))
        return true;
    if (n.contains(QString::fromUtf8("филимон")))
        return true;
    if (n.contains(QString::fromUtf8("евреям")))
        return true;
    if (n.contains(QString::fromUtf8("иаков")))
        return true;
    if (n.contains(QString::fromUtf8("петра")))
        return true;
    // 1–3 Иоанна
    if (n.contains(QString::fromUtf8("иоанна")) && (n.contains(QLatin1Char('1')) || n.contains(QLatin1Char('2'))
            || n.contains(QLatin1Char('3')) || n.contains(QString::fromUtf8("1-"))
            || n.contains(QString::fromUtf8("2-")) || n.contains(QString::fromUtf8("3-"))
            || n.startsWith(QString::fromUtf8("1 ")) || n.startsWith(QString::fromUtf8("2 "))
            || n.startsWith(QString::fromUtf8("3 "))))
        return true;
    if (n.contains(QString::fromUtf8("иуды")) || n.startsWith(QString::fromUtf8("иуда"))
        || n.contains(QString::fromUtf8("послание иуды")))
        return true;
    if (n.contains(QString::fromUtf8("откровен")) || n.contains(QString::fromUtf8("апокалипс")))
        return true;
    return false;
}

/** Делегат: заголовки ВЗ/НЗ по центру выпадающего списка */
class BookComboDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        const int bookId = index.data(Qt::UserRole).toInt();
        if (bookId <= 0) {
            QStyleOptionViewItem opt = option;
            initStyleOption(&opt, index);
            opt.displayAlignment = Qt::AlignCenter;
            // Яркий цвет заголовка
            opt.palette.setColor(QPalette::Text, QColor(0xe6, 0x7e, 0x00));
            opt.palette.setColor(QPalette::WindowText, QColor(0xe6, 0x7e, 0x00));
            opt.palette.setColor(QPalette::HighlightedText, QColor(0xe6, 0x7e, 0x00));
            QFont f = opt.font;
            f.setBold(true);
            opt.font = f;
            opt.fontMetrics = QFontMetrics(f);

            painter->save();
            // Фон как у остальных пунктов
            if (opt.state & QStyle::State_Selected)
                painter->fillRect(opt.rect, opt.palette.highlight());
            else
                painter->fillRect(opt.rect, opt.palette.base());

            painter->setPen(QColor(0xe6, 0x7e, 0x00));
            painter->setFont(f);
            painter->drawText(opt.rect, Qt::AlignCenter, index.data(Qt::DisplayRole).toString());
            painter->restore();
            return;
        }
        // В выпадающем списке показываем полное название книги
        const QString fullName = index.data(Qt::UserRole + 1).toString();
        if (!fullName.isEmpty()) {
            QStyleOptionViewItem opt = option;
            initStyleOption(&opt, index);
            opt.text = fullName;
            QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
            style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);
            return;
        }
        QStyledItemDelegate::paint(painter, option, index);
    }
};

void ensureBookComboDelegate(QComboBox *combo)
{
    if (!combo || !combo->view())
        return;
    if (combo->view()->itemDelegate() && combo->view()->itemDelegate()->property("bookComboDelegate").toBool())
        return;
    auto *del = new BookComboDelegate(combo);
    del->setProperty("bookComboDelegate", true);
    combo->setItemDelegate(del);
    if (auto *lv = qobject_cast<QListView *>(combo->view()))
        lv->setTextElideMode(Qt::ElideNone);
}

void addBookComboHeader(QComboBox *combo, const QString &title)
{
    if (!combo)
        return;
    ensureBookComboDelegate(combo);
    const int row = combo->count();
    combo->addItem(title);
    combo->setItemData(row, -1); // не книга
    combo->setItemData(row, int(Qt::AlignCenter), Qt::TextAlignmentRole);
    if (auto *model = qobject_cast<QStandardItemModel *>(combo->model())) {
        if (QStandardItem *it = model->item(row)) {
            it->setFlags(Qt::ItemIsEnabled); // виден, но ниже отключим selectable через id
            it->setFlags(it->flags() & ~Qt::ItemIsSelectable);
            QFont f = it->font();
            f.setBold(true);
            it->setFont(f);
            it->setForeground(QBrush(QColor(0xe6, 0x7e, 0x00)));
            it->setTextAlignment(Qt::AlignCenter);
            it->setData(int(Qt::AlignCenter), Qt::TextAlignmentRole);

}
    }
}

} // namespace

void BibleView::setModule(Module *module, bool loadFirstChapter)
{
    const bool prevBlock = m_blockSettingsSave;
    m_blockSettingsSave = true;

    m_module = module;
    m_loadedChapters.clear();
    m_lupaActiveVerse = 0;
    m_lupaActiveBook = 0;
    m_lupaActiveChapter = 0;
    m_bookCombo->clear();
    ensureBookComboDelegate(m_bookCombo);

    if (!m_module || !m_module->isValid()) {
        m_moduleLabel->setText(QString::fromUtf8("Модуль не выбран"));
        setBrowserHtml(m_textView, QString::fromUtf8("<p style='color:#666'>Выберите модуль.</p>"));
        updateFeatureButtons(false, false, false, false);
        m_blockSettingsSave = prevBlock;
        return;
    }

    {
        const int nb = m_module->books().size();
        if (nb > 0)
            m_moduleLabel->setText(QString::fromUtf8("%1  ·  %2 кн.")
                                       .arg(m_module->name()).arg(nb));
        else
            m_moduleLabel->setText(m_module->name());
    }

    QVector<BookInfo> books = m_module->books();
    // Порядок книг как в русском Синодальном издании (Соборные послания
    // перед посланиями Павла). Идентификаторы книг при этом не меняются.
    applySynodalBookOrder(books);
    const bool showTestaments = m_module->isBibleText() && !m_module->isDictionary()
                                && books.size() >= 10;
    // Схема нумерации: MyBible (10,20…470…) vs канон 1..66
    bool myBibleIds = false;
    int maxId = 0;
    for (const auto &b : books) {
        if (b.id > maxId) maxId = b.id;
        if (b.id > 66)
            myBibleIds = true;
    }
    bool otHeader = false;
    bool ntHeader = false;
    for (const auto &book : books) {
        if (showTestaments) {
            bool nt = isNewTestamentBookName(book.fullName, book.shortName);
            if (!nt) {
                // id только как запасной путь, если имя не распознано
                if (myBibleIds)
                    nt = (book.id >= 470); // MyBible: Матфей = 470
                else if (maxId <= 66 && books.size() >= 39)
                    nt = (book.id >= 40 && book.id <= 66); // протестантский 1..66
                // иначе не гадаем по id (чтобы «Числа»=40 в MyBible не стала НЗ)
            }
            if (!nt && !otHeader) {
                addBookComboHeader(m_bookCombo, QString::fromUtf8("—— Ветхий Завет ——"));
                otHeader = true;
            }
            if (nt && !ntHeader) {
                addBookComboHeader(m_bookCombo, QString::fromUtf8("—— Новый Завет ——"));
                ntHeader = true;
            }
        }
        // В самом поле — короткое сокращение, полное имя — в списке и подсказке
        QString display = book.fullName;
        if (m_module->isBibleText() || m_module->isCommentary()) {
            const int canon = m_module->canonicalBookNumber(book.id);
            if (canon >= 1 && canon <= 66) {
                const QString abbr = Module::bookAbbr(canon);
                if (!abbr.isEmpty() && abbr != QString::number(canon))
                    display = abbr;
            }
        } else if (!book.shortName.isEmpty() && book.shortName.size() < book.fullName.size()) {
            display = book.shortName;
        }
        m_bookCombo->addItem(display, book.id);
        const int row = m_bookCombo->count() - 1;
        m_bookCombo->setItemData(row, book.fullName, Qt::ToolTipRole);
        m_bookCombo->setItemData(row, book.fullName, Qt::UserRole + 1);
    }

    // Только заполняем комбо; на первую книгу НЕ переходим через onBookChanged —
    // иначе verseChanged синхронизирует соседние окна на Бытие.
    // Навигацию делают goTo() / выбор пользователя.
    int first = 0;
    while (first < m_bookCombo->count() && m_bookCombo->itemData(first).toInt() <= 0)
        ++first;
    if (first < m_bookCombo->count()) {
        m_bookCombo->blockSignals(true);
        m_bookCombo->setCurrentIndex(first);
        m_bookCombo->blockSignals(false);
        m_currentBook = m_bookCombo->itemData(first).toInt();
        fillChapterCombo(m_currentBook, 1);
        m_currentChapter = m_chapterCombo->currentData().toInt();
        m_currentVerse = 1;
        // При восстановлении позиции из настроек главу загрузит goTo(),
        // поэтому лишний рендер первой книги не нужен.
        if (loadFirstChapter)
            loadChapter(); // m_blockSettingsSave == true → без sync соседей
    }
    m_blockSettingsSave = prevBlock;
}

void BibleView::goTo(int book, int chapter, int verse)
{
    if (!m_module) return;
    const bool prevBlock = m_blockSettingsSave;
    m_blockSettingsSave = true;
    for (int i = 0; i < m_bookCombo->count(); ++i) {
        if (m_bookCombo->itemData(i).toInt() == book) {
            m_bookCombo->blockSignals(true);
            m_bookCombo->setCurrentIndex(i);
            m_bookCombo->blockSignals(false);
            break;
        }
    }
    m_currentBook = book;
    fillChapterCombo(book, chapter);
    m_currentChapter = m_chapterCombo->currentData().toInt();
    m_currentVerse = verse;
    loadChapter();
    refillVerseCombo(verse);
    // Не заливаем весь стих жёлтым здесь — это давало «заливку» соседних окон
    // при поиске/очистке через sync. Подсветка слова — только через scrollToSearchMatch.
    m_blockSettingsSave = prevBlock;
    addHistoryEntry(book, chapter, verse > 0 ? verse : 1);
    savePanelState(this);
    setFocus();
}

void BibleView::goToVerseAtTop(int book, int chapter, int verse)
{
    const int v = verse > 0 ? verse : 1;
    goTo(book, chapter, v);
    QTimer::singleShot(0, this, [this, v]() { scrollVerseToTop(v); });
    QTimer::singleShot(80, this, [this, v]() { scrollVerseToTop(v); });
    QTimer::singleShot(250, this, [this, v]() { scrollVerseToTop(v); });
    QTimer::singleShot(600, this, [this, v]() {
        if (readingVerse() != v)
            m_textView->scrollToAnchor(verseAnchorName(m_currentBook, m_currentChapter, v));
    });
}

void BibleView::scrollVerseToTop(int verse)
{
    if (!m_textView || verse <= 0)
        return;
    QTextDocument *doc = m_textView->document();
    if (!doc)
        return;
    const QString anchorName = verseAnchorName(m_currentBook, m_currentChapter, verse);
    int pos = -1;
    for (QTextBlock block = doc->begin(); block.isValid() && pos < 0; block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat fmt = frag.charFormat();
            if (!fmt.isAnchor())
                continue;
            for (QString n : fmt.anchorNames()) {
                if (n.startsWith(QLatin1Char('#')))
                    n = n.mid(1);
                if (n == anchorName) {
                    pos = frag.position();
                    break;
                }
            }
            if (pos >= 0)
                break;
        }
    }
    if (pos < 0) {
        m_textView->scrollToAnchor(anchorName);
        return;
    }
    QTextCursor c(doc);
    c.setPosition(pos);
    QScrollBar *sb = m_textView->verticalScrollBar();
    if (!sb)
        return;
    ++m_scrollGen;
    const QRect r = m_textView->cursorRect(c);
    sb->setValue(qBound(sb->minimum(), sb->value() + r.top() - 6, sb->maximum()));
}

int BibleView::readingVerse() const
{
    if (!m_textView || !m_textView->document())
        return m_currentVerse;
    QTextDocument *doc = m_textView->document();
    const int yTop = m_textView->viewport()->rect().top();
    bool found = false;
    int bestVerse = 0;
    int bestDist = 0;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat fmt = frag.charFormat();
            if (!fmt.isAnchor())
                continue;
            for (QString n : fmt.anchorNames()) {
                int bb = 0, cc = 0, v = 0;
                if (!parseVerseAnchorName(n, &bb, &cc, &v) || v <= 0)
                    continue;
                QTextCursor c(doc);
                c.setPosition(frag.position());
                const int dist = qAbs(m_textView->cursorRect(c).top() - yTop);
                if (!found || dist < bestDist) {
                    found = true;
                    bestDist = dist;
                    bestVerse = v;
                }
            }
        }
    }
    return (found && bestVerse > 0) ? bestVerse : m_currentVerse;
}

void BibleView::onBookChanged(int index)
{
    if (!m_module || index < 0)
        return;
    const int bookId = m_bookCombo->itemData(index).toInt();
    // Заголовок «Ветхий/Новый Завет» — не выбирать
    if (bookId <= 0) {
        int next = index + 1;
        while (next < m_bookCombo->count() && m_bookCombo->itemData(next).toInt() <= 0)
            ++next;
        if (next < m_bookCombo->count()) {
            m_bookCombo->blockSignals(true);
            m_bookCombo->setCurrentIndex(next);
            m_bookCombo->blockSignals(false);
            index = next;
        } else {
            return;
        }
    }
    m_currentBook = m_bookCombo->itemData(index).toInt();
    fillChapterCombo(m_currentBook, 1);
    m_currentChapter = m_chapterCombo->currentData().toInt();
    m_currentVerse = 1;
    loadChapter();
    refillVerseCombo(1);
    if (!m_blockSettingsSave)
        addHistoryEntry(m_currentBook, m_currentChapter, 1);
    savePanelState(this);
}

void BibleView::onChapterChanged(int chapter)
{
    if (!m_module)
        return;
    m_currentChapter = chapter;
    m_currentVerse = 1;
    loadChapter();
    if (!m_blockSettingsSave)
        addHistoryEntry(m_currentBook, m_currentChapter, 1);
    refillVerseCombo(1);
    savePanelState(this);
}


void BibleView::refillVerseCombo(int selectVerse)
{
    fillVerseCombo(m_currentBook, m_currentChapter, selectVerse);
}

void BibleView::onVerseChanged(int index)
{
    if (index < 0 || !m_verseCombo)
        return;
    const int v = m_verseCombo->itemData(index).toInt();
    if (v < 0)
        return;
    m_currentVerse = v;
    if (!m_blockSettingsSave && v > 0 && m_module && m_currentBook > 0 && m_currentChapter > 0)
        addHistoryEntry(m_currentBook, m_currentChapter, v);
    if (v > 0 && m_module && m_currentBook > 0 && m_currentChapter > 0) {
        QTimer::singleShot(30, this, [this, v]() {
            revealParallelVerse(m_currentBook, m_currentChapter, v);
        });
    }
    savePanelState(this);
}

void BibleView::reloadChapterPreservingScroll()
{
    if (continuousActive()) {
        reloadContinuousPreservingAnchor();
        return;
    }
    const int keepScroll = (m_textView && m_textView->verticalScrollBar())
                               ? m_textView->verticalScrollBar()->value() : 0;
    const double keepRatio = scrollRatio();
    const bool prev = m_blockSettingsSave;
    m_blockSettingsSave = true;
    loadChapter();
    m_blockSettingsSave = prev;
    auto restore = [this, keepScroll, keepRatio]() {
        if (!m_textView || !m_textView->verticalScrollBar())
            return;
        QScrollBar *sb = m_textView->verticalScrollBar();
        int target = keepScroll;
        if (target > sb->maximum())
            target = int(keepRatio * sb->maximum() + 0.5);
        sb->setValue(qBound(sb->minimum(), target, sb->maximum()));
        if (m_showLupa && m_lupaActiveVerse > 0)
            markActiveVerseSoft(m_lupaActiveVerse, m_lupaActiveBook, m_lupaActiveChapter);
    };
    QTimer::singleShot(0, this, restore);
    QTimer::singleShot(40, this, restore);
}

void BibleView::reloadChapterKeepingAnchor(int position, int yOffset)
{
    if (continuousActive()) {
        reloadContinuousPreservingAnchor();
        return;
    }
    const bool prev = m_blockSettingsSave;
    m_blockSettingsSave = true;
    loadChapter();
    m_blockSettingsSave = prev;
    auto restore = [this, position, yOffset]() {
        if (!m_textView || !m_textView->document() || !m_textView->verticalScrollBar())
            return;
        QTextDocument *doc = m_textView->document();
        if (doc->isEmpty())
            return;
        const int pos = qBound(0, position, doc->characterCount() - 1);
        QTextCursor c(doc);
        c.setPosition(pos);
        const QRect r = m_textView->cursorRect(c);
        QScrollBar *sb = m_textView->verticalScrollBar();
        const int target = sb->value() + r.top() - yOffset;
        sb->setValue(qBound(sb->minimum(), target, sb->maximum()));
        if (m_showLupa && m_lupaActiveVerse > 0)
            markActiveVerseSoft(m_lupaActiveVerse, m_lupaActiveBook, m_lupaActiveChapter);
    };
    QTimer::singleShot(0, this, restore);
    QTimer::singleShot(40, this, restore);
}

void BibleView::updateFeatureButtons(bool strong, bool greek, bool paragraphs, bool lupa)
{
    if (m_strongBtn) m_strongBtn->setEnabled(strong);
    if (m_greekBtn) {
        m_greekBtn->setEnabled(greek);
        m_greekBtn->setToolTip(greek
            ? QString::fromUtf8("Σ — греческий (и исходный) текст в подстрочниках: показать / скрыть")
            : QString::fromUtf8("В этом модуле нет греческого подстрочника"));
    }
    if (m_paraBtn) m_paraBtn->setEnabled(paragraphs);
    if (m_lupaBtn) m_lupaBtn->setEnabled(lupa);
    if (m_globeBtn) m_globeBtn->setEnabled(lupa);
}

void BibleView::onToggleStrongNums(bool on)
{
    m_showStrongNums = on;
    if (m_strongBtn && m_strongBtn->isChecked() != on) {
        m_strongBtn->blockSignals(true);
        m_strongBtn->setChecked(on);
        m_strongBtn->blockSignals(false);
    }
    appSettings().setValue(QStringLiteral("ui/showStrongNums"), on);
    appSettings().sync();
    if (m_wordWindow)
        m_wordWindow->setShowStrongNums(on);
    reloadChapterPreservingScroll();
}

void BibleView::onToggleGreekText(bool on)
{
    m_showGreekText = on;
    if (m_greekBtn && m_greekBtn->isChecked() != on) {
        m_greekBtn->blockSignals(true);
        m_greekBtn->setChecked(on);
        m_greekBtn->blockSignals(false);
    }
    appSettings().setValue(QStringLiteral("ui/showGreekText"), on);
    appSettings().sync();
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    reloadChapterPreservingScroll();
}

void BibleView::onToggleParagraphs(bool on)
{
    m_showParagraphs = on;
    if (m_paraBtn && m_paraBtn->isChecked() != on) {
        m_paraBtn->blockSignals(true);
        m_paraBtn->setChecked(on);
        m_paraBtn->blockSignals(false);
    }
    appSettings().setValue(QStringLiteral("ui/showParagraphs"), on);
    appSettings().sync();
    if (on && m_module && !moduleLooksSynodal(m_module)) {
        // режим рассчитан на Синодальный — мягко предупредим в статусе через подсказку окна
    }
    reloadChapterPreservingScroll();
}

void BibleView::onTogglePlaces(bool on)
{
    m_showPlaces = on;
    if (m_globeBtn && m_globeBtn->isChecked() != on) {
        m_globeBtn->blockSignals(true);
        m_globeBtn->setChecked(on);
        m_globeBtn->blockSignals(false);
    }
    appSettings().setValue(QStringLiteral("ui/showPlaces"), on);
    appSettings().sync();
    // Без перезагрузки главы: только подчёркивание у названий мест.
    applyPlacesLinkStyle(on);
}

void BibleView::applyPlacesLinkStyle(bool on)
{
    if (!m_textView || !m_textView->document())
        return;
    QTextDocument *doc = m_textView->document();
    struct Range { int pos; int len; QTextCharFormat fmt; };
    QVector<Range> ranges;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat fmt = frag.charFormat();
            if (!fmt.isAnchor())
                continue;
            const QString href = fmt.anchorHref();
            bool isPlace = href.startsWith(QStringLiteral("place:"), Qt::CaseInsensitive);
            if (!isPlace) {
                for (const QString &n : fmt.anchorNames()) {
                    if (n.startsWith(QStringLiteral("place:"), Qt::CaseInsensitive)) {
                        isPlace = true;
                        break;
                    }
                }
            }
            if (!isPlace)
                continue;
            QTextCharFormat nf = fmt;
            nf.setFontUnderline(on);
            nf.setForeground(QColor(0x2c, 0x18, 0x10));
            ranges.append({frag.position(), frag.length(), nf});
        }
    }
    if (ranges.isEmpty())
        return;
    QTextCursor edit(doc);
    edit.beginEditBlock();
    for (const Range &r : ranges) {
        QTextCursor c(doc);
        c.setPosition(r.pos);
        c.setPosition(r.pos + r.len, QTextCursor::KeepAnchor);
        c.setCharFormat(r.fmt);
    }
    edit.endEditBlock();
    m_textView->viewport()->update();
}

int BibleView::visibleVerseAtTop() const
{
    int b = 0, c = 0, v = 0;
    if (topVisibleVerse(&b, &c, &v) && v > 0)
        return v;
    return m_currentVerse;
}

void BibleView::syncVerseFromScroll()
{
    if (!m_verseCombo || m_verseCombo->count() == 0 || m_blockSettingsSave)
        return;
    if (m_infiniteGuard || m_programmaticScroll)
        return;
    if (!m_module || m_currentBook <= 0 || m_currentChapter <= 0)
        return;
    if (m_verseCombo->view() && m_verseCombo->view()->isVisible())
        return;
    int b = 0, c = 0, v = 0;
    if (!topVisibleVerse(&b, &c, &v) || v <= 0)
        return;
    if (b > 0 && c > 0 && (b != m_currentBook || c != m_currentChapter)) {
        const bool changedChapter = (b != m_currentBook || c != m_currentChapter);
        updateCurrentPlaceFromScroll(b, c, v);
        if (changedChapter && !m_blockSettingsSave)
            if (!m_suppressSyncEmit)
                emit verseChanged(m_currentBook, m_currentChapter, m_currentVerse);
        return;
    }
    if (v == m_currentVerse)
        return;
    const int ix = m_verseCombo->findData(v);
    if (ix < 0)
        return;
    m_currentVerse = v;
    m_verseCombo->blockSignals(true);
    m_verseCombo->setCurrentIndex(ix);
    m_verseCombo->blockSignals(false);
}

void BibleView::onToggleLupa(bool on)
{
    m_showLupa = on;
    if (m_lupaBtn && m_lupaBtn->isChecked() != on) {
        m_lupaBtn->blockSignals(true);
        m_lupaBtn->setChecked(on);
        m_lupaBtn->blockSignals(false);
    }
    appSettings().setValue(QStringLiteral("ui/showLupa"), on);
    appSettings().sync();
    reloadChapterPreservingScroll();
}

void BibleView::showParagraphAnalysis(int book, int chapter, int vFrom, int vTo)
{
    if (!m_module || vFrom <= 0 || vTo < vFrom)
        return;

    // Готовая статья абзаца из установленного модуля синтаксиса
    const QString fromModule = Module::lookupParagraphArticle(m_module, book, chapter, vFrom, vTo);
    if (!fromModule.isEmpty()) {
        showWordInfo(fromModule);
        return;
    }

    QString plain;
    QStringList verseLines;
    for (int v = vFrom; v <= vTo; ++v) {
        QString raw = m_module->getVerseText(book, chapter, v);
        QTextDocument doc;
        doc.setHtml(raw);
        QString p = doc.toPlainText().trimmed();
        // убрать ведущий номер стиха
        static const QRegularExpression reLead(QStringLiteral(R"(^\s*\d+[.:)]\s*)"));
        p.remove(reLead);
        if (p.isEmpty())
            continue;
        verseLines << QStringLiteral("<b>%1</b> %2").arg(v).arg(p.toHtmlEscaped());
        if (!plain.isEmpty())
            plain += QLatin1Char(' ');
        plain += p;
    }
    if (plain.isEmpty()) {
        showWordInfo(QString::fromUtf8("<p>Нет текста для разбора.</p>"));
        return;
    }

    const QStringList keys = extractKeywords(plain, 8);

    // Простая «схема»: деление на предложения
    QStringList sentences;
    {
        QString buf;
        for (const QChar ch : plain) {
            buf += ch;
            if (ch == QChar('.') || ch == QChar('!') || ch == QChar('?')
                || ch == QChar(0x2026)) {
                const QString s = buf.trimmed();
                if (s.size() > 8)
                    sentences << s;
                buf.clear();
            }
        }
        const QString tail = buf.trimmed();
        if (tail.size() > 8)
            sentences << tail;
    }
    if (sentences.isEmpty())
        sentences << plain;

    QString diagram = QString::fromUtf8(
        "<div style='font-family:monospace,Consolas,monospace;line-height:1.45;"
        "color:#3a2410;margin:0 0 0.6em 0;'>");
    const QString spanLabel = (vFrom == vTo)
        ? QStringLiteral("%1:%2").arg(chapter).arg(vFrom)
        : QStringLiteral("%1:%2–%3").arg(chapter).arg(vFrom).arg(vTo);
    diagram += QString::fromUtf8("<div style='font-weight:700;margin-bottom:6px;'>Схема абзаца %1</div>")
                   .arg(spanLabel);
    for (int i = 0; i < sentences.size(); ++i) {
        QString s = sentences.at(i);
        if (s.size() > 140)
            s = s.left(137) + QStringLiteral("…");
        const QString branch = (i + 1 == sentences.size()) ? QString::fromUtf8("└─ ")
                                                            : QString::fromUtf8("├─ ");
        diagram += QStringLiteral("<div>%1%2</div>")
                       .arg(branch, s.toHtmlEscaped());
    }
    diagram += QStringLiteral("</div>");

    QString keyHtml;
    if (!keys.isEmpty()) {
        keyHtml = QString::fromUtf8("<p><b>Ключевые слова:</b> ");
        QStringList styled;
        for (const QString &k : keys)
            styled << QStringLiteral("<span style='background:#f1ddb4;padding:1px 6px;"
                                     "border-radius:3px;margin-right:4px;'>%1</span>")
                          .arg(k.toHtmlEscaped());
        keyHtml += styled.join(QString()) + QStringLiteral("</p>");
    }

    // Краткий «смысл» по шаблону
    QString sense = QString::fromUtf8(
        "<p style='line-height:1.5;'><b>Сжатый смысл (упрощённо):</b> "
        "в %1 этой главы раскрывается мысль, связанная с темами: <i>%2</i>. "
        "Абзац читается как единый смысловой блок: сначала задаётся основа (%3), "
        "далее следует развитие и уточнение. Это черновой разбор по ключевым словам, "
        "без глубокого богословского толкования.</p>")
                        .arg(vFrom == vTo ? QStringLiteral("стихе %1").arg(vFrom)
                                          : QStringLiteral("стихах %1–%2").arg(vFrom).arg(vTo))
                        .arg(keys.isEmpty() ? QString::fromUtf8("основным понятиям текста")
                                            : keys.mid(0, 5).join(QString::fromUtf8(", ")))
                        .arg(sentences.first().left(80).toHtmlEscaped()
                             + (sentences.first().size() > 80 ? QStringLiteral("…") : QString()));

    const QString bookName = m_module->bookNameById(book);
    QString html = QString::fromUtf8(
        "<div style='color:#1a120a;'>"
        "<div style='font-size:1.1em;font-weight:700;color:#6a1b9a;margin-bottom:8px;'>"
        "¶ %1 %2:%3</div>"
        "<div style='margin-bottom:10px;font-size:0.95em;'>%4</div>"
        "%5%6%7"
        "<p style='color:#6a5a40;font-size:0.85em;margin-top:12px;'>"
        "Режим «абзац»: локальный упрощённый разбор (схема + ключевые слова + краткий смысл).</p>"
        "</div>")
                       .arg(bookName.toHtmlEscaped())
                       .arg(chapter)
                       .arg(vFrom == vTo ? QString::number(vFrom)
                                         : QStringLiteral("%1–%2").arg(vFrom).arg(vTo))
                       .arg(verseLines.join(QStringLiteral("<br>")),
                            diagram,
                            keyHtml,
                            sense);

    showWordInfo(html);
}


static QString stripHtmlTags(const QString &html);

// ===== География: открытые данные OpenBible.info / Wikidata =====
// Ресурс resources/bible_places.json собирается скриптом tools/build_places_data.py.
struct PlaceEntry {
    QString name, desc, site, certainty, qid, openbible;
    QStringList alt;
    double lat = 0, lon = 0;
    bool hasCoords = false;
    QSet<int> verses; // canon*1000000 + chapter*1000 + verse
};

struct PlacesDb {
    bool loaded = false;
    QVector<PlaceEntry> places;
    QHash<QString, QVector<int>> formToIds;
};

static int placeVerseKey(int canon, int ch, int v)
{
    return canon * 1000000 + ch * 1000 + v;
}

static PlacesDb &placesDb()
{
    static PlacesDb db;
    if (db.loaded)
        return db;
    db.loaded = true;
    QFile f(QStringLiteral(":/bible_places.json"));
    if (!f.exists()) {
        const QStringList cands = {
            QCoreApplication::applicationDirPath() + QStringLiteral("/resources/bible_places.json"),
            QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/bible_places.json"),
            QStringLiteral("/usr/share/bibleapp/bible_places.json"),
        };
        for (const QString &p : cands) {
            if (QFile::exists(p)) {
                f.setFileName(p);
                break;
            }
        }
    }
    if (!f.open(QIODevice::ReadOnly))
        return db;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return db;
    const QJsonArray arr = doc.object().value(QStringLiteral("places")).toArray();
    db.places.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        const QJsonObject o = val.toObject();
        PlaceEntry e;
        e.name = o.value(QStringLiteral("name")).toString();
        if (e.name.isEmpty())
            continue;
        e.desc = o.value(QStringLiteral("desc")).toString();
        e.site = o.value(QStringLiteral("site")).toString();
        e.certainty = o.value(QStringLiteral("certainty")).toString();
        e.qid = o.value(QStringLiteral("qid")).toString();
        e.openbible = o.value(QStringLiteral("openbible")).toString();
        e.alt = o.value(QStringLiteral("alt")).toVariant().toStringList();
        if (o.contains(QStringLiteral("lat")) && !o.value(QStringLiteral("lat")).isNull()) {
            e.lat = o.value(QStringLiteral("lat")).toDouble();
            e.hasCoords = true;
        }
        if (o.contains(QStringLiteral("lon")) && !o.value(QStringLiteral("lon")).isNull())
            e.lon = o.value(QStringLiteral("lon")).toDouble();
        const QString vs = o.value(QStringLiteral("verses")).toString();
        for (const QString &ref : vs.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QStringList parts = ref.split(QLatin1Char(':'));
            if (parts.size() != 3)
                continue;
            e.verses.insert(placeVerseKey(parts[0].toInt(), parts[1].toInt(), parts[2].toInt()));
        }
        const int idx = db.places.size();
        db.places.append(e);
        for (const QJsonValue &fv : o.value(QStringLiteral("forms")).toArray()) {
            const QString form = fv.toString();
            if (form.isEmpty())
                continue;
            QVector<int> &ids = db.formToIds[form.toLower()];
            if (!ids.contains(idx))
                ids.append(idx);
        }
    }
    return db;
}

// Ищет место из открытой базы по точному названию/альтернативе (для меток на картах).
static int findPlaceIdByName(const QString &nameIn)
{
    PlacesDb &db = placesDb();
    const QString name = nameIn.trimmed();
    if (!db.loaded || db.places.isEmpty() || name.isEmpty())
        return -1;
    for (int i = 0; i < db.places.size(); ++i) {
        const PlaceEntry &e = db.places[i];
        if (e.name.compare(name, Qt::CaseInsensitive) == 0)
            return i;
        for (const QString &a : e.alt) {
            if (a.compare(name, Qt::CaseInsensitive) == 0)
                return i;
        }
    }
    return -1;
}


// Учитывает номер стиха (<div id='vN'>) и стихи из открытых данных,
// поэтому не трогает слова внутри ссылок и не путает имена с людьми.
static QString linkifyPlaces(const QString &html, int canonBook, int chapter)
{
    PlacesDb &db = placesDb();
    if (!db.loaded || db.places.isEmpty() || canonBook <= 0 || chapter <= 0)
        return html;
    static const QRegularExpression reTag(QStringLiteral("<[^>]*>"));
    static const QRegularExpression reTok(
        QString::fromUtf8(R"([А-Яа-яЁёA-Za-z]+(?:-[А-Яа-яЁёA-Za-z]+)*)"),
        QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression reVerseDiv(
        QStringLiteral("<div[^>]*\\bid\\s*=\\s*['\"]v(\\d+)['\"]"),
        QRegularExpression::CaseInsensitiveOption);

    QString out;
    out.reserve(html.size() + html.size() / 8);
    int curVerse = 0;
    bool inAnchor = false;
    int pos = 0;

    auto appendText = [&](const QString &text) {
        if (text.isEmpty())
            return;
        if (inAnchor || curVerse <= 0) {
            out += text;
            return;
        }
        const int vkey = placeVerseKey(canonBook, chapter, curVerse);
        struct Tok {
            QString s;
            int start = 0;
            int end = 0;
        };
        QVector<Tok> toks;
        auto ti = reTok.globalMatch(text);
        while (ti.hasNext()) {
            const auto m = ti.next();
            toks.append({m.captured(0), int(m.capturedStart(0)), int(m.capturedEnd(0))});
        }
        int p = 0;
        for (int i = 0; i < toks.size();) {
            int placeId = -1;
            int used = 0;
            for (int n = 3; n >= 1; --n) {
                if (i + n > toks.size())
                    continue;
                if (n > 1) {
                    bool joined = true;
                    for (int k = 1; k < n; ++k) {
                        if (toks[i + k].start - toks[i + k - 1].end != 1) {
                            joined = false;
                            break;
                        }
                    }
                    if (!joined)
                        continue;
                }
                QString cand = toks[i].s;
                for (int k = 1; k < n; ++k)
                    cand += QLatin1Char(' ') + toks[i + k].s;
                const auto fit = db.formToIds.constFind(cand.toLower());
                if (fit == db.formToIds.constEnd())
                    continue;
                for (int id : fit.value()) {
                    if (db.places[id].verses.contains(vkey)) {
                        placeId = id;
                        used = n;
                        break;
                    }
                }
                // Стих может отсутствовать в открытом списке (например, 2Тим 3:11 для Антиохии).
                // Тогда ссылку даём, только если форма уникальна для одного места,
                // слово с заглавной буквы и достаточно длинное, чтобы не ловить обычные слова.
                if (placeId < 0 && fit.value().size() == 1 && toks[i].s.size() >= 5
                    && toks[i].s.at(0).isUpper()) {
                    placeId = fit.value().first();
                    used = n;
                }
                if (placeId >= 0)
                    break;
            }
            if (placeId < 0) {
                ++i;
                continue;
            }
            const int start = toks[i].start;
            const int end = toks[i + used - 1].end;
            out += text.mid(p, start - p);
            const QString shown = text.mid(start, end - start);
            const QString tip = QString::fromUtf8("Место: %1").arg(db.places[placeId].name);
            out += QStringLiteral(
                       "<a href='place:%1' style='color:#2c1810;text-decoration:underline;' title='%2'>%3</a>")
                       .arg(placeId)
                       .arg(tip.toHtmlEscaped(), shown);
            p = end;
            i += used;
        }
        out += text.mid(p);
    };

    auto it = reTag.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        const int tagStart = int(m.capturedStart(0));
        appendText(html.mid(pos, tagStart - pos));
        const QString tag = m.captured(0);
        out += tag;
        const auto vm = reVerseDiv.match(tag);
        if (vm.hasMatch()) {
            curVerse = vm.captured(1).toInt();
        }
        const QString low = tag.toLower();
        const bool wasAnchor = inAnchor;
        if (low.startsWith(QLatin1String("<a ")) || low.startsWith(QLatin1String("<a>")))
            inAnchor = true;
        else if (low.startsWith(QLatin1String("</a")))
            inAnchor = false;
        pos = int(m.capturedEnd(0));
    }
    appendText(html.mid(pos));
    return out;
}

bool BibleView::continuousActive() const
{
    return m_module && m_module->isValid();
}

BibleView::ChapterRender BibleView::renderChapter(int book, int chapter, const QString &query) const
{
    ChapterRender r;
    if (!m_module || book <= 0 || chapter < 0)
        return r;
    const QString type = m_module->type().toLower();
    const bool isDictionary = type.contains(QLatin1String("dict"))
                              || type.contains(QString::fromUtf8("слов"))
                              || type.contains(QLatin1String("concord"));
    r.isDictionary = isDictionary;
    int limit = isDictionary ? 100 : -1;

    QString html = m_module->getChapterText(book, chapter, query, limit, m_showLupa,
                                            m_searchWholeWord, m_searchAllForms);
    r.rawHasStrong = !isDictionary && !html.isEmpty()
        && (html.contains(QLatin1String("w:/?s=")) || html.contains(QLatin1String("strong.local"))
            || html.contains(QLatin1String("<S>"), Qt::CaseInsensitive));
    r.interlinearHtml = !isDictionary && !html.isEmpty()
        && (html.contains(QLatin1String("il-greek")) || html.contains(QLatin1String("w://word")));
    r.synodalLike = m_module->isBibleText() && moduleLooksSynodal(m_module);
    const QVector<QPair<int, int>> paraRanges = r.synodalLike
        ? paragraphRangesFor(m_module, book, chapter)
        : QVector<QPair<int, int>>();
    if (!isDictionary && !html.isEmpty()) {
        html = linkifyBibleRefs(html);
        html = linkifyOrigLangWords(html);
        if (m_showStrongNums) {
            if (!r.interlinearHtml)
                html = linkifyStrongNums(html);
        } else {
            html = stripStrongNums(html);
        }
        if (!m_showGreekText)
            html = stripGreekInterlinear(html);
        if (m_showParagraphs && r.synodalLike && !paraRanges.isEmpty())
            html = wrapSynodalParagraphs(html, book, chapter, paraRanges);
    }
    r.hasParagraphs = r.synodalLike && !paraRanges.isEmpty();
    // Ссылки MyBible B:книга глава:стих → кликабельный mbible:
    {
        static const QRegularExpression re1(
            QStringLiteral("href\\s*=\\s*['\"]B:(\\d+)\\s+(\\d+):(\\d+)['\"]"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression re2(
            QStringLiteral("href\\s*=\\s*['\"]B:(\\d+):(\\d+):(\\d+)['\"]"),
            QRegularExpression::CaseInsensitiveOption);
        html.replace(re1, QStringLiteral("href=\"mbible:\\1/\\2/\\3\""));
        html.replace(re2, QStringLiteral("href=\"mbible:\\1/\\2/\\3\""));
    }
    if (r.synodalLike && !html.isEmpty()) {
        const int canonBook = m_module->canonicalBookNumber(book);
        html = linkifyPlaces(html, canonBook, chapter);
    }
    r.hasText = !html.isEmpty();
    r.html = rewriteChapterAnchors(html, book, chapter);

    QString bookTitle;
    if (m_bookCombo) {
        for (int i = 0; i < m_bookCombo->count(); ++i) {
            if (m_bookCombo->itemData(i).toInt() == book) {
                const QString full = m_bookCombo->itemData(i, Qt::UserRole + 1).toString();
                if (!full.isEmpty())
                    bookTitle = full;
                break;
            }
        }
    }
    if (bookTitle.isEmpty())
        bookTitle = m_module->bookNameById(book);
    if (bookTitle.isEmpty())
        bookTitle = QString::number(book);
    r.bookTitle = bookTitle;
    return r;
}

QString BibleView::chapterSectionHtml(int book, int chapter, const ChapterRender &r) const
{
    const QString chapterTitle = (chapter == 0) ? QString::fromUtf8("Введение")
                                                : QString::number(chapter);
    const QString headerText = r.isDictionary
        ? r.bookTitle.toHtmlEscaped()
        : QString::fromUtf8("%1 %2").arg(r.bookTitle.toHtmlEscaped(), chapterTitle);
    const QString startAnchor = chapterStartAnchorName(book, chapter);
    QString header = QString(
        "<div style='margin:1.2em 0 0.55em 0;'>"
        "<a name='%1'></a>"
        "<div style='font-weight:700; font-size:1.4em; color:#2c1810; margin:0 0 0.4em 0;'>%2</div>"
        "</div>").arg(startAnchor, headerText);

    QString centerHtml;
    if (!r.isDictionary && chapter > 0) {
        const QString chWord = m_module ? m_module->chapterLabel(book)
                                        : QString::fromUtf8("Глава");
        const QString chText = QStringLiteral("%1 %2").arg(chWord).arg(chapter);
        centerHtml = QStringLiteral(
            "<a class='chnav' href='chnav:prev' style='color:#8a5a2b;text-decoration:none;"
            "font-weight:700;font-size:1.1em;padding:0 10px;'>◀</a>"
            "<span style='color:#8a7a68;font-size:0.95em;'>%1</span>"
            "<a class='chnav' href='chnav:next' style='color:#8a5a2b;text-decoration:none;"
            "font-weight:700;font-size:1.1em;padding:0 10px;'>▶</a>")
            .arg(chText.toHtmlEscaped());
    } else {
        centerHtml = QStringLiteral(
            "<span style='color:#8a7a68;font-size:0.95em;'>%1</span>")
            .arg(headerText);
    }
    // Подвал главы больше не показываем: глава и так подписана в заголовке.
    // Оставляем только скрытый якорь — он ограничивает заливку лупы.
    const QString footerAnchor = chapterFooterAnchorName(book, chapter);
    const QString footer = QStringLiteral("<a name='%1'></a>").arg(footerAnchor);
    Q_UNUSED(centerHtml);

    QString body = r.hasText
        ? r.html
        : QString::fromUtf8("<p style='color:#666'>Нет текста для %1, глава %2.</p>")
              .arg(r.bookTitle.toHtmlEscaped()).arg(chapter);
    return ensureDarkAnchorColors(header + body + footer);
}

bool BibleView::nextChapterRef(int book, int chapter, int *outBook, int *outChapter) const
{
    if (!m_module || !outBook || !outChapter)
        return false;
    const QVector<int> chapters = m_module->chapterNumbers(book);
    const int idx = chapters.indexOf(chapter);
    if (idx >= 0 && idx + 1 < chapters.size()) {
        *outBook = book;
        *outChapter = chapters.at(idx + 1);
        return true;
    }
    QVector<int> books;
    if (m_bookCombo) {
        for (int i = 0; i < m_bookCombo->count(); ++i) {
            const int b = m_bookCombo->itemData(i).toInt();
            if (b > 0)
                books.append(b);
        }
    }
    if (books.isEmpty())
        for (const auto &bi : m_module->books())
            books.append(bi.id);
    const int bi = books.indexOf(book);
    for (int j = bi + 1; j >= 0 && j < books.size(); ++j) {
        const QVector<int> nchs = m_module->chapterNumbers(books.at(j));
        *outBook = books.at(j);
        *outChapter = nchs.isEmpty() ? 1 : nchs.first();
        return true;
    }
    return false;
}

bool BibleView::prevChapterRef(int book, int chapter, int *outBook, int *outChapter) const
{
    if (!m_module || !outBook || !outChapter)
        return false;
    const QVector<int> chapters = m_module->chapterNumbers(book);
    const int idx = chapters.indexOf(chapter);
    if (idx > 0) {
        *outBook = book;
        *outChapter = chapters.at(idx - 1);
        return true;
    }
    QVector<int> books;
    if (m_bookCombo) {
        for (int i = 0; i < m_bookCombo->count(); ++i) {
            const int b = m_bookCombo->itemData(i).toInt();
            if (b > 0)
                books.append(b);
        }
    }
    if (books.isEmpty())
        for (const auto &bi : m_module->books())
            books.append(bi.id);
    const int bi = books.indexOf(book);
    for (int j = bi - 1; j >= 0 && j < books.size(); --j) {
        const QVector<int> pchs = m_module->chapterNumbers(books.at(j));
        *outBook = books.at(j);
        *outChapter = pchs.isEmpty() ? 1 : pchs.last();
        return true;
    }
    return false;
}

void BibleView::invalidateAnchorCache()
{
    m_anchorCacheValid = false;
    m_anchorCache.clear();
    m_positionAnchorsValid = false;
    m_positionAnchors.clear();
}

int BibleView::findAnchorPosition(const QString &anchorName) const
{
    if (!m_textView || !m_textView->document() || anchorName.isEmpty())
        return -1;
    QTextDocument *doc = m_textView->document();
    if (!m_anchorCacheValid) {
        m_anchorCache.clear();
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const QTextFragment frag = it.fragment();
                if (!frag.isValid())
                    continue;
                const QTextCharFormat fmt = frag.charFormat();
                if (!fmt.isAnchor())
                    continue;
                for (QString n : fmt.anchorNames()) {
                    if (n.startsWith(QLatin1Char('#')))
                        n = n.mid(1);
                    if (!n.isEmpty() && !m_anchorCache.contains(n))
                        m_anchorCache.insert(n, frag.position());
                }
            }
        }
        m_anchorCacheValid = true;
    }
    return m_anchorCache.value(anchorName, -1);
}

void BibleView::stopScrollAnimations()
{
    if (!m_textView)
        return;
    QScrollBar *sb = m_textView->verticalScrollBar();
    if (!sb)
        return;
    const auto anims = m_textView->findChildren<QPropertyAnimation *>();
    for (QPropertyAnimation *a : anims) {
        if (a->targetObject() == sb && a->state() == QAbstractAnimation::Running)
            a->stop();
    }
}

bool BibleView::scrollAnchorToTop(const QString &anchorName, int yOffset)
{
    if (!m_textView || !m_textView->document())
        return false;
    stopScrollAnimations();
    const int pos = findAnchorPosition(anchorName);
    if (pos < 0) {
        m_textView->scrollToAnchor(anchorName);
        return false;
    }
    QScrollBar *sb = m_textView->verticalScrollBar();
    if (!sb)
        return false;
    // Ставим якорь точно по его текущей позиции в документе и доводим
    // за несколько шагов: при ленивой раскладке высота до якоря может
    // уточняться после прокрутки.
    for (int iter = 0; iter < 4; ++iter) {
        QTextCursor c(m_textView->document());
        c.setPosition(pos);
        const int y = m_textView->cursorRect(c).top();
        const int delta = y - yOffset;
        if (qAbs(delta) <= 1)
            break;
        const int nv = qBound(sb->minimum(), sb->value() + delta, sb->maximum());
        if (nv == sb->value())
            break;
        sb->setValue(nv);
    }
    return true;
}

void BibleView::restoreAnchorAsync(const QString &anchorName, int yOffset)
{
    if (anchorName.isEmpty() || !m_textView)
        return;
    // Любая новая прокрутка (ручная или синхронная) и новое восстановление
    // отменяют прежние отложенные таймеры: они не должны откатывать окно назад.
    const int gen = ++m_scrollGen;
    auto restore = [this, anchorName, yOffset, gen]() {
        if (!m_textView || m_scrollGen != gen)
            return;
        m_programmaticScroll = true;
        scrollAnchorToTop(anchorName, yOffset);
        m_programmaticScroll = false;
    };
    m_programmaticScroll = true;
    scrollAnchorToTop(anchorName, yOffset);
    m_programmaticScroll = false;
    QTimer::singleShot(0, this, restore);
    QTimer::singleShot(40, this, restore);
}

void BibleView::scrollToVerseAnchor(int book, int chapter, int verse)
{
    if (verse <= 0)
        return;
    scrollAnchorToTop(verseAnchorName(book, chapter, verse), 6);
}

bool BibleView::topVisibleVerse(int *book, int *chapter, int *verse) const
{
    if (!m_textView || !m_textView->document())
        return false;
    auto verseInBlock = [](const QTextBlock &block, int *b, int *c, int *v) -> bool {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat fmt = frag.charFormat();
            if (!fmt.isAnchor())
                continue;
            for (QString n : fmt.anchorNames()) {
                int bb = 0, cc = 0, vv = 0;
                if (parseVerseAnchorName(n, &bb, &cc, &vv) && vv > 0) {
                    if (b) *b = bb;
                    if (c) *c = cc;
                    if (v) *v = vv;
                    return true;
                }
            }
        }
        return false;
    };
    const QTextBlock start = m_textView->cursorForPosition(QPoint(2, 2)).block();
    if (!start.isValid())
        return false;
    for (QTextBlock cur = start; cur.isValid(); cur = cur.next()) {
        if (verseInBlock(cur, book, chapter, verse))
            return true;
    }
    for (QTextBlock cur = start.previous(); cur.isValid(); cur = cur.previous()) {
        if (verseInBlock(cur, book, chapter, verse))
            return true;
    }
    // В словарях/справочниках якорей стихов нет — определяем главу/раздел
    // по ближайшему заголовку главы выше видимой области.
    QTextDocument *doc = m_textView->document();
    const int topPos = start.position();
    int bestPos = -1;
    int bestBook = 0, bestChapter = 0;
    int firstBook = 0, firstChapter = 0;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat fmt = frag.charFormat();
            if (!fmt.isAnchor())
                continue;
            for (QString n : fmt.anchorNames()) {
                int bb = 0, cc = 0;
                if (!parseChapterAnchorName(n, &bb, &cc))
                    continue;
                if (firstBook == 0) {
                    firstBook = bb;
                    firstChapter = cc;
                }
                if (block.position() <= topPos) {
                    bestPos = block.position();
                    bestBook = bb;
                    bestChapter = cc;
                }
            }
        }
    }
    if (bestBook > 0) {
        if (book) *book = bestBook;
        if (chapter) *chapter = bestChapter;
        if (verse) *verse = 1;
        return true;
    }
    if (firstBook > 0) {
        if (book) *book = firstBook;
        if (chapter) *chapter = firstChapter;
        if (verse) *verse = 1;
        return true;
    }
    return false;
}

void BibleView::updateCurrentPlaceFromScroll(int book, int chapter, int verse, bool record)
{
    if (!m_module || book <= 0 || chapter < 0 || verse <= 0)
        return;
    if (book == m_currentBook && chapter == m_currentChapter) {
        if (verse == m_currentVerse)
            return;
        m_currentVerse = verse;
        if (m_verseCombo) {
            const int ix = m_verseCombo->findData(verse);
            if (ix >= 0) {
                m_verseCombo->blockSignals(true);
                m_verseCombo->setCurrentIndex(ix);
                m_verseCombo->blockSignals(false);
            }
        }
        return;
    }
    const bool changedChapter = (book != m_currentBook || chapter != m_currentChapter);
    m_currentBook = book;
    m_currentChapter = chapter;
    if (m_bookCombo) {
        for (int i = 0; i < m_bookCombo->count(); ++i) {
            if (m_bookCombo->itemData(i).toInt() == book) {
                m_bookCombo->blockSignals(true);
                m_bookCombo->setCurrentIndex(i);
                m_bookCombo->blockSignals(false);
                break;
            }
        }
    }
    fillChapterCombo(book, chapter);
    m_currentChapter = chapter;
    fillVerseCombo(book, chapter, verse);
    if (record && changedChapter && !m_blockSettingsSave) {
        addHistoryEntry(book, chapter, verse);
        savePanelState(this);
    }
}

void BibleView::rebuildLoadedChapters()
{
    if (!m_module || !m_textView)
        return;
    invalidateAnchorCache();
    m_lastScrollValue = -1;
    ++m_scrollGen; // отменяем отложенные восстановления от старого документа
    if (m_loadedChapters.isEmpty()) {
        int pb = 0, pc = 0, nb = 0, nc = 0;
        if (prevChapterRef(m_currentBook, m_currentChapter, &pb, &pc))
            m_loadedChapters.append(qMakePair(pb, pc));
        m_loadedChapters.append(qMakePair(m_currentBook, m_currentChapter));
        if (nextChapterRef(m_currentBook, m_currentChapter, &nb, &nc))
            m_loadedChapters.append(qMakePair(nb, nc));
    }
    QString docHtml;
    ChapterRender currentRender;
    bool haveCurrent = false;
    for (const auto &ref : m_loadedChapters) {
        const int b = ref.first;
        const int c = ref.second;
        const bool isCurrent = (b == m_currentBook && c == m_currentChapter);
        const QString query = isCurrent ? m_lastSearchQuery : QString();
        const ChapterRender r = renderChapter(b, c, query);
        if (isCurrent) {
            currentRender = r;
            haveCurrent = true;
        }
        docHtml += chapterSectionHtml(b, c, r);
    }
    if (haveCurrent)
        updateFeatureButtons(currentRender.rawHasStrong, currentRender.interlinearHtml,
                             currentRender.hasParagraphs, currentRender.synodalLike);
    m_infiniteGuard = true;
    setBrowserHtml(m_textView, docHtml);
    m_infiniteGuard = false;
    applyPlacesLinkStyle(m_showPlaces);
}

void BibleView::loadContinuousAround(int book, int chapter, bool restoreStart)
{
    m_loadedChapters.clear();
    int pb = 0, pc = 0, nb = 0, nc = 0;
    if (prevChapterRef(book, chapter, &pb, &pc))
        m_loadedChapters.append(qMakePair(pb, pc));
    m_loadedChapters.append(qMakePair(book, chapter));
    if (nextChapterRef(book, chapter, &nb, &nc))
        m_loadedChapters.append(qMakePair(nb, nc));
    rebuildLoadedChapters();
    if (restoreStart)
        restoreAnchorAsync(chapterStartAnchorName(book, chapter), 0);
}

bool BibleView::topPlace(int *book, int *chapter, int *verse, int *offsetPx) const
{
    if (!m_textView || !m_textView->document())
        return false;
    QTextDocument *doc = m_textView->document();
    // Опорный якорь — первый якорь стиха, видимый у верхнего края окна.
    // Если строка стиха перенеслась и его начало ушло за экран, берём
    // следующий видимый стих: иначе окна с разной вёрсткой расходятся
    // на высоту абзаца.
    const QTextBlock startBlock = m_textView->cursorForPosition(QPoint(2, 2)).block();
    if (startBlock.isValid()) {
        int prevB = 0, prevC = 0, prevV = 0, prevY = 0;
        const int viewH = (m_textView->viewport() && m_textView->viewport()->height() > 0)
                              ? m_textView->viewport()->height() : 600;
        const int nearLimit = qMax(120, viewH / 2);
        for (QTextBlock blk = startBlock; blk.isValid(); blk = blk.next()) {
            for (auto it = blk.begin(); !it.atEnd(); ++it) {
                const QTextFragment frag = it.fragment();
                if (!frag.isValid())
                    continue;
                const QTextCharFormat fmt = frag.charFormat();
                if (!fmt.isAnchor())
                    continue;
                for (QString n : fmt.anchorNames()) {
                    int bb = 0, cc = 0, vv = 0;
                    if (!parseVerseAnchorName(n, &bb, &cc, &vv) || bb <= 0 || cc <= 0 || vv <= 0)
                        continue;
                    QTextCursor c(doc);
                    c.setPosition(frag.position());
                    const int y = m_textView->cursorRect(c).top();
                    if (y < -1) {
                        // Якорь выше окна — запоминаем как кандидата.
                        prevB = bb; prevC = cc; prevV = vv; prevY = y;
                        continue;
                    }
                    // У комментариев и сносок якорей в видимой области может
                    // не быть вовсе. Тогда не улетаем к стиху далеко внизу,
                    // а держимся за ближайший стих выше экрана.
                    if (prevB > 0 && y > nearLimit) {
                        if (book) *book = prevB;
                        if (chapter) *chapter = prevC;
                        if (verse) *verse = prevV;
                        if (offsetPx) *offsetPx = prevY;
                        return true;
                    }
                    if (book) *book = bb;
                    if (chapter) *chapter = cc;
                    if (verse) *verse = vv;
                    if (offsetPx) *offsetPx = y;
                    return true;
                }
            }
        }
        if (prevB > 0) {
            if (book) *book = prevB;
            if (chapter) *chapter = prevC;
            if (verse) *verse = prevV;
            if (offsetPx) *offsetPx = prevY;
            return true;
        }
    }
    // Запасной путь: словари и справочники без якорей стихов.
    int b = 0, c = 0, v = 0;
    if (!topVisibleVerse(&b, &c, &v) || b <= 0 || c < 0 || v <= 0)
        return false;
    int pos = findAnchorPosition(verseAnchorName(b, c, v));
    if (pos < 0)
        pos = findAnchorPosition(chapterStartAnchorName(b, c));
    if (pos < 0)
        return false;
    QTextCursor cur(doc);
    cur.setPosition(pos);
    const int y = m_textView->cursorRect(cur).top();
    if (book) *book = b;
    if (chapter) *chapter = c;
    if (verse) *verse = v;
    if (offsetPx) *offsetPx = y;
    return true;
}

bool BibleView::scrollToPlace(int book, int chapter, int verse, int offsetPx)
{
    if (!m_module || !m_module->isValid() || !m_textView || book <= 0 || chapter < 0)
        return false;
    QString anchor;
    bool loaded = false;
    for (const auto &ref : m_loadedChapters) {
        if (ref.first == book && ref.second == chapter) {
            loaded = true;
            break;
        }
    }
    // Ближайший якорь стиха в главе: в разных переводах нумерация
    // может отличаться, а у сносок и комментариев якоря бывают не в каждом
    // стихе. Берём ближайший существующий якорь, предпочитая предыдущий.
    auto findVerseAnchor = [this, book, chapter](int v) -> QString {
        if (v > 0) {
            const QString exact = verseAnchorName(book, chapter, v);
            if (findAnchorPosition(exact) >= 0)
                return exact;
            for (int d = 1; d <= 80; ++d) {
                if (v - d >= 1) {
                    const QString a = verseAnchorName(book, chapter, v - d);
                    if (findAnchorPosition(a) >= 0)
                        return a;
                }
                const QString b = verseAnchorName(book, chapter, v + d);
                if (findAnchorPosition(b) >= 0)
                    return b;
            }
        }
        const QString start = chapterStartAnchorName(book, chapter);
        if (findAnchorPosition(start) >= 0)
            return start;
        return QString();
    };
    if (loaded)
        anchor = findVerseAnchor(verse);
    // Запоминаем стих, к которому реально привязались (может отличаться
    // от запрошенного, если в этом переводе такого стиха нет).
    int usedVerse = verse;
    {
        int bb = 0, cc = 0, vv = 0;
        if (parseVerseAnchorName(anchor, &bb, &cc, &vv) && vv > 0)
            usedVerse = vv;
    }
    if (anchor.isEmpty()) {
        // Нужного места нет в загруженном окне — собираем окно вокруг него.
        m_currentBook = book;
        m_currentChapter = chapter;
        if (m_bookCombo) {
            for (int i = 0; i < m_bookCombo->count(); ++i) {
                if (m_bookCombo->itemData(i).toInt() == book) {
                    m_bookCombo->blockSignals(true);
                    m_bookCombo->setCurrentIndex(i);
                    m_bookCombo->blockSignals(false);
                    break;
                }
            }
        }
        fillChapterCombo(book, chapter);
        m_currentChapter = chapter;
        m_currentVerse = verse > 0 ? verse : 1;
        fillVerseCombo(book, chapter, m_currentVerse);
        loadContinuousAround(book, chapter, false);
        anchor = findVerseAnchor(verse);
        if (anchor.isEmpty())
            return false;
        restoreAnchorAsync(anchor, offsetPx);
    } else {
        // Окно уже загружено — двигаем без перестройки документа.
        // Отменяем возможные отложенные восстановления якоря, иначе они
        // вернут окно назад после синхронной прокрутки.
        ++m_scrollGen;
        m_programmaticScroll = true;
        scrollAnchorToTop(anchor, offsetPx);
        m_programmaticScroll = false;
    }
    updateCurrentPlaceFromScroll(book, chapter, usedVerse > 0 ? usedVerse : 1, false);
    return true;
}

void BibleView::ensurePositionAnchors() const
{
    if (m_positionAnchorsValid)
        return;
    m_positionAnchors.clear();
    m_positionAnchorsValid = true;
    if (!m_textView || !m_textView->document())
        return;
    QTextDocument *doc = m_textView->document();
    // Документ обходим в порядке текста — позиции идут по возрастанию.
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat fmt = frag.charFormat();
            if (!fmt.isAnchor())
                continue;
            for (QString n : fmt.anchorNames()) {
                if (n.startsWith(QLatin1Char('#')))
                    n = n.mid(1);
                PositionAnchor pa;
                pa.pos = frag.position();
                if (parseVerseAnchorName(n, &pa.book, &pa.chapter, &pa.verse)) {
                    if (pa.book > 0 && pa.chapter > 0 && pa.verse > 0) {
                        pa.chapterStart = false;
                        m_positionAnchors.append(pa);
                        break;
                    }
                } else if (parseChapterAnchorName(n, &pa.book, &pa.chapter)) {
                    if (pa.book > 0 && pa.chapter > 0) {
                        pa.verse = 0;
                        pa.chapterStart = true;
                        m_positionAnchors.append(pa);
                        break;
                    }
                }
            }
        }
    }
}

int BibleView::docYForPosition(int pos) const
{
    if (!m_textView || !m_textView->document() || pos < 0)
        return 0;
    QTextDocument *doc = m_textView->document();
    QTextCursor c(doc);
    c.setPosition(qMin(pos, doc->characterCount() - 1));
    const int vy = m_textView->cursorRect(c).top();
    QScrollBar *sb = m_textView->verticalScrollBar();
    return vy + (sb ? sb->value() : 0);
}

QString BibleView::anchorNameForPosition(const PositionAnchor &a) const
{
    if (a.chapterStart)
        return chapterStartAnchorName(a.book, a.chapter);
    return verseAnchorName(a.book, a.chapter, a.verse);
}

QString BibleView::findVerseAnchorFor(int book, int chapter, int verse) const
{
    if (verse > 0) {
        const QString exact = verseAnchorName(book, chapter, verse);
        if (findAnchorPosition(exact) >= 0)
            return exact;
        for (int d = 1; d <= 80; ++d) {
            if (verse - d >= 1) {
                const QString a = verseAnchorName(book, chapter, verse - d);
                if (findAnchorPosition(a) >= 0)
                    return a;
            }
            const QString b = verseAnchorName(book, chapter, verse + d);
            if (findAnchorPosition(b) >= 0)
                return b;
        }
    }
    const QString start = chapterStartAnchorName(book, chapter);
    if (findAnchorPosition(start) >= 0)
        return start;
    return QString();
}

bool BibleView::topPlaceFraction(int *book, int *chapter, int *verse, double *frac) const
{
    if (!m_textView || !m_textView->document())
        return false;
    QScrollBar *sb = m_textView->verticalScrollBar();
    if (!sb)
        return false;
    ensurePositionAnchors();
    if (m_positionAnchors.isEmpty())
        return false;
    const int topDocY = sb->value();
    // Ищем последний якорь, который начинается не ниже верхней границы окна.
    int lo = 0, hi = int(m_positionAnchors.size()) - 1, best = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const int y = docYForPosition(m_positionAnchors[mid].pos);
        if (y <= topDocY + 1) {
            best = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    int idx = best;
    double f = 0.0;
    if (idx < 0) {
        // Верх выше первого якоря (заголовок/поле) — берём первый якорь.
        idx = 0;
    } else {
        const int yA = docYForPosition(m_positionAnchors[idx].pos);
        int yNext = -1;
        if (idx + 1 < m_positionAnchors.size())
            yNext = docYForPosition(m_positionAnchors[idx + 1].pos);
        else
            yNext = docYForPosition(m_textView->document()->characterCount() - 1);
        if (yNext > yA)
            f = double(topDocY - yA) / double(yNext - yA);
        f = qBound(0.0, f, 1.0);
    }
    const PositionAnchor &a = m_positionAnchors[idx];
    if (book) *book = a.book;
    if (chapter) *chapter = a.chapter;
    if (verse) *verse = a.chapterStart ? 0 : a.verse;
    if (frac) *frac = f;
    return true;
}

bool BibleView::scrollToPlaceFraction(int book, int chapter, int verse, double frac)
{
    if (!m_module || !m_module->isValid() || !m_textView || !m_textView->document()
        || book <= 0 || chapter <= 0)
        return false;
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;

    bool loaded = false;
    for (const auto &ref : m_loadedChapters) {
        if (ref.first == book && ref.second == chapter) {
            loaded = true;
            break;
        }
    }
    QString anchor;
    if (loaded) {
        if (verse <= 0) {
            const QString start = chapterStartAnchorName(book, chapter);
            if (findAnchorPosition(start) >= 0)
                anchor = start;
        } else {
            anchor = findVerseAnchorFor(book, chapter, verse);
        }
    }
    if (anchor.isEmpty()) {
        // Нужного места нет в загруженном окне — собираем окно вокруг него.
        m_currentBook = book;
        m_currentChapter = chapter;
        if (m_bookCombo) {
            for (int i = 0; i < m_bookCombo->count(); ++i) {
                if (m_bookCombo->itemData(i).toInt() == book) {
                    m_bookCombo->blockSignals(true);
                    m_bookCombo->setCurrentIndex(i);
                    m_bookCombo->blockSignals(false);
                    break;
                }
            }
        }
        fillChapterCombo(book, chapter);
        m_currentChapter = chapter;
        m_currentVerse = verse > 0 ? verse : 1;
        fillVerseCombo(book, chapter, m_currentVerse);
        loadContinuousAround(book, chapter, false);
        if (verse <= 0) {
            const QString start = chapterStartAnchorName(book, chapter);
            if (findAnchorPosition(start) >= 0)
                anchor = start;
        } else {
            anchor = findVerseAnchorFor(book, chapter, verse);
        }
        if (anchor.isEmpty())
            return false;
        ensurePositionAnchors();
        int yA = -1, yNext = -1;
        for (int i = 0; i < m_positionAnchors.size(); ++i) {
            if (anchorNameForPosition(m_positionAnchors[i]) == anchor) {
                yA = docYForPosition(m_positionAnchors[i].pos);
                if (i + 1 < m_positionAnchors.size())
                    yNext = docYForPosition(m_positionAnchors[i + 1].pos);
                else
                    yNext = docYForPosition(m_textView->document()->characterCount() - 1);
                break;
            }
        }
        int off = 0;
        if (yA >= 0 && yNext > yA)
            off = -int(frac * double(yNext - yA) + 0.5);
        restoreAnchorAsync(anchor, off);
        updateCurrentPlaceFromScroll(book, chapter, verse > 0 ? verse : 1, false);
        return true;
    }

    // Документ уже загружен — двигаем без перестройки.
    ensurePositionAnchors();
    int yA = -1, yNext = -1;
    for (int i = 0; i < m_positionAnchors.size(); ++i) {
        if (anchorNameForPosition(m_positionAnchors[i]) == anchor) {
            yA = docYForPosition(m_positionAnchors[i].pos);
            if (i + 1 < m_positionAnchors.size())
                yNext = docYForPosition(m_positionAnchors[i + 1].pos);
            else
                yNext = docYForPosition(m_textView->document()->characterCount() - 1);
            break;
        }
    }
    int off = 0;
    if (yA >= 0 && yNext > yA)
        off = -int(frac * double(yNext - yA) + 0.5);
    ++m_scrollGen;
    m_programmaticScroll = true;
    scrollAnchorToTop(anchor, off);
    m_programmaticScroll = false;
    updateCurrentPlaceFromScroll(book, chapter, verse > 0 ? verse : 1, false);
    return true;
}

QVector<QPair<int, int>> BibleView::chapterAnchorDocY(int book, int chapter) const
{
    QVector<QPair<int, int>> out;
    if (!m_textView || !m_textView->document() || book <= 0 || chapter <= 0)
        return out;
    ensurePositionAnchors();
    for (const PositionAnchor &a : m_positionAnchors) {
        if (a.book != book || a.chapter != chapter)
            continue;
        const int v = a.chapterStart ? 0 : a.verse;
        out.append(qMakePair(v, docYForPosition(a.pos)));
    }
    return out;
}

int BibleView::currentTopDocY() const
{
    if (!m_textView)
        return 0;
    QScrollBar *sb = m_textView->verticalScrollBar();
    return sb ? sb->value() : 0;
}

bool BibleView::scrollBetweenAnchors(int book, int chapter, int verseA, int verseB, double frac)
{
    if (!m_module || !m_module->isValid() || !m_textView || !m_textView->document()
        || book <= 0 || chapter <= 0)
        return false;
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;
    bool loaded = false;
    for (const auto &ref : m_loadedChapters) {
        if (ref.first == book && ref.second == chapter) {
            loaded = true;
            break;
        }
    }
    if (!loaded) {
        m_currentBook = book;
        m_currentChapter = chapter;
        if (m_bookCombo) {
            for (int i = 0; i < m_bookCombo->count(); ++i) {
                if (m_bookCombo->itemData(i).toInt() == book) {
                    m_bookCombo->blockSignals(true);
                    m_bookCombo->setCurrentIndex(i);
                    m_bookCombo->blockSignals(false);
                    break;
                }
            }
        }
        fillChapterCombo(book, chapter);
        m_currentChapter = chapter;
        m_currentVerse = verseA > 0 ? verseA : 1;
        fillVerseCombo(book, chapter, m_currentVerse);
        loadContinuousAround(book, chapter, false);
    }
    auto nameFor = [book, chapter](int v) -> QString {
        if (v <= 0)
            return chapterStartAnchorName(book, chapter);
        return verseAnchorName(book, chapter, v);
    };
    const QString aName = nameFor(verseA);
    const int aPos = findAnchorPosition(aName);
    if (aPos < 0)
        return false;
    const int yA = docYForPosition(aPos);
    int height = 0;
    if (verseB != verseA) {
        const int bPos = findAnchorPosition(nameFor(verseB));
        if (bPos >= 0) {
            const int yB = docYForPosition(bPos);
            if (yB > yA)
                height = yB - yA;
        }
    }
    const int off = -int(frac * double(height) + 0.5);
    ++m_scrollGen;
    m_programmaticScroll = true;
    scrollAnchorToTop(aName, off);
    m_programmaticScroll = false;
    // Комбо — на фактически видимый сверху стих.
    int topV = verseA;
    const int topY = currentTopDocY();
    const auto anchors = chapterAnchorDocY(book, chapter);
    for (const auto &p : anchors) {
        if (p.second <= topY + 1) {
            if (p.first > 0)
                topV = p.first;
        } else {
            break;
        }
    }
    updateCurrentPlaceFromScroll(book, chapter, topV > 0 ? topV : 1, false);
    return true;
}

void BibleView::restoreInitialPlace()
{
    if (!m_textView || m_currentBook <= 0 || m_currentChapter <= 0 || m_loadedChapters.isEmpty())
        return;
    // До финальной раскладки окна якорь мог посчитаться по старой ширине.
    const QString anchor = (m_currentVerse > 1)
        ? verseAnchorName(m_currentBook, m_currentChapter, m_currentVerse)
        : chapterStartAnchorName(m_currentBook, m_currentChapter);
    if (findAnchorPosition(anchor) < 0)
        return;
    ++m_scrollGen;
    m_programmaticScroll = true;
    scrollAnchorToTop(anchor, 0);
    m_programmaticScroll = false;
    updateCurrentPlaceFromScroll(m_currentBook, m_currentChapter, m_currentVerse > 0 ? m_currentVerse : 1, false);
}

void BibleView::reloadContinuousPreservingAnchor()
{
    if (!m_textView || !m_textView->document())
        return;
    int keepB = 0, keepC = 0, keepV = 0;
    const bool haveAnchor = topVisibleVerse(&keepB, &keepC, &keepV) && keepV > 0;
    int keepY = 0;
    if (haveAnchor) {
        const int pos = findAnchorPosition(verseAnchorName(keepB, keepC, keepV));
        if (pos >= 0) {
            QTextCursor c(m_textView->document());
            c.setPosition(pos);
            keepY = m_textView->cursorRect(c).top();
        }
    }
    if (m_loadedChapters.isEmpty())
        m_loadedChapters.append(qMakePair(m_currentBook, m_currentChapter));
    rebuildLoadedChapters();
    if (haveAnchor)
        restoreAnchorAsync(verseAnchorName(keepB, keepC, keepV), keepY);
}

void BibleView::appendNextChapter()
{
    if (!continuousActive() || m_loadedChapters.isEmpty() || m_infiniteGuard || !m_textView)
        return;
    invalidateAnchorCache();
    const QPair<int, int> lastRef = m_loadedChapters.last();
    int nb = 0, nc = 0;
    if (!nextChapterRef(lastRef.first, lastRef.second, &nb, &nc))
        return;
    const ChapterRender r = renderChapter(nb, nc, QString());
    const QString section = chapterSectionHtml(nb, nc, r);
    if (section.isEmpty())
        return;
    m_infiniteGuard = true;
    QTextDocument *doc = m_textView->document();
    if (doc) {
        QTextCursor cur(doc);
        cur.movePosition(QTextCursor::End);
        cur.insertBlock();
        cur.insertHtml(section);
        m_loadedChapters.append(qMakePair(nb, nc));
        invalidateAnchorCache();
    }
    m_infiniteGuard = false;
    trimLoadedChapters();
}

void BibleView::prependPrevChapter()
{
    if (!continuousActive() || m_loadedChapters.isEmpty() || m_infiniteGuard || !m_textView)
        return;
    invalidateAnchorCache();
    const QPair<int, int> firstRef = m_loadedChapters.first();
    int pb = 0, pc = 0;
    if (!prevChapterRef(firstRef.first, firstRef.second, &pb, &pc))
        return;
    const ChapterRender r = renderChapter(pb, pc, QString());
    const QString section = chapterSectionHtml(pb, pc, r);
    if (section.isEmpty())
        return;
    QTextDocument *doc = m_textView->document();
    if (!doc)
        return;
    int keepB = 0, keepC = 0, keepV = 0;
    const bool haveKeep = topVisibleVerse(&keepB, &keepC, &keepV) && keepV > 0;
    int keepY = 0;
    if (haveKeep) {
        const int pos = findAnchorPosition(verseAnchorName(keepB, keepC, keepV));
        if (pos >= 0) {
            QTextCursor c(doc);
            c.setPosition(pos);
            keepY = m_textView->cursorRect(c).top();
        }
    }
    m_infiniteGuard = true;
    {
        QTextCursor cur(doc);
        cur.movePosition(QTextCursor::Start);
        cur.insertBlock();
        cur.movePosition(QTextCursor::Start);
        cur.insertHtml(section);
    }
    m_loadedChapters.prepend(qMakePair(pb, pc));
    invalidateAnchorCache();
    if (haveKeep)
        restoreAnchorAsync(verseAnchorName(keepB, keepC, keepV), keepY);
    m_infiniteGuard = false;
    trimLoadedChapters();
}

void BibleView::trimLoadedChapters()
{
    static const int kMaxLoaded = 9;
    if (m_loadedChapters.size() <= kMaxLoaded || !m_textView)
        return;
    invalidateAnchorCache();
    QTextDocument *doc = m_textView->document();
    if (!doc)
        return;
    int curIdx = -1;
    for (int i = 0; i < m_loadedChapters.size(); ++i) {
        if (m_loadedChapters.at(i).first == m_currentBook
            && m_loadedChapters.at(i).second == m_currentChapter) {
            curIdx = i;
            break;
        }
    }
    if (curIdx < 0)
        curIdx = m_loadedChapters.size() / 2;
    while (m_loadedChapters.size() > kMaxLoaded) {
        if (curIdx <= m_loadedChapters.size() / 2) {
            const QPair<int, int> ref = m_loadedChapters.last();
            const int pos = findAnchorPosition(chapterStartAnchorName(ref.first, ref.second));
            if (pos < 0)
                break;
            m_infiniteGuard = true;
            QTextCursor c(doc);
            c.setPosition(pos);
            c.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
            c.removeSelectedText();
            m_loadedChapters.removeLast();
            invalidateAnchorCache();
            m_infiniteGuard = false;
        } else {
            int keepB = 0, keepC = 0, keepV = 0;
            const bool haveKeep = topVisibleVerse(&keepB, &keepC, &keepV) && keepV > 0;
            int keepY = 0;
            if (haveKeep) {
                const int kp = findAnchorPosition(verseAnchorName(keepB, keepC, keepV));
                if (kp >= 0) {
                    QTextCursor kc(doc);
                    kc.setPosition(kp);
                    keepY = m_textView->cursorRect(kc).top();
                }
            }
            if (m_loadedChapters.size() < 2)
                break;
            m_loadedChapters.removeFirst();
            const QPair<int, int> nextRef = m_loadedChapters.first();
            const int nextPos = findAnchorPosition(chapterStartAnchorName(nextRef.first, nextRef.second));
            if (nextPos <= 0)
                break;
            m_infiniteGuard = true;
            QTextCursor c(doc);
            c.setPosition(0);
            c.setPosition(qMin(nextPos, doc->characterCount() - 1), QTextCursor::KeepAnchor);
            c.removeSelectedText();
            invalidateAnchorCache();
            m_infiniteGuard = false;
            --curIdx;
            if (haveKeep)
                restoreAnchorAsync(verseAnchorName(keepB, keepC, keepV), keepY);
        }
    }
}

void BibleView::maybeExtendChaptersOnScroll()
{
    if (!continuousActive() || m_infiniteGuard || m_programmaticScroll || m_blockSettingsSave)
        return;
    if (m_loadedChapters.isEmpty() || !m_textView)
        return;
    QScrollBar *sb = m_textView->verticalScrollBar();
    if (!sb)
        return;
    const int maxv = sb->maximum();
    if (maxv <= 0)
        return;
    const int viewH = m_textView->viewport() ? m_textView->viewport()->height() : 600;
    const int margin = qMax(180, viewH / 2);
    const int val = sb->value();
    if (val >= maxv - margin)
        appendNextChapter();
    else if (val <= margin)
        prependPrevChapter();
}

void BibleView::snapToNextChapterOnScroll(bool scrolledDown)
{
    // Только при прокрутке вниз: при движении вверх пользователь должен
    // свободно уходить в прошлую главу, без отката назад.
    if (!scrolledDown)
        return;
    if (!continuousActive() || m_infiniteGuard || m_programmaticScroll || m_blockSettingsSave)
        return;
    if (m_loadedChapters.isEmpty() || !m_textView || !m_textView->document())
        return;
    QScrollBar *sb = m_textView->verticalScrollBar();
    if (!sb)
        return;
    int b = 0, c = 0, v = 0;
    if (!topVisibleVerse(&b, &c, &v) || b <= 0 || c < 0)
        return;
    int nb = 0, nc = 0;
    if (!nextChapterRef(b, c, &nb, &nc))
        return;
    bool loaded = false;
    for (const auto &ref : m_loadedChapters) {
        if (ref.first == nb && ref.second == nc) {
            loaded = true;
            break;
        }
    }
    if (!loaded)
        return;
    const QString nextAnchor = chapterStartAnchorName(nb, nc);
    const int pos = findAnchorPosition(nextAnchor);
    if (pos < 0)
        return;
    QTextCursor cur(m_textView->document());
    cur.setPosition(pos);
    const int y = m_textView->cursorRect(cur).top();
    const int viewH = m_textView->viewport() ? m_textView->viewport()->height() : 600;
    // Заголовок следующей главы уже в верхней четверти окна — ставим его
    // точно наверх, чтобы хвост прошлой главы не оставался над ним.
    if (y <= 0 || y > qMax(40, viewH / 4))
        return;
    const int oldValue = sb->value();
    ++m_scrollGen;
    m_programmaticScroll = true;
    scrollAnchorToTop(nextAnchor, 0);
    m_programmaticScroll = false;
    if (sb->value() == oldValue)
        return;
    if (!m_suppressSyncEmit) emit scrollRatioChanged(scrollRatio());
    syncVerseFromScroll();
}

void BibleView::loadChapter()
{

    if (!m_module || !m_textView) return;
    invalidateAnchorCache();
    if (m_bookCombo) {
        const int cur = m_bookCombo->currentIndex();
        const QString full = cur >= 0
            ? m_bookCombo->itemData(cur, Qt::UserRole + 1).toString()
            : QString();
        m_bookCombo->setToolTip(full.isEmpty() ? QString::fromUtf8("Книга") : full);
    }
    int index = m_bookCombo->currentIndex();
    if (index < 0) {
        setBrowserHtml(m_textView, QString::fromUtf8("<p style='color:#666'>Выберите книгу.</p>"));
        updateFeatureButtons(false, false, false, false);
        return;
    }

    m_currentBook = m_bookCombo->itemData(index).toInt();
    m_currentChapter = m_chapterCombo->currentData().toInt();
    if (m_currentBook <= 0 || m_currentChapter < 0) {
        setBrowserHtml(m_textView, QString::fromUtf8("<p style='color:#666'>Некорректная ссылка.</p>"));
        updateFeatureButtons(false, false, false, false);
        return;
    }

    if (continuousActive()) {
        loadContinuousAround(m_currentBook, m_currentChapter);
        if (!m_blockSettingsSave)
            if (!m_suppressSyncEmit)
                emit verseChanged(m_currentBook, m_currentChapter, m_currentVerse);
        return;
    }
    m_loadedChapters.clear();

    const QString type = m_module->type().toLower();
    const bool isDictionary = type.contains(QLatin1String("dict"))
                              || type.contains(QString::fromUtf8("слов"))
                              || type.contains(QLatin1String("concord"));
    int limit = isDictionary ? 100 : -1;

    QString html = m_module->getChapterText(m_currentBook, m_currentChapter, m_lastSearchQuery,
                                            limit, m_showLupa, m_searchWholeWord, m_searchAllForms);
    // Поддержка функций модулем (для активности кнопок)
    const bool rawHasStrong = !isDictionary && !html.isEmpty()
        && (html.contains(QLatin1String("w:/?s=")) || html.contains(QLatin1String("strong.local"))
            || html.contains(QLatin1String("<S>"), Qt::CaseInsensitive));
    const bool interlinearHtml = !isDictionary && !html.isEmpty()
        && (html.contains(QLatin1String("il-greek")) || html.contains(QLatin1String("w://word")));
    const bool synodalLike = m_module && m_module->isBibleText() && moduleLooksSynodal(m_module);
    const QVector<QPair<int, int>> paraRanges = synodalLike
        ? paragraphRangesFor(m_module, m_currentBook, m_currentChapter)
        : QVector<QPair<int, int>>();
    // S# Стронг; Σ греческий в подстрочнике
    if (!isDictionary && !html.isEmpty()) {
        html = linkifyBibleRefs(html);
        // Греческие и еврейские слова в толкованиях и справочниках остаются
        // кликабельными (w://word), даже если модуль не распознан как подстрочник.
        html = linkifyOrigLangWords(html);
        if (m_showStrongNums) {
            if (!interlinearHtml)
                html = linkifyStrongNums(html);
        } else {
            html = stripStrongNums(html);
        }
        if (!m_showGreekText)
            html = stripGreekInterlinear(html);
        if (m_showParagraphs && synodalLike && !paraRanges.isEmpty()) {
            html = wrapSynodalParagraphs(html, m_currentBook, m_currentChapter, paraRanges);
        }
    }
    updateFeatureButtons(rawHasStrong, interlinearHtml,
                         synodalLike && !paraRanges.isEmpty(), synodalLike);
    // Ссылки MyBible B:книга глава:стих → кликабельный mbible:
    {
        static const QRegularExpression re1(
            QStringLiteral("href\\s*=\\s*['\"]B:(\\d+)\\s+(\\d+):(\\d+)['\"]"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression re2(
            QStringLiteral("href\\s*=\\s*['\"]B:(\\d+):(\\d+):(\\d+)['\"]"),
            QRegularExpression::CaseInsensitiveOption);
        html.replace(re1, QStringLiteral("href=\"mbible:\\1/\\2/\\3\""));
        html.replace(re2, QStringLiteral("href=\"mbible:\\1/\\2/\\3\""));
    }

    // Географические названия (города, реки, села…) — кликабельны в Синодальном переводе.
    // Ссылки делаем всегда, а кнопка-глобус только включает/выключает подчёркивание и клик
    // (так переключение не перерисовывает главу и текст не «дёргается»).
    if (synodalLike && !html.isEmpty() && m_currentBook > 0 && m_currentChapter > 0) {
        const int canonBook = m_module ? m_module->canonicalBookNumber(m_currentBook) : m_currentBook;
        html = linkifyPlaces(html, canonBook, m_currentChapter);
    }
    html = rewriteChapterAnchors(html, m_currentBook, m_currentChapter);

    // В заголовке главы показываем полное название книги, а не сокращение из поля выбора.
    QString bookTitle = m_bookCombo ? m_bookCombo->currentText() : QString();
    if (m_bookCombo) {
        const int cur = m_bookCombo->currentIndex();
        const QString full = cur >= 0
                                 ? m_bookCombo->itemData(cur, Qt::UserRole + 1).toString()
                                 : QString();
        if (!full.isEmpty())
            bookTitle = full;
    }
    if (html.isEmpty()) {
        setBrowserHtml(m_textView, QString::fromUtf8(
            "<p style='color:#666'>Нет текста для %1, глава %2.</p>")
            .arg(bookTitle).arg(m_currentChapter));
    } else {
        const QString chapterTitle = (m_currentChapter == 0)
                                         ? QString::fromUtf8("Введение")
                                         : QString::number(m_currentChapter);
        const QString headerText = isDictionary
                                       ? bookTitle.toHtmlEscaped()
                                       : QString::fromUtf8("%1 %2")
                                             .arg(bookTitle.toHtmlEscaped(),
                                                  chapterTitle);
        QString header = QString(
            "<div style='margin:0 0 0.55em 0;'>"
            "<a name='%1'></a>"
            "<div style='font-weight:700; font-size:1.4em; color:#2c1810; margin:0 0 0.4em 0;'>%2</div>"
            "</div>")
                             .arg(chapterStartAnchorName(m_currentBook, m_currentChapter), headerText);

        // Только ◀ Глава N ▶ по центру (без «Предыдущая/Следующая»)
        QString centerHtml;
        if (!isDictionary && m_currentChapter > 0) {
            const QString chWord = m_module ? m_module->chapterLabel(m_currentBook)
                                            : QString::fromUtf8("Глава");
            const QString chText = QStringLiteral("%1 %2").arg(chWord).arg(m_currentChapter);
            centerHtml = QStringLiteral(
                "<a class='chnav' href='chnav:prev' style='color:#8a5a2b;text-decoration:none;"
                "font-weight:700;font-size:1.1em;padding:0 10px;'>◀</a>"
                "<span style='color:#8a7a68;font-size:0.95em;'>%1</span>"
                "<a class='chnav' href='chnav:next' style='color:#8a5a2b;text-decoration:none;"
                "font-weight:700;font-size:1.1em;padding:0 10px;'>▶</a>")
                .arg(chText.toHtmlEscaped());
        } else {
            centerHtml = QStringLiteral(
                "<span style='color:#8a7a68;font-size:0.95em;'>%1</span>")
                .arg(headerText);
        }
        // Уникальный якорь подвала главы — граница: заливка лупы сюда не заходит
        QString footer = QStringLiteral(
            "<a name='%1'></a>"
            "<div style='margin:1.6em 0 0.4em 0; padding-top:12px; border-top:1px solid #d4c4a8;"
            "text-align:center;'>%2</div>")
            .arg(chapterFooterAnchorName(m_currentBook, m_currentChapter), centerHtml);

        setBrowserHtml(m_textView, header + html + footer);
        applyPlacesLinkStyle(m_showPlaces);
        m_textView->moveCursor(QTextCursor::Start);
    }
    // При setModule/goTo (m_blockSettingsSave) не синхронизируем соседей —
    // иначе «первая книга» утащит все окна на Бытие при «+».
    if (!m_blockSettingsSave)
        if (!m_suppressSyncEmit)
            emit verseChanged(m_currentBook, m_currentChapter, m_currentVerse);
}




void BibleView::scrollToSearchMatch(const QString &query, int verse)
{
    if (!m_textView || query.trimmed().isEmpty())
        return;
    // Поиск уже очищен — не подсвечивать снова (отложенные таймеры)
    if (m_lastSearchQuery.trimmed().isEmpty()
        || m_lastSearchQuery.trimmed().simplified() != query.trimmed().simplified())
        return;

    // 1) Сначала к якорю стиха
    if (verse > 0)
        m_textView->scrollToAnchor(verseAnchorName(m_currentBook, m_currentChapter, verse));

    QTextDocument *doc = m_textView->document();
    if (!doc)
        return;

    const QString phrase = query.trimmed().simplified();
    if (phrase.isEmpty())
        return;

    // Ищем только в пределах текущей главы — в ленте загружено несколько глав.
    int rangeStart = findAnchorPosition(chapterStartAnchorName(m_currentBook, m_currentChapter));
    if (rangeStart < 0)
        rangeStart = 0;
    int rangeEnd = doc->characterCount();
    if (continuousActive()) {
        int nb = 0, nc = 0;
        if (nextChapterRef(m_currentBook, m_currentChapter, &nb, &nc)) {
            const int p = findAnchorPosition(chapterStartAnchorName(nb, nc));
            if (p > rangeStart)
                rangeEnd = p;
        }
    }

    auto findNeedle = [&](const QString &needle) -> QTextCursor {
        if (needle.isEmpty())
            return QTextCursor();
        QTextCursor c = doc->find(needle, rangeStart);
        if (!c.isNull() && c.selectionStart() < rangeEnd)
            return c;
        QTextCursor from(doc);
        from.setPosition(rangeStart);
        c = doc->find(needle, from);
        if (!c.isNull() && c.selectionStart() < rangeEnd)
            return c;
        return QTextCursor();
    };

    // 2) Ищем целую фразу, затем отдельные слова
    QTextCursor found = findNeedle(phrase);
    if (found.isNull()) {
        // без лишних пробелов / регистр — Qt find по умолчанию case-insensitive
        const QStringList parts = phrase.split(QRegularExpression(QStringLiteral("\\s+")),
                                               Qt::SkipEmptyParts);
        if (parts.size() >= 2) {
            // пробуем первые 2–3 слова как подфразу
            found = findNeedle(parts.mid(0, qMin(3, parts.size())).join(QLatin1Char(' ')));
        }
        if (found.isNull() && !parts.isEmpty())
            found = findNeedle(parts.first());
    }
    if (found.isNull())
        return;

    QTextEdit::ExtraSelection sel;
    sel.cursor = found;
    sel.format.setBackground(Theme::instance().highlightMark());
    sel.format.setForeground(Theme::instance().highlightMarkText());
    m_textView->setExtraSelections({sel});

    // Курсор без selection — иначе QTextBrowser иногда заливает весь абзац
    QTextCursor caret(found);
    caret.setPosition(found.selectionStart());
    m_textView->setTextCursor(caret);
    m_textView->ensureCursorVisible();

    QScrollBar *sb = m_textView->verticalScrollBar();
    if (sb) {
        const QRect r = m_textView->cursorRect(found);
        const int viewH = m_textView->viewport()->height();
        if (r.top() < 40 || r.bottom() > viewH - 40) {
            const int delta = r.center().y() - viewH / 3;
            sb->setValue(sb->value() + delta);
        }
    }
}


void BibleView::highlightSearchHit(const QString &query, int verse, bool wholeWord, bool allForms)
{
    m_highlightVerse = verse;
    m_lastSearchQuery = query.trimmed();
    m_searchWholeWord = wholeWord;
    m_searchAllForms = allForms;
    ++m_searchGen;
    const QString q = m_lastSearchQuery;
    const int gen = m_searchGen;
    QTimer::singleShot(60, this, [this, q, verse, gen]() {
        if (gen != m_searchGen)
            return;
        scrollToSearchMatch(q, verse);
    });
    QTimer::singleShot(200, this, [this, q, verse, gen]() {
        if (gen != m_searchGen)
            return;
        scrollToSearchMatch(q, verse);
    });
}

void BibleView::showParallelsForVerse(int book, int chapter, int verse)
{
    m_currentVerse = verse;

    int canon = book;
    if (m_module) {
        const int n = m_module->canonicalBookNumber(book);
        if (n > 0)
            canon = n;
    }

    const QString srcRef = Module::formatRef(canon, chapter, verse);
    const auto refs = Module::lookupCrossRefs(canon, chapter, verse);
    if (refs.isEmpty()) {
        showWordInfo(QString::fromUtf8(
            "<div style='color:#2c1810;'>"
            "<div style='font-weight:700;font-size:1.1em;margin-bottom:0.5em'>Параллельные места</div>"
            "<p style='color:#666'>Для <b>%1</b> параллели не найдены.</p></div>")
                         .arg(srcRef.toHtmlEscaped()));
        return;
    }

    // Один раз находим синодальный (или любой библейский) модуль — иначе зависание
    auto resolveSynodal = []() -> Module * {
        static Module *cached = nullptr;
        if (cached && cached->isValid() && QDir(cached->path()).exists())
            return cached;
        delete cached;
        cached = nullptr;

        QStringList roots;
        roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                    + QStringLiteral("/modules");
        roots << QDir::homePath() + QStringLiteral("/.local/share/StronexBible/StronexBible/modules");
        roots << QDir::homePath() + QStringLiteral("/.local/share/StronexBible/modules");
        roots << QDir::homePath() + QStringLiteral("/.local/share/ModulariuM/modules");
        roots << QDir::homePath() + QStringLiteral("/.local/share/bibleapp/modules");
        roots << QDir::homePath() + QStringLiteral("/.config/StronexBible/modules");
        roots << QDir::homePath() + QStringLiteral("/.config/bibleapp/modules");
        roots << QDir::homePath() + QStringLiteral("/.config/ModulariuM/modules");
        roots << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules");
        roots << QStringLiteral("/usr/share/bibleapp/modules");

        QString bestPath;
        int bestScore = -1;
        QString anyPath;
        for (const QString &root : roots) {
            QDir dir(root);
            if (!dir.exists())
                continue;
            for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                const QString path = dir.absoluteFilePath(folder);
                Module m(path);
                if (!m.isValid() || !m.isBibleText())
                    continue;
                if (anyPath.isEmpty() && m.books().size() >= 39)
                    anyPath = path;
                const QString n = m.name().toLower();
                int score = 0;
                if (n.contains(QString::fromUtf8("синодальн")) || n.contains(QLatin1String("synodal")))
                    score += 100;
                if (n.contains(QString::fromUtf8("синод")))
                    score += 40;
                if (m.books().size() >= 66)
                    score += 15;
                if (score > bestScore) {
                    bestScore = score;
                    bestPath = path;
                }
            }
        }
        if (bestPath.isEmpty())
            bestPath = anyPath;
        if (bestPath.isEmpty())
            return nullptr;
        delete cached;
        cached = new Module(bestPath);
        if (!cached->isValid()) {
            delete cached;
            cached = nullptr;
            return nullptr;
        }
        return cached;
    };

    Module *syn = resolveSynodal();

    // Основной синодальный модуль + запасные (в основном может не быть стиха)
    QVector<QPair<Module *, QHash<int, int>>> bibles;
    auto addBible = [&](Module *m) {
        if (!m || !m->isValid())
            return;
        QHash<int, int> map;
        for (const auto &bi : m->books()) {
            const int c = m->canonicalBookNumber(bi.id);
            if (c >= 1 && c <= 66)
                map.insert(c, bi.id);
            else if (bi.id >= 1 && bi.id <= 66)
                map.insert(bi.id, bi.id);
        }
        bibles.append({m, map});
    };
    addBible(syn);
    {
        static QVector<Module *> extras;
        static bool scanned = false;
        if (!scanned) {
            scanned = true;
            QStringList roots;
            roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                        + QStringLiteral("/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/StronexBible/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/ModulariuM/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/bibleapp/modules");
            for (const QString &root : roots) {
                QDir dir(root);
                if (!dir.exists())
                    continue;
                for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                    const QString path = dir.absoluteFilePath(folder);
                    Module m(path);
                    if (!m.isValid() || !m.isBibleText() || m.books().size() < 39)
                        continue;
                    const QString n = m.name().toLower();
                    if (!(n.contains(QString::fromUtf8("синодальн")) || n.contains(QString::fromUtf8("синодальный"))
                          || n.contains(QLatin1String("synodal"))))
                        continue;
                    if (syn && path == syn->path())
                        continue;
                    extras.append(new Module(path));
                }
            }
        }
        for (Module *m : extras)
            addBible(m);
    }

    auto plainVerse = [&](int refBook, int ch, int v) -> QString {
        if (ch <= 0 || v <= 0)
            return QString();
        // Для Псалтири: LXX/еврейская нумерация расходится (114-116, 129-131 и др.)
        // — пробуем соседние главы, если нужного стиха нет.
        QStringList chs;
        chs << QString::number(ch);
        if (refBook == 19) {
            if (ch > 1) chs << QString::number(ch - 1);
            chs << QString::number(ch + 1);
        }
        for (const auto &bm : bibles) {
            Module *m = bm.first;
            int id = bm.second.value(refBook, -1);
            if (id < 0 && refBook >= 1 && refBook <= 66)
                id = refBook;
            if (id < 0 || !m)
                continue;
            for (const QString &cs : chs) {
                int cc = cs.toInt();
                if (cc < 1 || cc > 200) continue;
                QString raw = m->getVerseText(id, cc, v);
                if (raw.isEmpty())
                    continue;
            raw = stripStrongNums(raw);
            raw.replace(QRegularExpression(QStringLiteral("<[^>]+>")), QStringLiteral(" "));
            raw.replace(QChar(0x00A0), QLatin1Char(' '));
            raw = raw.simplified();
            if (!raw.isEmpty())
                return raw;
            } // close chs loop
        } // close bibles loop
        return QString();
    };

    QString html;
    html.reserve(refs.size() * 180);
    html += QString::fromUtf8(
        "<div style='color:#2c1810;'>"
        "<div style='font-weight:700;font-size:1.15em;margin-bottom:0.3em'>Параллельные места</div>"
        "<div style='color:#8a7a68;font-size:0.92em;margin-bottom:0.75em'>"
        "К <b>%1</b> — %2 мест%3</div>")
                .arg(srcRef.toHtmlEscaped())
                .arg(refs.size())
                .arg(syn ? QString::fromUtf8(" · %1").arg(syn->name().toHtmlEscaped())
                         : QString::fromUtf8(" · текст недоступен (установите Синодальный)"));

    for (const auto &cr : refs) {
        const int v1 = cr.refVerseStart > 0 ? cr.refVerseStart : 1;
        int v2 = cr.refVerseEnd >= v1 ? cr.refVerseEnd : v1;

        const QString place = cr.display.isEmpty()
                                  ? Module::formatRef(cr.refBook, cr.refChapter, v1, v2)
                                  : cr.display;

        QString body;
        for (int vv = v1; vv <= v2; ++vv) {
            const QString pt = plainVerse(cr.refBook, cr.refChapter, vv);
            if (pt.isEmpty())
                continue;
            if (!body.isEmpty())
                body += QLatin1Char(' ');
            if (v2 > v1)
                body += QStringLiteral("<b>%1</b> ").arg(vv);
            body += pt.toHtmlEscaped();
        }
        if (body.isEmpty())
            body = QString::fromUtf8("<span style='color:#999'>текст не найден</span>");

        html += QString::fromUtf8(
            "<div style='margin:0 0 0.65em 0;padding:0 0 0 0.75em;"
            "border-left:3px solid #a67c3d;background:transparent;'>"
            "<div style='font-weight:700;color:#5a4030;margin-bottom:0.25em'>%1</div>"
            "<div style='line-height:1.4'>%2</div></div>")
                    .arg(place.toHtmlEscaped(), body);
    }
    html += QStringLiteral("</div>");
    showWordInfo(html);
}



// Удаляет HTML-теги из строки (для поиска ссылок в тексте).
static QString stripHtmlTags(const QString &html)
{
    static const QRegularExpression reTag(QStringLiteral("<[^>]*>"));
    QString result = html;
    return result.replace(reTag, QStringLiteral(" "));
}

// Проверяет, упоминает ли текст отрывок (book, chapter, verse).
// Распознаёт ссылки вида «Гал 1:17», «Гал 1:17-18», «Гал 1:17, 18».
static bool textMentionsVerse(const QString &html, int book, int chapter, int verse)
{
    // Удаляем HTML-ссылки (перекрёстные ссылки) — они не означают карту для стиха.
    QString cleaned = html;
    cleaned.remove(QRegularExpression(QStringLiteral("<a[^>]*>.*?</a>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption));
    const QString plain = stripHtmlTags(cleaned);
    // Паттерн: название книги (буквы/цифры/пробелы) + глава + : + стих(и)
    static const QRegularExpression re(
        QString::fromUtf8(R"(([\p{L}\d][\p{L}\d\s\-–.]*?)\s+(\d+)\s*[:.]\s*(\d+)(?:\s*[-–,]\s*(\d+))?)"),
        QRegularExpression::UseUnicodePropertiesOption);
    auto it = re.globalMatch(plain);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString nameRaw = m.captured(1).trimmed();
        const int ch = m.captured(2).toInt();
        const int v1 = m.captured(3).toInt();
        int v2 = m.captured(4).isEmpty() ? v1 : m.captured(4).toInt();
        if (v2 < v1) v2 = v1;
        const QString norm = normalizeRuBookAlias(nameRaw);
        const int bookNum = canonicalBookNumber(norm);
        if (bookNum != book)
            continue;
        if (ch != chapter)
            continue;
        if (verse >= v1 && verse <= v2)
            return true;
    }
    return false;
}

void BibleView::showVerseMenu(int book, int chapter, int verse)
{
    if (!m_module || book <= 0 || chapter <= 0 || verse <= 0)
        return;

    // Активный стих лупы: бледно-оранжевый фон на всё поле, без жёлтого
    // и без «поднятия» (автопрокрутки) — глаз не дёргается.
    m_currentVerse = verse;
    if (m_verseCombo) {
        for (int i = 0; i < m_verseCombo->count(); ++i) {
            if (m_verseCombo->itemData(i).toInt() == verse) {
                m_verseCombo->blockSignals(true);
                m_verseCombo->setCurrentIndex(i);
                m_verseCombo->blockSignals(false);
                break;
            }
        }
    }
    markActiveVerseSoft(verse, book, chapter);
    // Снимаем нативное выделение текста (тёмный прямоугольник),
    // иначе при клике по лупе стих становится нечитаемым.
    QTimer::singleShot(0, this, [this]() {
        if (m_textView) {
            QTextCursor c = m_textView->textCursor();
            c.clearSelection();
            m_textView->setTextCursor(c);
        }
    });

    const QString bookName = m_module->bookNameById(book);
    QString plain = m_module->getVerseText(book, chapter, verse);
    plain.replace(QRegularExpression(QStringLiteral("<[^>]+>")), QStringLiteral(" "));
    plain = plain.simplified();
    const QPoint globalPos = QCursor::pos();

    // Меню после отпускания клика по ссылке — иначе QTextBrowser сразу закрывает popup
    QTimer::singleShot(0, this, [this, book, chapter, verse, bookName, plain, globalPos]() {
        markActiveVerseSoft(verse, book, chapter);
        if (m_textView) {
            QTextCursor c = m_textView->textCursor();
            c.clearSelection();
            m_textView->setTextCursor(c);
        }
        QMenu menu(this);
        // Стиль меню по текущей теме
        menu.setWindowFlags(menu.windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
        menu.setAttribute(Qt::WA_TranslucentBackground);
        menu.setStyleSheet(Theme::instance().menuStyleSheet());
        QAction *actCompare = menu.addAction(makeMenuCompareIcon(), QString::fromUtf8("Сравнить переводы"));
        QAction *actComment = menu.addAction(makeMenuCommentIcon(), QString::fromUtf8("Комментарии и толкования"));
        QAction *actParallels = menu.addAction(makeMenuParallelsIcon(), QString::fromUtf8("Параллельные места"));
        QAction *actBookmark = menu.addAction(makeMenuBookmarkIcon(), QString::fromUtf8("В закладки"));
        QAction *actCopy = menu.addAction(makeMenuCopyIcon(), QString::fromUtf8("Копировать стих"));

        QAction *chosen = menu.exec(globalPos);
        if (!chosen)
            return;

        // После пункта меню — тот же мягкий фон, без жёлтого и без прыжка
        markActiveVerseSoft(verse, book, chapter);
        if (m_textView) {
            QTextCursor c = m_textView->textCursor();
            c.clearSelection();
            m_textView->setTextCursor(c);
        }
        QTimer::singleShot(80, this, [this, book, chapter, verse]() { markActiveVerseSoft(verse, book, chapter); });

        if (chosen == actParallels) {
            showParallelsForVerse(book, chapter, verse);
            return;
        }
        if (chosen == actCompare) {
            QStringList roots;
            roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/StronexBible/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/ModulariuM/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/bibleapp/modules");
            roots << QDir::homePath() + QStringLiteral("/.config/StronexBible/modules");
            roots << QDir::homePath() + QStringLiteral("/.config/ModulariuM/modules");
            roots << QDir::homePath() + QStringLiteral("/.config/bibleapp/modules");
            roots << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules");
            roots << QStringLiteral("/usr/share/bibleapp/modules");

            auto isBibleCategory = [](const Module &mod) -> bool {
                if (!mod.isValid())
                    return false;
                const QString tl = mod.type().toLower().trimmed();
                const QString nl = mod.name().toLower();
                if (mod.isDictionary() || mod.isCommentary())
                    return false;
                if (tl.contains(QLatin1String("footnote")) || tl.contains(QString::fromUtf8("сноск"))
                    || nl.contains(QString::fromUtf8("сноск")))
                    return false;
                if (tl.contains(QLatin1String("dict")) || tl.contains(QLatin1String("lexicon"))
                    || tl.contains(QLatin1String("comment")) || tl.contains(QString::fromUtf8("коммент"))
                    || tl.contains(QString::fromUtf8("толкован")) || tl.contains(QLatin1String("exposit")))
                    return false;
                if (tl.contains(QLatin1String("interlinear")) || nl.contains(QString::fromUtf8("подстроч")))
                    return false;
                return mod.isBibleText();
            };

            const QString sourceName = m_module->name();
            const bool sourceIsSynodal = isSynodalLikeName(sourceName);
            QHash<QString, QString> nameToPath;
            QStringList allCategory;

            for (const QString &root : roots) {
                QDir dir(root);
                if (!dir.exists())
                    continue;
                for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                    const QString path = dir.absoluteFilePath(folder);
                    Module mod(path);
                    if (!isBibleCategory(mod))
                        continue;
                    const QString modName = mod.name();
                    if (nameToPath.contains(modName))
                        continue;
                    nameToPath.insert(modName, path);
                    allCategory.append(modName);
                }
            }
            allCategory.sort(Qt::CaseInsensitive);

            // Какие грузить: из сохранённого фильтра (или все при первом запуске)
            QSet<QString> wantLoad;
            {
                QSettings &st = appSettings();
                const QString key = QStringLiteral("filter/bible/enabled");
                if (!st.contains(key)) {
                    for (const QString &n : allCategory)
                        wantLoad.insert(n);
                } else {
                    for (const QString &n : st.value(key).toStringList()) {
                        if (nameToPath.contains(n))
                            wantLoad.insert(n);
                    }
                }
            }

            auto loadOne = [this, book, chapter, verse, sourceName, sourceIsSynodal, nameToPath](const QString &modName) -> QString {
                if (modName == sourceName)
                    return {};
                if (sourceIsSynodal && isSynodalLikeName(modName))
                    return {};
                const QString path = nameToPath.value(modName);
                if (path.isEmpty())
                    return {};
                Module mod(path);
                if (!mod.isValid())
                    return {};
                const int bookId = mod.findBookIdMatching(m_module, book);
                if (bookId < 0)
                    return {};
                QString vt = mod.getVerseText(bookId, chapter, verse);
                if (vt.trimmed().isEmpty())
                    return {};
                vt.replace(QRegularExpression(QStringLiteral("<br\\s*/?>"),
                                              QRegularExpression::CaseInsensitiveOption),
                           QStringLiteral(" "));
                vt = clipToSingleVerse(vt, verse);
                if (vt.trimmed().isEmpty())
                    return {};
                return QStringLiteral(
                    "<div style='margin:0.25em 0'><sup style='color:#8a5a2b;font-weight:700'>%1</sup> %2</div>")
                    .arg(verse)
                    .arg(vt);
            };

            QVector<QPair<QString, QString>> sections;
            for (const QString &modName : allCategory) {
                if (!wantLoad.contains(modName))
                    continue;
                const QString html = loadOne(modName);
                if (!html.isEmpty())
                    sections.append(qMakePair(modName, html));
            }

            const QString title = QString::fromUtf8("%1 %2:%3 — сравнение переводов")
                                      .arg(bookName).arg(chapter).arg(verse);
            const QString header = QStringLiteral(
                "<div style='font-weight:700; font-size:1.05em; margin-bottom:0.5em'>%1</div>")
                                       .arg(title.toHtmlEscaped());

            if (!m_wordWindow) {
                QWidget *top = window();
                m_wordWindow = new WordInfoWindow(top);
                m_wordWindow->setExternalAnchorHandler([this](const QUrl &url) {
                    onAnchorClicked(url);
                });
                m_wordWindow->setOnClosed([this]() {
                    if (m_lupaActiveVerse > 0)
                        markActiveVerseSoft(m_lupaActiveVerse, m_lupaActiveBook, m_lupaActiveChapter);
                    else if (m_textView)
                        m_textView->setExtraSelections({});
                });
            }
            m_wordWindow->setFilterableContent(
                title, header, sections, allCategory,
                QString::fromUtf8("Фильтр — Библия"),
                loadOne);
            m_wordWindow->show();
            m_wordWindow->raise();
            m_wordWindow->activateWindow();
            return;
        }
        if (chosen == actCopy) {
            const QString clean = plainFromVerseHtml(
                m_module->getVerseText(book, chapter, verse), m_showStrongNums);
            const QString ref = makeVerseRef(bookName, chapter, verse);
            const QString clip = clean.isEmpty() ? ref : (ref + QLatin1Char('\n') + clean);
            if (QClipboard *cb = QGuiApplication::clipboard())
                cb->setText(clip);
            notifyCopied(this, ref);
            return;
        }
        if (chosen == actBookmark) {
            const QString clean = plainFromVerseHtml(
                m_module->getVerseText(book, chapter, verse), m_showStrongNums);
            QString snippet = clean.simplified();
            if (snippet.length() > 60)
                snippet = snippet.left(57) + QString::fromUtf8("…");
            const QString label = QString::fromUtf8("%1 %2:%3")
                                      .arg(bookName).arg(chapter).arg(verse);
            addBookmarkWithLabel(label, snippet);
            return;
        }
        if (chosen == actComment) {
            QStringList roots;
            roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/StronexBible/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/ModulariuM/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/bibleapp/modules");
            roots << QDir::homePath() + QStringLiteral("/.config/StronexBible/modules");
            roots << QDir::homePath() + QStringLiteral("/.config/ModulariuM/modules");
            roots << QDir::homePath() + QStringLiteral("/.config/bibleapp/modules");
            roots << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules");
            roots << QStringLiteral("/usr/share/bibleapp/modules");

            auto isCommentOrExposition = [](const Module &mod) -> bool {
                const QString tl = mod.type().toLower().trimmed();
                const QString nl = mod.name().toLower();
                // Строго: только «Комментарии» и «Толкования»
                if (tl.contains(QLatin1String("footnote")) || tl.contains(QString::fromUtf8("сноск"))
                    || nl.contains(QString::fromUtf8("сноск")) || tl.contains(QLatin1String("apparatus")))
                    return false;
                if (mod.isDictionary() || tl.contains(QLatin1String("dict"))
                    || tl.contains(QLatin1String("lexicon")) || tl.contains(QString::fromUtf8("симфон"))
                    || nl.contains(QString::fromUtf8("симфон")) || nl.contains(QString::fromUtf8("слов")))
                    return false;
                if (tl.contains(QLatin1String("interlinear")) || nl.contains(QString::fromUtf8("подстроч")))
                    return false;
                if (tl == QLatin1String("bible") || tl == QLatin1String("text")
                    || tl == QLatin1String("biblequote"))
                    return false;
                // Толкования
                if (tl.contains(QString::fromUtf8("толкован")) || tl.contains(QLatin1String("exposit"))
                    || tl.contains(QLatin1String("interpret"))
                    || nl.contains(QString::fromUtf8("толкован")) || nl.contains(QLatin1String("exposit")))
                    return true;
                // Комментарии
                if (tl.contains(QLatin1String("comment")) || tl.contains(QString::fromUtf8("коммент"))
                    || nl.contains(QString::fromUtf8("коммент")) || nl.contains(QLatin1String("comment"))
                    || nl.contains(QString::fromUtf8("комментар")))
                    return true;
                // type=notes как комментарий, но не библейский текст
                if ((tl.contains(QLatin1String("notes")) || tl == QLatin1String("notes"))
                    && !mod.isBibleText())
                    return true;
                if (mod.isCommentary() && !mod.isBibleText() && !mod.isDictionary())
                    return true;
                return false;
            };

            QHash<QString, QString> nameToPath;
            QStringList allCategory;

            for (const QString &root : roots) {
                QDir dir(root);
                if (!dir.exists())
                    continue;
                for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                    const QString path = dir.absoluteFilePath(folder);
                    Module mod(path);
                    if (!mod.isValid() || !isCommentOrExposition(mod))
                        continue;
                    const QString modName = mod.name();
                    if (nameToPath.contains(modName))
                        continue;
                    nameToPath.insert(modName, path);
                    allCategory.append(modName);
                }
            }
            allCategory.sort(Qt::CaseInsensitive);

            QSet<QString> wantLoad;
            {
                QSettings &st = appSettings();
                const QString key = QStringLiteral("filter/commentary/enabled");
                if (!st.contains(key)) {
                    for (const QString &n : allCategory)
                        wantLoad.insert(n);
                } else {
                    for (const QString &n : st.value(key).toStringList()) {
                        if (nameToPath.contains(n))
                            wantLoad.insert(n);
                    }
                }
            }

            auto loadOne = [this, book, chapter, verse, nameToPath](const QString &modName) -> QString {
                const QString path = nameToPath.value(modName);
                if (path.isEmpty())
                    return {};
                Module mod(path);
                if (!mod.isValid())
                    return {};
                const int bookId = mod.findBookIdMatching(m_module, book);
                if (bookId < 0)
                    return {};
                QString txt = mod.getVerseText(bookId, chapter, verse);
                if (txt.trimmed().isEmpty())
                    return {};
                return linkifyBibleRefs(txt); // Стронг — только если Σ вкл (в applyPage)
            };

            QVector<QPair<QString, QString>> sections;
            for (const QString &modName : allCategory) {
                if (!wantLoad.contains(modName))
                    continue;
                const QString html = loadOne(modName);
                if (!html.isEmpty())
                    sections.append(qMakePair(modName, html));
            }

            const QString title = QString::fromUtf8("%1 %2:%3 — комментарии и толкования")
                                      .arg(bookName).arg(chapter).arg(verse);
            const QString header = QStringLiteral(
                "<div style='font-weight:700; font-size:1.05em; margin-bottom:0.5em'>%1</div>")
                                       .arg(title.toHtmlEscaped());

            if (!m_wordWindow) {
                QWidget *top = window();
                m_wordWindow = new WordInfoWindow(top);
                m_wordWindow->setExternalAnchorHandler([this](const QUrl &url) {
                    onAnchorClicked(url);
                });
                m_wordWindow->setOnClosed([this]() {
                    if (m_lupaActiveVerse > 0)
                        markActiveVerseSoft(m_lupaActiveVerse, m_lupaActiveBook, m_lupaActiveChapter);
                    else if (m_textView)
                        m_textView->setExtraSelections({});
                });
            }
            m_wordWindow->setFilterableContent(
                title, header, sections, allCategory,
                QString::fromUtf8("Фильтр — Комментарии и толкования"),
                loadOne);
            m_wordWindow->show();
            m_wordWindow->raise();
            m_wordWindow->activateWindow();
        }
    });
}

// Карточка места из уже загруженных данных. Строится быстро, на любом потоке.
// dictPending=true — статьи карт и словарей ещё ищутся, эти секции не выводятся.
// Порядок: данные OpenBible/Wikidata → карты → статьи из модулей.
static QString buildPlaceCardHtml(const PlaceEntry &e, const QString &mapsHtml,
                                  const QString &dict, bool dictPending)
{
    QString html;
    QString title = e.name.toHtmlEscaped();
    if (!e.alt.isEmpty()) {
        title += QStringLiteral(" <span style='font-weight:400;color:#ead7b6;font-size:0.9em;'>(%1)</span>")
                     .arg(e.alt.join(QStringLiteral(", ")).toHtmlEscaped());
    }
    html += QStringLiteral(
                "<div class='dict-hero'><div class='dict-hero-top'>"
                "<span class='dict-strong'>%1</span></div></div>")
                .arg(title);
    html += QStringLiteral("<div class='article-body'>");
    if (!e.desc.isEmpty())
        html += QStringLiteral("<p style='margin:0 0 0.5em 0;'>%1</p>").arg(e.desc.toHtmlEscaped());
    QString certRu;
    if (e.certainty == QLatin1String("sure"))
        certRu = QString::fromUtf8("местоположение определено уверенно");
    else if (e.certainty == QLatin1String("likely"))
        certRu = QString::fromUtf8("местоположение определено вероятно");
    else if (e.certainty == QLatin1String("unsure"))
        certRu = QString::fromUtf8("местоположение спорное");
    else if (e.certainty == QLatin1String("region"))
        certRu = QString::fromUtf8("область (не один город)");
    QStringList facts;
    if (!certRu.isEmpty())
        facts << QString::fromUtf8("<b>Точность:</b> %1").arg(certRu.toHtmlEscaped());
    if (!e.site.isEmpty())
        facts << QString::fromUtf8("<b>Современное место:</b> %1").arg(e.site.toHtmlEscaped());
    if (e.hasCoords)
        facts << QString::fromUtf8("<b>Координаты:</b> %1, %2")
                     .arg(QString::number(e.lat, 'f', 4), QString::number(e.lon, 'f', 4));
    facts << QString::fromUtf8("<b>Упоминаний в Библии:</b> %1").arg(e.verses.size());
    html += QStringLiteral("<p style='margin:0.4em 0;color:#4a3a28;'>%1</p>")
                .arg(facts.join(QStringLiteral("<br/>")));
    // Ссылки на стихи, где упоминается место
    if (!e.verses.isEmpty()) {
        QVector<int> keys;
        keys.reserve(e.verses.size());
        for (int key : e.verses)
            keys.append(key);
        std::sort(keys.begin(), keys.end());
        QStringList links;
        const int kMax = 60;
        int shown = 0;
        for (int key : keys) {
            const int canon = key / 1000000;
            const int ch = (key / 1000) % 1000;
            const int v = key % 1000;
            QString abbr = Module::bookAbbr(canon);
            if (abbr.isEmpty())
                abbr = QString::number(canon);
            links << QStringLiteral(
                         "<a href='synref://verse?b=%1&c=%2&v=%3&v2=%3' "
                         "style='color:#6b3a1a;font-weight:600;text-decoration:underline;'>%4</a>")
                         .arg(canon).arg(ch).arg(v)
                         .arg(QStringLiteral("%1 %2:%3").arg(abbr).arg(ch).arg(v).toHtmlEscaped());
            if (++shown >= kMax)
                break;
        }
        QString tail;
        if (e.verses.size() > shown)
            tail = QString::fromUtf8(" … и ещё %1").arg(e.verses.size() - shown);
        html += QStringLiteral(
                    "<p style='margin:0.6em 0;font-size:0.95em;'><b>Стихи:</b> %1%2</p>")
                    .arg(links.join(QStringLiteral(", ")), tail);
    }
    html += QStringLiteral(
                "<div style='margin-top:0.5em;color:#8a7a68;font-size:0.8em;'>"
                "Источники: OpenBible.info Bible Geocoding (CC BY 4.0), Wikidata (CC0)</div>");
    html += QStringLiteral("</div>");
    if (dictPending)
        return html;
    // Карты и атласы из загруженных модулей — сразу после данных о месте.
    if (!mapsHtml.isEmpty()) {
        html += QStringLiteral(
                    "<div style='margin:18px 0 10px 0;border-top:2px solid #c4b090;"
                    "padding-top:10px;font-weight:700;color:#2c1810;'>Карты</div>");
        html += mapsHtml;
    }
    // Статьи из загруженных словарей и энциклопедий
    if (!dict.isEmpty()) {
        html += QStringLiteral(
                    "<div style='margin:18px 0 10px 0;border-top:2px solid #c4b090;"
                    "padding-top:10px;font-weight:700;color:#2c1810;'>Из загруженных модулей</div>");
        html += dict;
    } else if (mapsHtml.isEmpty()) {
        html += QStringLiteral(
                    "<p style='color:#666;font-size:12px;margin-top:12px;'>"
                    "В загруженных словарях и энциклопедиях статьи об этом месте не найдено.</p>");
    }
    return html;
}

static QStringList collectMapModuleNames()
{
    QStringList roots;
    roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modules");
    roots << QDir::homePath() + QStringLiteral("/.local/share/StronexBible/modules");
    roots << QDir::homePath() + QStringLiteral("/.local/share/ModulariuM/modules");
    roots << QDir::homePath() + QStringLiteral("/.local/share/bibleapp/modules");
    roots << QDir::homePath() + QStringLiteral("/.config/StronexBible/modules");
    roots << QDir::homePath() + QStringLiteral("/.config/ModulariuM/modules");
    roots << QDir::homePath() + QStringLiteral("/.config/bibleapp/modules");
    roots << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules");
    roots << QStringLiteral("/usr/share/bibleapp/modules");

    auto isMapOrAtlas = [](const Module &mod) -> bool {
        if (!mod.isValid())
            return false;
        if (mod.category() == CatMap || mod.category() == CatAtlas)
            return true;
        const QString tl = mod.type().toLower().trimmed();
        const QString kl = mod.kind().toLower().trimmed();
        const QString nl = mod.name().toLower();
        if (tl.contains(QLatin1String("comment")) || tl.contains(QString::fromUtf8("коммент"))
            || tl.contains(QLatin1String("exposit")) || tl.contains(QString::fromUtf8("толкован"))
            || tl.contains(QLatin1String("dict")) || tl.contains(QLatin1String("lexicon"))
            || tl.contains(QString::fromUtf8("словар")) || tl.contains(QLatin1String("bible"))
            || tl == QLatin1String("text"))
            return false;
        if (nl.contains(QLatin1String("comment")) || nl.contains(QString::fromUtf8("коммент"))
            || nl.contains(QLatin1String("exposit")) || nl.contains(QString::fromUtf8("толкован"))
            || nl.contains(QLatin1String("dictionary")) || nl.contains(QString::fromUtf8("словар"))
            || nl.contains(QLatin1String("bible")) || nl.contains(QString::fromUtf8("библи")))
            return false;
        if (kl == QLatin1String("map") || kl == QLatin1String("atlas"))
            return true;
        if (tl.contains(QLatin1String("map")) || tl.contains(QLatin1String("atlas"))
            || tl.contains(QString::fromUtf8("карт")))
            return true;
        if (nl.contains(QRegularExpression(QStringLiteral("\\b(карт[аы]?|atlas|map)\\b"))))
            return true;
        return false;
    };

    QStringList allCategory;
    for (const QString &root : roots) {
        QDir dir(root);
        if (!dir.exists())
            continue;
        for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString path = dir.absoluteFilePath(folder);
            Module mod(path);
            if (!mod.isValid() || !isMapOrAtlas(mod))
                continue;
            const QString modName = mod.name();
            if (allCategory.contains(modName))
                continue;
            allCategory.append(modName);
        }
    }
    allCategory.sort(Qt::CaseInsensitive);
    return allCategory;
}

void BibleView::showPlaceInfo(int placeId)
{
    PlacesDb &db = placesDb();
    if (placeId < 0 || placeId >= db.places.size())
        return;
    const PlaceEntry e = db.places[placeId];
    const QStringList mapModuleNames = collectMapModuleNames();
    // Карточка показывается сразу, без заглушки «Идёт поиск…».
    showWordInfo(buildPlaceCardHtml(e, QString(), QString(), true));
    if (m_wordWindow)
        m_wordWindow->setMapsFilterContext(mapModuleNames, [self = QPointer<BibleView>(this), placeId]() {
            if (self)
                self->showPlaceInfo(placeId);
        });
    // Карты и статьи из словарей ищем в фоне и дописываем, если окно ещё на этой карточке.
    const int lookupId = m_wordWindow ? m_wordWindow->beginPendingLookup() : 0;
    QPointer<BibleView> self(this);
    QThread *worker = QThread::create([self, e, lookupId, mapModuleNames, placeId]() {
        QString mapsHtml;
        QString dict;
        QStringList names;
        names << e.name;
        names += e.alt;
        for (const QString &nm : names) {
            if (mapsHtml.isEmpty())
                mapsHtml = Module::lookupInMaps(nm);
            if (dict.isEmpty())
                dict = Module::lookupInDictionariesNoMaps(nm);
            if (!mapsHtml.isEmpty() && !dict.isEmpty())
                break;
        }
        if (!self)
            return;
        const QString outHtml = buildPlaceCardHtml(e, mapsHtml, dict, false);
        QMetaObject::invokeMethod(self.data(), [self, outHtml, lookupId, mapModuleNames, placeId]() {
            if (!self)
                return;
            if (!self->m_wordWindow || !self->m_wordWindow->consumePendingLookup(lookupId))
                return;
            self->showWordInfo(outHtml, true);
            if (self->m_wordWindow)
                self->m_wordWindow->setMapsFilterContext(mapModuleNames, [self, placeId]() {
                    if (self)
                        self->showPlaceInfo(placeId);
                });
        }, Qt::QueuedConnection);
    });
    QObject::connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    // Низкий приоритет: фоновая работа не должна подвешивать окно.
    worker->start(QThread::LowPriority);
}

void BibleView::showMapsForVerse(int book, int chapter, int verse)
{
    if (!m_module || book <= 0 || chapter <= 0 || verse <= 0)
        return;
    const QString bookName = m_module->bookNameById(book);
            QStringList roots;
            roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/StronexBible/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/ModulariuM/modules");
            roots << QDir::homePath() + QStringLiteral("/.local/share/bibleapp/modules");
            roots << QDir::homePath() + QStringLiteral("/.config/StronexBible/modules");
            roots << QDir::homePath() + QStringLiteral("/.config/ModulariuM/modules");
            roots << QDir::homePath() + QStringLiteral("/.config/bibleapp/modules");
            roots << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules");
            roots << QStringLiteral("/usr/share/bibleapp/modules");

            auto isMapOrAtlas = [](const Module &mod) -> bool {
                if (!mod.isValid())
                    return false;
                if (mod.category() == CatMap || mod.category() == CatAtlas)
                    return true;
                // Исключаем комментарии, толкования, словари, библии — их названия
                // могут случайно содержать «карт» (например, «МакАртура»).
                const QString tl = mod.type().toLower().trimmed();
                const QString kl = mod.kind().toLower().trimmed();
                const QString nl = mod.name().toLower();
                if (tl.contains(QLatin1String("comment")) || tl.contains(QString::fromUtf8("коммент"))
                    || tl.contains(QLatin1String("exposit")) || tl.contains(QString::fromUtf8("толкован"))
                    || tl.contains(QLatin1String("dict")) || tl.contains(QLatin1String("lexicon"))
                    || tl.contains(QString::fromUtf8("словар")) || tl.contains(QLatin1String("bible"))
                    || tl == QLatin1String("text"))
                    return false;
                if (nl.contains(QLatin1String("comment")) || nl.contains(QString::fromUtf8("коммент"))
                    || nl.contains(QLatin1String("exposit")) || nl.contains(QString::fromUtf8("толкован"))
                    || nl.contains(QLatin1String("dictionary")) || nl.contains(QString::fromUtf8("словар"))
                    || nl.contains(QLatin1String("bible")) || nl.contains(QString::fromUtf8("библи")))
                    return false;
                if (kl == QLatin1String("map") || kl == QLatin1String("atlas"))
                    return true;
                if (tl.contains(QLatin1String("map")) || tl.contains(QLatin1String("atlas"))
                    || tl.contains(QString::fromUtf8("карт")))
                    return true;
                // В названии ищем целое слово «карты/карта/атлас/map», а не подстроку «карт»
                if (nl.contains(QRegularExpression(QStringLiteral("\\b(карт[аы]?|atlas|map)\\b"))))
                    return true;
                return false;
            };

            QHash<QString, QString> nameToPath;
            QStringList allCategory;

            for (const QString &root : roots) {
                QDir dir(root);
                if (!dir.exists())
                    continue;
                for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                    const QString path = dir.absoluteFilePath(folder);
                    Module mod(path);
                    if (!mod.isValid() || !isMapOrAtlas(mod))
                        continue;
                    const QString modName = mod.name();
                    if (nameToPath.contains(modName))
                        continue;
                    nameToPath.insert(modName, path);
                    allCategory.append(modName);
                }
            }
            allCategory.sort(Qt::CaseInsensitive);

            QSet<QString> wantLoad;
            {
                QSettings &st = appSettings();
                const QString key = QStringLiteral("filter/maps/enabled");
                if (!st.contains(key)) {
                    for (const QString &n : allCategory)
                        wantLoad.insert(n);
                } else {
                    for (const QString &n : st.value(key).toStringList()) {
                        if (nameToPath.contains(n))
                            wantLoad.insert(n);
                    }
                }
            }

            auto loadOne = [this, book, chapter, verse, nameToPath](const QString &modName) -> QString {
                const QString path = nameToPath.value(modName);
                if (path.isEmpty())
                    return {};
                Module mod(path);
                if (!mod.isValid())
                    return {};
                const int bookId = mod.findBookIdMatching(m_module, book);
                if (bookId >= 0) {
                    QString txt = mod.getVerseText(bookId, chapter, verse);
                    if (txt.trimmed().isEmpty())
                        return {};
                    return linkifyBibleRefs(txt);
                }
                // Fallback: модуль не привязан к библейским книгам (атласы-темы).
                // Сканируем статьи на упоминание текущего отрывка (как Cited By в Логос).
                QStringList all;
                QStringList matched;
                for (const auto &b : mod.books()) {
                    QString t = mod.getVerseText(b.id, 1, 1);
                    if (t.trimmed().isEmpty())
                        continue;
                    all.append(t);
                    const int canonBook = m_module ? m_module->canonicalBookNumber(book) : book;
                    if (textMentionsVerse(t, canonBook, chapter, verse))
                        matched.append(t);
                }
                if (!matched.isEmpty())
                    return linkifyBibleRefs(matched.join(QStringLiteral("<hr/>")));
                if (!all.isEmpty())
                    return linkifyBibleRefs(all.join(QStringLiteral("<hr/>")));
                return {};
            };

            QVector<QPair<QString, QString>> sections;
            for (const QString &modName : allCategory) {
                if (!wantLoad.contains(modName))
                    continue;
                const QString html = loadOne(modName);
                if (!html.isEmpty())
                    sections.append(qMakePair(modName, html));
            }

            const QString title = QString::fromUtf8("%1 %2:%3 — карты и атласы")
                                      .arg(bookName).arg(chapter).arg(verse);
            const QString header = QStringLiteral(
                "<div style='font-weight:700; font-size:1.05em; margin-bottom:0.5em'>%1</div>")
                                       .arg(title.toHtmlEscaped());

            if (!m_wordWindow) {
                QWidget *top = window();
                m_wordWindow = new WordInfoWindow(top);
                m_wordWindow->setExternalAnchorHandler([this](const QUrl &url) {
                    onAnchorClicked(url);
                });
                m_wordWindow->setOnClosed([this]() {
                    if (m_lupaActiveVerse > 0)
                        markActiveVerseSoft(m_lupaActiveVerse, m_lupaActiveBook, m_lupaActiveChapter);
                    else if (m_textView)
                        m_textView->setExtraSelections({});
                });
            }
            m_wordWindow->setFilterableContent(
                title, header, sections, allCategory,
                QString::fromUtf8("Фильтр — Карты и атласы"),
                loadOne);
            m_wordWindow->show();
            m_wordWindow->raise();
            m_wordWindow->activateWindow();
}

void BibleView::onAnchorClicked(const QUrl &url)
{
    // Абзац: para:book:chapter:from-to
    if (url.scheme() == QLatin1String("para") || url.toString().startsWith(QLatin1String("para:"))) {
        QString s = url.toString();
        if (s.startsWith(QLatin1String("para:")))
            s = s.mid(5);
        // book:chapter:from-to
        const QStringList parts = s.split(QLatin1Char(':'));
        if (parts.size() >= 3) {
            const int b = parts.at(0).toInt();
            const int c = parts.at(1).toInt();
            const QString range = parts.at(2);
            int vFrom = 0, vTo = 0;
            const int dash = range.indexOf(QLatin1Char('-'));
            if (dash > 0) {
                vFrom = range.left(dash).toInt();
                vTo = range.mid(dash + 1).toInt();
            } else {
                vFrom = vTo = range.toInt();
            }
            if (b > 0 && c > 0 && vFrom > 0)
                showParagraphAnalysis(b, c, vFrom, vTo > 0 ? vTo : vFrom);
        }
        return;
    }

    // Географическое место: place:<id> → справка о месте + статьи из загруженных модулей
    if (!m_showPlaces && (url.scheme().compare(QLatin1String("place"), Qt::CaseInsensitive) == 0
                          || url.toString().startsWith(QLatin1String("place:"), Qt::CaseInsensitive))) {
        return;
    }
    {
        const QString s = url.toString();
        QString payload;
        if (url.scheme().toLower() == QLatin1String("place")) {
            payload = s.mid(QStringLiteral("place:").size());
            if (payload.startsWith(QLatin1String("//")))
                payload = payload.mid(2);
        } else if (s.startsWith(QLatin1String("place:"), Qt::CaseInsensitive)) {
            payload = s.mid(6);
        }
        payload = payload.trimmed();
        if (payload.startsWith(QLatin1Char('/')))
            payload = payload.mid(1);
        payload = payload.section(QLatin1Char('/'), 0, 0).section(QLatin1Char(':'), 0, 0).section(QLatin1Char('?'), 0, 0);
        bool ok = false;
        const int placeId = payload.toInt(&ok);
        if (ok) {
            showPlaceInfo(placeId);
            return;
        }
    }

    // Маркер карт: atlasact:book:chapter:verse → открывает «Карты и атласы»
    {
        const QString s = url.toString();
        QString payload;
        if (url.scheme().toLower() == QLatin1String("atlasact")) {
            payload = s.mid(QStringLiteral("atlasact:").size());
            if (payload.startsWith(QLatin1String("//")))
                payload = payload.mid(2);
        } else if (s.startsWith(QLatin1String("atlasact:"), Qt::CaseInsensitive)) {
            payload = s.mid(9);
        }
        if (!payload.isEmpty()) {
            payload.replace(QLatin1Char('/'), QLatin1Char(':'));
            const QStringList parts = payload.split(QLatin1Char(':'), Qt::SkipEmptyParts);
            if (parts.size() >= 3) {
                const int book = parts.at(0).toInt();
                const int chapter = parts.at(1).toInt();
                const int verse = parts.at(2).toInt();
                if (book > 0 && chapter > 0 && verse > 0) {
                    showMapsForVerse(book, chapter, verse);
                    return;
                }
            }
        }
    }

    // Меню стиха (лупа): verseact:book:chapter:verse  или  vm://...
    {
        const QString s = url.toString();
        QString payload;
        if (url.scheme().toLower() == QLatin1String("verseact")) {
            payload = s.mid(QStringLiteral("verseact:").size());
            if (payload.startsWith(QLatin1String("//")))
                payload = payload.mid(2);
        } else if (s.startsWith(QLatin1String("verseact:"), Qt::CaseInsensitive)) {
            payload = s.mid(9);
        }
        if (!payload.isEmpty()) {
            payload.replace(QLatin1Char('/'), QLatin1Char(':'));
            const QStringList parts = payload.split(QLatin1Char(':'), Qt::SkipEmptyParts);
            if (parts.size() >= 3) {
                const int book = parts.at(0).toInt();
                const int chapter = parts.at(1).toInt();
                const int verse = parts.at(2).toInt();
                if (book > 0 && chapter > 0 && verse > 0)
                    showVerseMenu(book, chapter, verse);
            }
            return;
        }
        if (url.scheme().toLower() == QLatin1String("vm")) {
            QStringList parts;
            if (!url.host().isEmpty())
                parts << url.host();
            QString path = url.path();
            if (path.startsWith(QLatin1Char('/')))
                path = path.mid(1);
            parts += path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
            if (parts.size() >= 3) {
                const int book = parts.at(0).toInt();
                const int chapter = parts.at(1).toInt();
                const int verse = parts.at(2).toInt();
                if (book > 0 && chapter > 0 && verse > 0)
                    showVerseMenu(book, chapter, verse);
            }
            return;
        }
    }

    // Номера Стронга: http://strong.local/G5319
    {
        QString strong;
        const QString host = url.host().toLower();
        if (host == QLatin1String("strong.local") || host == QLatin1String("strong")) {
            strong = url.path();
            if (strong.startsWith(QLatin1Char('/')))
                strong = strong.mid(1);
        } else {
            const QString frag = url.fragment();
            if (frag.startsWith(QLatin1String("strong-"), Qt::CaseInsensitive))
                strong = frag.mid(7);
            else if (url.scheme().toLower() == QLatin1String("strong")) {
                strong = url.path();
                if (strong.startsWith(QLatin1Char('/')))
                    strong = strong.mid(1);
            }
        }
        strong = strong.trimmed();
        if (!strong.isEmpty()) {
            QChar c0 = strong[0].toUpper();
            if (c0 == QLatin1Char('G') || c0 == QLatin1Char('H') || c0.isDigit()) {
                if (c0.isDigit())
                    strong.prepend(QLatin1Char('G'));
                QString article = Module::lookupStrongArticle(strong);
                const QString fromDicts = Module::lookupInDictionaries(strong);
                if (!fromDicts.isEmpty()) {
                    if (!article.isEmpty())
                        article += QStringLiteral(
                            "<div style=\"margin:16px 0;border-top:2px solid #c4b090;\"></div>");
                    article += fromDicts;
                }
                if (article.isEmpty()) {
                    article = QString::fromUtf8(
                        "<p style='color:#666'>Статья Стронга <b>%1</b> не найдена в словарях.<br>"
                        "Установите словарь Стронга / Журомского через «Моя библиотека».</p>")
                        .arg(strong.toHtmlEscaped());
                }
                showWordInfo(article);
                if (m_wordWindow)
                    m_wordWindow->setAudioForStrong(strong);
                return;
            }
        }
    }

    // Ссылки на стихи → только синодальный во всплывающем окне
    {
        const QString sch = url.scheme().toLower();
        if (sch == QLatin1String("ref") || sch == QLatin1String("synref")
            || url.toString().startsWith(QLatin1String("ref:"), Qt::CaseInsensitive)
            || url.toString().startsWith(QLatin1String("synref:"), Qt::CaseInsensitive)) {
            QString book;
            int ch = 0, v1 = 0, v2 = 0;
            if (parseBibleRefUrl(url, &book, &ch, &v1, &v2)) {
                const int canon = canonicalBookNumber(book);
                emit requestOpenReference(canon, book, ch, v1 > 0 ? v1 : 1);
            }
            return;
        }
    }

    // Сноски: note://1  note://t
    {
        const QString scheme0 = url.scheme().toLower();
        if (scheme0 == QLatin1String("note")) {
            // note://n/5  или  note://n/t  — path /5; не используем host (Qt: 5 → 0.0.0.5)
            QString mk = url.path();
            if (mk.startsWith(QLatin1Char('/')))
                mk = mk.mid(1);
            int noteVerse = 0;
            int noteBook = 0;
            int noteChapter = 0;
            const QString noteHost = url.host().toLower();
            // note://nb/<книга>/<глава>/<стих>/<маркер> — из ленты глав
            if (noteHost == QLatin1String("nb")) {
                const QStringList noteParts = mk.split(QLatin1Char('/'), Qt::SkipEmptyParts);
                if (noteParts.size() >= 4) {
                    noteBook = noteParts.at(0).toInt();
                    noteChapter = noteParts.at(1).toInt();
                    noteVerse = noteParts.at(2).toInt();
                    mk = noteParts.at(3);
                }
            } else if (noteHost == QLatin1String("n")) {
                // note://n/<стих>/<маркер> (новый формат) или note://n/<маркер>
                const QStringList noteParts = mk.split(QLatin1Char('/'), Qt::SkipEmptyParts);
                if (noteParts.size() >= 2) {
                    noteVerse = noteParts.at(0).toInt();
                    mk = noteParts.at(1);
                }
            }
            if (noteHost != QLatin1String("nb") && mk.startsWith(QLatin1String("n/")))
                mk = mk.mid(2);
            if (mk.isEmpty()) {
                mk = url.host();
                // 0.0.0.5 → 5
                if (mk.contains(QLatin1Char('.'))) {
                    const QStringList ip = mk.split(QLatin1Char('.'));
                    bool allNum = true;
                    for (const QString &p : ip) {
                        bool ok = false; p.toInt(&ok);
                        if (!ok) { allNum = false; break; }
                    }
                    if (allNum && !ip.isEmpty())
                        mk = ip.last();
                }
            }
            mk = QUrl::fromPercentEncoding(mk.toUtf8()).trimmed();
            if (mk.isEmpty()) {
                QString s = url.toString();
                const int slash = s.lastIndexOf(QLatin1Char('/'));
                if (slash >= 0)
                    mk = s.mid(slash + 1);
            }
            const int book = noteBook > 0 ? noteBook : m_currentBook;
            const int chapter = noteChapter > 0 ? noteChapter : m_currentChapter;
            int verse = noteVerse > 0 ? noteVerse : m_currentVerse;
            if (verse <= 0)
                verse = 1;
            QString bookName = m_module ? m_module->bookNameById(book) : QString();
            QString prefMod;
            if (m_module)
                prefMod = m_module->name();
            QString html = Module::lookupFootnote(bookName, chapter, verse, mk, prefMod);
            html.replace(QStringLiteral("%COLOR_RED%"), QStringLiteral("#c62828"));
            html.replace(QStringLiteral("%COLOR_BLUE%"), QStringLiteral("#1565c0"));
            html.replace(QStringLiteral("%COLOR_BLACK%"), QStringLiteral("#1a120a"));
            html.replace(QLatin1String("class='grcuncial'"),
                         QLatin1String("style='color:#c62828;font-family:serif'"));
            html.replace(QLatin1String("class=\"grcuncial\""),
                         QLatin1String("style='color:#c62828;font-family:serif'"));
            html.replace(QLatin1String("class='grc'"),
                         QLatin1String("style='color:#c62828;font-family:serif'"));
            html.replace(QLatin1String("class=\"grc\""),
                         QLatin1String("style='color:#c62828;font-family:serif'"));
            html.replace(QLatin1String("class='casrc'"),
                         QLatin1String("style='color:#333;font-weight:600'"));
            html.replace(QLatin1String("class=\"casrc\""),
                         QLatin1String("style='color:#333;font-weight:600'"));
            html = linkifyBibleRefs(html);
            showWordInfo(html);
            return;
        }
    }

    // Ссылки на стихи → только синодальный во всплывающем окне
    {
        const QString sch = url.scheme().toLower();
        if (sch == QLatin1String("ref") || sch == QLatin1String("synref")
            || url.toString().startsWith(QLatin1String("ref:"), Qt::CaseInsensitive)
            || url.toString().startsWith(QLatin1String("synref:"), Qt::CaseInsensitive)) {
            QString book;
            int ch = 0, v1 = 0, v2 = 0;
            if (parseBibleRefUrl(url, &book, &ch, &v1, &v2)) {
                const int canon = canonicalBookNumber(book);
                emit requestOpenReference(canon, book, ch, v1 > 0 ? v1 : 1);
            }
            return;
        }
    }

    // Ссылки симфонии/MyBible/комментариев:
    //   mbible:book/chapter/verse
    //   B:book chapter:verse, B:book chapter, B:B:book chapter[:verse]
    //   C:@book chapter:verse (ссылка на комментарий → открываем стих)
    const QString scheme = url.scheme().toLower();
    if (scheme == QLatin1String("mbible") || scheme == QLatin1String("b")
        || scheme == QLatin1String("c")) {
        int book = 0, chapter = 0, verse = 0, verseEnd = 0;
        bool chapterOnly = false;
        QString parsedBookName;
        if (scheme == QLatin1String("mbible")) {
            QString p = url.path();
            if (p.startsWith(QLatin1Char('/')))
                p = p.mid(1);
            if (p.isEmpty())
                p = url.toString(QUrl::RemoveScheme);
            const QStringList parts = p.split(QLatin1Char('/'), Qt::SkipEmptyParts);
            if (parts.size() >= 3) {
                book = parts[0].toInt();
                chapter = parts[1].toInt();
                verse = parts[2].toInt();
                if (parts.size() >= 4 && parts[3].toInt() > 0)
                    verseEnd = parts[3].toInt();
            }
        } else {
            QString s = url.toString();
            if (s.startsWith(QStringLiteral("B:"), Qt::CaseInsensitive)
                || s.startsWith(QStringLiteral("C:"), Qt::CaseInsensitive))
                s = s.mid(2);
            s = s.trimmed();
            // B:B:book chapter[:verse] — второй префикс
            if (s.startsWith(QStringLiteral("B:"), Qt::CaseInsensitive))
                s = s.mid(2).trimmed();
            // C:@book chapter:verse — «@» после префикса
            while (s.startsWith(QLatin1Char('@')) || s.startsWith(QLatin1Char(' ')))
                s = s.mid(1).trimmed();

            static const QRegularExpression reNum(
                QStringLiteral("^\\s*(\\d+)\\s+(\\d+)\\s*:\\s*(\\d+)(?:\\s*[-–—]\\s*(\\d+))?"));
            static const QRegularExpression reNum2(
                QStringLiteral("^\\s*(\\d+)\\s*:\\s*(\\d+)\\s*:\\s*(\\d+)(?:\\s*[-–—]\\s*(\\d+))?"));
            // глава или список/диапазон глав: «230 2», «330 40-48», «540 8,9»
            static const QRegularExpression reChapNum(
                QStringLiteral("^\\s*(\\d+)\\s+(\\d+)(?:\\s*[-–—,]\\s*\\d+)*\\s*$"));
            static const QRegularExpression reName(
                QStringLiteral("^\\s*(.+?)\\s+(\\d+)\\s*:\\s*(\\d+)(?:\\s*[-–—]\\s*(\\d+))?"));
            static const QRegularExpression reName2(
                QStringLiteral("^\\s*(\\d+)\\s+(.+?)\\s+(\\d+)\\s*$"));
            static const QRegularExpression reChapName(
                QStringLiteral("^\\s*(.+?)\\s+(\\d+)\\s*$"));
            auto mNum = reNum.match(s);
            if (!mNum.hasMatch())
                mNum = reNum2.match(s);
            if (mNum.hasMatch()) {
                book = mNum.captured(1).toInt();
                chapter = mNum.captured(2).toInt();
                verse = mNum.captured(3).toInt();
                verseEnd = mNum.captured(4).toInt();
            } else {
                auto mCh = reChapNum.match(s);
                auto mName = reName.match(s);
                if (mCh.hasMatch()) {
                    book = mCh.captured(1).toInt();
                    chapter = mCh.captured(2).toInt();
                    verse = 1;
                    chapterOnly = true;
                } else if (mName.hasMatch()) {
                    parsedBookName = mName.captured(1).trimmed();
                    chapter = mName.captured(2).toInt();
                    verse = mName.captured(3).toInt();
                    verseEnd = mName.captured(4).toInt();
                } else if (reName2.match(s).hasMatch()) {
                    // «B:30 Лев 8» — номер книги, название, глава
                    auto m2 = reName2.match(s);
                    book = m2.captured(1).toInt();
                    parsedBookName = m2.captured(2).trimmed();
                    chapter = m2.captured(3).toInt();
                    verse = 1;
                    chapterOnly = true;
                } else {
                    auto mCh2 = reChapName.match(s);
                    if (mCh2.hasMatch()) {
                        parsedBookName = mCh2.captured(1).trimmed();
                        chapter = mCh2.captured(2).toInt();
                        verse = 1;
                        chapterOnly = true;
                    }
                }
            }
        }

        if ((book > 0 || !parsedBookName.isEmpty()) && chapter > 0 && verse > 0) {
            static const QHash<int, QString> kBooks = []() {
                QHash<int, QString> h;
                const struct { int n; const char *name; } t[] = {
                    {10,"Бытие"},{20,"Исход"},{30,"Левит"},{40,"Числа"},{50,"Второзаконие"},
                    {60,"Иисус Навин"},{70,"Судьи"},{80,"Руфь"},
                    {90,"1 Царств"},{100,"2 Царств"},{110,"3 Царств"},{120,"4 Царств"},
                    {130,"1 Паралипоменон"},{140,"2 Паралипоменон"},{150,"Ездра"},{160,"Неемия"},
                    {190,"Есфирь"},{220,"Иов"},{230,"Псалтирь"},{240,"Притчи"},{250,"Екклесиаст"},
                    {260,"Песнь Песней"},{290,"Исаия"},{300,"Иеремия"},{310,"Плач Иеремии"},
                    {330,"Иезекииль"},{340,"Даниил"},{350,"Осия"},{360,"Иоиль"},{370,"Амос"},
                    {380,"Авдий"},{390,"Иона"},{400,"Михей"},{410,"Наум"},{420,"Аввакум"},
                    {430,"Софония"},{440,"Аггей"},{450,"Захария"},{460,"Малахия"},
                    {470,"Матфей"},{480,"Марк"},{490,"Лука"},{500,"Иоанн"},{510,"Деяния"},
                    {520,"Римлянам"},{530,"1 Коринфянам"},{540,"2 Коринфянам"},
                    {550,"Галатам"},{560,"Ефесянам"},{570,"Филиппийцам"},{580,"Колоссянам"},
                    {590,"1 Фессалоникийцам"},{600,"2 Фессалоникийцам"},
                    {610,"1 Тимофею"},{620,"2 Тимофею"},{630,"Титу"},{640,"Филимону"},
                    {650,"Евреям"},{660,"Иаков"},{670,"1 Петра"},{680,"2 Петра"},
                    {690,"1 Иоанна"},{700,"2 Иоанна"},{710,"3 Иоанна"},{720,"Иуда"},
                    {730,"Откровение"},
                    {165,"2 Ездры"},{468,"3 Ездры"},{170,"Товит"},{180,"Иудифь"},{270,"Премудрость Соломона"},
                    {280,"Премудрость Сираха"},{315,"Послание Иеремии"},{320,"Варух"},
                    {462,"1 Маккавейская"},{464,"2 Маккавейская"},{466,"3 Маккавейская"},
                    {467,"4 Маккавейская"}
                };
                for (const auto &e : t)
                    h.insert(e.n, QString::fromUtf8(e.name));
                return h;
            }();

            auto looksLikeBook = [](const QString &n) {
                if (n.trimmed().size() < 2)
                    return false;
                if (canonicalBookNumber(n) > 0)
                    return true;
                const QString norm = normalizeRuBookAlias(n).toLower();
                static const QStringList extra = {
                    QString::fromUtf8("Товит"), QString::fromUtf8("Иудифь"),
                    QString::fromUtf8("Премудрость Соломона"), QString::fromUtf8("Премудрость Сираха"),
                    QString::fromUtf8("Варух"), QString::fromUtf8("Послание Иеремии"),
                    QString::fromUtf8("1 Маккавейская"), QString::fromUtf8("2 Маккавейская"),
                    QString::fromUtf8("3 Маккавейская"), QString::fromUtf8("4 Маккавейская"),
                    QString::fromUtf8("2 Ездры"), QString::fromUtf8("3 Ездры")
                };
                for (const QString &e : extra) {
                    if (norm == e.toLower())
                        return true;
                }
                return false;
            };

            if (!parsedBookName.isEmpty() && !looksLikeBook(parsedBookName)) {
                // «нав60 6:21» и т.п. — отбросить цифры в конце имени книги
                static const QRegularExpression reTailDigits(QStringLiteral("\\d+$"));
                QString stripped = parsedBookName;
                stripped.remove(reTailDigits);
                if (looksLikeBook(stripped))
                    parsedBookName = stripped;
            }

            QString bookName = parsedBookName;
            if (bookName.isEmpty() && book > 0) {
                // Нумерация MyBible: единая для комментариев, словарей и симфоний.
                // Не берём имя из m_module: у словарей books — это алфавитные разделы.
                if (kBooks.contains(book)) {
                    bookName = kBooks.value(book);
                } else if (book >= 1 && book <= 66) {
                    static const char *stdBooks[] = {
                        "", "Бытие", "Исход", "Левит", "Числа", "Второзаконие",
                        "Иисус Навин", "Судьи", "Руфь", "1 Царств", "2 Царств",
                        "3 Царств", "4 Царств", "1 Паралипоменон", "2 Паралипоменон", "Ездра", "Неемия",
                        "Есфирь", "Иов", "Псалтирь", "Притчи", "Екклесиаст",
                        "Песнь Песней", "Исаия", "Иеремия", "Плач Иеремии", "Иезекииль", "Даниил",
                        "Осия", "Иоиль", "Амос", "Авдий", "Иона", "Михей", "Наум", "Аввакум",
                        "Софония", "Аггей", "Захария", "Малахия",
                        "Матфей", "Марк", "Лука", "Иоанн", "Деяния",
                        "Римлянам", "1 Коринфянам", "2 Коринфянам", "Галатам", "Ефесянам",
                        "Филиппийцам", "Колоссянам", "1 Фессалоникийцам", "2 Фессалоникийцам",
                        "1 Тимофею", "2 Тимофею", "Титу", "Филимону", "Евреям",
                        "Иаков", "1 Петра", "2 Петра", "1 Иоанна", "2 Иоанна", "3 Иоанна", "Иуда",
                        "Откровение"
                    };
                    if (book < int(sizeof(stdBooks)/sizeof(stdBooks[0])))
                        bookName = QString::fromUtf8(stdBooks[book]);
                }
                if (bookName.isEmpty() && m_module) {
                    const QString fromModule = m_module->bookNameById(book);
                    if (looksLikeBook(fromModule))
                        bookName = fromModule;
                }
            }

            if (!bookName.isEmpty()) {
                showWordInfo(htmlSynodalOnly(bookName, chapter, verse,
                                             chapterOnly ? -1
                                                         : (verseEnd > verse ? verseEnd : verse)));
            }
        }
        return;
    }

    if (scheme == QLatin1String("chnav")) {
        // href="chnav:prev" / "chnav:next" — path, host или opaque
        QString cmd = url.path();
        if (cmd.startsWith(QLatin1Char('/')))
            cmd = cmd.mid(1);
        if (cmd.isEmpty())
            cmd = url.host();
        if (cmd.isEmpty()) {
            QString s = url.toString(QUrl::RemoveScheme);
            if (s.startsWith(QLatin1Char('/')))
                s = s.mid(1);
            cmd = s;
        }
        cmd = cmd.toLower().trimmed();
        if (cmd.startsWith(QLatin1String("prev")))
            onPrevChapter();
        else if (cmd.startsWith(QLatin1String("next")))
            onNextChapter();
        return;
    }

    if (scheme == QLatin1String("menu")) {
        QString path = url.path();
        if (path.startsWith(QLatin1Char('/'))) path = path.mid(1);
        QStringList parts = path.split('/');
        if (parts.size() < 3 && !url.host().isEmpty()) {
            parts = (QStringList() << url.host()) + parts;
        }
        if (parts.size() >= 3) {
            int book = parts[0].toInt();
            int chapter = parts[1].toInt();
            int verse = parts[2].toInt();

            QMenu menu(this);
            menu.setWindowFlags(menu.windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
            menu.setAttribute(Qt::WA_TranslucentBackground);
            menu.setStyleSheet(Theme::instance().menuStyleSheet());
            QAction *actCopy = menu.addAction(makeMenuCopyIcon(), QString::fromUtf8("Копировать стих"));
            QAction *actCompare = menu.addAction(makeMenuCompareIcon(), QString::fromUtf8("Сравнить переводы"));
            QAction *actComment = menu.addAction(makeMenuCommentIcon(), QString::fromUtf8("Комментарии и толкования"));

            QAction *chosen = menu.exec(QCursor::pos());
            auto getRef = [this](int b, int c, int v) {
                QString bname = m_module ? m_module->bookShortNameById(b) : QString();
                if (bname.isEmpty() || bname == QString::number(b)) {
                    bname = m_module ? m_module->bookNameById(b) : QString();
                }
                if (bname.isEmpty()) bname = QString::number(b);
                return QStringLiteral("%1 %2:%3").arg(bname).arg(c).arg(v);
            };

            if (chosen == actCopy) {
                const QString clean = plainFromVerseHtml(
                    m_module->getVerseText(book, chapter, verse), m_showStrongNums);
                QString bname = m_module->bookNameById(book);
                if (bname.isEmpty())
                    bname = QString::number(book);
                const QString ref = makeVerseRef(bname, chapter, verse);
                const QString clip = clean.isEmpty() ? ref : (ref + QLatin1Char('\n') + clean);
                if (QClipboard *cb = QGuiApplication::clipboard())
                    cb->setText(clip);
                notifyCopied(this, ref);
            } else if (chosen == actCompare) {
                QString refStr = getRef(book, chapter, verse);
                QString html = QString::fromUtf8("<div class='ref-title'>Сравнение переводов: %1</div>")
                                   .arg(refStr.toHtmlEscaped());
                const QStringList roots = {
                    QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modules"),
                    QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules"),
                    QStringLiteral("/usr/share/bibleapp/modules")
                };
                int found = 0;
                for (const QString &root : roots) {
                    QDir dir(root);
                    if (!dir.exists()) continue;
                    for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                        Module mod(dir.absoluteFilePath(folder));
                        if (!mod.isValid() || !mod.isBibleText()) continue;
                        // Исключаем текущий модуль (Синодальный)
                        if (m_module && mod.path() == m_module->path()) continue;

                        int targetBook = mod.findBookIdMatching(m_module, book);
                        if (targetBook <= 0) continue;

                        QString t = mod.getVerseText(targetBook, chapter, verse);
                        if (!t.isEmpty()) {
                            QString mRef = QStringLiteral("%1 %2:%3").arg(mod.bookShortNameById(targetBook)).arg(chapter).arg(verse);
                            html += QString::fromUtf8("<div style='margin-bottom:12px; padding-bottom:8px; border-bottom:1px solid #e8dcc8;'>"
                                                      "<div style='color:#6a5a40; font-size:12px; margin-bottom:4px;'><b>%1</b> · %2</div>"
                                                      "<div style='color:#1a120a; line-height:1.45;'>%3</div></div>")
                                        .arg(mod.name().toHtmlEscaped(), mRef.toHtmlEscaped(), t);
                            found++;
                        }
                    }
                }
                if (found == 0) {
                    html += QString::fromUtf8("<p class='hint'>Другие переводы для этого стиха не найдены.</p>");
                }
                showWordInfo(html);
            } else if (chosen == actComment) {
                QString refStr = getRef(book, chapter, verse);
                QString html = QString::fromUtf8("<div class='ref-title'>Комментарии и толкования: %1</div>")
                                   .arg(refStr.toHtmlEscaped());
                const QStringList roots = {
                    QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/modules"),
                    QCoreApplication::applicationDirPath() + QStringLiteral("/../share/bibleapp/modules"),
                    QStringLiteral("/usr/share/bibleapp/modules")
                };
                int found = 0;
                for (const QString &root : roots) {
                    QDir dir(root);
                    if (!dir.exists()) continue;
                    for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                        Module mod(dir.absoluteFilePath(folder));
                        if (!mod.isValid() || !mod.isCommentary()) continue;

                        int targetBook = mod.findBookIdMatching(m_module, book);
                        if (targetBook <= 0) continue;

                        QString t = mod.getVerseText(targetBook, chapter, verse);
                        if (t.isEmpty()) {
                            // Пробуем общий комментарий на главу (стих 0)
                            t = mod.getVerseText(targetBook, chapter, 0);
                        }
                        if (!t.isEmpty()) {
                            html += QString::fromUtf8("<div style='margin-bottom:12px; padding-bottom:8px; border-bottom:1px solid #e8dcc8;'>"
                                                      "<div style='color:#6a5a40; font-size:12px; margin-bottom:4px;'><b>%1</b></div>"
                                                      "<div style='color:#1a120a; line-height:1.45;'>%2</div></div>")
                                        .arg(mod.name().toHtmlEscaped(), t);
                            found++;
                        }
                    }
                }
                if (found == 0) {
                    html += QString::fromUtf8("<p class='hint'>Комментарии для этого стиха не найдены.</p>");
                }
                showWordInfo(html);
            }
        }
        return;
    }

    // Значок ‖ у стиха → список параллельных мест справа (вкладка «История»)
    if (url.scheme() == QLatin1String("xref")
        || url.toString().startsWith(QLatin1String("xref:"), Qt::CaseInsensitive)) {
        QString s = url.toString();
        QString payload;
        if (url.scheme().toLower() == QLatin1String("xref")) {
            payload = url.path();
            if (payload.startsWith(QLatin1Char('/')))
                payload = payload.mid(1);
            if (payload.isEmpty())
                payload = url.host() + (url.path().isEmpty() ? QString() : url.path());
            if (payload.isEmpty())
                payload = s.mid(QStringLiteral("xref:").size());
        } else {
            payload = s.mid(QStringLiteral("xref:").size());
        }
        const QStringList parts = payload.split(QLatin1Char(':'));
        if (parts.size() >= 3) {
            int book = parts[0].toInt();
            int chapter = parts[1].toInt();
            int verse = parts[2].toInt();
            if (book <= 0)
                book = m_currentBook;
            if (chapter <= 0)
                chapter = m_currentChapter;
            showParallelsForVerse(book, chapter, verse);
        }
        return;
    }

    if (url.scheme() == QStringLiteral("v")) {
        // Клик по номеру стиха: параллели
        QString path = url.path();
        if (path.startsWith('/')) path = path.mid(1);
        // host may hold book if URL is v://book/chapter/verse
        QStringList parts = path.split('/');
        if (parts.size() < 3 && !url.host().isEmpty()) {
            parts = (QStringList() << url.host()) + parts;
        }
        if (parts.size() >= 3) {
            int book = parts[0].toInt();
            int chapter = parts[1].toInt();
            int verse = parts[2].toInt();
            if (book <= 0) book = m_currentBook;
            if (chapter <= 0) chapter = m_currentChapter;

            // Только параллельные места справа — панель греческого слова не трогаем
            showParallelsForVerse(book, chapter, verse);
        }
        return;
    }

    if (scheme == QLatin1String("s") || scheme == QLatin1String("dict")) {
        QString topic = url.path();
        if (topic.startsWith(QLatin1Char('/'))) topic = topic.mid(1);
        if (topic.isEmpty()) topic = url.host();
        if (topic.isEmpty()) {
            QString s = url.toString(QUrl::RemoveScheme);
            if (s.startsWith(QLatin1Char(':'))) s = s.mid(1);
            if (s.startsWith(QLatin1String("//"))) s = s.mid(2);
            topic = s;
        }
        topic = QUrl::fromPercentEncoding(topic.toUtf8()).trimmed();
        QString html = Module::lookupInDictionaries(topic);
        if (html.isEmpty()) {
            html = QString::fromUtf8(
                       "<i>Статья «%1» не найдена в установленных словарях.</i><br/>"
                       "<span style='color:#666;font-size:12px'>"
                       "Установите словарь Стронга / лексикон через «Моя библиотека» → "
                       "«Менеджер модулей» → «MyBible».</span>")
                       .arg(topic.toHtmlEscaped());
        }
        showWordInfo(html);
        return;
    }

    if (scheme != QLatin1String("w"))
        return;

    QUrlQuery q(url);
    QString word = QUrl::fromPercentEncoding(q.queryItemValue(QStringLiteral("g")).toUtf8());
    QString meaning = QUrl::fromPercentEncoding(q.queryItemValue(QStringLiteral("m")).toUtf8());
    QString strong = QUrl::fromPercentEncoding(q.queryItemValue(QStringLiteral("s")).toUtf8());
    // Qt иногда не разбирает query у нестандартной схемы w:// — достаём вручную
    if (strong.isEmpty() || word.isEmpty()) {
        const QString full = url.toString();
        auto grab = [&](const QString &key) -> QString {
            const QString mark = key + QLatin1Char('=');
            int p = full.indexOf(mark, 0, Qt::CaseInsensitive);
            if (p < 0)
                return {};
            p += mark.size();
            int end = full.indexOf(QLatin1Char('&'), p);
            if (end < 0)
                end = full.size();
            return QUrl::fromPercentEncoding(full.mid(p, end - p).toUtf8()).trimmed();
        };
        if (word.isEmpty())
            word = grab(QStringLiteral("g"));
        if (meaning.isEmpty())
            meaning = grab(QStringLiteral("m"));
        if (strong.isEmpty())
            strong = grab(QStringLiteral("s"));
    }
    strong = strong.trimmed().toUpper();
    if (!strong.isEmpty() && strong.at(0).isDigit())
        strong.prepend(QLatin1Char('G'));
    if (strong.isEmpty() && !url.path().isEmpty()) {
        // запасной путь: w://G976/...
        QString pth = url.path();
        if (pth.startsWith(QLatin1Char('/')))
            pth = pth.mid(1);
        if (pth.startsWith(QLatin1Char('G')) || pth.startsWith(QLatin1Char('H'))
            || pth.startsWith(QLatin1Char('g')) || pth.startsWith(QLatin1Char('h')))
            strong = pth.split(QLatin1Char('/')).value(0);
    }

    if (word.isEmpty()) {
        QString s = url.toString();
        if (s.startsWith("w:"))
            s = s.mid(2);
        int bar = s.indexOf('|');
        if (bar >= 0) {
            word = QUrl::fromPercentEncoding(s.left(bar).toUtf8());
            meaning = QUrl::fromPercentEncoding(s.mid(bar + 1).toUtf8());
        } else {
            word = QUrl::fromPercentEncoding(s.toUtf8());
        }
    }
    // Иногда вместо слова приходит строка запроса вида "/?s=G3962" —
    // это номер Стронга, а не слово. Чистим, чтобы не было «мусора» в шапке.
    if (!word.isEmpty()) {
        const QString w = word.trimmed();
        if (w.startsWith(QLatin1Char('?')) || w.startsWith(QLatin1String("/?"))
            || w.startsWith(QLatin1String("s="), Qt::CaseInsensitive)
            || w.contains(QLatin1String("?s="), Qt::CaseInsensitive)) {
            static const QRegularExpression reS(
                QStringLiteral("(?:^|[?&])s=([GHgh]?\\d+)"));
            const auto m = reS.match(w);
            if (m.hasMatch() && strong.isEmpty())
                strong = m.captured(1).toUpper();
            if (!strong.isEmpty() && strong.at(0).isDigit())
                strong.prepend(QLatin1Char('G'));
            word.clear();
        }
    }

    // Поиск в фоне — UI не блокируется; окно только с готовым текстом
    const QString wordCopy = word;
    const QString strongCopy = strong;
    const QString meaningCopy = meaning;
    QPointer<BibleView> self(this);

    // Окно справки показываем сразу, чтобы клик давал отклик
    {
        QString label = wordCopy.trimmed();
        if (label.isEmpty())
            label = strongCopy.trimmed();
        QString loading = QString::fromUtf8("<p style='color:#666'>Идёт поиск…</p>");
        if (!label.isEmpty())
            loading = QString::fromUtf8("<p style='color:#666'>Идёт поиск: <b>%1</b>…</p>")
                          .arg(label.toHtmlEscaped());
        showWordInfo(loading);
    }
    // Готовый результат ДОЛЖЕН заменить заглушку «Идёт поиск…», а не добавить
    // её в историю: иначе «Назад» вернёт на заглушку, а не на текст, который читали.
    const int lookupId = m_wordWindow ? m_wordWindow->beginPendingLookup() : 0;

    QThread *worker = QThread::create([self, wordCopy, strongCopy, meaningCopy, lookupId]() {
        QString html;
        QString strongNorm = strongCopy.trimmed().toUpper();
        if (!strongNorm.isEmpty() && strongNorm.at(0).isDigit())
            strongNorm.prepend(QLatin1Char('G'));
        // Нет номера Стронга — быстро ищем его по греческой лемме
        if (strongNorm.isEmpty() && !wordCopy.trimmed().isEmpty())
            strongNorm = Module::lookupStrongByLemma(wordCopy);

        auto relevant = [&](const QString &article) -> bool {
            if (article.isEmpty())
                return false;
            if (!strongNorm.isEmpty()) {
                // статья должна относиться к этому номеру
                if (article.contains(strongNorm, Qt::CaseInsensitive))
                    return true;
                QString digits = strongNorm.mid(1);
                while (digits.startsWith(QLatin1Char('0')) && digits.size() > 1)
                    digits = digits.mid(1);
                if (article.contains(digits))
                    return true;
                return false;
            }
            if (!wordCopy.isEmpty() && article.contains(wordCopy, Qt::CaseInsensitive))
                return true;
            // нормализованная форма без диакритики
            const QString nfd = wordCopy.normalized(QString::NormalizationForm_D);
            QString stripped;
            for (QChar ch : nfd) {
                if (ch.category() == QChar::Mark_NonSpacing
                    || ch.category() == QChar::Mark_SpacingCombining)
                    continue;
                stripped.append(ch);
            }
            if (!stripped.isEmpty() && article.contains(stripped, Qt::CaseInsensitive))
                return true;
            return true; // нет строгих критериев — принимаем
        };

        if (!strongNorm.isEmpty()) {
            const QString article = Module::lookupStrongArticle(strongNorm);
            if (relevant(article))
                html = article;
            // lookupStrongArticle уже включает статьи из словарей — не дублируем
            if (!html.contains(QLatin1String("dict-hero"))) {
                const QString fromDicts = Module::lookupInDictionaries(strongNorm);
                if (relevant(fromDicts)) {
                    if (!html.isEmpty())
                        html += QStringLiteral(
                            "<div style=\"margin:16px 0;border-top:2px solid #c4b090;\"></div>");
                    html += fromDicts;
                }
            }
        }

        if (html.isEmpty() && !wordCopy.isEmpty()) {
            const QString byWord = Module::lookupInDictionaries(wordCopy);
            if (relevant(byWord))
                html = byWord;
        }

        // Ключи только если словари пусты; отсекаем явно чужой номер.
        // Для греческого/еврейского слова без номера Стронга полный поиск
        // по толкованиям слишком долгий — пропускаем его.
        if (html.isEmpty() && (!strongNorm.isEmpty() || !wordCopy.isEmpty())) {
            bool origLang = false;
            for (QChar ch : wordCopy) {
                const uint u = ch.unicode();
                if ((u >= 0x0370 && u <= 0x03FF) || (u >= 0x1F00 && u <= 0x1FFF)
                    || (u >= 0x0590 && u <= 0x05FF)) {
                    origLang = true;
                    break;
                }
            }
            if (!(strongNorm.isEmpty() && origLang)) {
                const QString keys = Module::lookupInCommentaries(wordCopy, strongNorm);
                if (relevant(keys))
                    html = keys;
            }
        }

        if (html.isEmpty()) {
            QString meaning = Module::lookupGloss(wordCopy);
            if (meaning.isEmpty() || meaning == QString::fromUtf8("—"))
                meaning = meaningCopy;
            html = QString::fromUtf8(
                "<p><b>%1</b>%2%3</p>"
                "<p style='color:#666;font-size:12px'>Полная статья в словарях не найдена. "
                "Проверьте, что установлены словари Стронга / Журомского.</p>")
                       .arg(wordCopy.toHtmlEscaped(),
                            strongNorm.isEmpty()
                                ? QString()
                                : QString::fromUtf8(" · <b>%1</b>").arg(strongNorm.toHtmlEscaped()),
                            (meaning.isEmpty() || meaning == QString::fromUtf8("—"))
                                ? QString()
                                : QString::fromUtf8(" — %1").arg(meaning.toHtmlEscaped()));
        } else if ((!strongNorm.isEmpty() || !wordCopy.isEmpty())
                   && !html.contains(QLatin1String("dict-hero"))) {
            const QString head = QString::fromUtf8(
                "<div class='dict-hero'><div class='dict-hero-top'>"
                "<span class='dict-strong'>%1</span>%2</div></div>")
                .arg(wordCopy.isEmpty() ? strongNorm.toHtmlEscaped() : wordCopy.toHtmlEscaped(),
                     (!strongNorm.isEmpty() && !wordCopy.isEmpty())
                         ? QStringLiteral("&nbsp;<span class='dict-module'>%1</span>").arg(strongNorm.toHtmlEscaped())
                         : QString());
            html = head + html;
        }

        // Произношение (русская практическая транскрипция, совпадает с озвучкой)
        if (!strongNorm.isEmpty()) {
            QString tr = Module::wordStudyPron(strongNorm);
            QString label = QStringLiteral("Произношение");
            if (tr.isEmpty()) {
                tr = Module::wordStudyTranslit(strongNorm);
                label = QStringLiteral("Транслитерация");
            }
            if (!tr.isEmpty())
                html += QStringLiteral("<div style='margin:6px 0;color:#6a5a42;font-size:13px;'><i>%1: %2</i></div>").arg(label, tr.toHtmlEscaped());
        }
        // Вхождения слова по всей Библии (word study)
        if (!strongNorm.isEmpty()) {
            const QString occ = Module::wordStudyOccurrencesHtml(strongNorm, 50);
            if (!occ.isEmpty())
                html += occ;
        }

        if (!self)
            return;
        const QString htmlOut = html;
        const QString strongForAudio = strongNorm;
        QMetaObject::invokeMethod(self.data(), [self, htmlOut, strongForAudio, lookupId]() {
            if (!self)
                return;
            // Если пользователь уже ушёл с заглушки (нажал «Назад») — не уводим его.
            if (!self->m_wordWindow || !self->m_wordWindow->consumePendingLookup(lookupId))
                return;
            self->showWordInfo(htmlOut, true);
            if (self->m_wordWindow)
                self->m_wordWindow->setAudioForStrong(strongForAudio);
        }, Qt::QueuedConnection);
    });
    QObject::connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void BibleView::showWordInfo(const QString &html, bool replaceCurrent)
{
    if (!m_wordWindow) {
        QWidget *top = window();
        m_wordWindow = new WordInfoWindow(top);
        m_wordWindow->setExternalAnchorHandler([this](const QUrl &url) {
            onAnchorClicked(url);
        });
        m_wordWindow->setOnClosed([this]() {
            if (m_textView)
                m_textView->setExtraSelections({});
        });
    }
    m_wordWindow->setShowStrongNums(m_showStrongNums);
    // Из окна справки — сразу чистим HTML, если Σ выкл (не только при отрисовке)
    QString htmlOut = html;
    // Фильтр карт имеет смысл только для карточки места.
    if (!htmlOut.contains(QStringLiteral("OpenBible.info Bible Geocoding"))) {
        if (m_wordWindow)
            m_wordWindow->clearMapsFilterContext();
    }
    if (!m_showStrongNums)
        htmlOut = stripStrongNums(htmlOut);
    // Из окна справки (клик по ссылке/греческому) — navigateTo, история «Назад» сохраняется
    const bool isTranslations = htmlOut.contains(QString::fromUtf8("Переводов:"));
    // Красивый заголовок окна по номеру Стронга или греческому слову
    QString docTitle;
    {
        static const QRegularExpression reBadge(
            QStringLiteral("class='dict-strong'>([^<]+)<"));
        auto mb = reBadge.match(htmlOut);
        if (mb.hasMatch()) {
            const QString badge = mb.captured(1).trimmed();
            // dict-strong используется и для номеров Стронга, и для тем словарных
            // статей (места, слова). Озвучка и заголовок «Стронг …» нужны только
            // для настоящих номеров Стронга (G/H + цифры).
            static const QRegularExpression reStrongNum(
                QStringLiteral("^[GHgh]\\d+$"));
            if (reStrongNum.match(badge).hasMatch())
                docTitle = QString::fromUtf8("Стронг %1").arg(badge);
        } else {
            static const QRegularExpression reLemma(
                QStringLiteral("class='dict-lemma'>([^<]+)<"));
            auto ml = reLemma.match(htmlOut);
            if (ml.hasMatch())
                docTitle = QString::fromUtf8("Слово %1").arg(ml.captured(1).trimmed());
        }
    }
    // Озвучка Стронга должна следовать за показом статьи, а не только за кликом
    // во внешнем тексте — иначе при навигации внутри справки аудио «залипает».
    if (docTitle.startsWith(QString::fromUtf8("Стронг "))) {
        const QString strongNum = docTitle.mid(QString::fromUtf8("Стронг ").size()).trimmed();
        if (!strongNum.isEmpty())
            m_wordWindow->setAudioForStrong(strongNum);
    } else if (m_wordWindow) {
        // Для не-стронговых статей (места, словари) плеер не нужен.
        m_wordWindow->setAudioFile(QString());
    }
    if (m_wordWindow->isVisible() || m_wordWindow->isNestedRequest()) {
        QString title = QString::fromUtf8("Справка");
        if (isTranslations)
            title = QString::fromUtf8("Переводы");
        else if (!docTitle.isEmpty())
            title = docTitle;
        else if (m_showStrongNums
                 && (htmlOut.contains(QLatin1String("G")) || htmlOut.contains(QString::fromUtf8("Стронг"))))
            title = QString::fromUtf8("Стронг / слово");
        if (replaceCurrent)
            m_wordWindow->replacePage(title, htmlOut);
        else
            m_wordWindow->navigateTo(title, htmlOut);
    } else {
        m_wordWindow->setHtml(htmlOut);
        if (!docTitle.isEmpty())
            m_wordWindow->setDocTitle(docTitle);
    }
}

void BibleView::addHistoryEntry(int book, int chapter, int verse)
{
    if (!m_module || book <= 0 || chapter < 0)
        return;
    const QString modName = m_module->name();
    QString bookName = modName;
    QString bookShort;
    for (const auto &b : m_module->books()) {
        if (b.id == book) {
            // fullName для подсказки; shortName / канон. аббр. — в списке
            bookName = !b.fullName.isEmpty() ? b.fullName
                     : (!b.shortName.isEmpty() ? b.shortName : modName);
            bookShort = b.shortName;
            break;
        }
    }
    const int v = verse > 0 ? verse : 1;
    // Короткая подпись места: для Библии — «Быт 1:1», для словаря — раздел и статья
    QString place;
    if (m_module->isBibleText() || m_module->isCommentary()) {
        int canon = m_module->canonicalBookNumber(book);
        QString abbr;
        if (canon >= 1 && canon <= 66)
            abbr = Module::bookAbbr(canon);
        if (abbr.isEmpty() || abbr == QString::number(canon))
            abbr = !bookShort.isEmpty() ? bookShort : bookName;
        place = QStringLiteral("%1 %2:%3").arg(abbr).arg(chapter).arg(v);
    } else {
        place = bookName;
        if (v > 1)
            place += QStringLiteral(" · %1").arg(v);
    }
    place.replace(QLatin1Char('|'), QLatin1Char('/'));
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("dd.MM HH:mm"));
    // формат: module|bookId|chapter|verse|bookName|place|stamp
    const QString entry = QStringLiteral("%1|%2|%3|%4|%5|%6|%7")
                              .arg(modName)
                              .arg(book)
                              .arg(chapter)
                              .arg(v)
                              .arg(bookName)
                              .arg(place)
                              .arg(stamp);

    QSettings &s = appSettings();
    QStringList list = s.value(QStringLiteral("history/entries")).toStringList();
    // убрать дубликат того же места (в т.ч. старый формат без подписи места)
    for (int i = list.size() - 1; i >= 0; --i) {
        const QStringList pp = list.at(i).split(QLatin1Char('|'));
        if (pp.size() >= 4 && pp[0] == modName && pp[1].toInt() == book
            && pp[2].toInt() == chapter && pp[3].toInt() == v)
            list.removeAt(i);
    }
    list.prepend(entry);
    while (list.size() > 200)
        list.removeLast();
    s.setValue(QStringLiteral("history/entries"), list);
    s.sync();
    refreshHistoryList();
    emit historyChanged();
}

void BibleView::loadHistory()
{
    refreshHistoryList();
}

void BibleView::saveHistory()
{
    // уже пишется в addHistoryEntry / onClearHistory
}

/** Короткое имя модуля для списков: (НРП) / Син / Винок. … */
static QString shortModuleLabel(const QString &fullName)
{
    if (fullName.isEmpty())
        return QString::fromUtf8("?");
    // Явная аббревиатура в скобках: «Новый русский перевод (НРП), 2023»
    static const QRegularExpression reParen(
        QStringLiteral("\\(([^)]{1,16})\\)"));
    const auto pm = reParen.match(fullName);
    if (pm.hasMatch()) {
        const QString inside = pm.captured(1).trimmed();
        if (!inside.isEmpty() && inside.size() <= 12)
            return inside;
    }
    const QString n = fullName.toLower();
    if (n.contains(QString::fromUtf8("симфон")))
        return QString::fromUtf8("Симфония");
    if (n.contains(QLatin1String("dictionary")) || n.contains(QString::fromUtf8("словарь"))
        || n.contains(QString::fromUtf8("словарн")))
        return QString::fromUtf8("Словарь");
    if (n.contains(QString::fromUtf8("энциклопед")) || n.contains(QLatin1String("encyclop")))
        return QString::fromUtf8("Энцикл.");
    if (n.contains(QLatin1String("comment")) || n.contains(QString::fromUtf8("коммент"))
        || n.contains(QString::fromUtf8("толкован")))
        return QString::fromUtf8("Коммент.");
    if (n.contains(QString::fromUtf8("синодальн")))
        return QString::fromUtf8("Син");
    if (n.contains(QString::fromUtf8("винокур")))
        return QString::fromUtf8("Винок.");
    if (n.contains(QString::fromUtf8("радостн")))
        return QString::fromUtf8("РВ");
    if (n.contains(QString::fromUtf8("подстроч"))
        || n.contains(QLatin1String("interlinear"))
        || n.contains(QString::fromUtf8("греческ")))
        return QString::fromUtf8("Подстр.");
    if (n.contains(QString::fromUtf8("церковнослав")) || n.contains(QLatin1String("цсл")))
        return QString::fromUtf8("ЦСЛ");
    if (n.contains(QLatin1String("kjv")) || n.contains(QString::fromUtf8("корол")))
        return QStringLiteral("KJV");
    if (n.contains(QLatin1String("esv")))
        return QStringLiteral("ESV");
    if (n.contains(QLatin1String("nasb")))
        return QStringLiteral("NASB");
    // Первая часть до запятой / тире, усечённая
    QString cut = fullName.section(QLatin1Char(','), 0, 0);
    cut = cut.section(QString::fromUtf8("—"), 0, 0).section(QLatin1Char('-'), 0, 0).trimmed();
    if (cut.size() > 14)
        cut = cut.left(12) + QString::fromUtf8("…");
    return cut.isEmpty() ? fullName.left(12) : cut;
}

/** Место для строки истории: «Мф 16:18» (канонич. аббр.). */
static QString historyPlaceLabel(Module *mod, int bookId, int chapter, int verse, const QString &bookName)
{
    int canon = bookId;
    if (mod) {
        const int n = mod->canonicalBookNumber(bookId);
        if (n > 0)
            canon = n;
    }
    QString bookPart;
    if (canon >= 1 && canon <= 66)
        bookPart = Module::bookAbbr(canon);
    if (bookPart.isEmpty() || bookPart == QString::number(canon)
        || bookPart == QString::number(bookId)) {
        QString n = bookName.trimmed();
        if (n.startsWith(QString::fromUtf8("От ")))
            n = n.mid(3);
        else if (n.startsWith(QString::fromUtf8("К ")))
            n = n.mid(2);
        else if (n.startsWith(QString::fromUtf8("Книга ")))
            n = n.mid(6);
        const QString low = n.toLower();
        auto setIf = [&](const char *key, const char *abbr) {
            if (bookPart.isEmpty() && low.contains(QString::fromUtf8(key)))
                bookPart = QString::fromUtf8(abbr);
        };
        setIf("матфе", "Мф");
        setIf("марк", "Мк");
        setIf("лук", "Лк");
        setIf("иоанн", "Ин");
        setIf("деяни", "Деян");
        setIf("римлян", "Рим");
        setIf("коринф", "Кор");
        setIf("галатам", "Гал");
        setIf("ефесян", "Еф");
        setIf("филиппий", "Флп");
        setIf("колоссян", "Кол");
        setIf("фессалоник", "Фес");
        setIf("тимофе", "Тим");
        setIf("иаков", "Иак");
        setIf("петр", "Пет");
        setIf("иуд", "Иуд");
        setIf("евре", "Евр");
        setIf("откровен", "Откр");
        setIf("бытие", "Быт");
        setIf("исход", "Исх");
        setIf("псалт", "Пс");
        setIf("псалм", "Пс");
        setIf("притч", "Прит");
        setIf("исаи", "Ис");
        setIf("иерем", "Иер");
        setIf("иезек", "Иез");
        if (bookPart.isEmpty()) {
            bookPart = n;
            if (bookPart.size() > 12)
                bookPart = bookPart.left(10) + QString::fromUtf8("…");
        }
    }
    if (verse > 0)
        return QStringLiteral("%1 %2:%3").arg(bookPart).arg(chapter).arg(verse);
    return QStringLiteral("%1 %2").arg(bookPart).arg(chapter);
}

void BibleView::refreshHistoryList()
{
    if (!m_historyList)
        return;
    m_historyList->clear();
    QSettings &s = appSettings();
    const QStringList list = s.value(QStringLiteral("history/entries")).toStringList();
    for (const QString &raw : list) {
        const QStringList p = raw.split(QLatin1Char('|'));
        if (p.size() < 5)
            continue;
        const QString mod = p[0];
        const int book = p[1].toInt();
        const int chapter = p[2].toInt();
        const int verse = p[3].toInt();
        const QString bookName = p[4];
        const QString place = (p.size() >= 6 && !p[5].isEmpty())
            ? p[5]
            : historyPlaceLabel(m_module, book, chapter, verse, bookName);
        const QString stamp = (p.size() >= 7) ? p[6] : QString();
        const QString modShort = shortModuleLabel(mod);
        // «Наум 1:1 · НРП · 19.12 21:45»
        QString label = QString::fromUtf8("%1 · %2").arg(place, modShort);
        if (!stamp.isEmpty())
            label += QString::fromUtf8("  %1").arg(stamp);
        auto *item = new QListWidgetItem(label, m_historyList);
        item->setData(Qt::UserRole, mod);
        item->setData(Qt::UserRole + 1, book);
        item->setData(Qt::UserRole + 2, chapter);
        item->setData(Qt::UserRole + 3, verse);
        item->setToolTip(QString::fromUtf8("%1\n%2 %3:%4")
                             .arg(mod, bookName)
                             .arg(chapter)
                             .arg(verse));
    }
}

void BibleView::recordHistoryPlace()
{
    if (!m_module || !m_module->isValid() || m_currentBook <= 0)
        return;
    addHistoryEntry(m_currentBook, m_currentChapter,
                    m_currentVerse > 0 ? m_currentVerse : 1);
}

void BibleView::onHistoryClicked()
{
    if (!m_historyList)
        return;
    auto *item = m_historyList->currentItem();
    if (!item || !item->data(Qt::UserRole + 1).isValid())
        return;
    const QString modName = item->data(Qt::UserRole).toString();
    const int book = item->data(Qt::UserRole + 1).toInt();
    const int chapter = item->data(Qt::UserRole + 2).toInt();
    const int verse = item->data(Qt::UserRole + 3).toInt();

    // Открыть нужный модуль и место — это делает MainWindow (у него список модулей)
    emit requestOpenHistory(modName, book, chapter, verse);
}

void BibleView::onClearHistory()
{
    QSettings &s = appSettings();
    s.remove(QStringLiteral("history/entries"));
    s.sync();
    if (m_historyList)
        m_historyList->clear();
    emit historyChanged();
}


