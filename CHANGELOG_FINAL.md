# Final analytics upgrade

## UI
- Reworked the application into four full tabs: Assistant, Metrics, Operator approval, Settings
- Added complete Ukrainian and English localization layer for the UI shell
- Kept a fixed dark theme and removed optional theme switching
- Added event archive browser and selected-event details panel
- Added operator review workflow with labels, notes and quick-open actions

## Passive AI analytics
- Added confidence scoring for archived and live events
- Added observation quality, scene complexity and background stability summaries
- Added assistant progress save/load and package export/import
- Added archive-derived assistant statistics: reviewed events, archived events, average confidence

## Core-side event package output
- Added richer CSV metrics
- Added per-event `event.json`
- Added frame indices for first detection, Zone A, Zone B and trigger frame
- Added derived qualitative fields in the event package

## Notes
- The realtime camera / detection pipeline from the selected base version was kept intact as requested
- The new assistant layer remains passive and operator-facing
