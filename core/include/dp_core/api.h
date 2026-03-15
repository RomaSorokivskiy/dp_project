#pragma once

#include <cstdint>

#ifdef _WIN32
    #ifdef DP_CORE_EXPORTS
        #define DP_CORE_API __declspec(dllexport)
    #else
        #define DP_CORE_API __declspec(dllimport)
    #endif
#else
    #define DP_CORE_API
#endif

extern "C" {

struct DpRect
{
    int x;
    int y;
    int w;
    int h;
};

struct DpEngineConfig
{
    int cameraIndex;
    int captureWidth;
    int captureHeight;
    int procWidth;
    int procHeight;
    DpRect roi;
    DpRect zoneA;
    DpRect zoneB;
    int minArea;
    int thresholdValue;
    int blurKernel;
    int morphKernel;
    int zoneConfirmFrames;
    int cooldownMs;
    int preTriggerFrames;
    int postTriggerFrames;
    const char* outputDir;
};

struct DpTargetState
{
    int frameId;
    int hasTarget;
    int insideZoneA;
    int insideZoneB;
    int eventCount;
    DpRect bbox;
    float centroidX;
    float centroidY;
    float speedPxS;
    float processingMs;
    std::int64_t captureTimestampUs;
    std::int64_t detectTimestampUs;
    int cameraReady;
    int isRecording;
    int staticConfirmed;
    float captureFps;
    float presenceScore;
    int triggerMode;
};

DP_CORE_API int dp_init(const DpEngineConfig* config);
DP_CORE_API int dp_start();
DP_CORE_API int dp_stop();
DP_CORE_API int dp_shutdown();

DP_CORE_API int dp_get_latest_state(DpTargetState* outState);
DP_CORE_API int dp_get_latest_frame_rgba(std::uint8_t* dst, int dstSize, int* outWidth, int* outHeight);
DP_CORE_API int dp_get_last_error(char* dst, int dstSize);

}
