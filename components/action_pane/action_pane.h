#pragma once
#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"
#include <string>

namespace esphome::action_pane {

// The plugin: an ESPHome component and a tessera::Plugin. It registers its tile type in setup().
class ActionPane : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
};

// The tile: a key for each action a person chose, together in the middle. A tap runs the script, scene or automation.
class PaneTile : public tessera::Tile {
 public:
  static constexpr int MAX_KEYS = 8, KEYS_IN_ROW = 4;

  explicit PaneTile(const tessera::Plugin *plugin) : plugin_(plugin) {}
  void create(const tessera::TileContext &c) override;
  void on_state(JsonObjectConst data) override;
  void on_tick(uint32_t epoch) override;
  void on_theme() override;
  void on_tap() override;

 private:
  enum class Flash : uint8_t { NONE, SENT, FAILED };
  struct Key {
    int slot = 0;             // 1 to 8, the button's number in the inspector
    std::string entity;
    std::string words;        // what stands on the key, "" for the icon alone
    bool own_words = false;   // typed by the person: Home Assistant's name does not replace it
    bool own_icon = false;    // chosen by the person
    uint32_t codepoint = 0;
    bool usable = false;      // Home Assistant has it
    bool running = false;
    Flash flash = Flash::NONE;
    uint32_t flash_at = 0;
    lv_obj_t *block{}, *icon{}, *label{};
    int x = 0, y = 0;
  };

  void layout();
  void paint();
  int key_at(int x, int y) const;

  const tessera::Plugin *plugin_;
  int width_ = 0, height_ = 0;
  bool show_labels_ = true;
  bool bare_ = false;         // keys without a background
  tessera::CardColor color_ = tessera::CardColor::NONE;
  int count_ = 0;             // keys a person filled in
  int shown_ = 0;             // keys that fit the tile
  int key_w_ = 0, key_h_ = 0, gap_ = 0;
  Key keys_[MAX_KEYS];
  lv_obj_t *note_{};
};

}  // namespace esphome::action_pane
