#pragma once
#include "esphome/core/component.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/smart_display/plugin_api.h"
#include <vector>

namespace esphome::upcoming_events {

class AgendaTile;

// The plugin: the tile "agenda" and three settings rows. It hands each tile the answer to its own question.
class UpcomingEvents : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  bool settings(tessera::SettingsPage &page) override;
  void on_message(JsonObjectConst message) override;

  void set_show_location(switch_::Switch *s) { show_location_ = s; }
  void set_show_end(switch_::Switch *s) { show_end_ = s; }
  void set_show_map(switch_::Switch *s) { show_map_ = s; }
  // The settings, on while a switch is missing.
  bool show_location() const { return !show_location_ || show_location_->state; }
  bool show_end() const { return !show_end_ || show_end_->state; }
  bool show_map() const { return !show_map_ || show_map_->state; }

  // The tiles on the glass, so an answer reaches the one that asked.
  void join(AgendaTile *tile);
  void leave(AgendaTile *tile);

 protected:
  switch_::Switch *show_location_{}, *show_end_{}, *show_map_{};
  std::vector<AgendaTile *> tiles_;  // a few pointers, kept as long as the plugin
};

}  // namespace esphome::upcoming_events
