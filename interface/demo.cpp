#include "ui.h"
using namespace std;

// Демонстрация работает только во временном каталоге, созданном в main.
void runDemo(Database &db) {
    db.initialize();
    QStringList names = {"Установщик.exe", "Обновление.exe", "Документ.scr",
                         "Архив.zip", "Загрузчик.exe", "Вложение.exe"};
    for (int i = 0; i < names.size(); ++i) {
        Record r;
        r.name = names[i];
        r.path = "/Загрузки/";
        r.type = i % types.size();
        r.risk = (i + 2) % risks.size();
        r.detected = QDate::currentDate().addDays(-i-1);
        db.add(r);
    }
    db.changeState(2,State::Quarantine);
    db.changeState(3,State::Quarantine);
    db.changeState(4,State::Quarantine);
    db.changeState(4,State::Removed);
    db.exportActive();
    db.backup();
    dashboard(db,"Демонстрация");
}
