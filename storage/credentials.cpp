#include "database.h"
#include <QPasswordDigestor>
using namespace std;

bool accountExists() { return QFile::exists("account.bin"); }

static QByteArray passwordDigest(const QString &password, const QByteArray &salt) {
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
                                              password.toUtf8(), salt, 210000, 32);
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
