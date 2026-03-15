using ObjectTracker.UI.Models;
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;

namespace ObjectTracker.UI.Services;

public sealed class AiAssistantService
{
    private static readonly JsonSerializerOptions JsonOptions = new() { WriteIndented = true, PropertyNameCaseInsensitive = true };

    public void SaveProgress(string path, AiProgressSnapshot snapshot)
    {
        snapshot.LastUpdatedUtc = DateTime.UtcNow;
        Directory.CreateDirectory(Path.GetDirectoryName(path) ?? AppContext.BaseDirectory);
        File.WriteAllText(path, JsonSerializer.Serialize(snapshot, JsonOptions));
    }

    public AiProgressSnapshot LoadProgress(string path)
    {
        if (!File.Exists(path))
        {
            throw new FileNotFoundException("AI progress file not found.", path);
        }

        return JsonSerializer.Deserialize<AiProgressSnapshot>(File.ReadAllText(path), JsonOptions) ?? new AiProgressSnapshot();
    }

    public void ExportPackage(string path, AiProgressSnapshot snapshot, IEnumerable<EventRecord> events)
    {
        var package = new
        {
            exportedAtUtc = DateTime.UtcNow,
            progress = snapshot,
            events = events.Select(e => new
            {
                e.EventId,
                e.TriggerMode,
                e.ObservationQuality,
                e.SceneComplexity,
                e.BackgroundStability,
                e.Label,
                e.Notes,
                e.PresenceScore,
                e.SpeedPxPerSec,
                e.ProcessingMs,
                e.FrameDetected,
                e.FrameZoneAEnter,
                e.FrameZoneBEnter,
                e.FrameTrigger,
                e.DetectedAtLocal
            }).ToList()
        };

        Directory.CreateDirectory(Path.GetDirectoryName(path) ?? AppContext.BaseDirectory);
        File.WriteAllText(path, JsonSerializer.Serialize(package, JsonOptions));
    }

    public string ImportPackage(string path, AiProgressSnapshot snapshot)
    {
        if (!File.Exists(path))
        {
            throw new FileNotFoundException("AI model package not found.", path);
        }

        using var doc = JsonDocument.Parse(File.ReadAllText(path));
        if (doc.RootElement.TryGetProperty("progress", out var progressElement))
        {
            var imported = progressElement.Deserialize<AiProgressSnapshot>(JsonOptions);
            if (imported is not null)
            {
                snapshot.ModelName = imported.ModelName;
                snapshot.ModelVersion = imported.ModelVersion;
                snapshot.ApprovedEvents = imported.ApprovedEvents;
                snapshot.RejectedEvents = imported.RejectedEvents;
                snapshot.UncertainEvents = imported.UncertainEvents;
                snapshot.TrainingCycles = imported.TrainingCycles;
                snapshot.ReviewedEvents = imported.ReviewedEvents;
                snapshot.ArchivedEvents = imported.ArchivedEvents;
                snapshot.AverageConfidence = imported.AverageConfidence;
                snapshot.Notes = imported.Notes;
                snapshot.LastImportedPackage = Path.GetFileName(path);
                snapshot.LastUpdatedUtc = DateTime.UtcNow;
            }
        }

        return Path.GetFileName(path);
    }

    public double ComputeConfidence(EventRecord? record)
    {
        if (record is null)
        {
            return 0.0;
        }

        double score = 0.15;
        score += Math.Clamp(record.PresenceScore, 0.0, 1.0) * 0.35;
        score += record.FrameZoneAEnter > 0 ? 0.15 : 0.0;
        score += record.FrameZoneBEnter > 0 ? 0.20 : 0.0;
        score += record.ObservationQuality.Equals("high", StringComparison.OrdinalIgnoreCase) ? 0.10 : 0.0;
        score += record.SceneComplexity.Equals("simple", StringComparison.OrdinalIgnoreCase) ? 0.05 : 0.0;
        return Math.Clamp(score, 0.0, 0.99);
    }

    public string ComputeRecommendation(double confidence)
    {
        if (confidence >= 0.75) return "approve";
        if (confidence >= 0.45) return "review";
        return "reject";
    }

    public string ComputeSceneComplexity(double processingMs, double presenceScore, double speed)
    {
        if (processingMs > 14 || presenceScore < 0.25 || speed > 600) return "complex";
        if (processingMs > 8 || presenceScore < 0.45 || speed > 300) return "moderate";
        return "simple";
    }

    public string ComputeBackgroundStability(double presenceScore, double processingMs)
    {
        if (presenceScore > 0.65 && processingMs < 8) return "stable";
        if (presenceScore > 0.35 && processingMs < 15) return "mixed";
        return "unstable";
    }

    public string ComputeObservationQuality(double presenceScore, double speed, int frameZoneB)
    {
        if (frameZoneB > 0 && presenceScore > 0.65 && speed < 550) return "high";
        if (presenceScore > 0.35) return "medium";
        return "low";
    }
}
