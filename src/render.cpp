#include "render.h"
#include <stdio.h>
#include <string.h>
#include "site.h"
#include "fonts/HelveticaBold11pt7b.h"
#include "fonts/HelveticaBold14pt7b.h"
#include "fonts/HelveticaBold20pt7b.h"
#include "fonts/HelveticaBold22pt7b.h"
#include "fonts/HelveticaBold26pt7b.h"
#include "fonts/HelveticaBold48pt7b.h"
#include "fonts/HelveticaBold70pt7b.h"

// Same values as GxEPD_BLACK / GxEPD_WHITE, redefined here so this file
// compiles on the host without GxEPD2
static const uint16_t K_BLACK = 0x0000;
static const uint16_t K_WHITE = 0xFFFF;

// Four data rows, vertically centered on the 272px panel (equal breathing
// room top and bottom): 26pt digits with a small inline "min" at the margin
static const int16_t ROW_BASELINES[] = {61, 123, 185, 247};
static const int16_t LABEL_X = 78;

// MTA route bullet: filled disc with the route letter knocked out in white
static void drawRouteBullet(Adafruit_GFX &gfx, const char *letter, int16_t cx,
                            int16_t cy, int16_t r) {
  gfx.fillCircle(cx, cy, r, K_BLACK);
  gfx.setFont(&HelveticaBold22pt7b);
  gfx.setTextColor(K_WHITE);
  int16_t tbx, tby;
  uint16_t tbw, tbh;
  gfx.getTextBounds(letter, 0, 0, &tbx, &tby, &tbw, &tbh);
  gfx.setCursor(cx - tbw / 2 - tbx, cy - tbh / 2 - tby);
  gfx.print(letter);
  gfx.setTextColor(K_BLACK);
}

// Bus route badge: filled rounded rect matching the route bullet's visual
// weight, with TRANSIT_BUS_BADGE's one or two route names (include/site.h)
// knocked out in white, stacked when there are two
static void drawBusBadge(Adafruit_GFX &gfx, int16_t cx, int16_t cy) {
  const int16_t w = 60, h = 52, r = 10;
  gfx.fillRoundRect(cx - w / 2, cy - h / 2, w, h, r, K_BLACK);
  gfx.setFont(&HelveticaBold11pt7b);
  gfx.setTextColor(K_WHITE);
  char names[16];
  snprintf(names, sizeof(names), "%s", TRANSIT_BUS_BADGE);
  char *space = strchr(names, ' ');
  if (space) *space = '\0';
  const char *lines[2] = {names, space ? space + 1 : nullptr};
  int n = space ? 2 : 1;
  const int16_t two[2] = {(int16_t)(cy - 12), (int16_t)(cy + 12)};
  const int16_t centers[2] = {n == 2 ? two[0] : cy, two[1]};
  for (int i = 0; i < n; i++) {
    int16_t tbx, tby;
    uint16_t tbw, tbh;
    gfx.getTextBounds(lines[i], 0, 0, &tbx, &tby, &tbw, &tbh);
    gfx.setCursor(cx - tbw / 2 - tbx, centers[i] - tbh / 2 - tby);
    gfx.print(lines[i]);
  }
  gfx.setTextColor(K_BLACK);
}


// ---------------- weather ----------------
//
// Icons are drawn with GFX primitives rather than bitmaps: on a 1-bit panel
// simple filled shapes read better at this size than dithered art, and it
// keeps the flash cost at zero.

// Right column reserved for the side column (weather / rain / notices): its
// widest content (COL_W = 92, flush to the edge) plus a 24 px gap, so the
// numbers' "min" never crowds a notice line sitting on the same row
static const int16_t WX_COL_W = 92 + 24;

static void wxSun(Adafruit_GFX &g, int16_t cx, int16_t cy, int16_t r) {
  g.fillCircle(cx, cy, r, K_BLACK);
  for (int i = 0; i < 8; i++) {
    float a = i * 0.7853981634f; // pi/4
    float c = cosf(a), s2 = sinf(a);
    int16_t x0 = cx + (int16_t)((r + 3) * c), y0 = cy + (int16_t)((r + 3) * s2);
    int16_t x1 = cx + (int16_t)((r + 8) * c), y1 = cy + (int16_t)((r + 8) * s2);
    g.drawLine(x0, y0, x1, y1, K_BLACK);
    g.drawLine(x0 + 1, y0, x1 + 1, y1, K_BLACK); // 2px stroke
  }
}

static void wxMoon(Adafruit_GFX &g, int16_t cx, int16_t cy, int16_t r) {
  g.fillCircle(cx, cy, r, K_BLACK);
  g.fillCircle(cx + r / 2 + 2, cy - r / 3, r, K_WHITE); // bite out a crescent
}

// Cloud body; cx/cy is the centre of the flat underside
static void wxCloud(Adafruit_GFX &g, int16_t cx, int16_t cy) {
  g.fillCircle(cx - 11, cy - 5, 8, K_BLACK);
  g.fillCircle(cx + 1, cy - 10, 11, K_BLACK);
  g.fillCircle(cx + 13, cy - 5, 8, K_BLACK);
  g.fillRect(cx - 11, cy - 6, 25, 7, K_BLACK);
}

static void wxDrops(Adafruit_GFX &g, int16_t cx, int16_t cy, int n) {
  for (int i = 0; i < n; i++) {
    int16_t x = cx - 12 + i * 11;
    g.drawLine(x + 3, cy, x - 1, cy + 8, K_BLACK);
    g.drawLine(x + 4, cy, x, cy + 8, K_BLACK);
  }
}

static void wxFlakes(Adafruit_GFX &g, int16_t cx, int16_t cy, int n) {
  for (int i = 0; i < n; i++) {
    int16_t x = cx - 12 + i * 11, y = cy + 4;
    g.drawLine(x - 3, y, x + 3, y, K_BLACK);
    g.drawLine(x, y - 3, x, y + 3, K_BLACK);
    g.drawLine(x - 2, y - 2, x + 2, y + 2, K_BLACK);
    g.drawLine(x - 2, y + 2, x + 2, y - 2, K_BLACK);
  }
}

static void wxBolt(Adafruit_GFX &g, int16_t cx, int16_t cy) {
  g.fillTriangle(cx + 4, cy - 1, cx - 6, cy + 11, cx + 1, cy + 10, K_BLACK);
  g.fillTriangle(cx + 4, cy - 1, cx + 1, cy + 10, cx + 7, cy + 3, K_BLACK);
}

static void wxLines(Adafruit_GFX &g, int16_t cx, int16_t cy, bool hook) {
  for (int i = 0; i < 3; i++) {
    int16_t y = cy - 8 + i * 8;
    int16_t half = (i == 1) ? 16 : 12;
    g.fillRect(cx - half, y, half * 2, 3, K_BLACK);
    if (hook) g.fillRect(cx + half - 2, y - 4, 3, 8, K_BLACK);
  }
}

// HA weather state string -> icon. Unknown conditions fall back to a cloud.
static void drawWeatherIcon(Adafruit_GFX &gfx, const char *cond, int16_t cx,
                            int16_t cy) {
  bool night = strcmp(cond, "clear-night") == 0;
  if (strcmp(cond, "sunny") == 0) { wxSun(gfx, cx, cy, 11); return; }
  if (night) { wxMoon(gfx, cx, cy, 13); return; }
  if (strcmp(cond, "partlycloudy") == 0) {
    wxSun(gfx, cx + 8, cy - 9, 7);
    wxCloud(gfx, cx - 2, cy + 10);
    return;
  }
  if (strcmp(cond, "fog") == 0) { wxLines(gfx, cx, cy, false); return; }
  if (strcmp(cond, "windy") == 0 || strcmp(cond, "windy-variant") == 0) {
    wxLines(gfx, cx, cy, true);
    return;
  }
  if (strcmp(cond, "exceptional") == 0) {
    gfx.fillRect(cx - 3, cy - 14, 6, 18, K_BLACK);
    gfx.fillRect(cx - 3, cy + 8, 6, 6, K_BLACK);
    return;
  }
  // everything else is cloud-based
  wxCloud(gfx, cx, cy + 2);
  if (strcmp(cond, "rainy") == 0) wxDrops(gfx, cx, cy + 5, 3);
  else if (strcmp(cond, "pouring") == 0) wxDrops(gfx, cx, cy + 5, 4);
  else if (strcmp(cond, "snowy") == 0) wxFlakes(gfx, cx, cy + 4, 3);
  else if (strcmp(cond, "snowy-rainy") == 0) {
    wxDrops(gfx, cx - 6, cy + 5, 1);
    wxFlakes(gfx, cx + 6, cy + 4, 1);
  } else if (strcmp(cond, "hail") == 0) {
    for (int i = 0; i < 3; i++)
      gfx.fillCircle(cx - 11 + i * 11, cy + 9, 3, K_BLACK);
  } else if (strcmp(cond, "lightning") == 0 ||
             strcmp(cond, "lightning-rainy") == 0)
    wxBolt(gfx, cx, cy + 4);
}

// Icon above a "lo-hi" range, both centred on the column axis cx
static void drawWeather(Adafruit_GFX &gfx, const WeatherInfo *wx, int16_t cx,
                        int16_t top) {
  if (!wx || !wx->valid) return;
  char temps[16];
  snprintf(temps, sizeof(temps), "%d-%d", wx->lo, wx->hi);

  gfx.setFont(&HelveticaBold14pt7b);
  gfx.setTextColor(K_BLACK);
  int16_t tbx, tby;
  uint16_t tbw, tbh;
  gfx.getTextBounds(temps, 0, 0, &tbx, &tby, &tbw, &tbh);

  const int16_t degR = 3;
  int16_t total = (int16_t)tbw + degR * 2 + 4;
  int16_t right = cx + total / 2;

  drawWeatherIcon(gfx, wx->cond, cx, top + 20);

  int16_t baseline = top + 44 + (int16_t)tbh;
  gfx.setCursor(right - total - tbx, baseline);
  gfx.print(temps);
  // degree ring, drawn rather than typed: the font has no degree glyph
  gfx.drawCircle(right - degR, baseline - (int16_t)tbh + degR, degR, K_BLACK);
  gfx.drawCircle(right - degR, baseline - (int16_t)tbh + degR, degR - 1,
                 K_BLACK);
}

// ---------------- side column: weather / rain / notices ----------------
//
// Everything in the reserved right column is centred on one axis, COL_CX,
// and kept within COL_W so it stays clear of the arrival numbers to its
// left. The same column is drawn in both arrivals and commute mode.

static const int16_t COL_W = 92;            // max content width
// The axis sits in the middle of the reserved column, so the content has
// equal space to the arrival numbers on its left and the panel edge on its
// right (WX_COL_W = 116: axis 58 px in, widest content 12 px clear each side)
static const int16_t COL_INSET = WX_COL_W / 2;
static const int16_t RAIN_ZONE_TOP = 92;    // icon+label ~80px tall
static const int16_t NOTE_ZONE_TOP = 190;   // title / bar / text / dots

// Centred text helper for the column; uses the current font
static void printCentered(Adafruit_GFX &gfx, const char *s, int16_t cx,
                          int16_t baseline) {
  int16_t tbx, tby;
  uint16_t tbw, tbh;
  gfx.getTextBounds(s, 0, 0, &tbx, &tby, &tbw, &tbh);
  gfx.setCursor(cx - (int16_t)tbw / 2 - tbx, baseline);
  gfx.print(s);
}

// Umbrella: half-disc canopy with a scalloped edge and a J handle
static void drawUmbrella(Adafruit_GFX &g, int16_t cx, int16_t cy) {
  const int16_t r = 22;
  g.fillCircle(cx, cy, r, K_BLACK);
  g.fillRect(cx - r - 1, cy + 1, r * 2 + 3, r + 2, K_WHITE);
  for (int i = -1; i <= 1; i++) g.fillCircle(cx + i * 15, cy + 4, 5, K_WHITE);
  g.fillRect(cx - 1, cy - r - 4, 3, 5, K_BLACK); // tip
  g.fillRect(cx - 1, cy, 3, 20, K_BLACK);        // shaft
  g.drawCircle(cx - 5, cy + 20, 5, K_BLACK);     // hook (bottom half only)
  g.drawCircle(cx - 5, cy + 20, 4, K_BLACK);
  g.fillRect(cx - 11, cy + 10, 12, 10, K_WHITE);
  g.fillRect(cx - 1, cy, 3, 21, K_BLACK);
}

// Middle zone: umbrella over the hour rain starts ("6pm", or "now");
// nothing at all when the next 12h are dry
static void drawRain(Adafruit_GFX &gfx, const WeatherInfo *wx, int16_t cx) {
  if (!wx || !wx->valid || wx->rainIn < 0) return;
  drawUmbrella(gfx, cx, RAIN_ZONE_TOP + 26);
  const char *label =
      (wx->rainIn == 0 || !wx->rainAt[0]) ? "now" : wx->rainAt;
  gfx.setFont(&HelveticaBold14pt7b);
  gfx.setTextColor(K_BLACK);
  printCentered(gfx, label, cx, RAIN_ZONE_TOP + 76);
}

// Bottom zone: one notice at a time. Title, optional progress bar, detail
// line, then pager dots if there is more than one notice in rotation.
// 11pt throughout: 14pt "Printing" alone is wider than the column.
static void drawNotice(Adafruit_GFX &gfx, const Notice *note, int16_t cx) {
  if (!note || !note->title[0]) return;
  gfx.setTextColor(K_BLACK);
  gfx.setFont(&HelveticaBold11pt7b);
  int16_t y = NOTE_ZONE_TOP + 16;
  printCentered(gfx, note->title, cx, y);
  y += 8;

  if (note->pct >= 0) {
    const int16_t w = COL_W - 12, h = 12;
    int16_t x0 = cx - w / 2;
    gfx.drawRect(x0, y, w, h, K_BLACK);
    gfx.drawRect(x0 + 1, y + 1, w - 2, h - 2, K_BLACK);
    int16_t fill = (int16_t)((w - 6) * (note->pct > 100 ? 100 : note->pct) / 100);
    if (fill > 0) gfx.fillRect(x0 + 3, y + 3, fill, h - 6, K_BLACK);
    y += h + 4;
  }

  if (note->text[0]) {
    printCentered(gfx, note->text, cx, y + 16);
    y += 22;
  }

  if (note->count > 1) {
    int16_t dy = gfx.height() - 8;
    int16_t x = cx - (note->count - 1) * 5;
    for (int i = 0; i < note->count; i++, x += 10) {
      if (i == note->idx) gfx.fillCircle(x, dy, 3, K_BLACK);
      else gfx.drawCircle(x, dy, 3, K_BLACK);
    }
  }
}

// The whole column; a no-op without valid weather (callers then reclaim
// the width for the main content)
static void drawSideColumn(Adafruit_GFX &gfx, const WeatherInfo *wx,
                           const Notice *note) {
  if (!wx || !wx->valid) return;
  int16_t cx = gfx.width() - COL_INSET;
  drawWeather(gfx, wx, cx, 8);
  drawRain(gfx, wx, cx);
  drawNotice(gfx, note, cx);
}

// Small route bullet in front of one arrival time, for rows that mix routes
static const int16_t MINI_BULLET_R = 16;
static void drawMiniBullet(Adafruit_GFX &gfx, char letter, int16_t cx,
                           int16_t cy) {
  char s[2] = {letter, 0};
  gfx.fillCircle(cx, cy, MINI_BULLET_R, K_BLACK);
  gfx.setFont(&HelveticaBold14pt7b);
  gfx.setTextColor(K_WHITE);
  int16_t tbx, tby;
  uint16_t tbw, tbh;
  gfx.getTextBounds(s, 0, 0, &tbx, &tby, &tbw, &tbh);
  gfx.setCursor(cx - tbw / 2 - tbx, cy - tbh / 2 - tby);
  gfx.print(s);
  gfx.setTextColor(K_BLACK);
}

// Big right-aligned minute numbers with a small "min" at the margin, like
// the real countdown clocks. `routes` is "" for a single-route row ("3,8,15"),
// or one route letter per time ("AFA") when the row mixes routes: each time
// then gets its own small bullet and the commas go.
static void printMinutesRight(Adafruit_GFX &gfx, const char *nums,
                              const char *routes, int16_t baselineY,
                              int16_t rightMargin, int16_t leftLimit = 0) {
  if (!nums[0]) return;
  int16_t tbx, tby;
  uint16_t tbw, tbh;

  // small "min" sits at the right margin on the shared baseline
  gfx.setFont(&HelveticaBold14pt7b);
  gfx.getTextBounds("min", 0, 0, &tbx, &tby, &tbw, &tbh);
  int16_t minX = gfx.width() - rightMargin - tbw - tbx;
  gfx.setCursor(minX, baselineY);
  gfx.print("min");

  gfx.setFont(&HelveticaBold26pt7b);
  if (!routes || !routes[0]) {
    gfx.getTextBounds(nums, 0, 0, &tbx, &tby, &tbw, &tbh);
    gfx.setCursor(minX - 8 - tbw - tbx, baselineY);
    gfx.print(nums);
    return;
  }

  // Mixed routes: split "3,7,12" and lay the times out right to left, each
  // preceded by its route's small bullet, centred on the digits' height
  const int16_t BULLET_GAP = 4, ITEM_GAP = 12;
  char tmp[48];
  snprintf(tmp, sizeof(tmp), "%s", nums);
  const char *parts[3];
  int16_t widths[3];
  int n = 0;
  for (char *tok = strtok(tmp, ","); tok && n < 3; tok = strtok(nullptr, ",")) {
    gfx.getTextBounds(tok, 0, 0, &tbx, &tby, &tbw, &tbh);
    widths[n] = tbw + tbx;
    parts[n++] = tok;
  }
  // Too wide for the space right of the row label (three two-digit times):
  // show the soonest trains that fit instead of running into the label
  int16_t avail = minX - 8 - leftLimit;
  while (n > 1) {
    int16_t total = 0;
    for (int i = 0; i < n; i++)
      total += widths[i] + BULLET_GAP + 2 * MINI_BULLET_R + (i ? ITEM_GAP : 0);
    if (total <= avail) break;
    n--;
  }
  gfx.getTextBounds("0", 0, 0, &tbx, &tby, &tbw, &tbh);
  int16_t cy = baselineY + tby + (int16_t)tbh / 2;
  int16_t x = minX - 8;
  size_t nr = strlen(routes);
  for (int i = n - 1; i >= 0; i--) {
    gfx.setFont(&HelveticaBold26pt7b);
    x -= widths[i];
    gfx.setCursor(x, baselineY);
    gfx.print(parts[i]);
    x -= BULLET_GAP + MINI_BULLET_R;
    drawMiniBullet(gfx, (size_t)i < nr ? routes[i] : '?', x, cy);
    x -= MINI_BULLET_R + ITEM_GAP;
  }
}

// Left label plus the right-aligned minutes
static void printArrivalRow(Adafruit_GFX &gfx, const char *label,
                            const char *nums, const char *routes,
                            int16_t baselineY, int16_t rightMargin) {
  gfx.setFont(&HelveticaBold26pt7b);
  gfx.setCursor(LABEL_X, baselineY);
  gfx.print(label);
  printMinutesRight(gfx, nums, routes, baselineY, rightMargin,
                    gfx.getCursorX() + 12);
}

void renderArrivals(Adafruit_GFX &gfx, const char *routeNorth,
                    const char *routeSouth, const char *northRow,
                    const char *southRow, const char *northRoutes,
                    const char *southRoutes, const char *busWestRow,
                    const char *busEastRow, const WeatherInfo *wx,
                    const Notice *note) {
  gfx.fillScreen(K_WHITE);
  gfx.setTextColor(K_BLACK);

  // subway rows carry their own route bullet — the two directions can be
  // on different lines around the C's service boundary
  drawRouteBullet(gfx, routeNorth, 42, ROW_BASELINES[0] - 18, 26);
  drawRouteBullet(gfx, routeSouth, 42, ROW_BASELINES[1] - 18, 26);

  // bus rows carry the shared B25/B26 badge in the same column
  drawBusBadge(gfx, 42, ROW_BASELINES[2] - 18);
  drawBusBadge(gfx, 42, ROW_BASELINES[3] - 18);

  // Arrival rows stop short of the reserved weather column when weather is
  // available, and reclaim the full width when it isn't
  int16_t margin = (wx && wx->valid) ? WX_COL_W : 16;
  printArrivalRow(gfx, TRANSIT_LABEL_NORTH, northRow, northRoutes, ROW_BASELINES[0], margin);
  printArrivalRow(gfx, TRANSIT_LABEL_SOUTH, southRow, southRoutes, ROW_BASELINES[1], margin);
  printArrivalRow(gfx, TRANSIT_LABEL_BUS_WEST, busWestRow, "", ROW_BASELINES[2], margin);
  printArrivalRow(gfx, TRANSIT_LABEL_BUS_EAST, busEastRow, "", ROW_BASELINES[3], margin);

  drawSideColumn(gfx, wx, note);
}

void renderMessage(Adafruit_GFX &gfx, const char *msg) {
  gfx.fillScreen(K_WHITE);
  gfx.setTextColor(K_BLACK);
  gfx.setFont(&HelveticaBold26pt7b);
  gfx.setCursor(14, 140);
  gfx.print(msg);
}

// Commute mode: a route bullet, the minutes until the next three trains
// ("7,12,19") as large as they'll go, and the same side column as arrivals
// mode. The bullet is kept modest so the times can be big: with it 112 px
// wide, 70pt is the largest digit face whose worst case "22,28,34" (533 px)
// fits between the bullet and the column.
void renderCommute(Adafruit_GFX &gfx, const char *routeLetter,
                   const char *minutesText, const WeatherInfo *wx,
                   const Notice *note) {
  gfx.fillScreen(K_WHITE);
  gfx.setTextColor(K_BLACK);

  const int16_t cy = gfx.height() / 2; // 136
  const int16_t bulletR = 56;
  const int16_t bulletCx = 12 + bulletR;

  // route bullet, letter knocked out in white
  gfx.fillCircle(bulletCx, cy, bulletR, K_BLACK);
  gfx.setFont(&HelveticaBold48pt7b);
  gfx.setTextColor(K_WHITE);
  int16_t tbx, tby;
  uint16_t tbw, tbh;
  gfx.getTextBounds(routeLetter, 0, 0, &tbx, &tby, &tbw, &tbh);
  gfx.setCursor(bulletCx - tbw / 2 - tbx, cy - tbh / 2 - tby);
  gfx.print(routeLetter);
  gfx.setTextColor(K_BLACK);

  const char *text = minutesText[0] ? minutesText : "-";

  // minute list centered between the bullet and the side column (or the
  // right margin when there is no weather to show). Vertical centering
  // uses digit metrics only — commas descend below the baseline, and
  // including them in the box pushes the digits above center.
  gfx.setFont(&HelveticaBold70pt7b);
  gfx.getTextBounds("0", 0, 0, &tbx, &tby, &tbw, &tbh);
  int16_t baseline = cy - (int16_t)tbh / 2 - tby;
  gfx.getTextBounds(text, 0, 0, &tbx, &tby, &tbw, &tbh);
  int16_t left = bulletCx + bulletR + 10; // keep a gap to the bullet
  int16_t right = gfx.width() - ((wx && wx->valid) ? WX_COL_W : 20);
  gfx.setCursor(left + (right - left - (int16_t)tbw) / 2 - tbx, baseline);
  gfx.print(text);

  drawSideColumn(gfx, wx, note);
}

// ---- flight mode ------------------------------------------------------------
// Ranked routes to JFK, fastest first: each row is the trains to catch, drawn
// from a token label ("{C} 7:51 {LIRR} 8:05": {C}/{A} = subway bullet,
// {LIRR} = LIRR badge, anything else = text), with the total trip time in the
// usual right-aligned "NN min" slot. Same side column as the other modes.

static int16_t drawLirrBadge(Adafruit_GFX &gfx, int16_t x, int16_t cy) {
  gfx.setFont(&HelveticaBold14pt7b);
  int16_t tbx, tby;
  uint16_t tbw, tbh;
  gfx.getTextBounds("LIRR", 0, 0, &tbx, &tby, &tbw, &tbh);
  const int16_t w = tbw + 18, h = 40;
  gfx.fillRoundRect(x, cy - h / 2, w, h, 8, K_BLACK);
  gfx.setTextColor(K_WHITE);
  gfx.setCursor(x + (w - tbw) / 2 - tbx, cy - tbh / 2 - tby);
  gfx.print("LIRR");
  gfx.setTextColor(K_BLACK);
  return w;
}

static void drawFlightLabel(Adafruit_GFX &gfx, const char *label, int16_t x,
                            int16_t baselineY) {
  const int16_t cy = baselineY - 18; // optical centre of the 26pt digits
  const char *p = label;
  while (*p) {
    if (*p == ' ') {
      x += 12;
      if (p > label && p[1] == '{') x += 14; // breathing room before a badge
      p++;
      continue;
    }
    if (*p == '{') {
      const char *end = strchr(p, '}');
      if (!end) break;
      char tok[8];
      size_t len = (size_t)(end - p - 1) < sizeof(tok) - 1
                       ? (size_t)(end - p - 1)
                       : sizeof(tok) - 1;
      memcpy(tok, p + 1, len);
      tok[len] = 0;
      if (strcmp(tok, "LIRR") == 0) {
        x += drawLirrBadge(gfx, x, cy);
      } else {
        const int16_t r = 22;
        drawRouteBullet(gfx, tok, x + r, cy, r);
        x += 2 * r;
      }
      p = end + 1;
      continue;
    }
    // plain text up to the next space or token
    char word[24];
    size_t n = 0;
    while (p[n] && p[n] != ' ' && p[n] != '{' && n < sizeof(word) - 1) n++;
    memcpy(word, p, n);
    word[n] = 0;
    gfx.setFont(&HelveticaBold26pt7b);
    gfx.setCursor(x, baselineY);
    gfx.print(word);
    int16_t tbx, tby;
    uint16_t tbw, tbh;
    gfx.getTextBounds(word, 0, 0, &tbx, &tby, &tbw, &tbh);
    x += tbx + tbw;
    p += n;
  }
}

void renderFlight(Adafruit_GFX &gfx, const FlightRow *rows, int count,
                  const WeatherInfo *wx, const Notice *note) {
  gfx.fillScreen(K_WHITE);
  gfx.setTextColor(K_BLACK);
  int16_t margin = (wx && wx->valid) ? WX_COL_W : 16;

  if (count <= 0) {
    gfx.setFont(&HelveticaBold22pt7b);
    gfx.setCursor(20, gfx.height() / 2 + 10);
    gfx.print("No routes to JFK right now");
  }
  for (int i = 0; i < count && i < 4; i++) {
    drawFlightLabel(gfx, rows[i].label, 20, ROW_BASELINES[i]);
    char nums[8];
    snprintf(nums, sizeof(nums), "%d", rows[i].minutes);
    printMinutesRight(gfx, nums, "", ROW_BASELINES[i], margin);
  }
  drawSideColumn(gfx, wx, note);
}

// ---- hourly outlook screen ------------------------------------------------
// One column per hour across the full width: time label, condition icon,
// a temperature line with the number over each point, and a precipitation
// probability bar at the bottom. No axes — the numbers are the labels.
static const int16_t HR_TIME_BASE = 26;   // 14pt time label baseline
static const int16_t HR_ICON_CY = 62;     // icon centre
static const int16_t HR_TEMP_TOP = 118;   // y of the hottest point
static const int16_t HR_TEMP_BOT = 186;   // y of the coldest point
static const int16_t HR_POP_BASE = 262;   // bar baseline
static const int16_t HR_POP_MAX = 46;     // bar height at 100%
static const int16_t HR_POP_W = 56;

void renderHourly(Adafruit_GFX &gfx, const HourlyInfo *hourly) {
  gfx.fillScreen(K_WHITE);
  if (!hourly || !hourly->valid || hourly->count <= 0) {
    renderMessage(gfx, "no hourly forecast");
    return;
  }
  int n = hourly->count < HOURLY_N ? hourly->count : HOURLY_N;
  int16_t colW = gfx.width() / n;
  int16_t cx[HOURLY_N];
  for (int i = 0; i < n; i++) cx[i] = colW * i + colW / 2;

  gfx.setTextColor(K_BLACK);
  gfx.setFont(&HelveticaBold14pt7b);
  for (int i = 0; i < n; i++) {
    printCentered(gfx, hourly->h[i].t, cx[i], HR_TIME_BASE);
    drawWeatherIcon(gfx, hourly->h[i].cond, cx[i], HR_ICON_CY);
  }

  // Temperature line: auto-scaled to the range, but never stretched past a
  // 10 degree span so a flat afternoon still reads flat
  int lo = hourly->h[0].temp, hi = lo;
  for (int i = 1; i < n; i++) {
    if (hourly->h[i].temp < lo) lo = hourly->h[i].temp;
    if (hourly->h[i].temp > hi) hi = hourly->h[i].temp;
  }
  int span = hi - lo;
  if (span < 10) {
    int pad = 10 - span;
    lo -= pad / 2;
    hi += pad - pad / 2;
    span = 10;
  }
  int16_t py[HOURLY_N];
  for (int i = 0; i < n; i++)
    py[i] = HR_TEMP_BOT -
            (int16_t)((HR_TEMP_BOT - HR_TEMP_TOP) * (hourly->h[i].temp - lo) /
                      span);
  for (int i = 0; i + 1 < n; i++)
    for (int d = -1; d <= 1; d++) // 3px stroke
      gfx.drawLine(cx[i], py[i] + d, cx[i + 1], py[i + 1] + d, K_BLACK);
  for (int i = 0; i < n; i++) {
    gfx.fillCircle(cx[i], py[i], 5, K_BLACK);
    char num[8];
    snprintf(num, sizeof(num), "%d", hourly->h[i].temp);
    // Number above the point, with a white halo so it stays legible where
    // the line climbs steeply through it
    int16_t tbx, tby;
    uint16_t tbw, tbh;
    gfx.getTextBounds(num, 0, 0, &tbx, &tby, &tbw, &tbh);
    int16_t x = cx[i] - (int16_t)tbw / 2 - tbx, base = py[i] - 12;
    gfx.fillRect(x + tbx - 3, base + tby - 2, tbw + 6, tbh + 4, K_WHITE);
    gfx.setCursor(x, base);
    gfx.print(num);
  }

  // Precipitation probability bars on a hairline baseline; only the peak
  // (first of equals) gets its percentage, which is enough to scale the rest
  gfx.drawFastHLine(12, HR_POP_BASE, gfx.width() - 24, K_BLACK);
  int peak = -1;
  for (int i = 0; i < n; i++)
    if (hourly->h[i].pop > 0 && (peak < 0 || hourly->h[i].pop > hourly->h[peak].pop))
      peak = i;
  gfx.setFont(&HelveticaBold11pt7b);
  for (int i = 0; i < n; i++) {
    int pop = hourly->h[i].pop;
    if (pop <= 0) continue;
    int16_t h = (int16_t)(HR_POP_MAX * pop / 100);
    if (h < 2) h = 2;
    gfx.fillRect(cx[i] - HR_POP_W / 2, HR_POP_BASE - h, HR_POP_W, h, K_BLACK);
    if (i == peak) {
      char pct[8];
      snprintf(pct, sizeof(pct), "%d%%", pop);
      printCentered(gfx, pct, cx[i], HR_POP_BASE - h - 5);
    }
  }
}
