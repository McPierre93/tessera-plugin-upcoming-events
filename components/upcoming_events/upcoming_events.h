#pragma once
#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"
#include <vector>

namespace esphome::upcoming_events {

class AgendaTile;

// The plugin: the tile "agenda". It hands each tile the answer to its own question.
class UpcomingEvents : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  void on_message(JsonObjectConst message) override;

  // The tiles on the glass, so an answer reaches the one that asked.
  void join(AgendaTile *tile);
  void leave(AgendaTile *tile);

 protected:
  std::vector<AgendaTile *> tiles_;  // a few pointers, kept as long as the plugin
};

}  // namespace esphome::upcoming_events
