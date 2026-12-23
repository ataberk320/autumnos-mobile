#include <QGuiApplication>
#include <QQmlEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQuickRenderControl>
#include <QQuickRenderTarget>
#include <QSGRendererInterface>
#include <QImage>
#include <QTimer>
#include <QSocketNotifier>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QDir>
#include <QProcess>
#include <QFileInfo>
#include <QFileInfoList>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QByteArray>
#include <QStringList>
#include <QDebug>
#include <QHash>
#include <QFontDatabase>
#include <QSettings>
#include <cstring>
#include <cstdio>
#include <csignal>
#include <unistd.h>
#include <sys/socket.h>

#include "Sooraavali.h"

extern "C" {
    void ldinit();
    void cleanup();
    #include "AutixSurf.h"
    #include "libatmchtn.h"
    #include "SymbolTable/table.h"
    extern SYM_TAB *symb;
}

static ChatTunnel *notifyTunnel = nullptr;
static int sigPipeFds[2] = {-1, -1};

static void filesSignalHandler(int)
{
    if (sigPipeFds[1] >= 0) {
        char byte = 1;
        ssize_t unused = write(sigPipeFds[1], &byte, 1);
        (void)unused;
    }
}

static void sendFilesError(const QString &message)
{
    if (!notifyTunnel || !symb || !symb->tun || !symb->tun->Send)
        return;

    QByteArray payload = QByteArray("ERROR|Files|") + message.toUtf8();
    symb->tun->Send(notifyTunnel, payload.constData());
}

static void filesMessageHandler(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    if (type == QtCriticalMsg || type == QtFatalMsg)
        sendFilesError(message);
    fprintf(stderr, "%s\n", message.toUtf8().constData());
}

static constexpr int ICON_ROLE = Qt::UserRole + 1;
static constexpr int PATH_ROLE = Qt::UserRole + 2;

static void populateDirectory(
    QStandardItem *parent,
    const QString &path,
    int depth)
{
    if (depth < 0)
        return;

    QDir dir(path);

    QFileInfoList entries = dir.entryInfoList(
        QDir::AllEntries |
        QDir::NoDotAndDotDot |
        QDir::NoSymLinks,
        QDir::DirsFirst | QDir::Name
    );

    int count = 0;

    for (const QFileInfo &info : entries) {
        if (++count > 200)
            break;

        auto *item = new QStandardItem(info.fileName());

    item->setEditable(false);

    QString iconPath = info.isDir()
        ? "qrc:/Sooraavali/folder.png"
        : "qrc:/Sooraavali/file.png";

    item->setData(iconPath, ICON_ROLE);
        item->setData(info.absoluteFilePath(), PATH_ROLE);

        parent->appendRow(item);

        if (info.isDir() && depth > 0)
            populateDirectory(item, info.absoluteFilePath(), depth - 1);
    }
}

static void dispatchInput(
    QQuickWindow *window,
    const QString &message)
{
    if (!window)
        return;

    QStringList fields = message.split(' ');

    if (fields.isEmpty())
        return;

    if (fields[0] == "M" && fields.size() == 4) {
        bool okX = false;
        bool okY = false;
        bool okType = false;

        int x = fields[1].toInt(&okX);
        int y = fields[2].toInt(&okY);
        int type = fields[3].toInt(&okType);

        if (!okX || !okY || !okType)
            return;

        QPointF pos(x, y);

        if (type == 0) {
            QMouseEvent event(
                QEvent::MouseMove,
                pos, pos, pos,
                Qt::NoButton,
                Qt::NoButton,
                Qt::NoModifier
            );
            QCoreApplication::sendEvent(window, &event);
        }
        else if (type == 1) {
            QMouseEvent event(
                QEvent::MouseButtonPress,
                pos, pos, pos,
                Qt::LeftButton,
                Qt::LeftButton,
                Qt::NoModifier
            );
            QCoreApplication::sendEvent(window, &event);
        }
        else if (type == 2) {
            QMouseEvent event(
                QEvent::MouseButtonRelease,
                pos, pos, pos,
                Qt::LeftButton,
                Qt::NoButton,
                Qt::NoModifier
            );
            QCoreApplication::sendEvent(window, &event);
        }
    }
    else if (fields[0] == "K" && fields.size() == 5) {
        bool okType = false;
        bool okKey = false;
        bool okRepeat = false;

        int type = fields[1].toInt(&okType);
        int key = fields[2].toInt(&okKey);
        bool repeat = fields[3].toInt(&okRepeat) != 0;

        if (!okType || !okKey || !okRepeat)
            return;

        QByteArray text = QByteArray::fromHex(
            fields[4].toLatin1()
        );

        QEvent::Type eventType =
            type == 1 ? QEvent::KeyPress : QEvent::KeyRelease;

        QKeyEvent event(
            eventType,
            key,
            Qt::NoModifier,
            QString::fromUtf8(text),
            repeat,
            1
        );

        QCoreApplication::sendEvent(window, &event);
    }
}

static QString resolveThemeFontFamily()
{
    static const char *const fontFiles[] = {
        "/usr/share/fonts/truetype/autumnos/DroidSans.ttf",
        "/usr/share/fonts/truetype/autumnos/Schoolbell-Regular.ttf",
        "/usr/share/fonts/truetype/autumnos/CaveatBrush-Regular.ttf",
        "/usr/share/fonts/truetype/autumnos/Roboto-Regular.ttf"
    };

    for (const char *path : fontFiles) {
        QFontDatabase::addApplicationFont(QString::fromLatin1(path));
    }

    QSettings config("/etc/sys.conf", QSettings::IniFormat);
    config.setFallbacksEnabled(false);
    const QString theme = config.value("Theme", "Autumn").toString();

    if (theme == "Jelly")
        return QStringLiteral("Schoolbell");
    if (theme == "Camping")
        return QStringLiteral("Caveat Brush");
    if (theme == "Flatty")
        return QStringLiteral("Roboto");
    return QStringLiteral("Droid Sans");
}

int main(int argc, char *argv[])
{
    qputenv("QT_QUICK_BACKEND", "software");

    QQuickWindow::setGraphicsApi(
        QSGRendererInterface::Software
    );

    QGuiApplication app(argc, argv);

    if (argc < 5) {
        qCritical() << "Usage: files x y width height";
        return 1;
    }

    bool ok[4] = {};
    int x = QString(argv[1]).toInt(&ok[0]);
    int y = QString(argv[2]).toInt(&ok[1]);
    int width = QString(argv[3]).toInt(&ok[2]);
    int height = QString(argv[4]).toInt(&ok[3]);

    if (!ok[0] || !ok[1] || !ok[2] || !ok[3] ||
        width <= 0 || height <= 0) {
        qCritical() << "Invalid Files geometry";
        return 1;
    }

    ldinit();

    if (symb && symb->tun && symb->tun->Connect)
        notifyTunnel = symb->tun->Connect("sysui_notify");

    if (!notifyTunnel)
        qWarning() << "Files: notification tunnel unavailable";

    qInstallMessageHandler(filesMessageHandler);

    if (!symb || !symb->asf ||
        !symb->asf->SpawnLayer ||
        !symb->asf->DestroyLayer) {
        qCritical() << "AutixSurf API unavailable";
        cleanup();
        return 1;
    }

    int surfaceFd = -1;
    int layerId = -1;
    uint32_t *pixels = nullptr;

    layerId = symb->asf->SpawnLayer(
        &surfaceFd,
        &pixels,
        x, y,
        width, height,
        1, APP
    );

    if (layerId < 0 || !pixels) {
        qCritical() << "Files APP layer creation failed";
        cleanup();
        return 1;
    }

    QQmlEngine engine;


    engine.addImportPath("/usr/lib/qt6/qml");
    engine.addImportPath("/usr/qml");
    engine.addImportPath(":/");
    engine.addImportPath("qrc:/qt/qml");

    Sooraavali::initialize(&engine);

    QStandardItemModel model;

    QHash<int, QByteArray> roles;
    roles[Qt::DisplayRole] = "display";
    roles[ICON_ROLE] = "icon";
    roles[PATH_ROLE] = "path";
    model.setItemRoleNames(roles);

    QString rootPath = "/";

    auto *rootItem = new QStandardItem("Root");
    rootItem->setEditable(false);
    rootItem->setData("qrc:/Sooraavali/folder.png", ICON_ROLE);
    rootItem->setData(rootPath, PATH_ROLE);

    model.appendRow(rootItem);
    populateDirectory(rootItem, rootPath, 2);

    QQuickRenderControl renderControl;
    QQuickWindow window(&renderControl);

    QImage frame(
        width,
        height,
        QImage::Format_ARGB32_Premultiplied
    );

    frame.fill(Qt::transparent);

    window.setGeometry(0, 0, width, height);
    window.setColor(Qt::transparent);

    window.setRenderTarget(
        QQuickRenderTarget::fromPaintDevice(&frame)
    );

    QObject *treeObject = Sooraavali::drawTreeView();

    QQuickItem *tree = qobject_cast<QQuickItem *>(treeObject);

    if (!tree) {
        qCritical() << "TreeView creation failed";
        Sooraavali::destroy(treeObject);
        symb->asf->DestroyLayer(layerId);
        cleanup();
        return 1;
    }

    tree->setParentItem(window.contentItem());
    tree->setSize(QSizeF(width, height));
    tree->setProperty("fontFamily", resolveThemeFontFamily());
    tree->setProperty(
        "model",
        QVariant::fromValue(
            static_cast<QObject *>(&model)
        )
    );

    window.show();
    window.requestActivate();


    QByteArray inputBuffer;
    bool closing = false;

    auto startFadeOutAndQuit = [&]() {
        if (closing)
            return;
        closing = true;
        tree->setProperty("closing", true);
        QTimer::singleShot(260, &app, &QCoreApplication::quit);
    };

    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sigPipeFds) == 0) {
        auto *sigNotifier = new QSocketNotifier(sigPipeFds[0], QSocketNotifier::Read, &app);
        QObject::connect(sigNotifier, &QSocketNotifier::activated, &app, [&](QSocketDescriptor, QSocketNotifier::Type) {
            char tmp[16];
            ssize_t r = read(sigPipeFds[0], tmp, sizeof(tmp));
            (void)r;
            app.quit();
        });
        std::signal(SIGTERM, filesSignalHandler);
        std::signal(SIGINT, filesSignalHandler);
    }

    QSocketNotifier inputNotifier(
        STDIN_FILENO,
        QSocketNotifier::Read,
        &app
    );

    QObject::connect(
        &inputNotifier,
        &QSocketNotifier::activated,
        &app,
        [&](QSocketDescriptor, QSocketNotifier::Type) {
            char buffer[4096];

            ssize_t bytes = read(
                STDIN_FILENO,
                buffer,
                sizeof(buffer)
            );

            if (bytes <= 0) {
                inputNotifier.setEnabled(false);
                startFadeOutAndQuit();
                return;
            }

            inputBuffer.append(buffer, bytes);

            int newline = -1;

            while ((newline = inputBuffer.indexOf('\n')) >= 0) {
                QString message = QString::fromUtf8(
                    inputBuffer.left(newline)
                );

                inputBuffer.remove(0, newline + 1);

                if (message == QLatin1String("Q")) {
                    startFadeOutAndQuit();
                    continue;
                }

                dispatchInput(&window, message);
            }
        }
    );

    QTimer renderTimer;

    QObject::connect(
        &renderTimer,
        &QTimer::timeout,
        &app,
        [&]() {
            QString activatedPath = tree->property("activatedPath").toString();
            if (!activatedPath.isEmpty()) {
                tree->setProperty("activatedPath", QString());
                QFileInfo info(activatedPath);
                if (info.isFile() && info.suffix().compare("atm", Qt::CaseInsensitive) == 0) {
                    if (!QProcess::startDetached("/usr/apps/pkginstaller", QStringList() << QString::number(x) << QString::number(y) << QString::number(width) << QString::number(height) << info.absoluteFilePath()))
                        sendFilesError("Package Installer could not be started");
                }
            }
            renderControl.polishItems();

            if (renderControl.sync()) {
                renderControl.render();

                for (int row = 0; row < height; row++) {
                    memcpy(
                        pixels + (size_t)row * width,
                        frame.constScanLine(row),
                        (size_t)width * sizeof(uint32_t)
                    );
                }
            }
        }
    );

    renderControl.polishItems();

    if (renderControl.sync()) {
        renderControl.render();
        for (int row = 0; row < height; row++) {
            memcpy(
                pixels + (size_t)row * width,
                frame.constScanLine(row),
                (size_t)width * sizeof(uint32_t)
            );
        }
    }

    renderTimer.start(16);


    int result = app.exec();

    renderTimer.stop();
    renderControl.invalidate();


    Sooraavali::destroy(treeObject);

    if (symb && symb->asf && symb->asf->DestroyLayer)
        symb->asf->DestroyLayer(layerId);

    cleanup();

    return result;
}
