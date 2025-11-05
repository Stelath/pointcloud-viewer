#pragma once

#include "pointcloud_viewer/core/PointCloudLoader.h"
#include "pointcloud_viewer/core/TimelineController.h"
#include "pointcloud_viewer/view/ImageViewerWidget.h"
#include "pointcloud_viewer/view/PointCloudViewerWidget.h"

#include <imgui.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

class MainWindow
{
public:
    MainWindow();
    ~MainWindow();

    bool initialize();
    void shutdown();

    void render();

private:
    void renderDockspace();
    void renderControls();
    void renderPointCloudView();
    void renderImageView();
    void renderStatusBar();
    void renderTimelineControls();
    void renderFileDialog();
    void ensureDockspaceLayout(ImGuiID dockspaceId);

    void loadPointCloudFile(const std::string& filePath);
    void loadPointCloudFolder(const std::string& folderPath);
    std::optional<FrameData> createFrameFromSingleFile(const std::string& filePath, std::string* errorMessage);

    void onFrameChanged(const FrameData& frame);
    void onFramesReset();
    void showMessage(const std::string& text);

    static std::string findRelatedFile(const std::string& basePath,
                                       const std::vector<std::string>& candidateFolders,
                                       const std::vector<std::string>& extensions);

    enum class FileDialogMode
    {
        OpenFile,
        SelectFolder
    };

    struct FileDialogState
    {
        bool active = false;
        bool requestOpen = false;
        FileDialogMode mode = FileDialogMode::OpenFile;
        std::filesystem::path currentDirectory;
        std::filesystem::path selectedPath;
        std::filesystem::path resultPath;
        std::string title;
    };

    TimelineController m_timeline;
    PointCloudRenderer m_pointRenderer;
    ImageRenderer m_imageRenderer;

    std::string m_statusMessage;
    std::string m_lastSelection;

    bool m_maskToggleEnabled = false;
    bool m_maskVisible = false;
    int m_lastFrameCount = 0;
    bool m_dockInitialized = false;
    bool m_expandImageWindow = false;
    bool m_collapseImageWindow = false;
    bool m_previousImageAvailable = false;

    FileDialogState m_fileDialog;
    std::optional<std::filesystem::path> m_pendingPath;
    FileDialogMode m_pendingMode = FileDialogMode::OpenFile;
};
