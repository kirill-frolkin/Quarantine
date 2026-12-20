#pragma once
#include "models/record.h"
using namespace std;

enum class Sample { Trojan, Miner, Document, Ransomware, Worm, Spyware, Copy, Modified };
inline const QStringList sampleNames = {
    "Образец1.txt", "Образец2.txt", "Документ.txt", "Образец3.txt",
    "Образец4.txt", "Образец5.txt", "Копия.txt", "Изменённый.txt"
};
QByteArray sampleText(Sample sample);
QByteArray fileHash(const QString &path);
Record scanFile(const QString &path);
QString verdict(const Record &record, bool detailed = false);
void checkFile(const Record &record, const QString &path);
QString storedPath(const Record &record);
