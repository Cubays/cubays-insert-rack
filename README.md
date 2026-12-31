# Insert Rack

English | [简体中文](README.zh-CN.md) | [繁體中文](README.zh-TW.md) | [日本語](README.ja.md)

Intro page with short demos: <https://cubays.github.io/cubays-insert-rack/>

Adds an **Inserts** tab to the Project window's Lower Zone (next to Modulators).
It shows a track's insert chain from left to right, one card per plugin (by default the selected track's; see Rows below):

- **⏻ Active** — activates/deactivates the slot
- **Bypass** — bypasses the slot
- **↗ Editor** — opens the plugin window
- **Search** — filters the parameter list by name (Esc clears, Enter/Tab leaves the field)
- **Parameter rows** — knob + name + value text as the plugin formats it

Requirements: **Cubase 16.0.10** (licensed copy; Cubays and Insert Rack are not affiliated with Steinberg) and **Cubays 1.2.0** or later.

1. Open Cubase **Settings > Mods** (or the Lower Zone **Mods** tab) and click **Install .zip**, then pick `insert-rack-1.2.0.zip`.
2. Or unpack the `insert-rack` folder into `%APPDATA%\Cubays\mods\insert-rack\`.

Each card's chevron (left end of its header) folds it to a narrow strip: the name reads bottom to top, power, bypass, the editor button and the
plug-in chooser stay on it (Ctrl+click on the editor button embeds the GUI beside the strip, the card stays folded), and a click on the chevron unfolds it (power, bypass, the editor button and the chooser do their own work). A strip too low for all of them
drops the plug-in chooser first, then the editor button, bypass and power; the chevron always stays. Folding a card whose plug-in GUI is embedded keeps the embed open beside the strip; unfolding
puts the card body back between the header and the GUI. A card keeps its fold state when you switch tracks, until the project changes (closing or switching the project clears it). **Settings > Mods > Insert Rack >
Cards start folded** sets the state of the cards you have not folded or unfolded yourself (default: folded). The settings of the Insert Rack Settings menu (the gear button in the toolbar) are on that page too: Re-embed after switching tracks, Re-embed after switching Lower Zone tabs, Reopen Cubase window after closing embed, Default view and Always on Top. Page and menu are the same settings: a change in either shows in the other and takes effect in an open rack at once.

An embedded plug-in GUI closes when the Lower Zone (in the window, the selected row) moves to another track, and when you leave the Inserts tab of the Lower Zone. With **Re-embed after switching tracks** / **Re-embed after switching Lower Zone tabs** (on by default) it is embedded again when you come back; off, it stays closed. With **Reopen Cubase window after closing embed** (on), closing an embedded GUI opens the plug-in's Cubase window again if that window was open when you embedded it. Each card has a QC / List switch; **Default view** sets what a card shows until you use it. **Always on Top** keeps the Insert Rack window above Cubase's windows, not above other applications.

Click a card's name (on a folded strip too) to select it; Ctrl+click adds or removes a card, Shift+click selects the cards from the last clicked one. Selected cards are drawn selected. Pressing power, bypass or the chevron of a card in a selection of two or more applies the new state to all of them. The selection stays while you use buttons on the cards; a click anywhere else in the rack, or a track change, clears it.

**Rows.** In the Insert Rack window (see below) the cards can sit in several rows, one track per row; the Lower Zone shows only the row that follows Cubase's track selection, without a header or an add button. Each row has a header on the left (the track's name and colour, the row number, and a
close box when there is more than one row); the button under the last row adds a row that shows the currently selected track. One row is the selected row
(its header is lit): it follows Cubase's track selection, the others stay on their tracks. A click on another row's header hands the following to it; that row keeps
its track until the next track you select in Cubase (the click does not select a track in Cubase). Everything on the cards works in every row,
embedded plug-in GUIs included: a GUI stays open in its row while you switch tracks. The same track can be in two rows; a plug-in has one GUI, so only the first
of them embeds it and the other row says "Open in row N" where it would be. A disabled track's row says "Track disabled" and shows its cards again when the track is
enabled; the row of a deleted track closes. Hidden tracks and tracks in a collapsed folder keep working in their rows. With many rows the window scrolls up and down
(wheel, Shift + wheel for sideways; the scrollbar; middle-button drag) and can be made taller. Rows stay across track switches and while the window is closed (the Lower Zone shows the following row; the window's other rows, with their tracks, are there again when it opens; their embedded GUIs close with it and come back); closing or switching the project goes back to one row.

**Deleting a row:** the cross at the top right of its header (it lights up under the pointer; not on the last row), or a right-click on the header and "Delete row".

**Track Quick Controls.** In the window, the **QC** button on a row's header (or "Quick Controls" in its right-click menu) opens a drawer under the row's cards with the 8 Quick Controls of the row's track: the Inspector's Quick Controls section, not a plug-in's own (the cards' QC view shows those). It works for every row's track, selected in Cubase or not, and follows the row when its track changes. Each slot shows what it targets (the plug-in, or the track for its own channel), the parameter's name and value, and a knob (an on / off button for a switch); drag the knob or the value to change it (Shift = fine), Ctrl + wheel steps it. The edits are gestures like turning the Inspector's knob: they write automation in Write mode. An empty slot shows Cubase's plus: click it and touch a parameter of the track (in an embedded GUI, on a card, in Cubase) to assign it. **Learn** at the left is Cubase's own learn (the same as the Inspector's, into the selected slot; it stays on until you press it again or edit a slot on the drawer); the slot's name opens Learn and Clear; the trash can clears all slots after a question. The buttons under Learn are the Inspector's header buttons: **Get Default QCs from Plug-in** (the refresh icon, only on a track whose instrument has factory Quick Controls; it puts the plug-in's own 8 back, with no question and no undo, as in Cubase), then the trash can, then **Read all** (R) and **Write all** (W) as one joined pair, as in the Inspector, for the track's Quick Control devices (Write on turns Read on with it; Write off leaves Read on). They show Cubase's state, so the Inspector's own buttons and the drawer follow each other. Their tooltips are Cubase's. Learn started here goes off when the drawer, the row or the window closes, or the row's track changes. The Lower Zone has no drawer (too little room).

**Modulators.** In the window, each row shows Cubase's own Modulators panel of its track, the one the Lower Zone's Modulators tab shows, but pinned to the row's track whether or not it is selected in Cubase: the toolbar, the cards with the modulators' own GUIs, Add Modulator, the card menus (rename, replace, remove, ...), dragging a card to reorder, the connections under each card and learn all work as in Cubase, and the panel's open-in-window button opens Cubase's Modulators window for the track (or brings it to front). The panel sits beside the inserts, right of a "Modulators" divider, and fills the rest of the row; drag the divider to give the inserts or the panel more room (double-click it for the automatic width; the width is remembered). The "Mod" button in a row's header (or "Modulators below" in its right-click menu) puts the panel under the inserts instead, across the row (the last choice is what new rows and the next session start with). The panel scrolls its cards sideways itself (wheel included); the inserts have their own scrollbar. A track that is in two rows shows the panel in both. A track that cannot have modulators, or is disabled, shows no panel; neither does a hidden track or a track in a collapsed folder, unless it is the one selected in Cubase (its inserts keep working). The Lower Zone shows no modulators (too little room).

**Key command.** Settings > Key Commands > Cubays has "Insert Rack - Open / close window": it opens the window, and when the window is already open it sends the cards back to the Lower Zone, like the toolbar's arrow button. It has no default key (Cubays mods cannot set one); bind any key there.

The button at the right end of the toolbar (the arrow, as in Cubase's Modulators zone) opens the Insert Rack in its own window
(titled "Insert Rack - <track name>" with the name of the selected row's track; its size and position are remembered; only one window).
The button stays lit while the window is open and closes it when pressed again, as do the window's close box and Alt+F4 and the button at the right end of the window's own toolbar (the arrow pointing back, which brings the cards back to the Lower Zone); the
core closes it with the project. The window shows all the rows with horizontal scrolling and middle-button drag, and does
no automatic sizing: no Lower Zone height requests, plug-ins keep the size they have, and what does not fit is cut off (the rows scroll vertically when they do not fit). Keys that the Insert Rack does not use (Space, Ctrl+Z, key commands) go on to Cubase; while a search field
has the focus it keeps its keys.

One view at a time owns the cards and the embedded GUIs: the window's while it is open, else the Lower Zone's. The Lower Zone then
shows "Opened in a window" with a window icon (click: the window comes to the front) and a **Bring back** button (it closes the window); the embedded GUIs the window had come back to the
Lower Zone when it closes (not when the project closes: the old project's embedded GUIs are not brought back). With several projects open and no window, the cards belong to the active project's Lower Zone; the Lower Zone of
each other project shows only "Shown in the active project" (no icon, no button). While the window is open, every project's Lower Zone shows "Opened in a window", the icon and **Bring back**.

| Gesture | Effect |
|---|---|
| Drag a row up/down | change value (Shift = fine) |
| Double-click a row | reset to the plugin's default |
| Ctrl + wheel on a row | step the value |
| Wheel on the list | scroll parameters |
| Shift + wheel, wheel on a card header, or drag the bottom bar | scroll the chain horizontally |

Edits go through Cubase's own component handler, so they write automation in Write mode,
land in the undo history and move the plugin's own GUI, exactly like turning the knob in the plugin.

Settings (`%APPDATA%\Cubays\settings\insert-rack.json`):

```json
{ "cardWidth": 250 }
```

## Limits

- VST3 inserts on audio-type channels (audio, instrument, group, FX). MIDI tracks are not shown.
- Plugins without a VST3 edit controller get a card with no parameter list.
- Read-only parameters (meters, gain-reduction readouts) are listed but cannot be edited.
- A VST2 plug-in's GUI cannot be embedded: Ctrl+click on its editor button does nothing. A plain click opens its
  window.
- In the Insert Rack window, while an embedded plug-in GUI has the keyboard focus, Space, Ctrl+Z and key commands
  may stay with the plug-in instead of reaching Cubase. Click in the rack outside the GUI first.

If one of these gets in your way, [open an issue](https://github.com/Cubays/cubays-insert-rack/issues). Fixes are welcome as a pull request; the [contribution guide](https://github.com/Cubays/cubays/blob/main/CONTRIBUTING.md) says what to send.

## Building

Not affiliated with Steinberg. A licensed Cubase is required, and so is Cubays (the mod loader); this repository
contains neither, it builds only the mod. Cubays never touches Cubase's licensing.

Needs Windows x64, Visual Studio 2022 with the C++ workload (MSVC x64) and CMake 3.21 or newer. In an "x64 Native
Tools" prompt (or any shell where `cl` and `nmake` work):

```
cmake -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
```

The staged mod folder (`mod.json`, `insert-rack.dll`, `CHANGELOG.md`, `CHANGELOG.zh-CN.md`) and `insert-rack-1.2.1.zip` come out in `dist\`. To install, copy
`dist\insert-rack` to `%APPDATA%\Cubays\mods\insert-rack`, or use Cubays' "Install .zip". The mod is built against the Cubays mod
SDK in `sdk/` (MIT); `sdk/CUBAYS_VERSION` names the Cubays version that copy came from. The guide for mod authors is `sdk/docs/MODS.md` (task index: `sdk/docs/API-INDEX.md`).
