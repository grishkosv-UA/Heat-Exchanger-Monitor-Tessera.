# Heat Exchanger Monitor

A Tessera plugin for an ESP32-P4 touch panel. It displays up to eight Home Assistant temperature sensors, their current values and a shared history chart.

## Features

- Eight independently selectable Home Assistant `sensor` entities.
- Editable display names (T1–T8 by default).
- Adjustable tile size, including a full-page layout.
- Eight history series in one chart.
- Tap the tile to cycle through 6 hours, 24 hours and 7 days.
- Current sensor values below the chart.

The plugin reads the selected entities through Tessera's tile entity options and requests history through `history/history_during_period`.

## Install

Add the repository or this folder through Tessera's Plugins page, add **Temperature history** to a page, and select the desired entities in its options. Set the tile size to Full page for the whole-panel view.

## Notes

This plugin does not change the separate ESP32-C3 sensor controller or its ESPHome configuration.
