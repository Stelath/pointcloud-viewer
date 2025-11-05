#pragma once

#include <glm/vec3.hpp>
#include <string>
#include <optional>
#include <vector>

struct PointVertex
{
    glm::vec3 position{0.0f};
    glm::vec3 color{1.0f};
};

struct PointCloudData
{
    std::vector<PointVertex> points;
    glm::vec3 centroid{0.0f, 0.0f, 0.0f};
    float radius{1.0f};
};

struct ImageData
{
    int width = 0;
    int height = 0;
    std::vector<unsigned char> pixels; // Stored as RGBA

    [[nodiscard]] bool empty() const { return width <= 0 || height <= 0 || pixels.empty(); }
    [[nodiscard]] size_t size() const { return pixels.size(); }
};

struct FrameData
{
    std::string name;
    std::string pointCloudPath;
    PointCloudData cloud;
    std::optional<ImageData> image;
    std::optional<ImageData> mask;
};
