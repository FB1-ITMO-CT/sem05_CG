#pragma once

#include "gltfloader/gltfloader.h"
#include "openglwidget.h"

#include "camera.hpp"

#include <QElapsedTimer>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QWindow>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QWheelEvent>

class Window : public OpenGLWidget
{
    Q_OBJECT

public:
    Window();
    ~Window();

    void onInit() override;
    void onRender() override;
    void onResize(size_t width, size_t height) override;

private:
    QElapsedTimer Timer;
    double Time, DeltaTime;

    QSet<int> PressedKeys;

    QMatrix4x4 model_;
    camera Camera;

    std::unique_ptr<GltfModel> gltfmodel_;

    QOpenGLBuffer vbo_{QOpenGLBuffer::Type::VertexBuffer};
    QOpenGLBuffer ibo_{QOpenGLBuffer::Type::IndexBuffer};
    QOpenGLVertexArrayObject vao_;

    std::unique_ptr<QOpenGLShaderProgram> program_;

    bool animated_ = true;

public:
    void keyPressEvent(QKeyEvent *Event) final;
    void keyReleaseEvent(QKeyEvent *Event) final;

    void mousePressEvent(QMouseEvent *Event) final;
    void mouseReleaseEvent(QMouseEvent *Event) final;

    void mouseMoveEvent(QMouseEvent *Event) final;
    void wheelEvent(QWheelEvent *Event) final;

private:
    QPointF LastMousePos {NAN, NAN};
    bool MouseMoveState = false;
};
