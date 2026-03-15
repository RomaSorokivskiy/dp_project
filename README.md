# DP Object Tracker Assistant — final analytics build

This build uses the existing `dp_core` pipeline as the realtime source and expands the desktop application into a complete operator-facing analytics tool.

## What is included

- Live assistant tab with annotated preview and current telemetry
- Metrics tab with session statistics and event archive browser
- Operator approval tab with preview, raw/annotated video access, labels and notes
- Settings tab with Ukrainian/English UI, fixed dark theme, progress save/load, package export/import and output folder actions
- Passive AI analytics layer for:
  - event confidence
  - observation quality
  - background stability
  - scene complexity
  - review progress and dataset status
- Per-event package files written by the core:
  - `preview.jpg`
  - `raw_event.avi`
  - `annotated_event.avi`
  - `event.json`
- Global CSV session log: `captures_v14/events.csv`

## Safe scope

The assistant layer is passive. It does not control the realtime trigger loop and does not change the core trigger logic. It is intended for review, dataset growth, event quality analysis and operator workflow.

## Build

See `docs/INSTALL_WINDOWS.md`.
