#pragma once

#include "csv_logger.hpp"
#include "frame_ring_buffer.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <opencv2/opencv.hpp>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

struct EventVideoJob
{
    int eventId = 0;
    EventMetrics metrics;
    std::vector<BufferedFrame> frames;
    cv::Mat thumbnailFrame;
};

class VideoEventWriter
{
public:
    explicit VideoEventWriter(std::filesystem::path outputDir, double fps = 30.0)
        : outputDir_(std::move(outputDir)),
          logger_(outputDir_ / "events.csv"),
          fps_(fps > 1.0 ? fps : 30.0)
    {
        std::filesystem::create_directories(outputDir_);
    }

    void write(const EventVideoJob& job)
    {
        const auto eventDir = outputDir_ / ("event_" + std::to_string(job.eventId));
        std::filesystem::create_directories(eventDir);

        std::string previewPath;
        if (!job.thumbnailFrame.empty())
        {
            const auto previewFile = eventDir / "preview.jpg";
            cv::imwrite(previewFile.string(), job.thumbnailFrame);
            previewPath = previewFile.string();
        }

        std::string rawVideoPath;
        std::string annotatedVideoPath;
        if (!job.frames.empty())
        {
            const auto rawVideoFile = eventDir / "raw_event.avi";
            const auto annotatedVideoFile = eventDir / "annotated_event.avi";
            const cv::Size frameSize(job.frames.front().frameBgr.cols, job.frames.front().frameBgr.rows);

            cv::VideoWriter rawWriter(rawVideoFile.string(), cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), fps_, frameSize, true);
            cv::VideoWriter annotatedWriter(annotatedVideoFile.string(), cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), fps_, frameSize, true);

            const bool rawOk = rawWriter.isOpened();
            const bool annotatedOk = annotatedWriter.isOpened();
            for (const auto& buffered : job.frames)
            {
                if (rawOk && !buffered.frameBgr.empty())
                {
                    rawWriter.write(buffered.frameBgr);
                }
                if (annotatedOk)
                {
                    if (!buffered.annotatedBgr.empty())
                    {
                        annotatedWriter.write(buffered.annotatedBgr);
                    }
                    else if (!buffered.frameBgr.empty())
                    {
                        annotatedWriter.write(buffered.frameBgr);
                    }
                }
            }

            if (rawOk)
            {
                rawWriter.release();
                rawVideoPath = rawVideoFile.string();
            }
            if (annotatedOk)
            {
                annotatedWriter.release();
                annotatedVideoPath = annotatedVideoFile.string();
            }
        }

        EventMetrics metrics = job.metrics;
        metrics.previewPath = previewPath;
        metrics.rawVideoPath = rawVideoPath;
        metrics.annotatedVideoPath = annotatedVideoPath;
        metrics.totalFrames = static_cast<int>(job.frames.size());
        metrics.metricsJsonPath = (eventDir / "event.json").string();
        logger_.write(metrics);
        write_json(metrics);
    }

private:
    static std::string escape_json(const std::string& input)
    {
        std::string out;
        out.reserve(input.size() + 8);
        for (char c : input)
        {
            switch (c)
            {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c; break;
            }
        }
        return out;
    }

    void write_json(const EventMetrics& m)
    {
        std::ofstream out(m.metricsJsonPath, std::ios::trunc);
        out << "{\n";
        out << "  \"eventId\": " << m.eventId << ",\n";
        out << "  \"frameDetected\": " << m.frameDetected << ",\n";
        out << "  \"frameZoneAEnter\": " << m.frameZoneAEnter << ",\n";
        out << "  \"frameZoneBEnter\": " << m.frameZoneBEnter << ",\n";
        out << "  \"frameTrigger\": " << m.frameTrigger << ",\n";
        out << "  \"captureTimestampUs\": " << m.captureTimestampUs << ",\n";
        out << "  \"detectTimestampUs\": " << m.detectTimestampUs << ",\n";
        out << "  \"triggerTimestampUs\": " << m.triggerTimestampUs << ",\n";
        out << "  \"bbox\": { \"x\": " << m.bboxX << ", \"y\": " << m.bboxY << ", \"w\": " << m.bboxW << ", \"h\": " << m.bboxH << " },\n";
        out << "  \"centroid\": { \"x\": " << m.centroidX << ", \"y\": " << m.centroidY << " },\n";
        out << "  \"speedPxPerSec\": " << m.speedPxS << ",\n";
        out << "  \"processingMs\": " << m.processingMs << ",\n";
        out << "  \"captureFps\": " << m.captureFps << ",\n";
        out << "  \"presenceScore\": " << m.presenceScore << ",\n";
        out << "  \"staticConfirmed\": " << m.staticConfirmed << ",\n";
        out << "  \"totalFrames\": " << m.totalFrames << ",\n";
        out << "  \"triggerMode\": \"" << escape_json(m.triggerMode) << "\",\n";
        out << "  \"observationQuality\": \"" << escape_json(m.observationQuality) << "\",\n";
        out << "  \"sceneComplexity\": \"" << escape_json(m.sceneComplexity) << "\",\n";
        out << "  \"backgroundStability\": \"" << escape_json(m.backgroundStability) << "\",\n";
        out << "  \"detectedAtLocal\": \"" << escape_json(m.detectedAtLocal) << "\",\n";
        out << "  \"previewPath\": \"" << escape_json(m.previewPath) << "\",\n";
        out << "  \"rawVideoPath\": \"" << escape_json(m.rawVideoPath) << "\",\n";
        out << "  \"annotatedVideoPath\": \"" << escape_json(m.annotatedVideoPath) << "\"\n";
        out << "}\n";
    }

    std::filesystem::path outputDir_;
    CsvLogger logger_;
    double fps_ = 30.0;
};
