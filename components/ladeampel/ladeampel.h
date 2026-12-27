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

    // Optionen kopieren (ctx.options ist nur während create() gültig)
    const char *tile_name = (ctx.name && *ctx.name) ? ctx.name : "Ladeampel";
    copy_str_(title_text_, sizeof(title_text_), tile_name, "Ladeampel");
    copy_str_(label_pv_text_, sizeof(label_pv_text_), ctx.options["label_pv"] | "", "PV-Prognose");
    copy_str_(label_haus_text_, sizeof(label_haus_text_), ctx.options["label_haus"] | "", "Hausverbrauch");
    copy_str_(label_auto_text_, sizeof(label_auto_text_), ctx.options["label_auto"] | "", "Autobedarf");

    // ---- Linke Spalte: größere, moderne Ampel mit Glow-Ring ----
    const int dot_size = std::max(ui::px(10), std::min(ui::mm(8), (ctx.height * 3) / 13));
    const int halo_extra = std::max(ui::px(4), dot_size / 3);
    const int halo_size = dot_size + halo_extra;
    const int gap = std::max(ui::px(4), halo_extra);
    const int housing_pad = std::max(ui::px(5), halo_extra / 2 + ui::px(3));
    const int housing_w = dot_size + 2 * housing_pad;
    const int housing_h = std::min(ctx.height, 3 * dot_size + 2 * gap + 2 * housing_pad);
    const int housing_y = std::max(0, (ctx.height - housing_h) / 2);

    housing_ = ui::block(root, theme::TRACK);
    lv_obj_set_pos(housing_, 0, housing_y);
    lv_obj_set_size(housing_, housing_w, housing_h);
    lv_obj_set_style_radius(housing_, housing_w / 2, 0);
    lv_obj_set_style_pad_all(housing_, 0, 0);
    lv_obj_set_style_border_width(housing_, 1, 0);
    lv_obj_set_style_border_color(housing_, ui::color(theme::LINE), 0);

    const int inner_h = 3 * dot_size + 2 * gap;
    const int first_y = std::max(0, (housing_h - inner_h) / 2);
    const int dot_x = (housing_w - dot_size) / 2;

    make_lamp_(housing_, dot_x, first_y, dot_size, halo_size, halo_red_, dot_red_);
    make_lamp_(housing_, dot_x, first_y + dot_size + gap, dot_size, halo_size, halo_yellow_, dot_yellow_);
    make_lamp_(housing_, dot_x, first_y + 2 * (dot_size + gap), dot_size, halo_size, halo_green_, dot_green_);

    // ---- Rechte Spalte: Header (Titel + Status-Pill) + Trennlinie + 3 Wertezeilen ----
    const int col_gap = ui::mm(3);
    const int info_x = housing_w + col_gap;
    const int info_w = std::max(1, ctx.width - info_x);

    const int title_h = ui::line_height(Font::TITLE);
    const int body_h = ui::line_height(Font::BODY);

    // Status-Badge rechts im Header
    const int badge_pad_x = ui::px(8);
    const int status_text_w = std::max(ui::text_width("Grün", Font::BODY), ui::text_width("Gelb", Font::BODY));
    const int badge_w = std::min(info_w / 2, status_text_w + 2 * badge_pad_x);
    const int badge_h = std::min(title_h, body_h + ui::px(4));

    // Vertikale Aufteilung berechnen
    const int min_content_h = title_h + 3 * body_h;
    const int extra_h = std::max(0, ctx.height - min_content_h);
    const bool show_divider = extra_h >= ui::px(12);
    const int header_gap = show_divider ? std::min(ui::px(10), extra_h / 3) : std::min(ui::px(4), extra_h / 4);
    const int row_gap = std::min(ui::px(6), std::max(0, (extra_h - header_gap) / 3));
    const int total_h = title_h + header_gap + 3 * body_h + 2 * row_gap;
    const int top_y = std::max(0, (ctx.height - total_h) / 2);

    // Titel links
    const int title_w = std::max(1, info_w - badge_w - ui::px(6));
    title_ = ui::label(root, Font::TITLE, theme::INK);
    lv_obj_set_pos(title_, info_x, top_y);
    lv_obj_set_width(title_, title_w);
    ui::set_text(title_, title_text_);

    // Status-Pill rechts
    badge_ = ui::block(root, theme::TRACK);
    lv_obj_set_pos(badge_, info_x + info_w - badge_w, top_y + std::max(0, (title_h - badge_h) / 2));
    lv_obj_set_size(badge_, badge_w, badge_h);
    lv_obj_set_style_radius(badge_, badge_h / 2, 0);
    lv_obj_set_style_pad_all(badge_, 0, 0);

    status_label_ = ui::label(badge_, Font::BODY, theme::MUTED);
    lv_obj_center(status_label_);
    ui::set_text(status_label_, "Aus");

    // Dezente Trennlinie unter dem Header
    if (show_divider) {
      divider_ = ui::block(root, theme::LINE);
      lv_obj_set_pos(divider_, info_x, top_y + title_h + header_gap / 2);
      lv_obj_set_size(divider_, info_w, 1);
      lv_obj_set_style_radius(divider_, 0, 0);
      lv_obj_set_style_opa(divider_, LV_OPA_60, 0);
    }

    // 3 untereinander stehende Zeilen: Label links, Wert rechtsbündig
    const int rows_y = top_y + title_h + header_gap;
    const int val_w = std::min(info_w / 2, ui::text_width("999.9 kWh", Font::BODY) + ui::px(4));
    const int lbl_w = std::max(1, info_w - val_w - ui::px(6));

    make_row_(root, info_x, rows_y, lbl_w, val_w, label_pv_text_, row_pv_lbl_, row_pv_val_);
    make_row_(root, info_x, rows_y + body_h + row_gap, lbl_w, val_w, label_haus_text_, row_haus_lbl_, row_haus_val_);
    make_row_(root, info_x, rows_y + 2 * (body_h + row_gap), lbl_w, val_w, label_auto_text_, row_auto_lbl_,
              row_auto_val_);

    apply_visuals_();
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
    } else if (strcmp(state, "gelb") == 0) {
      light_ = Light::YELLOW;
    } else if (strcmp(state, "grün") == 0 || strcmp(state, "gruen") == 0) {
      light_ = Light::GREEN;
    } else {
      light_ = Light::OFF;
    }

    apply_visuals_();

    set_kwh_(row_pv_val_, pv);
    set_kwh_(row_haus_val_, haus);
    set_kwh_(row_auto_val_, auto_kwh);
  }

  void on_theme() override {
    if (housing_) {
      lv_obj_set_style_bg_color(housing_, ui::color(theme::TRACK), 0);
      lv_obj_set_style_border_color(housing_, ui::color(theme::LINE), 0);
    }
    if (divider_) lv_obj_set_style_bg_color(divider_, ui::color(theme::LINE), 0);
    if (title_) ui::set_color(title_, theme::INK);
    if (row_pv_lbl_) ui::set_color(row_pv_lbl_, theme::MUTED);
    if (row_haus_lbl_) ui::set_color(row_haus_lbl_, theme::MUTED);
    if (row_auto_lbl_) ui::set_color(row_auto_lbl_, theme::MUTED);
    if (row_pv_val_) ui::set_color(row_pv_val_, theme::INK);
    if (row_haus_val_) ui::set_color(row_haus_val_, theme::INK);
    if (row_auto_val_) ui::set_color(row_auto_val_, theme::INK);
    apply_visuals_();
  }

 private:
  enum class Light : uint8_t { OFF, RED, YELLOW, GREEN };

  lv_obj_t *housing_{nullptr};
  lv_obj_t *halo_red_{nullptr};
  lv_obj_t *halo_yellow_{nullptr};
  lv_obj_t *halo_green_{nullptr};
  lv_obj_t *dot_red_{nullptr};
  lv_obj_t *dot_yellow_{nullptr};
  lv_obj_t *dot_green_{nullptr};

  lv_obj_t *title_{nullptr};
  lv_obj_t *badge_{nullptr};
  lv_obj_t *status_label_{nullptr};
  lv_obj_t *divider_{nullptr};

  lv_obj_t *row_pv_lbl_{nullptr};
  lv_obj_t *row_pv_val_{nullptr};
  lv_obj_t *row_haus_lbl_{nullptr};
  lv_obj_t *row_haus_val_{nullptr};
  lv_obj_t *row_auto_lbl_{nullptr};
  lv_obj_t *row_auto_val_{nullptr};

  char title_text_[32]{};
  char label_pv_text_[32]{};
  char label_haus_text_[32]{};
  char label_auto_text_[32]{};
  Light light_{Light::OFF};

  static void copy_str_(char *dst, size_t size, const char *src, const char *fallback) {
    const char *use = (src && *src) ? src : fallback;
    snprintf(dst, size, "%s", use);
  }

  static void make_lamp_(lv_obj_t *parent, int x, int y, int dot_size, int halo_size, lv_obj_t *&halo,
                         lv_obj_t *&dot) {
    const int offset = (halo_size - dot_size) / 2;
    halo = ui::block(parent, theme::TRACK);
    lv_obj_set_pos(halo, x - offset, y - offset);
    lv_obj_set_size(halo, halo_size, halo_size);
    lv_obj_set_style_radius(halo, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_opa(halo, LV_OPA_TRANSP, 0);

    dot = ui::block(parent, theme::TRACK);
    lv_obj_set_pos(dot, x, y);
    lv_obj_set_size(dot, dot_size, dot_size);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
  }

  static void make_row_(lv_obj_t *parent, int x, int y, int lbl_w, int val_w, const char *label_text, lv_obj_t *&lbl,
                        lv_obj_t *&val) {
    lbl = ui::label(parent, Font::BODY, theme::MUTED);
    lv_obj_set_pos(lbl, x, y);
    lv_obj_set_width(lbl, lbl_w);
    ui::set_text(lbl, label_text);

    val = ui::label(parent, Font::BODY, theme::INK);
    lv_obj_set_pos(val, x + lbl_w + ui::px(6), y);
    lv_obj_set_width(val, val_w);
    lv_obj_set_style_text_align(val, LV_TEXT_ALIGN_RIGHT, 0);
    ui::set_text(val, "–");
  }

  void apply_visuals_() {
    set_lamp_(halo_red_, dot_red_, light_ == Light::RED, Tone::ALERT);
    set_lamp_(halo_yellow_, dot_yellow_, light_ == Light::YELLOW, Tone::BUSY);
    set_lamp_(halo_green_, dot_green_, light_ == Light::GREEN, Tone::GOOD);

    Tone badge_tone = Tone::NORMAL;
    const char *status_text = "Aus";
    if (light_ == Light::RED) {
      badge_tone = Tone::ALERT;
      status_text = "Rot";
    } else if (light_ == Light::YELLOW) {
      badge_tone = Tone::BUSY;
      status_text = "Gelb";
    } else if (light_ == Light::GREEN) {
      badge_tone = Tone::GOOD;
      status_text = "Grün";
    }

    if (badge_) {
      if (light_ == Light::OFF) {
        lv_obj_set_style_bg_color(badge_, ui::color(theme::TRACK), 0);
        lv_obj_set_style_bg_opa(badge_, LV_OPA_COVER, 0);
      } else {
        lv_obj_set_style_bg_color(badge_, ui::tone_color(badge_tone, theme::TRACK), 0);
        lv_obj_set_style_bg_opa(badge_, LV_OPA_20, 0);
      }
    }
    if (status_label_) {
      ui::set_tone(status_label_, badge_tone, theme::MUTED);
      ui::set_text(status_label_, status_text);
      lv_obj_center(status_label_);
    }
  }

  static void set_lamp_(lv_obj_t *halo, lv_obj_t *dot, bool active, Tone tone) {
    if (halo) {
      if (active) {
        ui::set_fill(halo, tone, theme::INK);
        lv_obj_set_style_opa(halo, LV_OPA_30, 0);
      } else {
        lv_obj_set_style_opa(halo, LV_OPA_TRANSP, 0);
      }
    }
    if (dot) {
      if (active) {
        ui::set_fill(dot, tone, theme::INK);
        lv_obj_set_style_opa(dot, LV_OPA_COVER, 0);
      } else {
        ui::set_fill(dot, Tone::NORMAL, theme::INK);
        lv_obj_set_style_opa(dot, LV_OPA_20, 0);
      }
    }
  }

  static void set_kwh_(lv_obj_t *label, float val) {
    if (!label) return;
    char buf[24];
    snprintf(buf, sizeof(buf), "%.1f kWh", val);
    ui::set_text(label, buf);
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
