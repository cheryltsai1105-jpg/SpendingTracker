#include "HistoryTab.h"
#include "DataStore.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QSettings>
#include <QDateTime>
#include <QFont>

HistoryTab::HistoryTab(QWidget *parent)
    : QWidget(parent)
{
    QVBoxLayout *lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 12, 12, 12);
    lay->setSpacing(8);

    // ── Header ────────────────────────────────────────────────────────────────
    QLabel *header = new QLabel("Transaction History", this);
    QFont hf = header->font();
    hf.setPointSize(15);
    hf.setBold(true);
    header->setFont(hf);
    header->setAlignment(Qt::AlignCenter);
    lay->addWidget(header);

    // ── Search bar row ────────────────────────────────────────────────────────
    QHBoxLayout *searchRow = new QHBoxLayout();
    searchRow->setSpacing(8);

    QLabel *searchIcon = new QLabel("🔍", this);
    searchIcon->setFixedWidth(22);

    m_searchBar = new QLineEdit(this);
    m_searchBar->setPlaceholderText("Search by title, amount, or date…");
    m_searchBar->setClearButtonEnabled(true);   // shows an ✕ button inside the field
    QFont sf = m_searchBar->font();
    sf.setPointSize(10);
    m_searchBar->setFont(sf);
    m_searchBar->setStyleSheet(
        "QLineEdit { border: 1px solid #4a82dc; border-radius: 5px; padding: 4px 8px; }"
        "QLineEdit:focus { border: 1px solid #4a82dc; }");

    m_resultLabel = new QLabel("", this);
    m_resultLabel->setStyleSheet("color: #888; font-size: 9pt;");
    m_resultLabel->setFixedWidth(90);
    m_resultLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    searchRow->addWidget(searchIcon);
    searchRow->addWidget(m_searchBar, 1);
    searchRow->addWidget(m_resultLabel);
    lay->addLayout(searchRow);

    // ── Table ─────────────────────────────────────────────────────────────────
    m_table = new QTableWidget(0, 3, this);
    m_table->setHorizontalHeaderLabels({"Title", "Amount ($)", "Date & Time"});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    m_table->setSortingEnabled(false);
    m_table->setStyleSheet(
        "QTableWidget { gridline-color: #ddd; font-size: 11pt; }"
        "QHeaderView::section { background: #e3eaf5; font-weight: bold; "
        "                       padding: 6px; border: none; border-bottom: 1px solid #bbb; }"
        "QTableWidget::item { padding: 4px 8px; }"
        "QTableWidget::item:selected { background: #c5d8f5; color: black; }");

    lay->addWidget(m_table);

    // Wire search bar → filter
    connect(m_searchBar, &QLineEdit::textChanged,
            this,        &HistoryTab::onSearchChanged);

    loadFromSettings();
}

// ── Search / filter ───────────────────────────────────────────────────────────
void HistoryTab::onSearchChanged(const QString &text)
{
    QString query = text.trimmed();
    int total   = m_table->rowCount();
    int visible = 0;

    for (int row = 0; row < total; ++row) {
        bool match = false;

        if (query.isEmpty()) {
            match = true;   // empty query → show everything
        } else {
            // Check all three columns for a case-insensitive partial match
            for (int col = 0; col < 3; ++col) {
                QTableWidgetItem *item = m_table->item(row, col);
                if (item && item->text().contains(query, Qt::CaseInsensitive)) {
                    match = true;
                    break;
                }
            }
        }

        m_table->setRowHidden(row, !match);
        if (match) ++visible;
    }

    // Update result label
    if (query.isEmpty())
        m_resultLabel->setText("");
    else
        m_resultLabel->setText(QString("%1 of %2").arg(visible).arg(total));
}

// ── Insert one row (shared by loadFromSettings and appendLatestEntry) ─────────
void HistoryTab::insertRow(const QString &title, double amount, const QString &displayDate)
{
    int row = m_table->rowCount();
    m_table->insertRow(row);

    auto *ti = new QTableWidgetItem(title);
    auto *ai = new QTableWidgetItem(QString("$%1").arg(amount, 0, 'f', 2));
    auto *di = new QTableWidgetItem(displayDate);

    ai->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    ai->setForeground(QColor(0x1a, 0x4f, 0x8a));

    m_table->setItem(row, 0, ti);
    m_table->setItem(row, 1, ai);
    m_table->setItem(row, 2, di);

    // Keep the new row consistent with any active search filter
    const QString query = m_searchBar->text().trimmed();
    if (!query.isEmpty()) {
        bool match = title.contains(query, Qt::CaseInsensitive)
                  || ai->text().contains(query, Qt::CaseInsensitive)
                  || displayDate.contains(query, Qt::CaseInsensitive);
        m_table->setRowHidden(row, !match);
        // Refresh result label
        onSearchChanged(m_searchBar->text());
    }
}

// ── Append the most recent DataStore entry ────────────────────────────────────
void HistoryTab::appendLatestEntry()
{
    const auto &entries = DataStore::instance().entries;
    if (entries.isEmpty()) return;

    const SpendingEntry &e = entries.last();
    QDateTime dt  = QDateTime::fromString(e.dateTime, Qt::ISODate);
    QString   dts = dt.isValid()
                  ? dt.toString("MMM dd, yyyy  hh:mm ap")
                  : e.dateTime;

    insertRow(e.title, e.amount, dts);
    m_table->scrollToBottom();
    saveAllToSettings();
}

// ── Persistence ───────────────────────────────────────────────────────────────
void HistoryTab::loadFromSettings()
{
    QSettings s("SpendingTrackerApp", "SpendingTracker");
    int n = s.beginReadArray("history");
    for (int i = 0; i < n; ++i) {
        s.setArrayIndex(i);
        QString title  = s.value("title").toString();
        double  amount = s.value("amount").toDouble();
        QString dtStr  = s.value("dateTime").toString();

        // dateTime in history is stored as the display string already
        insertRow(title, amount, dtStr);
    }
    s.endArray();
}

void HistoryTab::saveAllToSettings() const
{
    QSettings s("SpendingTrackerApp", "SpendingTracker");
    int rows = m_table->rowCount();
    s.beginWriteArray("history", rows);
    for (int i = 0; i < rows; ++i) {
        s.setArrayIndex(i);
        QString amtText = m_table->item(i, 1)->text();
        amtText.remove('$');
        s.setValue("title",    m_table->item(i, 0)->text());
        s.setValue("amount",   amtText.toDouble());
        s.setValue("dateTime", m_table->item(i, 2)->text());
    }
    s.endArray();
}
