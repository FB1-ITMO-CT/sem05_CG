#pragma once

#include <QtMath>
#include <QMatrix4x4>
#include <QVector3D>

class camera
{
private:
    QVector3D Position {0, 3, 8};
    double AngleX {M_PI * 0.5}, AngleY {0};
    QMatrix4x4 View;

    void UpdateView( void )
    {
        double
            CosX {cos(AngleX)}, SinX {-sin(AngleX)},
            CosY {cos(AngleY)}, SinY {sin(AngleY)};

        QVector3D Dir = {
            static_cast<float>(CosX * CosY),
            static_cast<float>(SinY),
            static_cast<float>(SinX * CosY)
        };

        View.setToIdentity();
        View.lookAt(Position, Position + Dir, {0, 1, 0});
    }

    double ProjDist {0.1}, FarProjDist {100.0}, ProjSize {0.075};
    double Width {30}, Height {30};
    QMatrix4x4 Projection;

    void UpdateProjection( void )
    {
        double FrameNorm {std::min(Width, Height)};
        double W {ProjSize * Width / FrameNorm}, H {ProjSize * Height / FrameNorm};

        Projection.setToIdentity();
        Projection.frustum(-W, W, -H, H, ProjDist, FarProjDist);
    }

    QMatrix4x4 World;

    void UpdateWorld( void )
    {
        if (!NeedsUpdate)
            return;
        NeedsUpdate = false;

        UpdateView();
        UpdateProjection();

        World = Projection * View;
    }

    bool NeedsUpdate {true};

public:
    camera()
    {
        UpdateWorld();
    }

    QMatrix4x4 GetWorld()
    {
        UpdateWorld();
        return World;
    }

    QMatrix4x4 GetView()
    {
        UpdateWorld();
        return View;
    }

    QMatrix4x4 GetProjection()
    {
        UpdateWorld();
        return Projection;
    }

    QVector3D GetPosition()
    {
        return Position;
    }

    void Rotate(double MouseDX, double MouseDY)
    {
        NeedsUpdate = true;

        AngleX = fmod(AngleX + MouseDX / 2000.0 * M_PI + M_PI * 2, M_PI * 2);
        AngleY = std::clamp(AngleY + MouseDY / 2000.0 * M_PI, -M_PI * 0.5 + 0.01, M_PI * 0.5 - 0.01);
    }

    void Move(double DiffFw, double DiffR, double DiffV, double DeltaTime)
    {
        NeedsUpdate = true;

        double
            CosX {cos(AngleX)}, SinX {-sin(AngleX)};

        QVector3D Forward = {
            static_cast<float>(CosX),
            0.f,
            static_cast<float>(SinX)
        };

        QVector3D Right = {
            static_cast<float>(-SinX),
            0.f,
            static_cast<float>(CosX)
        };

        auto Up {QVector3D::crossProduct(Right, Forward)};

        Position += (Forward * DiffFw + Right * DiffR + Up * DiffV) * DeltaTime;
    }

    void Resize( double NewWidth, double NewHeight )
    {
        NeedsUpdate = true;

        Width = NewWidth;
        Height = NewHeight;
    }
};
