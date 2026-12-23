#ifndef SOORAAVALI_H
#define SOORAAVALI_H

#include <QObject>

class QQmlEngine;

namespace Sooraavali {

void initialize(QQmlEngine *engine);

QObject *drawButton(QObject *parent = nullptr);
QObject *drawCheckBox(QObject *parent = nullptr);
QObject *drawExpList(QObject *parent = nullptr);
QObject *drawList(QObject *parent = nullptr);
QObject *drawMiniList(QObject *parent = nullptr);
QObject *drawRadioButton(QObject *parent = nullptr);
QObject *drawSlider(QObject *parent = nullptr);
QObject *drawTab(QObject *parent = nullptr);
QObject *drawTextBox(QObject *parent = nullptr);
QObject *drawTreeView(QObject *parent = nullptr);

void destroy(QObject *object);

}

#endif
