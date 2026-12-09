#pragma once

#include "opengl_functions.h"

#include <vector>
#include <list>
#include <optional>
#include <iostream>

#include <QOpenGLTexture>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>

using gl_format = QOpenGLTexture::TextureFormat;

class frame_buffer
{
public:
    using format_vec = std::vector<gl_format>;

private:
    format_vec Formats;
    bool Depth, Stencil;

    std::list<QOpenGLTexture> Textures {}; // F***ing garbage of Qt is unable to support move construction, wow.
    std::optional<QOpenGLFramebufferObject> FBO {};

public:
    frame_buffer( format_vec &&Formats, bool Depth = false, bool Stencil = false ) :
        Formats {std::move(Formats)},
        Depth {Depth},
        Stencil {Stencil}
    {
    }

    void Resize( size_t W, size_t H )
    {
        FBO.emplace((int)W, (int)H);
        FBO->bind();

        GLenum Target {GL_COLOR_ATTACHMENT0};
        std::vector<GLenum> Targets {};

        Textures.clear();
        for (auto &Fmt : Formats)
        {
            auto &Tex {Textures.emplace_back(QOpenGLTexture::Target2D)};
            Tex.setSize((int)W, (int)H);
            Tex.setFormat(Fmt);
            Tex.allocateStorage();

            OpenGLExtraFunctions->glFramebufferTexture2D(GL_FRAMEBUFFER, Targets.emplace_back(Target++), GL_TEXTURE_2D, Tex.textureId(), 0);

            Tex.setMinMagFilters(QOpenGLTexture::Nearest, QOpenGLTexture::Nearest);
            Tex.setWrapMode(QOpenGLTexture::WrapMode::ClampToEdge);
        }

        if (!Targets.empty())
            OpenGLExtraFunctions->glDrawBuffers((GLsizei)Targets.size(), Targets.data());

        if (Depth || Stencil)
        {
            auto &Tex {Textures.emplace_back(QOpenGLTexture::Target2D)};
            Tex.setSize((int)W, (int)H);
            if (Depth && Stencil)
                Tex.setFormat(gl_format::D24S8);
            else if (Depth)
                Tex.setFormat(gl_format::D32);
            else
                Tex.setFormat(gl_format::S8);
            Tex.allocateStorage();

            if (Depth)
                OpenGLExtraFunctions->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, Tex.textureId(), 0);
            if (Stencil)
                OpenGLExtraFunctions->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, Tex.textureId(), 0);

            Tex.setMinMagFilters(QOpenGLTexture::Nearest, QOpenGLTexture::Nearest);
            Tex.setWrapMode(QOpenGLTexture::WrapMode::ClampToEdge);
        }

        if (OpenGLExtraFunctions->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            std::cerr << "Oopsie :D" << std::endl;
        }

        QOpenGLFramebufferObject::bindDefault();
    }

    void BindAsDst( bool ClearAll = true )
    {
        FBO->bind();

        if (Depth)
            OpenGLExtraFunctions->glEnable(GL_DEPTH_TEST);
        else
            OpenGLExtraFunctions->glDisable(GL_DEPTH_TEST);

        // Stencil is up to external control

        if (ClearAll)
        {
            uint Bits {};

            if (Textures.size() > (Depth || Stencil))
                Bits |= GL_COLOR_BUFFER_BIT;
            if (Depth)
                Bits |= GL_DEPTH_BUFFER_BIT;
            if (Stencil)
                Bits |= GL_STENCIL_BUFFER_BIT;

            if (Bits)
                OpenGLExtraFunctions->glClear(Bits);
        }
    }

    void BindAsSrc( size_t TextureIndex, size_t TargetOffset )
    {
        auto TexIt {std::begin(Textures)};
        std::advance(TexIt, TextureIndex);
        TexIt->bind((uint)TargetOffset);
    }
};

inline void UnbindFBO( void )
{
    QOpenGLFramebufferObject::bindDefault();
}

inline void UnbindTextures( void )
{
    for (unsigned i = 0; i < 8; i++)
    {
        OpenGLExtraFunctions->glActiveTexture(GL_TEXTURE0 + i);
        OpenGLExtraFunctions->glBindTexture(GL_TEXTURE_2D, 0);
    }
}
