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
static const char *const SENSOR_KEYS[SENSOR_COUNT] = {"sensor_1","sensor_2","sensor_3","sensor_4","sensor_5","sensor_6","sensor_7","sensor_8"};
static const char *const LABEL_KEYS[SENSOR_COUNT] = {"label_1","label_2","label_3","label_4","label_5","label_6","label_7","label_8"};
static const char *const COLOR_KEYS[SENSOR_COUNT] = {"color_1","color_2","color_3","color_4","color_5","color_6","color_7","color_8"};
static const char *const DEFAULT_COLORS[SENSOR_COUNT] = {"#ff5252","#ff9800","#ffeb3b","#4caf50","#00bcd4","#2196f3","#9c27b0","#e91e63"};
static lv_color_t parse_color(const char *value, const char *fallback) {
  const char *hex = (value && value[0]) ? value : fallback;
  if (*hex == '#') ++hex;
  char digits[7] = {};
  for (uint8_t i=0; i<6 && hex[i]; ++i) digits[i]=hex[i];
  char *end=nullptr;
  unsigned long rgb=strtoul(digits,&end,16);
  if (end==digits || *end!='\0' || strlen(digits)!=6) {
    hex=fallback[0]=='#' ? fallback+1 : fallback;
    for (uint8_t i=0; i<6 && hex[i]; ++i) digits[i]=hex[i];
    rgb=strtoul(digits,nullptr,16);
  }
  return lv_color_make(static_cast<uint8_t>((rgb>>16)&0xff), static_cast<uint8_t>((rgb>>8)&0xff), static_cast<uint8_t>(rgb&0xff));
}
static const uint8_t PERIOD_HOURS[] = {6,24,168};
static const char *const PERIOD_NAMES[] = {"6 h","24 h","7 d","LIVE"};
static constexpr uint8_t HISTORY_PERIODS = 3;

struct SensorHistory {
  char entity[72] = {};
  char label[28] = {};
  float values[MAX_POINTS] = {};
  bool point_valid[MAX_POINTS] = {};
  uint8_t count = 0;
  bool valid = false;
  float current = NAN;
};

class HeatExchangerTile : public tessera::Tile {
 public:
  explicit HeatExchangerTile(HeatExchangerMonitor *plugin) : plugin_(plugin) {}
  ~HeatExchangerTile() override { plugin_->forget(this); }

  void create(const tessera::TileContext &c) override {
    parent_=c.parent; width_=c.width; height_=c.height; period_index_=1; selected_=0;
    for (uint8_t i=0;i<SENSOR_COUNT;++i) {
      const char *entity=c.options[SENSOR_KEYS[i]] | "";
      const char *label=c.options[LABEL_KEYS[i]] | "";
      const char *color=c.options[COLOR_KEYS[i]] | DEFAULT_COLORS[i];
      snprintf(sensors_[i].entity,sizeof(sensors_[i].entity),"%s",entity);
      snprintf(sensors_[i].label,sizeof(sensors_[i].label),"%s",label[0]?label:default_label(i));
      colors_[i]=parse_color(color,DEFAULT_COLORS[i]);
      if(entity[0]) ++selected_;
    }
    title_=ui::label(parent_,Font::TITLE,theme::INK);
    lv_obj_set_pos(title_,0,0); lv_obj_set_width(title_,width_);
    ui::set_text(title_,c.name&&c.name[0]?c.name:plugin_->text("app_title"));
    period_=ui::label(parent_,Font::BODY,theme::MUTED);
    ui::set_text(period_,PERIOD_NAMES[period_index_]);
    chart_=lv_obj_create(parent_);
    chart_y_=ui::line_height(Font::TITLE)+ui::line_height(Font::BODY)+ui::px(10);
    chart_h_=std::max(36,height_-ui::line_height(Font::TITLE)-ui::line_height(Font::BODY)*3-ui::px(66));
    lv_obj_set_pos(chart_,0,chart_y_); lv_obj_set_size(chart_,width_,chart_h_);
    lv_obj_set_style_bg_opa(chart_,LV_OPA_TRANSP,LV_PART_MAIN);
    lv_obj_set_style_border_width(chart_,0,LV_PART_MAIN);
    lv_obj_set_style_pad_all(chart_,0,LV_PART_MAIN);
    lv_obj_clear_flag(chart_,LV_OBJ_FLAG_SCROLLABLE);
    for(uint8_t g=1;g<5;++g) {
      grid_points_[g-1][0]={0,static_cast<lv_coord_t>(chart_h_*g/5)};
      grid_points_[g-1][1]={static_cast<lv_coord_t>(width_),static_cast<lv_coord_t>(chart_h_*g/5)};
      grid_lines_[g-1]=lv_line_create(chart_);
      lv_line_set_points(grid_lines_[g-1],grid_points_[g-1],2);
      lv_obj_set_style_line_color(grid_lines_[g-1],ui::color(theme::TRACK),LV_PART_MAIN);
      lv_obj_set_style_line_width(grid_lines_[g-1],1,LV_PART_MAIN);
      lv_obj_set_style_line_opa(grid_lines_[g-1],LV_OPA_50,LV_PART_MAIN);
    }
    for(uint8_t i=0;i<SENSOR_COUNT;++i) {
      series_[i]=lv_line_create(chart_);
      if(sensors_[i].entity[0]) lv_obj_clear_flag(series_[i],LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(series_[i],LV_OBJ_FLAG_HIDDEN);
      lv_obj_set_style_line_color(series_[i],colors_[i],LV_PART_MAIN);
      lv_obj_set_style_line_width(series_[i],std::max(1,ui::px(2)),LV_PART_MAIN);
      lv_obj_set_style_line_rounded(series_[i],true,LV_PART_MAIN);
      for(uint8_t p=0;p<MAX_POINTS;++p) points_[i][p]={static_cast<lv_coord_t>(p*std::max(1,width_-1)/(MAX_POINTS-1)),static_cast<lv_coord_t>(chart_h_)};
      lv_line_set_points(series_[i],points_[i],MAX_POINTS);
    }
    reset_chart_to_zero();
    for(uint8_t a=0;a<5;++a) axis_labels_[a]=ui::label(parent_,Font::BODY,theme::MUTED);
    const int axis_y=lv_obj_get_y(chart_)+lv_obj_get_height(chart_)+ui::px(1);
    for(uint8_t a=0;a<5;++a) {
      const int label_width=std::max(1,width_/5);
      int label_x=static_cast<int>(a*(width_-1)/4)-label_width/2;
      if(a==0) label_x=0;
      if(a==4) label_x=width_-label_width;
      lv_obj_set_pos(axis_labels_[a],static_cast<lv_coord_t>(label_x),axis_y);
      lv_obj_set_width(axis_labels_[a],label_width);
      lv_label_set_long_mode(axis_labels_[a],LV_LABEL_LONG_CLIP);
      if(a==0) lv_obj_set_style_text_align(axis_labels_[a],LV_TEXT_ALIGN_LEFT,LV_PART_MAIN);
      else if(a==4) lv_obj_set_style_text_align(axis_labels_[a],LV_TEXT_ALIGN_RIGHT,LV_PART_MAIN);
      else lv_obj_set_style_text_align(axis_labels_[a],LV_TEXT_ALIGN_CENTER,LV_PART_MAIN);
    }
    const int period_width=std::max(48,ui::px(64));
    const int value_y=height_-ui::line_height(Font::BODY)-ui::px(2);
    // Three independent labels allow each delta to match its first sensor.
    const int available=std::max(3,width_-period_width-ui::px(6));
    for(uint8_t i=0;i<4;++i) {
      delta_[i]=ui::label(parent_,Font::BODY,theme::INK);
      const int x=available*i/4, right=available*(i+1)/4;
      lv_obj_set_pos(delta_[i],x,value_y);
      lv_obj_set_width(delta_[i],std::max(1,right-x));
      lv_label_set_long_mode(delta_[i],LV_LABEL_LONG_CLIP);
      lv_obj_set_style_text_color(delta_[i],colors_[2*i],LV_PART_MAIN);
    }
    status_=ui::label(parent_,Font::BODY,theme::MUTED);
    lv_obj_set_pos(status_,0,axis_y+ui::line_height(Font::BODY));
    lv_obj_set_width(status_,width_);
    lv_obj_set_pos(period_,std::max(0,width_-period_width),value_y);
    lv_obj_set_width(period_,period_width);
    lv_obj_set_style_text_align(period_,LV_TEXT_ALIGN_RIGHT,LV_PART_MAIN);
    refresh_text(); plugin_->listen(this); request(); on_theme();
  }

  void on_state(JsonObjectConst data) override {
    JsonObjectConst entities=data["entities"];
    for(uint8_t i=0;i<SENSOR_COUNT;++i) {
      if(!sensors_[i].entity[0]) continue;
      JsonObjectConst e=entities[SENSOR_KEYS[i]];
      if(e.isNull()) e=entities[sensors_[i].entity];
      const char *state=e["state"] | "";
      char *end=nullptr; const float v=strtof(state,&end);
      if(state[0]&&end!=state&&std::isfinite(v)&&v>0.0f) { sensors_[i].current=v; sensors_[i].valid=true; }
      else { sensors_[i].current=NAN; sensors_[i].valid=false; }
    }
    if(period_index_==HISTORY_PERIODS) capture_live_sample();
    refresh_text();
  }
  void on_tick(uint32_t epoch) override { if(period_index_<HISTORY_PERIODS&&epoch&&(!last_request_||epoch-last_request_>=300)) request(); }
  void on_tap() override {
    period_index_=static_cast<uint8_t>((period_index_+1)%(HISTORY_PERIODS+1));
    ui::set_text(period_,PERIOD_NAMES[period_index_]);
    if(period_index_==HISTORY_PERIODS) { clear_live(); ui::set_text(status_,plugin_->text("live_waiting")); refresh_axis(); }
    else request();
  }
  void on_theme() override {
    if(title_) ui::set_color(title_,theme::INK);
    if(period_) ui::set_color(period_,theme::MUTED);
    for(uint8_t i=0;i<4;++i) if(delta_[i]) lv_obj_set_style_text_color(delta_[i],colors_[2*i],LV_PART_MAIN);
    if(status_) ui::set_color(status_,theme::MUTED);
    for(auto *label:axis_labels_) if(label) ui::set_color(label,theme::MUTED);
    for(uint8_t i=0;i<SENSOR_COUNT;++i) if(series_[i]) lv_obj_set_style_line_color(series_[i],colors_[i],LV_PART_MAIN);
    for(auto *line:grid_lines_) if(line) lv_obj_set_style_line_color(line,ui::color(theme::TRACK),LV_PART_MAIN);
  }

  void accept_history(uint32_t id,JsonVariantConst result_var) {
    if(!id||id!=request_id_) return;
    JsonObjectConst result_obj=result_var.as<JsonObjectConst>();
    JsonArrayConst result_arr=result_var.as<JsonArrayConst>();
    uint8_t arr_index=0;
    for(uint8_t i=0;i<SENSOR_COUNT;++i) {
      SensorHistory &s=sensors_[i];
      s.count=0;
      for(uint8_t p=0;p<MAX_POINTS;++p) { s.values[p]=0.0f; s.point_valid[p]=false; }
      if(!s.entity[0]) { update_series(i); continue; }
      JsonArrayConst rows;
      if(!result_obj.isNull()) rows=result_obj[s.entity].as<JsonArrayConst>();
      else if(!result_arr.isNull()&&arr_index<result_arr.size()) rows=result_arr[arr_index++].as<JsonArrayConst>();
      const size_t total=rows.size(); size_t row_index=0;
      for(JsonVariantConst row:rows) {
        const char *state=row["s"] | (row["state"] | "");
        char *end=nullptr; const float v=strtof(state,&end);
        if(state[0]&&end!=state&&std::isfinite(v)&&v>0.0f&&total) {
          const uint8_t slot=static_cast<uint8_t>(std::min<size_t>(MAX_POINTS-1,row_index*MAX_POINTS/total));
          s.values[slot]=v; s.point_valid[slot]=true;
          if(s.count<=slot) s.count=slot+1;
        }
        ++row_index;
      }
      if(s.count) {
        s.valid=true;
        if(!std::isfinite(s.current)) {
          for(int p=static_cast<int>(s.count)-1;p>=0;--p) if(s.point_valid[p]) { s.current=s.values[p]; break; }
        }
      }
    }
    fit_chart(); refresh_all_series(); refresh_axis(); refresh_text();
  }
  uint32_t request_id() const { return request_id_; }

 private:
  static const char *default_label(uint8_t i) {
    static const char *const names[]={"T1","T2","T3","T4","T5","T6","T7","T8"};
    return names[i<SENSOR_COUNT?i:0];
  }
  void clear_live() {
    live_count_=0;
    for(uint8_t i=0;i<SENSOR_COUNT;++i) {
      sensors_[i].count=0;
      for(uint8_t p=0;p<MAX_POINTS;++p) { sensors_[i].values[p]=0.0f; sensors_[i].point_valid[p]=false; }
    }
    fit_chart(); refresh_all_series();
  }
  void capture_live_sample() {
    const uint32_t now=tessera::epoch();
    if(!now) return;
    for(uint8_t i=0;i<SENSOR_COUNT;++i) {
      SensorHistory &sensor=sensors_[i];
      if(!sensor.entity[0]) continue;
      for(uint8_t p=1;p<MAX_POINTS;++p) {
        sensor.values[p-1]=sensor.values[p];
        sensor.point_valid[p-1]=sensor.point_valid[p];
      }
      sensor.values[MAX_POINTS-1]=std::isfinite(sensor.current)?sensor.current:0.0f;
      sensor.point_valid[MAX_POINTS-1]=std::isfinite(sensor.current)&&sensor.current>0.0f;
      if(sensor.count<MAX_POINTS) ++sensor.count;
    }
    for(uint8_t p=1;p<MAX_POINTS;++p) live_epochs_[p-1]=live_epochs_[p];
    live_epochs_[MAX_POINTS-1]=now;
    if(live_count_<MAX_POINTS) ++live_count_;
    fit_chart(); refresh_all_series(); refresh_axis();
  }
  void refresh_axis() {
    if(!axis_labels_[0]) return;
    char label[24];
    if(period_index_==HISTORY_PERIODS) {
      if(!live_count_) {
        for(uint8_t a=0;a<5;++a) ui::set_text(axis_labels_[a],"—");
        return;
      }
      const uint8_t first=MAX_POINTS-live_count_;
      for(uint8_t a=0;a<5;++a) {
        const uint8_t idx=static_cast<uint8_t>(first+(live_count_>1?(live_count_-1)*a/4:0));
        time_t stamp=static_cast<time_t>(live_epochs_[idx]); struct tm local_tm; localtime_r(&stamp,&local_tm);
        strftime(label,sizeof(label),"%H:%M:%S",&local_tm); ui::set_text(axis_labels_[a],label);
      }
    } else {
      const time_t end=static_cast<time_t>(tessera::epoch());
      const time_t start=end-static_cast<time_t>(PERIOD_HOURS[period_index_])*3600;
      for(uint8_t a=0;a<5;++a) {
        const time_t stamp=start+(end-start)*a/4; struct tm local_tm; localtime_r(&stamp,&local_tm);
        if(period_index_==2) strftime(label,sizeof(label),"%d.%m",&local_tm);
        else strftime(label,sizeof(label),"%H:%M",&local_tm);
        ui::set_text(axis_labels_[a],label);
      }
    }
  }
  void reset_chart_to_zero() {
    for(uint8_t i=0;i<SENSOR_COUNT;++i) {
      for(uint8_t p=0;p<MAX_POINTS;++p) sensors_[i].point_valid[p]=false;
    }
    fit_chart(); refresh_all_series();
  }
  void request() {
    reset_chart_to_zero(); refresh_axis();
    if(period_index_>=HISTORY_PERIODS) return;
    const char *entities[SENSOR_COUNT]; uint8_t n=0;
    for(uint8_t i=0;i<SENSOR_COUNT;++i) if(sensors_[i].entity[0]) entities[n++]=sensors_[i].entity;
    if(!n) { ui::set_text(status_,plugin_->text("select_sensors")); return; }
    const uint32_t id=plugin_->request_history(entities,n,PERIOD_HOURS[period_index_]);
    if(id) request_id_=id;
    last_request_=tessera::epoch();
    ui::set_text(status_,plugin_->text(id?"loading_history":"history_unavailable"));
  }
  void fit_chart() {
    float low=INFINITY,high=-INFINITY;
    for(const auto &s:sensors_) for(uint8_t p=0;p<MAX_POINTS;++p) if(s.point_valid[p]) {
      low=std::min(low,s.values[p]); high=std::max(high,s.values[p]);
    }
    if(!std::isfinite(low)||!std::isfinite(high)) { chart_min_=0.0f; chart_max_=10.0f; return; }
    if(high-low<0.1f) { low-=1.0f; high+=1.0f; }
    const float margin=std::max(0.5f,(high-low)*0.08f);
    chart_min_=low-margin; chart_max_=high+margin;
  }
  void update_series(uint8_t i) {
    if(i>=SENSOR_COUNT || !series_[i]) return;
    bool has_valid=false;
    for(uint8_t p=0;p<MAX_POINTS;++p) if(sensors_[i].point_valid[p]) { has_valid=true; break; }
    if(has_valid) lv_obj_clear_flag(series_[i],LV_OBJ_FLAG_HIDDEN);
    else { lv_obj_add_flag(series_[i],LV_OBJ_FLAG_HIDDEN); return; }
    const float span=std::max(0.1f,chart_max_-chart_min_);
    for(uint8_t p=0;p<MAX_POINTS;++p) {
      const float value=sensors_[i].point_valid[p]?sensors_[i].values[p]:chart_min_;
      const float normalized=(value-chart_min_)/span;
      const float clamped=std::max(0.0f,std::min(1.0f,normalized));
      points_[i][p].x=static_cast<lv_coord_t>(p*std::max(1,width_-1)/(MAX_POINTS-1));
      points_[i][p].y=static_cast<lv_coord_t>((1.0f-clamped)*std::max(1L,chart_h_-1));
    }
    lv_line_set_points(series_[i],points_[i],MAX_POINTS);
  }
  void refresh_all_series() { for(uint8_t i=0;i<SENSOR_COUNT;++i) update_series(i); }
  void refresh_text() {
    for(uint8_t i=0;i<4;++i) {
      if(!delta_[i]) continue;
      const SensorHistory &a=sensors_[2*i], &b=sensors_[2*i+1];
      char part[64];
      if(!a.entity[0] || !b.entity[0]) part[0]='\0';
      else if(std::isfinite(a.current) && std::isfinite(b.current))
        snprintf(part,sizeof(part),"∆T%uT%u=%.1f°C",unsigned(2*i+1),unsigned(2*i+2),std::fabs(a.current-b.current));
      else snprintf(part,sizeof(part),"∆T%uT%u=—",unsigned(2*i+1),unsigned(2*i+2));
      ui::set_text(delta_[i],part);
    }
    char status[80];
    snprintf(status,sizeof(status),"%u · %s",selected_,plugin_->text("tap_change_period"));
    ui::set_text(status_,status); ui::set_text(period_,PERIOD_NAMES[period_index_]);
  }
  HeatExchangerMonitor *plugin_;
  SensorHistory sensors_[SENSOR_COUNT];
  lv_obj_t *parent_=nullptr,*title_=nullptr,*period_=nullptr,*chart_=nullptr,*status_=nullptr;
  lv_obj_t *delta_[4]={};
  lv_obj_t *series_[SENSOR_COUNT]={};
  lv_obj_t *axis_labels_[5]={};
  lv_obj_t *grid_lines_[4]={};
  lv_point_precise_t points_[SENSOR_COUNT][MAX_POINTS]={};
  lv_point_precise_t grid_points_[4][2]={};
  uint32_t live_epochs_[MAX_POINTS]={};
  uint8_t live_count_=0;
  lv_coord_t chart_y_=0,chart_h_=0;
  float chart_min_=0.0f,chart_max_=10.0f;
  lv_color_t colors_[SENSOR_COUNT]={};
  int width_=0,height_=0; uint8_t selected_=0,period_index_=1;
  uint32_t request_id_=0,last_request_=0;
};

void HeatExchangerMonitor::setup() { add_tile("temperature_history",[this](){ return new HeatExchangerTile(this); }); }
uint32_t HeatExchangerMonitor::request_history(const char *const *entities,uint8_t count,uint8_t hours) {
  const uint32_t now=tessera::epoch(); if(!now||!entities||!count) return 0;
  const time_t start_epoch=static_cast<time_t>(now)-static_cast<time_t>(hours)*3600;
  struct tm utc; gmtime_r(&start_epoch,&utc); char start[32]; strftime(start,sizeof(start),"%Y-%m-%dT%H:%M:%SZ",&utc);
  JsonDocument request; request["ask"]="history/history_during_period";
  JsonObject data=request["data"].to<JsonObject>(); data["start_time"]=start;
  JsonArray ids=data["entity_ids"].to<JsonArray>(); for(uint8_t i=0;i<count;++i) ids.add(entities[i]);
  data["minimal_response"]=true; data["significant_changes_only"]=false; data["no_attributes"]=true;
  return tessera::send(this,request.as<JsonObjectConst>());
}
void HeatExchangerMonitor::on_message(JsonObjectConst message) {
  const uint32_t id=message["re"] | 0u; if(!id||!(message["ok"] | false)) return;
  JsonVariantConst result=message["result"];
  for(HeatExchangerTile *tile:listeners_) if(tile) tile->accept_history(id,result);
}
void HeatExchangerMonitor::listen(HeatExchangerTile *tile) {
  for(auto *entry:listeners_) if(entry==tile) return;
  for(auto &entry:listeners_) if(!entry) { entry=tile; return; }
}
void HeatExchangerMonitor::forget(HeatExchangerTile *tile) { for(auto &entry:listeners_) if(entry==tile) entry=nullptr; }
}  // namespace esphome::heat_exchanger_monitor
