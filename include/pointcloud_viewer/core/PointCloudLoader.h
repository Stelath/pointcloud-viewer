#pragma once

#include "pointcloud_viewer/core/PointCloudData.h"

#include <optional>
#include <string>
#include <vector>

class PointCloudLoader
{
public:
    static std::optional<PointCloudData> loadPointCloud(const std::string& filePath, std::string* errorMessage = nullptr);
    static std::optional<ImageData> loadImage(const std::string& filePath, std::string* errorMessage = nullptr);

    static std::vector<FrameData> loadFolder(const std::string& folderPath, std::string* errorMessage = nullptr);

private:
    struct PropertyDescriptor
    {
        std::string name;
        std::string type;
    };

    static bool parseAsciiPly(std::istream& stream,
                              std::streampos dataOffset,
                              int vertexCount,
                              const std::vector<PropertyDescriptor>& properties,
                              PointCloudData& outCloud,
                              std::string* errorMessage);

    static bool parseBinaryLittleEndianPly(std::istream& stream,
                                           std::streampos dataOffset,
                                           int vertexCount,
                                           const std::vector<PropertyDescriptor>& properties,
                                           PointCloudData& outCloud,
                                           std::string* errorMessage);

    static std::string findRelatedFile(const std::string& basePath,
                                       const std::vector<std::string>& candidateFolders,
                                       const std::vector<std::string>& extensions);
};
