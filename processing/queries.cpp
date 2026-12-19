#include "models/record.h"
using namespace std;

Summary summarize(const vector<Record> &records) {
    Summary result;
    for (const Record &r : records) {
        ++result.total;
        ++result.byState[int(r.state)];
        ++result.byType[r.type];
    }
    return result;
}

static int compareRecords(const Record &a, const Record &b, SortField field) {
    switch (field) {
    case SortField::Name: return a.name.compare(b.name, Qt::CaseInsensitive);
    case SortField::Type: return types[a.type].localeAwareCompare(types[b.type]);
    case SortField::Risk: return a.risk - b.risk;
    case SortField::Date: return a.detected.toJulianDay() - b.detected.toJulianDay();
    case SortField::Status: return int(a.state) - int(b.state);
    }
    return 0;
}

vector<Record> selectRecords(const vector<Record> &records, const QString &name,
                            int type, int state, SortField field, bool ascending) {
    vector<Record> result;
    for (const Record &r : records) {
        if (!r.name.contains(name.trimmed(), Qt::CaseInsensitive)) continue;
        if (type >= 0 && r.type != type) continue;
        if (state >= 0 && int(r.state) != state) continue;
        result.push_back(r);
    }
    stable_sort(result.begin(), result.end(), [=](const Record &a, const Record &b) {
        int order = compareRecords(a, b, field);
        return ascending ? order < 0 : order > 0;
    });
    return result;
}
