#include "../include/dp_core/api.h"
#include "engine.hpp"

#include <cstring>
#include <memory>
#include <mutex>
#include <string>

namespace
{
    std::unique_ptr<Engine> g_engine;
    std::mutex g_mutex;
}

extern "C" {

int dp_init(const DpEngineConfig* config)
{
    if (config == nullptr)
    {
        return 0;
    }

    std::lock_guard<std::mutex> lock(g_mutex);
    g_engine = std::make_unique<Engine>();
    return g_engine->init(*config) ? 1 : 0;
}

int dp_start()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_engine)
    {
        return 0;
    }
    return g_engine->start() ? 1 : 0;
}

int dp_stop()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_engine)
    {
        return 0;
    }
    g_engine->stop();
    return 1;
}

int dp_shutdown()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_engine)
    {
        return 0;
    }
    g_engine->shutdown();
    g_engine.reset();
    return 1;
}

int dp_get_latest_state(DpTargetState* outState)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_engine || outState == nullptr)
    {
        return 0;
    }
    return g_engine->get_latest_state(*outState) ? 1 : 0;
}

int dp_get_latest_frame_rgba(std::uint8_t* dst, int dstSize, int* outWidth, int* outHeight)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_engine || outWidth == nullptr || outHeight == nullptr)
    {
        return 0;
    }

    int width = 0;
    int height = 0;
    const int ok = g_engine->get_latest_frame_rgba(dst, dstSize, width, height) ? 1 : 0;
    *outWidth = width;
    *outHeight = height;
    return ok;
}

int dp_get_last_error(char* dst, int dstSize)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_engine || dst == nullptr || dstSize <= 0)
    {
        return 0;
    }

    const std::string err = g_engine->last_error();
    const int count = static_cast<int>(std::min<std::size_t>(err.size(), static_cast<std::size_t>(dstSize - 1)));
    std::memcpy(dst, err.data(), static_cast<std::size_t>(count));
    dst[count] = '\0';
    return count;
}

}
