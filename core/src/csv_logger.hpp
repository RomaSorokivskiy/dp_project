#pragma once

#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

struct EventMetrics
{
    int eventId = 0;
    int frameId = 0;
    int frameDetected = 0;
    int frameZoneAEnter = 0;
    int frameZoneBEnter = 0;
    int frameTrigger = 0;
    long long captureTimestampUs = 0;
    long long detectTimestampUs = 0;
    long long triggerTimestampUs = 0;
    int bboxX = 0;
    int bboxY = 0;
    int bboxW = 0;
    int bboxH = 0;
    float centroidX = 0.0f;
    float centroidY = 0.0f;
    float speedPxS = 0.0f;
    float processingMs = 0.0f;
    float captureFps = 0.0f;
    float presenceScore = 0.0f;
    int staticConfirmed = 0;
    int totalFrames = 0;
    std::string triggerMode;
    std::string observationQuality;
    std::string sceneComplexity;
    std::string backgroundStability;
    std::string detectedAtLocal;
    std::string previewPath;
    std::string rawVideoPath;
    std::string annotatedVideoPath;
    std::string metricsJsonPath;
};

class CsvLogger
{
public:
    explicit CsvLogger(const std::filesystem::path& csvPath)
        : csvPath_(csvPath)
    {
        std::filesystem::create_directories(csvPath_.parent_path());
        const bool exists = std::filesystem::exists(csvPath_);
        file_.open(csvPath_, std::ios::app);
        if (!exists)
        {
            file_ << "event_id,frame_id,frame_detected,frame_zone_a,frame_zone_b,frame_trigger,"
                     "capture_ts_us,detect_ts_us,trigger_ts_us,bbox_x,bbox_y,bbox_w,bbox_h,"
                     "centroid_x,centroid_y,speed_px_s,processing_ms,capture_fps,presence_score,static_confirmed,total_frames,"
                     "trigger_mode,observation_quality,scene_complexity,background_stability,detected_at_local,preview_path,raw_video_path,annotated_video_path,metrics_json_path\n";
            file_.flush();
        }
    }

    void write(const EventMetrics& m)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        file_ << m.eventId << ','
              << m.frameId << ','
              << m.frameDetected << ','
              << m.frameZoneAEnter << ','
              << m.frameZoneBEnter << ','
              << m.frameTrigger << ','
              << m.captureTimestampUs << ','
              << m.detectTimestampUs << ','
              << m.triggerTimestampUs << ','
              << m.bboxX << ','
              << m.bboxY << ','
              << m.bboxW << ','
              << m.bboxH << ','
              << m.centroidX << ','
              << m.centroidY << ','
              << m.speedPxS << ','
              << m.processingMs << ','
              << m.captureFps << ','
              << m.presenceScore << ','
              << m.staticConfirmed << ','
              << m.totalFrames << ','
              << '"' << m.triggerMode << '"' << ','
              << '"' << m.observationQuality << '"' << ','
              << '"' << m.sceneComplexity << '"' << ','
              << '"' << m.backgroundStability << '"' << ','
              << '"' << m.detectedAtLocal << '"' << ','
              << '"' << m.previewPath << '"' << ','
              << '"' << m.rawVideoPath << '"' << ','
              << '"' << m.annotatedVideoPath << '"' << ','
              << '"' << m.metricsJsonPath << '"' << '\n';
        file_.flush();
    }

private:
    std::filesystem::path csvPath_;
    std::ofstream file_;
    std::mutex mutex_;
};
