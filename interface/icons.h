#pragma once
#include <QtWidgets>
using namespace std;

enum class Symbol { List, Lock, Chart, Backup, History, Add };

inline QIcon sectionIcon(Symbol symbol) {
    QPixmap image(44,44);
    image.fill(Qt::transparent);
    QPainter pen(&image);
    pen.setRenderHint(QPainter::Antialiasing);
    pen.setPen(Qt::NoPen);
    pen.setBrush(QColor("#eaf2ff"));
    pen.drawRoundedRect(0,0,44,44,12,12);
    pen.setPen(QPen(QColor("#235cbe"),2,Qt::SolidLine,Qt::RoundCap));
    pen.setBrush(Qt::NoBrush);
    switch (symbol) {
    case Symbol::List:
        for (int y : {15,22,29}) {
            pen.drawPoint(13,y);
            pen.drawLine(18,y,31,y);
        }
        break;
    case Symbol::Lock:
        pen.drawRoundedRect(13,20,18,13,3,3);
        pen.drawArc(16,11,12,16,0,180*16);
        pen.drawLine(22,25,22,28);
        break;
    case Symbol::Chart:
        pen.drawLine(12,32,32,32);
        pen.drawLine(15,27,15,20);
        pen.drawLine(22,27,22,12);
        pen.drawLine(29,27,29,16);
        break;
    case Symbol::Backup:
        pen.drawRoundedRect(12,12,20,20,3,3);
        pen.drawLine(13,19,31,19);
        pen.drawLine(19,24,25,24);
        break;
    case Symbol::History:
        pen.drawEllipse(11,11,22,22);
        pen.drawLine(22,15,22,22);
        pen.drawLine(22,22,27,25);
        break;
    case Symbol::Add:
        pen.drawLine(12,22,32,22);
        pen.drawLine(22,12,22,32);
        break;
    }
    return QIcon(image);
}
