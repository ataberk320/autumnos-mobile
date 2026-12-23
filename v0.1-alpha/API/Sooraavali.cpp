#include "../include/Sooraavali.h"

#include <QQmlEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QUrl>
#include <QDebug>
#include <QResource>

static void initSooraavaliResources()
{
    Q_INIT_RESOURCE(Sooraavali);
}

namespace Sooraavali {

static QQmlEngine *qmlEngine = nullptr;

void initialize(QQmlEngine *engine)
{
    qmlEngine = engine;

    if (!qmlEngine)
        return;

    initSooraavaliResources();
    qmlEngine->addImportPath("qrc:/");
}

static QObject *createWidget(const QString &name, QObject *parent)
{
    if (!qmlEngine) {
        qWarning() << "Sooraavali: QML engine is not initialized";
        return nullptr;
    }

    QQmlComponent component(
        qmlEngine,
        QUrl("qrc:/Sooraavali/" + name + ".qml")
    );

    if (component.isError()) {
        qWarning() << "Sooraavali:" << component.errors();
        return nullptr;
    }

    QObject *object = component.create();

    if (!object) {
        qWarning() << "Sooraavali:" << component.errors();
        return nullptr;
    }

    if (auto *item = qobject_cast<QQuickItem *>(object)) {
        if (auto *parentItem = qobject_cast<QQuickItem *>(parent))
            item->setParentItem(parentItem);
        else if (parent)
            object->setParent(parent);
    } else if (parent) {
        object->setParent(parent);
    }

    return object;
}

QObject *drawButton(QObject *parent) { return createWidget("UI_Button", parent); }
QObject *drawCheckBox(QObject *parent) { return createWidget("UI_CheckBox", parent); }
QObject *drawExpList(QObject *parent) { return createWidget("UI_ExpList", parent); }
QObject *drawList(QObject *parent) { return createWidget("UI_List", parent); }
QObject *drawMiniList(QObject *parent) { return createWidget("UI_MiniList", parent); }
QObject *drawRadioButton(QObject *parent) { return createWidget("UI_RadioButton", parent); }
QObject *drawSlider(QObject *parent) { return createWidget("UI_Slider", parent); }
QObject *drawTab(QObject *parent) { return createWidget("UI_Tab", parent); }
QObject *drawTextBox(QObject *parent) { return createWidget("UI_TextBox", parent); }
QObject *drawTreeView(QObject *parent) { return createWidget("UI_TreeView", parent); }

void destroy(QObject *object)
{
    delete object;
}

}
