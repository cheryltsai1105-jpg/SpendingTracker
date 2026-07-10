#pragma once
#include <QWidget>

class QTableWidget;
class QLineEdit;
class QLabel;

class HistoryTab : public QWidget
{
    Q_OBJECT
public:
    explicit HistoryTab(QWidget *parent = nullptr);

    // Append the most-recent DataStore entry to the table and persist it.
    void appendLatestEntry();

private slots:
    void onSearchChanged(const QString &text);

private:
    QTableWidget *m_table;
    QLineEdit    *m_searchBar;
    QLabel       *m_resultLabel;   // shows "X of Y results"

    void loadFromSettings();
    void saveAllToSettings() const;

    // Insert one row into the table (shared by load and append)
    void insertRow(const QString &title, double amount, const QString &displayDate);
};
