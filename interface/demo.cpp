#include "ui.h"
#include "processing/scanner.h"
using namespace std;

void prepareSamples() {
    if (QDir("inbox/Примеры").exists()) return;
    require(QDir().mkpath("inbox/Примеры"), "Не удалось создать папку примеров.");
    for (int i = 0; i < sampleNames.size(); ++i) {
        QFile file("inbox/Примеры/" + sampleNames[i]);
        QByteArray bytes = sampleText(Sample(i));
        require(file.open(QIODevice::NewOnly | QIODevice::WriteOnly) && file.write(bytes) == bytes.size(),
                "Не удалось создать пример.");
    }
}

void runDemo(Database &db) {
    db.initialize();
    prepareSamples();
    dashboard(db,"Демонстрация");
}

// В демонстрации все операции выполняются внутри временной папки.
QString demoCopy(const QString &path) {
    QFileInfo file(path);
    require(file.isFile() && !file.isSymLink(), "Выберите обычный файл.");
    require(file.size() <= 64 * 1024 * 1024, "Выберите файл до 64 МБ.");
    QString source = file.canonicalFilePath();
    if (source.startsWith(QDir::currentPath() + "/")) return source;

    // Разные папки для одноимённых файлов из разных каталогов.
    QByteArray key = QCryptographicHash::hash(source.toUtf8() + fileHash(source), QCryptographicHash::Sha256);
    QString folder = "inbox/" + key.toHex();
    require(QDir().mkpath(folder), "Не удалось создать временную папку.");
    QString copy = folder + "/" + file.fileName();
    if (QFile::exists(copy)) return copy;
    require(QFile::copy(source, copy), "Не удалось скопировать файл для демонстрации.");
    require(QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner),
            "Не удалось ограничить права копии.");
    return copy;
}
