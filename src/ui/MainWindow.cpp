#include "pointcloud_viewer/ui/MainWindow.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>
#include <sstream>
#include <utility>

namespace
{
constexpr float kStatusBarHeight = 28.0f;

const std::vector<std::string> kImageExtensions = {"png", "jpg", "jpeg", "bmp", "tiff"};
const std::vector<std::string> kMaskExtensions = {"png", "jpg", "jpeg", "bmp"};
const std::vector<std::string> kImageFolders = {"", "images", "image", "img", "imgs"};
const std::vector<std::string> kMaskFolders = {"", "masks", "mask"};

std::string makeFrameLabel(const FrameData& frame, int index)
{
    if (!frame.name.empty())
    {
        return frame.name;
    }
    return "Frame " + std::to_string(index + 1);
}
} // namespace

MainWindow::MainWindow()
    : m_statusMessage("Ready")
{
}

MainWindow::~MainWindow()
{
    shutdown();
}

bool MainWindow::initialize()
{
    if (!m_pointRenderer.initialize())
    {
        showMessage("Failed to initialise point cloud renderer");
        return false;
    }

    if (!m_imageRenderer.initialize())
    {
        showMessage("Failed to initialise image renderer");
        return false;
    }

    m_timeline.onFrameChanged([this](const FrameData& frame) { onFrameChanged(frame); });
    m_timeline.onFramesReset([this]() { onFramesReset(); });

    return true;
}

void MainWindow::shutdown()
{
    m_pointRenderer.shutdown();
    m_imageRenderer.shutdown();
}

void MainWindow::render()
{
    renderDockspace();
    renderControls();
    renderPointCloudView();
    renderImageView();
    renderStatusBar();
    renderFileDialog();

    if (m_pendingPath.has_value())
    {
        const std::string pathString = m_pendingPath->string();
        if (m_pendingMode == FileDialogMode::OpenFile)
        {
            loadPointCloudFile(pathString);
        }
        else
        {
            loadPointCloudFolder(pathString);
        }
        m_pendingPath.reset();
    }
}

void MainWindow::renderDockspace()
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
                                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
                                   ImGuiWindowFlags_MenuBar;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);

    if (ImGui::Begin("##DockSpace", nullptr, windowFlags))
    {
        const ImGuiID dockspaceId = ImGui::GetID("MainDockSpace");
        if (!m_dockInitialized)
        {
            ensureDockspaceLayout(dockspaceId);
        }
        ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
    }
    ImGui::End();

    ImGui::PopStyleVar(2);
}

void MainWindow::renderControls()
{
    if (!ImGui::Begin("Controls"))
    {
        ImGui::End();
        return;
    }

    ImGui::TextUnformatted("Load Data");

    const float buttonWidth = ImGui::GetContentRegionAvail().x;
    std::error_code pathError;
    const std::filesystem::path defaultDirectory = std::filesystem::current_path(pathError);
    const std::filesystem::path fallbackDirectory = pathError ? std::filesystem::path(".") : defaultDirectory;

    if (ImGui::Button("Browse Point Cloud...", ImVec2(buttonWidth, 0.0f)))
    {
        m_fileDialog.mode = FileDialogMode::OpenFile;
        m_fileDialog.title = "Open Point Cloud";
        std::filesystem::path startDir = fallbackDirectory;
        if (!m_lastSelection.empty())
        {
            std::filesystem::path candidate = std::filesystem::path(m_lastSelection).parent_path();
            std::error_code candidateEc;
            if (!candidate.empty() && std::filesystem::exists(candidate, candidateEc) && std::filesystem::is_directory(candidate, candidateEc))
            {
                startDir = candidate;
            }
        }
        m_fileDialog.currentDirectory = startDir;
        m_fileDialog.selectedPath.clear();
        m_fileDialog.resultPath.clear();
        m_fileDialog.active = true;
        m_fileDialog.requestOpen = true;
    }
    if (ImGui::Button("Browse Folder...", ImVec2(buttonWidth, 0.0f)))
    {
        m_fileDialog.mode = FileDialogMode::SelectFolder;
        m_fileDialog.title = "Open Point Cloud Folder";
        std::filesystem::path startDir = fallbackDirectory;
        if (!m_lastSelection.empty())
        {
            std::filesystem::path candidate = std::filesystem::path(m_lastSelection);
            std::error_code candidateEc;
            if (std::filesystem::exists(candidate, candidateEc) && std::filesystem::is_directory(candidate, candidateEc))
            {
                startDir = candidate;
            }
            else
            {
                candidate = candidate.parent_path();
                candidateEc.clear();
                if (!candidate.empty() && std::filesystem::exists(candidate, candidateEc) && std::filesystem::is_directory(candidate, candidateEc))
                {
                    startDir = candidate;
                }
            }
        }
        m_fileDialog.currentDirectory = startDir;
        m_fileDialog.selectedPath.clear();
        m_fileDialog.resultPath.clear();
        m_fileDialog.active = true;
        m_fileDialog.requestOpen = true;
    }

    if (!m_lastSelection.empty())
    {
        ImGui::Spacing();
        ImGui::TextUnformatted("Last selection:");
        ImGui::TextWrapped("%s", m_lastSelection.c_str());
    }

    if (!m_maskToggleEnabled && m_maskVisible)
    {
        m_maskVisible = false;
        m_imageRenderer.setMaskVisible(false);
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Display");

    if (!m_maskToggleEnabled)
    {
        ImGui::BeginDisabled();
    }
    bool maskVisible = m_maskVisible;
    if (ImGui::Checkbox("Show Mask Overlay", &maskVisible))
    {
        m_maskVisible = maskVisible;
        m_imageRenderer.setMaskVisible(m_maskVisible);
    }
    if (!m_maskToggleEnabled)
    {
        ImGui::EndDisabled();
    }

    renderTimelineControls();

    ImGui::End();
}

void MainWindow::renderTimelineControls()
{
    ImGui::Separator();
    ImGui::TextUnformatted("Timeline");

    const int frameCount = m_timeline.frameCount();
    if (frameCount == 0)
    {
        ImGui::TextUnformatted("No frames loaded.");
        return;
    }

    int currentIndex = std::clamp(m_timeline.currentIndex(), 0, frameCount - 1);
    std::string sliderLabel = "Frame##slider";
    if (ImGui::SliderInt(sliderLabel.c_str(), &currentIndex, 0, frameCount - 1))
    {
        m_timeline.setCurrentIndex(currentIndex);
    }

    const ImVec2 listSize = ImVec2(ImGui::GetContentRegionAvail().x, std::max(120.0f, ImGui::GetContentRegionAvail().y));
    if (ImGui::BeginChild("FrameList", listSize, true, ImGuiWindowFlags_HorizontalScrollbar))
    {
        for (int i = 0; i < frameCount; ++i)
        {
            const FrameData* frame = m_timeline.frameAt(i);
            const std::string label = frame ? makeFrameLabel(*frame, i) : "Frame " + std::to_string(i + 1);
            const bool selected = (i == m_timeline.currentIndex());
            if (ImGui::Selectable(label.c_str(), selected))
            {
                m_timeline.setCurrentIndex(i);
            }
        }
    }
    ImGui::EndChild();
}

void MainWindow::renderFileDialog()
{
    if (!m_fileDialog.active)
    {
        return;
    }

    const std::string popupName = m_fileDialog.title.empty() ? "File Dialog" : m_fileDialog.title;

    if (m_fileDialog.requestOpen)
    {
        ImGui::OpenPopup(popupName.c_str());
        m_fileDialog.requestOpen = false;
    }

    ImGui::SetNextWindowSize(ImVec2(720.0f, 480.0f), ImGuiCond_FirstUseEver);

    if (ImGui::BeginPopupModal(popupName.c_str(), nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        std::error_code ec;
        if (m_fileDialog.currentDirectory.empty() || !std::filesystem::exists(m_fileDialog.currentDirectory, ec))
        {
            ec.clear();
            m_fileDialog.currentDirectory = std::filesystem::current_path(ec);
            if (ec)
            {
                m_fileDialog.currentDirectory = std::filesystem::path(".");
            }
        }

        ImGui::TextWrapped("%s", m_fileDialog.currentDirectory.string().c_str());

        if (ImGui::Button("Up"))
        {
            if (m_fileDialog.currentDirectory.has_parent_path())
            {
                m_fileDialog.currentDirectory = m_fileDialog.currentDirectory.parent_path();
                m_fileDialog.selectedPath.clear();
            }
        }

        ImGui::SameLine();
        ImGui::TextUnformatted(" ");

        ImGui::Separator();

        const float listHeight = std::max(260.0f, ImGui::GetContentRegionAvail().y - 50.0f);
        if (ImGui::BeginChild("##file_list", ImVec2(0.0f, listHeight), true, ImGuiWindowFlags_HorizontalScrollbar))
        {
            struct Entry
            {
                std::filesystem::path path;
                bool isDirectory = false;
            };

            std::vector<Entry> entries;
            try
            {
                for (const auto& entry : std::filesystem::directory_iterator(m_fileDialog.currentDirectory, std::filesystem::directory_options::skip_permission_denied))
                {
                    const bool isDir = entry.is_directory();
                    if (isDir)
                    {
                        entries.push_back({entry.path(), true});
                    }
                    else if (m_fileDialog.mode == FileDialogMode::OpenFile)
                    {
                        std::string extension = entry.path().extension().string();
                        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                        if (extension == ".ply")
                        {
                            entries.push_back({entry.path(), false});
                        }
                    }
                }
            }
            catch (const std::filesystem::filesystem_error&)
            {
                // Ignore directories we cannot enumerate.
            }

            std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
                if (a.isDirectory != b.isDirectory)
                {
                    return a.isDirectory > b.isDirectory;
                }
                return a.path.filename().string() < b.path.filename().string();
            });

            for (const Entry& entry : entries)
            {
                const bool isSelected = (!m_fileDialog.selectedPath.empty() && entry.path == m_fileDialog.selectedPath);
                std::string label = entry.path.filename().string();
                if (entry.isDirectory)
                {
                    label += "/";
                }

                if (ImGui::Selectable(label.c_str(), isSelected, ImGuiSelectableFlags_AllowDoubleClick))
                {
                    m_fileDialog.selectedPath = entry.path;
                    if (entry.isDirectory && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    {
                        m_fileDialog.currentDirectory = entry.path;
                        m_fileDialog.selectedPath.clear();
                        break;
                    }
                    if (!entry.isDirectory && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    {
                        m_fileDialog.resultPath = entry.path;
                        m_pendingPath = m_fileDialog.resultPath;
                        m_pendingMode = m_fileDialog.mode;
                        m_fileDialog.active = false;
                        ImGui::CloseCurrentPopup();
                        ImGui::EndChild();
                        ImGui::EndPopup();
                        return;
                    }
                }
            }

            ImGui::EndChild();
        }

        std::filesystem::path candidatePath;
        bool canConfirm = false;
        if (m_fileDialog.mode == FileDialogMode::OpenFile)
        {
            ec.clear();
            if (!m_fileDialog.selectedPath.empty() && std::filesystem::is_regular_file(m_fileDialog.selectedPath, ec))
            {
                candidatePath = m_fileDialog.selectedPath;
                canConfirm = true;
            }
        }
        else
        {
            ec.clear();
            if (!m_fileDialog.selectedPath.empty() && std::filesystem::is_directory(m_fileDialog.selectedPath, ec))
            {
                candidatePath = m_fileDialog.selectedPath;
            }
            else
            {
                candidatePath = m_fileDialog.currentDirectory;
            }
            ec.clear();
            canConfirm = std::filesystem::is_directory(candidatePath, ec);
        }

        if (ImGui::Button("Cancel"))
        {
            m_fileDialog.active = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (!canConfirm)
        {
            ImGui::BeginDisabled();
        }
        if (ImGui::Button("Open"))
        {
            m_fileDialog.active = false;
            ImGui::CloseCurrentPopup();
            m_fileDialog.resultPath = candidatePath;
            m_pendingPath = m_fileDialog.resultPath;
            m_pendingMode = m_fileDialog.mode;
        }
        if (!canConfirm)
        {
            ImGui::EndDisabled();
        }

        ImGui::EndPopup();
    }
    else
    {
        m_fileDialog.active = false;
    }
}

void MainWindow::ensureDockspaceLayout(ImGuiID dockspaceId)
{
    ImGui::DockBuilderRemoveNode(dockspaceId);
    ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::DockBuilderSetNodeSize(dockspaceId, ImGui::GetMainViewport()->WorkSize);

    ImGuiID dockMainId = dockspaceId;
    ImGuiID dockLeftId = ImGui::DockBuilderSplitNode(dockMainId, ImGuiDir_Left, 0.30f, nullptr, &dockMainId);
    ImGuiID dockBottomId = ImGui::DockBuilderSplitNode(dockMainId, ImGuiDir_Down, 0.30f, nullptr, &dockMainId);

    ImGui::DockBuilderDockWindow("Controls", dockLeftId);
    ImGui::DockBuilderDockWindow("Point Cloud", dockMainId);
    ImGui::DockBuilderDockWindow("Image", dockBottomId);
    ImGui::DockBuilderFinish(dockspaceId);

    m_dockInitialized = true;
}

void MainWindow::renderPointCloudView()
{
    if (!ImGui::Begin("Point Cloud"))
    {
        ImGui::End();
        return;
    }

    ImVec2 avail = ImGui::GetContentRegionAvail();
    const int width = std::max(1, static_cast<int>(avail.x));
    const int height = std::max(1, static_cast<int>(avail.y));

    m_pointRenderer.render(width, height);

    if (m_pointRenderer.textureId() != 0)
    {
        const ImTextureID texId = static_cast<ImTextureID>(m_pointRenderer.textureId());
        ImGui::Image(texId,
                     ImVec2(static_cast<float>(width), static_cast<float>(height)),
                     ImVec2(0.0f, 1.0f),
                     ImVec2(1.0f, 0.0f));

        if (ImGui::IsItemHovered())
        {
            const ImVec2 delta = ImGui::GetIO().MouseDelta;
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                m_pointRenderer.handleDrag(delta.x, delta.y);
            }

            const float wheel = ImGui::GetIO().MouseWheel;
            if (wheel != 0.0f)
            {
                m_pointRenderer.handleScroll(wheel);
            }

            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
            {
                m_pointRenderer.resetView();
            }
        }
    }
    else
    {
        ImGui::TextUnformatted("No point cloud loaded.");
    }

    ImGui::End();
}

void MainWindow::renderImageView()
{
    if (m_collapseImageWindow)
    {
        ImGui::SetNextWindowCollapsed(true, ImGuiCond_Always);
        m_collapseImageWindow = false;
    }
    else if (m_expandImageWindow)
    {
        ImGui::SetNextWindowCollapsed(false, ImGuiCond_Always);
        m_expandImageWindow = false;
    }

    if (!ImGui::Begin("Image"))
    {
        ImGui::End();
        return;
    }

    if (!m_imageRenderer.hasImage() || m_imageRenderer.textureId() == 0)
    {
        ImGui::TextUnformatted("No image available.");
        ImGui::End();
        return;
    }

    ImVec2 avail = ImGui::GetContentRegionAvail();
    if (avail.x <= 0.0f || avail.y <= 0.0f)
    {
        ImGui::End();
        return;
    }

    const float aspect = static_cast<float>(m_imageRenderer.width()) / std::max(1, m_imageRenderer.height());
    float drawWidth = avail.x;
    float drawHeight = avail.y;

    if (drawWidth / drawHeight > aspect)
    {
        drawWidth = drawHeight * aspect;
    }
    else
    {
        drawHeight = drawWidth / aspect;
    }

    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (avail.x - drawWidth) * 0.5f));
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::max(0.0f, (avail.y - drawHeight) * 0.5f));

    const ImTextureID texId = static_cast<ImTextureID>(m_imageRenderer.textureId());
    ImGui::Image(texId,
                 ImVec2(drawWidth, drawHeight),
                 ImVec2(0.0f, 1.0f),
                 ImVec2(1.0f, 0.0f));

    ImGui::End();
}

void MainWindow::renderStatusBar()
{
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking |
                             ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y - kStatusBarHeight));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, kStatusBarHeight));

    ImGui::Begin("StatusBar", nullptr, flags);
    ImGui::TextUnformatted(m_statusMessage.c_str());
    ImGui::End();
}

void MainWindow::loadPointCloudFile(const std::string& filePath)
{
    std::string error;
    auto frameOpt = createFrameFromSingleFile(filePath, &error);
    if (!frameOpt.has_value())
    {
        showMessage(error.empty() ? "Failed to load point cloud file" : error);
        return;
    }

    std::vector<FrameData> frames;
    frames.emplace_back(std::move(*frameOpt));
    m_timeline.setFrames(std::move(frames));

    const std::filesystem::path path(filePath);
    m_lastSelection = path.string();
    showMessage("Loaded point cloud " + path.filename().string());
}

void MainWindow::loadPointCloudFolder(const std::string& folderPath)
{
    std::string error;
    std::vector<FrameData> frames = PointCloudLoader::loadFolder(folderPath, &error);
    if (frames.empty())
    {
        showMessage(error.empty() ? "No point clouds found in folder" : error);
        return;
    }

    const std::filesystem::path path(folderPath);
    m_timeline.setFrames(std::move(frames));
    m_lastSelection = path.string();
    showMessage("Loaded frames from " + path.filename().string());
}

std::optional<FrameData> MainWindow::createFrameFromSingleFile(const std::string& filePath, std::string* errorMessage)
{
    std::string loadError;
    auto cloudOpt = PointCloudLoader::loadPointCloud(filePath, &loadError);
    if (!cloudOpt.has_value())
    {
        if (errorMessage)
        {
            *errorMessage = loadError;
        }
        return std::nullopt;
    }

    FrameData frame;
    std::filesystem::path path(filePath);
    frame.name = path.stem().string();
    frame.pointCloudPath = path.string();
    frame.cloud = std::move(*cloudOpt);

    const std::string imagePath = findRelatedFile(filePath, kImageFolders, kImageExtensions);
    if (!imagePath.empty())
    {
        auto imageOpt = PointCloudLoader::loadImage(imagePath);
        if (imageOpt.has_value())
        {
            frame.image = std::move(*imageOpt);
        }
    }

    const std::string maskPath = findRelatedFile(filePath, kMaskFolders, kMaskExtensions);
    if (!maskPath.empty())
    {
        auto maskOpt = PointCloudLoader::loadImage(maskPath);
        if (maskOpt.has_value())
        {
            frame.mask = std::move(*maskOpt);
        }
    }

    return frame;
}

void MainWindow::onFrameChanged(const FrameData& frame)
{
    m_pointRenderer.setPointCloud(frame.cloud);

    m_maskToggleEnabled = frame.mask.has_value();
    if (!m_maskToggleEnabled)
    {
        m_maskVisible = false;
    }

    m_imageRenderer.setFrame(frame.image, frame.mask, m_maskVisible && m_maskToggleEnabled);

    const bool hasImage = m_imageRenderer.hasImage();
    if (hasImage && !m_previousImageAvailable)
    {
        m_expandImageWindow = true;
    }
    if (!hasImage)
    {
        m_collapseImageWindow = true;
        m_expandImageWindow = false;
    }
    m_previousImageAvailable = hasImage;

    const int index = std::max(0, m_timeline.currentIndex());
    const std::string label = makeFrameLabel(frame, index);
    showMessage("Displaying " + label);
}

void MainWindow::onFramesReset()
{
    m_lastFrameCount = m_timeline.frameCount();
    if (m_lastFrameCount == 0)
    {
        m_pointRenderer.clear();
        m_imageRenderer.setFrame(std::nullopt, std::nullopt, false);
        m_maskToggleEnabled = false;
        m_maskVisible = false;
        m_previousImageAvailable = false;
        m_collapseImageWindow = true;
        m_expandImageWindow = false;
        showMessage("No frames loaded");
    }
}

void MainWindow::showMessage(const std::string& text)
{
    m_statusMessage = text;
}

std::string MainWindow::findRelatedFile(const std::string& basePath,
                                        const std::vector<std::string>& candidateFolders,
                                        const std::vector<std::string>& extensions)
{
    const std::filesystem::path base(basePath);
    const std::filesystem::path baseDir = base.parent_path();
    const std::string stem = base.stem().string();

    for (const auto& folder : candidateFolders)
    {
        std::filesystem::path searchDir = folder.empty() ? baseDir : baseDir / folder;
        std::error_code ec;
        if (!std::filesystem::exists(searchDir, ec))
        {
            continue;
        }

        for (const auto& ext : extensions)
        {
            const std::filesystem::path candidate = searchDir / std::filesystem::path(stem + "." + ext);
            if (std::filesystem::exists(candidate, ec))
            {
                return candidate.string();
            }
        }
    }

    return {};
}
