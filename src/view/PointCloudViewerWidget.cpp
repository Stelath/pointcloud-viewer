#include "pointcloud_viewer/view/PointCloudViewerWidget.h"

#include <glad/glad.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

namespace
{
constexpr const char* kVertexShaderSource = R"(#version 330 core
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;

uniform mat4 mvp;

out vec3 fragColor;

void main()
{
    fragColor = inColor;
    gl_Position = mvp * vec4(inPosition, 1.0);
    gl_PointSize = 3.0;
}
)";

constexpr const char* kFragmentShaderSource = R"(#version 330 core
in vec3 fragColor;
out vec4 outColor;
void main()
{
    outColor = vec4(fragColor, 1.0);
}
)";

unsigned int compileShader(unsigned int type, const char* source)
{
    const unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    int status = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status != GL_TRUE)
    {
        int logLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
        std::vector<char> log(static_cast<size_t>(logLength) + 1);
        glGetShaderInfoLog(shader, logLength, nullptr, log.data());
        std::cerr << "Shader compilation failed: " << log.data() << std::endl;
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

unsigned int linkProgram(unsigned int vertexShader, unsigned int fragmentShader)
{
    const unsigned int program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    int status = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    if (status != GL_TRUE)
    {
        int logLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
        std::vector<char> log(static_cast<size_t>(logLength) + 1);
        glGetProgramInfoLog(program, logLength, nullptr, log.data());
        std::cerr << "Program linking failed: " << log.data() << std::endl;
        glDeleteProgram(program);
        return 0;
    }
    return program;
}
} // namespace

PointCloudRenderer::~PointCloudRenderer()
{
    shutdown();
}

bool PointCloudRenderer::initialize()
{
    if (!ensureShaders())
    {
        return false;
    }

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);

    const int stride = sizeof(float) * 6;
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(sizeof(float) * 3));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    return true;
}

void PointCloudRenderer::shutdown()
{
    destroyFramebuffer();

    if (m_vbo != 0)
    {
        glDeleteBuffers(1, &m_vbo);
        m_vbo = 0;
    }
    if (m_vao != 0)
    {
        glDeleteVertexArrays(1, &m_vao);
        m_vao = 0;
    }

    if (m_shaderProgram != 0)
    {
        glDeleteProgram(m_shaderProgram);
        m_shaderProgram = 0;
    }
    if (m_vertexShader != 0)
    {
        glDeleteShader(m_vertexShader);
        m_vertexShader = 0;
    }
    if (m_fragmentShader != 0)
    {
        glDeleteShader(m_fragmentShader);
        m_fragmentShader = 0;
    }

    m_pointCount = 0;
    m_hasCloud = false;
}

void PointCloudRenderer::setPointCloud(const PointCloudData& cloud)
{
    m_cloud = cloud;
    m_hasCloud = true;
    m_pendingBufferUpload = true;
    updateCameraForCloud();
}

void PointCloudRenderer::clear()
{
    m_cloud.points.clear();
    m_pointCount = 0;
    m_hasCloud = false;
    m_pendingBufferUpload = true;
}

void PointCloudRenderer::render(int width, int height)
{
    if (width <= 0 || height <= 0)
    {
        return;
    }

    if (!ensureShaders())
    {
        return;
    }

    ensureFramebuffer(width, height);

    if (m_pendingBufferUpload)
    {
        rebuildBuffers();
        m_pendingBufferUpload = false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_PROGRAM_POINT_SIZE);

    glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (m_hasCloud && m_pointCount > 0)
    {
        const float aspect = static_cast<float>(width) / static_cast<float>(height);
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), std::max(aspect, 0.1f), 0.01f, 1000.0f);

        glm::mat4 view = glm::mat4(1.0f);
        view = glm::translate(view, glm::vec3(0.0f, 0.0f, -m_distance));
        view = glm::rotate(view, glm::radians(m_pitch), glm::vec3(1.0f, 0.0f, 0.0f));
        view = glm::rotate(view, glm::radians(m_yaw), glm::vec3(0.0f, 1.0f, 0.0f));
        view = glm::translate(view, -m_cloud.centroid);

        const glm::mat4 mvp = projection * view;

        glUseProgram(m_shaderProgram);
        const int mvpLocation = glGetUniformLocation(m_shaderProgram, "mvp");
        glUniformMatrix4fv(mvpLocation, 1, GL_FALSE, &mvp[0][0]);

        glBindVertexArray(m_vao);
        glDrawArrays(GL_POINTS, 0, m_pointCount);
        glBindVertexArray(0);
        glUseProgram(0);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PointCloudRenderer::handleDrag(float deltaX, float deltaY)
{
    m_yaw += deltaX * 0.4f;
    m_pitch += deltaY * 0.4f;
    m_pitch = std::clamp(m_pitch, -89.0f, 89.0f);
}

void PointCloudRenderer::handleScroll(float offset)
{
    const float factor = std::pow(0.9f, offset);
    m_distance *= factor;
    m_distance = std::clamp(m_distance, 0.1f, 1000.0f);
}

void PointCloudRenderer::resetView()
{
    m_yaw = -45.0f;
    m_pitch = -30.0f;
    updateCameraForCloud();
}

void PointCloudRenderer::rebuildBuffers()
{
    if (m_vbo == 0)
    {
        return;
    }

    if (!m_hasCloud || m_cloud.points.empty())
    {
        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
        glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        m_pointCount = 0;
        return;
    }

    std::vector<float> data;
    data.reserve(m_cloud.points.size() * 6);
    for (const auto& vertex : m_cloud.points)
    {
        data.push_back(vertex.position.x);
        data.push_back(vertex.position.y);
        data.push_back(vertex.position.z);
        data.push_back(vertex.color.r);
        data.push_back(vertex.color.g);
        data.push_back(vertex.color.b);
    }

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(data.size() * sizeof(float)),
                 data.data(),
                 GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    m_pointCount = static_cast<int>(m_cloud.points.size());
}

void PointCloudRenderer::ensureFramebuffer(int width, int height)
{
    if (width == m_fbWidth && height == m_fbHeight && m_fbo != 0)
    {
        return;
    }

    destroyFramebuffer();

    glGenFramebuffers(1, &m_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);

    glGenTextures(1, &m_colorTexture);
    glBindTexture(GL_TEXTURE_2D, m_colorTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_colorTexture, 0);

    glGenRenderbuffers(1, &m_depthRenderbuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, m_depthRenderbuffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_depthRenderbuffer);

    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "Failed to create framebuffer for point cloud renderer" << std::endl;
        destroyFramebuffer();
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    m_fbWidth = width;
    m_fbHeight = height;
}

void PointCloudRenderer::destroyFramebuffer()
{
    if (m_depthRenderbuffer != 0)
    {
        glDeleteRenderbuffers(1, &m_depthRenderbuffer);
        m_depthRenderbuffer = 0;
    }
    if (m_colorTexture != 0)
    {
        glDeleteTextures(1, &m_colorTexture);
        m_colorTexture = 0;
    }
    if (m_fbo != 0)
    {
        glDeleteFramebuffers(1, &m_fbo);
        m_fbo = 0;
    }
    m_fbWidth = 0;
    m_fbHeight = 0;
}

void PointCloudRenderer::updateCameraForCloud()
{
    if (!m_hasCloud || m_cloud.points.empty())
    {
        m_distance = 5.0f;
        return;
    }

    const float radius = std::max(m_cloud.radius, 0.1f);
    m_distance = std::max(radius * 3.0f, 0.5f);
}

bool PointCloudRenderer::ensureShaders()
{
    if (m_shaderProgram != 0)
    {
        return true;
    }

    m_vertexShader = compileShader(GL_VERTEX_SHADER, kVertexShaderSource);
    m_fragmentShader = compileShader(GL_FRAGMENT_SHADER, kFragmentShaderSource);

    if (m_vertexShader == 0 || m_fragmentShader == 0)
    {
        return false;
    }

    m_shaderProgram = linkProgram(m_vertexShader, m_fragmentShader);
    if (m_shaderProgram == 0)
    {
        return false;
    }

    return true;
}
