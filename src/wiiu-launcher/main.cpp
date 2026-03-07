#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "gamemanager.h"
#include "cemubackend.h"

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "eglfs");
    qputenv("QT_QPA_EGLFS_ALWAYS_SET_MODE", "1");
    
    QGuiApplication app(argc, argv);
    
    app.setApplicationName("CafeOS Wii U Launcher");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("CafeOS");
    
    // Initialize game manager
    GameManager gameManager;
    
    // Initialize Cemu backend
    CemuBackend cemuBackend;
    
    // Create QML engine
    QQmlApplicationEngine engine;
    
    // Expose to QML
    engine.rootContext()->setContextProperty("gameManager", &gameManager);
    engine.rootContext()->setContextProperty("cemuBackend", &cemuBackend);
    
    // Load main QML
    const QUrl url(QStringLiteral("qrc:/qml/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [url](QObject *obj, const QUrl &objUrl) {
        if (!obj && url == objUrl)
            QCoreApplication::exit(-1);
    }, Qt::QueuedConnection);
    
    engine.load(url);
    
    return app.exec();
}
