#include "ui.h"
using namespace std;

void applyStyle() {
    QApplication::setStyle("Fusion");
    qApp->setStyleSheet(R"(
    QWidget {font-family:"DejaVu Sans"; font-size:14px; color:#192e46;}
    QDialog, QMessageBox {background:#f3f6fa;}
    QLabel {background:transparent;}
    QLabel#title {font-size:24px; font-weight:bold; color:#122945;}
    QLabel#subtitle {font-size:16px; font-weight:bold;}
    QLabel#muted {color:#506682; font-size:13px;}
    QLabel#warning {color:#aa2b35;}
    QFrame#card {background:white; border:1px solid #dce5ef; border-radius:12px;}
    QPushButton {background:white; border:1px solid #ccd8e5; border-radius:7px;
                 padding:9px 13px; font-weight:600; min-height:18px;}
    QPushButton:hover {background:#edf4ff; border-color:#84a8df;}
    QPushButton:pressed {background:#dce7fa;}
    QPushButton#primary {background:#205aca; color:white; border-color:#205aca;}
    QPushButton#primary:hover {background:#1749a9;}
    QPushButton#danger {color:#b12434;border-color:#efc5ce;}
    QPushButton#danger:hover {background:#fff1f3;}
    QPushButton#primary:disabled, QPushButton#danger:disabled, QPushButton:disabled {background:#eef1f5;color:#8291a3;border-color:#dae1ec;}
    QLineEdit,QComboBox,QDateEdit,QPlainTextEdit {background:white;border:1px solid #c8d6e5;
        border-radius:6px; padding:8px; min-height:20px; selection-background-color:#2461d2;}
    QLineEdit:focus,QComboBox:focus,QDateEdit:focus,QPlainTextEdit:focus {border:1px solid #2461d2;}
    QTableWidget {background:white;border:1px solid #dae4ed;border-radius:8px;
        selection-background-color:#dbeaff;selection-color:#102743;outline:none;}
    QTableWidget::item {border-bottom:1px solid #e8eef5; padding:4px;}
    QHeaderView::section {background:#e8eef6; color:#405977; font-weight:bold;
        padding:9px 4px; border:none;}
    QToolTip {background:white;color:#1c314f;}
    )");
}

QPushButton *button(QString text, QString role) {
    auto *b = new QPushButton(text);
    b->setObjectName(role);
    b->setAutoDefault(false);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QLabel *label(QString text, QString role) {
    auto *l = new QLabel;
    l->setTextFormat(Qt::PlainText);
    l->setText(text);
    l->setObjectName(role);
    return l;
}

QVBoxLayout *page(QDialog &dialog, QString title, int width, int height) {
    dialog.setWindowTitle(title);
    dialog.resize(width, height);
    dialog.setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24,22,24,22);
    layout->setSpacing(14);
    layout->addWidget(label(title, "title"));
    return layout;
}

QTableWidget *table(QStringList headers) {
    auto *t = new QTableWidget(0, headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(43);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setMinimumSectionSize(48);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setShowGrid(false);
    return t;
}

void fillRow(QTableWidget *grid, int row, const QStringList &values) {
    for (int col = 0; col < values.size(); ++col) {
        auto *item = new QTableWidgetItem(values[col]);
        item->setToolTip(values[col]);
        grid->setItem(row, col, item);
    }
}

void showError(QWidget *parent, const exception &error) {
    QMessageBox msg(QMessageBox::Warning, "Проверка данных", "", QMessageBox::NoButton, parent);
    msg.setTextFormat(Qt::PlainText);
    msg.setText(QString::fromUtf8(error.what()));
    msg.addButton("Понятно", QMessageBox::AcceptRole);
    msg.exec();
}

bool confirm(QWidget *parent, QString question) {
    QMessageBox msg(QMessageBox::Question, "Подтверждение", "", QMessageBox::NoButton, parent);
    msg.setTextFormat(Qt::PlainText);
    msg.setText(question);
    auto *yes = msg.addButton("Подтвердить", QMessageBox::AcceptRole);
    msg.addButton("Отмена", QMessageBox::RejectRole);
    msg.exec();
    return msg.clickedButton() == yes;
}
