#pragma once

#include "pointcloud_viewer/core/PointCloudData.h"

#include <optional>

class PointCloudRenderer
{
public:
    PointCloudRenderer() = default;
    ~PointCloudRenderer();

    bool initialize();
    void shutdown();

    void setPointCloud(const PointCloudData& cloud);
    void clear();

    void render(int width, int height);
    unsigned int textureId() const { return m_colorTexture; }

    void handleDrag(float deltaX, float deltaY);
    void handleScroll(float offset);
    void resetView();

private:
    void rebuildBuffers();
    void ensureFramebuffer(int width, int height);
    void destroyFramebuffer();
    void updateCameraForCloud();
    bool ensureShaders();

    PointCloudData m_cloud;
    bool m_hasCloud = false;

    unsigned int m_shaderProgram = 0;
    unsigned int m_vertexShader = 0;
    unsigned int m_fragmentShader = 0;
    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;

    unsigned int m_fbo = 0;
    unsigned int m_colorTexture = 0;
    unsigned int m_depthRenderbuffer = 0;
    int m_fbWidth = 0;
    int m_fbHeight = 0;

    int m_pointCount = 0;

    float m_yaw = -45.0f;
    float m_pitch = -30.0f;
    float m_distance = 5.0f;

    bool m_pendingBufferUpload = false;
};
