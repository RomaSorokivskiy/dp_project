using System;

namespace ObjectTracker.UI.Models;

public class EventRecord
{
    public int EventId { get; set; }
    public int FrameDetected { get; set; }
    public int FrameZoneAEnter { get; set; }
    public int FrameZoneBEnter { get; set; }
    public int FrameTrigger { get; set; }
    public double CaptureFps { get; set; }
    public double ProcessingMs { get; set; }
    public double SpeedPxPerSec { get; set; }
    public double PresenceScore { get; set; }
    public string TriggerMode { get; set; } = "monitoring";
    public string ObservationQuality { get; set; } = "medium";
    public string SceneComplexity { get; set; } = "moderate";
    public string BackgroundStability { get; set; } = "stable";
    public string PreviewPath { get; set; } = string.Empty;
    public string RawVideoPath { get; set; } = string.Empty;
    public string AnnotatedVideoPath { get; set; } = string.Empty;
    public string MetricsPath { get; set; } = string.Empty;
    public string ReviewPath { get; set; } = string.Empty;
    public string Label { get; set; } = "Pending";
    public string Notes { get; set; } = string.Empty;
    public DateTime DetectedAtLocal { get; set; } = DateTime.Now;

    public string DisplayTitle => $"Event #{EventId}";
    public string Summary => $"{DisplayTitle} • {TriggerMode} • {ObservationQuality} • {SceneComplexity}";
}
