#include <fcntl.h>
#include "scanner.h"
#include "storage/database.h"
#include <cstdio>
#include <linux/fs.h>
#include <sys/stat.h>
using namespace std;

void Database::registerFile(Record r, bool isolate) {
    Record checked = scanFile(r.path);
    require(checked.digest == r.digest, "Файл изменился. Проверьте его заново.");
    require(isolate || checked.type != types.indexOf("Не определён"),
            "Объект без совпадений можно изолировать вручную.");
    quint64 key = 0;
    for (const Record &old : readAll()) {
        require(old.path != r.path || old.digest != r.digest || !storedFile(old),
                "Проверьте карантин и корзину. Такая копия уже сохранена. Исходный файл остался на месте.");
        if (old.path == r.path && old.digest == r.digest && old.state == State::Active)
            key = old.key;
    }
    if (key == 0) {
        checked.note = r.note;
        add(checked);
        key = readAll().back().key;
    }
    if (isolate) changeState(key, State::Quarantine);
}

// Linux перемещает файл за одну операцию. Существующий файл заменять нельзя.
static void moveFile(const QString &from, const QString &to) {
    int result = renameat2(AT_FDCWD, QFile::encodeName(from), AT_FDCWD,
                           QFile::encodeName(to), RENAME_NOREPLACE);
    require(result == 0, "Перемещение невозможно. Проверьте права, свободное имя и раздел диска.");
}

static void prepareStorage() {
    for (QString folder : {"vault", "trash"}) {
        require(!QFileInfo(folder).isSymLink() && QDir().mkpath(folder) &&
                chmod(QFile::encodeName(folder), 0700) == 0, "Хранилище недоступно.");
    }
}

// Раньше файлы со статусом «В корзине» оставались в папке карантина.
void Database::migrateTrash() {
    prepareStorage();
    for (const Record &r : readAll()) {
        if (r.state != State::Trash || !storedFile(r)) continue;
        QString oldPath = "vault/" + QString::number(r.key) + ".bin";
        QString destination = storedPath(r);
        if (!QFile::exists(oldPath) || QFile::exists(destination)) continue;
        checkFile(r, oldPath);
        moveFile(oldPath, destination);
    }
}

void Database::changeState(quint64 key, State next) {
    Record r = find(key);
    QString from = storedPath(r);
    require((r.state == State::Quarantine && next == State::Trash && storedFile(r)) ||
            (r.state == State::Active && next == State::Quarantine) ||
            (r.state == State::Quarantine && (next == State::Active || (r.digest.isEmpty() && next == State::Removed))) ||
            (r.state == State::Trash && next == State::Active && storedFile(r)),
            "Такой переход недоступен.");
    r.state = next;
    r.changed = QDate::currentDate();
    // В старом формате хранились только записи журнала.
    if (r.digest.isEmpty()) {
        rewrite(Operation::Edit, r);
        log("Изменение старой записи: " + states[int(next)], r.name);
        return;
    }
    prepareStorage();
    QString to = storedPath(r);
    QString event;
    switch (next) {
        case State::Quarantine:
            require(scanFile(r.path).digest == r.digest, "Содержимое файла изменилось.");
            from = r.path;

            event = "Изоляция";
            break;
        case State::Active:
            require(QFileInfo(r.path).dir().canonicalPath() == QFileInfo(r.path).absolutePath(),
                    "Исходная папка недоступна или заменена.");
            checkFile(r, from);
            to = r.path;
            event = "Восстановление файла";
            break;
        case State::Trash:
            checkFile(r, from);
            event = "Перенос в корзину";
            break;
        case State::Removed:
            throw runtime_error("Недопустимая операция.");
    }
    moveFile(from, to);
    try {
        if (next == State::Quarantine) {
            checkFile(r, to);
            require(chmod(QFile::encodeName(to), 0600) == 0, "Не удалось ограничить права.");
        }
        rewrite(Operation::Edit, r);
    } catch (...) {
        moveFile(to, from);
        throw;
    }
    log(event, r.name);
}
