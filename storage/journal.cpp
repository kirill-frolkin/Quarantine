#include "database.h"
using namespace std;

bool Database::log(const QString &action, const QString &name) const {
    QFile file("events.log");

    QString clean = name;
    clean.replace(QRegularExpression("[\\r\\n\\t]"), " ");
    QString time = QDateTime::currentDateTime().toString("dd.MM.yyyy HH:mm:ss");
    QByteArray line = (time + "\t" + action + "\t" + clean + "\n").toUtf8();
    bool saved = file.open(QIODevice::Append) && file.write(line) == line.size() && file.flush();
    if (!saved && onLogError) onLogError();
    return saved;
}
