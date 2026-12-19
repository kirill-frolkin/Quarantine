#include "ui.h"
#include "processing/scanner.h"
using namespace std;

static void card(QWidget *parent, Record r, Database *db = nullptr) {
    QDialog dialog(parent);
    bool checking = db != nullptr;
    auto *layout = page(dialog, checking ? "Результат проверки" : "Сведения об объекте", 610, 455);
    layout->addWidget(label(verdict(r), "subtitle"));
    auto *form = new QFormLayout;
    auto field = [&](QString title, QString value) {
        auto *text = label(value.isEmpty() ? "—" : value);
        text->setWordWrap(true);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        form->addRow(label(title,"muted"), text);
    };
    field("Имя файла", r.name);
    if (!r.digest.isEmpty()) {
        field("Размер", QLocale().formattedDataSize(r.size));
        QString hash = r.digest.toHex();
        field("SHA-256", hash.left(32) + "\n" + hash.mid(32));
    }
    field("Тип", types[r.type]);
    field("Риск", risks[r.risk]);
    field("Дата", r.detected.toString("dd.MM.yyyy"));
    if (!checking) {
        field("Состояние", states[int(r.state)]);
        field("Дата состояния", r.changed.toString("dd.MM.yyyy"));
        field("Примечание", r.note);
    }
    layout->addLayout(form);
    layout->addStretch();
    auto *actions = new QHBoxLayout;
    layout->addLayout(actions);
    if (checking) {
        if (qEnvironmentVariableIsSet("QUARANTINE_DEMO"))
            layout->insertWidget(1, label("Демонстрация. Все операции выполняются с временной копией.", "subtitle"));
        layout->insertWidget(1, label("Проверены только учебные образцы. Безопасность файла не гарантируется.", "muted"));
        auto *move = button("В карантин", "primary");
        actions->addWidget(move);
        QObject::connect(move, &QPushButton::clicked, &dialog, [&] {
            QString question = qEnvironmentVariableIsSet("QUARANTINE_DEMO")
                ? "Переместить временную копию в карантин?"
                : "Переместить «" + r.name + "» из исходной папки в карантин?";
            if (!confirm(&dialog, question)) return;
            try {
                db->registerFile(r, true);
                dialog.accept();
            } catch (const exception &e) { showError(&dialog, e); }
        });
        if (r.type != types.indexOf("Не определён")) {
            auto *save = button("В журнал");
            actions->addWidget(save);
            QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
                try {
                    db->registerFile(r, false);
                    dialog.accept();
                } catch (const exception &e) { showError(&dialog, e); }
            });
        }
    }
    actions->addStretch();
    auto *close = button("Закрыть");
    actions->addWidget(close);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
    dialog.exec();
}

void showDetails(QWidget *parent, const Record &r) {
    card(parent, r);
}

bool editRecord(QWidget *parent, Database &db, Record r) {
    if (r.key == 0) {
        QString folder = qEnvironmentVariableIsSet("TRAINING_ONLY") ? QDir("inbox").absolutePath() : QDir::homePath();
        QString path = QFileDialog::getOpenFileName(parent, "Выберите файл", folder, {},
                                                   nullptr, QFileDialog::DontResolveSymlinks);
        if (path.isEmpty()) return false;
        if (qEnvironmentVariableIsSet("QUARANTINE_DEMO")) path = demoCopy(path);
        r = scanFile(path);
        db.log(verdict(r), r.name);
        card(parent, r, &db);
        return true;
    }
    QDialog dialog(parent);
    auto *layout = page(dialog, "Примечание", 480, 250);
    layout->addWidget(label(r.name));
    QPlainTextEdit note(r.note);
    layout->addWidget(&note);
    auto *save = button("Сохранить", "primary");
    layout->addWidget(save);
    QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
        try {
            r.note = note.toPlainText().trimmed();
            db.edit(r);
            dialog.accept();
        } catch (const exception &e) { showError(&dialog, e); }
    });
    return dialog.exec() == QDialog::Accepted;
}
