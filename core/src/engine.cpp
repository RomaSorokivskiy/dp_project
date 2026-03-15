#include "engine.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>
#include <sstream>
#include <thread>
#include <vector>

using namespace std::chrono;

namespace
{
    constexpr int kWarmupFrames = 24;
    constexpr int kWarmupTimeoutMs = 3000;
    constexpr int kMaxLostTrackFrames = 12;
    constexpr int kPresenceMarginPx = 14;
    constexpr double kPresenceAlpha = 0.02;
    constexpr std::size_t kMaxTrailPoints = 20;

    int trigger_mode_from_state(const DpTargetState& state)
    {
        if (!state.hasTarget)
        {
            return 0;
        }
        return state.staticConfirmed ? 2 : 1;
    }

    std::string trigger_reason_from_state(const DpTargetState& state)
    {
        if (!state.hasTarget)
        {
            return "monitoring";
        }
        if (state.staticConfirmed)
        {
            return state.insideZoneB ? "static presence in zone B" : "static presence lock";
        }
        if (state.insideZoneB)
        {
            return "motion target in zone B";
        }
        if (state.insideZoneA)
        {
            return "motion target in zone A";
        }
        return "motion target";
    }

    std::string observation_quality(float presenceScore, float speedPxS, int insideZoneB)
    {
        if (insideZoneB && presenceScore > 0.65f && speedPxS < 550.0f)
        {
            return "high";
        }
        if (presenceScore > 0.35f)
        {
            return "medium";
        }
        return "low";
    }

    std::string scene_complexity(float processingMs, float presenceScore, float speedPxS)
    {
        if (processingMs > 14.0f || presenceScore < 0.25f || speedPxS > 600.0f)
        {
            return "complex";
        }
        if (processingMs > 8.0f || presenceScore < 0.45f || speedPxS > 300.0f)
        {
            return "moderate";
        }
        return "simple";
    }

    std::string background_stability(float presenceScore, float processingMs)
    {
        if (presenceScore > 0.65f && processingMs < 8.0f)
        {
            return "stable";
        }
        if (presenceScore > 0.35f && processingMs < 15.0f)
        {
            return "mixed";
        }
        return "unstable";
    }

    std::string now_local_string()
    {
        const std::time_t now = std::time(nullptr);
        std::tm tmLocal{};
    #ifdef _WIN32
        localtime_s(&tmLocal, &now);
    #else
        localtime_r(&now, &tmLocal);
    #endif
        char buffer[32]{};
        std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &tmLocal);
        return std::string(buffer);
    }
}

Engine::Engine() = default;

Engine::~Engine()
{
    shutdown();
}

bool Engine::init(const DpEngineConfig& config)
{
    shutdown();
    clear_error();

    config_ = config;
    outputDir_ = config.outputDir ? std::filesystem::path(config.outputDir) : std::filesystem::path("captures_v14");
    std::filesystem::create_directories(outputDir_);

    preTriggerBuffer_.set_capacity(static_cast<std::size_t>(std::max(config_.preTriggerFrames, 1)));
    subtractor_ = cv::createBackgroundSubtractorMOG2();
    presenceDetector_.reset();
    eventWriter_ = std::make_unique<VideoEventWriter>(outputDir_, 30.0);
    eventQueue_.clear();

    eventCounter_ = 0;
    confirmCounter_ = 0;
    lostTrackFrames_ = 0;
    lastTriggerUs_ = 0;
    lastCentroid_ = {-1.0f, -1.0f};
    lastCentroidTsUs_ = 0;
    lastKnownBox_ = cv::Rect();
    trailPoints_.clear();
    lastTriggerReason_ = "monitoring";
    activeRecording_ = ActiveRecording{};
    currentTrackFirstFrame_ = 0;
    currentTrackZoneAFrame_ = 0;
    currentTrackZoneBFrame_ = 0;
    warmupFramesSeen_ = 0;
    previousCaptureTsUs_ = 0;
    captureFps_ = 0.0f;

    {
        std::scoped_lock lock(stateMutex_);
        std::memset(&latestState_, 0, sizeof(latestState_));
        latestPreviewRgba_.release();
    }

    captureDevice_.open(config_.cameraIndex);
    if (!captureDevice_.isOpened())
    {
        set_error("Failed to open camera during init.");
        return false;
    }

    if (config_.captureWidth > 0)
    {
        captureDevice_.set(cv::CAP_PROP_FRAME_WIDTH, config_.captureWidth);
    }
    if (config_.captureHeight > 0)
    {
        captureDevice_.set(cv::CAP_PROP_FRAME_HEIGHT, config_.captureHeight);
    }

    captureRunning_ = true;
    captureThread_ = std::thread(&Engine::capture_loop, this);

    const auto deadline = steady_clock::now() + milliseconds(kWarmupTimeoutMs);
    while (steady_clock::now() < deadline)
    {
        {
            std::scoped_lock lock(latestFrameMutex_);
            if (warmupFramesSeen_ >= kWarmupFrames)
            {
                initialized_ = true;
                {
                    std::scoped_lock stateLock(stateMutex_);
                    latestState_.cameraReady = 1;
                }
                return true;
            }
        }
        std::this_thread::sleep_for(milliseconds(20));
    }

    if (warmupFramesSeen_ > 0)
    {
        initialized_ = true;
        {
            std::scoped_lock stateLock(stateMutex_);
            latestState_.cameraReady = 1;
        }
        return true;
    }

    set_error("Camera opened but did not produce frames during warmup.");
    shutdown();
    return false;
}

bool Engine::start()
{
    if (!initialized_)
    {
        set_error("Engine is not initialized.");
        return false;
    }

    clear_error();

    if (processingRunning_)
    {
        return true;
    }

    subtractor_ = cv::createBackgroundSubtractorMOG2();
    presenceDetector_.reset();
    preTriggerBuffer_.clear();
    confirmCounter_ = 0;
    lostTrackFrames_ = 0;
    lastCentroid_ = {-1.0f, -1.0f};
    lastCentroidTsUs_ = 0;
    lastKnownBox_ = cv::Rect();
    trailPoints_.clear();
    activeRecording_ = ActiveRecording{};
    currentTrackFirstFrame_ = 0;
    currentTrackZoneAFrame_ = 0;
    currentTrackZoneBFrame_ = 0;
    lastTriggerReason_ = "monitoring";

    writerRunning_ = true;
    processingRunning_ = true;

    writerThread_ = std::thread(&Engine::writer_loop, this);
    processingThread_ = std::thread(&Engine::processing_loop, this);

    return true;
}

void Engine::stop()
{
    if (!processingRunning_ && !writerRunning_)
    {
        return;
    }

    processingRunning_ = false;
    latestFrameCv_.notify_all();

    if (processingThread_.joinable())
    {
        processingThread_.join();
    }

    if (activeRecording_.active)
    {
        finalize_active_recording();
    }

    writerRunning_ = false;
    eventQueue_.notify_all();

    if (writerThread_.joinable())
    {
        writerThread_.join();
    }

    {
        std::scoped_lock lock(stateMutex_);
        latestState_.isRecording = 0;
    }
}

void Engine::shutdown()
{
    stop();

    captureRunning_ = false;
    latestFrameCv_.notify_all();
    if (captureThread_.joinable())
    {
        captureThread_.join();
    }

    if (captureDevice_.isOpened())
    {
        captureDevice_.release();
    }

    initialized_ = false;
    subtractor_.release();
    presenceDetector_.reset();
    eventWriter_.reset();
    eventQueue_.clear();
}

bool Engine::get_latest_state(DpTargetState& outState)
{
    std::scoped_lock lock(stateMutex_);
    outState = latestState_;
    return true;
}

bool Engine::get_latest_frame_rgba(std::uint8_t* dst, int dstSize, int& outWidth, int& outHeight)
{
    std::scoped_lock lock(stateMutex_);

    if (latestPreviewRgba_.empty())
    {
        outWidth = 0;
        outHeight = 0;
        return false;
    }

    const int required = static_cast<int>(latestPreviewRgba_.total() * latestPreviewRgba_.elemSize());
    if (dst == nullptr || dstSize < required)
    {
        outWidth = latestPreviewRgba_.cols;
        outHeight = latestPreviewRgba_.rows;
        return false;
    }

    std::memcpy(dst, latestPreviewRgba_.data, static_cast<std::size_t>(required));
    outWidth = latestPreviewRgba_.cols;
    outHeight = latestPreviewRgba_.rows;
    return true;
}

std::string Engine::last_error() const
{
    std::scoped_lock lock(errorMutex_);
    return lastError_;
}

std::int64_t Engine::now_us()
{
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

cv::Rect Engine::clamp_rect(const DpRect& rect, int width, int height)
{
    const int x = std::clamp(rect.x, 0, width);
    const int y = std::clamp(rect.y, 0, height);
    const int w = std::clamp(rect.w, 0, width - x);
    const int h = std::clamp(rect.h, 0, height - y);
    return cv::Rect(x, y, w, h);
}

bool Engine::point_inside(const cv::Point2f& p, const cv::Rect& r)
{
    return p.x >= static_cast<float>(r.x) &&
           p.y >= static_cast<float>(r.y) &&
           p.x < static_cast<float>(r.x + r.width) &&
           p.y < static_cast<float>(r.y + r.height);
}

cv::Rect Engine::expand_rect(const cv::Rect& rect, int margin, int maxWidth, int maxHeight)
{
    cv::Rect expanded(rect.x - margin, rect.y - margin, rect.width + margin * 2, rect.height + margin * 2);
    expanded &= cv::Rect(0, 0, maxWidth, maxHeight);
    return expanded;
}

void Engine::capture_loop()
{
    int frameId = 0;

    while (captureRunning_)
    {
        cv::Mat frame;
        if (!captureDevice_.read(frame) || frame.empty())
        {
            std::this_thread::sleep_for(milliseconds(2));
            continue;
        }

        const auto tsUs = now_us();
        if (previousCaptureTsUs_ > 0)
        {
            const double dt = static_cast<double>(tsUs - previousCaptureTsUs_) / 1'000'000.0;
            if (dt > 0.0)
            {
                captureFps_ = static_cast<float>(1.0 / dt);
            }
        }
        previousCaptureTsUs_ = tsUs;

        SharedFrame shared;
        shared.bgr = frame;
        shared.timestampUs = tsUs;
        shared.frameId = ++frameId;

        {
            std::lock_guard<std::mutex> lock(latestFrameMutex_);
            latestCapturedFrame_ = shared;
            hasLatestCapturedFrame_ = true;
            warmupFramesSeen_ = shared.frameId;
        }

        if (!processingRunning_)
        {
            update_idle_preview(frame);
        }

        {
            std::scoped_lock lock(stateMutex_);
            latestState_.frameId = shared.frameId;
            latestState_.captureTimestampUs = shared.timestampUs;
            latestState_.cameraReady = 1;
            latestState_.captureFps = captureFps_;
        }

        latestFrameCv_.notify_all();
    }
}

void Engine::processing_loop()
{
    while (processingRunning_)
    {
        SharedFrame current;
        {
            std::unique_lock<std::mutex> lock(latestFrameMutex_);
            latestFrameCv_.wait(lock, [&] { return hasLatestCapturedFrame_ || !processingRunning_; });
            if (!processingRunning_)
            {
                break;
            }
            current = latestCapturedFrame_;
            hasLatestCapturedFrame_ = false;
        }

        if (current.bgr.empty())
        {
            continue;
        }

        const auto t0 = now_us();

        cv::Mat proc;
        cv::resize(current.bgr, proc, cv::Size(config_.procWidth, config_.procHeight), 0.0, 0.0, cv::INTER_LINEAR);

        cv::Mat gray;
        cv::cvtColor(proc, gray, cv::COLOR_BGR2GRAY);

        int blurKernel = std::max(1, config_.blurKernel);
        if (blurKernel % 2 == 0)
        {
            ++blurKernel;
        }
        if (blurKernel > 1)
        {
            cv::GaussianBlur(gray, gray, cv::Size(blurKernel, blurKernel), 0.0);
        }

        cv::Rect roi = clamp_rect(config_.roi, proc.cols, proc.rows);
        if (roi.width <= 0 || roi.height <= 0)
        {
            roi = cv::Rect(0, 0, proc.cols, proc.rows);
        }

        cv::Mat roiGray = gray(roi);
        cv::Mat fgMask;
        subtractor_->apply(roiGray, fgMask, 0.01);

        cv::threshold(fgMask, fgMask, config_.thresholdValue, 255, cv::THRESH_BINARY);

        const int morph = std::max(1, config_.morphKernel);
        const cv::Mat morphKernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(morph, morph));
        cv::morphologyEx(fgMask, fgMask, cv::MORPH_OPEN, morphKernel);
        cv::morphologyEx(fgMask, fgMask, cv::MORPH_CLOSE, morphKernel);

        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(fgMask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

        DpTargetState state{};
        state.frameId = current.frameId;
        state.captureTimestampUs = current.timestampUs;
        state.detectTimestampUs = now_us();
        state.cameraReady = 1;
        state.captureFps = captureFps_;
        state.isRecording = activeRecording_.active ? 1 : 0;
        state.triggerMode = 0;

        cv::Rect bestBox;
        double bestArea = 0.0;
        for (const auto& contour : contours)
        {
            const double area = cv::contourArea(contour);
            if (area < static_cast<double>(config_.minArea))
            {
                continue;
            }

            const cv::Rect localBox = cv::boundingRect(contour);
            if (area > bestArea)
            {
                bestArea = area;
                bestBox = cv::Rect(localBox.x + roi.x, localBox.y + roi.y, localBox.width, localBox.height);
            }
        }

        const cv::Rect zoneA = clamp_rect(config_.zoneA, proc.cols, proc.rows);
        const cv::Rect zoneB = clamp_rect(config_.zoneB, proc.cols, proc.rows);

        if (bestArea > 0.0)
        {
            state.hasTarget = 1;
            state.bbox = DpRect{bestBox.x, bestBox.y, bestBox.width, bestBox.height};
            const cv::Point2f centroid{
                static_cast<float>(bestBox.x + bestBox.width / 2.0f),
                static_cast<float>(bestBox.y + bestBox.height / 2.0f)
            };
            state.centroidX = centroid.x;
            state.centroidY = centroid.y;

            if (lastCentroidTsUs_ > 0)
            {
                const float dx = centroid.x - lastCentroid_.x;
                const float dy = centroid.y - lastCentroid_.y;
                const float distance = std::sqrt(dx * dx + dy * dy);
                const double dtSec = static_cast<double>(state.detectTimestampUs - lastCentroidTsUs_) / 1'000'000.0;
                if (dtSec > 0.0)
                {
                    state.speedPxS = static_cast<float>(distance / dtSec);
                }
            }

            lastCentroid_ = centroid;
            lastCentroidTsUs_ = state.detectTimestampUs;
            lastKnownBox_ = bestBox;
            lostTrackFrames_ = 0;
            state.staticConfirmed = 0;
            state.triggerMode = 1;
            trailPoints_.push_back(cv::Point(static_cast<int>(centroid.x), static_cast<int>(centroid.y)));
            if (trailPoints_.size() > kMaxTrailPoints)
            {
                trailPoints_.pop_front();
            }
        }
        else
        {
            if (lastKnownBox_.area() > 0 && lostTrackFrames_ < kMaxLostTrackFrames)
            {
                ++lostTrackFrames_;
                const cv::Rect probe = expand_rect(lastKnownBox_, kPresenceMarginPx, proc.cols, proc.rows);
                float presenceScore = 0.0f;
                const int presenceThreshold = std::max(12, config_.thresholdValue / 8);
                const int presencePixels = std::max(40, config_.minArea / 3);

                if (presenceDetector_.confirm(gray, probe, presenceThreshold, presencePixels, presenceScore))
                {
                    state.hasTarget = 1;
                    state.staticConfirmed = 1;
                    state.presenceScore = presenceScore;
                    state.bbox = DpRect{lastKnownBox_.x, lastKnownBox_.y, lastKnownBox_.width, lastKnownBox_.height};
                    state.centroidX = static_cast<float>(lastKnownBox_.x + lastKnownBox_.width / 2.0f);
                    state.centroidY = static_cast<float>(lastKnownBox_.y + lastKnownBox_.height / 2.0f);
                    state.speedPxS = 0.0f;
                    state.triggerMode = 2;
                    trailPoints_.push_back(cv::Point(static_cast<int>(state.centroidX), static_cast<int>(state.centroidY)));
                    if (trailPoints_.size() > kMaxTrailPoints)
                    {
                        trailPoints_.pop_front();
                    }
                }
                else if (lostTrackFrames_ >= kMaxLostTrackFrames - 1)
                {
                    lastKnownBox_ = cv::Rect();
                    lostTrackFrames_ = 0;
                    lastCentroid_ = {-1.0f, -1.0f};
                    lastCentroidTsUs_ = 0;
                    trailPoints_.clear();
                    currentTrackFirstFrame_ = 0;
                    currentTrackZoneAFrame_ = 0;
                    currentTrackZoneBFrame_ = 0;
                }
            }
            else
            {
                lastKnownBox_ = cv::Rect();
                lostTrackFrames_ = 0;
                lastCentroid_ = {-1.0f, -1.0f};
                lastCentroidTsUs_ = 0;
                trailPoints_.clear();
                currentTrackFirstFrame_ = 0;
                currentTrackZoneAFrame_ = 0;
                currentTrackZoneBFrame_ = 0;
            }
        }

        if (state.hasTarget)
        {
            if (currentTrackFirstFrame_ == 0)
            {
                currentTrackFirstFrame_ = current.frameId;
            }
            const cv::Point2f centroid{state.centroidX, state.centroidY};
            state.insideZoneA = point_inside(centroid, zoneA) ? 1 : 0;
            state.insideZoneB = point_inside(centroid, zoneB) ? 1 : 0;
            if (state.insideZoneA && currentTrackZoneAFrame_ == 0)
            {
                currentTrackZoneAFrame_ = current.frameId;
            }
            if (state.insideZoneB && currentTrackZoneBFrame_ == 0)
            {
                currentTrackZoneBFrame_ = current.frameId;
            }
        }

        if (state.hasTarget && state.insideZoneB)
        {
            ++confirmCounter_;
        }
        else
        {
            confirmCounter_ = 0;
        }

        const auto t1 = now_us();
        state.processingMs = static_cast<float>((t1 - t0) / 1000.0);
        state.eventCount = eventCounter_;
        state.triggerMode = trigger_mode_from_state(state);

        const std::string reason = trigger_reason_from_state(state);
        cv::Mat annotated = make_annotated_frame(proc, state, roi, zoneA, zoneB, reason);
        preTriggerBuffer_.push(proc, annotated, current.timestampUs, current.frameId);

        if (activeRecording_.active)
        {
            append_recording_frame(proc, annotated, current.timestampUs, current.frameId);
            if (activeRecording_.postFramesRemaining > 0)
            {
                --activeRecording_.postFramesRemaining;
            }
            if (activeRecording_.postFramesRemaining <= 0)
            {
                finalize_active_recording();
            }
        }

        const bool cooldownOk = (lastTriggerUs_ == 0) || ((t1 - lastTriggerUs_) / 1000 >= config_.cooldownMs);
        if (state.hasTarget && state.insideZoneB && confirmCounter_ >= std::max(1, config_.zoneConfirmFrames) && cooldownOk)
        {
            ++eventCounter_;
            lastTriggerUs_ = t1;
            confirmCounter_ = 0;
            lastTriggerReason_ = reason;

            activeRecording_ = ActiveRecording{};
            activeRecording_.active = true;
            activeRecording_.eventId = eventCounter_;
            activeRecording_.postFramesRemaining = std::max(1, config_.postTriggerFrames);
            activeRecording_.lastFrameId = current.frameId;
            activeRecording_.frames = preTriggerBuffer_.snapshot();
            activeRecording_.thumbnailFrame = annotated.clone();

            activeRecording_.metrics.eventId = eventCounter_;
            activeRecording_.metrics.frameId = state.frameId;
            activeRecording_.metrics.frameDetected = currentTrackFirstFrame_ > 0 ? currentTrackFirstFrame_ : state.frameId;
            activeRecording_.metrics.frameZoneAEnter = currentTrackZoneAFrame_ > 0 ? currentTrackZoneAFrame_ : state.frameId;
            activeRecording_.metrics.frameZoneBEnter = currentTrackZoneBFrame_ > 0 ? currentTrackZoneBFrame_ : state.frameId;
            activeRecording_.metrics.frameTrigger = state.frameId;
            activeRecording_.metrics.captureTimestampUs = state.captureTimestampUs;
            activeRecording_.metrics.detectTimestampUs = state.detectTimestampUs;
            activeRecording_.metrics.triggerTimestampUs = t1;
            activeRecording_.metrics.bboxX = state.bbox.x;
            activeRecording_.metrics.bboxY = state.bbox.y;
            activeRecording_.metrics.bboxW = state.bbox.w;
            activeRecording_.metrics.bboxH = state.bbox.h;
            activeRecording_.metrics.centroidX = state.centroidX;
            activeRecording_.metrics.centroidY = state.centroidY;
            activeRecording_.metrics.speedPxS = state.speedPxS;
            activeRecording_.metrics.processingMs = state.processingMs;
            activeRecording_.metrics.captureFps = state.captureFps;
            activeRecording_.metrics.presenceScore = state.presenceScore;
            activeRecording_.metrics.staticConfirmed = state.staticConfirmed;
            activeRecording_.metrics.triggerMode = reason;
            activeRecording_.metrics.observationQuality = observation_quality(state.presenceScore, state.speedPxS, state.insideZoneB);
            activeRecording_.metrics.sceneComplexity = scene_complexity(state.processingMs, state.presenceScore, state.speedPxS);
            activeRecording_.metrics.backgroundStability = background_stability(state.presenceScore, state.processingMs);
            activeRecording_.metrics.detectedAtLocal = now_local_string();

            state.eventCount = eventCounter_;
            state.isRecording = 1;
            annotated = make_annotated_frame(proc, state, roi, zoneA, zoneB, reason);
        }

        const bool freezeReference = state.hasTarget || activeRecording_.active || lostTrackFrames_ > 0;
        presenceDetector_.update_reference(gray, freezeReference, kPresenceAlpha);

        cv::Mat previewRgba;
        cv::cvtColor(annotated, previewRgba, cv::COLOR_BGR2RGBA);

        {
            std::scoped_lock lock(stateMutex_);
            latestState_ = state;
            latestPreviewRgba_ = previewRgba;
        }
    }
}

void Engine::writer_loop()
{
    while (writerRunning_)
    {
        auto job = eventQueue_.pop_wait(writerRunning_);
        if (!job.has_value())
        {
            continue;
        }

        if (eventWriter_)
        {
            eventWriter_->write(*job);
        }
    }

    bool falseFlag = false;
    while (true)
    {
        auto job = eventQueue_.pop_wait(falseFlag);
        if (!job.has_value())
        {
            break;
        }
        if (eventWriter_)
        {
            eventWriter_->write(*job);
        }
    }
}

void Engine::set_error(std::string message)
{
    std::scoped_lock lock(errorMutex_);
    lastError_ = std::move(message);
}

void Engine::clear_error()
{
    std::scoped_lock lock(errorMutex_);
    lastError_.clear();
}

void Engine::update_idle_preview(const cv::Mat& frameBgr)
{
    if (frameBgr.empty())
    {
        return;
    }

    cv::Mat preview;
    cv::resize(frameBgr, preview, cv::Size(config_.procWidth, config_.procHeight), 0.0, 0.0, cv::INTER_LINEAR);

    DpTargetState state{};
    state.cameraReady = warmupFramesSeen_ >= kWarmupFrames ? 1 : 0;
    state.captureFps = captureFps_;

    cv::Rect roi = clamp_rect(config_.roi, preview.cols, preview.rows);
    if (roi.width <= 0 || roi.height <= 0)
    {
        roi = cv::Rect(0, 0, preview.cols, preview.rows);
    }
    const cv::Rect zoneA = clamp_rect(config_.zoneA, preview.cols, preview.rows);
    const cv::Rect zoneB = clamp_rect(config_.zoneB, preview.cols, preview.rows);

    OverlayRenderer::draw(preview, state, roi, zoneA, zoneB, trailPoints_, warmupFramesSeen_ < kWarmupFrames ? "camera warmup" : "camera ready");
    cv::cvtColor(preview, preview, cv::COLOR_BGR2RGBA);

    std::scoped_lock lock(stateMutex_);
    latestPreviewRgba_ = preview;
}

void Engine::finalize_active_recording()
{
    if (!activeRecording_.active)
    {
        return;
    }

    EventVideoJob job;
    job.eventId = activeRecording_.eventId;
    job.metrics = activeRecording_.metrics;
    job.frames = std::move(activeRecording_.frames);
    job.thumbnailFrame = activeRecording_.thumbnailFrame.clone();
    eventQueue_.push(std::move(job));

    activeRecording_ = ActiveRecording{};
}

void Engine::append_recording_frame(const cv::Mat& frameBgr, const cv::Mat& annotatedBgr, std::int64_t timestampUs, int frameId)
{
    if (!activeRecording_.active || frameBgr.empty())
    {
        return;
    }

    if (frameId == activeRecording_.lastFrameId)
    {
        return;
    }

    activeRecording_.frames.push_back(BufferedFrame{frameBgr.clone(), annotatedBgr.clone(), timestampUs, frameId});
    activeRecording_.lastFrameId = frameId;
}

cv::Mat Engine::make_annotated_frame(const cv::Mat& frame, const DpTargetState& state, const cv::Rect& roi, const cv::Rect& zoneA, const cv::Rect& zoneB, const std::string& reason) const
{
    cv::Mat annotated = frame.clone();
    OverlayRenderer::draw(annotated, state, roi, zoneA, zoneB, trailPoints_, reason);
    return annotated;
}
