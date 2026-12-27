#pragma once

#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ladeampel {

using namespace tessera;

class LadeampelTile : public Tile {
 public:
  void create(const TileContext &ctx) override {
    lv_obj_t *root = ctx.parent;
    lv_obj_set_flex_flow(root, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(root, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(root, ui::mm(3), 0);

    // Linke Spalte: Ampel-Gehäuse mit 3 Punkten
    housing_ = ui::block(root, theme::TRACK);
    lv_obj_set_size(housing_, ui::mm(8), LV_SIZE_CONTENT);
    lv_obj_set_style_radius(housing_, ui::mm(4), 0);
    lv_obj_set_style_pad_all(housing_, ui::px(6), 0);
    lv_obj_set_style_pad_row(housing_, ui::px(5), 0);
    lv_obj_set_flex_flow(housing_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(housing_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    int dot_size = ui::mm(4);
    dot_red_ = make_dot_(housing_, dot_size);
    dot_yellow_ = make_dot_(housing_, dot_size);
    dot_green_ = make_dot_(housing_, dot_size);

    // Rechte Spalte: Titel + kWh-Werte
    lv_obj_t *info = lv_obj_create(root);
    lv_obj_remove_style_all(info);
    lv_obj_set_flex_grow(info, 1);
    lv_obj_set_height(info, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(info, ui::px(4), 0);

    title_ = ui::label(info, Font::TITLE, theme::INK);
    lv_obj_set_width(title_, LV_PCT(100));
    ui::set_text(title_, "Ladeampel");

    details_ = ui::text(info, Font::BODY, theme::INK);
    lv_obj_set_size(details_, LV_PCT(100), ui::line_height(Font::BODY) * 2);
    lv_obj_set_style_opa(details_, LV_OPA_70, 0);
    ui::set_text(details_, "Warte auf Daten...");

    apply_dots_();
  }

  void on_state(JsonObjectConst data) override {
    JsonObjectConst entities = data["entities"].as<JsonObjectConst>();
    if (entities.isNull()) return;

    const char *state = entities["ampel"]["state"] | "grau";

    float pv = std::max(read_float_(entities["pv_rest"]["state"]), 0.0f);
    float haus = read_float_(entities["haus_rest"]["state"]) +
                 read_float_(entities["speicher_bedarf"]["state"]);
    float auto_kwh = read_float_(entities["auto_bedarf"]["state"]);

    if (strcmp(state, "rot") == 0) {
      light_ = Light::RED;
      ui::set_text(title_, "Ladeampel · Rot");
    } else if (strcmp(state, "gelb") == 0) {
      light_ = Light::YELLOW;
      ui::set_text(title_, "Ladeampel · Gelb");
    } else if (strcmp(state, "grün") == 0 || strcmp(state, "gruen") == 0) {
      light_ = Light::GREEN;
      ui::set_text(title_, "Ladeampel · Grün");
    } else {
      light_ = Light::OFF;
      ui::set_text(title_, "Ladeampel · Aus");
    }

    apply_dots_();

    char detail_buf[96];
    snprintf(detail_buf, sizeof(detail_buf),
             "PV: %.1f kWh · Haus: %.1f kWh · Auto: %.1f kWh",
             pv, haus, auto_kwh);
    ui::set_text(details_, detail_buf);
  }

  void on_theme() override {
    if (housing_) lv_obj_set_style_bg_color(housing_, ui::color(theme::TRACK), 0);
    if (title_) ui::set_color(title_, theme::INK);
    if (details_) ui::set_color(details_, theme::INK);
    apply_dots_();
  }

 private:
  enum class Light : uint8_t { OFF, RED, YELLOW, GREEN };

  lv_obj_t *housing_{nullptr};
  lv_obj_t *dot_red_{nullptr};
  lv_obj_t *dot_yellow_{nullptr};
  lv_obj_t *dot_green_{nullptr};
  lv_obj_t *title_{nullptr};
  lv_obj_t *details_{nullptr};
  Light light_{Light::OFF};

  static lv_obj_t *make_dot_(lv_obj_t *parent, int size) {
    lv_obj_t *dot = ui::block(parent, theme::TRACK);
    lv_obj_set_size(dot, size, size);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    return dot;
  }

  void apply_dots_() {
    set_dot_(dot_red_, light_ == Light::RED, Tone::ALERT);
    set_dot_(dot_yellow_, light_ == Light::YELLOW, Tone::BUSY);
    set_dot_(dot_green_, light_ == Light::GREEN, Tone::GOOD);
  }

  static void set_dot_(lv_obj_t *dot, bool active, Tone tone) {
    if (!dot) return;
    if (active) {
      ui::set_fill(dot, tone, theme::INK);
      lv_obj_set_style_opa(dot, LV_OPA_COVER, 0);
    } else {
      ui::set_fill(dot, Tone::NORMAL, theme::INK);
      lv_obj_set_style_opa(dot, LV_OPA_20, 0);
    }
  }

  static float read_float_(const char *s) {
    if (!s || !*s) return 0.0f;
    return strtof(s, nullptr);
  }
};

class LadeampelPlugin : public Plugin, public esphome::Component {
 public:
  void setup() override {
    add_tile("status", []() { return new LadeampelTile(); });
  }
};

}  // namespace ladeampel
