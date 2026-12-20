#include "ui.h"
using namespace std;

bool login(Database &db, QString &user, bool settings) {
    QDialog dialog;
    bool first = !accountExists();
    bool create = first;
    auto *layout = page(dialog, settings ? "Смена пароля" : "Менеджер карантина", 445, 360);
    QString prompt = first ? "Создайте учётную запись" : "Вход в систему";
    auto *heading = label(settings ? "Введите текущий и новый пароли" : prompt, "muted");
    layout->addWidget(heading);
    QLineEdit name(user), password, repeat, old;
    name.setPlaceholderText("Имя пользователя");
    name.setReadOnly(settings);
    name.setMaxLength(40);
    password.setPlaceholderText(first || settings ? "Пароль от 8 символов" : "Пароль");
    repeat.setPlaceholderText("Повторите пароль");
    old.setPlaceholderText("Текущий пароль");
    layout->addWidget(&name);
    if (settings) layout->addWidget(&old);
    layout->addWidget(&password);
    layout->addWidget(&repeat);
    repeat.setVisible(first || settings);
    QCheckBox show("Показать пароль");
    for (auto *edit : {&password, &repeat, &old}) {
        edit->setEchoMode(QLineEdit::Password);
        QObject::connect(&show, &QCheckBox::toggled, edit, [edit](bool visible) {
            edit->setEchoMode(visible ? QLineEdit::Normal : QLineEdit::Password);
        });
    }
    layout->addWidget(&show);
    auto *error = label("", "warning");
    error->setWordWrap(true);
    layout->addWidget(error);
    auto *ok = button(settings ? "Сохранить" : first ? "Создать и войти" : "Войти", "primary");
    layout->addWidget(ok);
    if (!first && !settings) {
        auto *toggle = button("Создать учётную запись");
        layout->addWidget(toggle);
        QObject::connect(toggle, &QPushButton::clicked, &dialog, [&, toggle] {
            create = !create;
            heading->setText(create ? "Новая учётная запись" : "Вход в систему");
            toggle->setText(create ? "Уже есть учётная запись" : "Создать учётную запись");
            ok->setText(create ? "Создать и войти" : "Войти");
            password.setPlaceholderText(create ? "Пароль от 8 символов" : "Пароль");
            repeat.setVisible(create);
            password.clear();
            repeat.clear();
            show.setChecked(false);
            error->clear();
        });
    }
    auto *cancel = button(settings ? "Отмена" : "Выход");
    layout->addWidget(cancel);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    int attempts = 0;
    QObject::connect(ok, &QPushButton::clicked, &dialog, [&] {
        try {
            QString entered = name.text().trimmed();
            require(!entered.isEmpty() && !password.text().isEmpty(), "Заполните имя и пароль.");
            if (create || settings)
                require(password.text() == repeat.text(), "Пароли не совпадают.");
            bool accepted = settings ? checkAccount(entered, old.text())
                                     : openProfile(entered, password.text(), create);
            if (!accepted) {
                if (settings) db.log("Неудачная попытка смены пароля");
                error->setText("Проверьте имя пользователя и пароль.");
                if (++attempts >= 3) {
                    ok->setEnabled(false);
                    error->setText("Повторите попытку через 15 секунд.");
                    QTimer::singleShot(15000, &dialog, [&] {
                        ok->setEnabled(true);
                        attempts = 0;
                        error->clear();
                    });
                }
                return;
            }
            if (settings) saveAccount(entered, password.text());
            user = entered;
            db.log(settings ? "Смена пароля" : "Вход в систему", user);
            dialog.accept();
        } catch (const exception &e) {
            error->setText(QString::fromUtf8(e.what()));
        }
    });
    return dialog.exec() == QDialog::Accepted;
}
