#include "processing/scanner.h"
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

static void checkSamples() {
    QTemporaryDir folder;
    assert(folder.isValid());
    const QStringList expected = {"Троян", "Майнер", "Не определён", "Шифровальщик",
                                  "Червь", "Шпионское ПО", "Троян", "Не определён"};
    assert(sampleNames.size() == expected.size());
    for (int i = 0; i < sampleNames.size(); ++i) {
        QFile file(folder.filePath(sampleNames[i]));
        QByteArray text = sampleText(Sample(i));
        assert(file.open(QIODevice::WriteOnly) && file.write(text) == text.size());
        file.close();
        assert(types[scanFile(file.fileName()).type] == expected[i]);
    }
}

static void checkQuarantine() {
    QTemporaryDir directory;
    QString initial = QDir::currentPath();
    assert(directory.isValid() && QDir::setCurrent(directory.path()));
    Database db;
    db.initialize();
    assert(QDir().mkdir("inbox"));
    QString path = "inbox/example.txt";
    auto write = [](QString name, QByteArray bytes) {
        QFile file(name);
        assert(file.open(QIODevice::WriteOnly));
        assert(file.write(bytes) == bytes.size());
    };
    QByteArray bytes = sampleText(Sample::Trojan);
    write(path, bytes);
    Record r = scanFile(path);
    assert(r.type == 0 && r.risk == 2 && r.size == bytes.size());
    assert(QFile::copy(path, "inbox/other.txt"));
    assert(scanFile("inbox/other.txt").digest == r.digest);
    expectError([&] { scanFile("objects.bin"); });
    db.registerFile(r, false);
    db.registerFile(r, false);
    assert(db.readAll().size() == 1);
    QString before = db.backup();
    write(path, "changed");
    expectError([&] { db.changeState(1, State::Quarantine); });
    assert(QFile::exists(path));
    write(path, bytes);
    db.registerFile(r, true);
    QString vault = storedPath(db.find(1));
    assert(!QFile::exists(path) && QFile::exists(vault));
    assert(!QFileInfo(vault).isExecutable());
    expectError([&] { db.remove(1); });
    expectError([&] { db.clearQuarantine(); });
    expectError([&] { db.restore(before); });
    QString after = db.backup();
    db.restore(after);
    write(vault, "changed");
    expectError([&] { db.changeState(1, State::Active); });
    expectError([&] { db.restore(after); });
    write(vault, bytes);
    write(path, "other");
    expectError([&] { db.changeState(1, State::Active); });
    assert(scanFile(path).digest != r.digest && QFile::exists(vault));
    assert(QFile::remove(path));
    db.changeState(1, State::Active);
    checkFile(r, path);
    assert(!QFile::exists(vault));
    db.changeState(1, State::Quarantine);
    expectError([&] { db.changeState(1, State::Removed); });
    QString trash = "trash/1.bin";
    write(trash, "occupied");
    expectError([&] { db.changeState(1, State::Trash); });
    checkFile(r, vault);
    assert(QFile::remove(trash));
    db.changeState(1, State::Trash);
    assert(!QFile::exists(vault) && QFile::exists(trash));
    checkFile(r, trash);
    // Имитируем корзину старой версии.
    assert(QFile::rename(trash, vault));
    Database reopened;
    reopened.initialize();
    assert(!QFile::exists(vault) && QFile::exists(trash) && reopened.find(1).state == State::Trash);
    expectError([&] { reopened.remove(1); });
    expectError([&] { reopened.restore(before); });
    expectError([&] { reopened.restore(after); });
    reopened.restore(reopened.backup());
    write(path, "other");
    expectError([&] { reopened.changeState(1, State::Active); });
    checkFile(r, trash);
    assert(QFile::remove(path));
    reopened.changeState(1, State::Active);
    assert(!QFile::exists(trash));
    checkFile(r, path);
    expectError([&] { db.restore(after); });
    write(path, sampleText(Sample::Document));
    r = scanFile(path);
    expectError([&] { db.registerFile(r, false); });
    db.registerFile(r, true);
    assert(db.find(2).state == State::Quarantine);
    db.changeState(2, State::Active);
    assert(QDir::setCurrent(initial));
    cout << "Проверки файлов и карантина пройдены.\n";
}

static void checkDemoCopy() {
    QTemporaryDir demo, laptop;
    QString initial = QDir::currentPath();
    assert(demo.isValid() && laptop.isValid() && QDir::setCurrent(demo.path()));
    Database db;
    db.initialize();
    QFile original(laptop.filePath("Доклад.pdf"));
    assert(original.open(QIODevice::WriteOnly));
    assert(original.write("test") == 4);
    original.close();
    QString copy = demoCopy(original.fileName());
    assert(copy == demoCopy(original.fileName()) && copy != original.fileName());
    Record r = scanFile(copy);
    db.registerFile(r, true);
    assert(!QFile::exists(copy) && original.exists());
    db.changeState(1, State::Active);
    checkFile(r, copy);
    db.changeState(1, State::Quarantine);
    db.changeState(1, State::Trash);
    checkFile(r, original.fileName());
    assert(original.open(QIODevice::Append));
    assert(original.write("!") == 1);
    original.close();
    assert(demoCopy(original.fileName()) != copy);
    assert(QDir::setCurrent(initial));
}

static void checkProfiles() {
    QString initial = QDir::currentPath();
    QTemporaryDir root;
    assert(root.isValid() && QDir::setCurrent(root.path()));
    qputenv("PROFILE_ROOT", root.path().toUtf8());
    Database db;
    saveAccount("Первый", "первый-пароль");
    assert(openProfile("Первый", "первый-пароль", false));
    db.initialize();
    prepareSamples();
    QString path = "inbox/Примеры/" + sampleNames[0];
    db.registerFile(scanFile(path), true);
    db.backup();
    db.exportActive();
    assert(!QFile::exists(path));
    expectError([&] { openProfile("Первый","другой-пароль",true); });
    assert(openProfile("Второй","новый-пароль",true));
    db.initialize();
    prepareSamples();
    assert(QFile::exists(path) && db.readAll().empty());
    assert(db.copies().empty() && !QFile::exists("active.bin") && !QFile::exists("events.log"));
    expectError([&] { scanFile(root.filePath("account.bin")); });
    db.registerFile(scanFile(path), false);
    assert(QDir::setCurrent(root.path()));
    assert(!openProfile("Второй","первый-пароль",false));
    assert(QDir::currentPath() == root.path());
    assert(openProfile("Первый","первый-пароль",false));
    prepareSamples();
    assert(!QFile::exists(path) && db.copies().size() == 1);
    db.changeState(1, State::Active);
    assert(QFile::exists(path));
    assert(openProfile("Второй","новый-пароль",false));
    assert(db.readAll().size() == 1 && db.find(1).state == State::Active);
    qunsetenv("PROFILE_ROOT");
    assert(QDir::setCurrent(initial));
}

int main(int argc, char **argv) {
    QApplication app(argc,argv);
    applyStyle();
    checkProfiles();
    checkSorting();
    checkSamples();
    checkDemoCopy();
    checkQuarantine();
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
