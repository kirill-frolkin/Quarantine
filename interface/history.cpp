#include "ui.h"
using namespace std;

void showBackups(QWidget *parent, Database &db) {
    QDialog dialog(parent);
    auto *layout = page(dialog, "Резервные копии", 670, 470);
    auto *last = label("", "muted");
    layout->addWidget(last);
    auto *grid = table({"Дата создания","Время","Объектов"});
    grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(grid);
    auto *make = button("Создать копию", "primary");
    auto *restore = button("Восстановить");
    auto *close = button("Закрыть");
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(make);
    buttons->addWidget(restore);
    buttons->addStretch();
    buttons->addWidget(close);
    layout->addLayout(buttons);
    vector<Backup> copies;
    auto refresh = [&] {
        copies = db.copies();
        last->setText(copies.empty() ? "Копий журнала пока нет" :
            "Последняя копия: " + copies.front().created.toString("dd.MM.yyyy в HH:mm:ss"));
        grid->setRowCount(0);
        for (const auto &copy : copies) {
            int i = grid->rowCount();
            grid->insertRow(i);
            fillRow(grid,i,{copy.created.toString("dd.MM.yyyy"),copy.created.toString("HH:mm:ss"),
                            QString::number(copy.count)});
        }
        restore->setEnabled(false);
    };
    QObject::connect(grid, &QTableWidget::itemSelectionChanged, &dialog, [&] {
        restore->setEnabled(grid->currentRow() >= 0);
    });
    QObject::connect(make, &QPushButton::clicked, &dialog, [&] {
        try {
            db.backup();
            refresh();
        } catch (const exception &e) { showError(&dialog,e); }
    });
    QObject::connect(restore, &QPushButton::clicked, &dialog, [&] {

        try {
            Backup copy = copies.at(grid->currentRow());
            int count = db.verifyBackup(copy.file);
            QString question = QString("Копия от %1 проверена. Объектов: %2.\n"
                "Восстановить журнал? Текущие записи будут сохранены в отдельной копии.")
                .arg(copy.created.toString("dd.MM.yyyy HH:mm:ss")).arg(count);
            if (!confirm(&dialog, question)) return;
            db.restore(copy.file);
            refresh();
            last->setText("Журнал восстановлен.");
            if (confirm(&dialog, "Журнал восстановлен. Сформировать список активных угроз заново?")) {
                db.exportActive();
                last->setText("Журнал восстановлен, список активных угроз обновлён.");
            }
        } catch (const exception &e) { showError(&dialog,e); }
    });
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
    refresh();
    dialog.exec();
}

void showHistory(QWidget *parent) {
    QDialog dialog(parent);
    auto *layout = page(dialog, "Журнал действий", 840, 550);
    auto *filters = new QHBoxLayout;
    QLineEdit search;
    search.setPlaceholderText("Поиск по объекту");
    search.setClearButtonEnabled(true);
    QComboBox action;
    action.addItem("Все действия");
    QDateEdit start, end;
    for (auto *date : {&start, &end}) {
        date->setCalendarPopup(true);
        date->setDisplayFormat("dd.MM.yyyy");
    }
    auto *reset = button("Сбросить");
    filters->addWidget(&search,1);
    filters->addWidget(&action);
    filters->addWidget(label("с"));
    filters->addWidget(&start);
    filters->addWidget(label("по"));
    filters->addWidget(&end);
    filters->addWidget(reset);
    layout->addLayout(filters);
    auto *grid = table({"Дата и время","Действие","Объект"});
    grid->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch);
    layout->addWidget(grid);
    QFile file("events.log");
    require(file.open(QIODevice::ReadOnly), "Журнал действий недоступен.");
    QStringList lines = QString::fromUtf8(file.readAll()).split('\n',Qt::SkipEmptyParts);
    reverse(lines.begin(),lines.end());
    QDate earliest = QDate::currentDate();
    QDate latest = earliest;
    for (const auto &line : lines) {
        auto parts = line.split('\t');
        if (parts.size() != 3) continue;
        int i = grid->rowCount();
        grid->insertRow(i);
        fillRow(grid,i,parts);
        if (action.findText(parts[1]) < 0) action.addItem(parts[1]);
        auto date = QDate::fromString(parts[0].left(10),"dd.MM.yyyy");
        earliest = min(earliest,date);
        latest = max(latest,date);
    }
    auto *status = label("", "muted");
    layout->addWidget(status);
    auto filter = [&] {
        int count = 0;
        for (int i = 0; i < grid->rowCount(); ++i) {
            QDate day = QDate::fromString(grid->item(i,0)->text().left(10),"dd.MM.yyyy");
            bool matches = day >= start.date() && day <= end.date() &&
                (!action.currentIndex() || grid->item(i,1)->text() == action.currentText()) &&
                grid->item(i,2)->text().contains(search.text().trimmed(),Qt::CaseInsensitive);
            grid->setRowHidden(i,!matches);
            if (matches) ++count;
        }
        status->setText(start.date() > end.date() ? "Дата начала позже даты окончания" :
                        QString("Найдено событий: %1").arg(count));
    };
    QObject::connect(&search,&QLineEdit::textChanged,&dialog,filter);
    QObject::connect(&action,&QComboBox::currentTextChanged,&dialog,filter);
    QObject::connect(&start,&QDateEdit::dateChanged,&dialog,filter);
    QObject::connect(&end,&QDateEdit::dateChanged,&dialog,filter);
    QObject::connect(reset,&QPushButton::clicked,&dialog,[&] {
        search.clear();
        action.setCurrentIndex(0);
        start.setDate(earliest);
        end.setDate(latest);
        filter();
    });
    reset->click();
    auto *close = button("Закрыть");
    layout->addWidget(close);
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
    dialog.exec();
}
