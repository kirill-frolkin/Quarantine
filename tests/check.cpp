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

static void checkSorting() {
    vector<Record> rows(3);
    for (int i = 0; i < 3; ++i) {
        rows[i].key = i + 1;
        rows[i].name = QString::number(3 - i);
        rows[i].risk = 2 - i;
        rows[i].state = State(2 - i);
        rows[i].detected = QDate(2026, 11, 3 - i);
    }
    // Троян, Майнер, Червь.
    rows[0].type = 0;
    rows[1].type = 1;
    rows[2].type = 3;
    for (auto field : {SortField::Name, SortField::Risk, SortField::Date, SortField::Status}) {
        auto up = selectRecords(rows, "", -1, -1, field, true);
        auto down = selectRecords(up, "", -1, -1, field, false);
        assert(up.size() == 3 && up[0].key == 3 && up[1].key == 2 && up[2].key == 1);
        assert(down.size() == 3 && down[0].key == 1 && down[1].key == 2 && down[2].key == 3);
    }
    auto byType = selectRecords(rows, "", -1, -1, SortField::Type, true);
    assert(byType[0].key == 2 && byType[1].key == 1 && byType[2].key == 3);
    auto reverseType = selectRecords(rows, "", -1, -1, SortField::Type, false);
    assert(reverseType[0].key == 3 && reverseType[1].key == 1 && reverseType[2].key == 2);
    rows[1].risk = rows[0].risk;
    auto equal = selectRecords(rows, "", -1, -1, SortField::Risk, true);
    assert(equal[1].key == 1 && equal[2].key == 2);
    assert(selectRecords(rows, "нет", -1, -1, SortField::Name, true).empty());
    assert(selectRecords(rows, "", 1, -1, SortField::Name, true).size() == 1);
}

int main(int argc, char **argv) {
    QApplication app(argc,argv);
    applyStyle();
    checkSorting();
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
    assert(QFile::rename("events.log","saved.log"));
    assert(QDir().mkdir("events.log"));
    bool warning = false;
    reopened.onLogError = [&] { warning = true; };
    assert(!reopened.log("Проверка") && warning);
    cout << "Проверки базы, учётной записи, резервных копий и выбора строки пройдены.\n";
}
