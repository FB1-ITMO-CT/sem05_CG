#pragma once

#include "opengl_functions.h"

#include <memory>
#include <optional>

#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>

class full_screen_prim
{
private:
    std::optional<QOpenGLShaderProgram> Program;

    class vertex_buffer
    {
    private:
        QOpenGLBuffer VBO {QOpenGLBuffer::Type::VertexBuffer};
        QOpenGLVertexArrayObject VAO;

        vertex_buffer( void )
        {
            constexpr std::tuple<GLfloat, GLfloat> Vertices[] {
                {-1.f,  1.f},
                {-1.f, -1.f},
                { 1.f,  1.f},

                { 1.f,  1.f},
                {-1.f, -1.f},
                { 1.f, -1.f},
            };

            VAO.create();
            VAO.bind();

            VBO.create();
            VBO.bind();
            VBO.setUsagePattern(QOpenGLBuffer::StaticDraw);
            VBO.allocate(std::data(Vertices), static_cast<int>(std::size(Vertices) * sizeof(Vertices[0])));

            OpenGLExtraFunctions->glEnableVertexAttribArray(0);
            OpenGLExtraFunctions->glVertexAttribPointer(0, 2, GL_FLOAT, false, 8, (void *)0);

            VAO.release();
            VBO.release();
        }

    public:
        static vertex_buffer &Get( void )
        {
            static vertex_buffer Instance {};
            return Instance;
        }

        void Draw( void )
        {
            VAO.bind();
            OpenGLExtraFunctions->glDrawArrays(GL_TRIANGLES, 0, 6);
            VAO.release();
        }
    };

public:
    full_screen_prim( std::string_view ProgramName )
    {
        (void)vertex_buffer::Get();

        Program.emplace();

        {
            std::string ProgramPath {ProgramName};
            ProgramPath = ":/shaders/" + ProgramPath + "/";
            Program->addShaderFromSourceFile(QOpenGLShader::Vertex, (ProgramPath + "vert.glsl").c_str());
            Program->addShaderFromSourceFile(QOpenGLShader::Fragment, (ProgramPath + "frag.glsl").c_str());
        }

        if (!Program->link()) {
            qDebug() << "Ошибка линковки:" << Program->log();
        }
    }

    QOpenGLShaderProgram &Setup()
    {
        Program->bind();
        return *Program;
    }

    void Execute( void )
    {
        vertex_buffer::Get().Draw();
        Program->release();
    }
};
