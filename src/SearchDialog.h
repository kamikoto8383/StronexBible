#ifndef SEARCHDIALOG_H
#define SEARCHDIALOG_H

#include <QDialog>
#include <QString>

class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QLabel;
class QCheckBox;
class QRadioButton;
class QPushButton;
class QTextBrowser;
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
    QPushButton *m_searchBtn = nullptr;
    QListWidget *m_results = nullptr;
    QTextBrowser *m_preview = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_currentLabel = nullptr;
    SearchTarget m_target;
};

#endif // SEARCHDIALOG_H
