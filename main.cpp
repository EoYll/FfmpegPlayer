#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "src/playercontroller.h"
#include<QSurfaceFormat>
int main(int argc, char *argv[]) {
    // qputenv("QSG_RENDER_LOOP","basic");
    // qputenv("QT_LOGGING_RULES","qt.scenegraph.general=true");
    //qputenv("QT_QUICK_BACKEND","opengl");
    // qputenv("QSG_VSYNC","1");
    // qputenv("QT_OPENGL","angle");
    // qputenv("QT_ANGLE_PLATFORM","d3d11");
    QGuiApplication app(argc, argv);
    // QSurfaceFormat format;
    // format.setSwapInterval(1);
    // format.setRenderableType(QSurfaceFormat::OpenGL);
    // format.setProfile(QSurfaceFormat::CoreProfile);
    // format.setVersion(3,3);
    // QSurfaceFormat::setDefaultFormat(format);

    // 设置应用信息
    app.setApplicationName("FFmpeg Video Player");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("YourCompany");

    // 注册C++类型到QML
    qmlRegisterType<PlayerController>("PlayerController", 1, 0, "PlayerController");

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("FfmpegPlayer", "Main");
    return app.exec();
}
