#include "storage/database.h"
#include <iostream>
using namespace std;

static QJsonArray rows(const vector<Record> &records) {
    QJsonArray result;
    for (const Record &r : records)
        result.append(QJsonObject{{"name",r.name},{"note",r.note},{"type",r.type},{"risk",r.risk},
            {"state",int(r.state)},{"date",r.detected.toString(Qt::ISODate)},{"changed",r.changed.toString(Qt::ISODate)}});
    return result;
}

// Отдельный процесс и временный каталог на каждую открытую вкладку.
class Session {
    Database db;
    QString user;
    bool signedIn = false;
    int attempts = 0;
    QElapsedTimer pause;
public:
    QJsonObject handle(const QJsonObject &request) {
        QString action = request["action"].toString();
        QString password = request["password"].toString();
        int index = request["index"].toInt(-1);
        if (action == "logout") {
            signedIn = false;
            db.log("Выход из системы", user);
            return {{"login",true}};
        }
        if (action == "register" || action == "login" || action == "password") {
            require(password.size() <= 128,"Слишком длинный пароль.");
            if (action == "register") {
                require(!accountExists(),"Учётная запись уже создана.");
                user = request["user"].toString().trimmed();
                require(!user.contains(QRegularExpression("[\\x00-\\x1f]")),"Проверьте имя пользователя.");
                saveAccount(user,password);
                db.initialize();
            } else {
                require(accountExists() && (action == "login" || signedIn),"Сначала войдите.");
                require(!pause.isValid() || pause.elapsed() >= 15000,"Повторите через 15 секунд.");
                QString old = action == "login" ? password : request["old"].toString();
                if (!checkAccount(action == "login" ? request["user"].toString().trimmed() : user,old)) {
                    if (++attempts >= 3) { pause.start(); attempts = 0; }
                    throw runtime_error("Проверьте имя и пароль.");
                }
                if (action == "password") saveAccount(user,password);
            }
            signedIn = true;
            attempts = 0;
            db.log(action == "password" ? "Смена пароля" : "Вход",user);
        }
        require(signedIn,"Войдите в систему.");
        auto records = db.readAll();
        auto selected = [&]() {
            require(index >= 0 && index < int(records.size()),"Выберите запись.");
            return records[index];
        };
        if (action == "add" || action == "edit") {
            Record r = action == "edit" ? selected() : Record{};
            r.name = request["name"].toString().trimmed();
            r.note = request["note"].toString().trimmed();
            r.detected = QDate::fromString(request["date"].toString(),Qt::ISODate);
            r.type = request["type"].toInt(-1);
            r.risk = request["risk"].toInt(-1);
            if (action == "edit") db.edit(r);
            else { require(records.size()<300,"В учебном сеансе доступно 300 записей."); db.add(r); }
        }
        if (action == "move") {
            int state = request["state"].toInt(-1);
            require(state>=0 && state<states.size(),"Проверьте состояние.");
            db.changeState(selected().key,State(state));
        }
        if (action == "remove") db.remove(selected().key);
        if (action == "clear") db.clearQuarantine();
        if (action == "snapshot") db.exportActive();
        if (action == "backup" || action == "restore") {
            auto copies = db.copies();
            require(copies.size()<50,"Достигнут лимит копий учебного сеанса.");
            if (action == "backup") db.backup();
            else {
                require(index>=0 && index<int(copies.size()),"Копия не найдена.");
                db.restore(copies[index].file);
                if (request["refresh"].toBool()) db.exportActive();
            }
        }
        records = db.readAll();
        auto summary = summarize(records);
        QJsonArray counts, categories, copies;
        for (auto count: summary.byState) counts.append(count);
        for (auto count: summary.byType) categories.append(count);
        for (const auto &copy : db.copies())
            copies.append(QJsonObject{{"date",copy.created.toString("dd.MM.yyyy HH:mm:ss")},{"count",copy.count}});
        QFile log("events.log");
        log.open(QIODevice::ReadOnly);
        QJsonObject result{{"user",user},{"rows",rows(records)},{"counts",counts},{"categories",categories},
            {"copies",copies},{"events",QString::fromUtf8(log.readAll())},{"today",QDate::currentDate().toString(Qt::ISODate)},
            {"types",QJsonArray::fromStringList(types)},{"risks",QJsonArray::fromStringList(risks)},
            {"states",QJsonArray::fromStringList(states)}};
        if (QFile::exists("active.bin")) result["snapshot"] = rows(db.readActive());
        return result;
    }
};

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    Session session;
    string line;
    while (getline(cin,line)) {
        QJsonObject response;
        try {
            response = session.handle(QJsonDocument::fromJson(QByteArray::fromStdString(line)).object());
        } catch (const exception &e) { response["error"] = QString::fromUtf8(e.what()); }
        cout << QJsonDocument(response).toJson(QJsonDocument::Compact).constData() << endl;
    }
}
