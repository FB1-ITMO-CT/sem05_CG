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
    program_.reset();
}

void Window::onInit()
{
    OpenGLExtraFunctions = QOpenGLContext::currentContext()->extraFunctions();

    // Configure shaders
    program_ = std::make_unique<QOpenGLShaderProgram>(this);
    program_->addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/template.vs");
    program_->addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaders/template.fs");
    if (!program_->link()) {
        qDebug() << "Ошибка линковки:" << program_->log();
    }
    program_->bind();

    // models/christmas_village.glb
    // models/coliseum.glb
    // models/portal_gun.glb

    gltfmodel_ = std::make_unique<GltfModel>();
    GltfLoader loader = GltfLoader();
    int result = loader.loadModel(*gltfmodel_, ":/models/portal_gun.glb");
    if (result != 0) {
        qDebug() << "Ошибка загрузки модели";
    }

    gltfmodel_->translateToCoordinates(0.0, 0.0, 0.0);
    gltfmodel_->fitToBoundingBox(1.0, 1.0, 1.0);
    gltfmodel_->onInit(*program_);

    // Configure uniforms
    program_->setUniformValue(5, QVector3D(1.0f, 1.0f, 0.8f));

    // Start timer for animation (if needed)
    Timer.start();

    // Еnable depth test and face culling
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    // Clear all FBO buffers
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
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

    FBO_DefferedRender.BindAsDst();

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    model_.setToIdentity();
    // model_.translate(0, 0, -1.5);
    // model_.rotate(90, 1, 0, 0);

    // Bind shader program
    program_->bind();

    // Update uniform values
    program_->setUniformValue(1, Camera.GetWorld());

    program_->setUniformValue(6, Camera.GetPosition());

    if (animated_) {
        float lightXPos_ = std::sin(Time * 2.0f);
        program_->setUniformValue(4, QVector3D(lightXPos_, -0.5f, 0.0f));
    }

    program_->release();

    gltfmodel_->onRender(*program_, model_);

    UnbindFBO();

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
    FBO_SSAO_Filter.Resize(width, height);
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
