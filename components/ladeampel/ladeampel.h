#pragma once

#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace esphome::ladeampel {

using tessera::Font;
using tessera::Tone;
namespace ui = tessera::ui;

class LadeampelTile : public tessera::Tile {
 public:
  void create(const tessera::TileContext &ctx) override {
    lv_obj_t *root = ctx.parent;

    // Linke Spalte: Ampel-Gehäuse mit 3 Punkten (ohne LVGL-Flex, explizit positioniert)
    const int pad = ui::px(5);
    const int gap = ui::px(4);
    const int max_dot = (ctx.height - 2 * pad - 2 * gap) / 3;
    const int dot_size = std::max(ui::px(6), std::min(ui::mm(4), max_dot));
    const int housing_w = dot_size + 2 * pad;
    const int housing_h = 3 * dot_size + 2 * gap + 2 * pad;
    const int housing_y = std::max(0, (ctx.height - housing_h) / 2);

    housing_ = ui::block(root, theme::TRACK);
    lv_obj_set_pos(housing_, 0, housing_y);
    lv_obj_set_size(housing_, housing_w, housing_h);
    lv_obj_set_style_radius(housing_, housing_w / 2, 0);
    lv_obj_set_style_pad_all(housing_, 0, 0);

    dot_red_ = make_dot_(housing_, pad, pad, dot_size);
    dot_yellow_ = make_dot_(housing_, pad, pad + dot_size + gap, dot_size);
    dot_green_ = make_dot_(housing_, pad, pad + 2 * (dot_size + gap), dot_size);

    // Rechte Spalte: Titel + kWh-Werte
    const int col_gap = ui::mm(3);
    const int info_x = housing_w + col_gap;
    const int info_w = std::max(1, ctx.width - info_x);
    const int title_h = ui::line_height(Font::TITLE);
    const int body_line = ui::line_height(Font::BODY);
    const int row_gap = ui::px(4);
    const int body_h = std::max(body_line, std::min(body_line * 2, ctx.height - title_h - row_gap));
    const int total_text_h = title_h + row_gap + body_h;
    const int text_y = std::max(0, (ctx.height - total_text_h) / 2);

    title_ = ui::label(root, Font::TITLE, theme::INK);
    lv_obj_set_pos(title_, info_x, text_y);
    lv_obj_set_width(title_, info_w);
    ui::set_text(title_, "Ladeampel");

    details_ = ui::text(root, Font::BODY, theme::INK);
    lv_obj_set_pos(details_, info_x, text_y + title_h + row_gap);
    lv_obj_set_size(details_, info_w, body_h);
    lv_obj_set_style_opa(details_, LV_OPA_70, 0);
    ui::set_text(details_, "Warte auf Daten...");

    apply_dots_();
  }

  void on_state(JsonObjectConst data) override {
    JsonObjectConst entities = data["entities"].as<JsonObjectConst>();
    if (entities.isNull()) return;

    const char *state = entities["ampel"]["state"] | "grau";

    const float pv = std::max(read_float_(entities["pv_rest"]["state"] | ""), 0.0f);
    const float haus = read_float_(entities["haus_rest"]["state"] | "") +
                       read_float_(entities["speicher_bedarf"]["state"] | "");
    const float auto_kwh = read_float_(entities["auto_bedarf"]["state"] | "");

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

  static lv_obj_t *make_dot_(lv_obj_t *parent, int x, int y, int size) {
    lv_obj_t *dot = ui::block(parent, theme::TRACK);
    lv_obj_set_pos(dot, x, y);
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

class LadeampelPlugin : public esphome::Component, public tessera::Plugin {
 public:
  void setup() override {
    add_tile("status", []() { return new LadeampelTile(); });
  }
};

}  // namespace esphome::ladeampel
