# Use pure LVGL for the widescreen UI instead of EEZ Studio

Upstream GaggiMate authors its 480×480 circular interface in EEZ Studio, generating hardcoded pixel coordinates under `src/display/ui/default/eez/`. For our 800×480 **Widescreen Panel**, we will implement Phase 2 as a separate pure-LVGL `WidescreenUI` class alongside `DefaultUI` rather than forking the `.eez-project`. This keeps upstream EEZ regenerations conflict-free when merging from `jniebuhr/gaggimate` and avoids requiring the EEZ Studio GUI to iterate on layouts.

## Considered Options

- **Fork the EEZ Studio project at 800×480**: Rejected because every upstream EEZ export rewrites large generated C files, creating painful merge conflicts and coupling layout work to a specific EEZ Studio version.
- **Permanently center the 480×480 circular UI**: Useful as a Phase 1 bring-up step to validate hardware, but wastes 40% of the 800×480 screen area long term.
