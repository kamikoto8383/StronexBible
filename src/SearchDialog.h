#ifndef SEARCHDIALOG_H
#define SEARCHDIALOG_H

#include <QDialog>
#include <QString>

class QLineEdit;
class QListWidget;
class QLabel;
class QCheckBox;
class QRadioButton;
class QPushButton;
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
    SearchTarget selectedTarget() const { return m_target; }

private slots:
    void runSearch();
    void onActivate();

private:
    ModuleManager *m_manager = nullptr;
    Module *m_current = nullptr;
    QLineEdit *m_query = nullptr;
    QRadioButton *m_scopeModule = nullptr;
    QRadioButton *m_scopeAll = nullptr;
    QRadioButton *m_scopeBible = nullptr;
    QCheckBox *m_caseSensitive = nullptr;
    QPushButton *m_searchBtn = nullptr;
    QListWidget *m_results = nullptr;
    QLabel *m_status = nullptr;
    SearchTarget m_target;
};

#endif // SEARCHDIALOG_H
