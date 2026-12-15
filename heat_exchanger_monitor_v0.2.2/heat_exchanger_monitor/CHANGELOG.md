# Changelog

## 0.2.2
- Fix Home Assistant `history/history_during_period` response parsing as an entity-keyed object instead of an array.
- Support abbreviated `"s"` state keys returned when `minimal_response` is enabled.
- Fallback to entity ID lookup in `on_state` and use the latest history point as initial current value.

## 0.2.1
- Put all on-screen strings in the Tessera `screen` translation section; keep editor labels in `app`.
- Offer adjustable tile sizes from 1x1 through the screen's available grid, while retaining full-page mode.
- Fix history result mapping when only some of the eight sensor options are selected.
- Guard theme updates against objects that have not yet been created.

## 0.2.0-dev
- Added whole-page tile sizing.
- Added eight sensor selectors and editable T1–T8 labels.
- Added Home Assistant history requests and an eight-series temperature chart.
- Added 6 h / 24 h / 7 d period cycling by tap.
- Added current sensor values and Russian translations.
