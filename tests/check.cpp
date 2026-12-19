#include "interface/ui.h"
#include <cassert>
#include <iostream>
using namespace std;

static void expectError(function<void()> operation) {
    try { operation(); }
    catch (const runtime_error &) { return; }
    throw runtime_error("Ожидался отказ операции");
}

static QPushButton *findButton(QWidget *window, QString text) {
    for (auto *b : window->findChildren<QPushButton*>())
        if (b->text() == text) return b;
    throw runtime_error("Не найдена кнопка");
}

int main(int argc, char **argv) {
    QApplication app(argc,argv);
    applyStyle();
    QTemporaryDir folder;
    assert(folder.isValid() && QDir::setCurrent(folder.path()));
    Database db;
    db.initialize();
    assert(db.readAll().empty());
    db.exportActive();
    assert(db.readActive().empty());
    saveAccount("Оператор","пароль-пример");
    assert(checkAccount("Оператор","пароль-пример"));
    assert(!checkAccount("Оператор","ошибка"));
    Record r;
    expectError([&] { db.add(r); });
    for (QString name : {"Бета", "Альфа", "Три", "Четыре"}) {
        r.name = name;
        db.add(r);
    }
    QString old = db.backup();
    assert(db.verifyBackup(old)==4);
    db.remove(4);
    db.remove(3);
    r.name = "Пять";
    db.add(r);
    assert(db.find(5).name == "Пять");
    db.changeState(5,State::Quarantine);
    db.exportActive();
    assert(db.readActive().size() == 2);
    db.changeState(5,State::Removed);
    expectError([&] { db.changeState(5,State::Active); });
    assert(summarize(db.readAll()).byState[2] == 1);
    db.restore(old);
    assert(db.readAll().size() == 4);
    db.add(r);
    assert(db.find(6).name == "Пять");
    QFile corrupted(old);
    assert(corrupted.open(QIODevice::Append));
    corrupted.write("!");
    corrupted.close();
    expectError([&] { db.verifyBackup(old); });
    expectError([&] { db.restore(old); });
    assert(db.readAll().size() == 5);
    db.changeState(1,State::Quarantine);
    db.clearQuarantine();
    assert(db.readAll().size() == 4);
    auto filtered = selectRecords(db.readAll(),"альф",-1,0,SortField::Name,true);
    assert(filtered.size()==1 && filtered[0].key==2);
    QTimer::singleShot(0, [&] {
        auto *window = QApplication::activeModalWidget();
        auto *grid = window->findChild<QTableWidget*>();
        auto *search = window->findChild<QLineEdit*>();
        search->setText("Пять");
        assert(grid->rowCount()==1 && grid->item(0,0)->text()=="1");
        grid->selectRow(0);
        auto *move = findButton(window,"В карантин");
        assert(move->isEnabled());
        QTimer::singleShot(0, [] {
            findButton(QApplication::activeModalWidget(),"Отмена")->click();
        });
        move->click();
        assert(db.find(6).state==State::Active);
        QTimer::singleShot(0, [] {
            findButton(QApplication::activeModalWidget(),"Подтвердить")->click();
        });
        move->click();
        assert(db.find(6).state==State::Quarantine && db.find(2).state==State::Active);
        window->close();
    });
    showRecords(nullptr,db,View::Journal);
    Database reopened;
    reopened.initialize();
    assert(reopened.find(6).state==State::Quarantine);
    assert(reopened.readAll().size()==4);
    writeCsv("list.csv",filtered,false);
    QFile list("list.csv");
    assert(list.open(QIODevice::ReadOnly));
    QByteArray table = list.readAll();
    assert(table.count('\n')==2 && table.contains("1;\"Альфа\";"));
    writeCsv("summary.csv",reopened.readAll(),true);
    QFile summary("summary.csv");
    assert(summary.open(QIODevice::ReadOnly) && summary.readAll().contains("Всего;4\n"));
    assert(QFile::rename("events.log","saved.log"));
    assert(QDir().mkdir("events.log"));
    bool warning = false;
    reopened.onLogError = [&] { warning = true; };
    assert(!reopened.log("Проверка") && warning);
    cout << "Проверки базы, учётной записи, резервных копий и выбора строки пройдены.\n";
}
