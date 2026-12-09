#pragma once

#include "gltfloader/gltfloader.h"
#include "openglwidget.h"

#include "camera.hpp"
#include "frame_buffer.hpp"

#include <set>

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

    std::set<int> PressedKeys;

    QMatrix4x4 model_;
    camera Camera;

    std::unique_ptr<GltfModel> gltfmodel_;

    QOpenGLBuffer vbo_{QOpenGLBuffer::Type::VertexBuffer};
    QOpenGLBuffer ibo_{QOpenGLBuffer::Type::IndexBuffer};
    QOpenGLVertexArrayObject vao_;

    std::unique_ptr<QOpenGLShaderProgram> program_;

    /* Pipeline:
     *
     * Model(s)
     *  |     |
     *  v     |
     * SSAO   |
     *  |     |
     *  v     |
     * Filter |
     *  |     |
     *  v     v
     * Lighting
     *  |
     *  v
     * FXAA
     *  |
     *  v
     * Screen
     */
    frame_buffer
        /* 1. Albedo - 3x 8 bit (UNorm)
         * 2. Metallic/roughness - 2x 8 bit (UNorm)
         * 3. Encoded normal - 2x 16 bit (SNorm)
         *
         * Position is restored from depth
         */
        FBO_DefferedRender {{gl_format::RGB8_UNorm, gl_format::RG8_UNorm, gl_format::RG16_SNorm}, true},
        /* 1. Ambient light coefficient - 1x 16 bit (UNorm)
         */
        FBO_SSAO {{gl_format::R16_UNorm}},
        FBO_SSAO_Filter {{gl_format::R16_UNorm}},
        /* 1. Color - 3x 10 bit (UNorm)
         */
        FBO_Lighting {{gl_format::RGB10A2}};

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
