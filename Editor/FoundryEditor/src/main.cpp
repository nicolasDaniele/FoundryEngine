#include <QApplication>
#include <QSurfaceFormat>

#include "MainWindow.h"

int main(int argc, char* argv[])
{
    // The default surface format MUST be set before the QApplication exists:
    // QOpenGLWidget creates its context from it.
    // No version/profile is requested on purpose: like GLFW without window
    // hints, the driver then returns its highest compatibility context, which
    // is what the engine was developed against. The actual version is printed
    // to the Application Output at startup ("[GL] version").
    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    format.setSwapInterval(1); // vsync
#ifndef NDEBUG
    format.setOption(QSurfaceFormat::DebugContext); // enables QOpenGLDebugLogger
#endif
    QSurfaceFormat::setDefaultFormat(format);

    QApplication app(argc, argv);

    MainWindow window;
    window.show();

    return app.exec();
}