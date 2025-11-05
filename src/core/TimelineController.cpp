#include "pointcloud_viewer/core/TimelineController.h"

#include <algorithm>

void TimelineController::setFrames(std::vector<FrameData>&& frames)
{
    m_frames = std::move(frames);
    if (m_frames.empty())
    {
        m_currentIndex = -1;
    }
    else
    {
        m_currentIndex = 0;
    }

    emitFramesReset();
    emitFrameChanged();
}

const FrameData* TimelineController::currentFrame() const
{
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_frames.size()))
    {
        return nullptr;
    }
    return &m_frames[m_currentIndex];
}

const FrameData* TimelineController::frameAt(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_frames.size()))
    {
        return nullptr;
    }
    return &m_frames[index];
}

void TimelineController::setCurrentIndex(int index)
{
    if (m_frames.empty())
    {
        if (m_currentIndex != -1)
        {
            m_currentIndex = -1;
            emitFrameChanged();
        }
        return;
    }

    index = std::clamp(index, 0, static_cast<int>(m_frames.size()) - 1);
    if (index == m_currentIndex)
    {
        return;
    }

    m_currentIndex = index;
    emitFrameChanged();
}

void TimelineController::emitFrameChanged()
{
    if (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_frames.size()) && m_frameChanged)
    {
        m_frameChanged(m_frames[m_currentIndex]);
    }
}

void TimelineController::emitFramesReset()
{
    if (m_framesReset)
    {
        m_framesReset();
    }
}
