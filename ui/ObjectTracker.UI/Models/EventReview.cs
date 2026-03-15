using System;

namespace ObjectTracker.UI.Models;

public class EventReview
{
    public int EventId { get; set; }
    public string Label { get; set; } = "Pending";
    public string Notes { get; set; } = string.Empty;
    public DateTime UpdatedAtUtc { get; set; } = DateTime.UtcNow;
}
