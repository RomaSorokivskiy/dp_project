# Windows build and run

## Requirements

- Visual Studio 2022 with **Desktop development with C++**
- .NET 8 SDK
- OpenCV 4.x extracted to `C:\libs\opencv` (or adjust the path)
- PowerShell

## Build

```powershell
cd D:\Work
Expand-Archive .\DP_ObjectTracker_V1_4_1_final_analytics.zip -DestinationPath . -Force
cd .\DP_ObjectTracker_V1\scripts
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_all_windows.ps1 -OpenCvDir "C:\libs\opencv\build"
```

## Run

```powershell
$env:PATH = "C:\libs\opencv\build\x64\vc16\bin;$env:PATH"
cd D:\Work\DP_ObjectTracker_V1\ui\ObjectTracker.UI\bin\Release\net8.0
.\ObjectTracker.UI.exe
```

## What to test first

1. Press **Init Camera**
2. Confirm that live preview is visible
3. Press **Start Analysis**
4. Create one event so the core writes `captures_v14/event_*`
5. Open the **Metrics** and **Operator approval** tabs
6. Confirm that `event.json`, `preview.jpg`, `raw_event.avi` and `annotated_event.avi` exist
7. Save a review and then save assistant progress
