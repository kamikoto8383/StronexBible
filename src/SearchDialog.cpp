#include "SearchDialog.h"
#include "ModuleManager.h"
#include "Module.h"
#include "Theme.h"

#include <QLineEdit>
#include <QRadioButton>
#include <QCheckBox>
#include <QPushButton>
#include <QListWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QApplication>
#include <QPalette>
#include <QVector>

SearchDialog::SearchDialog(ModuleManager *manager, Module *current, QWidget *parent)
    : QDialog(parent)
    , m_manager(manager)
    , m_current(current)
{
    setWindowTitle(QString::fromUtf8("Поиск по Библии"));
    resize(680, 520);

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
    setStyleSheet(Theme::instance().dialogStyleSheet());

    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(8);

    auto *queryRow = new QHBoxLayout;
    queryRow->addWidget(new QLabel(QString::fromUtf8("Слово или фраза:"), this));
    m_query = new QLineEdit(this);
    m_query->setClearButtonEnabled(true);
    m_query->setPlaceholderText(QString::fromUtf8("Например: любовь или «да будет свет»"));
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

    auto *caseRow = new QHBoxLayout;
    m_caseSensitive = new QCheckBox(QString::fromUtf8("Искать с учётом регистра"), this);
    m_caseSensitive->setChecked(false);
    caseRow->addWidget(m_caseSensitive);
    caseRow->addStretch(1);
    layout->addLayout(caseRow);

    const QString curName = (m_current && m_current->isValid())
        ? m_current->name() : QString::fromUtf8("модуль не выбран");
    auto *curLabel = new QLabel(QString::fromUtf8("Текущий модуль: %1").arg(curName), this);
    curLabel->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::instance().muted().name()));
    layout->addWidget(curLabel);

    m_status = new QLabel(this);
    m_status->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::instance().muted().name()));
    layout->addWidget(m_status);

    m_results = new QListWidget(this);
    m_results->setAlternatingRowColors(true);
    m_results->setWordWrap(true);
    layout->addWidget(m_results, 1);

    auto *btnRow = new QHBoxLayout;
    auto *gotoBtn = new QPushButton(QString::fromUtf8("Перейти к стиху"), this);
    gotoBtn->setEnabled(false);
    auto *closeBtn = new QPushButton(QString::fromUtf8("Закрыть"), this);
    btnRow->addStretch(1);
    btnRow->addWidget(gotoBtn);
    btnRow->addWidget(closeBtn);
    layout->addLayout(btnRow);

    connect(m_searchBtn, &QPushButton::clicked, this, &SearchDialog::runSearch);
    connect(m_query, &QLineEdit::returnPressed, this, &SearchDialog::runSearch);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(gotoBtn, &QPushButton::clicked, this, &SearchDialog::onActivate);
    connect(m_results, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) { onActivate(); });
    connect(m_results, &QListWidget::currentItemChanged, this,
            [gotoBtn](QListWidgetItem *cur, QListWidgetItem *) {
                gotoBtn->setEnabled(cur && cur->data(Qt::UserRole).isValid());
            });

    m_query->setFocus();
}

void SearchDialog::runSearch()
{
    const QString q = m_query->text().trimmed();
    if (q.isEmpty()) {
        m_status->setText(QString::fromUtf8("Введите слово или фразу для поиска."));
        m_results->clear();
        return;
    }
    if (!m_manager) {
        m_status->setText(QString::fromUtf8("Менеджер модулей недоступен."));
        return;
    }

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
    m_status->setText(QString::fromUtf8("Идёт поиск…"));
    QApplication::setOverrideCursor(Qt::WaitCursor);

    const bool cs = m_caseSensitive && m_caseSensitive->isChecked();
    const int perModule = 300;
    const int totalCap = 1000;
    int total = 0;
    int modsHit = 0;
    bool capped = false;

    for (Module *m : mods) {
        const auto hits = m->search(q, perModule, cs);
        if (hits.isEmpty())
            continue;
        ++modsHit;
        for (const auto &h : hits) {
            QString abbr;
            int canon = m->canonicalBookNumber(h.book);
            if (canon < 1)
                canon = h.book;
            if (canon >= 1 && canon <= 66)
                abbr = Module::bookAbbr(canon);
            if (abbr.isEmpty() || abbr == QString::number(canon))
                abbr = !h.bookName.isEmpty() ? h.bookName : m->bookNameById(h.book);
            const QString label = QString::fromUtf8("%1 · %2 %3:%4 — %5")
                                      .arg(m->name(), abbr)
                                      .arg(h.chapter).arg(h.verse)
                                      .arg(h.snippet);
            auto *it = new QListWidgetItem(label, m_results);
            it->setData(Qt::UserRole,
                        static_cast<qulonglong>(reinterpret_cast<quintptr>(m)));
            it->setData(Qt::UserRole + 1, h.book);
            it->setData(Qt::UserRole + 2, h.chapter);
            it->setData(Qt::UserRole + 3, h.verse);
            it->setData(Qt::UserRole + 4, q);
            it->setToolTip(QString::fromUtf8("%1\n%2 %3:%4")
                               .arg(m->name(), abbr)
                               .arg(h.chapter)
                               .arg(h.verse));
            if (++total >= totalCap) {
                capped = true;
                break;
            }
        }
        if (capped)
            break;
    }
    QApplication::restoreOverrideCursor();

    if (total == 0) {
        m_status->setText(QString::fromUtf8("Ничего не найдено (модулей: %1).").arg(mods.size()));
    } else if (capped) {
        m_status->setText(QString::fromUtf8(
            "Показано %1 результатов — достигнут предел. Уточните запрос.").arg(total));
    } else {
        m_status->setText(QString::fromUtf8("Найдено %1 в %2 модулях (из %3).")
                              .arg(total).arg(modsHit).arg(mods.size()));
    }
    if (m_results->count() > 0)
        m_results->setCurrentRow(0);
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
    accept();
}
