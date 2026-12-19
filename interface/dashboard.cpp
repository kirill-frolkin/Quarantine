#include "icons.h"
#include "ui.h"
using namespace std;

static QPushButton *section(QString title, QString description, Symbol icon) {
    auto *b = button("");
    b->setAccessibleName(title);
    b->setStyleSheet("QPushButton {min-height:88px;padding:0;border-radius:12px;border-color:#dbe4ef;}"
                     "QPushButton:hover {background:#e8f1ff;border-color:#9bbcea;}");
    auto *row = new QHBoxLayout(b);
    row->setContentsMargins(17,12,17,12);
    row->setSpacing(14);
    auto *image = new QLabel;
    image->setPixmap(sectionIcon(icon).pixmap(44,44));
    auto *heading = label(title,"subtitle");
    auto *info = label(description,"muted");
    for (auto *item : {image, heading, info})
        item->setAttribute(Qt::WA_TransparentForMouseEvents);
    row->addWidget(image);
    auto *column = new QVBoxLayout;
    column->setSpacing(4);
    column->addStretch();
    column->addWidget(heading);
    column->addWidget(info);
    column->addStretch();
    row->addLayout(column,1);
    return b;
}

bool dashboard(Database &db, QString user) {
    QDialog home;
    auto *layout = page(home, "Менеджер карантина", 915, 615);
    auto *toolbar = new QHBoxLayout;
    toolbar->addWidget(label("Пользователь: " + user, "muted"));
    toolbar->addStretch();
    auto *settings = button("Сменить пароль");
    auto *help = button("Справка");
    auto *quit = button("Выйти");
    for (auto *b : {settings, help, quit}) toolbar->addWidget(b);
    layout->addLayout(toolbar);
    settings->setVisible(accountExists());
    auto *counters = new QHBoxLayout;
    QStringList titles = {"Всего объектов","Активные","В карантине","Устранённые","В корзине"};
    QStringList colors = {"#225ac3","#c32e43","#b46004","#06795d","#506682"};
    vector<QLabel*> values;
    for (int i = 0; i < titles.size(); ++i) {
        auto *card = new QFrame;
        card->setObjectName("card");
        auto *column = new QVBoxLayout(card);
        column->setContentsMargins(18,13,16,14);
        column->addWidget(label(titles[i],"muted"));
        auto *number = label("0");
        number->setStyleSheet("font-size:30px;font-weight:bold;color:" + colors[i]);
        column->addWidget(number);
        values.push_back(number);
        counters->addWidget(card);
    }
    layout->addLayout(counters);
    auto *menu = new QGridLayout;
    menu->setSpacing(12);
    layout->addLayout(menu);
    auto *journal = section("Журнал угроз","Поиск и редактирование записей",Symbol::List);
    auto *quarantine = section("Карантин","Восстановление и корзина",Symbol::Lock);
    auto *statistics = section("Статистика","Сводка по типам и состояниям",Symbol::Chart);
    auto *backups = section("Резервные копии","Сохранение и восстановление",Symbol::Backup);
    auto *history = section("Журнал действий","История изменений и входов",Symbol::History);
    auto *add = section("Проверить файл","Сравнение с учебными образцами",Symbol::Add);
    menu->addWidget(journal,0,0);
    menu->addWidget(quarantine,0,1);
    menu->addWidget(statistics,1,0);
    menu->addWidget(backups,1,1);
    menu->addWidget(history,2,0);
    menu->addWidget(add,2,1);
    auto *notice = label("", "muted");
    layout->addWidget(notice);
    auto refresh = [&] {
        try {
            Summary summary = summarize(db.readAll());
            values[0]->setText(QString::number(summary.total));
            for (int i = 0; i < int(summary.byState.size()); ++i)
                values[i+1]->setText(QString::number(summary.byState[i]));
            notice->setText(summary.total ? "Сведения обновлены в " + QTime::currentTime().toString("HH:mm")
                            : "В журнале пока нет записей. Нажмите «Проверить файл».");
        } catch (const exception &e) { notice->setText(QString::fromUtf8(e.what())); }
    };
    auto open = [&](QPushButton *b, function<void()> task) {
        QObject::connect(b,&QPushButton::clicked,&home,[&,task] {
            try { task(); } catch (const exception &e) { showError(&home,e); }
            refresh();
        });
    };
    open(journal, [&] { showRecords(&home,db,View::Journal); });
    open(quarantine, [&] { showRecords(&home,db,View::Quarantine); });
    open(add, [&] { editRecord(&home,db); });
    open(backups, [&] { showBackups(&home,db); });
    open(history, [&] { showHistory(&home); });
    open(statistics, [&] { showStatistics(&home,db.readAll()); });
    open(settings, [&] { login(db,user,true); });
    open(help, [&] {
        QMessageBox info(&home);
        info.setWindowTitle("Справка");
        info.setText("Выберите «Проверить файл». Программа сравнит SHA-256 с учебным справочником. "
                     "В карантин можно переместить и файл без совпадений.\n\n"
                     "Из корзины можно вернуть файл. Откройте «Карантин», затем «Корзина».\n\n"
                     "При восстановлении файл возвращается без права запуска. Для старых записей без файлов меняется только статус.\n\n"
                     "Резервная копия содержит только журнал. При изменении состава карантина восстановление копии блокируется.");
        info.addButton("Закрыть",QMessageBox::AcceptRole);
        info.exec();
    });
    QObject::connect(quit,&QPushButton::clicked,&home,&QDialog::accept);
    refresh();
    return home.exec() == QDialog::Accepted;
}
