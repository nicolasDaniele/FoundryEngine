#include "ViewportWidget.h"

#include <algorithm>

#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QDebug>
#include <QOpenGLContext>
#include <QOpenGLDebugLogger>
#include <QOpenGLFunctions>

#include "DemoScene.h"
#include "EngineInterfaces/IGraphics.h"
#include "EngineInterfaces/IPhysics.h"
#include "QtInputMapping.h"

namespace
{
// Same size as the old GLFW window. Fixed for now: IGraphics has no way to
// change the projection aspect yet (see resizeGL below).
constexpr int kViewportWidth = 960;
constexpr int kViewportHeight = 600;

// A long stall (window drag, breakpoint) must not turn into a huge physics step.
constexpr float kMaxFrameTime = 0.1f;

// Replacement for glfwGetProcAddress. The engine calls it while loading GL
// functions inside GetGraphicsEngine(), so a context must be current then.
void* LoadGLFunction(const char* name)
{
    QOpenGLContext* context = QOpenGLContext::currentContext();
    return context ? reinterpret_cast<void*>(context->getProcAddress(name)) : nullptr;
}
}

ViewportWidget::ViewportWidget(QWidget* parent)
    : QOpenGLWidget(parent)
{
    setFixedSize(kViewportWidth, kViewportHeight);
    setFocusPolicy(Qt::StrongFocus); // needed to receive key events
    // Mouse tracking stays OFF: mouseMoveEvent only fires while a button is held,
    // which is exactly when we orbit. It also avoids the old "firstMouse" jump.
}

ViewportWidget::~ViewportWidget()
{
    // The engines own GL resources, so the context must be current while they
    // are destroyed. Same order as the old main(): scene, graphics, physics.
    makeCurrent();
    m_scene.reset();
    if (m_graphics) DestroyGraphicsEngine(m_graphics);
    if (m_physics)  DestroyPhysicsEngine(m_physics);
    doneCurrent();
}

void ViewportWidget::Fail(const QString& reason)
{
    emit initializationFailed(reason);
}

void ViewportWidget::initializeGL()
{
    // Qt makes the context current before calling this, so engine creation is safe here.
    QOpenGLFunctions* gl = context()->functions();

#ifndef NDEBUG
    // Debug builds: forward every OpenGL error/warning (including the ones the
    // engine causes) to the Application Output pane. Needs a debug context,
    // requested in main.cpp.
    m_glLogger = new QOpenGLDebugLogger(this);
    if (m_glLogger->initialize())
    {
        connect(m_glLogger, &QOpenGLDebugLogger::messageLogged, this,
                [](const QOpenGLDebugMessage& message) { qWarning().noquote() << "[GL]" << message.message(); });
        m_glLogger->startLogging(QOpenGLDebugLogger::SynchronousLogging);
    }
    else
        qWarning() << "[GL] debug logger unavailable";
#endif
    qInfo().noquote() << "[GL] version  :" << reinterpret_cast<const char*>(gl->glGetString(GL_VERSION));
    qInfo().noquote() << "[GL] renderer :" << reinterpret_cast<const char*>(gl->glGetString(GL_RENDERER));
    qInfo().noquote() << "[GL] GLSL     :" << reinterpret_cast<const char*>(gl->glGetString(GL_SHADING_LANGUAGE_VERSION));

    const qreal dpr = devicePixelRatioF(); // the engine works in physical pixels

    CameraParams cameraParams;
    cameraParams.fieldOfView = 45.0f;
    cameraParams.width = static_cast<int>(kViewportWidth * dpr);
    cameraParams.height = static_cast<int>(kViewportHeight * dpr);
    cameraParams.nearPlane = 0.1f;
    cameraParams.farPlane = 100.0f;
    cameraParams.position = Vec3(-40.0f, 10.0f, -10.0f);

    m_graphics = GetGraphicsEngine(cameraParams, &LoadGLFunction);
    if (!m_graphics)
        return Fail(tr("GraphicsEngine is null."));

    m_physics = GetPhysicsEngine();
    if (!m_physics)
        return Fail(tr("PhysicsEngine is null."));

    m_scene = std::make_unique<DemoScene>(m_graphics, m_physics);
    if (!m_scene->Build())
    {
        const QString reason = QString::fromStdString(m_scene->LastError());
        m_scene.reset();
        return Fail(reason);
    }

    m_clock.start();
    m_lastFrameNs = 0;

    // Continuous rendering: request the next frame as soon as this one is
    // presented (vsync is on, so this is paced by the monitor).
    connect(this, &QOpenGLWidget::frameSwapped, this, qOverload<>(&QWidget::update));
}

void ViewportWidget::resizeGL(int /*width*/, int /*height*/)
{
    // TODO(step 1.5): when the viewport becomes resizable, the engine needs to
    // know. IGraphics currently takes width/height only at creation, so add
    // something like `virtual void SetViewportSize(int width, int height) = 0;`
    // (update the projection aspect) and call it here with the physical size:
    //   width * devicePixelRatioF(), height * devicePixelRatioF().
}

void ViewportWidget::paintGL()
{
    if (!m_scene)
        return;

    const qint64 nowNs = m_clock.nsecsElapsed();
    const float frameTime = std::min(static_cast<float>(nowNs - m_lastFrameNs) * 1e-9f, kMaxFrameTime);
    m_lastFrameNs = nowNs;

    m_scene->Update(frameTime, m_input);
    m_input.EndFrame(); // press edges and mouse deltas are per-frame

    m_graphics->Render();
    m_scene->DrawDebug();
    // No swap here: Qt composes the widget's framebuffer and swaps for us.

#ifndef NDEBUG
    // First frames only: read back the center pixel to see what actually ended
    // up in the framebuffer (RGBA), plus any pending GL error.
    if (m_diagFrames < 3)
    {
        ++m_diagFrames;
        QOpenGLFunctions* gl = context()->functions();
        const qreal dpr = devicePixelRatioF();
        unsigned char pixel[4] = {};
        gl->glReadPixels(static_cast<int>(width() * dpr / 2), static_cast<int>(height() * dpr / 2),
                         1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        qInfo() << "[GL] frame" << m_diagFrames << "center pixel RGBA ="
                << pixel[0] << pixel[1] << pixel[2] << pixel[3]
                << " glGetError =" << gl->glGetError();
    }
#endif
}

void ViewportWidget::keyPressEvent(QKeyEvent* event)
{
    if (const auto key = KeyFromQt(event->key()))
    {
        if (!event->isAutoRepeat())
            m_input.SetKey(*key, true);
        event->accept();
        return;
    }
    QOpenGLWidget::keyPressEvent(event);
}

void ViewportWidget::keyReleaseEvent(QKeyEvent* event)
{
    if (const auto key = KeyFromQt(event->key()))
    {
        // Auto-repeat also generates fake release events; ignore them.
        if (!event->isAutoRepeat())
            m_input.SetKey(*key, false);
        event->accept();
        return;
    }
    QOpenGLWidget::keyReleaseEvent(event);
}

void ViewportWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
    {
        setFocus();
        m_lastMousePos = event->position();
        m_input.SetMouseButton(MouseButton::Left, true);
    }
    QOpenGLWidget::mousePressEvent(event);
}

void ViewportWidget::mouseMoveEvent(QMouseEvent* event)
{
    const QPointF pos = event->position();
    // Y is flipped: dragging UP gives a positive delta (what CameraOrbit expects).
    m_input.AddMouseDelta(static_cast<float>(pos.x() - m_lastMousePos.x()),
                          static_cast<float>(m_lastMousePos.y() - pos.y()));
    m_lastMousePos = pos;
}

void ViewportWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
        m_input.SetMouseButton(MouseButton::Left, false);
    QOpenGLWidget::mouseReleaseEvent(event);
}

void ViewportWidget::focusOutEvent(QFocusEvent* event)
{
    // A key released while another widget has focus would otherwise stay "down".
    m_input.Reset();
    QOpenGLWidget::focusOutEvent(event);
}