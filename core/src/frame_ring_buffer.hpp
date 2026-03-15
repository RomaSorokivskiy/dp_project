#pragma once

#include <cstdint>
#include <deque>
#include <mutex>
#include <opencv2/opencv.hpp>
#include <vector>

struct BufferedFrame
{
    cv::Mat frameBgr;
    cv::Mat annotatedBgr;
    std::int64_t timestampUs = 0;
    int frameId = 0;
};

class FrameRingBuffer
{
public:
    void set_capacity(std::size_t capacity)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        capacity_ = capacity > 0 ? capacity : 1;
        trim_locked();
    }

    void push(const cv::Mat& frameBgr, const cv::Mat& annotatedBgr, std::int64_t timestampUs, int frameId)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        buffer_.push_back(BufferedFrame{frameBgr.clone(), annotatedBgr.clone(), timestampUs, frameId});
        trim_locked();
    }

    std::vector<BufferedFrame> snapshot() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return std::vector<BufferedFrame>(buffer_.begin(), buffer_.end());
    }

    void clear()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        buffer_.clear();
    }

private:
    void trim_locked()
    {
        while (buffer_.size() > capacity_)
        {
            buffer_.pop_front();
        }
    }

    mutable std::mutex mutex_;
    std::deque<BufferedFrame> buffer_;
    std::size_t capacity_ = 12;
};
