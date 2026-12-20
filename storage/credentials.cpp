#include "database.h"
#include <QPasswordDigestor>
#ifdef mobileServerBuild
#include <openssl/evp.h>
#endif
using namespace std;

bool accountExists() { return QFile::exists("account.bin"); }

static QByteArray passwordDigest(const QString &password, const QByteArray &salt) {
#ifdef mobileServerBuild
    // На сервере используем оптимизированную реализацию того же PBKDF2.
    QByteArray input = password.toUtf8();
    QByteArray hash(32, 0);
    int ok = PKCS5_PBKDF2_HMAC(input.constData(), input.size(),
        reinterpret_cast<const unsigned char *>(salt.constData()), salt.size(),
        210000, EVP_sha256(), hash.size(), reinterpret_cast<unsigned char *>(hash.data()));
    require(ok == 1, "Не удалось обработать пароль.");
    return hash;
#else
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
                                              password.toUtf8(), salt, 210000, 32);
#endif
}

void saveAccount(const QString &user, const QString &password) {
    require(!user.trimmed().isEmpty() && user.size() <= 40, "Введите имя до 40 символов.");
    require(password.trimmed().size() >= 8, "Пароль должен содержать не менее 8 символов.");
    QByteArray salt;
    QDataStream random(&salt, QIODevice::WriteOnly);
    for (int i = 0; i < 4; ++i) random << QRandomGenerator::system()->generate();
    QSaveFile file("account.bin");
    require(file.open(QIODevice::WriteOnly), "Не удалось создать учётную запись.");
    QDataStream out(&file);
    out << user.trimmed() << salt << passwordDigest(password, salt);
    require(file.commit(), "Не удалось сохранить учётную запись.");
}

bool checkAccount(const QString &user, const QString &password) {
    QFile file("account.bin");
    require(file.open(QIODevice::ReadOnly), "Учётная запись недоступна.");
    QString login;
    QByteArray salt, hash;
    QDataStream in(&file);
    in >> login >> salt >> hash;
    require(in.status() == QDataStream::Ok && salt.size() == 16 && hash.size() == 32,
            "Учётная запись повреждена.");
    return passwordDigest(password, salt) == hash && user.trimmed() == login;
}

// Перед входом текущая папка — общий каталог данных.
// Первый пользователь остаётся в нём, чтобы сохранить пути старых записей.
bool openProfile(const QString &user, const QString &password, bool create) {
    QString name = user.trimmed();
    require(!name.isEmpty() && name.size() <= 40 &&
            !name.contains(QRegularExpression("[\\x00-\\x1f]")), "Проверьте имя пользователя.");
    QString root = QDir::currentPath();
    QString folder = root;
    if (accountExists()) {
        QFile first("account.bin");
        require(first.open(QIODevice::ReadOnly), "Учётная запись недоступна.");
        QString owner;
        QDataStream input(&first);
        input >> owner;
        require(input.status() == QDataStream::Ok && !owner.isEmpty(), "Учётная запись повреждена.");
        if (owner != name) {
            // Логин не используется как путь к файлу.
            QByteArray id = QCryptographicHash::hash(name.toUtf8(), QCryptographicHash::Sha256);
            folder = root + "/profiles/" + id.toHex();
            if (QFileInfo("profiles").isSymLink() || QFileInfo(folder).isSymLink())
                throw runtime_error("Каталог пользователя недоступен.");
        }
    }
    bool exists = QFile::exists(folder + "/account.bin");
    if (create) {
        require(!exists, "Это имя уже занято. Выберите другое.");
        require(QDir().mkpath(folder), "Не удалось создать каталог пользователя.");
    } else if (!exists) return false;

    require(QDir::setCurrent(folder), "Не удалось открыть каталог пользователя.");
    try {
        if (create) saveAccount(name, password);
        else if (!checkAccount(name, password)) {
            require(QDir::setCurrent(root), "Не удалось вернуться в каталог данных.");
            return false;
        }
        return true;
    } catch (...) {
        QDir::setCurrent(root);
        throw;
    }
}
