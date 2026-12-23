# Changelog

## 0.2.8
- Move the graph period selector from the header to the bottom-right footer, preventing it from competing with the title/current-time display.
- Keep the period selector aligned opposite the status hint; shorten the status label area to avoid overlap.


## 0.2.6
- Fix `std::max` template argument mismatch in graph Y-coordinate calculation (`1` changed to `1L`), allowing compilation with the ESPHome 2026.11.1 / ESP-IDF 5.5.6 toolchain used for validation.
- Confirmed by the user: plugin builds and runs; all eight sensors can be selected; each sensor name and color can be edited independently; temperatures display; tapping cycles the graph period.

## 0.2.5
- Replace the optional LVGL Chart widget with native LVGL Line objects because the Smart Panel build does not enable the Chart module.
- Keep eight independently colored sensor traces, the 6 h / 24 h / 7 d history periods, and 0 °C diagnostic plotting for missing samples.
- Hide unconfigured sensor traces and retain the existing sensor labels and color settings.

## 0.2.4
- Add an individual color picker for each of the eight sensor lines.
- Draw selected sensors at 0 °C wherever history data is missing, including when no history is returned, so chart rendering can be diagnosed.
- Keep unselected sensor series hidden and include 0 °C in the chart range.


## 0.2.3
- Clear every history point before loading a new period, preventing stale values from a previous response from remaining in chart gaps.
- Track valid points explicitly so missing or non-numeric history states are rendered as gaps.
- Calculate chart bounds from valid points only.

## 0.2.2
- Fix Home Assistant history response parsing as an entity-keyed object.
- Support abbreviated `s` state keys with minimal_response.
- Fall back to entity ID lookup in on_state and use the latest history point as initial current value.

## 0.2.1
- Fix history mapping when only some sensor options are selected.
- Guard theme updates against objects not yet created.


## 0.2.7
- Added a fourth graph mode: LIVE, with a rolling 48-sample curve.
- Live samples are captured on Home Assistant state updates, matching the incoming sensor update cadence rather than polling at a fixed interval.
- Added a five-point time axis: local clock labels for LIVE, clock labels for 6 h/24 h, and dates for 7 d.
- Disabled history refresh while LIVE is selected.
