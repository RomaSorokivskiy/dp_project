using System;

namespace ObjectTracker.UI.Models;

public class AiProgressSnapshot
{
    public string ModelName { get; set; } = "Operator Assist v0.2";
    public string ModelVersion { get; set; } = "0.2.0";
    public int ApprovedEvents { get; set; }
    public int RejectedEvents { get; set; }
    public int UncertainEvents { get; set; }
    public int TrainingCycles { get; set; }
    public int ReviewedEvents { get; set; }
    public int ArchivedEvents { get; set; }
    public double AverageConfidence { get; set; }
    public string LastImportedPackage { get; set; } = string.Empty;
    public string Notes { get; set; } = string.Empty;
    public DateTime LastUpdatedUtc { get; set; } = DateTime.UtcNow;
}
