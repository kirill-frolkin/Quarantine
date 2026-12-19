#include "ui.h"
using namespace std;

// В таблицах некоторые значения могут восприниматься как формулы.
static QString csvField(QString text) {
    QString value = text.trimmed();
    if (!value.isEmpty() && QString("=+-@").contains(value.front())) text.prepend(QChar(39));
    text.replace('"', "\"\"");
    return "\"" + text + "\"";
}

void writeCsv(const QString &path, const vector<Record> &rows, bool statistics) {
    QSaveFile file(path);
    require(file.open(QIODevice::WriteOnly), "Не удалось открыть файл для записи.");
    QTextStream out(&file);
    out.setCodec("UTF-8");
    out.setGenerateByteOrderMark(true);
    if (statistics) {
        Summary summary = summarize(rows);
        out << QStringLiteral("Показатель;Количество\nВсего;") << summary.total << '\n';
        for (int i = 0; i < states.size(); ++i)
            out << states[i] << ';' << summary.byState[i] << '\n';
        for (int i = 0; i < types.size(); ++i)
            out << types[i] << ';' << summary.byType[i] << '\n';
    } else {
        out << QStringLiteral("№;Имя файла;Тип угрозы;Опасность;Обнаружение;Состояние;Дата состояния\n");
        int number = 0;
        for (const Record &r : rows) {
            out << ++number << ';' << csvField(r.name) << ';' << types[r.type] << ';'
                << risks[r.risk] << ';' << r.detected.toString("dd.MM.yyyy") << ';'
                << states[int(r.state)] << ';' << r.changed.toString("dd.MM.yyyy") << '\n';
        }
    }
    out.flush();
    require(out.status() == QTextStream::Ok && file.commit(), "Не удалось сохранить таблицу.");
}

void saveTable(QWidget *parent, const vector<Record> &rows, bool statistics) {
    QFileDialog dialog(parent, "Сохранить таблицу");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix("csv");
    dialog.setNameFilter("Таблица (*.csv)");
    dialog.setDirectory(qEnvironmentVariable("QUARANTINE_DATA", QDir::homePath()));
    dialog.selectFile(statistics ? "Статистика.csv" : "Объекты.csv");
    if (!dialog.exec()) return;
    try {
        QString path = dialog.selectedFiles().first();
        require(path.endsWith(".csv",Qt::CaseInsensitive), "Выберите файл с расширением .csv");
        writeCsv(path,rows,statistics);
        QMessageBox::information(parent,"Экспорт","Таблица сохранена.");
    } catch (const exception &e) { showError(parent,e); }
}
