#pragma once

#include <memory>

#include <QElapsedTimer>
#include <QOpenGLWidget>
#include <QPointF>
#include <QString>

#include "InputState.h"

class QOpenGLDebugLogger;
class IGraphics;
class IPhysics;
class DemoScene;

/// The 3D viewport: a QOpenGLWidget that owns the engine instances and drives
/// them once per repaint. It replaces the GLFW window + main loop of App.cpp.
class ViewportWidget : public QOpenGLWidget
{
    Q_OBJECT

public:
    explicit ViewportWidget(QWidget* parent = nullptr);
    ~ViewportWidget() override;

signals:
    /// Emitted when the engines or the scene couldn't be created.
    void initializationFailed(const QString& reason);

protected:
    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void paintGL() override;

    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    void Fail(const QString& reason);

    IGraphics* m_graphics = nullptr;
    IPhysics* m_physics = nullptr;
    std::unique_ptr<DemoScene> m_scene;

    InputState m_input;
    QPointF m_lastMousePos;

    QElapsedTimer m_clock;
    qint64 m_lastFrameNs = 0;

    // Debug-build diagnostics (see initializeGL / paintGL).
    QOpenGLDebugLogger* m_glLogger = nullptr;
    int m_diagFrames = 0;
};