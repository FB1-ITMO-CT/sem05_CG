#pragma once

#include <QImage>
#include <QOpenGLBuffer>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLWidget>
#include <QWindow>
#include <QVector3D>
#include <QVector4D>
#include "gltfloader_global.h"
#include <limits>
#include <memory>

class GLTFLOADER_EXPORT GltfModel : protected QOpenGLFunctions
{
private:
    struct Node
    {
        size_t indexCount = 0;
        size_t vertexCount = 0;
        QMatrix4x4 trs;
        size_t indexOffset;
        size_t material;

        Node() = default;
        Node(QMatrix4x4 matrix, size_t countInd, size_t countVert, size_t offset, size_t mat)
            : trs(matrix)
            , indexCount(countInd)
            , vertexCount(countVert)
            , indexOffset(offset)
            , material(mat)
        {}
    };

    /* PBR material, reduced to what the G-buffer pass needs */
    struct MaterialData
    {
        /* rgb - albedo multiplier, a - 1.0 when the albedo map is present, 0.0 otherwise */
        QVector4D Albedo {1.0f, 1.0f, 1.0f, 1.0f};
        /* x - roughness multiplier, y - metallic multiplier,
         * z - 1.0 when the metallic/roughness map is present, 0.0 otherwise */
        QVector3D Material {1.0f, 1.0f, 0.0f};

        int AlbedoImage = -1;
        int MaterialImage = -1;
    };

    struct AttributeLayout
    {
        int offset;
        int stride;
        int componentCount;
        GLenum componentType;

        AttributeLayout() = default;
        AttributeLayout(int componentCountValue,
                        GLenum componentTypeValue,
                        int strideValue,
                        int offsetValue = 0)
            : offset(offsetValue)
            , stride(strideValue)
            , componentType(componentTypeValue)
            , componentCount(componentCountValue)
        {}
    };

    struct BoundingBox
    {
        float xMin, xMax;
        float yMin, yMax;
        float zMin, zMax;

        void setDefault()
        {
            xMin = std::numeric_limits<float>::max();
            xMax = -std::numeric_limits<float>::max();
            yMin = std::numeric_limits<float>::max();
            yMax = -std::numeric_limits<float>::max();
            zMin = std::numeric_limits<float>::max();
            zMax = -std::numeric_limits<float>::max();
        }
    };

    std::vector<unsigned char> indexData_;
    std::vector<unsigned char> vertexData_;
    std::vector<Node> nodes_;
    std::map<std::string, AttributeLayout> attributeSettings_;

    /* Index is the glTF image index, decoded on load, uploaded in onInit */
    std::vector<QImage> images_;
    std::vector<std::unique_ptr<QOpenGLTexture>> textures_;
    std::vector<MaterialData> materials_;

    QOpenGLBuffer vbo_{QOpenGLBuffer::Type::VertexBuffer};
    QOpenGLBuffer ibo_{QOpenGLBuffer::Type::IndexBuffer};
    QOpenGLVertexArrayObject vao_;

    GLint u_trs_ = -1;

    QMatrix4x4 trs_;
    BoundingBox boundingBox_;

    void createTextures();
    void calculateBoundingBox();

    friend class GltfLoader;

public:
    /* Texture units used by the G-buffer pass, samplers are bound to them */
    static constexpr int AlbedoTextureUnit = 0;
    static constexpr int MaterialTextureUnit = 1;

    void onInit(QOpenGLShaderProgram &program);
    void onRender(QOpenGLShaderProgram &program, const QMatrix4x4 &Transform);
    void translateToCoordinates(GLfloat x = 0.0, GLfloat y = 0.0, GLfloat z = 0.0);
    void fitToBoundingBox(GLfloat maxWidth = 1.0, GLfloat maxHeigth = 1.0, GLfloat maxDepth = 1.0);
};
