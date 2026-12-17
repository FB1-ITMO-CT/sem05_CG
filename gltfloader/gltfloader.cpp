#include "gltfloader.h"

#include <QFile>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>

#define TINYGLTF_COMPONENT_TYPE_BYTE (5120)
#define TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE (5121)
#define TINYGLTF_COMPONENT_TYPE_SHORT (5122)
#define TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT (5123)
#define TINYGLTF_COMPONENT_TYPE_INT (5124)
#define TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT (5125)
#define TINYGLTF_COMPONENT_TYPE_FLOAT (5126)
#define TINYGLTF_COMPONENT_TYPE_DOUBLE (5130)

GltfLoader::GltfLoader()
{
    loader_ = tinygltf::TinyGLTF();
}

int GltfLoader::loadModel(GltfModel& gltfmodel, const char* path)
{
    QFile modelFile(path);
    if (!modelFile.open(QIODevice::ReadOnly)) {
        std::cout << "model file does not exist" << std::endl;
        return -1;
    }

    QByteArray modelData = modelFile.readAll();
    modelFile.close();
    if (modelData.isEmpty()) {
        std::cout << "model file is empty" << std::endl;
        return -1;
    }

    std::string err, warn;
    const unsigned char* data = reinterpret_cast<const unsigned char*>(modelData.data());
    unsigned int size = static_cast<unsigned int>(modelData.size());

    bool success = loader_.LoadBinaryFromMemory(&model_, &err, &warn, data, size);
    if (!success) {
        std::cout << warn << std::endl;
        std::cout << err << std::endl;
        return -1;
    }
    std::cout << "model file successfully loaded" << std::endl;

    loadBuffers();
    std::cout << "buffers loaded" << std::endl;

    loadImages();
    std::cout << "images loaded" << std::endl;

    loadMaterials();
    std::cout << "materials loaded" << std::endl;

    loadScene(0);
    std::cout << "scene loaded" << std::endl;

    gltfmodel.nodes_ = std::move(nodes_);
    gltfmodel.indexData_ = std::move(indexData_);
    gltfmodel.attributeSettings_ = std::move(attributeSettings_);
    gltfmodel.images_ = std::move(images_);
    gltfmodel.materials_ = std::move(materials_);
    gltfmodel.vertexData_ = {};
    for (const auto& [key, value] : attributeData_) {
        gltfmodel.attributeSettings_[key].offset = gltfmodel.vertexData_.size();
        gltfmodel.vertexData_.insert(gltfmodel.vertexData_.end(), value.begin(), value.end());
    }

    std::cout << "model all set" << std::endl;

    return 0;
}

void GltfLoader::loadScene(const int& ind)
{
    tinygltf::Scene scene = model_.scenes[ind];

    QMatrix4x4 trs;
    trs.setToIdentity();

    for (int node_ind : scene.nodes) {
        loadNode(node_ind, trs);
    }
}

void GltfLoader::loadNode(const int& ind, QMatrix4x4 trs)
{
    tinygltf::Node node = model_.nodes[ind];

    if (node.matrix.size() == 16) {
        std::array<float, 16> floatData;
        std::transform(node.matrix.begin(), node.matrix.end(), floatData.begin(), [](double d) {
            return static_cast<float>(d);
        });
        QMatrix4x4 local(floatData.data());
        trs *= local.transposed();
    }

    if (node.mesh != -1) {
        loadMesh(node.mesh, trs);
    }

    for (int child_ind : node.children) {
        loadNode(child_ind, trs);
    }
}

void GltfLoader::loadMesh(const int& ind, QMatrix4x4 trs)
{
    tinygltf::Mesh mesh = model_.meshes[ind];
    for (const tinygltf::Primitive& primitive : mesh.primitives) {
        loadMeshPrimitive(primitive, trs);
    }
}

void GltfLoader::loadMeshPrimitive(const tinygltf::Primitive& primitive, QMatrix4x4 trs)
{
    tinygltf::Accessor accessor;
    std::vector<unsigned char> data;

    accessor = model_.accessors[primitive.indices];
    data = getBufferView(accessor);

    GltfModel::Node node = {trs, accessor.count, 0, indexData_.size(), getMaterialIndex(primitive.material)};

    /* Indices are always stored as uint32 in indexData_ */
    {
        std::vector<uint32_t> indices(accessor.count);
        switch (accessor.componentType) {
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE: {
            const uint8_t *src = reinterpret_cast<const uint8_t *>(data.data());
            for (size_t i = 0; i < accessor.count; ++i)
                indices[i] = static_cast<uint32_t>(src[i]) + static_cast<uint32_t>(vertexCount_);
            break;
        }
        case TINYGLTF_COMPONENT_TYPE_SHORT:
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT: {
            const uint16_t *src = reinterpret_cast<const uint16_t *>(data.data());
            for (size_t i = 0; i < accessor.count; ++i)
                indices[i] = static_cast<uint32_t>(src[i]) + static_cast<uint32_t>(vertexCount_);
            break;
        }
        case TINYGLTF_COMPONENT_TYPE_INT:
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT: {
            const uint32_t *src = reinterpret_cast<const uint32_t *>(data.data());
            for (size_t i = 0; i < accessor.count; ++i)
                indices[i] = src[i] + static_cast<uint32_t>(vertexCount_);
            break;
        }
        default:
            std::cout << "unsupported index component type: " << accessor.componentType << std::endl;
            break;
        }
        const unsigned char *raw = reinterpret_cast<const unsigned char *>(indices.data());
        indexData_.insert(indexData_.end(), raw, raw + indices.size() * sizeof(uint32_t));
    }

    /* Only attributes used by the G-buffer shader are kept; their names fix the
     * vertex attribute locations (std::map order), so anything else must be ignored. */
    static const std::set<std::string> SupportedAttributes {"NORMAL", "POSITION", "TEXCOORD_0"};

    size_t vertexCount = 0;
    for (const auto& [name, ind] : primitive.attributes) {
        if (SupportedAttributes.find(name) == SupportedAttributes.end())
            continue;

        accessor = model_.accessors[ind];
        vertexCount = accessor.count;
        data = getBufferView(accessor);
        attributeData_[name].insert(attributeData_[name].end(), data.begin(), data.end());

        if (attributeSettings_.find(name) == attributeSettings_.end()) {
            size_t componentCount = tinygltf::GetNumComponentsInType(accessor.type);
            GLenum componentType = getComponentGlType(accessor.componentType);
            size_t componentSize = getComponentSize(accessor.componentType);

            attributeSettings_[name] = GltfModel::AttributeLayout(componentCount,
                                                                  componentType,
                                                                  componentSize * componentCount);
        }
    }
    vertexCount_ += vertexCount;
    node.vertexCount = vertexCount;
    nodes_.push_back(node);
}

std::vector<unsigned char> GltfLoader::getBufferView(const tinygltf::Accessor& accessor)
{
    tinygltf::Buffer& buffer = model_.buffers[0];
    size_t bufferOffset = 0;

    if (accessor.bufferView >= 0) {
        const tinygltf::BufferView& bufferView = model_.bufferViews[accessor.bufferView];
        buffer = model_.buffers[bufferView.buffer];
        bufferOffset = bufferView.byteOffset;
    }

    size_t componentSize = getComponentSize(accessor.componentType);
    size_t numComponents = tinygltf::GetNumComponentsInType(accessor.type);
    size_t dataSize = accessor.count * componentSize * numComponents;
    size_t startOffset = bufferOffset + accessor.byteOffset;

    std::vector<unsigned char> result(dataSize);
    std::memcpy(result.data(), buffer.data.data() + startOffset, dataSize);
    return result;
}

void GltfLoader::loadImages()
{
    for (const tinygltf::Image& image : model_.images) {
        QImage decoded;

        if (image.bits == 8 && image.width > 0 && image.height > 0
            && image.component >= 1 && image.component <= 4
            && image.image.size() >= image.width * image.height * image.component) {
            QImage::Format format = QImage::Format_RGBA8888;
            switch (image.component) {
            case 1:
            case 2:
                format = QImage::Format_Grayscale8;
                break;
            case 3:
                format = QImage::Format_RGB888;
                break;
            default:
                format = QImage::Format_RGBA8888;
                break;
            }

            decoded = QImage(image.image.data(),
                             image.width,
                             image.height,
                             image.width * image.component,
                             format)
                          .copy();
        }

        if (decoded.isNull())
            std::cout << "image " << images_.size() << " can not be decoded" << std::endl;

        images_.push_back(std::move(decoded));
    }
}

void GltfLoader::loadMaterials()
{
    for (const tinygltf::Material& material : model_.materials) {
        const tinygltf::PbrMetallicRoughness& pbr = material.pbrMetallicRoughness;

        GltfModel::MaterialData data;

        if (pbr.baseColorFactor.size() == 4) {
            data.Albedo = QVector4D(static_cast<float>(pbr.baseColorFactor[0]),
                                    static_cast<float>(pbr.baseColorFactor[1]),
                                    static_cast<float>(pbr.baseColorFactor[2]),
                                    static_cast<float>(pbr.baseColorFactor[3]));
        }

        data.Material = QVector3D(static_cast<float>(pbr.roughnessFactor),
                                  static_cast<float>(pbr.metallicFactor),
                                  0.0f);

        data.AlbedoImage = getImageIndex(pbr.baseColorTexture.index);
        data.MaterialImage = getImageIndex(pbr.metallicRoughnessTexture.index);

        /* Last component tells the shader whether the map has to be sampled */
        data.Albedo.setW(data.AlbedoImage >= 0 ? 1.0f : 0.0f);
        data.Material.setZ(data.MaterialImage >= 0 ? 1.0f : 0.0f);

        materials_.push_back(data);
    }

    /* Default material, used by primitives without a material */
    materials_.push_back(GltfModel::MaterialData {});
}

int GltfLoader::getImageIndex(int textureIndex)
{
    if (textureIndex < 0 || textureIndex >= static_cast<int>(model_.textures.size()))
        return -1;

    int imageIndex = model_.textures[textureIndex].source;
    if (imageIndex < 0 || imageIndex >= static_cast<int>(images_.size()))
        return -1;

    if (images_[imageIndex].isNull())
        return -1;

    return imageIndex;
}

size_t GltfLoader::getMaterialIndex(int materialIndex)
{
    if (materials_.empty())
        return 0;

    /* The last entry is the default material */
    if (materialIndex < 0 || materialIndex + 1 >= static_cast<int>(materials_.size()))
        return materials_.size() - 1;

    return static_cast<size_t>(materialIndex);
}

void GltfLoader::loadBuffers()
{
    for (const tinygltf::Buffer& buffer : model_.buffers) {
        buffers_.push_back(buffer.data);
    }
}

size_t GltfLoader::getComponentSize(int componentType)
{
    switch (componentType) {
    case TINYGLTF_COMPONENT_TYPE_BYTE:
        return sizeof(GLbyte);
    case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
        return sizeof(GLubyte);
    case TINYGLTF_COMPONENT_TYPE_SHORT:
        return sizeof(GLshort);
    case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
        return sizeof(GLushort);
    case TINYGLTF_COMPONENT_TYPE_INT:
        return sizeof(GLint);
    case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
        return sizeof(GLuint);
    case TINYGLTF_COMPONENT_TYPE_FLOAT:
        return sizeof(GLfloat);
    case TINYGLTF_COMPONENT_TYPE_DOUBLE:
        return sizeof(GLdouble);
    default:
        std::cout << "unknown type" << std::endl;
    }
    return 0;
}

GLenum GltfLoader::getComponentGlType(int componentType)
{
    switch (componentType) {
    case TINYGLTF_COMPONENT_TYPE_BYTE:
        return GL_BYTE;
    case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
        return GL_UNSIGNED_BYTE;
    case TINYGLTF_COMPONENT_TYPE_SHORT:
        return GL_SHORT;
    case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
        return GL_UNSIGNED_SHORT;
    case TINYGLTF_COMPONENT_TYPE_INT:
        return GL_INT;
    case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
        return GL_UNSIGNED_INT;
    case TINYGLTF_COMPONENT_TYPE_FLOAT:
        return GL_FLOAT;
    case TINYGLTF_COMPONENT_TYPE_DOUBLE:
        return GL_DOUBLE;
    default:
        std::cout << "unknown type" << std::endl;
    }
    return 0;
}
