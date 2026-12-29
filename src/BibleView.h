#ifndef BIBLEVIEW_H
#define BIBLEVIEW_H

#include <QWidget>
#include <QStringList>
#include <QVector>
#include <QPair>
#include <QHash>
class QHBoxLayout;
class QResizeEvent;
#include "Module.h"

class QComboBox;
class QSplitter;
class QTextBrowser;
class WordInfoWindow;
class QLabel;
class QPushButton;
class QLineEdit;
class QListWidget;
class QTabWidget;
class QFontComboBox;

/** Закладка-заметка. Хранится отдельно от настроек панелей, переживает смену версии. */
struct BookmarkRecord {
    QString moduleName;   // отображаемое имя модуля
    QString moduleDir;    // папка модуля (стабильнее имени)
    QString bookName;     // название книги
    int canonicalBook = 0; // номер книги по канону 1–66 (0 — неизвестно)
    int book = 0;         // id книги в модуле
    int chapter = 1;
    QString label;        // автоматическая подпись
    QString title;        // своё название (переименование)
    QString snippet;      // цитата
    QString time;         // дата и время
};

class BibleView : public QWidget
{
    Q_OBJECT
public:
    explicit BibleView(QWidget *parent = nullptr);

    void setModule(Module *module, bool loadFirstChapter = true);
    Module *module() const { return m_module; }
    int currentBook() const { return m_currentBook; }
    int currentChapter() const { return m_currentChapter; }
    int currentVerse() const { return m_currentVerse; }
    /** Номер стиха в видимой области текста (по якорям главы). */
    int readingVerse() const;

    void setFontSize(int points);
    int fontSize() const { return m_fontSize; }
    void setFontFamily(const QString &family);
    QString fontFamily() const { return m_fontFamily; }
    void setSettingsSaveBlocked(bool blocked) { m_blockSettingsSave = blocked; }
    bool settingsSaveBlocked() const { return m_blockSettingsSave; }
    QSplitter *contentSplitter() const { return m_contentSplitter; }
    void restoreContentSplitter();
    void setActiveHighlight(bool active);
    bool isActiveHighlight() const { return m_activeHighlight; }
    /** Крестик и «+» на шапке панели (управление числом окон). */
    void setPanelChrome(bool canClose, bool canAdd);
    QWidget *sidePanelWidget() const { return m_sidePanel; }
    int textTopOffset() const;
    /** Перекрасить панель под текущую тему (светлую / тёмную). */
    void applyTheme();
    /** Закладки текущего модуля (меню «Закладки»). Формат: book|chapter|label|snippet */
    QStringList bookmarkEntries() const;
    void activateBookmark(int index);
    /** Все закладки-заметки (из отдельного файла bookmarks.json). */
    static QVector<BookmarkRecord> loadAllBookmarks();
    static void saveAllBookmarks(const QVector<BookmarkRecord> &list);
    /** Перейти к закладке в текущем модуле (подбирает книгу и цитату). */
    void jumpToBookmark(const BookmarkRecord &rec);
    void clearBookmarksForCurrentModule();
    /** Подсветить и прокрутить к найденному слову после goTo(). */
    void highlightSearchHit(const QString &query, int verse, bool wholeWord = false,
                            bool allForms = false);
    /** Записать текущее место чтения в историю (для словарей, энциклопедий). */
    void recordHistoryPlace();
    void refreshHistoryList();

    // Синхронный скролл: доля 0.0–1.0
    bool syncEnabled() const { return m_syncEnabled; }
    void setSyncEnabled(bool enabled);
    /** Подавить verseChanged/scrollRatioChanged (идёт применение синка с другого окна). */
    void setSyncEmitSuppressed(bool suppressed) { m_suppressSyncEmit = suppressed; }
    bool syncEmitSuppressed() const { return m_suppressSyncEmit; }
    void refreshSyncBtnStyle();
    double scrollRatio() const;
    void setScrollRatio(double ratio);
    /** Верхнее видимое место: книга, глава, стих и смещение якоря в пикселях от верха окна. */
    bool topPlace(int *book, int *chapter, int *verse, int *offsetPx) const;
    /** Прокрутить к месту так, чтобы якорь стиха был ровно на offsetPx от верха окна. */
    bool scrollToPlace(int book, int chapter, int verse, int offsetPx);
    /** Верхнее место как (книга, глава, стих) + доля 0..1 внутри стиха.
     *  verse == 0 — область заголовка главы (до стиха 1). */
    bool topPlaceFraction(int *book, int *chapter, int *verse, double *frac) const;
    /** Прокрутить к тому же месту: верх окна на доле frac внутри стиха. */
    bool scrollToPlaceFraction(int book, int chapter, int verse, double frac);
    /** Якоря главы: (стих, абсолютная Y в документе); стих 0 — начало главы. */
    QVector<QPair<int, int>> chapterAnchorDocY(int book, int chapter) const;
    /** Верх окна в координатах документа (px). */
    int currentTopDocY() const;
    /** Поставить верх между якорями verseA и verseB на доле frac. */
    bool scrollBetweenAnchors(int book, int chapter, int verseA, int verseB, double frac);
    /** Доводка стартовой позиции после того, как окно получило финальную раскладку. */
    void restoreInitialPlace();
    QTextBrowser *textBrowser() const { return m_textView; }

signals:
    void requestLoadModule();
    void requestClosePanel();
    void requestAddPanel();
    void requestActivatePanel();
    void historyChanged();
    void requestSearch();
    /** Открыть запись истории: нужный модуль и место в нём. */
    void requestOpenHistory(const QString &moduleName, int book, int chapter, int verse);
    /** Открыть ссылку (книга/глава/стих) в синодальном переводе активного окна */
    void requestOpenReference(int canonBook, const QString &bookName, int chapter, int verse);
    void verseChanged(int book, int chapter, int verse);
    void scrollRatioChanged(double ratio);

public slots:
    void goTo(int book, int chapter, int verse = 1);
    /** Перейти к месту и прокрутить так, чтобы стих был вверху. */
    void goToVerseAtTop(int book, int chapter, int verse);
    void scrollVerseToTop(int verse);
    void showWordInfo(const QString &html, bool replaceCurrent = false);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

    void updateNavCompactMode();

private slots:
    void onBookChanged(int index);
    void onChapterChanged(int chapter);
    void onVerseChanged(int index);
    void refillVerseCombo(int selectVerse = 1);
    void fillChapterCombo(int book, int selectChapter);
    void fillVerseCombo(int book, int chapter, int selectVerse);
    void onFontBigger();
    void onFontSmaller();
    void populateFontCombo();
    void onPrevChapter();
    void onNextChapter();
    void onAddBookmark();
    void onTextContextMenu(const QPoint &pos);
    void addBookmarkWithLabel(const QString &label, const QString &snippet = QString());
    void revealTextSnippet(const QString &snippet);
    void scrollToSearchMatch(const QString &query, int verse);
    void revealParallelVerse(int book, int chapter, int verse);
    /** Фон активного стиха при лупе: бледно-оранжевый, без прыжка скролла. */
    void markActiveVerseSoft(int verse, int book = 0, int chapter = 0);
    void clearLupaMark();
    void clearSearchHighlight(bool reloadChapter = false);
    void onHistoryClicked();
    void onClearHistory();
    void onAnchorClicked(const QUrl &url);
    void showVerseMenu(int book, int chapter, int verse);
    void showMapsForVerse(int book, int chapter, int verse);
    void showPlaceInfo(int placeId);
    void onToggleStrongNums(bool on);
    void onToggleGreekText(bool on);
    void onToggleParagraphs(bool on);
    void onToggleLupa(bool on);
    void onTogglePlaces(bool on);
    void showParagraphAnalysis(int book, int chapter, int vFrom, int vTo);

private:
    void showParallelsForVerse(int book, int chapter, int verse);
    void loadChapter();
    void reloadChapterPreservingScroll();
    void reloadChapterKeepingAnchor(int position, int yOffset);

    struct ChapterRender {
        QString html;
        QString bookTitle;
        bool hasText = false;
        bool rawHasStrong = false;
        bool interlinearHtml = false;
        bool synodalLike = false;
        bool hasParagraphs = false;
        bool isDictionary = false;
    };
    bool continuousActive() const;
    ChapterRender renderChapter(int book, int chapter, const QString &query) const;
    QString chapterSectionHtml(int book, int chapter, const ChapterRender &r) const;
    void loadContinuousAround(int book, int chapter, bool restoreStart = true);
    void rebuildLoadedChapters();
    void reloadContinuousPreservingAnchor();
    void appendNextChapter();
    void prependPrevChapter();
    void trimLoadedChapters();
    void maybeExtendChaptersOnScroll();
    void snapToNextChapterOnScroll(bool scrolledDown);
    void stopScrollAnimations();
    bool nextChapterRef(int book, int chapter, int *outBook, int *outChapter) const;
    bool prevChapterRef(int book, int chapter, int *outBook, int *outChapter) const;
    int findAnchorPosition(const QString &anchorName) const;
    bool scrollAnchorToTop(const QString &anchorName, int yOffset = 0);
    void restoreAnchorAsync(const QString &anchorName, int yOffset);
    void scrollToVerseAnchor(int book, int chapter, int verse);
    bool topVisibleVerse(int *book, int *chapter, int *verse) const;
    void updateCurrentPlaceFromScroll(int book, int chapter, int verse, bool record = true);
    void invalidateAnchorCache();
    void updateFeatureButtons(bool strong, bool greek, bool paragraphs, bool lupa);
    void applyPlacesLinkStyle(bool on);
    int visibleVerseAtTop() const;
    void syncVerseFromScroll();
    struct PositionAnchor {
        int pos = -1;
        int book = 0;
        int chapter = 0;
        int verse = 0;
        bool chapterStart = false;
    };
    void ensurePositionAnchors() const;
    int docYForPosition(int pos) const;
    QString anchorNameForPosition(const PositionAnchor &a) const;
    QString findVerseAnchorFor(int book, int chapter, int verse) const;
    static QString highlightTerms(const QString &escapedText, const QString &query);
    void applyTextStyle();
    void refreshPanelChromeStyle();
private:
    QString bookmarkKey() const;
    void addHistoryEntry(int book, int chapter, int verse);
    void loadHistory();
    void saveHistory();

    Module *m_module = nullptr;
    int m_fontSize = 13;
    bool m_activeHighlight = false;
    QString m_fontFamily = QStringLiteral("Noto Serif");
    int m_currentBook = 0;
    int m_currentChapter = 1;
    int m_currentVerse = 1;
    bool m_blockSettingsSave = false;
    bool m_showStrongNums = false;
    bool m_showGreekText = true;
    bool m_showParagraphs = false;
    bool m_showLupa = false;
    bool m_showPlaces = true;
    int m_lupaActiveVerse = 0; // стих с бледно-оранжевым фоном после лупы
    int m_lupaActiveBook = 0;
    int m_lupaActiveChapter = 0;
    QVector<QPair<int, int>> m_loadedChapters; // непрерывная лента: (книга, глава)
    bool m_infiniteGuard = false; // защита от повторного входа при достройке ленты
    bool m_programmaticScroll = false; // прокрутка программная — не достраивать главы
    int m_lastScrollValue = -1; // прошлое значение скроллбара для определения направления
    int m_scrollGen = 0; // счётчик ручных прокруток (отменяет отложенный якорь)
    mutable QHash<QString, int> m_anchorCache;
    mutable bool m_anchorCacheValid = false;
    mutable QVector<PositionAnchor> m_positionAnchors;
    mutable bool m_positionAnchorsValid = false;
    QString m_lastSearchQuery;
    bool m_searchWholeWord = false;
    bool m_searchAllForms = false;
    int m_searchGen = 0; // отмена отложенных scrollToSearchMatch
    int m_highlightVerse = 0;
    QString m_pendingSnippet;

    QComboBox *m_bookCombo = nullptr;
    QComboBox *m_chapterCombo = nullptr;
    QComboBox *m_verseCombo = nullptr;
    QLabel *m_chapterLabel = nullptr;
    QLabel *m_bookNavLabel = nullptr;
    QLabel *m_chapterNavLabel = nullptr;
    QLabel *m_verseNavLabel = nullptr;
    QLabel *m_fontNavLabel = nullptr;
    QHBoxLayout *m_navRow1Lay = nullptr;
    QHBoxLayout *m_navRow2Lay = nullptr;
    QWidget *m_navRow2Widget = nullptr;
    bool m_navCompact = false;
    QLabel *m_moduleLabel = nullptr;
    QLabel *m_activeBanner = nullptr;
    QTextBrowser *m_textView = nullptr;
    QSplitter *m_contentSplitter = nullptr;
    QPushButton *m_loadBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;
    QPushButton *m_addBtn = nullptr;
    QPushButton *m_syncBtn = nullptr;
    bool m_syncEnabled = false;
    bool m_suppressSyncEmit = false;
    QPushButton *m_prevBtn = nullptr;
    QPushButton *m_nextBtn = nullptr;
    QPushButton *m_strongBtn = nullptr;
    QPushButton *m_greekBtn = nullptr;
    QPushButton *m_paraBtn = nullptr;
    QPushButton *m_lupaBtn = nullptr;
    QPushButton *m_globeBtn = nullptr;
    QPushButton *m_searchBtn = nullptr;
    QListWidget *m_historyList = nullptr;
    QLabel *m_fontLabel = nullptr;
    QFontComboBox *m_fontCombo = nullptr;
    QWidget *m_sidePanel = nullptr;
    WordInfoWindow *m_wordWindow = nullptr;
};

#endif
