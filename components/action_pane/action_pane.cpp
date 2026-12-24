#include "action_pane.h"
#include "icons.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace esphome::action_pane {

namespace ui = tessera::ui;
using tessera::Font;
using tessera::Tone;

static const char *const TAG = "action_pane";

// How long a key stays lit after a tap. on_tick comes once a second, so it is lit for one to two seconds.
static constexpr uint32_t FLASH_MS = 900;

// The codepoint of an icon by its name ("sofa", "mdi:sofa"), 0 when it is unknown or the screen's font lacks it.
static uint32_t icon_of(const char *name) {
  if (std::strncmp(name, "mdi:", 4) == 0) name += 4;
  uint32_t hash = 2166136261u;
  for (const char *c = name; *c; ++c) hash = (hash ^ static_cast<uint8_t>(*c)) * 16777619u;
  const uint32_t *end = std::end(HASHES), *at = std::lower_bound(std::begin(HASHES), end, hash);
  if (at == end || *at != hash) return 0;
  const uint32_t code = 0xF0000u + CODES[at - std::begin(HASHES)];
  return ui::covers(ui::icon(code), Font::ICON) ? code : 0;
}

// The colour chosen for the keys, one of the screen's own card colours; NONE is the screen's plain key.
static tessera::CardColor color_of(const char *name) {
  using tessera::CardColor;
  static constexpr struct {
    const char *name;
    CardColor color;
  } COLORS[] = {{"blue", CardColor::BLUE}, {"green", CardColor::GREEN}, {"mint", CardColor::MINT},
                {"yellow", CardColor::YELLOW}, {"orange", CardColor::ORANGE}, {"red", CardColor::RED},
                {"pink", CardColor::PINK}, {"purple", CardColor::PURPLE}, {"gray", CardColor::GRAY}};
  for (const auto &c : COLORS)
    if (std::strcmp(c.name, name) == 0) return c.color;
  return CardColor::NONE;
}

// Part `at` (from 0) of a text separated by |, without the spaces around it.
static std::string part_of(const std::string &all, int at) {
  size_t from = 0;
  while (at-- > 0) {
    from = all.find('|', from);
    if (from == std::string::npos) return "";
    ++from;
  }
  std::string part = all.substr(from, all.find('|', from) - from);
  const size_t first = part.find_first_not_of(' ');
  return first == std::string::npos ? "" : part.substr(first, part.find_last_not_of(' ') - first + 1);
}

static bool is(const std::string &entity, const char *domain) { return entity.rfind(domain, 0) == 0; }

static const char *service_of(const std::string &entity) {
  if (is(entity, "script.")) return "script.turn_on";
  if (is(entity, "scene.")) return "scene.turn_on";
  if (is(entity, "automation.")) return "automation.trigger";
  return nullptr;
}

static uint32_t domain_icon(const std::string &entity) {
  return icon_of(is(entity, "scene.") ? "palette" : is(entity, "automation.") ? "robot" : "script-text");
}

void PaneTile::create(const tessera::TileContext &c) {
  width_ = c.width;
  height_ = c.height;
  const char *color = c.options["color"] | "standard";
  bare_ = std::strcmp(color, "none") == 0;
  color_ = color_of(color);
  show_labels_ = c.options["show_labels"] | true;
  const std::string labels[] = {c.options["labels_1"] | "", c.options["labels_2"] | ""};
  for (int slot = 1; slot <= MAX_KEYS; ++slot) {
    char id[12];
    std::snprintf(id, sizeof(id), "action_%d", slot);
    const char *entity = c.options[id] | "";
    if (!*entity) continue;  // an empty slot leaves no gap
    Key &k = keys_[count_++];
    k.slot = slot;
    k.entity = entity;

    std::snprintf(id, sizeof(id), "icon_%d", slot);
    k.codepoint = icon_of(c.options[id] | "auto");
    k.own_icon = k.codepoint != 0;
    if (!k.own_icon) k.codepoint = domain_icon(k.entity);

    const std::string words = part_of(labels[(slot - 1) / 4], (slot - 1) % 4);
    k.own_words = !words.empty();
    if (words != "-") k.words = words;

    k.block = ui::block(c.parent, theme::BUTTON);
    ui::takes_taps(k.block);
    k.icon = ui::label(k.block, Font::ICON, theme::INK);
    lv_obj_set_style_text_align(k.icon, LV_TEXT_ALIGN_CENTER, 0);
    k.label = ui::label(k.block, Font::BODY, theme::INK);
    lv_obj_set_style_text_align(k.label, LV_TEXT_ALIGN_CENTER, 0);
  }
  if (count_ == 0) {
    note_ = ui::text(c.parent, Font::BODY, theme::MUTED);
    lv_obj_set_size(note_, width_, std::min(height_, 3 * ui::line_height(Font::BODY)));
    lv_obj_set_style_text_align(note_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(note_, LV_ALIGN_CENTER, 0, 0);
    ui::set_text(note_, plugin_->text("empty"));
  }
  layout();
  paint();
}

void PaneTile::on_state(JsonObjectConst data) {
  JsonObjectConst entities = data["entities"];
  for (int i = 0; i < count_; ++i) {
    Key &k = keys_[i];
    char id[12];
    std::snprintf(id, sizeof(id), "action_%d", k.slot);
    JsonObjectConst e = entities[id];
    const char *state = e["state"] | "";
    // One that only lacks data (too large, not here yet) can still run; one Home Assistant calls unavailable cannot.
    k.usable = std::strcmp(state, "unavailable") != 0;
    k.running = is(k.entity, "script.") ? std::strcmp(state, "on") == 0
                                        : is(k.entity, "automation.") && (e["attributes"]["current"] | 0) > 0;
    const char *name = e["name"] | "";
    if (!k.own_words && *name) k.words = name;
    if (!k.own_icon) {
      const uint32_t icon = icon_of(e["attributes"]["icon"] | "");
      k.codepoint = icon ? icon : domain_icon(k.entity);
    }
  }
  layout();
  paint();
}

// Equal keys in one or two rows, the whole group in the middle of the tile.
void PaneTile::layout() {
  if (count_ == 0) return;
  // A finger needs 7 mm. A tap between two keys is the nearer one's, so a key's half of the gap counts.
  const int least = ui::mm(7), wide = ui::px(ui::large() ? 8 : 5), tight = std::max(1, ui::px(3));
  auto fit = [&](int room, int gap) { return std::max(1, (room + gap) / least); };
  const int down = std::min(2, fit(height_, wide)), across = fit(width_, tight);

  // One row or two: first what shows the most keys, then at most four in a row, then the largest keys.
  int rows = 1, cols = 1, best = -1;
  for (int r = 1; r <= down && r <= count_; ++r) {
    const int n = std::min(count_, r * across), in_row = (n + r - 1) / r;
    const int gap = fit(width_, wide) >= in_row ? wide : tight;
    const int h = std::min((height_ - (r - 1) * gap) / r, ui::mm(16));
    const int w = std::min((width_ - (in_row - 1) * gap) / in_row, std::max(h * 3 / 2, ui::mm(14)));
    const int score = n * 100000 + (in_row <= KEYS_IN_ROW ? 50000 : 0) + std::min(w, h);
    if (score <= best) continue;
    best = score;
    rows = r;
    cols = in_row;
    shown_ = n;
    gap_ = gap;
    key_w_ = w;  // a few keys stay keys, not bars
    key_h_ = h;
  }
  if (shown_ < count_)
    ESP_LOGW(TAG, "%d of %d buttons fit this tile: make it wider or two rows high", shown_, count_);
  const int top = (height_ - rows * key_h_ - (rows - 1) * gap_) / 2;

  const int line = ui::line_height(Font::BODY), pad = ui::px(3);
  const int big = ui::line_height(Font::ICON), small = ui::line_height(Font::ICON_SMALL);
  const bool room_for_words = key_w_ >= ui::mm(9) && key_h_ >= small + line;

  for (int i = 0; i < count_; ++i) {
    Key &k = keys_[i];
    if (i >= shown_) {
      lv_obj_add_flag(k.block, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    const int row = i / cols, in_row = std::min(cols, shown_ - row * cols);
    const int left = (width_ - in_row * key_w_ - (in_row - 1) * gap_) / 2;
    k.x = left + (i % cols) * (key_w_ + gap_);
    k.y = top + row * (key_h_ + gap_);
    lv_obj_set_pos(k.block, k.x, k.y);
    lv_obj_set_size(k.block, key_w_, key_h_);

    const bool words = show_labels_ && room_for_words && !k.words.empty();
    const bool large = std::min(key_w_, key_h_ - (words ? line : 0)) >= big + (show_labels_ ? 2 : 1) * pad;
    const int ih = large ? big : small;
    const int y = (key_h_ - ih - (words ? line : 0)) / 2;
    ui::set_font(k.icon, large ? Font::ICON : Font::ICON_SMALL);
    const int iw = std::min(key_w_, ih + 2 * pad);
    lv_obj_set_size(k.icon, iw, ih);
    lv_obj_set_pos(k.icon, (key_w_ - iw) / 2, y);
    // Without labels the icon grows with its key. No font of the plugin API is larger than ICON, so LVGL scales it.
    const int most = std::min(key_w_, key_h_) * 3 / 4;
    int scale = LV_SCALE_NONE;
    if (!show_labels_ && ui::large() && most > ih) scale = std::min(LV_SCALE_NONE * most / ih, LV_SCALE_NONE * 2);
    if (lv_obj_get_style_transform_scale_x(k.icon, LV_PART_MAIN) != scale) {
      lv_obj_set_style_transform_pivot_x(k.icon, lv_pct(50), 0);
      lv_obj_set_style_transform_pivot_y(k.icon, lv_pct(50), 0);
      lv_obj_set_style_transform_scale(k.icon, scale, 0);
    }
    if (words) {
      lv_obj_set_width(k.label, key_w_ - 2 * pad);
      lv_obj_set_pos(k.label, pad, y + ih);
      lv_obj_remove_flag(k.label, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(k.label, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

void PaneTile::paint() {
  for (int i = 0; i < shown_; ++i) {
    Key &k = keys_[i];
    const bool failed = k.flash == Flash::FAILED;
    const bool lit = !failed && (k.running || k.flash == Flash::SENT);
    if (lit || color_ == tessera::CardColor::NONE)
      ui::set_fill(k.block, lit ? Tone::ACCENT : Tone::NORMAL, theme::BUTTON);
    else if (const lv_color_t fill = ui::card_color(color_);
             !lv_color_eq(lv_obj_get_style_bg_color(k.block, LV_PART_MAIN), fill))
      lv_obj_set_style_bg_color(k.block, fill, 0);
    const lv_opa_t cover = bare_ && !lit ? LV_OPA_TRANSP : LV_OPA_COVER;
    if (lv_obj_get_style_bg_opa(k.block, LV_PART_MAIN) != cover) lv_obj_set_style_bg_opa(k.block, cover, 0);
    const theme::Role ink = lit ? theme::ON_ACCENT : k.usable ? theme::INK : theme::MUTED;
    ui::set_text(k.icon, ui::icon(k.codepoint));
    ui::set_text(k.label, k.words);
    ui::set_tone(k.icon, failed ? Tone::ALERT : Tone::NORMAL, ink);
    ui::set_tone(k.label, failed ? Tone::ALERT : Tone::NORMAL, ink);
  }
}

void PaneTile::on_tick(uint32_t epoch) {
  (void) epoch;
  const uint32_t now = millis();
  for (int i = 0; i < count_; ++i)
    if (keys_[i].flash != Flash::NONE && now - keys_[i].flash_at >= FLASH_MS) keys_[i].flash = Flash::NONE;
  paint();
}

void PaneTile::on_theme() {
  if (note_) ui::set_color(note_, theme::MUTED);
  paint();
}

int PaneTile::key_at(int x, int y) const {
  const int half = (gap_ + 1) / 2;  // a tap between two keys is the nearer one's
  for (int i = 0; i < shown_; ++i) {
    const Key &k = keys_[i];
    if (x >= k.x - half && x < k.x + key_w_ + half && y >= k.y - half && y < k.y + key_h_ + half) return i;
  }
  return -1;
}

void PaneTile::on_tap() {
  const tessera::Point p = tessera::tap_point();
  if (p.x < 0 || p.y < 0) return;
  const int i = key_at(p.x, p.y);
  if (i < 0 || !keys_[i].usable) return;
  Key &k = keys_[i];
  const char *service = service_of(k.entity);
  const bool sent = service && tessera::action(service, k.entity);
  if (!sent) ESP_LOGW(TAG, "%s was not run", k.entity.c_str());
  k.flash = sent ? Flash::SENT : Flash::FAILED;
  k.flash_at = millis();
  paint();
}

void ActionPane::setup() {
  // The id is the tile's id in the manifest; the core makes a PaneTile for every card that shows one.
  add_tile("pane", [this]() { return new PaneTile(this); });
}

}  // namespace esphome::action_pane
