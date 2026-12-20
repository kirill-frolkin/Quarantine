#include "processing/scanner.h"
#include "storage/database.h"
#include <iostream>
using namespace std;

static QJsonArray rows(const vector<Record> &records) {
    QJsonArray result;
    for (const Record &r : records)
        result.append(QJsonObject{{"name",r.name},{"note",r.note},{"type",r.type},{"risk",r.risk},
            {"hash",QString(r.digest.toHex())},{"size",r.size},{"result",verdict(r, true)},
            {"state",int(r.state)},{"date",r.detected.toString(Qt::ISODate)},{"changed",r.changed.toString(Qt::ISODate)}});
    return result;
}

// После сортировки позиция строки на экране отличается от позиции в журнале.
static QJsonObject recordList(Database &db, const QJsonObject &request) {
    QString mode = request["mode"].toString();
    int type = request["type"].toInt(-1);
    int state = request["state"].toInt(-1);
    int order = request["order"].toInt(0);
    require(order >= 0 && order <= int(SortField::Status), "Неизвестный порядок сортировки.");
    require(type >= -1 && type < types.size() && state >= -1 && state < states.size(),
            "Проверьте параметры фильтра.");
    if (mode == "quarantine") state = int(State::Quarantine);
    if (mode == "trash") state = int(State::Trash);

    auto source = mode == "snapshot" ? db.readActive() : db.readAll();
    auto visible = selectRecords(source, request["name"].toString(), type, state,
                                 SortField(order), request["reverse"].toInt() == 0);
    QMap<quint64, int> positions;
    for (int i = 0; i < int(source.size()); ++i)
        positions[source[i].key] = i;

    QJsonArray result = rows(visible);
    for (int i = 0; i < result.size(); ++i) {
        QJsonObject row = result[i].toObject();
        row["index"] = positions.value(visible[i].key);
        row["days"] = visible[i].changed.daysTo(QDate::currentDate());
        result[i] = row;
    }
    return {{"visible", result}};
}

static QJsonObject eventList(const QJsonObject &request) {
    QString query = request["query"].toString().trimmed();
    QString action = request["event"].toString();
    QDate start = QDate::fromString(request["start"].toString(), Qt::ISODate);
    QDate end = QDate::fromString(request["end"].toString(), Qt::ISODate);
    require(!start.isValid() || !end.isValid() || start <= end, "Дата начала позже даты окончания.");

    QFile file("events.log");
    require(file.open(QIODevice::ReadOnly), "Журнал действий недоступен.");
    QStringList lines = QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts);
    QStringList actions;
    QJsonArray events;
    for (int i = lines.size() - 1; i >= 0; --i) {
        QStringList parts = lines[i].split('\t');
        if (parts.size() != 3) continue;
        if (!actions.contains(parts[1])) actions.append(parts[1]);
        QDate day = QDate::fromString(parts[0].left(10), "dd.MM.yyyy");
        if (start.isValid() && day < start) continue;
        if (end.isValid() && day > end) continue;
        if (!action.isEmpty() && action != parts[1]) continue;
        if (!parts[2].contains(query, Qt::CaseInsensitive)) continue;
        events.append(QJsonArray::fromStringList(parts));
    }
    return {{"events", events}, {"actions", QJsonArray::fromStringList(actions)}};
}

// Отдельный процесс и временный каталог на каждую открытую вкладку.
class Session {
    Database db;
    const QString root = QDir::currentPath();
    QString user;
    bool signedIn = false;
    Record pending;
    int uploads = 0;
    int uploadedBytes = 0;
    QByteArray incoming;
    static constexpr int maxFileSize = 5 * 1024 * 1024;

    void receivePart(const QJsonObject &request) {
        int offset = request["offset"].toInt(-1);
        if (offset == 0) incoming.clear();
        require(offset == incoming.size(), "Нарушен порядок загрузки. Выберите файл заново.");
        QByteArray part = QByteArray::fromBase64(request["content"].toString().toLatin1(),
                                                QByteArray::AbortOnBase64DecodingErrors);
        require(!part.isEmpty() && offset + part.size() <= maxFileSize,
                "Нужен непустой файл до 5 МБ.");
        require(uploadedBytes + offset + part.size() <= 25 * 1024 * 1024,
                "За сеанс можно загрузить до 25 МБ. Начните новый сеанс.");
        incoming.append(part);
    }

    Record checkUpload(const QJsonObject &request) {
        require(uploads < 100, "Начните новый учебный сеанс.");
        QString name = request["name"].toString();
        QByteArray bytes;
        if (request.contains("sample")) {
            int number = request["sample"].toInt(-1);
            require(number >= 0 && number < sampleNames.size(), "Выберите образец.");
            bytes = sampleText(Sample(number));
            name = sampleNames[number];
        } else {
            QString extension = QFileInfo(name).suffix().toLower();
            const QStringList formats = {"txt", "pdf", "docx", "jpg", "jpeg", "png"};
            require(formats.contains(extension), "Выберите TXT, PDF, DOCX, JPG, JPEG или PNG.");
            require(name.size() <= 100 && name.toUtf8().size() <= 255 &&
                    !name.contains('/') && !name.contains('\\') &&
                    !name.contains(QRegularExpression("[\\x00-\\x1f]")),
                    "Проверьте имя файла. Допускается до 100 символов.");
            receivePart(request);
            bytes.swap(incoming);
            if (extension == "txt")
                require(!bytes.contains(char(0)) && QString::fromUtf8(bytes).toUtf8() == bytes,
                        "Сохраните текстовый файл в кодировке UTF-8.");
            uploadedBytes += bytes.size();
        }
        ++uploads;
        QString folder = "inbox/" + QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
        require(QDir().mkpath(folder), "Не удалось создать временную папку.");
        QString path = folder + "/" + name;
        for (const Record &r : db.readAll())
            require(r.path != QDir().absoluteFilePath(path) || !storedFile(r),
                    "Этот образец уже в карантине или корзине.");
        if (!QFile::exists(path)) {
            QSaveFile file(path);
            require(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() &&
                    file.commit(), "Не удалось сохранить копию.");
        }
        return scanFile(path);
    }

    int attempts = 0;
    QElapsedTimer pause;
public:
    QJsonObject handle(const QJsonObject &request) {
        QString action = request["action"].toString();
        QString password = request["password"].toString();
        int index = request["index"].toInt(-1);
        if (action == "logout") {
            require(signedIn, "Сначала войдите.");
            db.log("Выход из системы", user);
            require(QDir::setCurrent(root), "Каталог данных недоступен.");
            signedIn = false;
            user.clear();
            pending = Record{};
            incoming.clear();
            return {{"login",true}};
        }
        if (action == "register" || action == "login" || action == "password") {
            require(password.size() <= 128,"Слишком длинный пароль.");
            require(!pause.isValid() || pause.elapsed() >= 15000,"Повторите через 15 секунд.");
            bool change = action == "password";
            require(change == signedIn, "Проверьте состояние сеанса.");
            QString name = change ? user : request["user"].toString().trimmed();
            bool accepted = change ? checkAccount(user, request["old"].toString())
                                   : openProfile(name, password, action == "register");
            if (!accepted) {
                if (++attempts >= 3) { pause.start(); attempts = 0; }
                throw runtime_error("Проверьте имя и пароль.");
            }
            if (change) saveAccount(user,password);
            else {
                try { db.initialize(); }
                catch (...) { QDir::setCurrent(root); throw; }
            }
            user = name;
            signedIn = true;
            attempts = 0;
            db.log(action == "password" ? "Смена пароля" : "Вход",user);
        }
        require(signedIn,"Войдите в систему.");
        if (action == "part") {
            receivePart(request);
            return {{"received", incoming.size()}};
        }
        if (action == "list") return recordList(db, request);
        if (action == "history") return eventList(request);
        auto records = db.readAll();
        auto selected = [&]() {
            require(index >= 0 && index < int(records.size()),"Выберите запись.");
            return records[index];
        };
        if (action == "scan") {
            pending = checkUpload(request);
            db.log(verdict(pending), pending.name);
        }
        if (action == "saveScan" || action == "isolateScan") {
            require(!pending.digest.isEmpty(), "Сначала проверьте файл.");
            db.registerFile(pending, action == "isolateScan");
            pending = Record{};
        }
        if (action == "edit") {
            Record r = selected();
            r.note = request["note"].toString().trimmed();
            db.edit(r);
        }
        if (action == "move") {
            int state = request["state"].toInt(-1);
            require(state>=0 && state<states.size(),"Проверьте состояние.");
            db.changeState(selected().key,State(state));
        }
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
        QJsonObject result{{"user",user},{"total",summary.total},{"counts",counts},{"categories",categories},
            {"copies",copies},
            {"types",QJsonArray::fromStringList(types)},{"risks",QJsonArray::fromStringList(risks)},
            {"states",QJsonArray::fromStringList(states)}};
        result["samples"] = QJsonArray::fromStringList(sampleNames);
        result["snapshot"] = QFile::exists("active.bin");
        if (action == "scan") {
            result["scan"] = rows({pending}).first();
            result["canSave"] = pending.type != types.indexOf("Не определён");
        }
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
