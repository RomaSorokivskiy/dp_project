#pragma once

#include "csv_logger.hpp"
#include "frame_ring_buffer.hpp"

#include <filesystem>
#include <opencv2/opencv.hpp>
#include <string>
#include <vector>

struct SnapshotJob
{
    int eventId = 0;
    EventMetrics metrics;
    std::vector<BufferedFrame> preFrames;
    cv::Mat triggerFrame;
    cv::Mat postFrame;
};

class ImageWriter
{
public:
    explicit ImageWriter(std::filesystem::path outputDir)
        : outputDir_(std::move(outputDir)),
          logger_(outputDir_ / "events.csv")
    {
        std::filesystem::create_directories(outputDir_);
    }

    void write(const SnapshotJob& job)
    {
        const auto eventDir = outputDir_ / ("event_" + std::to_string(job.eventId));
        std::filesystem::create_directories(eventDir);

        std::string prePath;
        if (!job.preFrames.empty())
        {
            const auto& pre = job.preFrames.back();
            auto p = eventDir / "pre_trigger.png";
            cv::imwrite(p.string(), pre.frameBgr);
            prePath = p.string();
        }

        std::string triggerPath;
        if (!job.triggerFrame.empty())
        {
            auto p = eventDir / "trigger.png";
            cv::imwrite(p.string(), job.triggerFrame);
            triggerPath = p.string();
        }

        std::string postPath;
        if (!job.postFrame.empty())
        {
            auto p = eventDir / "post_trigger.png";
            cv::imwrite(p.string(), job.postFrame);
            postPath = p.string();
        }

        EventMetrics metrics = job.metrics;
        metrics.prePath = prePath;
        metrics.triggerPath = triggerPath;
        metrics.postPath = postPath;
        logger_.write(metrics);
    }

private:
    std::filesystem::path outputDir_;
    CsvLogger logger_;
};
