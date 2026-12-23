#ifndef SEARCHDIALOG_H
#define SEARCHDIALOG_H

#include <QDialog>
#include <QString>
#include <QVector>
#include <QPair>

class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QLabel;
class QCheckBox;
class QRadioButton;
class QPushButton;
class QTextBrowser;
class QScrollArea;
class QEvent;
class Module;
class ModuleManager;

/** Выбранный результат поиска: модуль и место в нём. */
struct SearchTarget {
    Module *module = nullptr;
    int book = 0;
    int chapter = 0;
    int verse = 0;
    QString query;
    bool wholeWord = false;
    bool allForms = false;
};

class SearchDialog : public QDialog
{
    Q_OBJECT
public:
    SearchDialog(ModuleManager *manager, Module *current, QWidget *parent = nullptr);
    void setCurrentModule(Module *current);
    SearchTarget selectedTarget() const { return m_target; }

signals:
    void navigateRequested(const SearchTarget &target);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void runSearch();
    void onActivate();
    void updatePreview();
    void applyStatsFilter();

private:
    static bool parseReference(const QString &q, QString *bookOut, int *chapterOut,
                               int *verseOut, int *verseEndOut);
    static int findBookForAlias(const Module *mod, const QString &alias);
    void saveSearchState();
    void restoreSearchState();

    ModuleManager *m_manager = nullptr;
    Module *m_current = nullptr;
    QLineEdit *m_query = nullptr;
    QRadioButton *m_scopeModule = nullptr;
    QRadioButton *m_scopeAll = nullptr;
    QRadioButton *m_scopeBible = nullptr;
    QCheckBox *m_caseSensitive = nullptr;
    QCheckBox *m_wholePhrase = nullptr;
    QCheckBox *m_wholeWord = nullptr;
    QCheckBox *m_allForms = nullptr;
    QPushButton *m_searchBtn = nullptr;
    QListWidget *m_results = nullptr;
    QTextBrowser *m_preview = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_statsInfo = nullptr;
    QWidget *m_stats = nullptr;
    QScrollArea *m_statsScroll = nullptr;
    QPushButton *m_detailsBtn = nullptr;
    QPushButton *m_statsBarsBtn = nullptr;
    QPushButton *m_statsDonutBtn = nullptr;
    QString m_statsFilter;
    QVector<QPair<QString, int>> m_statsData;
    QLabel *m_currentLabel = nullptr;
    SearchTarget m_target;
};

#endif // SEARCHDIALOG_H
