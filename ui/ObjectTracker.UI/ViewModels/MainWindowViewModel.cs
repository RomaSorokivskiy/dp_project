using Avalonia;
using Avalonia.Media.Imaging;
using Avalonia.Platform;
using Avalonia.Threading;
using CommunityToolkit.Mvvm.Input;
using ObjectTracker.UI.Models;
using ObjectTracker.UI.Services;
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;

namespace ObjectTracker.UI.ViewModels;

public partial class MainWindowViewModel : ViewModelBase
{
    private readonly DispatcherTimer _timer;
    private readonly LocalizationService _localization = new();
    private readonly AiAssistantService _aiAssistant = new();
    private readonly EventArchiveService _archiveService = new();
    private readonly AiProgressSnapshot _aiProgress = new();
    private DpEngineConfig _config;
    private bool _initialized;
    private int _lastEventCount;
    private bool _lastRecording;
    private AppLanguage _language = AppLanguage.Ukrainian;
    private DpTargetState _lastState;
    private EventRecord? _selectedEvent;
    private Bitmap? _eventPreviewBitmap;
    private WriteableBitmap? _previewBitmap;
    private double _smoothedSpeed;
    private int _processedFrames;
    private double _processingAccum;
    private double _presenceAccum;
    private DateTime _sessionStarted = DateTime.Now;

    public ObservableCollection<string> EventLog { get; } = new();
    public ObservableCollection<string> LanguageOptions { get; } = new() { "Українська", "English" };
    public ObservableCollection<string> ReviewOptions { get; } = new() { "Pending", "Approved", "Rejected", "Uncertain" };
    public ObservableCollection<EventRecord> EventArchive { get; } = new();

    public MainWindowViewModel()
    {
        _config = NativeBridge.CreateDefaultConfig();
        _timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(66) };
        _timer.Tick += (_, _) => Poll();
        StatusText = T("Idle");
        SummaryText = T("SummaryWaiting");
        LastSavedEventText = T("NoEventsYet");
        AiStatusText = T("AiPassiveStatus");
        AiRecommendationText = T("RecommendationReview");
        RefreshAiBindings();
        RefreshArchive();
    }

    private string T(string key) => _localization.Get(key, _language);
    private string BoolText(bool value) => T(value ? "True" : "False");

    public string SelectedLanguage
    {
        get => _language == AppLanguage.Ukrainian ? "Українська" : "English";
        set
        {
            var next = value == "English" ? AppLanguage.English : AppLanguage.Ukrainian;
            if (_language == next) return;
            _language = next;
            OnPropertyChanged();
            RefreshLocalizedBindings();
            StatusText = ComposeStatus(_lastState);
            SummaryText = ComposeSummary(_lastState);
            if (SelectedEvent is not null)
            {
                UpdateSelectedEventAnalytics(SelectedEvent);
            }
        }
    }

    public WriteableBitmap? PreviewBitmap
    {
        get => _previewBitmap;
        set => SetProperty(ref _previewBitmap, value);
    }

    public Bitmap? EventPreviewBitmap
    {
        get => _eventPreviewBitmap;
        set => SetProperty(ref _eventPreviewBitmap, value);
    }

    private string _statusText = string.Empty;
    public string StatusText { get => _statusText; set => SetProperty(ref _statusText, value); }

    private string _summaryText = string.Empty;
    public string SummaryText { get => _summaryText; set => SetProperty(ref _summaryText, value); }

    private string _errorText = string.Empty;
    public string ErrorText { get => _errorText; set => SetProperty(ref _errorText, value); }

    private string _cameraReadyText = "-";
    public string CameraReadyText { get => _cameraReadyText; set => SetProperty(ref _cameraReadyText, value); }

    private string _captureFpsText = "-";
    public string CaptureFpsText { get => _captureFpsText; set => SetProperty(ref _captureFpsText, value); }

    private string _processingText = "-";
    public string ProcessingText { get => _processingText; set => SetProperty(ref _processingText, value); }

    private string _recordingText = "-";
    public string RecordingText { get => _recordingText; set => SetProperty(ref _recordingText, value); }

    private string _hasTargetText = "-";
    public string HasTargetText { get => _hasTargetText; set => SetProperty(ref _hasTargetText, value); }

    private string _speedText = "-";
    public string SpeedText { get => _speedText; set => SetProperty(ref _speedText, value); }

    private string _smoothedSpeedText = "-";
    public string SmoothedSpeedText { get => _smoothedSpeedText; set => SetProperty(ref _smoothedSpeedText, value); }

    private string _detectionModeText = "-";
    public string DetectionModeText { get => _detectionModeText; set => SetProperty(ref _detectionModeText, value); }

    private string _presenceText = "-";
    public string PresenceText { get => _presenceText; set => SetProperty(ref _presenceText, value); }

    private string _observationQualityText = "-";
    public string ObservationQualityText { get => _observationQualityText; set => SetProperty(ref _observationQualityText, value); }

    private string _backgroundStabilityText = "-";
    public string BackgroundStabilityText { get => _backgroundStabilityText; set => SetProperty(ref _backgroundStabilityText, value); }

    private string _sceneComplexityText = "-";
    public string SceneComplexityText { get => _sceneComplexityText; set => SetProperty(ref _sceneComplexityText, value); }

    private string _frameIdText = "-";
    public string FrameIdText { get => _frameIdText; set => SetProperty(ref _frameIdText, value); }

    private string _zoneAText = "-";
    public string ZoneAText { get => _zoneAText; set => SetProperty(ref _zoneAText, value); }

    private string _zoneBText = "-";
    public string ZoneBText { get => _zoneBText; set => SetProperty(ref _zoneBText, value); }

    private string _bboxText = "-";
    public string BBoxText { get => _bboxText; set => SetProperty(ref _bboxText, value); }

    private string _centroidText = "-";
    public string CentroidText { get => _centroidText; set => SetProperty(ref _centroidText, value); }

    private string _sessionStartedText = string.Empty;
    public string SessionStartedText { get => _sessionStartedText; set => SetProperty(ref _sessionStartedText, value); }

    private string _sessionEventsText = "0";
    public string SessionEventsText { get => _sessionEventsText; set => SetProperty(ref _sessionEventsText, value); }

    private string _averageProcessingText = "-";
    public string AverageProcessingText { get => _averageProcessingText; set => SetProperty(ref _averageProcessingText, value); }

    private string _averagePresenceText = "-";
    public string AveragePresenceText { get => _averagePresenceText; set => SetProperty(ref _averagePresenceText, value); }

    private string _lastSavedEventText = string.Empty;
    public string LastSavedEventText { get => _lastSavedEventText; set => SetProperty(ref _lastSavedEventText, value); }

    private string _lastSuccessModeText = "-";
    public string LastSuccessModeText { get => _lastSuccessModeText; set => SetProperty(ref _lastSuccessModeText, value); }

    private string _lastSuccessPresenceText = "-";
    public string LastSuccessPresenceText { get => _lastSuccessPresenceText; set => SetProperty(ref _lastSuccessPresenceText, value); }

    private string _lastSuccessSpeedText = "-";
    public string LastSuccessSpeedText { get => _lastSuccessSpeedText; set => SetProperty(ref _lastSuccessSpeedText, value); }

    private string _lastSuccessProcessingText = "-";
    public string LastSuccessProcessingText { get => _lastSuccessProcessingText; set => SetProperty(ref _lastSuccessProcessingText, value); }

    private string _aiConfidenceText = "0%";
    public string AiConfidenceText { get => _aiConfidenceText; set => SetProperty(ref _aiConfidenceText, value); }

    private string _aiRecommendationText = string.Empty;
    public string AiRecommendationText { get => _aiRecommendationText; set => SetProperty(ref _aiRecommendationText, value); }

    private string _aiStatusText = string.Empty;
    public string AiStatusText { get => _aiStatusText; set => SetProperty(ref _aiStatusText, value); }

    private string _currentModelText = string.Empty;
    public string CurrentModelText { get => _currentModelText; set => SetProperty(ref _currentModelText, value); }

    private string _approvedCountText = "0";
    public string ApprovedCountText { get => _approvedCountText; set => SetProperty(ref _approvedCountText, value); }

    private string _rejectedCountText = "0";
    public string RejectedCountText { get => _rejectedCountText; set => SetProperty(ref _rejectedCountText, value); }

    private string _uncertainCountText = "0";
    public string UncertainCountText { get => _uncertainCountText; set => SetProperty(ref _uncertainCountText, value); }

    private string _trainingCyclesText = "0";
    public string TrainingCyclesText { get => _trainingCyclesText; set => SetProperty(ref _trainingCyclesText, value); }

    private string _reviewedEventsText = "0";
    public string ReviewedEventsText { get => _reviewedEventsText; set => SetProperty(ref _reviewedEventsText, value); }

    private string _archivedEventsText = "0";
    public string ArchivedEventsText { get => _archivedEventsText; set => SetProperty(ref _archivedEventsText, value); }

    private string _averageConfidenceHistoryText = "0%";
    public string AverageConfidenceHistoryText { get => _averageConfidenceHistoryText; set => SetProperty(ref _averageConfidenceHistoryText, value); }

    private string _progressNotesText = string.Empty;
    public string ProgressNotesText
    {
        get => _progressNotesText;
        set
        {
            if (SetProperty(ref _progressNotesText, value))
            {
                _aiProgress.Notes = value;
            }
        }
    }

    public EventRecord? SelectedEvent
    {
        get => _selectedEvent;
        set
        {
            if (SetProperty(ref _selectedEvent, value))
            {
                LoadSelectedEventAssets();
                UpdateSelectedEventAnalytics(value);
                OnPropertyChanged(nameof(SelectedEventTitleText));
                OnPropertyChanged(nameof(SelectedEventDetectedText));
                OnPropertyChanged(nameof(SelectedEventFrameDetectedText));
                OnPropertyChanged(nameof(SelectedEventFrameZoneAText));
                OnPropertyChanged(nameof(SelectedEventFrameZoneBText));
                OnPropertyChanged(nameof(SelectedEventFrameTriggerText));
                OnPropertyChanged(nameof(SelectedEventModeText));
                OnPropertyChanged(nameof(SelectedEventObservationText));
                OnPropertyChanged(nameof(SelectedEventBackgroundText));
                OnPropertyChanged(nameof(SelectedEventMetricsPathText));
                OnPropertyChanged(nameof(SelectedEventFolderText));
                OnPropertyChanged(nameof(SelectedEventLabel));
                OnPropertyChanged(nameof(SelectedEventNotes));
                OnPropertyChanged(nameof(SelectedEventReviewPathText));
            }
        }
    }

    public string SelectedEventTitleText => SelectedEvent?.DisplayTitle ?? T("NoEventsYet");
    public string SelectedEventDetectedText => SelectedEvent?.DetectedAtLocal.ToString("yyyy-MM-dd HH:mm:ss") ?? "-";
    public string SelectedEventFrameDetectedText => SelectedEvent?.FrameDetected.ToString() ?? "-";
    public string SelectedEventFrameZoneAText => SelectedEvent?.FrameZoneAEnter.ToString() ?? "-";
    public string SelectedEventFrameZoneBText => SelectedEvent?.FrameZoneBEnter.ToString() ?? "-";
    public string SelectedEventFrameTriggerText => SelectedEvent?.FrameTrigger.ToString() ?? "-";
    public string SelectedEventModeText => SelectedEvent?.TriggerMode ?? "-";
    public string SelectedEventObservationText => SelectedEvent?.ObservationQuality ?? "-";
    public string SelectedEventBackgroundText => SelectedEvent?.BackgroundStability ?? "-";
    public string SelectedEventMetricsPathText => SelectedEvent?.MetricsPath ?? "-";
    public string SelectedEventReviewPathText => SelectedEvent?.ReviewPath ?? "-";
    public string SelectedEventFolderText => SelectedEvent is null ? "-" : Path.GetDirectoryName(SelectedEvent.MetricsPath) ?? "-";

    public string SelectedEventLabel
    {
        get => SelectedEvent?.Label ?? "Pending";
        set
        {
            if (SelectedEvent is null || SelectedEvent.Label == value) return;
            SelectedEvent.Label = value;
            OnPropertyChanged();
        }
    }

    public string SelectedEventNotes
    {
        get => SelectedEvent?.Notes ?? string.Empty;
        set
        {
            if (SelectedEvent is null || SelectedEvent.Notes == value) return;
            SelectedEvent.Notes = value;
            OnPropertyChanged();
        }
    }

    public string ProgressFilePath => Path.Combine(AppContext.BaseDirectory, "assistant_progress.json");
    public string ModelPackagePath => Path.Combine(AppContext.BaseDirectory, "assistant_model_package.json");
    public string OutputFolderPath => Path.Combine(AppContext.BaseDirectory, "captures_v14");
    public string ModelImportText => string.IsNullOrWhiteSpace(_aiProgress.LastImportedPackage) ? "-" : _aiProgress.LastImportedPackage;

    public string AppTitleText => T("AppTitle");
    public string AppSubtitleText => T("AppSubtitle");
    public string AssistantTabText => T("AssistantTab");
    public string MetricsTabText => T("MetricsTab");
    public string ApprovalTabText => T("ApprovalTab");
    public string SettingsTabText => T("SettingsTab");
    public string InitButtonText => T("InitCamera");
    public string StartButtonText => T("StartAnalysis");
    public string StopButtonText => T("StopAnalysis");
    public string RefreshArchiveButtonText => T("RefreshArchive");
    public string LanguageLabelText => T("Language");
    public string LivePreviewTitleText => T("LivePreview");
    public string LivePreviewHintText => T("LivePreviewHint");
    public string OverviewTitleText => T("Overview");
    public string CameraLabelText => T("Camera");
    public string CameraReadyLabelText => T("CameraReadyState");
    public string CaptureFpsLabelText => T("CaptureFps");
    public string ProcessingLabelText => T("Processing");
    public string RecordingLabelText => T("Recording");
    public string HasTargetLabelText => T("HasTarget");
    public string SpeedLabelText => T("Speed");
    public string SmoothedSpeedLabelText => T("SmoothedSpeed");
    public string DetectionModeLabelText => T("DetectionMode");
    public string PresenceScoreLabelText => T("PresenceScore");
    public string ObservationQualityLabelText => T("ObservationQuality");
    public string BackgroundStabilityLabelText => T("BackgroundStability");
    public string SceneComplexityLabelText => T("SceneComplexity");
    public string FrameIdLabelText => T("FrameId");
    public string ZoneALabelText => T("ZoneA");
    public string ZoneBLabelText => T("ZoneB");
    public string BBoxLabelText => T("BBox");
    public string CentroidLabelText => T("Centroid");
    public string SummaryLabelText => T("Summary");
    public string EventArchiveTitleText => T("EventArchive");
    public string EventMetricsTitleText => T("EventMetrics");
    public string CurrentSessionTitleText => T("CurrentSession");
    public string SessionStartedLabelText => T("SessionStarted");
    public string SessionEventsLabelText => T("SessionEvents");
    public string AverageProcessingLabelText => T("AverageProcessing");
    public string AveragePresenceLabelText => T("AveragePresence");
    public string LatestSuccessfulTitleText => T("LatestSuccessful");
    public string LastSavedEventLabelText => T("LastSavedEvent");
    public string LastSuccessModeLabelText => T("DetectionMode");
    public string LastSuccessPresenceLabelText => T("PresenceScore");
    public string LastSuccessSpeedLabelText => T("Speed");
    public string LastSuccessProcessingLabelText => T("Processing");
    public string SelectedEventLabelText => T("SelectedEvent");
    public string FrameDetectedLabelText => T("FrameDetected");
    public string FrameZoneALabelText => T("FrameZoneAEnter");
    public string FrameZoneBLabelText => T("FrameZoneBEnter");
    public string FrameTriggerLabelText => T("FrameTrigger");
    public string RawVideoButtonText => T("RawVideo");
    public string AnnotatedVideoButtonText => T("AnnotatedVideo");
    public string OpenPreviewButtonText => T("OpenPreview");
    public string OpenFolderButtonText => T("OpenFolder");
    public string MetricsFileButtonText => T("MetricsFile");
    public string ApprovalTitleText => T("ApprovalTitle");
    public string ApprovalHintText => T("ApprovalHint");
    public string AiConfidenceLabelText => T("AiConfidence");
    public string AiRecommendationLabelText => T("AiRecommendation");
    public string CurrentModelLabelText => T("CurrentModel");
    public string ApproveEventButtonText => T("ApproveEvent");
    public string RejectEventButtonText => T("RejectEvent");
    public string MarkUncertainButtonText => T("MarkUncertain");
    public string SaveReviewButtonText => T("SaveReview");
    public string OperatorLabelText => T("OperatorLabel");
    public string OperatorNotesText => T("OperatorNotes");
    public string ApprovedLabelText => T("Approved");
    public string RejectedLabelText => T("Rejected");
    public string UncertainLabelText => T("Uncertain");
    public string TrainingCyclesLabelText => T("TrainingCycles");
    public string ReviewedEventsLabelText => T("ReviewedEvents");
    public string ArchivedEventsLabelText => T("ArchivedEvents");
    public string AverageConfidenceLabelText => T("AverageConfidence");
    public string AiStatusLabelText => T("AiStatus");
    public string SettingsTitleText => T("SettingsTitle");
    public string SettingsHintText => T("SettingsHint");
    public string ThemeLabelText => T("Theme");
    public string ThemeValueText => T("ThemeValue");
    public string OutputFolderLabelText => T("OutputFolder");
    public string ProgressFileLabelText => T("ProgressFile");
    public string ModelPackageLabelText => T("ModelPackage");
    public string ProgressNotesLabelText => T("ProgressNotes");
    public string SaveProgressButtonText => T("SaveProgress");
    public string LoadProgressButtonText => T("LoadProgress");
    public string ExportModelButtonText => T("ExportModel");
    public string ImportModelButtonText => T("ImportModel");
    public string OpenOutputFolderButtonText => T("OpenOutputFolder");
    public string ModelImportLabelText => T("ModelImportLabel");
    public string DatasetBrowserTitleText => T("DatasetBrowserTitle");
    public string DatasetBrowserHintText => T("DatasetBrowserHint");
    public string ReviewFileLabelText => T("ReviewFileLabel");
    public string OpenReviewFileButtonText => T("OpenReviewFile");
    public string ArchiveEmptyHintText => T("ArchiveEmptyHint");
    public string PassiveAiTitleText => T("PassiveAi");
    public string TelemetryTitleText => T("Telemetry");
    public string ActivityLogTitleText => T("ActivityLogTitle");

    [RelayCommand]
    private void Init()
    {
        try
        {
            int ok = NativeBridge.dp_init(ref _config);
            _initialized = ok == 1;
            StatusText = _initialized ? T("StatusCameraReady") : T("StatusInitFailed");
            SummaryText = _initialized ? T("SummaryInitOk") : T("SummaryInitFail");
            ErrorText = NativeBridge.ReadError();
            if (_initialized)
            {
                _timer.Start();
                Log(T("LogCameraInit"));
            }
        }
        catch (Exception ex)
        {
            ErrorText = ex.Message;
            StatusText = T("StatusInitFailed");
        }
    }

    [RelayCommand]
    private void Start()
    {
        try
        {
            if (!_initialized)
            {
                Init();
            }
            int ok = NativeBridge.dp_start();
            StatusText = ok == 1 ? T("StatusAnalysisRunning") : T("StatusStartFailed");
            SummaryText = ok == 1 ? T("SummaryStartOk") : T("SummaryStartFail");
            ErrorText = NativeBridge.ReadError();
            if (ok == 1)
            {
                _timer.Start();
                Log(T("LogAnalysisStarted"));
            }
        }
        catch (Exception ex)
        {
            ErrorText = ex.Message;
            StatusText = T("StatusStartFailed");
        }
    }

    [RelayCommand]
    private void Stop()
    {
        try
        {
            NativeBridge.dp_stop();
            StatusText = T("StatusAnalysisStopped");
            SummaryText = T("SummaryStop");
            ErrorText = NativeBridge.ReadError();
            Log(T("LogAnalysisStopped"));
        }
        catch (Exception ex)
        {
            ErrorText = ex.Message;
            StatusText = T("StatusAnalysisStopped");
        }
    }

    [RelayCommand]
    private void RefreshArchive()
    {
        try
        {
            var events = _archiveService.LoadEvents(OutputFolderPath);
            EventArchive.Clear();
            foreach (var item in events)
            {
                EventArchive.Add(item);
            }

            if (SelectedEvent is null || !EventArchive.Any(e => e.EventId == SelectedEvent.EventId))
            {
                SelectedEvent = EventArchive.FirstOrDefault();
            }

            UpdateArchiveReviewStats();
            RefreshAiBindings();
            Log(T("LogArchiveRefreshed"));
        }
        catch (Exception ex)
        {
            AiStatusText = ex.Message;
        }
    }

    [RelayCommand]
    private void ApproveEvent()
    {
        ApplyReviewLabel("Approved");
    }

    [RelayCommand]
    private void RejectEvent()
    {
        ApplyReviewLabel("Rejected");
    }

    [RelayCommand]
    private void MarkUncertain()
    {
        ApplyReviewLabel("Uncertain");
    }

    [RelayCommand]
    private void SaveReview()
    {
        if (SelectedEvent is null) return;
        _archiveService.SaveReview(SelectedEvent);
        _aiProgress.TrainingCycles++;
        UpdateArchiveReviewStats();
        RefreshAiBindings();
        AiStatusText = $"{T("ReviewSaved")}: #{SelectedEvent.EventId}";
        Log(T("LogReviewSaved"));
    }

    [RelayCommand]
    private void SaveProgress()
    {
        try
        {
            _aiAssistant.SaveProgress(ProgressFilePath, _aiProgress);
            AiStatusText = T("LogProgressSaved");
            Log(T("LogProgressSaved"));
        }
        catch (Exception ex)
        {
            AiStatusText = ex.Message;
        }
    }

    [RelayCommand]
    private void LoadProgress()
    {
        try
        {
            CopyProgress(_aiAssistant.LoadProgress(ProgressFilePath));
            AiStatusText = T("LogProgressLoaded");
            Log(T("LogProgressLoaded"));
        }
        catch (Exception ex)
        {
            AiStatusText = ex.Message;
        }
    }

    [RelayCommand]
    private void ExportModel()
    {
        try
        {
            _aiAssistant.ExportPackage(ModelPackagePath, _aiProgress, EventArchive);
            AiStatusText = T("LogPackageExported");
            Log(T("LogPackageExported"));
        }
        catch (Exception ex)
        {
            AiStatusText = ex.Message;
        }
    }

    [RelayCommand]
    private void ImportModel()
    {
        try
        {
            _aiAssistant.ImportPackage(ModelPackagePath, _aiProgress);
            RefreshAiBindings();
            OnPropertyChanged(nameof(ModelImportText));
            AiStatusText = T("LogPackageImported");
            Log(T("LogPackageImported"));
        }
        catch (Exception ex)
        {
            AiStatusText = ex.Message;
        }
    }

    [RelayCommand]
    private void OpenRawVideo() => _archiveService.OpenPath(SelectedEvent?.RawVideoPath);

    [RelayCommand]
    private void OpenAnnotatedVideo() => _archiveService.OpenPath(SelectedEvent?.AnnotatedVideoPath);

    [RelayCommand]
    private void OpenPreview() => _archiveService.OpenPath(SelectedEvent?.PreviewPath);

    [RelayCommand]
    private void OpenSelectedFolder() => _archiveService.OpenPath(SelectedEvent is null ? null : Path.GetDirectoryName(SelectedEvent.MetricsPath));

    [RelayCommand]
    private void OpenSelectedMetrics() => _archiveService.OpenPath(SelectedEvent?.MetricsPath);

    [RelayCommand]
    private void OpenSelectedReview() => _archiveService.OpenPath(SelectedEvent?.ReviewPath);

    [RelayCommand]
    private void OpenOutputFolder() => _archiveService.OpenPath(OutputFolderPath);

    private void CopyProgress(AiProgressSnapshot snapshot)
    {
        _aiProgress.ModelName = snapshot.ModelName;
        _aiProgress.ModelVersion = snapshot.ModelVersion;
        _aiProgress.ApprovedEvents = snapshot.ApprovedEvents;
        _aiProgress.RejectedEvents = snapshot.RejectedEvents;
        _aiProgress.UncertainEvents = snapshot.UncertainEvents;
        _aiProgress.TrainingCycles = snapshot.TrainingCycles;
        _aiProgress.ReviewedEvents = snapshot.ReviewedEvents;
        _aiProgress.ArchivedEvents = snapshot.ArchivedEvents;
        _aiProgress.AverageConfidence = snapshot.AverageConfidence;
        _aiProgress.LastImportedPackage = snapshot.LastImportedPackage;
        _aiProgress.Notes = snapshot.Notes;
        _aiProgress.LastUpdatedUtc = snapshot.LastUpdatedUtc;
        RefreshAiBindings();
    }

    private void Poll()
    {
        try
        {
            if (NativeBridge.dp_get_latest_state(out DpTargetState state) == 1)
            {
                _lastState = state;
                _processedFrames++;
                _processingAccum += state.processingMs;
                _presenceAccum += state.presenceScore;
                _smoothedSpeed = _processedFrames == 1 ? state.speedPxS : (_smoothedSpeed * 0.82) + (state.speedPxS * 0.18);

                CameraReadyText = BoolText(state.cameraReady == 1);
                CaptureFpsText = state.captureFps > 0 ? $"{state.captureFps:F1}" : "-";
                ProcessingText = state.processingMs > 0 ? $"{state.processingMs:F2} ms" : "-";
                RecordingText = BoolText(state.isRecording == 1);
                HasTargetText = BoolText(state.hasTarget == 1);
                SpeedText = state.hasTarget == 1 ? $"{state.speedPxS:F1} px/s" : "-";
                SmoothedSpeedText = state.hasTarget == 1 ? $"{_smoothedSpeed:F1} px/s" : "-";
                DetectionModeText = TriggerModeToText(state.triggerMode);
                PresenceText = state.presenceScore > 0 ? $"{state.presenceScore:F3}" : "-";
                ObservationQualityText = _aiAssistant.ComputeObservationQuality(state.presenceScore, state.speedPxS, state.insideZoneB).ToUpperInvariant();
                BackgroundStabilityText = _aiAssistant.ComputeBackgroundStability(state.presenceScore, state.processingMs).ToUpperInvariant();
                SceneComplexityText = _aiAssistant.ComputeSceneComplexity(state.processingMs, state.presenceScore, state.speedPxS).ToUpperInvariant();
                FrameIdText = state.frameId.ToString();
                ZoneAText = BoolText(state.insideZoneA == 1);
                ZoneBText = BoolText(state.insideZoneB == 1);
                BBoxText = state.hasTarget == 1 ? $"{state.bbox.x}, {state.bbox.y}, {state.bbox.w}, {state.bbox.h}" : "-";
                CentroidText = state.hasTarget == 1 ? $"{state.centroidX:F1}, {state.centroidY:F1}" : "-";
                SessionStartedText = _sessionStarted.ToString("yyyy-MM-dd HH:mm:ss");
                SessionEventsText = state.eventCount.ToString();
                AverageProcessingText = _processedFrames > 0 ? $"{_processingAccum / _processedFrames:F2} ms" : "-";
                AveragePresenceText = _processedFrames > 0 ? $"{_presenceAccum / _processedFrames:F3}" : "-";
                StatusText = ComposeStatus(state);
                SummaryText = ComposeSummary(state);

                UpdateLiveAiEstimate(state);

                if (state.eventCount > _lastEventCount)
                {
                    _lastEventCount = state.eventCount;
                    RefreshArchive();
                    var latest = EventArchive.FirstOrDefault();
                    if (latest is not null)
                    {
                        LastSavedEventText = latest.Summary;
                        LastSuccessModeText = latest.TriggerMode;
                        LastSuccessPresenceText = latest.PresenceScore.ToString("F3");
                        LastSuccessSpeedText = $"{latest.SpeedPxPerSec:F1} px/s";
                        LastSuccessProcessingText = $"{latest.ProcessingMs:F2} ms";
                        SelectedEvent ??= latest;
                    }
                }

                bool isRecording = state.isRecording == 1;
                if (isRecording && !_lastRecording)
                {
                    Log(T("StatusRecordingEvent"));
                }
                _lastRecording = isRecording;
            }

            RefreshFrame();
            ErrorText = NativeBridge.ReadError();
        }
        catch (Exception ex)
        {
            ErrorText = ex.Message;
        }
    }

    private void UpdateLiveAiEstimate(DpTargetState state)
    {
        var transient = new EventRecord
        {
            EventId = state.eventCount,
            PresenceScore = state.presenceScore,
            SpeedPxPerSec = state.speedPxS,
            ProcessingMs = state.processingMs,
            FrameZoneAEnter = state.insideZoneA,
            FrameZoneBEnter = state.insideZoneB,
            TriggerMode = TriggerModeToText(state.triggerMode),
            ObservationQuality = _aiAssistant.ComputeObservationQuality(state.presenceScore, state.speedPxS, state.insideZoneB),
            SceneComplexity = _aiAssistant.ComputeSceneComplexity(state.processingMs, state.presenceScore, state.speedPxS),
            BackgroundStability = _aiAssistant.ComputeBackgroundStability(state.presenceScore, state.processingMs)
        };

        double confidence = _aiAssistant.ComputeConfidence(transient);
        AiConfidenceText = $"{confidence * 100:F0}%";
        _aiProgress.AverageConfidence = EventArchive.Count > 0 ? EventArchive.Average(e => _aiAssistant.ComputeConfidence(e)) : confidence;
        AverageConfidenceHistoryText = $"{_aiProgress.AverageConfidence * 100:F0}%";

        var recommendation = _aiAssistant.ComputeRecommendation(confidence);
        AiRecommendationText = recommendation switch
        {
            "approve" => T("RecommendationApprove"),
            "reject" => T("RecommendationReject"),
            _ => T("RecommendationReview")
        };
    }

    private void UpdateSelectedEventAnalytics(EventRecord? record)
    {
        if (record is null)
        {
            AiRecommendationText = T("RecommendationReview");
            return;
        }

        var confidence = _aiAssistant.ComputeConfidence(record);
        AiConfidenceText = $"{confidence * 100:F0}%";
        AverageConfidenceHistoryText = EventArchive.Count > 0 ? $"{EventArchive.Average(e => _aiAssistant.ComputeConfidence(e)) * 100:F0}%" : AiConfidenceText;

        var recommendation = _aiAssistant.ComputeRecommendation(confidence);
        AiRecommendationText = recommendation switch
        {
            "approve" => T("RecommendationApprove"),
            "reject" => T("RecommendationReject"),
            _ => T("RecommendationReview")
        };
    }

    private void LoadSelectedEventAssets()
    {
        EventPreviewBitmap = null;
        if (SelectedEvent is null || string.IsNullOrWhiteSpace(SelectedEvent.PreviewPath) || !File.Exists(SelectedEvent.PreviewPath))
        {
            return;
        }

        try
        {
            EventPreviewBitmap = new Bitmap(SelectedEvent.PreviewPath);
        }
        catch
        {
            EventPreviewBitmap = null;
        }
    }

    private void RefreshFrame()
    {
        const int maxBuffer = 3840 * 2160 * 4;
        IntPtr ptr = Marshal.AllocHGlobal(maxBuffer);
        try
        {
            int ok = NativeBridge.dp_get_latest_frame_rgba(ptr, maxBuffer, out int width, out int height);
            if (ok != 1 || width <= 0 || height <= 0) return;

            int size = width * height * 4;
            var bytes = new byte[size];
            Marshal.Copy(ptr, bytes, 0, size);

            var bmp = new WriteableBitmap(new PixelSize(width, height), new Vector(96, 96), PixelFormat.Rgba8888, AlphaFormat.Unpremul);
            using var fb = bmp.Lock();
            Marshal.Copy(bytes, 0, fb.Address, size);
            PreviewBitmap = bmp;
        }
        finally
        {
            Marshal.FreeHGlobal(ptr);
        }
    }

    private void ApplyReviewLabel(string label)
    {
        if (SelectedEvent is null) return;
        SelectedEvent.Label = label;
        OnPropertyChanged(nameof(SelectedEventLabel));
        SaveReview();
    }

    private void UpdateArchiveReviewStats()
    {
        _aiProgress.ArchivedEvents = EventArchive.Count;
        _aiProgress.ApprovedEvents = EventArchive.Count(e => e.Label == "Approved");
        _aiProgress.RejectedEvents = EventArchive.Count(e => e.Label == "Rejected");
        _aiProgress.UncertainEvents = EventArchive.Count(e => e.Label == "Uncertain");
        _aiProgress.ReviewedEvents = EventArchive.Count(e => e.Label != "Pending");
        _aiProgress.AverageConfidence = EventArchive.Count > 0 ? EventArchive.Average(e => _aiAssistant.ComputeConfidence(e)) : 0.0;
    }

    private void RefreshAiBindings()
    {
        CurrentModelText = $"{_aiProgress.ModelName} ({_aiProgress.ModelVersion})";
        ApprovedCountText = _aiProgress.ApprovedEvents.ToString();
        RejectedCountText = _aiProgress.RejectedEvents.ToString();
        UncertainCountText = _aiProgress.UncertainEvents.ToString();
        TrainingCyclesText = _aiProgress.TrainingCycles.ToString();
        ReviewedEventsText = _aiProgress.ReviewedEvents.ToString();
        ArchivedEventsText = _aiProgress.ArchivedEvents.ToString();
        AverageConfidenceHistoryText = $"{_aiProgress.AverageConfidence * 100:F0}%";
        ProgressNotesText = _aiProgress.Notes;
        OnPropertyChanged(nameof(ModelImportText));
    }

    private string TriggerModeToText(int triggerMode) => triggerMode switch
    {
        1 => T("Motion"),
        2 => T("StaticPresence"),
        _ => T("Idle")
    };

    private string ComposeStatus(DpTargetState state)
    {
        if (state.isRecording == 1) return T("StatusRecordingEvent");
        if (state.staticConfirmed == 1) return T("StatusStaticLock");
        if (state.hasTarget == 1 && state.insideZoneB == 1) return T("StatusTriggerEngaged");
        if (state.hasTarget == 1 && state.insideZoneA == 1) return T("StatusTrackingZoneA");
        if (state.hasTarget == 1) return T("StatusTargetDetected");
        if (state.cameraReady == 1) return T("StatusCameraReady");
        return T("Idle");
    }

    private string ComposeSummary(DpTargetState state)
    {
        if (state.isRecording == 1) return T("SummaryRecording");
        if (state.staticConfirmed == 1) return T("SummaryStatic");
        if (state.hasTarget == 1 && state.insideZoneB == 1) return T("SummaryZoneB");
        if (state.hasTarget == 1 && state.insideZoneA == 1) return T("SummaryZoneA");
        if (state.hasTarget == 1) return T("SummaryTarget");
        if (state.cameraReady == 1) return T("SummaryCameraReady");
        return T("SummaryWaiting");
    }

    private void RefreshLocalizedBindings()
    {
        foreach (var propertyName in new[]
        {
            nameof(AppTitleText), nameof(AppSubtitleText), nameof(AssistantTabText), nameof(MetricsTabText), nameof(ApprovalTabText), nameof(SettingsTabText),
            nameof(InitButtonText), nameof(StartButtonText), nameof(StopButtonText), nameof(RefreshArchiveButtonText), nameof(LanguageLabelText), nameof(ThemeLabelText),
            nameof(ThemeValueText), nameof(LivePreviewTitleText), nameof(LivePreviewHintText), nameof(OverviewTitleText), nameof(CameraLabelText), nameof(CameraReadyLabelText),
            nameof(CaptureFpsLabelText), nameof(ProcessingLabelText), nameof(RecordingLabelText), nameof(HasTargetLabelText), nameof(SpeedLabelText),
            nameof(SmoothedSpeedLabelText), nameof(DetectionModeLabelText), nameof(PresenceScoreLabelText), nameof(ObservationQualityLabelText),
            nameof(BackgroundStabilityLabelText), nameof(SceneComplexityLabelText), nameof(FrameIdLabelText), nameof(ZoneALabelText), nameof(ZoneBLabelText),
            nameof(BBoxLabelText), nameof(CentroidLabelText), nameof(SummaryLabelText), nameof(EventArchiveTitleText), nameof(EventMetricsTitleText),
            nameof(CurrentSessionTitleText), nameof(SessionStartedLabelText), nameof(SessionEventsLabelText), nameof(AverageProcessingLabelText), nameof(AveragePresenceLabelText),
            nameof(LatestSuccessfulTitleText), nameof(LastSavedEventLabelText), nameof(LastSuccessModeLabelText), nameof(LastSuccessPresenceLabelText),
            nameof(LastSuccessSpeedLabelText), nameof(LastSuccessProcessingLabelText), nameof(SelectedEventLabelText), nameof(FrameDetectedLabelText),
            nameof(FrameZoneALabelText), nameof(FrameZoneBLabelText), nameof(FrameTriggerLabelText), nameof(RawVideoButtonText), nameof(AnnotatedVideoButtonText),
            nameof(OpenPreviewButtonText), nameof(OpenFolderButtonText), nameof(MetricsFileButtonText), nameof(ApprovalTitleText), nameof(ApprovalHintText),
            nameof(AiConfidenceLabelText), nameof(AiRecommendationLabelText), nameof(CurrentModelLabelText), nameof(ApproveEventButtonText), nameof(RejectEventButtonText),
            nameof(MarkUncertainButtonText), nameof(SaveReviewButtonText), nameof(OperatorLabelText), nameof(OperatorNotesText), nameof(ApprovedLabelText),
            nameof(RejectedLabelText), nameof(UncertainLabelText), nameof(TrainingCyclesLabelText), nameof(ReviewedEventsLabelText), nameof(ArchivedEventsLabelText),
            nameof(AverageConfidenceLabelText), nameof(AiStatusLabelText), nameof(SettingsTitleText), nameof(SettingsHintText), nameof(OutputFolderLabelText),
            nameof(ProgressFileLabelText), nameof(ModelPackageLabelText), nameof(ProgressNotesLabelText), nameof(SaveProgressButtonText), nameof(LoadProgressButtonText),
            nameof(ExportModelButtonText), nameof(ImportModelButtonText), nameof(OpenOutputFolderButtonText), nameof(ModelImportLabelText), nameof(DatasetBrowserTitleText),
            nameof(DatasetBrowserHintText), nameof(ReviewFileLabelText), nameof(OpenReviewFileButtonText), nameof(ArchiveEmptyHintText),
            nameof(PassiveAiTitleText), nameof(TelemetryTitleText), nameof(ActivityLogTitleText)
        })
        {
            OnPropertyChanged(propertyName);
        }
    }

    private void Log(string message)
    {
        EventLog.Insert(0, $"{DateTime.Now:HH:mm:ss} | {message}");
        while (EventLog.Count > 80)
        {
            EventLog.RemoveAt(EventLog.Count - 1);
        }
    }
}
