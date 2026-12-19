#include "processing/scanner.h"
#include "database.h"
using namespace std;

static const QString base = "objects.bin";
static const QString selection = "active.bin";

// Счётчик хранится в заголовке вместе с записями. Удаление его не уменьшает.
static void writeHeader(QDataStream &out, quint64 lastKey) {
    out << quint32(0x51444233) << lastKey;
}

static void writeRecord(QDataStream &out, const Record &r) {
    out << r.key << r.name << r.path << r.note << r.type << r.risk
        << quint32(r.state) << r.detected << r.changed << r.digest << r.size;
}

class Reader {
    QFile file;
    QDataStream stream;
    quint32 format = 0;
    quint64 previous = 0;
public:
    quint64 lastKey = 0;
    explicit Reader(const QString &path, int offset = 0) : file(path), stream(&file) {
        require(file.open(QIODevice::ReadOnly), "Не удалось открыть данные для чтения.");
        require(file.seek(offset), "Ошибка чтения заголовка.");
        stream >> format >> lastKey;
        require(stream.status() == QDataStream::Ok && (format == 0x51444232 || format == 0x51444233),
                "Повреждён заголовок файла.");
    }
    bool next(Record &r) {
        if (file.atEnd()) {
            require(file.error() == QFile::NoError, "Ошибка чтения данных.");
            return false;
        }
        quint32 state = 0;
        stream >> r.key >> r.name >> r.path >> r.note >> r.type >> r.risk
               >> state >> r.detected >> r.changed;
        if (format == 0x51444233) stream >> r.digest >> r.size;
        require(r.digest.isEmpty() || (r.digest.size() == 32 && r.size >= 0), "Повреждены сведения о файле.");
        require(stream.status() == QDataStream::Ok && r.key > previous && r.key <= lastKey,
                "Файл содержит повреждённую запись.");
        previous = r.key;
        r.state = State(state);
        validate(r);
        return true;
    }
};

void Database::initialize() {
    if (QFile::exists(base)) {
        migrateTrash();
        return;
    }
    QSaveFile file(base);
    require(file.open(QIODevice::WriteOnly), "Не удалось создать журнал.");
    QDataStream out(&file);
    writeHeader(out, 0);
    require(file.commit(), "Не удалось сохранить журнал.");
}

static vector<Record> loadRecords(const QString &path) {
    Reader reader(path);
    vector<Record> result;
    Record r;
    while (reader.next(r)) result.push_back(r);
    return result;
}

vector<Record> Database::readAll() const { return loadRecords(base); }
vector<Record> Database::readActive() const {
    require(QFile::exists(selection), "Сначала сформируйте список активных угроз.");
    auto rows = loadRecords(selection);
    for (const auto &row : rows)
        require(row.state == State::Active, "Список активных угроз повреждён.");
    return rows;
}

Record Database::find(quint64 key) const {
    Reader reader(base);
    Record current;
    while (reader.next(current))
        if (current.key == key) return current;
    throw runtime_error("Объект не найден. Обновите список.");
}

// Читаем по одной записи. QSaveFile заменит файл только после успешного commit.
void Database::rewrite(Operation operation, Record record) {
    Reader reader(base);
    quint64 counter = reader.lastKey;
    if (operation == Operation::Add) {
        require(counter < numeric_limits<quint64>::max(), "Журнал заполнен.");
        record.key = ++counter;
    }
    QSaveFile file(operation == Operation::Export ? selection : base);
    require(file.open(QIODevice::WriteOnly), "Проверьте права на запись в каталог.");
    QDataStream out(&file);
    writeHeader(out, counter);
    Record current;
    bool found = false;
    while (reader.next(current)) {
        if (operation == Operation::Export && current.state != State::Active) continue;
        if (operation == Operation::Clear && current.state == State::Quarantine) {
            require(current.digest.isEmpty(), "Удаляйте файлы карантина по одному.");
            continue;
        }
        if (current.key == record.key) {
            found = true;
            if (operation == Operation::Remove) continue;
            if (operation == Operation::Edit) current = record;
        }
        writeRecord(out, current);
    }
    if (operation == Operation::Remove || operation == Operation::Edit)
        require(found, "Выбранный объект уже удалён.");
    if (operation == Operation::Add) writeRecord(out, record);
    require(out.status() == QDataStream::Ok && file.commit(), "Не удалось сохранить изменения.");
}

void Database::add(Record record) {
    record.state = State::Active;
    record.changed = QDate::currentDate();
    validate(record);
    rewrite(Operation::Add, record);
    log("Добавление", record.name);
}

void Database::edit(const Record &record) {
    Record original = find(record.key);
    require(original.state == record.state && original.changed == record.changed,
            "Состояние можно изменить через меню действий.");
    original.note = record.note;
    validate(original);
    rewrite(Operation::Edit, original);
    log("Изменение", record.name);
}

void Database::remove(quint64 key) {
    auto r = find(key);
    require(r.digest.isEmpty(), "Записи проверенных файлов сохраняются в журнале.");
    rewrite(Operation::Remove, r);
    log("Удаление", r.name);
}

void Database::clearQuarantine() {
    rewrite(Operation::Clear);
    log("Очистка карантина");
}

void Database::exportActive() {
    rewrite(Operation::Export);
    log("Сформирован список активных угроз");
}

// Контрольная сумма позволяет проверить копию до замены рабочей базы.
static QByteArray checkedBackup(const QString &name) {
    QFile copy(name);
    require(copy.open(QIODevice::ReadOnly), "Копия недоступна.");
    QByteArray digest = copy.read(32);
    QByteArray bytes = copy.readAll();
    require(copy.error() == QFile::NoError && bytes.size() >= 12 &&
            digest == QCryptographicHash::hash(bytes, QCryptographicHash::Sha256),
            "Копия повреждена. Восстановление отменено.");
    return bytes;
}

QString Database::backup() const {
    Reader reader(base);
    Record current;
    int count = 0;
    while (reader.next(current)) ++count;
    require(QDir().mkpath("copies"), "Не удалось создать каталог копий.");
    QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz");
    QString path = "copies/" + stamp + "_" + QString::number(count) + "_" +
                   QUuid::createUuid().toString(QUuid::Id128) + ".bak";
    QFile input(base);
    require(input.open(QIODevice::ReadOnly), "Журнал недоступен.");
    auto bytes = input.readAll();
    QSaveFile copy(path);
    auto hash = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
    require(input.error() == QFile::NoError && copy.open(QIODevice::WriteOnly) &&
            copy.write(hash) == hash.size() && copy.write(bytes) == bytes.size() &&
            copy.commit(), "Не удалось сохранить копию.");
    log("Создание резервной копии");
    return path;
}

vector<Backup> Database::copies() const {
    vector<Backup> result;
    QDir dir("copies");
    for (const QString &name : dir.entryList({"*.bak"}, QDir::Files, QDir::Name | QDir::Reversed)) {
        auto parts = name.split('_');
        if (parts.size() != 3) continue;
        auto created = QDateTime::fromString(parts[0], "yyyyMMdd-HHmmss-zzz");
        result.push_back({dir.filePath(name), created, parts[1].toInt()});
    }
    return result;
}

int Database::verifyBackup(const QString &file) const {
    checkedBackup(file);
    Reader reader(file, 32);
    Record record;
    int count = 0;
    while (reader.next(record)) ++count;
    return count;
}

void Database::restore(const QString &file) {
    verifyBackup(file);
    auto bytes = checkedBackup(file);
    Reader current(base);
    QDataStream header(bytes);
    quint32 format;
    quint64 saved;
    header >> format >> saved;
    require(format == 0x51444232 || format == 0x51444233, "Неизвестный формат копии.");
    // Копия содержит только журнал. Нельзя потерять связь с изолированным файлом.
    Reader copy(file, 32);
    Record savedRecord;
    auto records = readAll();
    int remaining = 0;
    for (const Record &r : records)
        if (storedFile(r)) ++remaining;
    while (copy.next(savedRecord)) {
        if (!storedFile(savedRecord)) continue;
        Record r = find(savedRecord.key);
        require(r.state == savedRecord.state && r.digest == savedRecord.digest && r.path == savedRecord.path,
                "Состав карантина или корзины изменился.");
        checkFile(r, storedPath(r));
        --remaining;
    }
    require(remaining == 0, "Копия не содержит все файлы карантина и корзины.");
    backup();
    QSaveFile output(base);
    require(output.open(QIODevice::WriteOnly), "Каталог недоступен для записи.");
    QDataStream out(&output);
    out << format << max(saved, current.lastKey);
    require(output.write(bytes.constData() + 12, bytes.size() - 12) == bytes.size() - 12 &&
            output.commit(), "Не удалось восстановить журнал.");
    log("Восстановление журнала из копии");
}
