#include "heat_exchanger_monitor.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace esphome::heat_exchanger_monitor {
using tessera::Font;
namespace ui = tessera::ui;

static constexpr uint8_t SENSOR_COUNT = 8;
static constexpr uint8_t MAX_POINTS = 48;
static const char *const SENSOR_KEYS[SENSOR_COUNT] = {
    "sensor_1", "sensor_2", "sensor_3", "sensor_4",
    "sensor_5", "sensor_6", "sensor_7", "sensor_8"};
static const char *const LABEL_KEYS[SENSOR_COUNT] = {
    "label_1", "label_2", "label_3", "label_4",
    "label_5", "label_6", "label_7", "label_8"};
static const uint8_t PERIOD_HOURS[] = {6, 24, 168};
static const char *const PERIOD_NAMES[] = {"6 h", "24 h", "7 d"};

struct SensorHistory {
  char entity[72] = {};
  char label[28] = {};
  float values[MAX_POINTS] = {};
  uint8_t count = 0;
  bool valid = false;
  float current = NAN;
};

class HeatExchangerTile : public tessera::Tile {
 public:
  explicit HeatExchangerTile(HeatExchangerMonitor *plugin) : plugin_(plugin) {}
  ~HeatExchangerTile() override { plugin_->forget(this); }

  void create(const tessera::TileContext &c) override {
    parent_ = c.parent;
    width_ = c.width;
    height_ = c.height;
    period_index_ = 1;
    selected_ = 0;
    for (uint8_t i = 0; i < SENSOR_COUNT; ++i) {
      const char *entity = c.options[SENSOR_KEYS[i]] | "";
      const char *label = c.options[LABEL_KEYS[i]] | "";
      snprintf(sensors_[i].entity, sizeof(sensors_[i].entity), "%s", entity);
      snprintf(sensors_[i].label, sizeof(sensors_[i].label), "%s", label[0] ? label : default_label(i));
      if (entity[0]) ++selected_;
    }

    title_ = ui::label(parent_, Font::TITLE, theme::INK);
    lv_obj_set_pos(title_, 0, 0);
    lv_obj_set_width(title_, width_);
    ui::set_text(title_, c.name && c.name[0] ? c.name : plugin_->text("app_title"));

    period_ = ui::label(parent_, Font::BODY, theme::MUTED);
    lv_obj_set_pos(period_, 0, ui::line_height(Font::TITLE) + ui::px(2));
    lv_obj_set_width(period_, width_);
    ui::set_text(period_, PERIOD_NAMES[period_index_]);

    chart_ = lv_chart_create(parent_);
    lv_obj_set_pos(chart_, 0, ui::line_height(Font::TITLE) + ui::line_height(Font::BODY) + ui::px(10));
    lv_obj_set_size(chart_, width_, std::max(40, height_ - ui::line_height(Font::TITLE) - ui::line_height(Font::BODY) - ui::px(58)));
    lv_chart_set_type(chart_, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart_, MAX_POINTS);
    lv_chart_set_div_line_count(chart_, 4, 5);
    lv_chart_set_update_mode(chart_, LV_CHART_UPDATE_MODE_SHIFT);
    lv_obj_set_style_bg_opa(chart_, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(chart_, 0, LV_PART_MAIN);
    lv_obj_set_style_line_width(chart_, std::max(1, ui::px(2)), LV_PART_ITEMS);
    lv_obj_set_style_line_width(chart_, std::max(1, ui::px(1)), LV_PART_MAIN);

    const lv_color_t ink = ui::color(theme::INK);
    const lv_color_t muted = ui::color(theme::MUTED);
    for (uint8_t i = 0; i < SENSOR_COUNT; ++i) {
      const lv_color_t color = lv_color_mix(ink, muted, static_cast<uint8_t>(25 + i * 28));
      series_[i] = lv_chart_add_series(chart_, color, LV_CHART_AXIS_PRIMARY_Y);
      for (uint8_t p = 0; p < MAX_POINTS; ++p)
        lv_chart_set_value_by_id(chart_, series_[i], p, LV_CHART_POINT_NONE);
    }

    values_ = ui::label(parent_, Font::BODY, theme::INK);
    lv_obj_set_pos(values_, 0, height_ - ui::line_height(Font::BODY) - ui::px(2));
    lv_obj_set_width(values_, width_);
    lv_label_set_long_mode(values_, LV_LABEL_LONG_DOT);

    status_ = ui::label(parent_, Font::BODY, theme::MUTED);
    lv_obj_set_pos(status_, 0, lv_obj_get_y(chart_) + lv_obj_get_height(chart_) + ui::px(2));
    lv_obj_set_width(status_, width_);
    refresh_text();
    plugin_->listen(this);
    request();
    on_theme();
  }

  void on_state(JsonObjectConst data) override {
    JsonObjectConst entities = data["entities"];
    for (uint8_t i = 0; i < SENSOR_COUNT; ++i) {
      if (!sensors_[i].entity[0]) continue;
      JsonObjectConst e = entities[SENSOR_KEYS[i]];
      if (e.isNull()) e = entities[sensors_[i].entity];
      const char *state = e["state"] | "";
      char *end = nullptr;
      const float v = strtof(state, &end);
      if (state[0] && end != state && std::isfinite(v)) {
        sensors_[i].current = v;
        sensors_[i].valid = true;
      }
    }
    refresh_text();
  }

  void on_tick(uint32_t epoch) override {
    if (epoch && (!last_request_ || epoch - last_request_ >= 300)) request();
  }

  void on_tap() override {
    period_index_ = static_cast<uint8_t>((period_index_ + 1) % 3);
    ui::set_text(period_, PERIOD_NAMES[period_index_]);
    request();
  }

  void on_theme() override {
    if (title_) ui::set_color(title_, theme::INK);
    if (period_) ui::set_color(period_, theme::MUTED);
    if (values_) ui::set_color(values_, theme::INK);
    if (status_) ui::set_color(status_, theme::MUTED);
    const lv_color_t ink = ui::color(theme::INK), muted = ui::color(theme::MUTED);
    for (uint8_t i = 0; i < SENSOR_COUNT; ++i)
      if (series_[i] && chart_) lv_chart_set_series_color(chart_, series_[i], lv_color_mix(ink, muted, static_cast<uint8_t>(25 + i * 28)));
    if (chart_) {
      lv_obj_set_style_line_color(chart_, ui::color(theme::TRACK), LV_PART_MAIN);
      lv_obj_set_style_text_color(chart_, ui::color(theme::MUTED), LV_PART_TICKS);
    }
  }

  void accept_history(uint32_t id, JsonVariantConst result_var) {
    if (!id || id != request_id_) return;
    JsonObjectConst result_obj = result_var.as<JsonObjectConst>();
    JsonArrayConst result_arr = result_var.as<JsonArrayConst>();
    uint8_t arr_index = 0;

    for (uint8_t i = 0; i < SENSOR_COUNT; ++i) {
      SensorHistory &s = sensors_[i];
      s.count = 0;
      if (!s.entity[0]) continue;

      JsonArrayConst rows;
      if (!result_obj.isNull()) {
        rows = result_obj[s.entity].as<JsonArrayConst>();
      } else if (!result_arr.isNull() && arr_index < result_arr.size()) {
        rows = result_arr[arr_index++].as<JsonArrayConst>();
      }

      const size_t total = rows.size();
      size_t row_index = 0;
      for (JsonVariantConst row : rows) {
        const char *state = row["s"] | (row["state"] | "");
        char *end = nullptr;
        const float v = strtof(state, &end);
        if (state[0] && end != state && std::isfinite(v) && total) {
          const uint8_t slot = static_cast<uint8_t>(std::min<size_t>(MAX_POINTS - 1, row_index * MAX_POINTS / total));
          s.values[slot] = v;
          if (s.count <= slot) s.count = slot + 1;
        }
        ++row_index;
      }

      if (s.count) {
        s.valid = true;
        if (!std::isfinite(s.current)) {
          s.current = s.values[s.count - 1];
        }
      }

      for (uint8_t p = 0; p < MAX_POINTS; ++p) {
        const lv_coord_t value = p < s.count ? static_cast<lv_coord_t>(lroundf(s.values[p] * 10.0f)) : LV_CHART_POINT_NONE;
        lv_chart_set_value_by_id(chart_, series_[i], p, value);
      }
    }

    fit_chart();
    refresh_text();
    lv_chart_refresh(chart_);
  }

  uint32_t request_id() const { return request_id_; }

 private:
  static const char *default_label(uint8_t i) {
    static const char *const names[] = {"T1", "T2", "T3", "T4", "T5", "T6", "T7", "T8"};
    return names[i < SENSOR_COUNT ? i : 0];
  }

  void request() {
    const char *entities[SENSOR_COUNT];
    uint8_t n = 0;
    for (uint8_t i = 0; i < SENSOR_COUNT; ++i)
      if (sensors_[i].entity[0]) entities[n++] = sensors_[i].entity;
    if (!n) {
      ui::set_text(status_, plugin_->text("select_sensors"));
      return;
    }
    const uint32_t id = plugin_->request_history(entities, n, PERIOD_HOURS[period_index_]);
    if (id) request_id_ = id;
    last_request_ = tessera::epoch();
    ui::set_text(status_, plugin_->text(id ? "loading_history" : "history_unavailable"));
  }

  void fit_chart() {
    float low = INFINITY, high = -INFINITY;
    for (const auto &s : sensors_)
      for (uint8_t p = 0; p < s.count; ++p) {
        low = std::min(low, s.values[p]);
        high = std::max(high, s.values[p]);
      }
    if (!std::isfinite(low) || !std::isfinite(high)) return;
    if (high - low < 0.1f) high = low + 1.0f;
    const int32_t lo = static_cast<int32_t>(floorf(low * 10.0f));
    const int32_t hi = static_cast<int32_t>(ceilf(high * 10.0f));
    lv_chart_set_range(chart_, LV_CHART_AXIS_PRIMARY_Y, lo, hi);
  }

  void refresh_text() {
    char line[220] = {};
    size_t used = 0;
    for (uint8_t i = 0; i < SENSOR_COUNT; ++i) {
      const SensorHistory &s = sensors_[i];
      if (!s.entity[0]) continue;
      char part[42];
      if (std::isfinite(s.current)) snprintf(part, sizeof(part), "%s %.1f°", s.label, s.current);
      else snprintf(part, sizeof(part), "%s —", s.label);
      const size_t len = strlen(part);
      if (used + len + 3 >= sizeof(line)) break;
      if (used) line[used++] = ' ';
      memcpy(line + used, part, len);
      used += len;
      line[used] = 0;
    }
    ui::set_text(values_, used ? line : plugin_->text("no_sensor_values"));
    char status[80];
    snprintf(status, sizeof(status), "%s · %u · %s", PERIOD_NAMES[period_index_], selected_, plugin_->text("tap_change_period"));
    ui::set_text(status_, status);
  }

  HeatExchangerMonitor *plugin_;
  SensorHistory sensors_[SENSOR_COUNT];
  lv_obj_t *parent_ = nullptr, *title_ = nullptr, *period_ = nullptr, *chart_ = nullptr, *values_ = nullptr, *status_ = nullptr;
  lv_chart_series_t *series_[SENSOR_COUNT] = {};
  int width_ = 0, height_ = 0;
  uint8_t selected_ = 0, period_index_ = 1;
  uint32_t request_id_ = 0, last_request_ = 0;
};

void HeatExchangerMonitor::setup() {
  add_tile("temperature_history", [this]() { return new HeatExchangerTile(this); });
}

uint32_t HeatExchangerMonitor::request_history(const char *const *entities, uint8_t count, uint8_t hours) {
  const uint32_t now = tessera::epoch();
  if (!now || !entities || !count) return 0;
  const time_t start_epoch = static_cast<time_t>(now) - static_cast<time_t>(hours) * 3600;
  struct tm utc;
  gmtime_r(&start_epoch, &utc);
  char start[32];
  strftime(start, sizeof(start), "%Y-%m-%dT%H:%M:%SZ", &utc);
  JsonDocument request;
  request["ask"] = "history/history_during_period";
  JsonObject data = request["data"].to<JsonObject>();
  data["start_time"] = start;
  JsonArray ids = data["entity_ids"].to<JsonArray>();
  for (uint8_t i = 0; i < count; ++i) ids.add(entities[i]);
  data["minimal_response"] = true;
  data["significant_changes_only"] = false;
  data["no_attributes"] = true;
  return tessera::send(this, request.as<JsonObjectConst>());
}

void HeatExchangerMonitor::on_message(JsonObjectConst message) {
  const uint32_t id = message["re"] | 0u;
  if (!id || !(message["ok"] | false)) return;
  JsonVariantConst result = message["result"];
  for (HeatExchangerTile *tile : listeners_)
    if (tile) tile->accept_history(id, result);
}

void HeatExchangerMonitor::listen(HeatExchangerTile *tile) {
  for (auto *entry : listeners_) if (entry == tile) return;
  for (auto &entry : listeners_) if (!entry) { entry = tile; return; }
}

void HeatExchangerMonitor::forget(HeatExchangerTile *tile) {
  for (auto &entry : listeners_) if (entry == tile) entry = nullptr;
}

}  // namespace esphome::heat_exchanger_monitor
