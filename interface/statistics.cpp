#include "ui.h"
using namespace std;

class Chart : public QWidget {
    QStringList names;
    vector<int> counts;
    QColor color;
public:
    Chart(QStringList labels, vector<int> values, QColor fill)
        : names(labels), counts(values), color(fill) {
        setMinimumSize(500, names.size()*43);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        int largest = max(1, *max_element(counts.begin(), counts.end()));
        int available = width()-207;
        painter.setPen(Qt::NoPen);
        for (int i = 0; i < names.size(); ++i) {
            int y = i * 43;
            painter.setBrush(QColor("#e2eaf3"));
            painter.drawRoundedRect(151,y+13,available,15,6,6);
            painter.setBrush(color);
            painter.drawRoundedRect(151,y+13,available*counts[i]/largest,15,6,6);
            painter.setPen(QColor("#20334d"));
            painter.drawText(0,y,149,40,Qt::AlignVCenter,names[i]);
            painter.drawText(width()-53,y,53,40,Qt::AlignCenter,QString::number(counts[i]));
            painter.setPen(Qt::NoPen);
        }
    }
};

void showStatistics(QWidget *parent, const vector<Record> &records) {
    QDialog dialog(parent);
    auto *layout = page(dialog, "Статистика угроз", 670, 580);
    Summary summary = summarize(records);
    layout->addWidget(label("Всего объектов: " + QString::number(summary.total), "muted"));
    layout->addWidget(label("По типу угрозы", "subtitle"));
    layout->addWidget(new Chart(types, summary.byType, QColor("#326bd5")));
    layout->addWidget(label("По состоянию", "subtitle"));
    layout->addWidget(new Chart(states, summary.byState, QColor("#118579")));
    auto *save = button("Сохранить сводку", "primary");
    save->setVisible(!qEnvironmentVariableIsSet("REMOTE_DEMO"));
    layout->addWidget(save);
    QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
        saveTable(&dialog, records, true);
    });
    auto *close = button("Закрыть");
    layout->addWidget(close);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}
