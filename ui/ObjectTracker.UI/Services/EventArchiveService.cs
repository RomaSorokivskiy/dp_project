using ObjectTracker.UI.Models;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text.Json;

namespace ObjectTracker.UI.Services;

public sealed class EventArchiveService
{
    private static readonly JsonSerializerOptions JsonOptions = new() { PropertyNameCaseInsensitive = true, WriteIndented = true };

    public IReadOnlyList<EventRecord> LoadEvents(string rootFolder)
    {
        if (!Directory.Exists(rootFolder))
        {
            return Array.Empty<EventRecord>();
        }

        var result = new List<EventRecord>();
        foreach (var dir in Directory.GetDirectories(rootFolder, "event_*", SearchOption.TopDirectoryOnly))
        {
            var record = LoadSingleEvent(dir);
            if (record is not null)
            {
                result.Add(record);
            }
        }

        return result.OrderByDescending(e => e.EventId).ToList();
    }

    public EventRecord? LoadSingleEvent(string eventDirectory)
    {
        if (!Directory.Exists(eventDirectory))
        {
            return null;
        }

        var metricsPath = Path.Combine(eventDirectory, "event.json");
        if (!File.Exists(metricsPath))
        {
            return null;
        }

        using var doc = JsonDocument.Parse(File.ReadAllText(metricsPath));
        var root = doc.RootElement;
        var record = new EventRecord
        {
            EventId = GetInt(root, "eventId"),
            FrameDetected = GetInt(root, "frameDetected"),
            FrameZoneAEnter = GetInt(root, "frameZoneAEnter"),
            FrameZoneBEnter = GetInt(root, "frameZoneBEnter"),
            FrameTrigger = GetInt(root, "frameTrigger"),
            CaptureFps = GetDouble(root, "captureFps"),
            ProcessingMs = GetDouble(root, "processingMs"),
            SpeedPxPerSec = GetDouble(root, "speedPxPerSec"),
            PresenceScore = GetDouble(root, "presenceScore"),
            TriggerMode = GetString(root, "triggerMode", "monitoring"),
            ObservationQuality = GetString(root, "observationQuality", "medium"),
            SceneComplexity = GetString(root, "sceneComplexity", "moderate"),
            BackgroundStability = GetString(root, "backgroundStability", "stable"),
            PreviewPath = GetString(root, "previewPath", Path.Combine(eventDirectory, "preview.jpg")),
            RawVideoPath = GetString(root, "rawVideoPath", Path.Combine(eventDirectory, "raw_event.avi")),
            AnnotatedVideoPath = GetString(root, "annotatedVideoPath", Path.Combine(eventDirectory, "annotated_event.avi")),
            MetricsPath = metricsPath,
            ReviewPath = Path.Combine(eventDirectory, "review.json"),
            DetectedAtLocal = DateTime.Now
        };

        var timestamp = GetString(root, "detectedAtLocal", string.Empty);
        if (DateTime.TryParse(timestamp, out var parsed))
        {
            record.DetectedAtLocal = parsed;
        }

        LoadReview(record);
        return record;
    }

    public void SaveReview(EventRecord record)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(record.ReviewPath) ?? Path.GetDirectoryName(record.MetricsPath)!);
        var review = new EventReview
        {
            EventId = record.EventId,
            Label = record.Label,
            Notes = record.Notes,
            UpdatedAtUtc = DateTime.UtcNow
        };
        File.WriteAllText(record.ReviewPath, JsonSerializer.Serialize(review, JsonOptions));
    }

    public void OpenPath(string? path)
    {
        if (string.IsNullOrWhiteSpace(path)) return;
        if (!File.Exists(path) && !Directory.Exists(path)) return;

        Process.Start(new ProcessStartInfo
        {
            FileName = path,
            UseShellExecute = true
        });
    }

    private void LoadReview(EventRecord record)
    {
        if (!File.Exists(record.ReviewPath))
        {
            return;
        }

        var review = JsonSerializer.Deserialize<EventReview>(File.ReadAllText(record.ReviewPath), JsonOptions);
        if (review is null)
        {
            return;
        }

        record.Label = review.Label;
        record.Notes = review.Notes;
    }

    private static int GetInt(JsonElement root, string name)
        => root.TryGetProperty(name, out var value) && value.TryGetInt32(out var parsed) ? parsed : 0;

    private static double GetDouble(JsonElement root, string name)
        => root.TryGetProperty(name, out var value) && value.TryGetDouble(out var parsed) ? parsed : 0.0;

    private static string GetString(JsonElement root, string name, string fallback)
        => root.TryGetProperty(name, out var value) && value.ValueKind == JsonValueKind.String ? value.GetString() ?? fallback : fallback;
}
