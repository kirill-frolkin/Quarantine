#include "ui.h"
using namespace std;

void showRecords(QWidget *parent, Database &db, View view) {
    QDialog window(parent);
    bool journal = view == View::Journal;
    bool quarantine = view == View::Quarantine;
    bool trash = view == View::Trash;
    bool snapshot = view == View::Selection;
    QString title = trash ? "Корзина" : journal ? "Журнал угроз" : quarantine ? "Карантин" : "Список активных угроз";
    auto *layout = page(window, title, 1030, 615);
    if (snapshot)
        layout->addWidget(label("Сохранённая выборка. Для обновления сформируйте список заново.", "muted"));
    auto *filters = new QHBoxLayout;
    QLineEdit search;
    search.setPlaceholderText("Поиск по имени файла");
    search.setClearButtonEnabled(true);
    QComboBox type, state, sort, order;
    type.addItem("Все типы");
    type.addItems(types);
    state.addItem("Все состояния");
    state.addItems(states);
    sort.addItems({"Имя файла", "Тип угрозы", "Опасность", "Дата", "Состояние"});
    order.addItems({"По возрастанию", "По убыванию"});
    auto *reset = button("Сбросить");
    filters->addWidget(&search, 1);
    filters->addWidget(&type);
    if (journal) filters->addWidget(&state);
    filters->addWidget(&sort);
    filters->addWidget(&order);
    filters->addWidget(reset);
    layout->addLayout(filters);
    QStringList headers = {"№", "Имя файла", "Тип угрозы", "Опасность", "Обнаружение", "Состояние"};
    if (quarantine) headers << "В карантине с" << "Дней";
    auto *grid = table(headers);
    grid->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    layout->addWidget(grid, 1);
    auto *status = label("", "muted");
    layout->addWidget(status);
    auto *actions = new QHBoxLayout;
    layout->addLayout(actions);
    auto *add = button("Проверить файл", "primary");
    auto *details = button("Подробнее");
    auto *edit = button("Примечание");
    auto *remove = button("Удалить", "danger");
    auto *move = button("В карантин");
    auto *active = button("Восстановить");
    auto *resolve = button("В корзину", "danger");
    auto *close = button("Закрыть");
    auto *bin = button("Корзина");
    bin->setVisible(quarantine);
    for (auto *b : {add, details, edit, move, remove, active, resolve, bin})
        actions->addWidget(b);
    actions->addStretch();
    actions->addWidget(close);
    for (auto *b : {add, edit, move, remove}) b->setVisible(journal);
    for (auto *b : {active, resolve}) b->setVisible(quarantine);
    active->setVisible(quarantine || trash);
    vector<Record> all, visible;
    auto updateButtons = [&] {
        int row = grid->currentRow();
        bool selected = row >= 0 && row < int(visible.size());
        for (auto *b : {details, edit, remove, active, resolve}) b->setEnabled(selected);
        move->setEnabled(selected && visible[row].state == State::Active);
        bool legacy = selected && visible[row].digest.isEmpty();
        remove->setVisible(journal && legacy);
        active->setText(legacy ? "Вернуть в активные" : "Восстановить");
        resolve->setText(legacy ? "Отметить устранённой" : "В корзину");
    };
    auto display = [&] {
        int filter = trash ? int(State::Trash) : quarantine ? int(State::Quarantine) : state.currentIndex() - 1;
        visible = selectRecords(all, search.text(), type.currentIndex()-1, filter,
                                SortField(sort.currentIndex()), order.currentIndex() == 0);
        QSignalBlocker block(grid);
        grid->setCurrentCell(-1,-1);
        grid->setRowCount(int(visible.size()));
        for (int i = 0; i < int(visible.size()); ++i) {
            const Record &r = visible[i];
            QStringList row = {QString::number(i+1), r.name, types[r.type], risks[r.risk],
                               r.detected.toString("dd.MM.yyyy"), states[int(r.state)]};
            if (quarantine) row << r.changed.toString("dd.MM.yyyy")
                                << QString::number(r.changed.daysTo(QDate::currentDate()));
            fillRow(grid, i, row);
            static const QColor colors[] = {"#be3040","#a45106","#087354","#506682"};
            grid->item(i,5)->setForeground(colors[int(r.state)]);
        }
        status->setText(visible.empty() ? "Нет объектов для отображения" :
                        QString("Показано объектов: %1").arg(visible.size()));
        updateButtons();
    };
    auto reload = [&] {
        all = snapshot ? db.readActive() : db.readAll();
        display();
    };
    reload();
    QObject::connect(grid, &QTableWidget::itemSelectionChanged, &window, updateButtons);
    QObject::connect(&search, &QLineEdit::textChanged, &window, display);
    for (auto *combo : {&type, &state, &sort, &order})
        QObject::connect(combo, &QComboBox::currentTextChanged, &window, display);
    QObject::connect(reset, &QPushButton::clicked, &window, [&] {
        search.clear();
        for (auto *combo : {&type, &state, &sort, &order}) combo->setCurrentIndex(0);
    });
    QObject::connect(close, &QPushButton::clicked, &window, &QDialog::accept);
    QObject::connect(grid, &QTableWidget::cellDoubleClicked, details, &QPushButton::click);
    auto action = [&](QPushButton *b, function<void()> task) {
        QObject::connect(b, &QPushButton::clicked, &window, [&, task] {
            try { task(); } catch (const exception &e) { showError(&window,e); }
        });
    };
    auto selected = [&] { return visible.at(grid->currentRow()); };
    action(bin, [&] { showRecords(&window, db, View::Trash); reload(); });
    action(details, [&] { showDetails(&window, selected()); });
    action(add, [&] {
        if (editRecord(&window,db)) {
            reset->click();
            reload();
            status->setText("Проверка завершена");
        }
    });
    action(edit, [&] { if (editRecord(&window,db,selected())) reload(); });
    action(remove, [&] {
        auto r = selected();
        if (confirm(&window, "Удалить запись о файле «" + r.name + "»?")) {
            db.remove(r.key);
            reload();
            status->setText("Запись удалена");
        }
    });
    auto transition = [&](State next) {
        auto r = selected();
        QString question = "Изменить состояние старой записи без файла?";
        if (!r.digest.isEmpty()) {
            switch (next) {
                case State::Quarantine: question = "Переместить файл в карантин?"; break;
                case State::Active: question = "Вернуть файл без права запуска в исходную папку?"; break;
                case State::Trash: question = "Переместить в корзину программы? Файл можно будет восстановить."; break;
                case State::Removed: return;
            }
        }
        if (confirm(&window, r.name + "\n" + question)) {
            db.changeState(r.key, next);
            reload();
            status->setText("Состояние изменено");
        }
    };
    action(move, [&] { transition(State::Quarantine); });
    action(active, [&] { transition(State::Active); });
    action(resolve, [&] { transition(selected().digest.isEmpty() ? State::Removed : State::Trash); });
    if (journal) {
        auto *bottom = new QHBoxLayout;
        layout->addLayout(bottom);
        auto *create = button("Сформировать список активных угроз");
        auto *open = button("Открыть сохранённый список");
        bottom->addWidget(create);
        bottom->addWidget(open);
        bottom->addStretch();
        action(create, [&] {
            if (QFile::exists("active.bin") && !confirm(&window, "Заменить сохранённый список?")) return;
            db.exportActive();
            showRecords(&window, db, View::Selection);
        });
        action(open, [&] { showRecords(&window, db, View::Selection); });
    }
    window.exec();
}
