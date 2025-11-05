#pragma once

#include "pointcloud_viewer/core/PointCloudData.h"

#include <functional>
#include <vector>

class TimelineController
{
public:
    using FrameChangedCallback = std::function<void(const FrameData&)>;
    using FramesResetCallback = std::function<void()>;

    TimelineController() = default;

    void setFrames(std::vector<FrameData>&& frames);
    int frameCount() const { return static_cast<int>(m_frames.size()); }
    int currentIndex() const { return m_currentIndex; }
    const FrameData* currentFrame() const;
    const FrameData* frameAt(int index) const;
    const std::vector<FrameData>& frames() const { return m_frames; }

    void setCurrentIndex(int index);

    void onFrameChanged(FrameChangedCallback callback) { m_frameChanged = std::move(callback); }
    void onFramesReset(FramesResetCallback callback) { m_framesReset = std::move(callback); }

private:
    void emitFrameChanged();
    void emitFramesReset();

    std::vector<FrameData> m_frames;
    int m_currentIndex = -1;

    FrameChangedCallback m_frameChanged;
    FramesResetCallback m_framesReset;
};
