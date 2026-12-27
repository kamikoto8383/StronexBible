#ifndef MODULE_H
#define MODULE_H

#include <QString>
#include <QStringList>
#include <QVector>
#include <QSet>
#include <QSqlDatabase>
#include <QPointF>
#include <QRectF>
#include <QPolygonF>
#include <QSize>

struct Verse {
    int book = 0;
    int chapter = 0;
    int verse = 0;
    QString text;
};

struct BookInfo {
    int id = 0;
    QString shortName;
    QString fullName;
    int chapters = 0;
};

struct SearchHit {
    int book = 0;
    int chapter = 0;
    int verse = 0;
    QString bookName;
    QString snippet;
};

/** Категории вкладки «Моя библиотека». Значения используются в ui.ini. */
enum ModuleCategory {
    CatAll = 0,
    CatBible = 1,
    CatDict = 2,
    CatComment = 3,
    CatExposition = 4,
    CatInterlinear = 5,
    CatFootnotes = 6,
    CatStrong = 7,
    CatKeys = 8,
    CatEncyclopedia = 9,
    CatSymphony = 10,
    CatMap = 11,
    CatAtlas = 12
};

/** Метка места (или область) на отсканированной карте.
 *  Координаты — в пикселях исходного изображения карты. */
struct MapArea {
    QString title;
    QString topic;      // тема словаря (href "S:..."), для перехода к статье
    QString shape;      // circle / rect / poly
    QPointF center;
    qreal radius = 0;   // для circle
    QRectF rect;        // габариты метки/области
    QPolygonF polygon;  // для poly

    bool isCircle() const { return shape == QLatin1String("circle"); }
};

/** Сведения о карте из таблиц maps/areas модуля-атласа. */
struct MapInfo {
    QString mapId;
    QString title;
    QSize imageSize;
    QVector<MapArea> areas;

    bool isValid() const { return !mapId.isEmpty(); }
    /** Найти метку по названию места (точное или однозначное сокращённое). */
    const MapArea *findArea(const QString &name) const;
};

struct CrossRef {
    int refBook = 0;
    int refChapter = 0;
    int refVerseStart = 0;
    int refVerseEnd = 0;
    QString note;
    QString display; // «Ин 1:1–3»
};

class Module
{
public:
    Module() = default;
    explicit Module(const QString &path);

    bool isValid() const { return m_valid; }
    /** true для библейского текста / подстрочника; false для комментариев и словарей */
    bool isBibleText() const;
    /** словарь / симфония / конкорданс */
    bool isDictionary() const;
    bool isCommentary() const;
    QString path() const { return m_path; }
    QString name() const { return m_name; }
    QString description() const { return m_description; }
    QString type() const { return m_type; }
    QString kind() const { return m_kind; }
    bool isStrong() const { return m_isStrong; }
    bool hasStrongNumbers() const { return m_strongNumbers; }
    /** Категория модуля для вкладок «Моя библиотека». */
    ModuleCategory category() const;
    QString language() const { return m_language; }
    /** Подпись главы из модуля («Глава», «Псалом»…) */
    QString chapterString() const { return m_chapterString; }
    QString chapterStringPs() const { return m_chapterStringPs; }
    QString chapterLabel(int book) const;

    QVector<BookInfo> books() const { return m_books; }
    QStringList bookNames() const;

    QString getVerseText(int book, int chapter, int verse) const;
    // Номера непустых стихов главы (для маркеров карт/атласов).
    QSet<int> verseNumbersInChapter(int book, int chapter) const;
    // Сырой текст стиха из БД без HTML-обработки (для быстрого анализа).
    QString rawVerseText(int book, int chapter, int verse) const;
    /** limit < 0 — без ограничения (для словарей передаётся 100). */
    QString getChapterText(int book, int chapter, const QString &highlightQuery = QString(),
                           int limit = -1, bool enableVerseMenu = false, bool highlightWholeWord = false,
                           bool highlightAllForms = false) const;
    int chapterCount(int book) const;
    int verseCount(int book, int chapter) const;
    /** Реально существующие номера глав (может включать 0 — «Введение»). */
    QVector<int> chapterNumbers(int book) const;
    /** Реально существующие номера стихов (без «дыр»). */
    QVector<int> verseNumbers(int book, int chapter) const;
    /** Диапазоны абзацев главы по маркерам <pb/> в тексте модуля (пусто, если их нет). */
    QVector<QPair<int, int>> paragraphRanges(int book, int chapter) const;

    QVector<SearchHit> search(const QString &query, int limit = 50, bool caseSensitive = false,
                              bool exactPhrase = false, bool wholeWord = false,
                              bool allForms = false) const;
    /** Регулярное выражение для всех форм русского слова (падежи, числа, род). */
    static QString wordFormsPattern(const QString &word);

    static bool createTestModule(const QString &targetDir);
    static bool createInterlinearModule(const QString &targetDir);
    static QString lookupThayer(const QString &greekWord);
    static QString lookupVerseStrongs(int book, int chapter, int verse);
    static QString lookupStrongGloss(const QString &strongNum);
    /** Полная статья Стронга (HTML, с русским кратким значением). */
    static QString lookupStrongArticle(const QString &strongNum);
    /** Путь к wordstudy.sqlite (occurrence + strong). */
    static QString wordStudyDbPath();
    /** HTML-блок вхождений слова по номеру Стронга (ссылки ref:). */
    static QString wordStudyOccurrencesHtml(const QString &strongNum, int limit = 40);
    /** Путь к аудио-файлу слова (если есть). */
    static QString wordStudyAudioPath(const QString &strongNum);
    static QString wordStudyTranslit(const QString &strongNum);
    /** Русская практическая транскрипция (как звучит озвучка): «ага́пи». */
    static QString wordStudyPron(const QString &strongNum);
    /** Лемма оригинальным письмом (евр./греч.) для номера Стронга. */
    static QString wordStudyLemma(const QString &strongNum);
    /** Подпись озвучки: «λόγος · ло́гос · G3056» — что именно должно звучать. */
    static QString wordStudyAudioCaption(const QString &strongNum);
    /** Первый номер Стронга в стихе (из подстрочника). */
    static QString firstStrongInVerse(int book, int chapter, int verse);
    /** Статья из установленных словарей/лексиконов по теме (G1247, H430, слово и т.п.).
     *  Собирает статьи из всех установленных словарей. */
    static QString lookupInDictionaries(const QString &topic);
    /** Статьи о теме только из модулей карт и атласов (kind=map/atlas). */
    static QString lookupInMaps(const QString &topic);
    /** Статьи о теме из словарей и энциклопедий, без модулей карт и атласов. */
    static QString lookupInDictionariesNoMaps(const QString &topic);
    /** Сбросить кэш поиска по словарям (после смены фильтра модулей). */
    static void clearDictionaryLookupCache();
    /** Метки и области карты по пути к её изображению (таблицы maps/areas модуля). */
    static MapInfo mapInfoForImage(const QString &imagePath);
    /** Совпадения греческого слова / номера Стронга в комментариях и лингвистических ключах. */
    static QString lookupInCommentaries(const QString &word, const QString &strongNum = QString());
    /** Подобрать номер Стронга по форме слова / русской глоссе */
    static QString lookupStrongByWord(const QString &orig, const QString &gloss);
    /** Быстрый поиск номера Стронга по лемме (без диакритики) в словарях. */
    static QString lookupStrongByLemma(const QString &word);
    /** Сноска из модулей type=footnotes: book/chapter/verse + marker (1, t, …) */
    static QString lookupFootnote(const QString &bookName, int chapter, int verse, const QString &marker,
                              const QString &preferredModuleName = QString());
    static QString lookupGloss(const QString &greekWord);
    /** Статья абзаца из установленного модуля синтаксиса (по книге/главе/стиху
     *  источника). Для диапазона стихов статьи объединяются по порядку.
     *  Пусто, если модуль не установлен или статей нет. */
    static QString lookupParagraphArticle(const Module *source, int book, int chapter, int verse);
    static QString lookupParagraphArticle(const Module *source, int book, int chapter,
                                          int verse, int verseTo);
    static QVector<CrossRef> lookupCrossRefs(int book, int chapter, int verse);
    static QString bookAbbr(int bookId);
    static QString formatRef(int book, int chapter, int verseStart, int verseEnd = 0);
    QString bookNameById(int id) const;
    QString bookShortNameById(int id) const;
    int findBookIdMatching(const Module *other, int otherBookId) const;
    /** Номер книги в каноне 1–66 (0 если не сопоставлено). */
    int canonicalBookNumber(int bookId) const;

private:
    bool load();
    bool openDatabase() const;

    QString m_path;
    QString m_name;
    QString m_description;
    QString m_type = "bible";
    QString m_kind;
    bool m_isStrong = false;
    bool m_strongNumbers = false;
    QString m_language = "ru";
    QString m_chapterString;
    QString m_chapterStringPs;
    bool m_valid = false;
    QVector<BookInfo> m_books;

    mutable QSqlDatabase m_db;
    QString m_connectionName;
};

#endif
