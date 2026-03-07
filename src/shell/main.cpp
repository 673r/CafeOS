#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QFont>
#include <QFontDatabase>
#include "shellcontroller.h"

int main(int argc, char *argv[])
{
    // Set Qt platform to EGLFS (direct framebuffer rendering)
    qputenv("QT_QPA_PLATFORM", "eglfs");
    qputenv("QT_QPA_EGLFS_ALWAYS_SET_MODE", "1");
    
    QGuiApplication app(argc, argv);
    
    // Application metadata
    app.setApplicationName("CafeOS");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("CafeOS");
    
    // Set default font
    QFont font = app.font();
    font.setFamily("Liberation Sans");
    font.setPointSize(14);
    app.setFont(font);
    
    // Create shell controller
    ShellController shellController;
    
    // Create QML engine
    QQmlApplicationEngine engine;
    
    // Expose controller to QML
    engine.rootContext()->setContextProperty("shellController", &shellController);
    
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
