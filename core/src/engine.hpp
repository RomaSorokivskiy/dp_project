#pragma once

#include "blocking_queue.hpp"
#include "frame_ring_buffer.hpp"
#include "overlay_renderer.hpp"
#include "static_presence_detector.hpp"
#include "video_event_writer.hpp"
#include "../include/dp_core/api.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <opencv2/opencv.hpp>
#include <string>
#include <thread>

class Engine
{
public:
    Engine();
    ~Engine();

    bool init(const DpEngineConfig& config);
    bool start();
    void stop();
    void shutdown();

    bool get_latest_state(DpTargetState& outState);
    bool get_latest_frame_rgba(std::uint8_t* dst, int dstSize, int& outWidth, int& outHeight);
    std::string last_error() const;

private:
    struct SharedFrame
    {
        cv::Mat bgr;
        std::int64_t timestampUs = 0;
        int frameId = 0;
    };

    struct ActiveRecording
    {
        bool active = false;
        int eventId = 0;
        int postFramesRemaining = 0;
        int lastFrameId = -1;
        EventMetrics metrics;
        std::vector<BufferedFrame> frames;
        cv::Mat thumbnailFrame;
    };

    static std::int64_t now_us();
    static cv::Rect clamp_rect(const DpRect& rect, int width, int height);
    static bool point_inside(const cv::Point2f& p, const cv::Rect& r);
    static cv::Rect expand_rect(const cv::Rect& rect, int margin, int maxWidth, int maxHeight);

    void capture_loop();
    void processing_loop();
    void writer_loop();

    void set_error(std::string message);
    void clear_error();
    void update_idle_preview(const cv::Mat& frameBgr);
    void finalize_active_recording();
    void append_recording_frame(const cv::Mat& frameBgr, const cv::Mat& annotatedBgr, std::int64_t timestampUs, int frameId);
    cv::Mat make_annotated_frame(const cv::Mat& frame, const DpTargetState& state, const cv::Rect& roi, const cv::Rect& zoneA, const cv::Rect& zoneB, const std::string& reason) const;

    DpEngineConfig config_{};
    std::filesystem::path outputDir_;

    mutable std::mutex errorMutex_;
    std::string lastError_;

    std::atomic<bool> initialized_{false};
    std::atomic<bool> captureRunning_{false};
    std::atomic<bool> processingRunning_{false};
    std::atomic<bool> writerRunning_{false};

    std::thread captureThread_;
    std::thread processingThread_;
    std::thread writerThread_;

    cv::VideoCapture captureDevice_;

    mutable std::mutex latestFrameMutex_;
    SharedFrame latestCapturedFrame_;
    bool hasLatestCapturedFrame_ = false;
    std::condition_variable latestFrameCv_;

    mutable std::mutex stateMutex_;
    DpTargetState latestState_{};
    cv::Mat latestPreviewRgba_;

    cv::Ptr<cv::BackgroundSubtractorMOG2> subtractor_;
    StaticPresenceDetector presenceDetector_;
    FrameRingBuffer preTriggerBuffer_;
    BlockingQueue<EventVideoJob> eventQueue_;
    std::unique_ptr<VideoEventWriter> eventWriter_;

    int eventCounter_ = 0;
    int confirmCounter_ = 0;
    int lostTrackFrames_ = 0;
    std::int64_t lastTriggerUs_ = 0;
    cv::Point2f lastCentroid_{-1.0f, -1.0f};
    std::int64_t lastCentroidTsUs_ = 0;
    cv::Rect lastKnownBox_;
    std::deque<cv::Point> trailPoints_;
    std::string lastTriggerReason_ = "monitoring";
    ActiveRecording activeRecording_;
    int currentTrackFirstFrame_ = 0;
    int currentTrackZoneAFrame_ = 0;
    int currentTrackZoneBFrame_ = 0;

    int warmupFramesSeen_ = 0;
    std::int64_t previousCaptureTsUs_ = 0;
    float captureFps_ = 0.0f;
};
