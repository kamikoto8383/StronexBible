#include "MainWindow.h"
#include "BibleView.h"
#include "ModuleManagerDialog.h"
#include "SearchDialog.h"
#include "Theme.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStatusBar>
#include <QApplication>
#include <QCoreApplication>
#include <QCloseEvent>
#include <QShowEvent>
#include <QHideEvent>
#include <QTimer>
#include <QEvent>
#include <QMouseEvent>
#include <QSettings>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QSplitter>
#include <QMessageBox>
#include <QSplitterHandle>
#include <QList>
#include <QMenuBar>
#include <QMenu>
#include <QKeySequence>
#include <QTextBrowser>
#include <QScrollBar>
#include <QActionGroup>
#include <QPainter>
#include <QInputDialog>
#include <QLineEdit>
#include <QFileInfo>
#include <QSet>

class FlatSplitterHandle : public QSplitterHandle {
public:
    using QSplitterHandle::QSplitterHandle;
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), Theme::instance().window());
    }
};

class FlatSplitter : public QSplitter {
public:
    using QSplitter::QSplitter;
protected:
    QSplitterHandle *createHandle() override {
        return new FlatSplitterHandle(orientation(), this);
    }
};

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

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setMinimumSize(1000, 650);
    resize(1280, 800);
    setWindowTitle(QString::fromUtf8("StronexBible"));

    // флаг до построения меню
    m_scrollSyncEnabled = appSettings().value(QStringLiteral("ui/scrollSync"), true).toBool();

    setupUi();
    qApp->installEventFilter(this);
    loadSettings();
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
        storeSplitterSizes();
        saveSettings();
    });

    m_moduleManager.ensureTestModule();
    m_moduleManager.loadModules();

    QSettings &settings = appSettings();
    // Число окон
    int count = settings.value(QStringLiteral("ui/panelCount"), 2).toInt();
    if (count < 1) count = 1;
    if (count > MaxPanels) count = MaxPanels; // макс. 3 окна
    setPanelCount(count);

    auto restoreView = [this, &settings](BibleView *view, const QString &keyPrefix, bool fallbackFirst) {
        if (!view) return;
        const QString modName = settings.value(keyPrefix + "/module").toString();
        Module *mod = nullptr;
        if (!modName.isEmpty())
            mod = m_moduleManager.moduleByName(modName);
        if (!mod && fallbackFirst && !m_moduleManager.modules().isEmpty())
            mod = m_moduleManager.moduleAt(0);
        if (mod) {
            int book = settings.value(keyPrefix + "/book", 0).toInt();
            int chapter = settings.value(keyPrefix + "/chapter", 1).toInt();
            // Сразу переходим к сохранённой книге/главе — без лишней загрузки первой книги.
            view->setModule(mod, book <= 0);
            if (book > 0)
                view->goTo(book, qMax(1, chapter), 1);
        }
    };

    for (BibleView *v : m_views)
        if (v) v->setSettingsSaveBlocked(true);

    // Новые ключи panel/0..3; совместимость с panel/left, panel/right
    for (int i = 0; i < m_views.size(); ++i) {
        QString key = panelKey(i);
        if (i == 0 && !settings.contains(key + "/module") && settings.contains(QStringLiteral("panel/left/module")))
            key = QStringLiteral("panel/left");
        if (i == 1 && !settings.contains(panelKey(1) + "/module") && settings.contains(QStringLiteral("panel/right/module")))
            key = QStringLiteral("panel/right");
        restoreView(m_views[i], key, i == 0);
    }

    for (BibleView *v : m_views)
        if (v) v->setSettingsSaveBlocked(false);

    saveSettings();

    // После полной загрузки окон выравниваем те, у которых включена ⇄,
    // по первому окну — чтобы старт был синхронным, без разнобоя.
    QTimer::singleShot(120, this, [this]() {
        for (BibleView *v : m_views)
            if (v && v->isVisible())
                v->restoreInitialPlace();
    });
    QTimer::singleShot(250, this, [this]() {
        if (!m_scrollSyncEnabled || m_views.size() < 2)
            return;
        BibleView *ref = m_views.first();
        if (!ref || !ref->isVisible())
            return;
        for (BibleView *v : m_views) {
            if (v && v != ref && v->isVisible() && v->syncEnabled())
                alignPanelToReference(ref, v);
        }
    });

}

MainWindow::~MainWindow()
{
    saveSettings();
}

QString MainWindow::panelKey(int index) const
{
    return QStringLiteral("panel/%1").arg(index);
}

int MainWindow::indexOfView(BibleView *view) const
{
    return m_views.indexOf(view);
}

void MainWindow::wireView(BibleView *view)
{
    if (!view)
        return;
    connect(view, &BibleView::requestLoadModule, this, [this, view]() {
        openModuleManagerFor(view, false); // «Моя библиотека» — выбор книги
    });
    connect(view, &BibleView::requestClosePanel, this, [this, view]() {
        closePanel(view);
    });
    connect(view, &BibleView::requestAddPanel, this, [this]() {
        addPanel();
    });
    connect(view, &BibleView::requestActivatePanel, this, [this, view]() {
        setActivePanel(view);
    });
    connect(view, &BibleView::requestSearch, this, [this, view]() {
        openSearchDialog(view);
    });
    connect(view, &BibleView::requestOpenHistory, this,
            [this, view](const QString &moduleName, int book, int chapter, int verse) {
                openHistoryEntry(view, moduleName, book, chapter, verse);
            });
    connect(view, &BibleView::historyChanged, this, [this]() {
        for (BibleView *v : m_views)
            if (v) v->refreshHistoryList();
    });
    connect(view, &BibleView::requestOpenReference, this, [this, view](int canonBook, const QString &bookName, int chapter, int verse) {
        // Предпочитаем синодальный перевод
        Module *syn = nullptr;
        Module *anyBible = nullptr;
        for (Module *m : m_moduleManager.modules()) {
            if (!m || !m->isValid() || !m->isBibleText())
                continue;
            if (!anyBible)
                anyBible = m;
            const QString n = m->name().toLower();
            if (n.contains(QString::fromUtf8("синодальн")) || n.contains(QLatin1String("synodal"))) {
                // без стронга предпочтительнее
                if (!n.contains(QLatin1String("strong")) && !n.contains(QString::fromUtf8("стронг"))) {
                    syn = m;
                    break;
                }
                if (!syn)
                    syn = m;
            }
        }
        Module *target = syn ? syn : anyBible;
        if (!target || !view)
            return;
        if (view->module() != target)
            view->setModule(target);
        int bookId = -1;
        if (canonBook > 0) {
            for (const auto &bi : target->books()) {
                if (target->canonicalBookNumber(bi.id) == canonBook) {
                    bookId = bi.id;
                    break;
                }
            }
        }
        if (bookId < 0) {
            for (const auto &bi : target->books()) {
                const QString a = bi.fullName.toLower().simplified();
                const QString b = bookName.toLower().simplified();
                if (a == b || bi.shortName.toLower().simplified() == b
                    || a.contains(b) || b.contains(a)) {
                    bookId = bi.id;
                    break;
                }
            }
        }
        // Перебор через findBookIdMatching с временным источником
        if (bookId < 0) {
            for (const auto &bi : target->books()) {
                if (bi.fullName.contains(bookName, Qt::CaseInsensitive)
                    || bookName.contains(bi.fullName, Qt::CaseInsensitive)
                    || bi.shortName.contains(bookName, Qt::CaseInsensitive)) {
                    bookId = bi.id;
                    break;
                }
            }
        }
        if (bookId > 0)
            view->goToVerseAtTop(bookId, chapter, verse > 0 ? verse : 1);
        view->raise();
        view->setFocus();
    });
    connect(view, &BibleView::verseChanged, this, [this, view](int book, int chapter, int verse) {
        // Смена места из комбо/навигации — сразу по стиху (без ratio).
        if (m_syncDebounce)
            m_syncDebounce->stop();
        syncOtherView(view, book, chapter, verse);
    });
    connect(view, &BibleView::scrollRatioChanged, this, [this, view](double ratio) {
        // Склеиваем события одного такта: синк идёт на каждом кадре, без паузы.
        m_pendingSyncSource = view;
        m_pendingSyncRatio = ratio;
        if (!m_syncDebounce) {
            m_syncDebounce = new QTimer(this);
            m_syncDebounce->setSingleShot(true);
            connect(m_syncDebounce, &QTimer::timeout, this, [this]() {
                BibleView *src = m_pendingSyncSource;
                if (src)
                    syncScrollFrom(src, m_pendingSyncRatio);
            });
        }
        if (!m_syncDebounce->isActive())
            m_syncDebounce->start(0);
    });
    view->installEventFilter(this);
}

void MainWindow::setupUi()
{
    // Пункт меню «Менеджер модулей» — сразу открывает менеджер
    auto *actManager = menuBar()->addAction(QString::fromUtf8("Менеджер модулей"));
    connect(actManager, &QAction::triggered, this, [this]() {
        BibleView *target = m_views.isEmpty() ? nullptr : m_views[0];
        for (BibleView *v : m_views) {
            if (v && v->isActiveHighlight()) {
                target = v;
                break;
            }
        }
        openModuleManagerFor(target);
    });


    // Меню «Вид»
    auto *menuView = menuBar()->addMenu(QString::fromUtf8("Вид"));
    auto activeView = [this]() -> BibleView * {
        BibleView *target = m_views.isEmpty() ? nullptr : m_views[0];
        for (BibleView *v : m_views) {
            if (v && v->isVisible() && v->isActiveHighlight()) {
                target = v;
                break;
            }
        }
        if ((!target || !target->isVisible()) && !m_views.isEmpty()) {
            for (BibleView *v : m_views) {
                if (v && v->isVisible()) {
                    target = v;
                    break;
                }
            }
        }
        return target;
    };
    auto *actFontPlus = menuView->addAction(QString::fromUtf8("Увеличить шрифт"));
    actFontPlus->setShortcut(QKeySequence::ZoomIn);
    connect(actFontPlus, &QAction::triggered, this, [activeView]() {
        if (BibleView *v = activeView())
            v->setFontSize(v->fontSize() + 1);
    });
    auto *actFontMinus = menuView->addAction(QString::fromUtf8("Уменьшить шрифт"));
    actFontMinus->setShortcut(QKeySequence::ZoomOut);
    connect(actFontMinus, &QAction::triggered, this, [activeView]() {
        if (BibleView *v = activeView())
            v->setFontSize(v->fontSize() - 1);
    });
    menuView->addSeparator();
    menuView->addSeparator();
    m_sidePanelAction = menuView->addAction(QString::fromUtf8("Боковая панель (история чтения)"));
    m_sidePanelAction->setCheckable(true);
    m_sidePanelAction->setChecked(true);
    m_sidePanelAction->setShortcut(QKeySequence(QStringLiteral("F9")));
    connect(m_sidePanelAction, &QAction::toggled, this, [this](bool on) {
        m_sidePanelVisible = on;
        if (m_sideHost)
            m_sideHost->setVisible(on);
        if (on) {
            BibleView *target = nullptr;
            for (BibleView *v : m_views) {
                if (v && v->isVisible() && v->isActiveHighlight()) {
                    target = v;
                    break;
                }
            }
            if (!target) {
                for (BibleView *v : m_views) {
                    if (v && v->isVisible()) {
                        target = v;
                        break;
                    }
                }
            }
            attachSidePanelFor(target);
        }
        QSettings st;
        st.setValue(QStringLiteral("ui/sidePanelVisible"), on);
    });
    menuView->addSeparator();
    auto *actNoto = menuView->addAction(QString::fromUtf8("Шрифт: Noto Serif"));
    connect(actNoto, &QAction::triggered, this, [activeView]() {
        if (BibleView *v = activeView())
            v->setFontFamily(QStringLiteral("Noto Serif"));
    });
    auto *actGent = menuView->addAction(QString::fromUtf8("Шрифт: Gentium Plus"));
    connect(actGent, &QAction::triggered, this, [activeView]() {
        if (BibleView *v = activeView())
            v->setFontFamily(QStringLiteral("Gentium Plus"));
    });
    auto *actHeb = menuView->addAction(QString::fromUtf8("Шрифт: Noto Serif Hebrew"));
    connect(actHeb, &QAction::triggered, this, [activeView]() {
        if (BibleView *v = activeView())
            v->setFontFamily(QStringLiteral("Noto Serif Hebrew"));
    });

    // Меню «Закладки» (перед «Справка»). Закладки-заметки хранятся в отдельном
    // файле bookmarks.json и видны для всех модулей, даже если модуль переименован.
    auto *menuBookmarks = menuBar()->addMenu(QString::fromUtf8("Закладки"));
    connect(menuBookmarks, &QMenu::aboutToShow, this, [this, menuBookmarks, activeView]() {
        menuBookmarks->clear();
        BibleView *v = activeView();
        const QVector<BookmarkRecord> all = BibleView::loadAllBookmarks();
        if (all.isEmpty()) {
            QAction *a = menuBookmarks->addAction(QString::fromUtf8("Закладок нет"));
            a->setEnabled(false);
        } else {
            for (int i = 0; i < all.size(); ++i) {
                const BookmarkRecord rec = all.at(i);
                const QString rawTitle = rec.title.trimmed().isEmpty() ? rec.label : rec.title.trimmed();
                QString shown = rawTitle.isEmpty() ? QString::fromUtf8("Закладка") : rawTitle;
                QString tip = rec.moduleName;
                if (!rec.time.isEmpty())
                    tip += (tip.isEmpty() ? QString() : QStringLiteral("  ·  ")) + rec.time;
                shown.replace(QLatin1Char('&'), QStringLiteral("&&"));
                QMenu *sub = menuBookmarks->addMenu(shown);
                if (!tip.isEmpty())
                    sub->setToolTip(tip);

                QAction *open = sub->addAction(QString::fromUtf8("Открыть"));
                connect(open, &QAction::triggered, v, [this, v, rec]() {
                    if (!v)
                        return;
                    Module *target = nullptr;
                    for (Module *m : m_moduleManager.modules()) {
                        if (!rec.moduleDir.isEmpty()
                            && QFileInfo(m->path()).fileName() == rec.moduleDir) {
                            target = m;
                            break;
                        }
                    }
                    if (!target && !rec.moduleName.isEmpty())
                        target = m_moduleManager.moduleByName(rec.moduleName);
                    if (!target)
                        target = v->module();
                    if (!target) {
                        QMessageBox::information(this, QString::fromUtf8("Закладка"),
                            QString::fromUtf8("Модуль «%1» не установлен.").arg(rec.moduleName));
                        return;
                    }
                    if (v->module() != target) {
                        const bool was = m_syncingViews;
                        m_syncingViews = true;
                        v->setModule(target);
                        m_syncingViews = was;
                    }
                    v->jumpToBookmark(rec);
                });

                QAction *rename = sub->addAction(QString::fromUtf8("Переименовать…"));
                connect(rename, &QAction::triggered, this, [this, i, rawTitle]() {
                    bool ok = false;
                    const QString text = QInputDialog::getText(this,
                        QString::fromUtf8("Переименовать заметку"),
                        QString::fromUtf8("Название:"), QLineEdit::Normal, rawTitle, &ok);
                    if (!ok)
                        return;
                    QVector<BookmarkRecord> fresh = BibleView::loadAllBookmarks();
                    if (i < 0 || i >= fresh.size())
                        return;
                    fresh[i].title = text.trimmed();
                    BibleView::saveAllBookmarks(fresh);
                });

                QAction *del = sub->addAction(QString::fromUtf8("Удалить"));
                connect(del, &QAction::triggered, this, [this, i, rawTitle]() {
                    if (QMessageBox::question(this, QString::fromUtf8("Удалить закладку"),
                            QString::fromUtf8("Удалить закладку «%1»?").arg(rawTitle),
                            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                        return;
                    QVector<BookmarkRecord> fresh = BibleView::loadAllBookmarks();
                    if (i < 0 || i >= fresh.size())
                        return;
                    fresh.removeAt(i);
                    BibleView::saveAllBookmarks(fresh);
                });
            }
        }
        menuBookmarks->addSeparator();
        QAction *clear = menuBookmarks->addAction(QString::fromUtf8("Очистить закладки этого модуля"));
        clear->setEnabled(v && v->module() && !v->bookmarkEntries().isEmpty());
        connect(clear, &QAction::triggered, v, [this, v]() {
            if (!v || !v->module())
                return;
            if (QMessageBox::question(this, QString::fromUtf8("Очистить закладки"),
                    QString::fromUtf8("Удалить все закладки для модуля «%1»?")
                        .arg(v->module()->name()),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
                v->clearBookmarksForCurrentModule();
        });
    });

    // Меню «Справка»
    auto *menuHelp = menuBar()->addMenu(QString::fromUtf8("Справка"));
    menuHelp->addAction(QString::fromUtf8("О программе"), this, [this]() {
        const QString ver = QCoreApplication::applicationVersion();
        QMessageBox box(this);
        box.setWindowTitle(QString::fromUtf8("О программе"));
        box.setIcon(QMessageBox::Information);
        box.setTextFormat(Qt::RichText);
        box.setText(QString::fromUtf8("<b>StronexBible</b><br>Версия программы: <b>%1</b>").arg(ver.isEmpty() ? QStringLiteral("1.7.83") : ver));
        box.setInformativeText(QString::fromUtf8(
            "<p><b>Назначение</b><br>"
            "Программа для изучения Библии: переводы, подстрочники, номера Стронга, "
            "словари, комментарии и толкования. Модули BibleQuote и MyBible, "
            "параллельное чтение в нескольких окнах.</p>"
            "<p><b>Основные возможности</b></p>"
            "<ul>"
            "<li>До 3 окон с синхронизацией книг и глав</li>"
            "<li>Кнопки <b>S#</b> (Стронг), <b>Σ</b> (греческий в подстрочнике), абзацы, лупа</li>"
            "<li>Поиск (бинокль), закладки (меню), история чтения, параллельные места</li>"
            "<li>Общая боковая панель (F9), сравнение переводов</li>"
            "</ul>"
            "<p><b>Последние изменения</b></p>"
            "<ul>"
            "<li>S# / Σ — раздельное управление Стронгом и греческим текстом</li>"
            "<li>Боковая панель справа: История чтения; закладки — в верхнем меню</li>"
            "<li>Порядок книг НЗ как в печатной синодальной Библии</li>"
            "<li>Индикатор ширины окон в строке состояния</li>"
            "<li>Универсальная сборка для Linux Mint 21.3 и 22.x</li>"
            "<li>Точный клик по греческому / Стронг; «Назад» с позицией прокрутки</li>"
            "</ul>"
        ));
        box.setStandardButtons(QMessageBox::Ok);
        box.exec();
    });

    // Переключатель темы в правом верхнем углу (в строке меню)
    {
        auto *corner = new QWidget(this);
        auto *cornerLay = new QHBoxLayout(corner);
        cornerLay->setContentsMargins(6, 0, 8, 0);
        cornerLay->setSpacing(6);
        auto *themeLabel = new QLabel(QString::fromUtf8("Тема"), corner);
        themeLabel->setStyleSheet(QStringLiteral("color:%1; font-size:12px;").arg(Theme::instance().muted().name()));
        connect(&Theme::instance(), &Theme::changed, themeLabel, [themeLabel](bool) {
            themeLabel->setStyleSheet(QStringLiteral("color:%1; font-size:12px;").arg(Theme::instance().muted().name()));
        });
        cornerLay->addWidget(themeLabel);
        cornerLay->addWidget(new ThemeSwitch(corner));
        menuBar()->setCornerWidget(corner, Qt::TopRightCorner);
    }

    m_centralRoot = new QWidget(this);
    m_centralRoot->setObjectName(QStringLiteral("centralRoot"));
    setCentralWidget(m_centralRoot);

    auto *rootLayout = new QVBoxLayout(m_centralRoot);
    rootLayout->setContentsMargins(6, 6, 6, 6);
    rootLayout->setSpacing(6);


    m_splitter = new FlatSplitter(Qt::Horizontal, m_centralRoot);
    m_splitter->setChildrenCollapsible(false);
    m_views.clear();
    m_views.reserve(MaxPanels);
    for (int i = 0; i < MaxPanels; ++i) {
        auto *view = new BibleView(m_splitter);
        view->setObjectName(QStringLiteral("panel%1").arg(i));
        m_splitter->addWidget(view);
        m_splitter->setStretchFactor(i, 1); // равный рост при ресайзе окна
        wireView(view);
        m_views.append(view);
    }

    // Одна общая боковая панель справа на всё окно
    m_outerSplitter = new FlatSplitter(Qt::Horizontal, m_centralRoot);
    m_outerSplitter->setChildrenCollapsible(false);
    m_outerSplitter->addWidget(m_splitter);
    m_sideHost = new QWidget(m_outerSplitter);
    m_sideHostLayout = new QVBoxLayout(m_sideHost);
    m_sideHostLayout->setContentsMargins(0, 0, 0, 0);
    m_sideHostLayout->setSpacing(0);
    m_sideHost->setMinimumWidth(220);
    m_sideHost->setMaximumWidth(420);
    m_outerSplitter->addWidget(m_sideHost);
    m_outerSplitter->setStretchFactor(0, 1);
    m_outerSplitter->setStretchFactor(1, 0);
    // Разделители тонкие и неподвижные: ширину панелей менять нельзя
    m_splitter->setHandleWidth(1);
    m_outerSplitter->setHandleWidth(1);
    for (int i = 1; i < m_splitter->count(); ++i) {
        if (QSplitterHandle *h = m_splitter->handle(i)) {
            h->setEnabled(false);
            h->setCursor(Qt::ArrowCursor);
        }
    }
    for (int i = 1; i < m_outerSplitter->count(); ++i) {
        if (QSplitterHandle *h = m_outerSplitter->handle(i)) {
            h->setEnabled(false);
            h->setCursor(Qt::ArrowCursor);
        }
    }
    connect(&Theme::instance(), &Theme::changed, this, [this](bool) {
        auto upd = [](QSplitter *sp) {
            if (!sp) return;
            sp->update();
            for (int i = 1; i < sp->count(); ++i)
                if (QSplitterHandle *h = sp->handle(i))
                    h->update();
        };
        upd(m_splitter);
        upd(m_outerSplitter);
    });
    rootLayout->addWidget(m_outerSplitter, 1);

    if (!m_views.isEmpty()) {
        attachSidePanelFor(m_views[0]);
        m_activeView = m_views[0];
        QTimer::singleShot(0, this, [this]() { updateSidePanelTopOffset(); });
        QTimer::singleShot(120, this, [this]() { updateSidePanelTopOffset(); });
        QTimer::singleShot(400, this, [this]() { updateSidePanelTopOffset(); });
    }
    {
        QSettings st;
        m_sidePanelVisible = st.value(QStringLiteral("ui/sidePanelVisible"), true).toBool();
        if (m_sideHost)
            m_sideHost->setVisible(m_sidePanelVisible);
        if (m_sidePanelAction)
            m_sidePanelAction->setChecked(m_sidePanelVisible);
    }
    connect(m_splitter, &QSplitter::splitterMoved, this, [this](int, int) {
        storeSplitterSizes();
        updateSplitRatioIndicator();
        if (m_splitRatioHideTimer)
            m_splitRatioHideTimer->start();
    });

    // Индикатор соотношения ширин панелей (50% · 50%)
    m_splitRatioLabel = new QLabel(m_centralRoot);
    m_splitRatioLabel->setObjectName(QStringLiteral("splitRatioBadge"));
    m_splitRatioLabel->setAlignment(Qt::AlignCenter);
    m_splitRatioLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto applyBadgeStyle = [this]() {
        const Theme &t = Theme::instance();
        const QString bg = t.isDark() ? QStringLiteral("rgba(30, 28, 26, 215)")
                                      : QStringLiteral("rgba(255, 252, 245, 235)");
        m_splitRatioLabel->setStyleSheet(QStringLiteral(
            "QLabel#splitRatioBadge {"
            "  background-color: %1;"
            "  color: %2;"
            "  border: 1px solid %3;"
            "  border-radius: 10px;"
            "  padding: 4px 12px;"
            "  font-size: 12px;"
            "  font-weight: 700;"
            "  letter-spacing: 0.5px;"
            "}").arg(bg, t.text().name(), t.accent().name()));
    };
    applyBadgeStyle();
    connect(&Theme::instance(), &Theme::changed, this, [applyBadgeStyle](bool) { applyBadgeStyle(); });
    m_splitRatioLabel->hide();
    m_splitRatioHideTimer = new QTimer(this);
    m_splitRatioHideTimer->setSingleShot(true);
    m_splitRatioHideTimer->setInterval(1600);
    connect(m_splitRatioHideTimer, &QTimer::timeout, this, [this]() {
        if (m_splitRatioLabel)
            m_splitRatioLabel->hide();
    });

    applyPanelVisibility();

    m_statusLabel = new QLabel(this);
    statusBar()->addWidget(m_statusLabel, 1);

    QTimer::singleShot(200, this, [this]() { updateSplitRatioIndicator(); });
}

void MainWindow::equalizeSplitterSizes()
{
    if (!m_splitter || m_panelCount < 1)
        return;
    int total = m_splitter->width();
    if (total < 120) {
        // ещё не отрисовали — повторим чуть позже
        QTimer::singleShot(50, this, [this]() { equalizeSplitterSizes(); });
        return;
    }
    const int n = m_panelCount;
    const int each = total / n;
    int rem = total - each * n;
    QList<int> neu;
    for (int i = 0; i < m_views.size(); ++i) {
        if (i < n) {
            int w = each + (rem > 0 ? 1 : 0);
            if (rem > 0)
                --rem;
            neu << qMax(120, w);
        } else {
            neu << 0;
        }
    }
    m_splitter->setSizes(neu);
    storeSplitterSizes();
    updateSplitRatioIndicator();
    // панелям — пересчитать компактную навигацию под новую ширину
    for (int i = 0; i < m_views.size() && i < n; ++i) {
        if (m_views[i])
            m_views[i]->updateGeometry();
    }
    updatePanelChrome();
}

void MainWindow::updatePanelChrome()
{
    const int n = m_panelCount;
    for (int i = 0; i < m_views.size(); ++i) {
        BibleView *v = m_views[i];
        if (!v)
            continue;
        const bool visible = (i < n);
        if (!visible)
            continue;
        const bool canClose = (n > 1);
        const bool canAdd = (i == n - 1) && (n < MaxPanels);
        v->setPanelChrome(canClose, canAdd);
    }
}

void MainWindow::closePanel(BibleView *view)
{
    const int idx = indexOfView(view);
    if (idx < 0 || m_panelCount <= 1)
        return;

    // Закрываем именно эту панель: сдвигаем её в конец видимых, затем уменьшаем число окон
    if (idx < m_panelCount - 1) {
        m_views.removeAt(idx);
        m_views.insert(m_panelCount - 1, view);
        for (int i = 0; i < m_views.size(); ++i) {
            if (m_views[i])
                m_splitter->insertWidget(i, m_views[i]);
        }
    }

    // Если закрыли активную — подсветим соседнюю
    setPanelCount(m_panelCount - 1);
    if (!m_views.isEmpty() && m_views[0])
        setActivePanel(m_views[0]);
    if (m_statusLabel)
        m_statusLabel->setText(QString::fromUtf8("Окно закрыто · осталось: %1").arg(m_panelCount));
}

void MainWindow::addPanel()
{
    if (m_panelCount >= MaxPanels)
        return;

    // Исходная панель — активная или последняя видимая
    BibleView *src = nullptr;
    for (BibleView *v : m_views) {
        if (v && v->isVisible() && v->isActiveHighlight()) {
            src = v;
            break;
        }
    }
    if (!src && m_panelCount > 0 && m_panelCount <= m_views.size())
        src = m_views[m_panelCount - 1];

    const int newIdx = m_panelCount;
    setPanelCount(m_panelCount + 1);

    BibleView *dst = (newIdx >= 0 && newIdx < m_views.size()) ? m_views[newIdx] : nullptr;
    if (src && dst) {
        // Не даём setModule/goTo синхронизировать уже открытые окна
        const bool wasSyncing = m_syncingViews;
        m_syncingViews = true;
        if (src->module()) {
            dst->setModule(src->module());
            dst->goTo(src->currentBook(), src->currentChapter(),
                      src->currentVerse() > 0 ? src->currentVerse() : 1);
            int sb = 0, sc = 0, sv = 0;
            double sfrac = 0.0;
            if (src->topPlaceFraction(&sb, &sc, &sv, &sfrac))
                dst->scrollToPlaceFraction(sb, sc, sv, sfrac);
            else {
                int soff = 0;
                if (src->topPlace(&sb, &sc, &sv, &soff))
                    dst->scrollToPlace(sb, sc, sv, soff);
            }
        }
        m_syncingViews = wasSyncing;
        setActivePanel(dst);
    }
    if (m_statusLabel)
        m_statusLabel->setText(QString::fromUtf8("Окно добавлено · всего: %1").arg(m_panelCount));
}

void MainWindow::setPanelCount(int count)
{
    if (count < 1) count = 1;
    if (count > MaxPanels) count = MaxPanels;
    if (count == m_panelCount && !m_views.isEmpty()) {
        if (count >= 1 && count <= MaxPanels && m_windowActions[count - 1])
            m_windowActions[count - 1]->setChecked(true);
        // Повторный выбор «N окон» — снова выровнять ширины
        QTimer::singleShot(0, this, [this]() { equalizeSplitterSizes(); });
        updatePanelChrome();
        return;
    }

    m_panelCount = count;
    applyPanelVisibility();

    if (count >= 1 && count <= MaxPanels && m_windowActions[count - 1])
        m_windowActions[count - 1]->setChecked(true);

    appSettings().setValue(QStringLiteral("ui/panelCount"), m_panelCount);
    appSettings().sync();

    // Всегда равные доли при смене числа окон
    QTimer::singleShot(0, this, [this]() { equalizeSplitterSizes(); });
    QTimer::singleShot(80, this, [this]() { equalizeSplitterSizes(); });
    QTimer::singleShot(0, this, [this]() { updateSidePanelTopOffset(); });
    QTimer::singleShot(120, this, [this]() { updateSidePanelTopOffset(); });
    updatePanelChrome();

    if (m_statusLabel)
        m_statusLabel->setText(QString::fromUtf8("Окон: %1").arg(m_panelCount));
}

void MainWindow::applyPanelVisibility()
{
    for (int i = 0; i < m_views.size(); ++i) {
        if (!m_views[i])
            continue;
        const bool on = (i < m_panelCount);
        m_views[i]->setVisible(on);
        // Скрытые панели не должны участвовать в split
        if (QSplitter *sp = m_splitter) {
            // QSplitter скрывает через setVisible на виджете
            Q_UNUSED(sp);
        }
    }
}

void MainWindow::storeSplitterSizes()
{
    if (!m_splitter)
        return;
    const QList<int> sizes = m_splitter->sizes();
    if (sizes.isEmpty())
        return;
    QSettings &st = appSettings();
    st.setValue(QStringLiteral("ui/panelCount"), m_panelCount);
    QStringList list;
    int sum = 0;
    for (int s : sizes) {
        list << QString::number(s);
        sum += s;
    }
    if (sum < 50)
        return;
    st.setValue(QStringLiteral("ui/splitSizes"), list.join(QLatin1Char(',')));
    // совместимость со старым форматом
    if (sizes.size() >= 2) {
        st.setValue(QStringLiteral("ui/splitLeft"), sizes.at(0));
        st.setValue(QStringLiteral("ui/splitRight"), sizes.at(1));
    }
    st.sync();
}

void MainWindow::updateSplitRatioIndicator()
{
    if (m_splitRatioLabel)
        m_splitRatioLabel->hide();
    return;

    if (m_splitRatioLabel)
        m_splitRatioLabel->hide();

    const QList<int> sizes = m_splitter->sizes();
    QVector<int> vis;
    for (int i = 0; i < sizes.size() && i < m_views.size(); ++i) {
        if (m_views[i] && m_views[i]->isVisible() && sizes[i] > 0)
            vis.append(sizes[i]);
    }
    if (vis.size() < 2)
        return;

    int total = 0;
    for (int s : vis)
        total += s;
    if (total < 1)
        return;

    QVector<int> pcts;
    int sum = 0;
    for (int i = 0; i < vis.size(); ++i) {
        int p = qRound(100.0 * double(vis[i]) / double(total));
        pcts.append(p);
        sum += p;
    }
    if (!pcts.isEmpty() && sum != 100)
        pcts.last() += (100 - sum);

    QStringList parts;
    for (int p : pcts)
        parts << QStringLiteral("%1%").arg(p);
    const QString ratio = parts.join(QString::fromUtf8(" · "));

    // Только строка состояния, без плавающего бейджа и без знака =
    const QString cur = m_statusLabel->text();
    QString base = m_statusLabel->property("baseStatus").toString();
    if (base.isEmpty() && !cur.contains(QString::fromUtf8("Окна:")))
        m_statusLabel->setProperty("baseStatus", cur);
    base = m_statusLabel->property("baseStatus").toString();
    if (base.isEmpty())
        m_statusLabel->setText(QString::fromUtf8("Окна: %1").arg(ratio));
    else
        m_statusLabel->setText(QString::fromUtf8("%1   |   Окна: %2").arg(base, ratio));
}


void MainWindow::applySplitterSizes()
{
    if (!m_splitter)
        return;
    // При 2–3 окнах всегда равные доли. Сохранённый перекос больше не применяем —
    // именно он давал «среднее окно огромное» (27·46·27).
    if (m_panelCount >= 2) {
        equalizeSplitterSizes();
        return;
    }
    QSettings &st = appSettings();
    const QString raw = st.value(QStringLiteral("ui/splitSizes")).toString();
    if (!raw.isEmpty()) {
        const QStringList parts = raw.split(QLatin1Char(','));
        QList<int> sizes;
        for (const QString &p : parts)
            sizes << p.toInt();
        while (sizes.size() < m_views.size())
            sizes << 0;
        for (int i = 0; i < sizes.size() && i < m_views.size(); ++i) {
            if (i >= m_panelCount)
                sizes[i] = 0;
            else if (sizes[i] < 40)
                sizes[i] = 200;
        }
        m_splitter->setSizes(sizes);
    }
}

void MainWindow::openSearchDialog(BibleView *view)
{
    if (!view)
        return;
    if (!m_searchDialog) {
        m_searchDialog = new SearchDialog(&m_moduleManager, view->module(), this);
        m_searchDialog->setAttribute(Qt::WA_DeleteOnClose);
        QPointer<BibleView> targetView(view);
        connect(m_searchDialog, &SearchDialog::navigateRequested, this,
                [this, targetView](const SearchTarget &t) {
                    if (!targetView || !t.module || !t.module->isValid())
                        return;
                    if (targetView->module() != t.module)
                        targetView->setModule(t.module);
                    if (t.query.isEmpty())
                        targetView->goToVerseAtTop(t.book, t.chapter, t.verse);
                    else {
                        targetView->goTo(t.book, t.chapter, t.verse);
                        targetView->highlightSearchHit(t.query, t.verse, t.wholeWord, t.allForms);
                    }
                    raise();
                    activateWindow();
                });
    } else {
        m_searchDialog->setCurrentModule(view->module());
    }
    m_searchDialog->show();
    m_searchDialog->setWindowState((m_searchDialog->windowState() & ~Qt::WindowMinimized)
                                   | Qt::WindowActive);
    m_searchDialog->raise();
    m_searchDialog->activateWindow();
}

void MainWindow::openHistoryEntry(BibleView *view, const QString &moduleName,
                                  int book, int chapter, int verse)
{
    // Выбираем окно для перехода: 1 окно — первое, 2 — второе, 3 — третье
    BibleView *target = view;
    int visibleCount = 0;
    for (BibleView *v : m_views)
        if (v && v->isVisible()) ++visibleCount;
    if (visibleCount >= 2) {
        // последнее видимое окно
        for (int i = m_views.size() - 1; i >= 0; --i) {
            if (m_views[i] && m_views[i]->isVisible()) {
                target = m_views[i];
                break;
            }
        }
    } else if (visibleCount == 1) {
        for (BibleView *v : m_views)
            if (v && v->isVisible()) { target = v; break; }
    }
    if (!target)
        target = view;
    view = target;
    if (!view)
        return;
    Module *mod = m_moduleManager.moduleByName(moduleName);
    if (!mod || !mod->isValid()) {
        if (m_statusLabel)
            m_statusLabel->setText(QString::fromUtf8("Модуль не найден: %1").arg(moduleName));
        return;
    }

    bool hasBook = false;
    const auto books = mod->books();
    for (const auto &b : books) {
        if (b.id == book) {
            hasBook = true;
            break;
        }
    }

    const bool wasSyncing = m_syncingViews;
    m_syncingViews = true;
    if (view->module() != mod)
        view->setModule(mod);
    if (hasBook)
        view->goToVerseAtTop(book, qMax(0, chapter), verse > 0 ? verse : 1);
    else if (!books.isEmpty())
        view->goTo(books.first().id, 1, 1);
    m_syncingViews = wasSyncing;

    QSettings &settings = appSettings();
    const int idx = indexOfView(view);
    if (idx >= 0) {
        const QString key = panelKey(idx);
        settings.setValue(key + QStringLiteral("/module"), mod->name());
        settings.setValue(key + QStringLiteral("/book"), view->currentBook());
        settings.setValue(key + QStringLiteral("/chapter"), view->currentChapter());
        settings.sync();
    }
    setActivePanel(view);
    if (m_statusLabel)
        m_statusLabel->setText(QString::fromUtf8("Открыт модуль: %1").arg(mod->name()));
}

void MainWindow::attachSidePanelFor(BibleView *view)
{
    if (!m_sideHostLayout)
        return;
    while (m_sideHostLayout->count() > 0) {
        QLayoutItem *it = m_sideHostLayout->takeAt(0);
        if (it && it->widget())
            it->widget()->hide();
        delete it;
    }
    if (!view || !view->sidePanelWidget())
        return;
    QWidget *side = view->sidePanelWidget();
    side->setParent(m_sideHost);
    m_sideHostLayout->addWidget(side);
    side->show();
    QTimer::singleShot(0, this, [this]() { updateSidePanelTopOffset(); });
}

void MainWindow::updateSidePanelTopOffset()
{
    if (!m_sideHostLayout)
        return;
    int top = 0;
    for (BibleView *v : m_views) {
        if (!v || !v->isVisible())
            continue;
        top = qMax(top, v->textTopOffset());
    }
    if (m_activeView)
        top = qMax(top, m_activeView->textTopOffset());
    if (top < 0)
        top = 0;
    m_sideHostLayout->setContentsMargins(0, top, 0, 0);
    if (m_sideHost)
        m_sideHost->update();
}

void MainWindow::setActivePanel(BibleView *view)
{
    for (BibleView *v : m_views) {
        if (v)
            v->setActiveHighlight(v == view);
    }
    m_activeView = view;
    if (m_sidePanelVisible)
        attachSidePanelFor(view);
    updateSidePanelTopOffset();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Enter) {
        QWidget *w = qobject_cast<QWidget *>(watched);
        while (w) {
            for (BibleView *v : m_views) {
                if (v && (w == v || v->isAncestorOf(w))) {
                    if (m_activeView != v)
                        setActivePanel(v);
                    return QMainWindow::eventFilter(watched, event);
                }
            }
            w = w->parentWidget();
        }
    }
    if (event->type() == QEvent::Resize) {
        for (BibleView *v : m_views) {
            if (v && watched == v) {
                QTimer::singleShot(0, this, [this]() { updateSidePanelTopOffset(); });
                break;
            }
        }
    }
    if (event->type() == QEvent::MouseButtonPress) {
        QWidget *w = qobject_cast<QWidget *>(watched);
        while (w) {
            for (BibleView *v : m_views) {
                if (v && (w == v || v->isAncestorOf(w))) {
                    if (!m_views.isEmpty() && v != m_views.first()) {
                        alignPanelToReference(m_views.first(), v);
                    }
                    setActivePanel(v);
                    return QMainWindow::eventFilter(watched, event);
                }
            }
            w = w->parentWidget();
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::syncOtherView(BibleView *source, int book, int chapter, int verse)
{
    if (!m_scrollSyncEnabled)
        return;
    if (m_syncingViews || !source || book < 1 || chapter < 1)
        return;
    if (!source->syncEnabled())
        return;

    Module *srcMod = source->module();
    if (!isSyncableModule(srcMod))
        return;

    // Опора — фактический верх экрана ведущего окна: стих и доля внутри него.
    int sb = book, sc = chapter, sv = verse;
    double frac = 0.0;
    if (!source->topPlaceFraction(&sb, &sc, &sv, &frac) || sb < 1 || sc < 1) {
        sb = book; sc = chapter; sv = verse; frac = 0.0;
    }

    m_syncingViews = true;
    m_syncingScroll = true;
    for (BibleView *other : m_views) {
        if (!other || other == source || !other->isVisible())
            continue;
        // В группе синка только окна с зажатой ⇄ (и ведущий, и ведомые).
        if (!other->syncEnabled())
            continue;
        if (!isSyncableModule(other->module()))
            continue;
        applyPlaceToView(source, other, sb, sc, sv, frac);
    }
    m_syncingScroll = false;
    m_syncingViews = false;
}

bool MainWindow::isSyncableModule(Module *mod)
{
    // Синхронизируем все установленные модули: переводы, подстрочники,
    // комментарии, толкования, сноски, словари и карты. Где есть общие
    // книги/главы/стихи — по месту, где их нет — по доле прокрутки.
    return mod && mod->isValid();
}

// Ставит ведомое окно на то же место, что и ведущее: тот же стих и та же
// доля от его высоты. Даёт плавный ход и точное совпадение позиции
// (для одинаковой вёрстки — пиксель в пиксель, для разной — стих в той же точке).
bool MainWindow::applyPlaceToView(BibleView *source, BibleView *target,
                                  int srcBook, int srcChapter, int srcVerse, double frac)
{
    if (!source || !target || source == target)
        return false;
    Module *srcMod = source->module();
    Module *dstMod = target->module();
    if (!isSyncableModule(srcMod) || !isSyncableModule(dstMod))
        return false;
    if (srcBook < 1 || srcChapter < 1)
        return false;
    const int dstBook = dstMod->findBookIdMatching(srcMod, srcBook);
    if (dstBook < 1)
        return false;
    const int v = srcVerse > 0 ? srcVerse : 1;
    const bool reloaded = (target->currentBook() != dstBook || target->currentChapter() != srcChapter);
    target->setSyncEmitSuppressed(true);
    if (reloaded)
        target->goTo(dstBook, srcChapter, v);
    bool ok = false;
    // 1) Точное сопоставление по общим якорям главы: одинаковые стихи
    //    ставятся на одну и ту же точку, даже если в одном переводе стихи
    //    объединены (напр. 12–16) или отсутствуют.
    const auto srcAnchors = source->chapterAnchorDocY(srcBook, srcChapter);
    const auto dstAnchors = target->chapterAnchorDocY(dstBook, srcChapter);
    if (!srcAnchors.isEmpty() && !dstAnchors.isEmpty()) {
        QSet<int> dstSet;
        for (const auto &p : dstAnchors)
            dstSet.insert(p.first);
        QVector<QPair<int, int>> common; // (стих, Y в документе ведущего)
        for (const auto &p : srcAnchors) {
            if (dstSet.contains(p.first))
                common.append(p);
        }
        if (!common.isEmpty()) {
            const int topY = source->currentTopDocY();
            int c1 = -1;
            for (int i = 0; i < common.size(); ++i) {
                if (common[i].second <= topY + 1)
                    c1 = i;
                else
                    break;
            }
            if (c1 < 0)
                c1 = 0;
            const int c2 = c1 + 1;
            double f = 0.0;
            if (c2 < common.size()) {
                const int y1 = common[c1].second;
                const int y2 = common[c2].second;
                if (y2 > y1)
                    f = double(topY - y1) / double(y2 - y1);
                f = qBound(0.0, f, 1.0);
            }
            const int vA = common[c1].first;
            if (c2 < common.size()) {
                const int vB = common[c2].first;
                ok = target->scrollBetweenAnchors(dstBook, srcChapter, vA, vB, f);
            } else {
                ok = target->scrollBetweenAnchors(dstBook, srcChapter, vA, vA, 0.0);
            }
        }
    }
    // 2) Запасной путь — по собственным якорям окна / доле прокрутки.
    if (!ok)
        ok = target->scrollToPlaceFraction(dstBook, srcChapter, srcVerse, frac);
    target->setSyncEmitSuppressed(false);
    if (reloaded) {
        // После пересборки главы раскладка окна обновляется асинхронно —
        // повторяем установку места, когда документ готов.
        QPointer<BibleView> sp(source);
        QPointer<BibleView> tp(target);
        QTimer::singleShot(0, this, [this, sp, tp]() {
            if (!sp || !tp || m_syncingViews || m_syncingScroll)
                return;
            int sb = 0, sc = 0, sv = 0;
            double fr = 0.0;
            if (!sp->topPlaceFraction(&sb, &sc, &sv, &fr) || sb < 1 || sc < 1)
                return;
            m_syncingViews = true;
            m_syncingScroll = true;
            applyPlaceToView(sp, tp, sb, sc, sv, fr);
            m_syncingScroll = false;
            m_syncingViews = false;
        });
    }
    return ok;
}

void MainWindow::syncScrollFrom(BibleView *source, double ratio)
{
    if (!m_scrollSyncEnabled || m_syncingScroll || m_syncingViews || !source || !source->syncEnabled())
        return;
    Module *srcMod = source->module();
    if (!isSyncableModule(srcMod))
        return;

    int srcBook = 0, srcChapter = 0, srcVerse = 0;
    double frac = 0.0;
    const bool havePlace = source->topPlaceFraction(&srcBook, &srcChapter, &srcVerse, &frac);

    m_syncingScroll = true;
    m_syncingViews = true;
    for (BibleView *other : m_views) {
        if (!other || other == source || !other->isVisible())
            continue;
        if (!other->syncEnabled())
            continue;
        if (!isSyncableModule(other->module()))
            continue;

        bool synced = false;
        if (havePlace && srcBook > 0 && srcChapter > 0)
            synced = applyPlaceToView(source, other, srcBook, srcChapter, srcVerse, frac);
        if (!synced) {
            other->setSyncEmitSuppressed(true);
            other->setScrollRatio(ratio);
            other->setSyncEmitSuppressed(false);
        }
    }
    m_syncingViews = false;
    m_syncingScroll = false;
}

void MainWindow::alignPanelToReference(BibleView *reference, BibleView *target)
{
    if (!m_scrollSyncEnabled || m_syncingScroll || m_syncingViews)
        return;
    if (!reference || !target || reference == target)
        return;
    if (!isSyncableModule(reference->module()) || !isSyncableModule(target->module()))
        return;
    // Явный клик по панели выравнивает её к опорной независимо от
    // состояния кнопки синхронизации: это разовое действие пользователя.
    int srcBook = 0, srcChapter = 0, srcVerse = 0;
    double frac = 0.0;
    const bool havePlace = reference->topPlaceFraction(&srcBook, &srcChapter, &srcVerse, &frac);
    m_syncingScroll = true;
    m_syncingViews = true;
    bool synced = false;
    if (havePlace && srcBook > 0 && srcChapter > 0)
        synced = applyPlaceToView(reference, target, srcBook, srcChapter, srcVerse, frac);
    if (!synced) {
        target->setSyncEmitSuppressed(true);
        target->setScrollRatio(reference->scrollRatio());
        target->setSyncEmitSuppressed(false);
    }
    m_syncingViews = false;
    m_syncingScroll = false;
}

void MainWindow::rebindViewsFromSettings()
{
    QSettings &settings = appSettings();
    auto bind = [this, &settings](BibleView *view, const QString &keyPrefix) {
        if (!view)
            return;
        const QString name = settings.value(keyPrefix + "/module").toString();
        Module *mod = name.isEmpty() ? nullptr : m_moduleManager.moduleByName(name);
        if (view->module() && mod && view->module()->name() == mod->name()) {
            view->setModule(mod);
            int book = settings.value(keyPrefix + "/book", 0).toInt();
            int chapter = settings.value(keyPrefix + "/chapter", 1).toInt();
            if (book > 0)
                view->goTo(book, qMax(1, chapter), 1);
            return;
        }
        view->setModule(mod);
        if (mod) {
            int book = settings.value(keyPrefix + "/book", 0).toInt();
            int chapter = settings.value(keyPrefix + "/chapter", 1).toInt();
            if (book > 0)
                view->goTo(book, qMax(1, chapter), 1);
        }
    };
    for (int i = 0; i < m_views.size(); ++i)
        bind(m_views[i], panelKey(i));
}

void MainWindow::openModuleManagerFor(BibleView *view, bool managementMode)
{
    if (!view)
        return;

    saveSettings();

    // Снимок всех панелей на случай сбоев
    struct Snap {
        QString name;
        int book = 0;
        int chapter = 1;
    };
    QVector<Snap> snaps(m_views.size());
    for (int i = 0; i < m_views.size(); ++i) {
        BibleView *v = m_views[i];
        if (v && v->module()) {
            snaps[i].name = v->module()->name();
            snaps[i].book = v->currentBook();
            snaps[i].chapter = v->currentChapter();
        }
    }

    m_pendingView = view;
    const QString currentName = (view && view->module()) ? view->module()->name() : QString();
    const QString title = managementMode
                              ? QString::fromUtf8("Менеджер модулей")
                              : QString::fromUtf8("Моя библиотека");
    ModuleManagerDialog dlg(&m_moduleManager, this, currentName, title, managementMode);
    connect(&dlg, &ModuleManagerDialog::moduleSelected, this, [this, view](Module *module) {
        if (!module || !view)
            return;

        // Место из другого окна (не из целевого): тот же стих на той же высоте.
        int refBook = 0;
        int refChapter = 1;
        int refVerse = 1;
        int refOffset = 0;
        double refFrac = 0.0;
        Module *refMod = nullptr;
        BibleView *refView = nullptr;
        auto takeReference = [&](BibleView *other) -> bool {
            if (!other || other == view || !other->isVisible())
                return false;
            Module *om = other->module();
            if (!om || !om->isValid() || other->currentBook() < 1)
                return false;
            int b = 0, c = 0, v = 0, off = 0;
            double f = 0.0;
            if (other->topPlaceFraction(&b, &c, &v, &f)) {
                refBook = b;
                refChapter = qMax(1, c);
                refVerse = v > 0 ? v : 1;
                refFrac = f;
            } else if (other->topPlace(&b, &c, &v, &off)) {
                refBook = b;
                refChapter = qMax(1, c);
                refVerse = v > 0 ? v : 1;
                refOffset = off;
            } else {
                refBook = other->currentBook();
                refChapter = qMax(1, other->currentChapter());
                refVerse = 1;
                refOffset = 0;
            }
            refMod = om;
            refView = other;
            return true;
        };
        // 1) активное другое окно  2) первое другое с Библией  3) любое другое
        bool gotRef = false;
        for (BibleView *other : m_views) {
            if (!other || !other->isActiveHighlight() || !other->module()
                || !other->module()->isBibleText())
                continue;
            if (takeReference(other)) { gotRef = true; break; }
        }
        if (!gotRef) {
            for (BibleView *other : m_views) {
                if (!other || !other->module() || !other->module()->isBibleText())
                    continue;
                if (takeReference(other)) { gotRef = true; break; }
            }
        }
        if (!gotRef) {
            for (BibleView *other : m_views) {
                if (takeReference(other)) { gotRef = true; break; }
            }
        }
        // Если других окон нет — сохраняем позицию текущей панели
        if (!gotRef && view->module() && view->module()->isValid()
            && view->currentBook() > 0) {
            refBook = view->currentBook();
            refChapter = qMax(1, view->currentChapter());
            refVerse = 1;
            refOffset = 0;
            refMod = view->module();
            refView = view;
        }

        // Блокируем синк на всё время смены модуля, иначе setModule
        // откроет «первую книгу» и утащит соседние окна
        const bool wasSyncing = m_syncingViews;
        m_syncingViews = true;

        view->setModule(module);

        if (!module->isBibleText())
            view->recordHistoryPlace();

        // Открываем ту же книгу/главу, что в окне-образце, для любого модуля,
        // в котором такая книга есть (перевод, подстрочник, комментарий, сноски).
        int targetBook = 0;
        int targetChapter = refChapter;
        if (refBook > 0 && refMod) {
            int dstBook = module->findBookIdMatching(refMod, refBook);
            if (dstBook < 1)
                dstBook = refBook;
            bool has = false;
            for (const auto &b : module->books()) {
                if (b.id == dstBook) {
                    has = true;
                    break;
                }
            }
            if (has)
                targetBook = dstBook;
        }
        // Книги нет в новом модуле (напр. Бытие при только-НЗ) —
        // открываем первую книгу модуля (для РБО — Матфей)
        if (targetBook < 1 && module->isBibleText()) {
            for (const auto &b : module->books()) {
                if (b.id > 0) {
                    targetBook = b.id;
                    targetChapter = 1;
                    break;
                }
            }
        }
        if (targetBook > 0) {
            const QVector<int> chs = module->chapterNumbers(targetBook);
            if (!chs.isEmpty() && !chs.contains(targetChapter))
                targetChapter = chs.first();
            view->goTo(targetBook, targetChapter, 1);
            // Ставим окно ровно на место окна-образца: тот же стих на той же
            // высоте. Если стиха в модуле нет — ближайший существующий.
            if (refView && refChapter == targetChapter && refVerse > 0) {
                const QVector<int> verses = module->verseNumbers(targetBook, targetChapter);
                if (!verses.isEmpty()) {
                    if (!view->scrollToPlaceFraction(targetBook, targetChapter, refVerse, refFrac))
                        view->scrollToPlace(targetBook, targetChapter, refVerse, refOffset);
                }
            }
        }
        // Соседние окна не трогаем: они остаются на своём месте чтения.

        m_syncingViews = wasSyncing;

        QSettings &settings = appSettings();
        const int idx = indexOfView(view);
        const QString key = (idx >= 0) ? panelKey(idx) : QStringLiteral("panel/0");
        settings.setValue(key + QStringLiteral("/module"), module->name());
        settings.setValue(key + QStringLiteral("/book"), view->currentBook());
        settings.setValue(key + QStringLiteral("/chapter"), view->currentChapter());
        if (m_statusLabel)
            m_statusLabel->setText(QString::fromUtf8("Загружен модуль: %1").arg(module->name()));
    });
    connect(&dlg, &ModuleManagerDialog::moduleDeleted, this, [this](const QString &name) {
        if (name.isEmpty())
            return;
        QSettings &settings = appSettings();
        for (int i = 0; i < m_views.size(); ++i) {
            BibleView *v = m_views[i];
            if (!v || !v->module())
                continue;
            if (v->module()->name() != name)
                continue;
            v->setModule(nullptr);
            const QString key = panelKey(i);
            settings.remove(key + QStringLiteral("/module"));
            settings.remove(key + QStringLiteral("/book"));
            settings.remove(key + QStringLiteral("/chapter"));
        }
        if (m_statusLabel)
            m_statusLabel->setText(QString::fromUtf8("Модуль удалён: %1").arg(name));
    });
    dlg.exec();
    m_pendingView = nullptr;

    // Восстановить опустевшие панели
    for (int i = 0; i < m_views.size(); ++i) {
        BibleView *v = m_views[i];
        if (!v || v->module() || snaps[i].name.isEmpty())
            continue;
        if (Module *m = m_moduleManager.moduleByName(snaps[i].name)) {
            v->setModule(m);
            if (snaps[i].book > 0)
                v->goTo(snaps[i].book, qMax(1, snaps[i].chapter), 1);
        }
    }
}

void MainWindow::onModuleSelected(Module *module)
{
    Q_UNUSED(module);
}

void MainWindow::loadSettings()
{
    QSettings &settings = appSettings();
    if (settings.contains("window/geometry"))
        restoreGeometry(settings.value("window/geometry").toByteArray());
    if (settings.contains("window/state"))
        restoreState(settings.value("window/state").toByteArray());

    m_scrollSyncEnabled = settings.value(QStringLiteral("ui/scrollSync"), true).toBool();
    if (m_scrollSyncAction) {
        QSignalBlocker b(m_scrollSyncAction);
        m_scrollSyncAction->setChecked(m_scrollSyncEnabled);
    }

    for (int i = 0; i < m_views.size(); ++i) {
        if (!m_views[i])
            continue;
        int fs = settings.value(panelKey(i) + QStringLiteral("/fontSize"), 13).toInt();
        // совместимость
        if (i == 0 && !settings.contains(panelKey(0) + "/fontSize"))
            fs = settings.value(QStringLiteral("panel/left/fontSize"), 13).toInt();
        if (i == 1 && !settings.contains(panelKey(1) + "/fontSize"))
            fs = settings.value(QStringLiteral("panel/right/fontSize"), 13).toInt();
        m_views[i]->setFontSize(fs);
    }
}

void MainWindow::saveSettings()
{
    QSettings &settings = appSettings();
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("window/state"), saveState());
    settings.setValue(QStringLiteral("ui/panelCount"), m_panelCount);
    settings.setValue(QStringLiteral("ui/scrollSync"), m_scrollSyncEnabled);
    storeSplitterSizes();

    for (int i = 0; i < m_views.size(); ++i) {
        BibleView *view = m_views[i];
        if (!view)
            continue;
        const QString keyPrefix = panelKey(i);
        settings.setValue(keyPrefix + QStringLiteral("/fontSize"), view->fontSize());
        if (!view->module())
            continue;
        settings.setValue(keyPrefix + QStringLiteral("/module"), view->module()->name());
        settings.setValue(keyPrefix + QStringLiteral("/book"), view->currentBook());
        settings.setValue(keyPrefix + QStringLiteral("/chapter"), view->currentChapter());
    }
    // дублируем в старые ключи для совместимости
    if (m_views.size() > 0 && m_views[0] && m_views[0]->module()) {
        settings.setValue(QStringLiteral("panel/left/module"), m_views[0]->module()->name());
        settings.setValue(QStringLiteral("panel/left/book"), m_views[0]->currentBook());
        settings.setValue(QStringLiteral("panel/left/chapter"), m_views[0]->currentChapter());
    }
    if (m_views.size() > 1 && m_views[1] && m_views[1]->module()) {
        settings.setValue(QStringLiteral("panel/right/module"), m_views[1]->module()->name());
        settings.setValue(QStringLiteral("panel/right/book"), m_views[1]->currentBook());
        settings.setValue(QStringLiteral("panel/right/chapter"), m_views[1]->currentChapter());
    }
    settings.sync();
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    // Не восстанавливаем перекошенные доли — всегда равные окна.
    // (раньше applySplitterSizes() после equalize снова ставил 27·46·27)
    QTimer::singleShot(30, this, [this]() { equalizeSplitterSizes(); });
    QTimer::singleShot(150, this, [this]() { equalizeSplitterSizes(); });
    if (!m_uiRestored) {
        m_uiRestored = true;
        QTimer::singleShot(400, this, [this]() { equalizeSplitterSizes(); });
    }
}

void MainWindow::hideEvent(QHideEvent *event)
{
    storeSplitterSizes();
    QMainWindow::hideEvent(event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    storeSplitterSizes();
    saveSettings();
    QMainWindow::closeEvent(event);
}

void MainWindow::onMinimize() {}
void MainWindow::onMaximize() {}
void MainWindow::onClose() { close(); }
void MainWindow::onControlsPositionChanged(int) {}
void MainWindow::applySystemTheme() {}
void MainWindow::changeEvent(QEvent *event) { QMainWindow::changeEvent(event); }
