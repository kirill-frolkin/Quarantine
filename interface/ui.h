#pragma once
#include <QtWidgets>
#include "storage/database.h"
using namespace std;

enum class View { Journal, Quarantine, Selection };

void applyStyle();
QPushButton *button(QString text, QString role = "");
QLabel *label(QString text, QString role = "");
QVBoxLayout *page(QDialog &dialog, QString title, int width, int height);
QTableWidget *table(QStringList headers);
void fillRow(QTableWidget *grid, int row, const QStringList &values);
void showError(QWidget *parent, const exception &error);
bool confirm(QWidget *parent, QString question);
bool login(Database &db, QString &user, bool settings = false);
bool editRecord(QWidget *parent, Database &db, Record record = {});
void showDetails(QWidget *parent, const Record &record);
void showRecords(QWidget *parent, Database &db, View view);
void showStatistics(QWidget *parent, const vector<Record> &records);
void showBackups(QWidget *parent, Database &db);
void showHistory(QWidget *parent);
bool dashboard(Database &db, QString user);
void runDemo(Database &db);
void writeCsv(const QString &path, const vector<Record> &rows, bool statistics);
void saveTable(QWidget *parent, const vector<Record> &rows, bool statistics);
