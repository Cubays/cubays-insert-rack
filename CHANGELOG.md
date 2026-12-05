English | [简体中文](CHANGELOG.zh-CN.md)

# Changelog

## 0.8.0 - 2026-12-04

### Added
- Open a drawer of track Quick Controls under each row of the Insert Rack window with the QC button on the row's header, or "Quick Controls" in its right-click menu: the 8 Quick Controls of the row's track, as in the Inspector's Quick Controls section, for every row's track whether or not it is selected in Cubase; the drawer follows the row when its track changes
- Show in each slot what it controls (the plug-in, or the track for its own channel), the parameter's name and value, and a knob or, for a switch, an on / off button; drag the knob or the value to change it (Shift for fine steps) or step it with Ctrl + wheel, which writes automation in Write mode like the Inspector's knob
- Assign a slot with Cubase's own learn: click an empty slot's plus, or the drawer's Learn button, then touch a parameter of the track (in an embedded plug-in GUI, on a card, or in Cubase); the slot's name opens Learn and Clear, and the trash can clears all slots after a question
- Switch off a learn started in the drawer when you edit a slot, close the drawer, the row or the window, or when the row's track changes

### Changed
- Needs Cubays 0.8.0 for the drawer; on an older core the rows have no QC button. The Lower Zone has no drawer (too little room) and the QC / Modulations row under embedded GUIs is unchanged

## 0.7.2 - 2026-12-04

### Added
- Add the key command "Insert Rack - Open / close window" to Cubase's Key Commands (category Cubays): it opens the window, and goes back to the Lower Zone when the window is open; it has no default key, bind one in Settings > Key Commands
- Delete a row from the right-click menu on its header ("Delete row"); the header's cross now lights up when the pointer is over it, and its tooltip says "Delete row"

## 0.7.1 - 2026-12-04

### Changed
- Show the rows, their headers and the add-row button in the Insert Rack window only: the Lower Zone shows the row that follows the selection, as before 0.7.0
- Keep the window's other rows (their tracks) when the window goes back to the Lower Zone, and show them again the next time the window opens; their embedded plug-in GUIs close with the window and come back when it reopens

## 0.7.0 - 2026-12-04

### Added
- Show the cards in several rows, one track per row, in the Lower Zone and in the Insert Rack window: a "+ add row" button under the last row adds a row for the selected track, each row has a header on the left (track name, track colour, row number) and a close box (not on the last remaining row)
- Let one row follow Cubase's track selection (its header is highlighted) while the other rows stay on their tracks, with their embedded plug-in GUIs; a click on another row's header hands the following to it, and that row keeps its track until you select another track in Cubase
- Show the cards of a track in two rows at once: the plug-in GUI is embedded in the first of them, the other row says "Open in row N" where the GUI would be
- Show "Track disabled" in the row of a disabled track and its cards again when the track is enabled; close the row of a deleted track
- Scroll the rows vertically in the Lower Zone (wheel, scrollbar, middle-button drag); make the window taller to see more of them
- Keep the rows across track switches, Lower Zone and window moves, and closing and reopening the window; closing or switching the project goes back to one row

### Changed
- Keep the cards of a row a little lower than the Lower Zone leaves room for, so one row and the add button fit without scrolling
- Needs a core with the track API (0.7.0) for rows; on an older core the rack stays one row following the selection, as before

## 0.6.3 - 2026-12-04

### Changed
- Keep a card folded when you embed its plug-in GUI: the GUI sits right beside the narrow strip, in the Lower Zone and in the window
- Keep the embedded GUI open when you fold its card, and when you unfold it the card body comes back between the header and the GUI

## 0.6.2 - 2026-12-04

### Changed
- Start cards folded by default; turn off "Cards start folded" in Settings > Mods to keep them unfolded

## 0.6.1 - 2026-12-04

### Changed
- Redraw the card body like the Modulators zone: the tool row sits on the card, each Quick Control slot is its own rounded cell (an empty slot is a large plus that opens the parameter list), the parameter list is one rounded cell, and every card except an embed is as tall as a Quick Controls card
- Give the Insert Rack window the darker Modulators window ground, start its cards right under the toolbar line, and add a button at the right end of its toolbar (arrow pointing back) that brings the cards back to the Lower Zone

## 0.6.0 - 2026-12-04

### Changed
- Move the editor and plug-in chooser buttons of a folded card to the top of its strip, under power and bypass
- Make a card in Quick Controls view only as tall as its controls, instead of as tall as the Lower Zone or window
- Fold and unfold a card only with its arrow button; a click on its name no longer does

### Added
- Select cards by clicking their names (also on a folded strip), in the Lower Zone and in the window: a click selects that card only, Ctrl+click adds or removes it, Shift+click selects every card from the last clicked one; the selection stays while you use the buttons of the cards, and a click anywhere else in the rack or a track change clears it
- Apply power, bypass and fold to every selected card at once when you press the button of a card in a selection of two or more cards

## 0.5.0 - 2026-12-03

### Added
- Fold a card with the chevron at the left end of its header into a narrow strip that shows its name bottom to top, power, bypass, the editor button and the plug-in chooser; a click on its chevron or name part unfolds it (power, bypass, the editor button and the chooser do their own work; a low strip drops the chooser, the editor button, bypass and power in that order, keeping the chevron), and Ctrl+click on its editor button unfolds the card and embeds the plug-in GUI there
- Folding a card closes its embedded GUI and unfolding brings it back; a card keeps its fold state across track switches, until the project changes
- Add the setting "Cards start folded" (Settings > Mods > Insert Rack) for the cards you have not folded or unfolded yourself
- Open the Insert Rack in its own window with the arrow button at the right end of the toolbar, as with Cubase's Modulators zone: the window is titled "Insert Rack - <track name>" and follows the selected track, remembers its size and position, shows one row of cards with horizontal scrolling and middle-button drag, and leaves the size to you (no automatic height changes, no shrinking of plug-ins; what does not fit is cut off)
- Embed plug-in GUIs in the window while it is open, with the Lower Zone showing "Opened in a window" and a **Bring back** button; the button stays lit while the window is open and closes it when pressed again, and closing the window by its close box, Alt+F4 or by closing the project brings the cards back to the Lower Zone (the embedded GUIs too, except when the project closes: the old project's are not brought back); with several projects open only the active project's Lower Zone view owns the cards (also while its tab is not the shown one), the others say "Shown in another project window"
- Pass keys that the Insert Rack does not use (such as Space and Ctrl+Z) from the window to Cubase; typing in a search field keeps its keys
- Show a plug-in's GUI in its card again as soon as the plug-in's dialog closes, when the GUI could not move between the Lower Zone and the window while that dialog was open

## 0.4.0 - 2026-11-28

### Changed
- Show each card's Quick Controls instead of the raw parameter list by default; the new [QC | List] switch at the right end of a card's tool row changes one card, and "Default view" in the settings menu changes the default
- Open the Modulation Connections of an embedded plug-in in the same row under the card's top bar, as Cubase's own view in a child window (Cubase's own drawer, not a popup); it and the Quick Controls strip replace each other, as Cubase's plug-in window does
- Open an embedded plug-in's Quick Controls as a strip between the card's top bar and the plug-in GUI, as in Cubase's own plug-in window, instead of a loose Cubase popup floating over the cards

### Added
- Show the plug-in's own 8 Quick Controls on each card in 2 columns x 4 rows, shared with Cubase's QC strip, Focus QC and MIDI Remote, so a change made in either place shows in the other
- Pick the parameter of a slot from a name dropdown that lists the plug-in's parameters, or choose "(none)" to empty the slot
- Learn a slot by touching a control in the plug-in's embedded GUI; the selection moves on to the next slot and Esc or the Learn button ends it
- Add the Get Default QCs from Plug-in and Remove All QC Assignments buttons next to Learn; Remove All asks before it clears the slots
- Drag a slot's knob or its value line to change the parameter, or hold Ctrl and turn the mouse wheel over it; a discrete parameter shows Cubase's down-arrow button and opens its list of steps
- Keys while learning: Esc ends it, Tab and the arrow keys move the selected slot, Delete or Backspace empties it (a focused search field keeps its own keys)
- Drag with the middle mouse button to pan the card row, and the parameter list or embedded plug-in area under the pointer where it scrolls; over a plug-in's own GUI or the Modulations drawer the middle button goes to them, not to the pan
