#pragma once

#include "../include/dp_core/api.h"

#include <deque>
#include <opencv2/opencv.hpp>
#include <sstream>
#include <string>

class OverlayRenderer
{
public:
    struct Options
    {
        bool showRoi = true;
        bool showZones = true;
        bool showBBox = true;
        bool showCentroid = true;
        bool showTrail = true;
        bool showHud = true;
    };

    static void draw(
        cv::Mat& frame,
        const DpTargetState& state,
        const cv::Rect& roi,
        const cv::Rect& zoneA,
        const cv::Rect& zoneB,
        const std::deque<cv::Point>& trail,
        const std::string& triggerReason,
        const Options& options = {})
    {
        if (frame.empty())
        {
            return;
        }

        if (options.showRoi && roi.area() > 0)
        {
            cv::rectangle(frame, roi, cv::Scalar(120, 120, 120), 1, cv::LINE_AA);
            cv::putText(frame, "ROI", cv::Point(roi.x + 4, std::max(20, roi.y - 6)),
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(180, 180, 180), 1, cv::LINE_AA);
        }

        if (options.showZones)
        {
            if (zoneA.area() > 0)
            {
                cv::rectangle(frame, zoneA, cv::Scalar(0, 215, 255), 2, cv::LINE_AA);
                cv::putText(frame, "Zone A", cv::Point(zoneA.x + 4, std::max(20, zoneA.y - 8)),
                    cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(0, 215, 255), 2, cv::LINE_AA);
            }
            if (zoneB.area() > 0)
            {
                cv::rectangle(frame, zoneB, cv::Scalar(64, 64, 255), 2, cv::LINE_AA);
                cv::putText(frame, "Zone B", cv::Point(zoneB.x + 4, std::max(20, zoneB.y - 8)),
                    cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(64, 64, 255), 2, cv::LINE_AA);
            }
        }

        if (options.showTrail && trail.size() >= 2)
        {
            for (std::size_t i = 1; i < trail.size(); ++i)
            {
                const int thickness = static_cast<int>(std::max<std::size_t>(1, i / 4));
                cv::line(frame, trail[i - 1], trail[i], cv::Scalar(255, 180, 0), thickness, cv::LINE_AA);
            }
        }

        if (state.hasTarget && options.showBBox)
        {
            const cv::Rect box(state.bbox.x, state.bbox.y, state.bbox.w, state.bbox.h);
            const cv::Scalar boxColor = state.staticConfirmed ? cv::Scalar(255, 128, 0) : cv::Scalar(0, 255, 120);
            cv::rectangle(frame, box, boxColor, 2, cv::LINE_AA);

            if (options.showCentroid)
            {
                const cv::Point center(static_cast<int>(state.centroidX), static_cast<int>(state.centroidY));
                cv::circle(frame, center, 4, cv::Scalar(255, 255, 255), -1, cv::LINE_AA);
                cv::circle(frame, center, 9, cv::Scalar(255, 128, 0), 1, cv::LINE_AA);
            }
        }

        if (options.showHud)
        {
            draw_hud(frame, state, triggerReason);
        }
    }

private:
    static void draw_hud(cv::Mat& frame, const DpTargetState& state, const std::string& triggerReason)
    {
        const cv::Rect panel(12, 12, std::min(420, frame.cols - 24), 110);
        cv::Mat overlay = frame.clone();
        cv::rectangle(overlay, panel, cv::Scalar(15, 20, 32), cv::FILLED, cv::LINE_AA);
        cv::addWeighted(overlay, 0.55, frame, 0.45, 0.0, frame);
        cv::rectangle(frame, panel, cv::Scalar(70, 86, 120), 1, cv::LINE_AA);

        const std::string stateText = state_string(state);
        const std::string reasonText = triggerReason.empty() ? "monitoring" : triggerReason;

        std::ostringstream line1;
        line1.setf(std::ios::fixed);
        line1.precision(1);
        line1 << "State: " << stateText << "   FPS: " << state.captureFps << "   Proc: " << state.processingMs << " ms";

        std::ostringstream line2;
        line2.setf(std::ios::fixed);
        line2.precision(1);
        line2 << "Target: " << (state.hasTarget ? "yes" : "no")
              << "   Speed: " << state.speedPxS << " px/s   Presence: " << state.presenceScore;

        std::ostringstream line3;
        line3 << "Reason: " << reasonText << "   Event #" << state.eventCount;

        cv::putText(frame, line1.str(), cv::Point(panel.x + 12, panel.y + 28),
            cv::FONT_HERSHEY_SIMPLEX, 0.58, cv::Scalar(255, 255, 255), 2, cv::LINE_AA);
        cv::putText(frame, line2.str(), cv::Point(panel.x + 12, panel.y + 58),
            cv::FONT_HERSHEY_SIMPLEX, 0.58, cv::Scalar(214, 224, 255), 1, cv::LINE_AA);
        cv::putText(frame, line3.str(), cv::Point(panel.x + 12, panel.y + 88),
            cv::FONT_HERSHEY_SIMPLEX, 0.58, cv::Scalar(255, 214, 120), 1, cv::LINE_AA);

        if (state.isRecording)
        {
            cv::circle(frame, cv::Point(panel.x + panel.width - 20, panel.y + 20), 6, cv::Scalar(40, 40, 255), -1, cv::LINE_AA);
            cv::putText(frame, "REC", cv::Point(panel.x + panel.width - 62, panel.y + 26),
                cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
        }
    }

    static std::string state_string(const DpTargetState& state)
    {
        if (state.isRecording)
        {
            return "recording";
        }
        if (state.staticConfirmed)
        {
            return "static-lock";
        }
        if (state.hasTarget && state.insideZoneB)
        {
            return "zone-b";
        }
        if (state.hasTarget && state.insideZoneA)
        {
            return "tracking";
        }
        if (state.hasTarget)
        {
            return "target";
        }
        if (state.cameraReady)
        {
            return "ready";
        }
        return "idle";
    }
};
