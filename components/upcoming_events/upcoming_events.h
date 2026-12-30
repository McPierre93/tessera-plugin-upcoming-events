#pragma once
#include "esphome/core/component.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text/text.h"
#include "esphome/components/smart_display/plugin_api.h"
#include <vector>

namespace esphome::upcoming_events {

class AgendaTile;

// The plugin: the tile "agenda" and its settings rows. It hands each tile the answer to its own question.
class UpcomingEvents : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  bool settings(tessera::SettingsPage &page) override;
  void on_message(JsonObjectConst message) override;

  void set_show_location(switch_::Switch *s) { show_location_ = s; }
  void set_show_end(switch_::Switch *s) { show_end_ = s; }
  void set_show_map(switch_::Switch *s) { show_map_ = s; }
  void set_show_weather(switch_::Switch *s) { show_weather_ = s; }
  void set_show_names(switch_::Switch *s) { show_names_ = s; }
  void set_show_all_day(switch_::Switch *s) { show_all_day_ = s; }
  void set_show_signs(switch_::Switch *s) { show_signs_ = s; }
  void set_next_large(switch_::Switch *s) { next_large_ = s; }
  void set_own_words(text::Text *t) { own_words_ = t; }
  // The settings, on while a switch is missing.
  bool show_location() const { return !show_location_ || show_location_->state; }
  bool show_end() const { return !show_end_ || show_end_->state; }
  bool show_map() const { return !show_map_ || show_map_->state; }
  bool show_weather() const { return !show_weather_ || show_weather_->state; }
  bool show_names() const { return !show_names_ || show_names_->state; }
  bool show_all_day() const { return !show_all_day_ || show_all_day_->state; }

  bool show_signs() const { return !show_signs_ || show_signs_->state; }
  bool next_large() const { return next_large_ && next_large_->state; }  // off while it is missing
  std::string own_words() const { return own_words_ ? own_words_->state : std::string(); }

  // The tiles on the glass, so an answer reaches the one that asked.
  void join(AgendaTile *tile);
  void leave(AgendaTile *tile);

 protected:
  switch_::Switch *show_location_{}, *show_end_{}, *show_map_{}, *show_weather_{}, *show_names_{}, *show_all_day_{};
  switch_::Switch *show_signs_{}, *next_large_{};
  text::Text *own_words_{};
  std::vector<AgendaTile *> tiles_;  // a few pointers, kept as long as the plugin
};

}  // namespace esphome::upcoming_events
