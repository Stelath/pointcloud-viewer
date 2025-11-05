#pragma once

#include "pointcloud_viewer/core/PointCloudData.h"

#include <optional>
#include <vector>

class ImageRenderer
{
public:
    ImageRenderer() = default;
    ~ImageRenderer();

    bool initialize();
    void shutdown();

    void setFrame(const std::optional<ImageData>& image, const std::optional<ImageData>& mask, bool maskVisible);
    void setMaskVisible(bool visible);
    [[nodiscard]] bool maskVisible() const { return m_maskVisible; }

    [[nodiscard]] unsigned int textureId() const { return m_texture; }
    [[nodiscard]] bool hasImage() const { return m_hasImage; }
    [[nodiscard]] int width() const { return m_width; }
    [[nodiscard]] int height() const { return m_height; }

private:
    void updateTexture();
    std::vector<unsigned char> composeDisplayPixels() const;
    static std::vector<unsigned char> resizeNearest(const ImageData& source, int targetWidth, int targetHeight);

    std::optional<ImageData> m_image;
    std::optional<ImageData> m_mask;
    bool m_maskVisible = false;

    unsigned int m_texture = 0;
    int m_width = 0;
    int m_height = 0;
    bool m_hasImage = false;
    bool m_dirty = false;
};
