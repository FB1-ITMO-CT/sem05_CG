#include "window.h"
#include "opengl_functions.h"
#include "slider_panel.hpp"

#include <array>
#include <cmath>
#include <iostream>

#include <QLabel>
#include <QGuiApplication>

QOpenGLExtraFunctions *OpenGLExtraFunctions;

Window::Window()
{
    // Add label for FPS (bottom-left).
    FpsLabel = new QLabel("FPS: 0", this);
    FpsLabel->setStyleSheet("QLabel { color: white; }");
    FpsLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    FpsLabel->adjustSize();

    connect(this, &Window::fpsUpdated, [this](double fps) {
        FpsLabel->setText(QString("FPS: %1").arg(fps, 0, 'f', 0));
        FpsLabel->adjustSize();
        FpsLabel->move(0, height() - FpsLabel->height());
    });

    LightPanel = new slider_panel({
        {"point light", {
            {{-1000, 1000, 1, 0, "X"}, {-1000, 1000, 1, 150, "Y"}, {-1000, 1000, 1, 0, "Z"}},
            {{0, 500, 1, 300, "R"}, {0, 500, 1, 100, "G"}, {0, 500, 1, 200, "B"}}
        }},
        {"dir. light", {
            {{0, 3600, 1, 0, "azimuth"}, {-900, 900, 1, 450, "elevation"}},
            {{0, 500, 1, 100, "R"}, {0, 500, 1, 200, "G"}, {0, 500, 1, 100, "B"}}
        }},
        {"ambient", {
            {{0, 2000, 1, 600, "strength"}}
        }},
        {"ssao", {
            {{0, 2, 1, 2, "method (no, classic, HBAO)"}, {0, 2, 1, 0, "debug"}},
            {{4, 256, 4, 64, "SSAO: samples"}, {0, 200, 1, 10, "SSAO: bias"}, {1, 100, 1, 20, "SSAO: radius"}},
            {{2, 16, 1, 4, "HBAO: dirs"}, {2, 32, 1, 12, "HBAO: steps"}, {0, 45, 1, 8, "HBAO: bias"}, {100, 800, 1, 300, "HBAO: radius"}},
            {{1, 16, 1, 3, "Filter: width"}}
        }},
        {"morbing", {
            {{0, 1000, 1, 0, "spheriphication"}},
            {{0, 1000, 1, 0, "cubification"}}
        }},
        {"aa", {
            {{0, 1, 1, 0, "method (no, FXAA)"}}
        }}
    }, this);
    LightPanel->move(0, 0);
    LightPanel->raise();

    FpsLabel->move(0, height() - FpsLabel->height());
}

Window::~Window()
{
}

void Window::InitModel(model &M, const char *Path, const char *ShaderPath)
{
    {
        auto &Prog {M.Program.emplace()};

        std::string ShaderPathStr {ShaderPath};
        ShaderPathStr = ":/shaders/" + ShaderPathStr + "/";

        Prog.addShaderFromSourceFile(QOpenGLShader::Vertex, (ShaderPathStr + "vert.glsl").c_str());
        Prog.addShaderFromSourceFile(QOpenGLShader::Fragment, (ShaderPathStr + "frag.glsl").c_str());
        if (!Prog.link()) {
            qDebug() << "Ошибка линковки:" << Prog.log();
        }
    }

    {
        auto &Model {M.Model.emplace()};

        int result = GltfLoader().loadModel(Model, Path);

        if (result != 0) {
            qDebug() << "Ошибка загрузки модели";
        }
    }

    M.Transform.setToIdentity();
}

void Window::onInit()
{
    OpenGLExtraFunctions = QOpenGLContext::currentContext()->extraFunctions();

    InitModel(MainModel, ":/models/portal_gun.glb", "model_morph");
    MainModel.Model->translateToCoordinates(0.0, 0.0, 0.0);
    MainModel.Model->fitToBoundingBox(1.0, 1.0, 1.0);
    MainModel.Model->onInit(*MainModel.Program);
    MainModel.Transform.scale(2.f);

    InitModel(SponzaModel, ":/models/sponza.glb", "model");
    SponzaModel.Model->translateToCoordinates(0.0, 0.0, 0.0);
    SponzaModel.Model->onInit(*SponzaModel.Program);
    SponzaModel.Transform.rotate(90.0f, QVector3D(0, 1, 0));
    SponzaModel.Transform.scale(0.01f);

    Effect_NOAO.emplace("noao");
    Effect_SSAO_Classic.emplace("ssao_classic");
    Effect_SSAO_HBAO.emplace("ssao_hbao");
    Effect_NoAOFilter.emplace("aofilter");

    Light_Ambient.emplace("light_ambient");
    Light_Point.emplace("light_point");
    Light_Dir.emplace("light_dir");

    PostProc_NOAA.emplace("noaa");
    PostProc_FXAAPre.emplace("fxaa_pre");
    PostProc_FXAA.emplace("fxaa");
    Debug_1UNorm.emplace("debug_1unorm");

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
        const QMatrix4x4 World = Camera.GetWorld();
        const QMatrix4x4 View = Camera.GetView();

        const float MorphingStrengthSph = static_cast<float>(LightPanel->Value(5, 0, 0)) * (1.f / 1'000.f);
        const float MorphingStrengthCub = static_cast<float>(LightPanel->Value(5, 1, 0)) * (1.f / 1'000.f);

        for (model *M : {&MainModel, &SponzaModel}) {
            M->Program->bind();
            M->Program->setUniformValue(1, World);
            M->Program->setUniformValue(6, View);
            M->Program->setUniformValue(7, QVector2D {MorphingStrengthSph, MorphingStrengthCub});

            M->Model->onRender(*M->Program, M->Transform);
        }
    }

    UnbindFBO();
    UnbindTextures();

    /* SSAO pass */
    const int SSOAMethod = LightPanel->Value(4, 0, 0);
    const int DebugMode = LightPanel->Value(4, 0, 1);
    const int AAMethod = LightPanel->Value(6, 0, 0);

    const int SSAO_SampleCount = LightPanel->Value(4, 1, 0);
    const float SSAO_Bias = static_cast<float>(LightPanel->Value(4, 1, 1)) * 0.001;
    const float SSAO_Radius = static_cast<float>(LightPanel->Value(4, 1, 2)) * 0.01;

    const int HBAO_Directions = LightPanel->Value(4, 2, 0);
    const int HBAO_Steps = LightPanel->Value(4, 2, 1);
    const float HBAO_AngleBias = static_cast<float>(LightPanel->Value(4, 2, 2)) * (M_PI / 180.f);
    const float HBAO_RadiusScale = static_cast<float>(LightPanel->Value(4, 2, 3)) * 0.01;

    const int Filter_Width = LightPanel->Value(4, 3, 0);

    const QMatrix4x4 Projection = Camera.GetProjection();
    const QMatrix4x4 InvProjection = Projection.inverted();
    const QVector2D TexelSize(
        1.0f / static_cast<float>(RenderWidth),
        1.0f / static_cast<float>(RenderHeight)
    );

    FBO_SSAO.BindAsDst(true);
    FBO_DefferedRender.BindAsSrc(2, 0);
    FBO_DefferedRender.BindAsSrc(3, 1);

    const auto SetSharedAO {[&]( auto &Prog ){
        Prog.setUniformValue(0, 0);
        Prog.setUniformValue(1, 1);
        Prog.setUniformValue(6, InvProjection);
        Prog.setUniformValue(7, Projection);
        Prog.setUniformValue(8, TexelSize);
    }};

    switch (SSOAMethod) {
    case 1: { // classic hemisphere SSAO
        auto &Prog {Effect_SSAO_Classic->Setup()};
        SetSharedAO(Prog);
        Prog.setUniformValue(2, SSAO_SampleCount);
        Prog.setUniformValue(3, SSAO_Bias);
        Prog.setUniformValue(4, SSAO_Radius);
        Effect_SSAO_Classic->Execute();
        break;
    }
    case 2: { // HBAO
        auto &Prog {Effect_SSAO_HBAO->Setup()};
        SetSharedAO(Prog);
        Prog.setUniformValue(2, HBAO_Directions);
        Prog.setUniformValue(3, HBAO_Steps);
        Prog.setUniformValue(4, HBAO_AngleBias);
        Prog.setUniformValue(5, HBAO_RadiusScale);
        Effect_SSAO_HBAO->Execute();
        break;
    }
    default: // none
        Effect_NOAO->Setup();
        Effect_NOAO->Execute();
        break;
    }
    UnbindFBO();
    UnbindTextures();

    if (DebugMode == 1) { // raw SSAO buffer
        FBO_SSAO.BindAsSrc(0, 0);
        auto &Prog {Debug_1UNorm->Setup()};
        Prog.setUniformValue(0, 0);
        Debug_1UNorm->Execute();
        goto Finish;
    }

    /* SSAO filtering pass */
    FBO_AOFilter.BindAsDst(true);
    FBO_SSAO.BindAsSrc(0, 0);
    {
        auto &Prog {Effect_NoAOFilter->Setup()};
        Prog.setUniformValue(0, 0);
        Prog.setUniformValue(1, Filter_Width); // blur radius in pixels
        Effect_NoAOFilter->Execute();
    }
    UnbindFBO();
    UnbindTextures();

    if (DebugMode == 2) { // filtered SSAO buffer
        FBO_AOFilter.BindAsSrc(0, 0);
        auto &Prog {Debug_1UNorm->Setup()};
        Prog.setUniformValue(0, 0);
        Debug_1UNorm->Execute();
        goto Finish;
    }

    /* Light pass */
    {
        FBO_Lighting.BindAsDst(true);
        FBO_DefferedRender.BindAsSrc(0, 0);
        FBO_DefferedRender.BindAsSrc(1, 1);
        FBO_DefferedRender.BindAsSrc(2, 2);
        FBO_DefferedRender.BindAsSrc(3, 3);
        FBO_AOFilter.BindAsSrc(0, 4);
        {
            const QMatrix4x4 View = Camera.GetView();
            const QMatrix4x4 InvProjection = Camera.GetProjection().inverted();

            OpenGLExtraFunctions->glEnable(GL_BLEND);
            OpenGLExtraFunctions->glBlendFunc(GL_ONE, GL_ONE);
            {
                const float Ambient = LightPanel->Value(3, 0, 0) / 1000.0f;

                auto &Prog {Light_Ambient->Setup()};
                Prog.setUniformValue(0, 0);
                Prog.setUniformValue(4, 4);
                Prog.setUniformValue(5, Ambient);
                Light_Ambient->Execute();
            }
            {
                const auto P = [this](int Row, int Slider) {
                    return static_cast<float>(LightPanel->Value(1, Row, Slider));
                };
                const QVector3D WorldPos(P(0, 0) / 100.0f, P(0, 1) / 100.0f, P(0, 2) / 100.0f);
                const QVector3D PosView = (View * QVector4D(WorldPos, 1.0f)).toVector3DAffine();
                const QVector3D Color(P(1, 0) * .01f, P(1, 1) * .01f, P(1, 2) * .01f);

                auto &Prog {Light_Point->Setup()};
                Prog.setUniformValue(0, 0);
                Prog.setUniformValue(1, 1);
                Prog.setUniformValue(2, 2);
                Prog.setUniformValue(3, 3);
                Prog.setUniformValue(5, InvProjection);
                Prog.setUniformValue(6, PosView);
                Prog.setUniformValue(7, Color);
                Light_Point->Execute();
            }
            {
                const auto P = [this](int Row, int Slider) {
                    return static_cast<float>(LightPanel->Value(2, Row, Slider));
                };
                const float Azimuth = P(0, 0) / 3600.0f * 2.0f * static_cast<float>(M_PI);
                const float Elevation = P(0, 1) / 900.0f * static_cast<float>(M_PI * 0.5);
                const QVector3D WorldDir = QVector3D(
                    std::cos(Elevation) * std::sin(Azimuth),
                    std::sin(Elevation),
                    std::cos(Elevation) * std::cos(Azimuth)
                ).normalized();
                const QVector3D DirView = View.mapVector(WorldDir);
                const QVector3D Color(P(1, 0) * .01f, P(1, 1) * .01f, P(1, 2) * .01f);

                auto &Prog {Light_Dir->Setup()};
                Prog.setUniformValue(0, 0);
                Prog.setUniformValue(1, 1);
                Prog.setUniformValue(2, 2);
                Prog.setUniformValue(3, 3);
                Prog.setUniformValue(5, InvProjection);
                Prog.setUniformValue(6, DirView);
                Prog.setUniformValue(7, Color);
                Light_Dir->Execute();
            }
            OpenGLExtraFunctions->glBlendFunc(GL_ONE, GL_ZERO);
            OpenGLExtraFunctions->glDisable(GL_BLEND);
        }
        UnbindFBO();
        UnbindTextures();
    }

    /* AA/copy - final pass */
    switch (AAMethod) {
    case 1: { // FXAA
        // Preprocess HDR lighting into clamped RGBA with luminance in alpha
        FBO_FXAA.BindAsDst(true);
        FBO_Lighting.BindAsSrc(0, 0);
        {
            auto &Prog {PostProc_FXAAPre->Setup()};
            Prog.setUniformValue(0, 0);
            PostProc_FXAAPre->Execute();
        }
        UnbindFBO();
        UnbindTextures();

        // default FBO
        FBO_FXAA.BindAsSrc(0, 0);
        auto &Prog {PostProc_FXAA->Setup()};
        Prog.setUniformValue(0, 0);
        Prog.setUniformValue(1, TexelSize);
        PostProc_FXAA->Execute();
        break;
    }
    default: { // no AA
        // default FBO
        FBO_Lighting.BindAsSrc(0, 0);
        auto &Prog {PostProc_NOAA->Setup()};
        Prog.setUniformValue(0, 0);
        PostProc_NOAA->Execute();
        break;
    }
    }

Finish:
    glFinish();

    if (animated_)
        update();
}

void Window::onResize(const size_t width, const size_t height)
{
    RenderWidth = width;
    RenderHeight = height;

    // Configure viewport
    glViewport(0, 0, static_cast<GLint>(width), static_cast<GLint>(height));

    if (FpsLabel)
        FpsLabel->move(0, static_cast<int>(height) - FpsLabel->height());

    if (LightPanel)
        LightPanel->SetFullWidth(static_cast<int>(width));

    // Configure matrix
    Camera.Resize(width, height);

    // Re-create frame buffers
    FBO_DefferedRender.Resize(width, height);
    FBO_SSAO.Resize(width, height);
    FBO_AOFilter.Resize(width, height);
    FBO_Lighting.Resize(width, height);
    FBO_FXAA.Resize(width, height);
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
