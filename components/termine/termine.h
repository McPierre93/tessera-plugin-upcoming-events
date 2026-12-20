#pragma once
#include "esphome/core/component.h"
#include "esphome/components/number/number.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/smart_display/plugin_api.h"
#include <cmath>
#include <vector>

namespace esphome::termine {

class AgendaTile;

// The plugin: the tile "agenda" and the three settings rows. It hands each tile the answer to its own question.
class Termine : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  bool settings(tessera::SettingsPage &page) override;
  void on_message(JsonObjectConst message) override;

  void set_days_ahead(number::Number *n) { days_ahead_ = n; }
  void set_show_location(switch_::Switch *s) { show_location_ = s; }
  void set_show_end(switch_::Switch *s) { show_end_ = s; }

  // The settings, with their defaults while an entity is missing or has no value yet.
  int days_ahead() const {
    if (!days_ahead_ || std::isnan(days_ahead_->state)) return 14;
    const int days = static_cast<int>(days_ahead_->state);
    return days < 1 ? 1 : days > 60 ? 60 : days;
  }
  bool show_location() const { return !show_location_ || show_location_->state; }
  bool show_end() const { return !show_end_ || show_end_->state; }

  // The tiles on the glass, so an answer reaches the one that asked.
  void join(AgendaTile *tile);
  void leave(AgendaTile *tile);

 protected:
  number::Number *days_ahead_{};
  switch_::Switch *show_location_{}, *show_end_{};
  std::vector<AgendaTile *> tiles_;  // a few pointers, kept as long as the plugin
};

}  // namespace esphome::termine
