# Heat Exchanger Monitor

Tessera plugin for an ESP32-P4 panel. Displays up to eight Home Assistant temperature sensors, their current values and a shared history chart.

## Features

- Eight independently selectable Home Assistant `sensor` entities.
- An independently editable display name for every sensor (T1–T8 by default).
- An independently selectable line color for every sensor.
- Current temperature values displayed below the chart.
- A shared history graph with up to eight sensor traces.
- Tap the tile to cycle through 6 hours, 24 hours and 7 days.
- Supports different tile sizes, including full-page layout.
- Missing history samples are plotted at 0 °C as a diagnostic baseline.

## Compatibility

- Tessera plugin API: 0.31.
- Manifest minimum ESPHome version: 2026.6.2.
- Successfully built by the user in ESPHome 2026.11.1 for the ESP32-P4 target after the C++ type fix in version 0.2.6.

## Installation

Install the plugin through Tessera Plugins, add **Temperature history** to a page, then configure the entity, display name and line color for each sensor. Choose Full page if a full-screen graph is desired.

This plugin is separate from the ESP32-C3 heat-exchanger sensor controller and does not modify its firmware.

## Version 0.2.6

Fixes a C++ template type mismatch in the graph coordinate calculation (`std::max`), which prevented compilation with the user's ESPHome 2026.11.1 / ESP-IDF 5.5.6 toolchain. The user confirmed that the corrected build installs and runs, sensor selection/name/color settings work, temperatures display, and the graph period changes on tap.


### Graph modes (0.2.7)
Tap the tile to cycle through 24 h, 7 d, 6 h and LIVE. LIVE records a new sample whenever Home Assistant sends updated entity states and scrolls the 48-sample graph. The bottom axis shows local time; historical modes show matching time/date labels.
