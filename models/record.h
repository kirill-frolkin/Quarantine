#pragma once
#include <QtCore>
#include <vector>
#include <stdexcept>
using namespace std;

enum class State : quint32 { Active, Quarantine, Removed, Trash };
enum class SortField { Name, Type, Risk, Date, Status };
inline const QStringList types = {"Троян", "Майнер", "Шифровальщик", "Червь", "Шпионское ПО", "Тестовый объект", "Не определён"};
inline const QStringList risks = {"Низкий", "Средний", "Высокий", "Критический", "Не оценён"};
inline const QStringList states = {"Активна", "В карантине", "Устранена", "В корзине"};

struct Record {
    quint64 key = 0;
    QString name, path, note;
    QByteArray digest;
    qint64 size = 0;
    int type = 0;
    int risk = 1;
    State state = State::Active;
    QDate detected = QDate::currentDate();
    QDate changed = QDate::currentDate();
};

inline bool storedFile(const Record &r) {
    return !r.digest.isEmpty() && (r.state == State::Quarantine || r.state == State::Trash);
}

inline void require(bool condition, const char *message) {
    if (!condition) throw runtime_error(message);
}

inline void validate(const Record &r) {
    require(!r.name.trimmed().isEmpty() && r.name.size() <= 120 && !r.name.contains('/'),
            "Введите имя файла без пути, не более 120 символов.");
    require(r.path.size() <= 300 && r.note.size() <= 500, "Слишком длинный путь или примечание.");
    require(r.type >= 0 && r.type < types.size(), "Выберите тип угрозы.");
    require(r.risk >= 0 && r.risk < risks.size(), "Выберите уровень опасности.");
    require(r.state <= State::Trash, "Недопустимое состояние объекта.");
    require(r.detected.isValid() && r.detected <= QDate::currentDate() &&
            r.changed.isValid() && r.changed >= r.detected && r.changed <= QDate::currentDate(),
            "Дата обнаружения должна предшествовать смене состояния или совпадать с ней.");
}

struct Summary {
    int total = 0;
    vector<int> byType = vector<int>(types.size());
    vector<int> byState = vector<int>(states.size());
};

Summary summarize(const vector<Record> &records);
vector<Record> selectRecords(const vector<Record> &records, const QString &name,
                            int type, int state, SortField field, bool ascending);
