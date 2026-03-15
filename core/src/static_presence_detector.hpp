#pragma once

#include <algorithm>
#include <opencv2/opencv.hpp>

class StaticPresenceDetector
{
public:
    void reset()
    {
        referenceGray_.release();
    }

    void update_reference(const cv::Mat& gray, bool freeze, double alpha = 0.02)
    {
        if (gray.empty())
        {
            return;
        }

        if (referenceGray_.empty())
        {
            referenceGray_ = gray.clone();
            return;
        }

        if (freeze)
        {
            return;
        }

        cv::addWeighted(gray, alpha, referenceGray_, 1.0 - alpha, 0.0, referenceGray_);
    }

    bool confirm(const cv::Mat& gray, cv::Rect roi, int diffThreshold, int minPixels, float& outPresenceScore) const
    {
        outPresenceScore = 0.0f;

        if (gray.empty() || referenceGray_.empty())
        {
            return false;
        }

        const cv::Rect full(0, 0, gray.cols, gray.rows);
        roi &= full;
        if (roi.width <= 0 || roi.height <= 0)
        {
            return false;
        }

        cv::Mat diff;
        cv::absdiff(gray(roi), referenceGray_(roi), diff);

        const int safeThreshold = std::max(10, diffThreshold);
        cv::threshold(diff, diff, safeThreshold, 255, cv::THRESH_BINARY);

        const cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(3, 3));
        cv::morphologyEx(diff, diff, cv::MORPH_OPEN, kernel);
        cv::morphologyEx(diff, diff, cv::MORPH_CLOSE, kernel);

        const int changed = cv::countNonZero(diff);
        const float ratio = roi.area() > 0 ? static_cast<float>(changed) / static_cast<float>(roi.area()) : 0.0f;
        outPresenceScore = ratio;

        return changed >= minPixels || ratio >= 0.08f;
    }

private:
    cv::Mat referenceGray_;
};
