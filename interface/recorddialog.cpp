#include "ui.h"
using namespace std;

bool editRecord(QWidget *parent, Database &db, Record record) {
    QDialog dialog(parent);
    bool adding = record.key == 0;
    auto *layout = page(dialog, adding ? "Добавление объекта" : "Изменение объекта", 560, 470);
    auto *form = new QFormLayout;
    form->setVerticalSpacing(12);
    QLineEdit name(record.name), path(record.path);
    name.setPlaceholderText("Например, установщик.exe");
    path.setPlaceholderText("Каталог на компьютере");
    QComboBox type, risk;
    type.addItems(types);
    type.setCurrentIndex(record.type);
    risk.addItems(risks);
    risk.setCurrentIndex(record.risk);
    QDateEdit detected(record.detected);
    detected.setCalendarPopup(true);
    detected.setDisplayFormat("dd.MM.yyyy");
    detected.setMaximumDate(record.changed);
    QPlainTextEdit note(record.note);
    note.setMaximumHeight(95);
    note.setPlaceholderText("До 500 символов");
    form->addRow("Имя файла", &name);
    form->addRow("Путь к файлу", &path);
    form->addRow("Тип угрозы", &type);
    form->addRow("Уровень опасности", &risk);
    form->addRow("Дата обнаружения", &detected);
    form->addRow("Примечание", &note);
    layout->addLayout(form);
    auto *actions = new QHBoxLayout;
    auto *cancel = button("Отмена");
    auto *save = button("Сохранить", "primary");
    actions->addStretch();
    actions->addWidget(cancel);
    actions->addWidget(save);
    layout->addLayout(actions);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
        try {
            record.name = name.text().trimmed();
            record.path = path.text().trimmed();
            record.type = type.currentIndex();
            record.risk = risk.currentIndex();
            record.detected = detected.date();
            record.note = note.toPlainText().trimmed();
            validate(record);
            if (adding) db.add(record);
            else if (confirm(&dialog, "Сохранить изменения объекта «" + record.name + "»?"))
                db.edit(record);
            else return;
            dialog.accept();
        } catch (const exception &e) {
            showError(&dialog, e);
        }
    });
    return dialog.exec() == QDialog::Accepted;
}

void showDetails(QWidget *parent, const Record &r) {
    QDialog dialog(parent);
    auto *layout = page(dialog, "Сведения об объекте", 540, 430);
    auto *form = new QFormLayout;
    auto field = [&](QString title, QString value) {
        auto *text = label(value.isEmpty() ? "—" : value);
        text->setWordWrap(true);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        form->addRow(label(title,"muted"), text);
    };
    field("Имя файла", r.name);
    field("Путь", r.path);
    field("Тип угрозы", types[r.type]);
    field("Опасность", risks[r.risk]);
    field("Обнаружение", r.detected.toString("dd.MM.yyyy"));
    field("Состояние", states[int(r.state)]);
    field("Дата состояния", r.changed.toString("dd.MM.yyyy"));
    if (r.state == State::Quarantine)
        field("Дней в карантине", QString::number(r.changed.daysTo(QDate::currentDate())));
    field("Примечание", r.note);
    layout->addLayout(form);
    auto *close = button("Закрыть");
    layout->addWidget(close);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}
