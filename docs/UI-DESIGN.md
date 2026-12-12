# UI design v2: from "restyled" to modern

Status: design, no code. Owner request: "make the UI much more modern, I like it currently, but the UI looks old in general; more
stunning, modern and elegant". So this evolves what exists. It keeps the layout logic, the KoG menus, the start page rail and streamer mode.

Read first: [CLIENT-UI-DIRECTION.md](CLIENT-UI-DIRECTION.md) (the glass theme, what a quad-only renderer can do),
[CLIENT-STYLE.md](CLIENT-STYLE.md) (tokens, contrast tests), [MAIN-MENU.md](MAIN-MENU.md) (start page and merge cost), [LOGIN.md](LOGIN.md).
Everything in those pages stays true unless this page says otherwise. Nothing here changes the protocol; vanilla Teeworlds and DDNet servers see no difference.

## 1. What is already there (do not redo it)

| Exists | Where |
| --- | --- |
| Tokens: three palettes (dark, light, glass), spacing 4 to 40, radii 6/10/12/pill, type 12 to 34, elevation levels, motion times, states | `src/game/client/kog_style.h` |
| Switch and restyle helpers (`DrawControl`, `DrawView`, `DrawPopupBox`, `MenuFill`, `Control`) | `src/game/client/kog_theme.h` |
| Panel, soft shadow from a generated 9-slice texture, pill | `src/game/client/kog_draw.{h,cpp}` |
| Hover easing table without allocation, reduce motion (`cl_kog_reduce_motion`) | `src/game/client/kog_motion.h` |
| Theme setting `cl_kog_theme` (0 classic, 1 dark, 2 light, 3 glass, default 3) | `src/engine/shared/config_variables_kog.h` |
| Start page with rails, quest card, notice toast | `components/kog/kog_menu_start.cpp`, `kog_menu_quests.cpp`, `kog_notices.cpp` |
| Streamer mode (what is masked) | `src/engine/shared/kog_streamer.h`, `components/kog/kog_streamer.cpp` |
| Contrast, scale and HUD size tests | `src/test/kog_style_test.cpp`, `kog_draw_test.cpp`, `kog_hud_test.cpp`, `kog_motion_test.cpp` |

So the question is not "invent a design system" but "why does it still look old, and what is the smallest set of changes that fixes it".

## 2. Why it still looks old

Read from the code and from `docs/screenshots/` (macOS captures of the glass and dark themes; some of them predate the browser
colour fixes in PRs #60/#61, which is why the first job of section 8 is to regenerate them).

| # | Finding | Evidence |
| --- | --- | --- |
| 1 | **Mixed corner radii in the widget layer.** The tokens say 6/10/12, the engine draws 3, 5, 6, 10, 12. Slider knob 5 and 3, progress bar `min(5, h/2)`, clear button 3, buttons 3 (raised to 6 only by `DrawControl`), tab views 10, back button 12 | `ui.cpp` lines 1048, 1186, 1219, 1334, 1520, 1522, 1610, 1840; `menus.cpp` 776 |
| 2 | **Tokens are only reached through a colour filter.** Upstream code asks for `ColorRGBA(1,1,1,0.5)` and `MenuFill`/`Control` turn that into a theme layer. This recolours, but cannot change shape, spacing or state, so every control is "the old control, darker" | `kog_theme.h` `MenuFill`, `Control`; 15 `DrawView` call sites |
| 3 | **Hard-coded literals in new KoG UI too.** The login box uses `20.0f` rows, `180.0f`/`10.0f` columns, fonts 12/16 and `TextColor(1.0f, 0.4f, 0.4f, 1.0f)` instead of `Space::`, `Font::` and `m_Err` | `menus_settings_ddnet.cpp` `RenderKogAccount` |
| 4 | **Type.** The default font is DejaVu Sans: a wide, 2003 era system face with loose spacing and one weight. Hierarchy is made by size only; headings, labels and values all look alike | `data/fonts/index.json` (`"default": "DejaVu Sans"`) |
| 5 | **Icons from several sources.** Font Awesome 6 Free Solid (one weight, heavy next to the text), the `gui_icons.png`, `emoticons.png` and flag sprites, the emoji font | `data/fonts/`, `data/gui_icons.png`; `CLIENT-UI-DIRECTION.md` section 1, last row |
| 6 | **Focus ring is four square 2 unit strips**, drawn only in text fields and the start page. A rounded control gets a square ring, and buttons, sliders and tabs get none | `kog_theme.h` `DrawFocusRing`; `CLIENT-UI-DIRECTION.md` section 8 |
| 7 | **State changes are abrupt except hover.** Hover eases (0.10 s). Pressing, focus, tab change, page change, popup open, Esc menu open, list selection and checkbox toggle jump | `kog_motion.h` only has `CHoverTable`; section 8 of the direction page |
| 8 | **Weak hierarchy on pages.** Settings: the page tab rail is a column of large 24 unit text with no icon and a barely visible active state; section titles ("Game", "Client") float without a divider; groups are separated by empty space of different heights. Browser: 20 unit rows, no row separation, a bare text header, yellow-green header cells in the older screenshot | `browser-theme1-1280.png`, `after-settings-general-1280.png`; `menus_settings.cpp`, `menus_browser.cpp` |
| 9 | **Checkbox is a square with an X; sliders are a thin bar with a grey pill and no filled part.** Both read as 2010 toolkit | `ui.cpp` `DoScrollbarOption`, `CMenus::DoButton_CheckBox` |
| 10 | **Density without rhythm.** Rows are mostly 20 units (96 `HSplitTop(20.0f` in `menus_settings*.cpp`), a few 22 and 30, and gaps are written inline as 5 (27 times), 10 (17) and 2 (14) in the same files, so nothing lines up on a 4 or 8 unit grid (counted with grep, `HSplitTop`/`VSplitLeft` only) | `menus_settings*.cpp`, `menus_browser.cpp` |
| 11 | **Flat translucent panels without a light edge** in places the glass helpers are not called: popups other than "connecting", the Esc menu, the editor frame, spectator panel (`CLIENT-UI-DIRECTION.md` section 8) | same |
| 12 | **Empty and loading states are blank.** An empty favourites list, a browser that is still fetching, no demos: empty rectangle or a line of text | `menus_browser.cpp`, `menus_demo.cpp` |

What the owner likes and what stays: the page structure (top tabs, left rail, browser layout), the KoG menus (quest card, notices, account chip),
the orange brand, the glass depth, streamer mode, hotkeys. None of that moves.

## 3. The design system, as data

One source of truth, extending `kog_style.h`. The look of v2 is a change of numbers plus a few new primitives, not a new toolkit.

### 3.1 Colour tokens (glass, the default; dark and light follow the same roles)

| Role | Token | Glass value (today) | v2 value | Note |
| --- | --- | --- | --- | --- |
| Surface 0 (page, scrim) | `Bg` | `#14122a` | `#100e24` | a little deeper so surfaces above it separate |
| Surface 1 (panels, rails) | `Panel` | `#1b1838` @86% | `#1b1838` @84% | unchanged hue |
| Surface 2 (cards, inputs) | `Panel2` | `#2a2650` @90% | `#262248` @90% | |
| Surface 3 (popups, menus, hover) | new `Panel3` | none | `#322d5c` @94% | the fourth elevation, for things above cards |
| Border | `Line` | white @14% | white @10% (`Line`), white @18% (`LineStrong`, new, for focus-adjacent and hovered borders) | hairline, 1 unit |
| Text | `Fg`, `Muted`, new `Faint` | `#faf6ec`, `#c4c2dc` | same, `Faint` `#8f8cb4` for placeholders and disabled text only (not for information) | `Faint` is exempt from the 4.5 rule only for decoration and placeholders; tested at 3:1 |
| Brand | `Brand`, `BrandSoft`, `OnBrand` | `#f06a30`, `#ff9060`, `#14122a` | unchanged (the owner likes it) | |
| Accent | new `Accent` | none | `#5aa0ff` (the website's `--color-accent`) | selection ring on non-primary things, links, info marks; keeps orange for the one primary action. One value shared with the website, see section 3.10 |
| Status | `Ok`, `Warn`, `Err`, new `Info` | `#8ff0b8`, `#f5c04e`, `#ff9090` | same, `Info` = `Accent` | always with a word or icon shape |
| Glow | new | none | `Brand` @35% through the existing shadow 9-slice | primary button and focus only; never on text |

Light and dark palettes get the same new roles (`Panel3`, `LineStrong`, `Faint`, `Accent`, `Info`); values are chosen so the existing
contrast tests pass and are added to those tests. Light stays opt-in; it is a variant, not the default.
High contrast (section 3.7) is a fourth palette `HIGH_CONTRAST`.

### 3.2 Spacing, 4 unit grid

`Space::XS 4, S 8, M 12, L 16, XL 24, XXL 40` stay. New rule: every gap and every control height in code is one of these
or a `Size::` constant. `Size::Row` 28 becomes the only list row and input height, `Size::Button` 36, `Size::Compact` 24 (new, for dense lists and the Esc menu). The page files stop writing `5.0f`; a ratchet script counts bare gap literals in `menus*.cpp` and may only fall (section 7).

### 3.3 Corner radius, one scale

`Radius::Control 6` (buttons, inputs, rows), `Card 10`, `Panel 12`, `Pill`. New: `Radius::Small 4` for chips, checkbox boxes and the knob of a
slider-less control; nothing else. The engine's 3/5/10/12 above all map to this scale through `KogTheme::Round(Classic)`: Classic returns the old value, KoG returns the token.

### 3.4 Type scale

| Token | Size (UI units) | Weight | Use |
| --- | --- | --- | --- |
| `Caption` | 12 | Regular | the minimum, hints, HUD |
| `Body` | 14 | Regular | list rows, labels, settings text |
| `Label` | 16 | SemiBold | buttons, tabs, group titles |
| `Title` | 22 | SemiBold | page titles |
| `Hero` | 34 | Bold | start page, big numbers |

Sizes stay as today. What changes is the face and the weights.

**Font.** Decision (replaces the first proposal, Inter): **Saira** (SIL Open Font License 1.1), the website's body face, so the client and kog.tw read as one brand. The current default (DejaVu Sans) stays in the fallback chain for glyph coverage beyond Saira's Latin, Latin Extended and Vietnamese range; the chain in `data/fonts/index.json` (DejaVu Sans, Source Han Sans, Noto Emoji) and the language variants for Japanese, Korean and Chinese are untouched. Spline Sans Mono (OFL, the website's figure face) is only added if a client screen needs a mono face. The OFL text goes into `license.txt` and the font into the licence check; the bundle growth is measured in the PR and readability at 12 and 14 units is judged on the CI pictures.
Needed files: Regular, SemiBold (Bold only if the hero text needs it). Size: Inter's static fonts are about 300 to 400 KB each unsubset (to be measured; the repository already carries 31 MB of fonts, of which Source Han Sans is 20 MB), so about 0.7 to 1.2 MB for two weights, a +2 to 4 percent of the font folder. If that is too much, a Latin, Latin Extended, Cyrillic and Greek subset made with `pyftsubset` is about a third of it. The decision is made when PR (b) shows the measured numbers; DejaVu Sans stays as the fallback so no glyph is lost.
How a weight is selected: the text renderer loads a family by name and has no weight axis today, so SemiBold is a second family name in `index.json` and a `KogStyle::Font::` helper picks it. Whether the engine's font loader can switch family per label without a reload is the one open technical question (section 9); fallback is Regular only, with hierarchy made by size and colour (`Fg` against `Muted`).

### 3.5 Icons

One set: **Font Awesome 6 Free** (already shipped; fonts OFL 1.1, icons CC BY 4.0, attribution already in the credits). Proposal: add the Free **Regular** face (outline, same glyph names; OFL, about 150 KB) beside Solid, and use Regular for idle state and Solid for active/selected. That gives a lighter, more modern line icon without a second family, a new
dependency or a new pipeline. The `gui_icons.png`, emoticon and other sprite icons that appear in menus move to glyphs one by one (PR f); game sprites (weapons, flags, hooks) stay as they are, they belong to the game.
Alternative considered: Lucide (ISC) as an SVG sprite. Rejected for now: it needs a rasteriser path in the UI and a new asset pipeline for no gain over Regular.

### 3.6 Motion

All durations in `Motion::`, all through `Progress()` with reduced motion. New and changed:

| Event | Effect | Time |
| --- | --- | --- |
| Hover, focus | colour/alpha fade (exists) | 0.10 s -> 0.15 s |
| Press | 1 unit darker overlay, 0.5 unit lower rim | 0.08 s |
| Tab change | the indicator bar slides to the new tab, the page cross-fades | 0.20 s |
| Popup, Esc menu, tooltip | fade plus 8 unit rise, `EaseOutCubic` | 0.18 s (exists as `Motion::Panel`) |
| Toggle, checkbox | the mark scales from 0.6 to 1 and fades in | 0.15 s |
| Slider | the filled part follows the knob immediately; value label fades on drag start | 0.12 s |
| List selection | the highlight fades in, no slide | 0.15 s |
| Skeleton | a slow 1.2 s pulse of alpha (no travelling shimmer) | loop, off with reduce motion |

Easing is `EaseOutCubic` for entrances and `EaseInOutCubic` (new, pure and tested) for movement. 250 ms is the cap. Reduced motion: `cl_kog_reduce_motion` (exists, in Settings, Graphics) and, as today, `ui_smooth_scroll_time 0`; both jump to the end state. No new setting for this.
Cost: state lives in fixed tables like `CHoverTable`; nothing allocates in a draw path.

### 3.7 Focus, keyboard and gamepad

Upstream menus have no navigation for buttons, sliders and tabs (`CLIENT-UI-DIRECTION.md` section 8). v2 adds a **focus model** on top of the widget id (`pId`) that every `Do*` already receives:

- Tab and Shift+Tab, arrows and Enter/Space move and activate; the hot item is the focused item. Gamepad: d-pad and A/B map to the same actions where the engine reports a joystick (`IInput`), else keyboard only (stated in the PR).
- The ring is a **rounded outline** with `Accent` (2 units, offset 2) and a faint `Glow`, visible only after keyboard or gamepad input, never after a mouse click. It replaces the four square strips.
- Order is the draw order of the page; a page can leave a widget out. No new per-widget code in the page files: the ring and the order are collected in `CUi` the way the hot item already is.
- A focus model is a larger piece than a restyle; it is its own PR after (b), behind the same switch.

### 3.8 UI scale and high contrast

The UI draws on a 600 unit high virtual screen, so it scales with the window height; there is no UI scale setting. v2 adds one setting, `cl_kog_ui_scale` (80 to 150 percent, default 100, applied in `CUi::MapScreen` as a change of the virtual height), because small windows and 4K screens are the first thing that looks "old" on non-standard setups. Layouts already take their size from `Screen()`, which is the reason this is small; the 800x600 check from `MAIN-MENU.md` applies to every page at 150 percent.
High contrast: `cl_kog_theme 4` (`HIGH_CONTRAST`): opaque surfaces, 1 unit `Fg` borders, no glow, no translucency, 7:1 text, tested like the other palettes. It is a theme value, not a new variable.

### 3.9 The kill switch

`cl_kog_ui_v2` (client, saved), values `-1` auto, `0` off, `1` on, default `-1`. Auto resolves once at start from the update channel that `kog_channel` already knows: on for canary and dev, off for stable until a stable build ships v2 (then the default becomes on in the release PR; the old look stays one release as the fallback). One variable, no per-feature variants.
Off means: the screen is drawn exactly as it is today with `cl_kog_theme` (glass, dark, light or classic). On with `cl_kog_theme 0` (classic) does nothing, because classic means "as upstream".
v2 code is reached only through `KogTheme::V2()` (= `On() && cl_kog_ui_v2 resolved on`), so a build with the switch off takes the same branches as now.

## 4. Per screen: target and wireframe

Units are UI units on a 600 high screen; widths shown for 16:9 (1067) and checked at 4:3 (800).

### 4.1 Main menu (start page)

Keep: rails, logo, one Play button, hotkeys, account chip, quest card, update row. Change: glow under Play, Regular outline icons, Inter, the rail items get a hover pill, the active item an accent bar, the scrim becomes a vertical gradient with a faint vignette.

```
+----------------------------------------------------------------------------------+
| [logo]                                                   (quest card, raised)  v0.1|
|  o Play                                                                           |
|  o Demos          ===========  big logo, 34 Hero  ===========            News     |
|  o Editor                                                                Website  |
|  o Run server      [  >  Play  ]  <- Brand fill, Glow, 48 high, Radius 12  Tutorial|
|                                                                                   |
|  ----------                                                                       |
|  (tee) Log in with KoG  .Not logged in    <- chip, Radius Pill        update: ok  |
|  o Settings   o Quit                                                              |
+----------------------------------------------------------------------------------+
```

### 4.2 Server browser

Keep: tabs, filter column, list, details, Connect. Change: rows 28 high with a 1 unit hairline and a 6 radius hover pill, the selected row has an `Accent` left bar plus `Brand @25%` fill, header cells are muted text with a sort arrow (no coloured blocks), ping is a coloured dot plus the number, player count as a thin bar behind the number, a skeleton of 8 rows while the list loads, an empty-state card ("No servers match. Reset filter") with an icon.

```
+- tabs: (Internet) LAN  Favorites  KoG* ---------------------------- [demo][edit][set][quit]-+
| +-- list (Panel, r12) -----------------------------------------+ +-- filter (Panel) -----+ |
| |  Name                    Type   Map          Players   Ping  | |  [search........ x]    | |
| | -------------------------------------------------------------| |  (o) Has people        | |
| |  [kog] GER3 Insane Gores  Gores  333           57/63   * 23   | |  (o) Not full          | |
| |>|[kog] GER4 ...           Gores  Wilderness    56/63   * 31   | |  ----                  | |
| |  [dd] DDNet RUS Novice    DDrace Linear       108/127  * 52   | |  [ Reset filter ]      | |
| +--------------------------------------------------------------+ +------------------------+ |
| [search______] [exclude______] [addr________]  4623 players       [refresh]  [ Connect > ]   |
+----------------------------------------------------------------------------------------------+
```

### 4.3 Settings

Keep: 14 tabs and their content. Change: the page rail gets icons (Regular), `Label` text, an active pill with an `Accent` bar; each group is a `Card` (Panel2, r10) with a `Label` title and a 1 unit divider instead of loose headings; control height 28 and gap 8 everywhere; sliders are a filled track in `Brand` with a 14 unit knob and a value that fades in; checkboxes are rounded boxes (r4) with an animated check; search field on top (a later step; needs a list of labels).

```
+- tabs ------------------------------------------------------------------------+
| +-- content (scroll) ---------------------------------------+ +-- rail -------+ |
| | +-- Game --------------------------------------------+    | | (o) General   | |
| | | [x] Dynamic camera                                  |    | |  o  Player    | |
| | | [ ] Switch weapon on pickup                         |    | |  o  Tee       | |
| | +-----------------------------------------------------+    | |  o  Controls  | |
| | +-- Client ------------------------------------------+    | |  o  Graphics  | |
| | | Update rate    [=====o----]  inf                    |    | |  o  Sound     | |
| | | Theme          [ list  ...............        ]     |    | |  o  KoG Client| |
| | +-----------------------------------------------------+    | +---------------+ |
+------------------------------------------------------------------------------------+
```

### 4.4 Login and KoG account

Keep: the flow, the messages, the streamer rules, the device list. Change: the account box in Settings, DDNet becomes an account card.

```
+-- KoG account (Card) ------------------------------------------------+
|  (tee)  Avolicious                          [ Log out on this device ] |
|         * Logged in on this server   cert: valid                       |
|  ----------------------------------------------------------------------|
|  Devices                                                               |
|   Laptop (this device)                                         [x]     |
|  ----------------------------------------------------------------------|
|  [x] Log in automatically on KoG servers      Device name [_________]  |
+------------------------------------------------------------------------+
Not logged in:   [ Log in with KoG ]  (Brand, the one primary)   "Opens your browser."
Waiting:         (spinner) Waiting for the browser ...           [ Cancel ]
Error:           (!) Err-coloured card line with the reason from CKogLogin, never colour alone
```

Streamer mode: unchanged and tested in the same way: while `KogStreamer::On()` the name, the device name and the device list are replaced by the existing masks and "Logged in." (no name); v2 draws the same strings through the same function, adds no new place where a name can appear, and a test (section 7) renders the card with streamer mode on and asserts that no secret string reaches the draw call.

### 4.5 Friends and clans

The client has no friends panel (`MAIN-MENU.md` section 1: needs data or a backend we do not have); the friends and clans tabs of the browser and the in-game player list are upstream pages. v2 gives them the list-row and header styles from the browser (4.2). A friends rail like ddnet-rs is not part of this plan and would need a backend decision first.

### 4.6 In-game HUD (only where safe)

The HUD is already design C (`CLIENT-UI-DIRECTION.md`), measured at 128 players. v2 touches only: the Esc menu (fade and rise, tab indicator, `Compact` rows), the vote popup frame, and the tooltip. No change to scoreboard, chat, kill feed, nameplates or anything drawn in the game view: those are latency and readability critical and have their own tests.

## 5. Implementation plan (each a small PR, each behind `cl_kog_ui_v2`)

| PR | Content | Shared-file edits |
| --- | --- | --- |
| a | Token layer: new roles in `kog_style.h` (`Panel3`, `LineStrong`, `Faint`, `Accent`, `Info`, `Radius::Small`, `Size::Compact`, `EaseInOutCubic`), `KogTheme::V2()`, the setting and its channel default, `KogTheme::Round()`; first scattered literals replaced in KoG files (not upstream pages) | `config_variables_kog.h`, a few lines in `ui.cpp` |
| b | Widget primitives: button, tab (with indicator), list row, input, scrollbar, checkbox, slider, popup, tooltip; press and toggle transitions; rounded focus ring; fonts (Inter) after the size is measured | `ui.cpp` (the widgets above), `menus.cpp` (`DoButton_*`) |
| b2 | Focus model: keyboard and gamepad navigation | `ui.cpp`, `ui.h` |
| c | Start page and server browser | `kog_menu_start.cpp`, `menus_browser.cpp` |
| d | Settings pages: page rail, cards, spacing grid | `menus_settings*.cpp` (the churning files, see `MAIN-MENU.md` section 3: edits are one-line calls to `KogUi::` helpers) |
| e | Login and KoG account card | `menus_settings_ddnet.cpp`, `kog_menu_start.cpp` |
| f | Polish: icons (Regular), empty states, loading skeletons, UI scale, high contrast | various |

Rules for each PR: C++ only and no new dependency except the two font files (licence added to the licence check, sizes in the PR);
no allocation per frame in draw paths (state tables are fixed arrays; reviewed with `scripts/kog/dev/allocs_per_frame.py` and `bench_hud.py --scenes menu`, numbers in the PR next to the table in `CLIENT-UI-DIRECTION.md` section 7);
CI checks that run today (build, `check_header_guards.py`, `check_identifiers.py`, spelling, `kog_*_test`) pass; every new number has a unit test (contrast, scale, easing, clamps) like the existing tokens.

## 6. Merge cost

The pattern stays: new code in `kog_*`, one-line hooks in upstream-shared files. Widgets in `ui.cpp` get `if(KogTheme::V2())` branches that call a function in a new file (`kog_widgets.{h,cpp}`), so the upstream function body stays intact. The settings pages are the risk (44 upstream commits in a year on `menus_settings.cpp`): d changes them by replacing literals with helper calls, which merge as small hunks; if that proves too costly the page rail and cards are drawn by the frame (`CMenus::RenderSettings`) only, and the page bodies stay untouched.

## 7. Checks in CI that keep it from drifting

- `kog_style_test`: contrast per palette including the new roles and high contrast, scale membership (every radius, gap and size used by KoG files is in the scale), easing bounds.
- A ratchet script, `scripts/kog/check_ui_literals.py`: counts bare colour, radius and gap literals in `kog_*` and in the settings files; the count may only go down (budget file in the repo, never raised).
- `kog_ui_v2_test`: with `cl_kog_ui_v2 0` the helper functions return the Classic/glass values of today (pure function tests); with streamer mode on the account card text contains no secret.

## 8. Verifying the look without anyone running the client

What exists: CI builds the client and runs it for 25 seconds under `xvfb-run` with software OpenGL (`scripts/kog/smoke_test.sh`, workflow `kog-build.yml`), controlled by `cl_input_fifo`. The engine has a `screenshot` command (`graphics_threaded.cpp`, writes `screenshots/*.png`). The existing dev hooks (`scripts/kog/dev/hud-bench-hooks.diff`: `KOG_PAGE`, `KOG_FIXTURE`, a `screenshot` that works in an inactive window) were used by hand on macOS.

Proposal, `scripts/kog/ui_screenshots.sh` plus one CI job `ui-screenshots` in `kog-build.yml` (Linux only, after the smoke test, artifact `kog-ui-screenshots`, PNGs plus an HTML contact sheet; a PR comment is not needed, the artifact is enough):

1. Make the hooks a real, small, release-safe component `kog_ui_capture` (compiled only with `-DKOG_UI_CAPTURE=ON`, which only that CI job uses, so the shipped client has no env variable reading and no fake data): a script of `page=<n> theme=<n> v2=<0|1> scale=<n> wait=<frames>` lines, executed frame by frame, then `screenshot` and quit. Deterministic: fixed menu background (`cl_menu_map ""` plain gradient), `cl_kog_reduce_motion 1`, fixed window 1280x720 and 800x600, a fixture of 8 fake servers for the browser (a local list, no network), a fixed fake account (streamer mode on and off).
2. Feasible screens: start page, server browser (fixture), settings pages (all 14, they need no server), account card in its states (a fixed fake `CKogLogin` state), popups (quit, connecting), Esc menu with a fixture game, scoreboard with the existing fixture (HUD unchanged by this plan, shown only to prove it). Each in glass, dark, light, high contrast, v2 on and off, 1280x720 and 800x600, scale 100 and 150: about 12 screens x 12 variants.
3. Not feasible headless: anything that needs a real server or a real browser (the login round trip, the real server list), motion (a still image cannot show a transition; frames at t = 0, 0.1, 0.2 s of one transition can be captured and shown as a strip, which proves start and end state, not the feel), and exact pixels on other GPUs: software GL is a good proxy for layout, colour and spacing, not for driver differences.
4. Regression protection: PNGs are not committed and not compared bit by bit (font rasterisation drifts). The job fails only on a crash, an empty or one-colour image, or a text overflow reported by the capture script (a label that was shortened with an ellipsis where the layout test said it must fit); visual review is on the artifact in the PR.

Until that job exists, every PR says what it did not see.

## 9. Open points and what is not verified

- Whether the font loader switches families per label cheaply (SemiBold, Saira has a full weight range): to be shown in b with a measurement; fallback is Regular only.
- Saira and FA Regular file sizes are estimates; the PR measures them before adding them.
- Gamepad navigation depends on what `IInput` reports; if it is not enough, the PR says keyboard only.
- I have not run the client and have not seen v2 on screen; this page was written from the code and the screenshots in `docs/screenshots/`, some of which are older than the latest browser fixes.
- Colours in 3.1 are proposals; the new roles pass or fail by the contrast tests in the PR, not by this table.
- No new dependency is added besides two OFL fonts; no network access; no protocol change.

## 10. Themes, as data, shared with the website (decisions of the owner's delegate, open to veto)

The website (`web2`, `resources/css/app.css`, `config/seasons.php`) has no player-selectable themes and no light or high-contrast variant: one dark world (the `@theme` tokens) plus four seasonal themes that switch on by date and can be turned off per browser. Its base tokens are identical to the client's `KogStyle::DARK`. It also pins WCAG AA (4.5:1) for every season in `tests/Unit/ContrastTokensTest.php`.

### 10.1 Mapping, website theme to client theme

| Theme id | Website | Client (legacy `cl_kog_theme`) | bg / surface / surface-2 / surface-3 / line | brand / brand-soft / accent |
| --- | --- | --- | --- | --- |
| `base` | base (`@theme`) | 1 dark | `#0d0d10` / `#121216` / `#1b1b21` / `#24242c` / `#272730` | `#eb5c2b` / `#ed784f` / `#5aa0ff` |
| `glass` | none | 3 glass (default) | client palette, blue-violet translucent | `#f06a30` / `#ff9060` / `#5aa0ff` |
| `light` | none | 2 light | client palette | `#c2410c` / `#c2410c` / a darker blue that passes AA |
| `high-contrast` | none | new | opaque, 1 unit borders, 7:1 text | brand on black passes 7:1 |
| `christmas` | 12-01 to 12-30 | new | `#0a0e13` / `#10161d` / `#18212b` / `#212d3a` / `#253342` | `#d94f42` / `#ec7b6e` / `#7fb38d` |
| `birthday` | 11-19 to 11-25 | new | `#100d0d` / `#171313` / `#211b1b` / `#2c2424` / `#322829` | `#eb5c2b` / `#f3975f` / `#e9c96f` |
| `newyear` | 12-31 to 01-01 | new | `#090c15` / `#0f1421` / `#171e30` / `#20283f` / `#252e48` | `#eb5c2b` / `#e6c67c` / `#8fb3dc` |
| `halloween` | 10-24 to 10-31 | new | `#0d0a13` / `#140f1e` / `#1d162c` / `#271e3b` / `#2e2444` | `#e8731c` / `#f59a4c` / `#a487de` |
| `classic` | none | 0 classic | upstream, nothing applied | n/a, not a palette |

Text and status are the website's for every dark theme: fg `#f1f0ec`, muted `#9a9aa4`, faint `#8a8a94`, control edge `#7b7b86`, ok `#46cf95`, warn `#efa23d`, danger `#ff5567`, info `#5aa0ff`. Legacy numbers keep working: 0 classic, 1 base, 2 light, 3 glass (default). The season themes are reached only through the season setting below, never through the legacy number.

### 10.2 Seasons follow the website, from data

`cl_kog_theme_season` is `auto` (default), `off` or `pin:<season>`. In `auto` the client picks the season whose window contains today from the same shared data the palettes come from (the windows are copied from `config/seasons.php`, not written in C++); outside every window there is no season. A season only replaces the surfaces and the brand, brand-soft and accent of the chosen base theme (as the website does); on `glass` it tints the glass surfaces instead. `off` and `pin` are the only two ways to opt out or choose. Live switch without restart, previewed with swatches in the settings page (PR d).

### 10.3 One source of truth

The palettes and the season windows live as JSON in the protocol repo (`themes/themes.json`, schema and test vectors beside it). A generator writes `kog_theme_data.h` for the client (committed, with a check that fails when it drifts, like the reasons catalogue) and, as a follow-up for the web2 builders, the CSS custom properties block of `app.css` and the window table of `config/seasons.php`. Contrast (AA for text, 3:1 for the focus ring and control edges) is tested in the protocol repo for every theme, so the same data passes on both sides. Later and not now: after login the client could read the player's own website theme preference through the account API (read only); the website has no such preference today.

### 10.4 Event calendar

The website already has an advent calendar (`/advent`, `AdventCalendar`, `/account/advent`, staff schedule in `/admin/advent`, `docs/ADVENT-SCHEDULE.md` in web2). A client panel on the start page is designed after the device-authenticated API contract (schema and vectors in the protocol repo, built by the web2 builders) exists; the client only shows state, the server decides and enforces every claim. See that contract PR, not this page, for the shape.
