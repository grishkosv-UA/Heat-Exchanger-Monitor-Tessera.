# Heat Exchanger Monitor

Tessera plugin for eight Home Assistant temperature entities.

## Features in this development build

- Eight independently selectable Home Assistant sensor entities.
- Eight editable display labels (defaults T1–T8).
- Whole-page tile (`sizes: { full: true }`).
- Combined line chart for the selected sensors.
- Period selection by tapping the tile: 6 hours, 24 hours, 7 days.
- Current sensor values below the chart.
- History is requested from Home Assistant through the permitted websocket command `history/history_during_period`; the screen makes no direct network requests.

## Notes

- Sensor entities should be `sensor` entities with numeric states. The existing Heat-Controller T1–T8 entities are suitable.
- Home Assistant must have a valid clock and retain recorder history for the requested period.
- This is a first implementation pass against the Tessera plugin API 0.31. It still needs a real ESPHome/Tessera firmware build and on-device verification. The chart/history response parser may need adjustment to the exact response shape of the installed Tessera add-on.
- This plugin does not change the ESP32-C3 sensor firmware or entity IDs.
