#pragma once

#include "gltfloader/gltfloader.h"
#include "openglwidget.h"

#include "camera.hpp"
#include "frame_buffer.hpp"
#include "full_screen_prim.hpp"

#include <set>

#include <QVector2D>

#include <QElapsedTimer>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QWindow>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QWheelEvent>

class QLabel;
class slider_panel;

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

    camera Camera;

    struct model
    {
        QMatrix4x4 Transform;
        std::optional<GltfModel> Model;
        std::optional<QOpenGLShaderProgram> Program;
    };

    void InitModel(model &M, const char *Path, const char *ShaderPath = "model");

    model MainModel;
    model SponzaModel;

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
        FBO_AOFilter {{gl_format::R16_UNorm}},
        /* 1. Color - 3x 16 bit (float)
         */
        FBO_Lighting {{gl_format::RGB16F}},
        /* FXAA source: RGB color + alpha luminance - 4x 8 bit (UNorm)
         */
        FBO_FXAA {{gl_format::RGBA8_UNorm}};

    size_t RenderWidth {1}, RenderHeight {1};

    std::optional<full_screen_prim> Effect_NOAO {};
    std::optional<full_screen_prim> Effect_SSAO_Classic {};
    std::optional<full_screen_prim> Effect_SSAO_HBAO {};
    std::optional<full_screen_prim> Effect_NoAOFilter {};

    std::optional<full_screen_prim> Light_Ambient {};
    std::optional<full_screen_prim> Light_Point {};
    std::optional<full_screen_prim> Light_Dir {};

    std::optional<full_screen_prim> PostProc_NOAA {};
    std::optional<full_screen_prim> PostProc_FXAAPre {};
    std::optional<full_screen_prim> PostProc_FXAA {};
    std::optional<full_screen_prim> Debug_1UNorm {};

    bool animated_ = true;

    QLabel *FpsLabel {};
    slider_panel *LightPanel {};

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
