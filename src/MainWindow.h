#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSettings>
#include <QVector>
#include <QPointer>
class QVBoxLayout;
#include "ModuleManager.h"

class QLabel;
class QTimer;
class QPushButton;
class QSplitter;
class QAction;
class QActionGroup;
class BibleView;
class Module;
class SearchDialog;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    static const int MaxPanels = 3;

    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onMinimize();
    void onMaximize();
    void onClose();
    void onControlsPositionChanged(int index);
    void openModuleManagerFor(BibleView *view, bool managementMode = true);
    void rebindViewsFromSettings();
    void onModuleSelected(Module *module);
    void applySystemTheme();
    void syncOtherView(BibleView *source, int book, int chapter, int verse);
    void syncScrollFrom(BibleView *source, double ratio);
    void alignPanelToReference(BibleView *reference, BibleView *target);
    bool applyPlaceToView(BibleView *source, BibleView *target, int srcBook,
                          int srcChapter, int srcVerse, double frac);
    void setActivePanel(BibleView *view);
    void setPanelCount(int count);
    static bool isSyncableModule(Module *mod);

private:
    void setupUi();
    void loadSettings();
    void saveSettings();
    void wireView(BibleView *view);
    void applyPanelVisibility();
    void equalizeSplitterSizes();
    void closePanel(BibleView *view);
    void addPanel();
    void updatePanelChrome();
    QString panelKey(int index) const;
    int indexOfView(BibleView *view) const;
    void storeSplitterSizes();
    void updateSplitRatioIndicator();
    void applySplitterSizes();
    void updateSidePanelTopOffset();

    QWidget *m_centralRoot = nullptr;
    QSplitter *m_splitter = nullptr;
    QSplitter *m_outerSplitter = nullptr;
    QWidget *m_sideHost = nullptr;
    QVBoxLayout *m_sideHostLayout = nullptr;
    QAction *m_sidePanelAction = nullptr;
    bool m_sidePanelVisible = true;
    void attachSidePanelFor(BibleView *view);
    void openSearchDialog(BibleView *view);
    void openHistoryEntry(BibleView *view, const QString &moduleName, int book, int chapter, int verse);
    QPointer<SearchDialog> m_searchDialog;
    QVector<BibleView *> m_views;
    int m_panelCount = 2;

    QLabel *m_statusLabel = nullptr;
    QPushButton *m_modulesButton = nullptr;
    QActionGroup *m_windowGroup = nullptr;
    QAction *m_windowActions[MaxPanels] = {};

    ModuleManager m_moduleManager;
    BibleView *m_pendingView = nullptr;
    BibleView *m_activeView = nullptr;
    bool m_uiRestored = false;
    bool m_syncingViews = false;
    bool m_syncingScroll = false;
    bool m_scrollSyncEnabled = true;
    QTimer *m_syncDebounce = nullptr;
    QPointer<BibleView> m_pendingSyncSource;
    double m_pendingSyncRatio = 0;
    QAction *m_scrollSyncAction = nullptr;
    QLabel *m_splitRatioLabel = nullptr;
    QTimer *m_splitRatioHideTimer = nullptr;
};

#endif
