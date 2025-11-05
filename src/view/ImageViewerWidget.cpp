#include "pointcloud_viewer/view/ImageViewerWidget.h"

#include <glad/glad.h>

#include <algorithm>
#include <cmath>
#include <vector>

ImageRenderer::~ImageRenderer()
{
    shutdown();
}

bool ImageRenderer::initialize()
{
    if (m_texture == 0)
    {
        glGenTextures(1, &m_texture);
        glBindTexture(GL_TEXTURE_2D, m_texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    return m_texture != 0;
}

void ImageRenderer::shutdown()
{
    if (m_texture != 0)
    {
        glDeleteTextures(1, &m_texture);
        m_texture = 0;
    }
    m_width = 0;
    m_height = 0;
    m_hasImage = false;
    m_dirty = false;
}

void ImageRenderer::setFrame(const std::optional<ImageData>& image,
                             const std::optional<ImageData>& mask,
                             bool maskVisible)
{
    m_image = image;
    m_mask = mask;
    m_maskVisible = maskVisible;
    m_dirty = true;
    updateTexture();
}

void ImageRenderer::setMaskVisible(bool visible)
{
    if (m_maskVisible == visible)
    {
        return;
    }
    m_maskVisible = visible;
    m_dirty = true;
    updateTexture();
}

void ImageRenderer::updateTexture()
{
    if (!m_dirty)
    {
        return;
    }

    if (m_texture == 0 && !initialize())
    {
        return;
    }

    if (!m_image.has_value() || m_image->empty())
    {
        m_hasImage = false;
        m_width = 0;
        m_height = 0;
        m_dirty = false;
        return;
    }

    std::vector<unsigned char> pixels = composeDisplayPixels();
    if (pixels.empty())
    {
        m_hasImage = false;
        m_width = 0;
        m_height = 0;
        m_dirty = false;
        return;
    }

    m_width = m_image->width;
    m_height = m_image->height;
    m_hasImage = true;
    m_dirty = false;

    glBindTexture(GL_TEXTURE_2D, m_texture);
    glTexImage2D(GL_TEXTURE_2D,
                 0,
                 GL_RGBA8,
                 m_width,
                 m_height,
                 0,
                 GL_RGBA,
                 GL_UNSIGNED_BYTE,
                 pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
}

std::vector<unsigned char> ImageRenderer::composeDisplayPixels() const
{
    if (!m_image.has_value() || m_image->empty())
    {
        return {};
    }

    std::vector<unsigned char> result = m_image->pixels;
    if (!m_maskVisible || !m_mask.has_value() || m_mask->empty())
    {
        return result;
    }

    std::vector<unsigned char> maskPixels;
    if (m_mask->width != m_image->width || m_mask->height != m_image->height)
    {
        maskPixels = resizeNearest(*m_mask, m_image->width, m_image->height);
    }
    else
    {
        maskPixels = m_mask->pixels;
    }

    const float overlayAlpha = 120.0f / 255.0f;
    const float overlayColor[3] = {1.0f, 0.0f, 0.0f};

    const size_t pixelCount = static_cast<size_t>(m_image->width) * static_cast<size_t>(m_image->height);
    for (size_t i = 0; i < pixelCount; ++i)
    {
        const size_t idx = i * 4;
        const unsigned char intensity = maskPixels[idx]; // Use red channel
        if (intensity == 0)
        {
            continue;
        }

        const float maskFactor = static_cast<float>(intensity) / 255.0f;
        const float alpha = overlayAlpha * maskFactor;
        for (int channel = 0; channel < 3; ++channel)
        {
            const float base = static_cast<float>(result[idx + channel]) / 255.0f;
            const float blended = overlayColor[channel] * alpha + base * (1.0f - alpha);
            result[idx + channel] = static_cast<unsigned char>(std::clamp(blended * 255.0f, 0.0f, 255.0f));
        }
        result[idx + 3] = 255;
    }

    return result;
}

std::vector<unsigned char> ImageRenderer::resizeNearest(const ImageData& source, int targetWidth, int targetHeight)
{
    if (targetWidth <= 0 || targetHeight <= 0 || source.empty())
    {
        return {};
    }

    std::vector<unsigned char> output(static_cast<size_t>(targetWidth) * static_cast<size_t>(targetHeight) * 4);

    for (int y = 0; y < targetHeight; ++y)
    {
        const int srcY = std::clamp(static_cast<int>(static_cast<float>(y) / targetHeight * source.height), 0, source.height - 1);
        for (int x = 0; x < targetWidth; ++x)
        {
            const int srcX = std::clamp(static_cast<int>(static_cast<float>(x) / targetWidth * source.width), 0, source.width - 1);
            const size_t dstIdx = (static_cast<size_t>(y) * static_cast<size_t>(targetWidth) + static_cast<size_t>(x)) * 4;
            const size_t srcIdx = (static_cast<size_t>(srcY) * static_cast<size_t>(source.width) + static_cast<size_t>(srcX)) * 4;
            output[dstIdx + 0] = source.pixels[srcIdx + 0];
            output[dstIdx + 1] = source.pixels[srcIdx + 1];
            output[dstIdx + 2] = source.pixels[srcIdx + 2];
            output[dstIdx + 3] = source.pixels[srcIdx + 3];
        }
    }

    return output;
}
