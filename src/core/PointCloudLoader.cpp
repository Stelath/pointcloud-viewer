#include "pointcloud_viewer/core/PointCloudLoader.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>

#include <glm/geometric.hpp>

namespace
{
namespace fs = std::filesystem;

bool isFloatType(const std::string& type)
{
    const std::string lowered = [&type]() {
        std::string copy = type;
        std::transform(copy.begin(), copy.end(), copy.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return copy;
    }();

    return lowered == "float" || lowered == "float32" || lowered == "double" || lowered == "double64" || lowered == "float64";
}

bool isIntegerType(const std::string& type)
{
    const std::string lowered = [&type]() {
        std::string copy = type;
        std::transform(copy.begin(), copy.end(), copy.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return copy;
    }();

    return lowered == "uchar" || lowered == "uint8" || lowered == "char" || lowered == "int8" ||
           lowered == "ushort" || lowered == "uint16" || lowered == "short" || lowered == "int16" ||
           lowered == "uint" || lowered == "uint32" || lowered == "int" || lowered == "int32";
}

int toInt(const std::string& token, const std::string& type)
{
    try
    {
        size_t processed = 0;
        const int value = std::stoi(token, &processed);
        if (processed == token.size())
        {
            return value;
        }
    }
    catch (...)
    {
    }

    if (isFloatType(type))
    {
        try
        {
            size_t processed = 0;
            const float value = std::stof(token, &processed);
            if (processed == token.size())
            {
                return static_cast<int>(value);
            }
        }
        catch (...)
        {
        }
    }

    return 0;
}

float toFloat(const std::string& token, const std::string& type)
{
    try
    {
        size_t processed = 0;
        const float value = std::stof(token, &processed);
        if (processed == token.size())
        {
            return value;
        }
    }
    catch (...)
    {
    }

    if (isIntegerType(type))
    {
        try
        {
            size_t processed = 0;
            const int value = std::stoi(token, &processed);
            if (processed == token.size())
            {
                return static_cast<float>(value);
            }
        }
        catch (...)
        {
        }
    }

    return 0.0f;
}

bool readBinaryValue(std::istream& stream, const std::string& type, double& outValue)
{
    auto read = [&](auto* val) {
        stream.read(reinterpret_cast<char*>(val), sizeof(*val));
        return stream.good();
    };

    if (type == "float" || type == "float32")
    {
        float value = 0.0f;
        if (!read(&value))
        {
            return false;
        }
        outValue = static_cast<double>(value);
    }
    else if (type == "double" || type == "float64" || type == "double64")
    {
        double value = 0.0;
        if (!read(&value))
        {
            return false;
        }
        outValue = value;
    }
    else if (type == "uchar" || type == "uint8")
    {
        unsigned char value = 0;
        if (!read(&value))
        {
            return false;
        }
        outValue = static_cast<double>(value);
    }
    else if (type == "char" || type == "int8")
    {
        signed char value = 0;
        if (!read(&value))
        {
            return false;
        }
        outValue = static_cast<double>(value);
    }
    else if (type == "ushort" || type == "uint16")
    {
        uint16_t value = 0;
        if (!read(&value))
        {
            return false;
        }
        outValue = static_cast<double>(value);
    }
    else if (type == "short" || type == "int16")
    {
        int16_t value = 0;
        if (!read(&value))
        {
            return false;
        }
        outValue = static_cast<double>(value);
    }
    else if (type == "uint" || type == "uint32")
    {
        uint32_t value = 0;
        if (!read(&value))
        {
            return false;
        }
        outValue = static_cast<double>(value);
    }
    else if (type == "int" || type == "int32")
    {
        int32_t value = 0;
        if (!read(&value))
        {
            return false;
        }
        outValue = static_cast<double>(value);
    }
    else
    {
        return false;
    }

    return true;
}

void finalizeCloud(PointCloudData& cloud)
{
    if (cloud.points.empty())
    {
        cloud.centroid = glm::vec3(0.0f);
        cloud.radius = 1.0f;
        return;
    }

    glm::vec3 sum(0.0f);
    for (const auto& vertex : cloud.points)
    {
        sum += vertex.position;
    }
    cloud.centroid = sum / static_cast<float>(cloud.points.size());

    float maxDistance = 0.0f;
    for (const auto& vertex : cloud.points)
    {
        const float distance = glm::length(vertex.position - cloud.centroid);
        maxDistance = std::max(maxDistance, distance);
    }
    cloud.radius = std::max(maxDistance, 0.1f);
}

std::vector<std::string> tokenizeLine(const std::string& line, int expectedCount)
{
    std::vector<std::string> tokens;
    tokens.reserve(expectedCount > 0 ? expectedCount : 8);

    std::istringstream stream(line);
    std::string token;
    while (stream >> token)
    {
        tokens.emplace_back(std::move(token));
    }

    return tokens;
}

} // namespace

std::optional<PointCloudData> PointCloudLoader::loadPointCloud(const std::string& filePath, std::string* errorMessage)
{
    using PropertyDescriptor = PointCloudLoader::PropertyDescriptor;

    std::ifstream file(filePath, std::ios::binary);
    if (!file)
    {
        if (errorMessage)
        {
            *errorMessage = "Failed to open " + filePath;
        }
        return std::nullopt;
    }

    std::string firstLine;
    std::getline(file, firstLine);
    if (firstLine != "ply")
    {
        if (errorMessage)
        {
            *errorMessage = filePath + " is not a valid PLY file";
        }
        return std::nullopt;
    }

    bool isAscii = false;
    bool isBinaryLittleEndian = false;
    int vertexCount = 0;
    std::vector<PropertyDescriptor> properties;
    bool inVertexSection = false;

    std::string line;
    while (std::getline(file, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        if (line == "end_header")
        {
            break;
        }

        if (line.rfind("comment", 0) == 0)
        {
            continue;
        }

        if (line.rfind("format", 0) == 0)
        {
            if (line.find("ascii") != std::string::npos)
            {
                isAscii = true;
            }
            else if (line.find("binary_little_endian") != std::string::npos)
            {
                isBinaryLittleEndian = true;
            }
            continue;
        }

        if (line.rfind("element", 0) == 0)
        {
            std::istringstream elementStream(line);
            std::string keyword;
            std::string elementName;
            elementStream >> keyword >> elementName;

            if (elementName == "vertex")
            {
                elementStream >> vertexCount;
                inVertexSection = true;
                properties.clear();
            }
            else
            {
                inVertexSection = false;
            }
            continue;
        }

        if (line.rfind("property", 0) == 0 && inVertexSection)
        {
            std::istringstream propertyStream(line);
            std::string keyword;
            std::string type;
            std::string name;
            propertyStream >> keyword >> type >> name;

            if (!type.empty() && !name.empty())
            {
                properties.push_back({name, type});
            }
            continue;
        }
    }

    if (vertexCount <= 0)
    {
        if (errorMessage)
        {
            *errorMessage = "PLY file " + filePath + " has no vertex data";
        }
        return std::nullopt;
    }

    if (properties.size() < 3)
    {
        if (errorMessage)
        {
            *errorMessage = "PLY file " + filePath + " does not describe vertex coordinates";
        }
        return std::nullopt;
    }

    const std::streampos dataOffset = file.tellg();
    file.clear();

    PointCloudData cloud;
    bool ok = false;

    if (isAscii)
    {
        ok = parseAsciiPly(file, dataOffset, vertexCount, properties, cloud, errorMessage);
    }
    else if (isBinaryLittleEndian)
    {
        ok = parseBinaryLittleEndianPly(file, dataOffset, vertexCount, properties, cloud, errorMessage);
    }
    else
    {
        if (errorMessage)
        {
            *errorMessage = "Unsupported PLY format in " + filePath;
        }
        return std::nullopt;
    }

    if (!ok)
    {
        return std::nullopt;
    }

    finalizeCloud(cloud);
    return cloud;
}

std::optional<ImageData> PointCloudLoader::loadImage(const std::string& filePath, std::string* errorMessage)
{
    stbi_set_flip_vertically_on_load(0);

    int width = 0;
    int height = 0;
    int channels = 0;

    unsigned char* data = stbi_load(filePath.c_str(), &width, &height, &channels, STBI_rgb_alpha);
    if (!data)
    {
        if (errorMessage)
        {
            *errorMessage = "Failed to load image " + filePath;
        }
        return std::nullopt;
    }

    ImageData image;
    image.width = width;
    image.height = height;
    image.pixels.assign(data, data + (static_cast<size_t>(width) * static_cast<size_t>(height) * 4));

    stbi_image_free(data);
    return image;
}

std::vector<FrameData> PointCloudLoader::loadFolder(const std::string& folderPath, std::string* errorMessage)
{
    std::vector<FrameData> frames;

    const fs::path folder(folderPath);
    std::error_code ec;
    if (!fs::exists(folder, ec) || !fs::is_directory(folder, ec))
    {
        if (errorMessage)
        {
            *errorMessage = "Folder " + folderPath + " does not exist";
        }
        return frames;
    }

    std::vector<fs::directory_entry> plyFiles;
    for (const auto& entry : fs::directory_iterator(folder, ec))
    {
        if (ec)
        {
            break;
        }
        if (!entry.is_regular_file())
        {
            continue;
        }
        if (entry.path().extension() == ".ply")
        {
            plyFiles.push_back(entry);
        }
    }

    std::sort(plyFiles.begin(), plyFiles.end(), [](const fs::directory_entry& a, const fs::directory_entry& b) {
        return a.path().string() < b.path().string();
    });

    if (plyFiles.empty())
    {
        if (errorMessage)
        {
            *errorMessage = "Folder " + folderPath + " contains no PLY files";
        }
        return frames;
    }

    const std::vector<std::string> imageExtensions = {"png", "jpg", "jpeg", "bmp", "tiff"};
    const std::vector<std::string> maskExtensions = {"png", "jpg", "jpeg", "bmp"};
    const std::vector<std::string> imageFolders = {"", "images", "image", "img", "imgs"};
    const std::vector<std::string> maskFolders = {"", "masks", "mask"};

    for (const auto& plyEntry : plyFiles)
    {
        std::string loadError;
        auto cloudOpt = loadPointCloud(plyEntry.path().string(), &loadError);
        if (!cloudOpt.has_value())
        {
            if (errorMessage && !loadError.empty())
            {
                *errorMessage = loadError;
            }
            continue;
        }

        FrameData frame;
        frame.name = plyEntry.path().stem().string();
        frame.pointCloudPath = plyEntry.path().string();
        frame.cloud = std::move(*cloudOpt);

        const std::string basePath = plyEntry.path().string();
        const std::string imagePath = findRelatedFile(basePath, imageFolders, imageExtensions);
        const std::string maskPath = findRelatedFile(basePath, maskFolders, maskExtensions);

        if (!imagePath.empty())
        {
            auto imageOpt = loadImage(imagePath);
            if (imageOpt.has_value())
            {
                frame.image = std::move(*imageOpt);
            }
        }

        if (!maskPath.empty())
        {
            auto maskOpt = loadImage(maskPath);
            if (maskOpt.has_value())
            {
                frame.mask = std::move(*maskOpt);
            }
        }

        frames.emplace_back(std::move(frame));
    }

    return frames;
}

bool PointCloudLoader::parseAsciiPly(std::istream& stream,
                                     std::streampos dataOffset,
                                     int vertexCount,
                                     const std::vector<PropertyDescriptor>& properties,
                                     PointCloudData& outCloud,
                                     std::string* errorMessage)
{
    stream.clear();
    stream.seekg(dataOffset);

    std::vector<PointVertex> points;
    points.reserve(static_cast<size_t>(vertexCount));

    const auto findPropertyIndex = [&](std::string_view name) {
        for (size_t i = 0; i < properties.size(); ++i)
        {
            if (properties[i].name == name)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    };

    const int xIndex = findPropertyIndex("x");
    const int yIndex = findPropertyIndex("y");
    const int zIndex = findPropertyIndex("z");
    const int redIndex = [&]() {
        int idx = findPropertyIndex("red");
        if (idx == -1)
        {
            idx = findPropertyIndex("r");
        }
        return idx;
    }();
    const int greenIndex = [&]() {
        int idx = findPropertyIndex("green");
        if (idx == -1)
        {
            idx = findPropertyIndex("g");
        }
        return idx;
    }();
    const int blueIndex = [&]() {
        int idx = findPropertyIndex("blue");
        if (idx == -1)
        {
            idx = findPropertyIndex("b");
        }
        return idx;
    }();

    std::string line;
    int parsedVertices = 0;
    while (parsedVertices < vertexCount && std::getline(stream, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        if (line.empty())
        {
            continue;
        }

        auto tokens = tokenizeLine(line, static_cast<int>(properties.size()));
        if (tokens.size() < properties.size())
        {
            // Pad with zeros if line is truncated.
            tokens.resize(properties.size());
        }

        PointVertex vertex;
        vertex.position = glm::vec3(0.0f);
        vertex.color = glm::vec3(1.0f);

        if (xIndex >= 0 && xIndex < static_cast<int>(tokens.size()))
        {
            vertex.position.x = toFloat(tokens[xIndex], properties[xIndex].type);
        }
        if (yIndex >= 0 && yIndex < static_cast<int>(tokens.size()))
        {
            vertex.position.y = toFloat(tokens[yIndex], properties[yIndex].type);
        }
        if (zIndex >= 0 && zIndex < static_cast<int>(tokens.size()))
        {
            vertex.position.z = toFloat(tokens[zIndex], properties[zIndex].type);
        }

        auto toColor = [&](int index) -> float {
            if (index < 0 || index >= static_cast<int>(tokens.size()))
            {
                return 1.0f;
            }

            if (isIntegerType(properties[index].type))
            {
                return std::clamp(toInt(tokens[index], properties[index].type) / 255.0f, 0.0f, 1.0f);
            }
            if (isFloatType(properties[index].type))
            {
                const float value = toFloat(tokens[index], properties[index].type);
                return std::clamp(value, 0.0f, 1.0f);
            }
            return 1.0f;
        };

        vertex.color.r = toColor(redIndex);
        vertex.color.g = toColor(greenIndex);
        vertex.color.b = toColor(blueIndex);

        points.emplace_back(std::move(vertex));
        ++parsedVertices;
    }

    if (parsedVertices != vertexCount)
    {
        if (errorMessage)
        {
            *errorMessage = "Failed to read vertex data from ASCII PLY stream";
        }
        return false;
    }

    outCloud.points = std::move(points);
    return true;
}

bool PointCloudLoader::parseBinaryLittleEndianPly(std::istream& stream,
                                                  std::streampos dataOffset,
                                                  int vertexCount,
                                                  const std::vector<PropertyDescriptor>& properties,
                                                  PointCloudData& outCloud,
                                                  std::string* errorMessage)
{
    stream.clear();
    stream.seekg(dataOffset);

    std::vector<PointVertex> points;
    points.reserve(static_cast<size_t>(vertexCount));

    const auto findPropertyIndex = [&](std::string_view name) {
        for (size_t i = 0; i < properties.size(); ++i)
        {
            if (properties[i].name == name)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    };

    const int xIndex = findPropertyIndex("x");
    const int yIndex = findPropertyIndex("y");
    const int zIndex = findPropertyIndex("z");
    const int redIndex = [&]() {
        int idx = findPropertyIndex("red");
        if (idx == -1)
        {
            idx = findPropertyIndex("r");
        }
        return idx;
    }();
    const int greenIndex = [&]() {
        int idx = findPropertyIndex("green");
        if (idx == -1)
        {
            idx = findPropertyIndex("g");
        }
        return idx;
    }();
    const int blueIndex = [&]() {
        int idx = findPropertyIndex("blue");
        if (idx == -1)
        {
            idx = findPropertyIndex("b");
        }
        return idx;
    }();

    std::vector<double> values(properties.size(), 0.0);

    for (int vertexIdx = 0; vertexIdx < vertexCount; ++vertexIdx)
    {
        for (size_t i = 0; i < properties.size(); ++i)
        {
            if (!readBinaryValue(stream, properties[i].type, values[i]))
            {
                if (errorMessage)
                {
                    *errorMessage = "Failed to read binary value for property " + properties[i].name;
                }
                return false;
            }
        }

        PointVertex vertex;
        vertex.position = glm::vec3(0.0f);
        vertex.color = glm::vec3(1.0f);

        if (xIndex >= 0)
        {
            vertex.position.x = static_cast<float>(values[xIndex]);
        }
        if (yIndex >= 0)
        {
            vertex.position.y = static_cast<float>(values[yIndex]);
        }
        if (zIndex >= 0)
        {
            vertex.position.z = static_cast<float>(values[zIndex]);
        }

        auto toColor = [&](int index) -> float {
            if (index < 0)
            {
                return 1.0f;
            }
            if (isIntegerType(properties[index].type))
            {
                return std::clamp(static_cast<float>(values[index]) / 255.0f, 0.0f, 1.0f);
            }
            if (isFloatType(properties[index].type))
            {
                return std::clamp(static_cast<float>(values[index]), 0.0f, 1.0f);
            }
            return 1.0f;
        };

        vertex.color.r = toColor(redIndex);
        vertex.color.g = toColor(greenIndex);
        vertex.color.b = toColor(blueIndex);

        points.emplace_back(std::move(vertex));
    }

    outCloud.points = std::move(points);
    return true;
}

std::string PointCloudLoader::findRelatedFile(const std::string& basePath,
                                              const std::vector<std::string>& candidateFolders,
                                              const std::vector<std::string>& extensions)
{
    const fs::path base(basePath);
    const fs::path baseDir = base.parent_path();
    const std::string stem = base.stem().string();

    for (const auto& folder : candidateFolders)
    {
        fs::path searchDir = folder.empty() ? baseDir : baseDir / folder;
        std::error_code ec;
        if (!fs::exists(searchDir, ec))
        {
            continue;
        }

        for (const auto& ext : extensions)
        {
            const fs::path candidate = searchDir / fs::path(stem + "." + ext);
            if (fs::exists(candidate, ec))
            {
                return candidate.string();
            }
        }
    }

    return {};
}
