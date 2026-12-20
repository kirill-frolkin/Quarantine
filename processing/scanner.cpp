#include "scanner.h"
#include <sys/stat.h>
using namespace std;

QByteArray sampleText(Sample sample) {
    switch (sample) {
        case Sample::Trojan: return "QuarantineDB training sample: trojan";
        case Sample::Miner: return "QuarantineDB training sample: miner";
        case Sample::Document: return "Example document";
        case Sample::Ransomware: return "QuarantineDB training sample: ransomware";
        case Sample::Worm: return "QuarantineDB training sample: worm";
        case Sample::Spyware: return "QuarantineDB training sample: spyware";
        case Sample::Copy: return sampleText(Sample::Trojan);
        case Sample::Modified: return sampleText(Sample::Trojan) + "!";
    }
    throw runtime_error("Неизвестный образец.");
}

struct Signature {
    QByteArray digest;
    int type;
    int risk;
};

static QByteArray sampleHash(Sample sample) {
    return QCryptographicHash::hash(sampleText(sample), QCryptographicHash::Sha256);
}

// В справочнике только учебные совпадения. Последняя сумма относится к EICAR.
static const vector<Signature> samples = {
    {sampleHash(Sample::Trojan), 0, 2},
    {sampleHash(Sample::Miner), 1, 1},
    {sampleHash(Sample::Ransomware), 2, 3},
    {sampleHash(Sample::Worm), 3, 2},
    {sampleHash(Sample::Spyware), 4, 2},
    {QByteArray::fromHex("275a021bbfb6489e54d471899f7db9d1663fc695ec2fe2a2c4538aabf651fd0f"), 5, 4}
};

QByteArray fileHash(const QString &path) {
    struct stat info;
    require(lstat(QFile::encodeName(path), &info) == 0 && S_ISREG(info.st_mode)
            && info.st_nlink == 1, "Нужен обычный файл без ссылок.");
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Не удалось открыть файл.");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    require(hash.addData(&file) && file.error() == QFile::NoError && file.pos() == info.st_size,
            "Ошибка чтения файла.");
    return hash.result();
}

Record scanFile(const QString &path) {
    QFileInfo file(path);
    require(!file.isSymLink() && file.isFile(), "Выберите обычный файл.");
    require(file.size() <= 64 * 1024 * 1024, "Для учебной проверки выберите файл до 64 МБ.");
    Record r;
    r.path = file.canonicalFilePath();
    r.name = file.fileName();
    r.size = file.size();
    QString folder = QDir::currentPath() + "/";
    QString root = qEnvironmentVariable("PROFILE_ROOT", QDir::currentPath()) + "/";
    require(!r.path.startsWith(root) || r.path.startsWith(folder + "inbox/"),
            "Служебные файлы программы недоступны для проверки.");
    if (qEnvironmentVariableIsSet("TRAINING_ONLY"))
        require(r.path.startsWith(folder + "inbox/"), "В демонстрации доступны только учебные файлы.");
    validate(r);
    r.digest = fileHash(r.path);
    r.type = types.indexOf("Не определён");
    r.risk = risks.indexOf("Не оценён");
    for (const Signature &sample : samples) {
        if (sample.digest == r.digest) {
            r.type = sample.type;
            r.risk = sample.risk;
            break;
        }
    }
    return r;
}

QString verdict(const Record &r, bool detailed) {
    if (r.digest.isEmpty()) return "Старая запись без файла";
    if (r.type == types.indexOf("Не определён")) {
        if (detailed)
            return "Известные угрозы не обнаружены. Контрольная сумма файла отсутствует "
                   "в учебном справочнике. Безопасность файла не гарантирована.";
        return "Известные угрозы не обнаружены";
    }
    return "Обнаружен тестовый объект";
}

void checkFile(const Record &r, const QString &path) {
    require(fileHash(path) == r.digest, "Файл изменился. Операция отменена.");
}

QString storedPath(const Record &r) {
    QString folder = r.state == State::Trash ? "trash/" : "vault/";
    return folder + QString::number(r.key) + ".bin";
}
