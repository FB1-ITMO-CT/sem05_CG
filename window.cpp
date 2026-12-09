#include "window.h"
#include "opengl_functions.h"

#include <array>
#include <iostream>

#include <QLabel>
#include <QGuiApplication>

QOpenGLExtraFunctions *OpenGLExtraFunctions;

Window::Window()
{
    // Add label for FPS
    auto* fpsLabel = new QLabel("FPS: 0", this);
    fpsLabel->setStyleSheet("QLabel { color: white; }");
    fpsLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    fpsLabel->adjustSize();
    fpsLabel->move(0, 0);
    fpsLabel->raise();

    connect(this, &Window::fpsUpdated, [fpsLabel](double fps) {
        fpsLabel->setText(QString("FPS: %1").arg(fps, 0, 'f', 0));
        fpsLabel->adjustSize();
    });
}

Window::~Window()
{
}

void Window::onInit()
{
    OpenGLExtraFunctions = QOpenGLContext::currentContext()->extraFunctions();

    {
        auto &Prog {MainModel.Program.emplace()};

        Prog.addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/template.vs");
        Prog.addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaders/template.fs");
        if (!Prog.link()) {
            qDebug() << "Ошибка линковки:" << Prog.log();
        }
    }

    {
        auto &Model {MainModel.Model.emplace()};

        // models/christmas_village.glb
        // models/coliseum.glb
        // models/portal_gun.glb
        int result = GltfLoader().loadModel(Model, ":/models/portal_gun.glb");

        if (result != 0) {
            qDebug() << "Ошибка загрузки модели";
        }

        Model.translateToCoordinates(0.0, 0.0, 0.0);
        Model.fitToBoundingBox(1.0, 1.0, 1.0);
        Model.onInit(*MainModel.Program);
    }

    MainModel.Transform.setToIdentity();

    Effect_NOAO.emplace("noao");
    Effect_NoAOFilter.emplace("no_aofilter");

    Light_Ambient.emplace("light_ambient");

    PostProc_NOAA.emplace("noaa");

    Timer.start();
}

void Window::onRender()
{
    {
        double OldTime = Time;
        Time = Timer.nsecsElapsed() / 1'000'000'000.0;
        DeltaTime = Time - OldTime;
    }

    {
        const double pressedW     = PressedKeys.contains(Qt::Key_W)     ? 1.0 : 0.0;
        const double pressedS     = PressedKeys.contains(Qt::Key_S)     ? 1.0 : 0.0;
        const double pressedD     = PressedKeys.contains(Qt::Key_D)     ? 1.0 : 0.0;
        const double pressedA     = PressedKeys.contains(Qt::Key_A)     ? 1.0 : 0.0;
        const double pressedShift = PressedKeys.contains(Qt::Key_Shift) ? 1.0 : 0.0;
        const double pressedSpace = PressedKeys.contains(Qt::Key_Space) ? 1.0 : 0.0;

        const double DiffFw = pressedW     - pressedS;
        const double DiffR  = pressedD     - pressedA;
        const double DiffV  = pressedSpace - pressedShift;

        if (DiffFw || DiffR || DiffV)
            Camera.Move(DiffFw * 8, DiffR * 8, DiffV * 8, DeltaTime);
    }

    /* Deferred render pass */
    FBO_DefferedRender.BindAsDst(true);
    {
        MainModel.Program->bind();
        MainModel.Program->setUniformValue(1, Camera.GetWorld());
        if (animated_)
            MainModel.Program->setUniformValue(4, QVector3D(std::sinf(Time * 2.0f), -0.5f, 0.0f));
        MainModel.Program->setUniformValue(5, QVector3D(1.0f, 1.0f, 0.8f));
        MainModel.Program->setUniformValue(6, Camera.GetPosition());

        MainModel.Model->onRender(*MainModel.Program, MainModel.Transform);
    }
    UnbindFBO();
    UnbindTextures();

    /* SSAO pass */
    FBO_SSAO.BindAsDst(true);
    FBO_DefferedRender.BindAsSrc(2, 0);
    FBO_DefferedRender.BindAsSrc(3, 1);
    {
        auto &Prog {Effect_NOAO->Setup()};
        Effect_NOAO->Execute();
    }
    UnbindFBO();
    UnbindTextures();

    /* SSAO filtering pass */
    FBO_AOFilter.BindAsDst(true);
    FBO_SSAO.BindAsSrc(0, 0);
    {
        auto &Prog {Effect_NoAOFilter->Setup()};
        Prog.setUniformValue(0, 0);
        Effect_NoAOFilter->Execute();
    }
    UnbindFBO();
    UnbindTextures();

    /* Light pass */
    FBO_Lighting.BindAsDst(true);
    FBO_DefferedRender.BindAsSrc(0, 0);
    FBO_DefferedRender.BindAsSrc(1, 1);
    FBO_DefferedRender.BindAsSrc(2, 2);
    FBO_DefferedRender.BindAsSrc(3, 3);
    FBO_AOFilter.BindAsSrc(0, 4);
    {
        OpenGLExtraFunctions->glBlendFunc(GL_ONE, GL_ONE);
        {
            auto &Prog {Light_Ambient->Setup()};
            Prog.setUniformValue(0, 0);
            Prog.setUniformValue(4, 4);
            Light_Ambient->Execute();
        }
        OpenGLExtraFunctions->glBlendFunc(GL_ONE, GL_ZERO);
    }
    UnbindFBO();
    UnbindTextures();

    /* AA/copy - final pass */
    // default FBO
    FBO_Lighting.BindAsSrc(0, 0);
    {
        auto &Prog {PostProc_NOAA->Setup()};
        Prog.setUniformValue(0, 0);
        PostProc_NOAA->Execute();
    }

    glFinish();

    if (animated_)
        update();
}

void Window::onResize(const size_t width, const size_t height)
{
    // Configure viewport
    glViewport(0, 0, static_cast<GLint>(width), static_cast<GLint>(height));

    // Configure matrix
    Camera.Resize(width, height);

    // Re-create frame buffers
    FBO_DefferedRender.Resize(width, height);
    FBO_SSAO.Resize(width, height);
    FBO_AOFilter.Resize(width, height);
    FBO_Lighting.Resize(width, height);
}

void Window::keyPressEvent(QKeyEvent *Event)
{
    if (Event->isAutoRepeat())
        return;

    switch (Event->key()) {
    case Qt::Key_W:
    case Qt::Key_A:
    case Qt::Key_S:
    case Qt::Key_D:
    case Qt::Key_Shift:
    case Qt::Key_Space:
        PressedKeys.insert(Event->key());
        break;
    default:
        QWidget::keyPressEvent(Event);
    }
}

void Window::keyReleaseEvent(QKeyEvent *Event)
{
    if (Event->isAutoRepeat())
        return;

    if (auto It {PressedKeys.find(Event->key())}; It != PressedKeys.end())
        PressedKeys.erase(It);
    else
        QWidget::keyReleaseEvent(Event);
}

void Window::mousePressEvent(QMouseEvent *Event)
{
    switch (Event->button()) {
    case Qt::MouseButton::LeftButton:
        PressedKeys.insert(Event->button());
        break;
    default:
        QOpenGLWidget::mousePressEvent(Event);
    }
}

void Window::mouseReleaseEvent(QMouseEvent *Event)
{
    if (auto It {PressedKeys.find(Event->button())}; It != PressedKeys.end())
    {
        MouseMoveState = false;
        PressedKeys.erase(It);
    }
    else
        QWidget::mouseReleaseEvent(Event);
}

void Window::mouseMoveEvent(QMouseEvent *Event)
{
    auto NewPos = Event->globalPos();

    if (LastMousePos != LastMousePos || !MouseMoveState) // Evil trickery
    {
        LastMousePos = NewPos;
        MouseMoveState = true;
        return;
    }

    if (PressedKeys.contains(Qt::MouseButton::LeftButton))
    {
        auto Diff = NewPos - LastMousePos;
        Camera.Rotate(-Diff.rx(), -Diff.ry());

        QCursor::setPos(LastMousePos.toPoint());
        return;
    }

    // LastMousePos = NewPos;

    QOpenGLWidget::mouseMoveEvent(Event);
}

void Window::wheelEvent(QWheelEvent *Event)
{
    // TODO

    QOpenGLWidget::wheelEvent(Event);
}
