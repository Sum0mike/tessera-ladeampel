# Changelog

## 0.3.2 - 2026-12-27
- Verbesserte Text- und Icon-Skalierung über alle Kachelgrößen (`BODY` → `BODY_LARGE` → `TITLE` / `HEADLINE`).
- In den kleinsten Kachelformaten (`1x1`, `1x2`, schmales `2x1`) werden jetzt direkt Symbol + Wert mit Einheit (`kWh`) neben der Ampel angezeigt.
- Englisches Store-Banner (`EV charging light`) und aktualisierte `translations/en.json`.

## 0.3.1 - 2026-12-27
- Verbesserte Auswertung für Huawei SCharger und andere Wallboxen (`Bereit`, `Lädt`, `No Car Connected`, `PV Power Waiting`, `PV Power Charging`, `Charging`).
- Offizielles Tessera-Style Vorschaubild (`store.png`) mit Logo und englischer Beschreibung.

## 0.3.0 - 2026-12-27
- Vollständig skalierbares Design für alle Kachelgrößen von `1x1` bis `4x4` (inkl. dynamischer Schrift- und Icon-Größen).
- Die Ampel nutzt jetzt immer die volle Kachelhöhe (`ctx.height`) mit sanftem Leuchtring (Glow).
- Ausgeschriebenen Status-Text entfernt; stattdessen zwei moderne Icon-Indikatoren für **Stecker gesteckt** (`power-plug`) und **Ladevorgang aktiv** (`flash`) über eigene Home-Assistant-Entitäten.
- Moderneres Zeilen-Design mit abgerundeten Karten-Streifen und passenden Icons (PV, Haus/Speicher, E-Auto).

## 0.2.0 - 2026-12-27
- Moderneres Design: größere Ampel mit Leuchtring (Glow), Status-Badge und Trennlinie.
- PV-Prognose, Hausverbrauch und Autobedarf werden untereinander als übersichtliche Zeilen mit rechtsbündigen kWh-Werten dargestellt.
- Die drei Zeilenbeschriftungen sind jetzt direkt in den Kachel-Optionen editierbar.

## 0.1.0 - 2026-12-27
- Erste Version: Ladeampel-Kachel mit 3-farbiger Anzeige und kWh-Übersicht.
