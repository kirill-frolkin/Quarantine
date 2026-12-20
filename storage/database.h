#pragma once
#include "models/record.h"
using namespace std;

struct Backup {
    QString file;
    QDateTime created;
    int count;
};

class Database {
public:
    void initialize();
    void registerFile(Record record, bool isolate);
    vector<Record> readAll() const;
    Record find(quint64 key) const;
    void add(Record record);
    void edit(const Record &record);
    void changeState(quint64 key, State next);
    void remove(quint64 key);
    void clearQuarantine();
    void exportActive();
    vector<Record> readActive() const;
    QString backup() const;
    vector<Backup> copies() const;
    int verifyBackup(const QString &file) const;
    function<void()> onLogError;
    void restore(const QString &file);
    bool log(const QString &action, const QString &name = {}) const;
private:
    void migrateTrash();
    enum class Operation { Add, Edit, Remove, Clear, Export };
    void rewrite(Operation operation, Record record = {});
};

bool accountExists();
void saveAccount(const QString &user, const QString &password);
bool checkAccount(const QString &user, const QString &password);
bool openProfile(const QString &user, const QString &password, bool create);
