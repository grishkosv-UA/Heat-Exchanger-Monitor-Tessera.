#pragma once
#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"

namespace esphome::heat_exchanger_monitor {

class HeatExchangerMonitor : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  void on_message(JsonObjectConst message) override;

  uint32_t request_history(const char *const *entities, uint8_t count, uint8_t hours);
  void listen(class HeatExchangerTile *tile);
  void forget(class HeatExchangerTile *tile);

 private:
  class HeatExchangerTile *listeners_[8] = {};
};

}  // namespace esphome::heat_exchanger_monitor
