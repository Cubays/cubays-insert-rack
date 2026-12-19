// Insert Rack — Cubays example mod.
// A Lower Zone tab showing the selected track's insert chain left-to-right in the
// layout of Cubase 16's Modulators zone: a toolbar with the track name and settings button,
// then one card per plugin (on / bypass, "N: name" banner, open editor, plug-in selector)
// with a search box and the plugin's parameter list. Ctrl+click on a slot's e button embeds
// that plug-in's GUI as a card right after its parameter card, with a top bar modelled on
// Cubase's own plug-in window (VSTFxHeader). Every run of empty slots gets a narrow
// "Slot N" tile with a plus that opens Cubase's own plug-in selector for that slot.
// Edits go through Cubase's component handler (automation + undo).
// Since 0.4.0 the parameter area of a card shows the plug-in's own Quick Controls (the 8 slots Cubase's QC strip,
// Focus QC and MIDI Remote share) by default, with a [QC | List] switch per card; an embedded card has the QC
// strip of Cubase's own plug-in window, drawn by the mod between its top bar and the plug-in GUI.
// Since 0.7.0 the cards sit in rows, one track per row (core 0.7.0 track API: trackList / trackInfo / trackWatch): a row has a
// header (track name, track colour, close), the selected row follows Cubase's track selection and the others keep their track,
// a "+ add row" button under the last row adds one; the window scrolls vertically, without the API there is one row as before.
// Since 0.10.0 the drawer has the Inspector header's other buttons (core 0.11.0 trackQcHeader): Get Default QCs from Plug-in (only where the track has
// factory Quick Controls), Read all | Write all as the Inspector's joined pair, in a column under Learn; the tooltips are Cubase's own strings.
// Since 0.15.0 the drawer's first row is the Inspector header's Quick Controls power button (QCActive, one global value: every drawer and
// the Inspector follow) next to Learn; without core trackQcHeader it is not there.
// Since 0.13.0 each row of the window shows its track's modulators after the insert cards as Cubase's own Modulators panel (core 0.14.0
// trackModPanel: toolbar, cards with their GUIs, add, menus, reorder, connections, learn, all Cubase's), pinned to the row's track, behind a
// thin divider or under the inserts (0.9.0 to 0.12.0 drew modulator cards of their own; the Lower Zone has none of it: too little room).
// Since 0.8.0 each row of the window has a drawer of its track's own 8 Quick Controls (the Inspector's; core 0.8.0 trackQc*) under its
// cards, opened by the row header's QC button or its right-click menu (the Lower Zone has no drawer: too little room).
// Since 0.7.2 a key command (mod.json `commands`) opens / closes the window, and a row is deleted with the header's x or its right-click menu.
// Since 0.7.1 only the window shows rows: the Lower Zone shows the following row alone (no header, no button), and the window's other
// rows keep their tracks while it is closed (the model builds the following row only, applyOwnership builds all of them on open).
// Since 0.6.1 the card body is drawn like the Modulators zone (tool row on the card, one rounded cell per Quick Control slot, empty slots are a plus).
// Since 0.6.0 a click on a card's name selects it (Ctrl adds, Shift ranges) and power / bypass / fold act on the whole selection.
// Since 0.5.0 a card folds to a strip, and the toolbar's arrow button opens the rack in an editor window of the core
// (one view owns the cards and embeds at a time: the window's while it is open, else the Lower Zone's).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <map>
#include <unordered_map>
#include <set>
#include <string>
#include <vector>
#include <cubays/cubays.h>

namespace {

const CuHost* H = nullptr;
constexpr const char* kVersion = "1.2.0";   // mod.json "version"

// ---- layout constants (DIPs), from modulators.xml (one skin unit = 25 px) -------
// Measured against Cubase 16.0.5's Modulators zone at 100 % scale. The canvas origin is the
// zone content box (7 px inside the zone frame), so the toolbar starts at (0, 0).
constexpr float kU = 25;            // toolbar row, card header row and its buttons
constexpr float kBarTop = 0;        // toolbar row: track field 225 x 25
constexpr float kBarH = 25;
constexpr float kFieldW = 225;      // Cubase's pin + track selector (9 u); the pin is not drawn
constexpr float kDivY = 29;         // 1 px divider line in the 6 px band under the toolbar (y 25-30)
constexpr float kAreaTop = kDivY + 2;   // cards fill the height below the band
constexpr float kMargin = 0;        // the first card starts at x 0
constexpr float kCardGap = 15;      // gap between cards (slot list flow gap)
constexpr float kFrame = 2;         // card frame
constexpr float kPad = 5;           // card content inset (frame 2 + padding 3) and vertical gap
constexpr float kBodyW = 282;       // modulator plug-in panel width (minimum auto-width)
constexpr float kMaxBodyW = 420;    // auto-width cap
constexpr float kAddW = 73;         // empty "Slot N" tile
constexpr float kRowH = 25;         // parameter row, one line (ours)
constexpr float kScrollW = 4;       // parameter list overlay scrollbar thickness
constexpr float kHBarH = 12;        // card row h-scrollbar height (Cubase project-window h-scrollbar)
constexpr float kHArrowW = 16;      // width of each arrow hit area at the ends of the h-scrollbar
constexpr float kVBarW = 12;        // embedded card inner v-scrollbar width (Cubase project-window scrollbar)
constexpr float kVArrowH = 16;      // height of each arrow hit area at the ends of the inner v-scrollbar
constexpr float kFadeMs = 250;      // overlay scrollbar fade 1.0 -> 0.3 (skin scrollbar-animation-time)
constexpr float kKnobR = 9;
constexpr float kRowGap = 6;        // gap between parameter name and value
constexpr float kRowRightPad = 2 + kScrollW + 8;   // the overlay scrollbar (2 from the edge) + a gap before the value
constexpr float kRowChromeW = 5 + 2 * kKnobR + 6 + kRowRightPad;   // left pad + knob + knob gap + right pad
constexpr float kMinNameW = 60;     // minimum name width kept when a row is too narrow for both
constexpr float kFoldW = kU + 2 * kPad;   // a folded card: the 25 wide state cell inside the card frame
constexpr float kFoldBtnW = 20;     // the fold chevron cell at the left end of a card's header (Cubase's section chevron column)
constexpr float kBtnGap = 5;        // gap between toolbar buttons (def.tb.cs.sp)
constexpr float kPhGap = 10;        // placeholder: text to button
constexpr float kWindowGlyph = 12;  // "open in window" arrow, font size (calibrated against Cubase's arrowTopRightIcon%75)

// Rows (0.7.0): a header column on the left of each row, the rows stacked under the toolbar band, the add button under the last.
constexpr float kHdrW = 108;        // a row's header: colour stripe, track name, row number, close
constexpr float kHdrGap = 8;        // header to its first card
constexpr float kRowsGap = 6;       // between two rows' frames
constexpr float kRowPad = 5;        // a row's frame (window): 1 px line + 4 gap; the header, the cards and the drawer stand this far inside it
constexpr float kGroupPad = 4;      // the frame around an embedded insert's card and its GUI (0.14.0): 1 px line + 3 gap all round
constexpr float kGroupGap = 8;      // inside that frame: the card to its GUI
constexpr float kRowMinH = 64;      // a row without cards (a message in it) when it is not the only one
constexpr float kAddGap = 6;        // last row to the add button
constexpr float kAddBlockH = kU + kAddGap;   // what the add button takes under the last row
constexpr float kNoteW = 190;       // "open in row N": where the embed would be
constexpr float kHdrClose = 16;     // the header's close box
constexpr float kHdrQcW = 30;       // the header's QC button (the track Quick Controls drawer), right of the row number
constexpr float kTqcGap = 6;        // a row's cards to its track Quick Controls drawer
constexpr float kTqcPairExtra = 25;  // one cell wider with the R | W pair (core 0.11.0), so the slots keep their pitch
constexpr float kTqcMaxW = 774;     // the drawer at Cubase's strip slot pitch of 92: 34.4 + 8 x 92 - 3.2 + 6.4
constexpr float kTqcCapH = 14;      // a drawer slot's top line: what it drives (an insert, the instrument, the track's channel)

// Track modulators (0.13.0): after a row's insert cards a thin divider and Cubase's Modulators panel of the row's track (the window only).
constexpr float kModDivW = 14;      // the divider: a line, the label standing on its end, a line (rack-modulators-demo.html .mdiv)
constexpr float kModDivGap = 8;     // between the divider and the panel beside it (the cards' own gap is 15)
constexpr float kModDivGrab = 4;    // the divider's grab area reaches this far past its 14 px each side (into the gaps; the cards are clipped before them)
constexpr float kMinInsW = 120;     // the narrowest the inserts' side of the divider gets (the dragged divider stops there)
constexpr float kMinModW = 320;     // the narrowest the modulators' side gets: one of the panel's cards and its scroll bar
constexpr float kModWantW = 640;    // what the panel asks for when the divider is automatic: two of its cards
constexpr float kModPanelH = 350;   // the panel's height (Cubase's Lower Zone gives it 350)

// Embedded plug-in card top bar metrics (DIPs), measured from Cubase 16 VSTFxHeader
// (common.xml + a reference capture at 1.5x: 42 px bar = 28 DIP, 27 px buttons = 18 DIP).
constexpr float kEmbedTopBarH = 28;
constexpr float kEmbedBtnW = 25;
constexpr float kEmbedSmallBtnW = 18;      // Side-Chain setup, Preset menu, QC Lock, QC Focus indicator
constexpr float kEmbedStepBtnW = 19;       // Preset prev / next steppers
constexpr float kEmbedPresetFieldW = 97;   // Natural preset name field width (common.xml: 97x18)
constexpr float kEmbedPresetMinFieldW = 36;
constexpr float kEmbedMidiPadL = 3;        // common.xml: inputMidiSignal 3,2,15,15
constexpr float kEmbedMidiW = 15;
constexpr float kEmbedBtnH = 18;
constexpr float kEmbedBarPadX = 4;
constexpr float kEmbedBarPadY = 5;  // (28 - 18) / 2
constexpr float kEmbedGroupGap = 4;
constexpr float kEmbedVChrome = 2 * kPad + kEmbedTopBarH;   // top pad 5 + bar 28 + bottom pad 5 = 38 DIP
// Host resize border of a resizable plug-in (canResize=1): its right edge, bottom edge and bottom-right corner, outside
// its own window (its clicks stay its own), like the frame of Cubase's floating plug-in window.
constexpr float kGripOut = kPad + 4;       // band beyond the plug-in's edge: the card padding and 4 into the gap / below
constexpr float kGripCorner = 16;          // the corner reaches this far along each edge
constexpr float kEmbedMinInnerW = 3 * kEmbedBtnW + 2 * kEmbedBarPadX + 2 * kEmbedGroupGap;

// Settings menu metrics (Cubase command menu)
constexpr float kMenuRowH = 25;
constexpr float kMenuPadY = 4;

// Quick Controls (DIPs). The tool row is the fixed 19 px row at the top of the parameter area, in both modes.
constexpr float kToolH = 19;        // the embed strip's buttons (Cubase's drawer: 25 x 18.4)
constexpr float kCardToolH = kU;    // a card's tool row sits on the card at the header buttons' height
constexpr float kToolGap = 5;       // between the tool row and what is under it
constexpr float kCardTopWin = 1;    // the window: cards start this far under the toolbar band (Modulators' window: y 32)
constexpr float kCardTopZone = 12;  // the Lower Zone: spare height above the row, at most this much (Modulators: cards at y 43 of 350, 12 under y 31)
constexpr float kQcBtnW = 25;       // Learn / Get defaults / Remove all, one 25 x 19 cell each
constexpr float kQcSlotH = 52;      // one slot of the card: knob left, two-line box right
constexpr float kQcSlotMinH = 40;
constexpr float kQcSlotGap = 6;
constexpr float kQcBoxH = 38;       // the box: name line over value line, 19 each
constexpr float kQcKnobR = 14;
constexpr float kQcStripH = 110;    // Cubase's QC drawer height (common.xml min-size 0,110)
constexpr float kModDrawerH = 150;   // Cubase's Modulation Connections drawer: its window grows 525 -> 712 px at 125 % = 149.6 DIP
constexpr float kQcStripMinInnerW = 372;   // the strip is not drawn narrower than this: 8 slots of 42 + the buttons (the track drawer, with its R | W pair, gets about 35.5 per slot)
constexpr float kDdRowH = 22;       // name dropdown
constexpr float kDdPadY = 4;
constexpr int   kDdMaxRows = 10;
constexpr float kDdMinW = 170;
constexpr float kDdMaxW = 280;
constexpr float kDdBarW = 4;

// Steinberg::Vst::ParameterInfo::ParameterFlags
constexpr int kParamReadOnly = 1 << 1;
constexpr int kParamHidden = 1 << 4;
constexpr int kParamProgramChange = 1 << 15;
constexpr int kParamBypass = 1 << 16;

// ---- strings (Cubase's language) -----------------------------------------------------
bool zh()
{
    if (!CU_HOST_HAS_FN(H, uiLanguage)) return false;
    const char* l = H->uiLanguage();
    return l && !strcmp(l, "zh");
}
const char* T(const char* en, const char* cn) { return zh() ? cn : en; }

bool editorApi()
{
    return CU_HOST_HAS_FN(H, insertEditorShown) && CU_HOST_HAS_FN(H, showInsertEditor);
}

bool canAdd()
{
    return CU_HOST_HAS_FN(H, insertOpenSelector);
}

// The track API of core 0.7.0: several rows, each on its own track. Without it there is one row, no header, no add button.
bool rowsApi()
{
    return CU_HOST_HAS_FN(H, trackList) && CU_HOST_HAS_FN(H, trackInfo) && CU_HOST_HAS_FN(H, trackWatch);
}
// Rows (the headers, the add-row button, the vertical scroll) are the Insert Rack window's: the Lower Zone shows the row that follows
// the selection and nothing else, laid out like the 0.6.3 rack. The Lower Zone views are placeholders while the window is open, so
// "a window exists" is the same as "the view being laid out is the window".
bool rowsUi();
float rowsPad() { return rowsUi() ? kRowPad : 0.f; }               // the window: each row stands in a frame this thick (the Lower Zone has no rows)
float rowsInset() { return rowsUi() ? kRowPad + kHdrW + kHdrGap : 0.f; }   // where the cards of a row start (the header is left of it)
float addBlockH() { return rowsUi() ? kAddBlockH : 0.f; }

// The track's Modulators panel of core 0.14.0 (Cubase's own, trackModPanel; modulatorCount of core 0.10.0 says which tracks have modulators).
// Without it (an older core) the rows show no modulators. They are the window's: the Lower Zone has no room for them.
bool modApi()
{
    return rowsApi() && CU_HOST_HAS_FN(H, modulatorCount) && CU_HOST_HAS_FN(H, trackModPanel);
}
bool modUi() { return modApi() && rowsUi(); }

bool embedApi()
{
    return CU_HOST_HAS_FN(H, canvasVisible) &&
           CU_HOST_HAS_FN(H, embedOpen) &&
           CU_HOST_HAS_FN(H, embedClose) &&
           CU_HOST_HAS_FN(H, embedSetBounds) &&
           CU_HOST_HAS_FN(H, embedSetVisible) &&
           CU_HOST_HAS_FN(H, embedGetInfo) &&
           CU_HOST_HAS_FN(H, embedCheckSize) &&
           CU_HOST_HAS_FN(H, embedResize);
}

bool zoneHeightApi()
{
    return CU_HOST_HAS_FN(H, zoneHeightRequest) &&
           CU_HOST_HAS_FN(H, zoneHeightUpdate) &&
           CU_HOST_HAS_FN(H, zoneHeightRelease) &&
           CU_HOST_HAS_FN(H, zoneHeightInfo);
}

bool flexApi()
{
    return CU_HOST_HAS_FN(H, canvasVisible) &&
           CU_HOST_HAS_FN(H, zoneHeightRequestFlex) &&
           CU_HOST_HAS_FN(H, zoneHeightUpdateFlex) &&
           CU_HOST_HAS_FN(H, zoneHeightRelease);
}

bool visApi()
{
    return CU_HOST_HAS_FN(H, canvasSetVisibilityCallback);
}

bool topbarApi()
{
    return CU_HOST_HAS_FN(H, insertTopbarState) &&
           CU_HOST_HAS_FN(H, setInsertReadEnabled) &&
           CU_HOST_HAS_FN(H, setInsertWriteEnabled) &&
           CU_HOST_HAS_FN(H, setInsertAB) &&
           CU_HOST_HAS_FN(H, insertCopyAB) &&
           CU_HOST_HAS_FN(H, setInsertSidechainActive) &&
           CU_HOST_HAS_FN(H, insertOpenSidechainSetup) &&
           CU_HOST_HAS_FN(H, insertPresetName) &&
           CU_HOST_HAS_FN(H, insertStepPreset) &&
           CU_HOST_HAS_FN(H, insertOpenPresetBrowser) &&
           CU_HOST_HAS_FN(H, insertOpenPresetMenu) &&
           CU_HOST_HAS_FN(H, insertOpenFunctionsMenu) &&
           CU_HOST_HAS_FN(H, insertToggleModulations) &&
           CU_HOST_HAS_FN(H, insertToggleQuickControls) &&
           CU_HOST_HAS_FN(H, setInsertQcFocusLock) &&
           CU_HOST_HAS_FN(H, insertOpenQcFocusLockMenu) &&
           CU_HOST_HAS_FN(H, insertQcFocusLockedName);
}

bool tooltipApi()
{
    return CU_HOST_HAS_FN(H, canvasSetTooltip);
}

// The plug-in's own Quick Controls (core 0.1.0 + QC layer): without them every card stays a parameter list.
bool qcApi()
{
    return CU_HOST_HAS_FN(H, insertQcRead) &&
           CU_HOST_HAS_FN(H, insertQcAssign) &&
           CU_HOST_HAS_FN(H, insertQcClear) &&
           CU_HOST_HAS_FN(H, insertQcGetDefaults) &&
           CU_HOST_HAS_FN(H, insertQcRemoveAll) &&
           CU_HOST_HAS_FN(H, insertQcLearn) &&
           CU_HOST_HAS_FN(H, insertQcLearnPoll);
}

// The track's own Quick Controls (core 0.8.0: the Inspector's 8, for the selected or a watched track): without them no drawer.
// Assignments are made by Cubase's own learn (trackQcLearn); without it the drawer reads, edits and clears.
bool tqcApi()
{
    return rowsApi() && CU_HOST_HAS_FN(H, trackQcRead) && CU_HOST_HAS_FN(H, trackQcClear) && CU_HOST_HAS_FN(H, trackQcEdit);
}
bool tqcLearnApi() { return tqcApi() && CU_HOST_HAS_FN(H, trackQcLearn); }
// The Inspector header's Read all / Write all / Get Default QCs from Plug-in (core 0.11.0): without it the drawer has Learn and Remove all only.
bool tqcHeaderApi() { return tqcApi() && CU_HOST_HAS_FN(H, trackQcHeader); }
float tqcDrawerW() { return kTqcMaxW + (tqcHeaderApi() ? kTqcPairExtra : 0.f); }   // the header's R | W pair is two cells wide: the slots start further right

// Cubase's Modulation Connections view in a child window under the card's top bar (core 0.5.0): without it the cell does nothing.
bool modDrawerApi()
{
    return embedApi() &&
           CU_HOST_HAS_FN(H, insertModDrawerSet) &&
           CU_HOST_HAS_FN(H, insertModDrawerClose) &&
           CU_HOST_HAS_FN(H, insertModDrawerOpen);
}

std::string trCubase(const char* en, const char* zhFallback)
{
    if (!en || !*en) return {};
    if (CU_HOST_HAS_FN(H, cubaseTranslate)) {
        char buf[512]{};
        H->cubaseTranslate(en, buf, sizeof buf);
        if (buf[0] && strcmp(buf, en) != 0) return buf;
    }
    return T(en, zhFallback ? zhFallback : en);
}

// Cubase's tooltip of the trash button in both QC drawers (the plug-in strip's and the track drawer's), one fallback for both.
std::string trRemoveAllQc() { return trCubase("Remove All QC Assignments", "移除所有快速控制分配"); }

std::string replaceFmtS(std::string fmt, const std::string& arg)
{
    size_t pos = fmt.find("%s");
    if (pos != std::string::npos) fmt.replace(pos, 2, arg);
    return fmt;
}

// Roles added after the first core (CU_COL_BUTTON...) come back magenta from an older core;
// they fall back to the overlay Cubase draws them with (cuOverlay on the surface behind).
constexpr CuColor kMissing = 0xFFFF00FFu;
CuColor col(CuColorRole r) { return H->styleColor(r); }
CuColor colOr(CuColorRole r, CuColor fallback)
{
    CuColor c = H->styleColor(r);
    return c == kMissing ? fallback : c;
}
bool livePalette() { return H->styleColor(CU_COL_DIVIDER) != kMissing; }   // style pass 1 core or later
CuColor onCard(CuColor ink, float a) { return cuOverlay(col(CU_COL_PANEL), ink, a); }
// The scene foreground: white in the dark theme, black in light mode (text darker than the zone),
// so overlays stay readable on any Appearance setting (same test as the host tab's ink()).
bool isLightTheme() { return ((col(CU_COL_TEXT) >> 8) & 255u) < ((col(CU_COL_BACKGROUND) >> 8) & 255u); }
CuColor fg() { return isLightTheme() ? CU_BLACK : CU_WHITE; }
CuColor bgInk() { return isLightTheme() ? CU_WHITE : CU_BLACK; }
CuColor buttonFill()   { return colOr(CU_COL_BUTTON, onCard(fg(), .15f)); }
CuColor buttonBorder() { return colOr(CU_COL_BUTTON_BORDER, onCard(fg(), .25f)); }
CuColor buttonZone()   { return colOr(CU_COL_BUTTON_ZONE, cuOverlay(col(CU_COL_BACKGROUND), fg(), .15f)); }
CuColor fieldDeep()    { return colOr(CU_COL_FIELD_DEEP, onCard(CU_BLACK, .25f)); }
CuColor bannerEdge()   { return colOr(CU_COL_BANNER_EDGE, onCard(CU_BLACK, .40f)); }
CuColor divider()      { return colOr(CU_COL_DIVIDER, cuOverlay(col(CU_COL_BACKGROUND), fg(), .25f)); }
CuColor glyph()        { return colOr(CU_COL_GLYPH, cuOverlay(buttonFill(), fg(), .80f)); }
CuColor scrollTrack()  { return colOr(CU_COL_SCROLLBAR_TRACK, divider()); }
CuColor selection()    { return colOr(CU_COL_SELECTION, cuOverlay(col(CU_COL_BACKGROUND), fg(), .30f)); }
CuColor selectionBorder() { return colOr(CU_COL_SELECTION_BORDER, cuOverlay(col(CU_COL_BACKGROUND), fg(), .40f)); }
CuColor popupBorder()  { return colOr(CU_COL_POPUP_BORDER, cuOverlay(col(CU_COL_BACKGROUND), fg(), .10f)); }   // the outline of Cubase's framed panels (section headers, palette popups)
// Cubase ZoneRendererHoverState (palette[8] = #8C8C8C @ 0.40 alpha; skin.srf delegates
// insert:plugin+controls to C++; pixel-verified in a reference capture) + slot border lift on hover.
constexpr CuColor kSlotHover = 0xFF8C8C8Cu;
CuColor withAlpha(CuColor c, float a) { return (c & 0x00FFFFFFu) | ((CuColor)(a * 255.f + .5f) << 24); }

ULONGLONG nowMs() { return GetTickCount64(); }

std::string lower(std::string s)
{
    for (auto& c : s) if ((unsigned char)c < 0x80) c = (char)std::tolower((unsigned char)c);
    return s;
}

// ---- mod settings (persisted in %APPDATA%\Cubays\settings\insert-rack.json) ----------
struct Settings {
    bool reembedOnTrackSwitch = true;   // default on
    bool reembedOnTabSwitch = true;     // default on (Lower Zone tabs & sub-tabs)
    bool reopenCubaseWindow = true;     // default reopen (true = reopen if was open; false = just close)
    bool defaultQc = true;              // default parameter view of a card: Quick Controls (false: parameter list)
    bool startFolded = true;            // cards without a state of their own start folded (mod.json "settings")
    bool modBelow = false;              // new rows put their modulators in a row under the inserts (the last choice made with a row's Mod button)
    bool alwaysOnTop = true;            // Insert Rack window stays above Cubase's windows (default on, like Cubase's plug-in windows)
    float splitW = 0;                   // the divider the user dragged: the width of the inserts' side, DIPs from the row headers (0: automatic)
} S;

constexpr const char* kSetReembedTrack = "reembedOnTrackSwitch";
constexpr const char* kSetReembedTab   = "reembedOnTabSwitch";
constexpr const char* kSetReopenWin    = "reopenCubaseWindow";
constexpr const char* kSetDefaultView  = "defaultView";       // "qc" (default) or "list"
constexpr const char* kSetStartFolded  = "startFolded";        // declared in mod.json: Settings > Mods
constexpr const char* kSetModBelow     = "modulatorsBelow";    // the last placement chosen: new rows and the next session start with it
constexpr const char* kSetAlwaysOnTop  = "alwaysOnTop";        // Insert Rack window Always on Top (default on)
constexpr const char* kSetSplitW       = "dividerX";           // the dragged divider (the window's, kept across restarts); absent: automatic

bool parseBoolSetting(const char* key, bool defVal)
{
    if (!H || !H->settingGet) return defVal;
    char buf[64]{};
    if (H->settingGet(H, key, buf, sizeof buf) <= 0) return defVal;
    std::string v = lower(buf);
    while (!v.empty() && std::isspace((unsigned char)v.front())) v.erase(v.begin());
    while (!v.empty() && std::isspace((unsigned char)v.back())) v.pop_back();
    if (v == "0" || v == "false" || v == "off" || v == "no" || v == "close") return false;
    if (v == "1" || v == "true" || v == "on" || v == "yes" || v == "reopen") return true;
    return defVal;
}

void loadSettings()
{
    S.reembedOnTrackSwitch = parseBoolSetting(kSetReembedTrack, true);
    S.reembedOnTabSwitch   = parseBoolSetting(kSetReembedTab, true);
    S.reopenCubaseWindow   = parseBoolSetting(kSetReopenWin, true);
    S.startFolded = parseBoolSetting(kSetStartFolded, true);
    S.alwaysOnTop = parseBoolSetting(kSetAlwaysOnTop, true);
    S.defaultQc = true;
    if (H && H->settingGet) {
        char buf[64]{};
        if (H->settingGet(H, kSetDefaultView, buf, sizeof buf) > 0) {
            std::string v = lower(buf);
            while (!v.empty() && std::isspace((unsigned char)v.front())) v.erase(v.begin());
            while (!v.empty() && std::isspace((unsigned char)v.back())) v.pop_back();
            if (v == "list" || v == "parameters" || v == "params") S.defaultQc = false;
        }
    }
}

// The page reads only the exact forms it writes ("true" / "false", "qc" / "list"); this mod has always read more ("close", "0",
// "params", ...). A value in the old form is stored again in the new one, once at start, so the page shows what the mod uses.
void normalizeStoredSettings()
{
    if (!H || !H->settingGet || !H->settingSet) return;
    auto trimLower = [](const char* raw) {
        std::string v = lower(raw);
        while (!v.empty() && std::isspace((unsigned char)v.front())) v.erase(v.begin());
        while (!v.empty() && std::isspace((unsigned char)v.back())) v.pop_back();
        return v;
    };
    for (const char* key : { kSetReembedTrack, kSetReembedTab, kSetReopenWin, kSetStartFolded, kSetAlwaysOnTop }) {
        char buf[64]{};
        if (H->settingGet(H, key, buf, sizeof buf) <= 0) continue;
        std::string v = trimLower(buf);
        if (v == "true" || v == "false") { if (v != buf) H->settingSet(H, key, v.c_str()); continue; }
        if (v == "0" || v == "off" || v == "no" || v == "close") H->settingSet(H, key, "false");
        else if (v == "1" || v == "on" || v == "yes" || v == "reopen") H->settingSet(H, key, "true");
    }
    char buf[64]{};
    if (H->settingGet(H, kSetDefaultView, buf, sizeof buf) > 0) {
        std::string v = trimLower(buf);
        if (v == "list" || v == "parameters" || v == "params") { if (strcmp(buf, "list") != 0) H->settingSet(H, kSetDefaultView, "list"); }
        else if (v == "qc" && v != buf) H->settingSet(H, kSetDefaultView, "qc");
    }
}

void saveBoolSetting(const char* key, bool v)
{
    if (H && H->settingSet) H->settingSet(H, key, v ? "true" : "false");
}

// Read once when the mod starts (loadSettings runs again on events): the divider's position and the modulators' placement are kept in memory while the mod runs.
void loadSplitW()
{
    S.splitW = 0;
    S.modBelow = parseBoolSetting(kSetModBelow, false);
    if (!H || !H->settingGet) return;
    char buf[64]{};
    if (H->settingGet(H, kSetSplitW, buf, sizeof buf) <= 0) return;
    float w = (float)atof(buf);
    if (w >= kMinInsW && w < 20000.f) S.splitW = w;
}

void saveSplitW()
{
    if (!H || !H->settingSet) return;
    char buf[32];
    if (S.splitW > 0) snprintf(buf, sizeof buf, "%.0f", S.splitW);
    else buf[0] = 0;
    H->settingSet(H, kSetSplitW, buf);
}

void saveDefaultView(bool qc)
{
    if (H && H->settingSet) H->settingSet(H, kSetDefaultView, qc ? "qc" : "list");
}

// ---- shared model (same for every open project window; survives canvas recreate) -----
struct Param {
    CuParamInfo info{};
    double value = 0;
    std::string display;
    std::string lower;        // lowercase title for search
    bool readOnly = false;
    bool valLoaded = false;   // lazy paramGet + paramToString on first visible / QC / sizeCard use
    int index = 0;            // position in the plug-in's parameter list (names the unnamed ones)
};

struct Card {
    CuInsert insert = nullptr;
    CuTrack track = nullptr;  // the track of its row
    int row = 0;              // index into Model::rows
    int pos = 0;              // slot position (0-based), what insertOpenSelector takes
    int item = 0;             // index into Model::items
    std::string name;
    bool active = true, bypassed = false;
    bool editorShown = false; // Cubase's floating plug-in window open
    float bodyW = kBodyW;
    bool paramsLoaded = false; // lazy parameter list load (skipped while folded / QC-only)
    bool sized = false;        // bodyW measured with canvas
    uint64_t paramsGen = 0;    // from g_nextParamsGen whenever params/extra are loaded or reloaded (invalidates CardView::visible cache)
    int  rawParamCount = -1;   // raw H->paramCount(insert) when params were loaded (avoids false mismatches if any paramInfo failed)
    int  coreParamGen = -1;    // last H->paramInfo(insert, CU_PARAM_GENERATION, NULL) seen from core 0.18.0+
    std::vector<Param> params;
    std::vector<Param> extra; // hidden / program-change / bypass parameters: not listed, but a QC slot may point at one
    std::unordered_map<uint32_t, Param*> byId;   // ParamID -> its entry in params / extra (valid until the vectors change)
    bool qcOk = false;        // the last Quick Controls read worked
    int  qcFlags = 0;         // CU_QC_FLAG_*
    CuQcSlot qc[CU_QC_SLOTS]{};
};

// One position in the chain: a plugin card, or a tile for the empty slots first..last.
enum { IK_SLOT = 0, IK_MOD_DIV, IK_MOD_PANEL };   // Item::kind: a card or an empty-slot tile / the modulators' divider / Cubase's Modulators panel
struct Item {
    int card = -1;            // index into Model::cards, -1 = empty-slot tile
    int row = 0;              // index into Model::rows
    int first = 0, last = 0;  // slot positions (0-based)
    bool trailing = false;    // the run after the last plugin
    int kind = IK_SLOT;
};

// Per-track embedded plug-in memory for the current project session only.
// Kept in Model (not View) so it survives Lower Zone tab switches (which destroy & recreate Canvas).
struct RememberedEmbed {
    CuInsert insert = nullptr;
    bool cubaseWindowWasOpen = false;
    bool lost = false;                // the core closed its embed (INSERT_GONE): back with the insert, if the insert comes back
    float userW = 0, userH = 0;       // the size the user gave the GUI (DIP, 0 = none): restored on re-embed, this session only
    int  pos = -1;                    // the slot it sat in (0-based)
    bool waitsEnable = false;         // its track is disabled (Disable Track ends the inserts): when it is enabled the insert now in `pos` takes the embed
};

// One row of the rack: one track. The cards and items of all rows are in Model::cards / Model::items, row after row, each in chain
// order; a row knows its slice.
struct Row {
    int id = 0;               // numbered when made, never reused (names the row in the log; Model::followId)
    CuTrack track = nullptr;
    bool watched = false;     // this row holds one trackWatch count on `track`
    std::string trackName;
    bool hasColor = false;
    CuColor color = 0;        // the track's colour, 0xAARRGGBB
    bool enabled = true;      // the track has a channel (Disable Track takes it away): the row says so instead of showing cards
    // The track's own Quick Controls drawer (0.8.0): open or not (kept across track switches: it shows the row's track), and the 8
    // slots as Cubase answered them at the last read (read again on every tick while it is on screen, and on CU_EVENT_TRACK_QC_CHANGED).
    bool modBelow = S.modBelow;   // 0.12.0: this row's modulators stand in a row under its inserts (window only), not beside them behind the divider
    bool qcOpen = false;
    bool qcOk = false;        // the last read worked (a MIDI or folder track has none)
    int  qcFlags = 0;         // CU_TRACK_QC_FLAG_*
    CuTrackQcSlot qc[CU_QC_SLOTS]{};
    int  qcSel = 0;           // the slot Learn starts on (Cubase's learning slot while it learns)
    bool qcLearnMine = false; // Cubase's learn on this track was switched on here: it goes off with the drawer
    // The Inspector header's values (0.10.0, core trackQcHeader), read with the slots: Read all, Write all, and whether "Get Default QCs
    // from Plug-in" works for this track (instrument tracks; the button is not there otherwise, as in the Inspector).
    bool qcHdrOk = false;
    int  qcReadAll = 0, qcWriteAll = 0;
    bool qcActOk = false;     // the Quick Controls on / off value (one global value for every track) was read
    int  qcActive = 0;
    bool qcDefaults = false;
    bool qcDefaultsKnown = false;   // cached per track (static capability, reset on track/inserts/QC change)
    int firstItem = 0, nItems = 0;
    int firstCard = 0, nCards = 0;
};

struct Model {
    std::vector<Row> rows;    // never empty while the mod runs
    int followId = 0;         // the row that follows Cubase's track selection (the selected row)
    int nextRowId = 1;
    bool syncFollow = true;   // the followed row takes the selected track at the next rebuild (start, project change)
    std::vector<Card> cards;
    std::vector<Item> items;  // chain order
    std::map<CuTrack, std::vector<RememberedEmbed>> remembered;
    bool dirty = true;
    bool needsMeasure = false;
    bool rebuilding = false;
    int token = 0;
    float fixedBodyW = 0;     // > 0 when user set cardWidth, 0 = auto per card
    // Quick Controls UI, per insert, this session; shared by the card and the embed strip of one insert.
    struct QcUi { int sel = 0; bool learning = false; };
    std::map<CuInsert, int> viewMode;      // 0 follows the default, 1 Quick Controls, 2 parameter list
    std::map<CuInsert, QcUi> qcUi;
    std::set<CuInsert> stripOpen;          // embed cards whose QC strip is open (kept across tab switches)
    std::set<CuInsert> modOpen;            // embed cards whose Modulations drawer is open (the drawer is the strip's alternative)
    // Fold state the user chose, per insert while Cubase runs (kept across track and tab switches, like `remembered`; the
    // settings "cards start folded" answers for an insert that has none). One map per track: only the cards of the tracks the
    // rows show are known, so only their entries can be pruned.
    std::map<CuTrack, std::map<CuInsert, bool>> folded;
    // Card selection (clicks on the names), shared by the Lower Zone and the window; the anchor is the last card clicked.
    std::set<CuInsert> selected;
    CuInsert selAnchor = nullptr;
    // Modulators (0.13.0): the rows whose track the core would not show a Modulators panel for (trackModPanel -1: not listed, ...), by row id and
    // track. Such a row shows no modulators until its track changes or the track list does (CU_EVENT_TRACKS_CHANGED).
    std::map<int, CuTrack> panelRefused;
    bool anyTrackSelected = false;   // true when Cubase has a selected track (e.g. MIDI/folder) even though activeTrack() is null
    // Coalesced Ctrl+wheel edit gesture: notches within kWheelEditIdleMs share one beginEdit..endEdit.
    struct WheelEdit {
        bool      active = false;
        bool      tqc = false;
        CuInsert  insert = nullptr;
        uint32_t  paramId = 0;
        CuTrack   tqcTrack = nullptr;
        int       tqcSlot = -1;
        ULONGLONG lastMs = 0;
    } wheel;
} M;

constexpr ULONGLONG kWheelEditIdleMs = 400;

// ---- per-canvas view state ------------------------------------------------
struct CardView {
    std::string search;
    std::string filteredQuery;
    uint64_t    filteredGen = 0;
    bool        filterValid = false;
    std::vector<int> visible; // indices into Card::params after filtering
    float scroll = 0;
    ULONGLONG barUsed = 0;    // last use of the list's overlay scrollbar (starts its fade)
};

uint64_t g_nextParamsGen = 1;

struct EmbedCard {
    CuInsert insert = nullptr;
    CuEmbed  handle = nullptr;
    float    plugW = 0, plugH = 0;       // current DIP size of the GUI
    float    userW = 0, userH = 0;       // the size the user gave it (never enlarged by us; a scalable GUI may be
                                         // shrunk below it for a while and returns to it)
    float    minH = 0;                   // lowest height the GUI accepts (scalable only)
    bool     canResize = false;
    bool     scalable = false;           // resizes continuously (not step-scaled, not at its minimum)
    bool     uniform = false;            // scalable only with its aspect ratio kept
    bool     needClassify = false;       // user size changed: probe scalable / minH again
    bool     cubaseWindowWasOpen = false;
    int      heightToken = 0;            // zoneHeightRequestFlex token
    float    lastNeed = 0.f, lastFloor = 0.f;   // avoids redundant zoneHeightUpdateFlex calls
    float    expectW = 0, expectH = 0;   // size we set ourselves: the plug-in's echo of it is not the user's
    ULONGLONG expectUntil = 0;
    int      resizeFails = 0;            // consecutive failed negotiations for failTarget
    float    failTarget = 0.f;
    ULONGLONG nextTryMs = 0;
    bool     hasTopbar = false;          // true once insertTopbarState succeeded
    CuInsertTopbarState tb{};            // cached VSTFxHeader capabilities & live state
    std::string presetName;              // cached current preset/program name
    std::string qcLockedName;            // cached locked-device name when qcFocusLock == OTHER
    float    innerScrollY = 0.f;         // vertical scroll offset inside card when plugH > availPlugH
    bool     qcStrip = false;            // our QC strip is shown between the top bar and the plug-in GUI
    bool     modDrawer = false;          // Cubase's Modulation Connections view is shown there instead (one drawer at a time)
};

// Middle-button drag: pans the card row (and the list / embedded card under the pointer where it scrolls vertically)
struct Pan {
    bool on = false;
    CuPoint start{};
    float   hscroll0 = 0;
    float   vscroll0 = 0;         // the rows' vertical scroll when the drag started (used when no list / embed scrolls with it)
    CuInsert listIns = nullptr;   // a card whose parameter list scrolls with the drag
    float   listScroll0 = 0;
    CuInsert embedIns = nullptr;  // an embedded card whose plug-in area scrolls with the drag
    float   embedScroll0 = 0;
};

struct Drag {
    bool on = false;
    bool hscroll = false;        // dragging the card row's h-scrollbar thumb
    bool divider = false;        // dragging the divider between the inserts and the modulators
    float dividerGrab = 0;       // pointer x minus the divider's left edge when it was pressed
    bool vscroll = false;        // dragging a parameter list's overlay scrollbar (insert = its card)
    bool embedVScroll = false;   // dragging an embedded card's inner vertical scrollbar thumb
    bool rowsVScroll = false;    // dragging the rows' vertical scrollbar thumb
    int  hbarPart = 0;           // HBAR_LEFT / HBAR_RIGHT pressed while held
    int  embedVBarPart = 0;      // VBAR_UP / VBAR_DOWN pressed while held (insert = its embed)
    int  rowsVBarPart = 0;       // VBAR_UP / VBAR_DOWN of the rows' scrollbar pressed while held
    CuInsert insert = nullptr;   // identity of the open edit or scrollbar target
    uint32_t paramId = 0;
    float start = 0;
    double startValue = 0;
    bool  began = false;         // true once paramBeginEdit / trackQcEdit(BEGIN) has been sent (lazy start)
    bool  shift = false;         // Shift state at the last drag step (re-anchors without jumping on modifier change)
    float lastY = 0;             // pointer y of the last drag step
    double curValue = 0;         // clamped continuous drag value at lastY
    float startScroll = 0;
    int   embedGrip = 0;         // EGRIP_* of a host resize border drag (insert = its embed)
    bool  tqc = false;           // a gesture on a track Quick Control (trackQcEdit): tqcTrack's slot tqcSlot
    CuTrack tqcTrack = nullptr;
    int   tqcSlot = -1;
    float startY = 0;
    float startW = 0, startH = 0;
};

enum class RowKind { Card, Tile, Embed, Note, Divider };   // Note: where an embed would be, when its insert is embedded in an earlier row
                                                          // Divider: the modulators' divider (Cubase's panel beside it is not an entry: Layout::panels)
struct RowEntry {
    RowKind  kind = RowKind::Card;
    int      row = 0;            // Model::rows index
    int      itemIdx = -1;       // Model::items index (for Card / Tile)
    int      cardIdx = -1;       // Model::cards index (for Card / Embed)
    CuInsert insert = nullptr;   // for Card / Embed
    float    x = 0, y = 0, w = 0, h = 0;   // content-space x (before hscroll), canvas y
    bool     still = false;      // the divider: stands still (everything else scrolls with View::hscroll)
    float    clipL = 0, clipR = 0;   // where the entry is cut on the left and on the right (canvas x): the row headers / the divider / the rows' right edge
    bool     needVBar = false;   // Embed only: inner vertical scrollbar active
    float    plugViewW = 0, plugViewH = 0; // Embed only: visible plug-in viewport size inside card
    float    topH = kEmbedTopBarH;         // Embed only: top bar + the QC strip when it is open (the plug-in GUI starts under it)
};

struct EmbedTopBarLayout {
    CuRect bar{};
    CuRect power{};
    CuRect bypass{};
    // Left-side VSTFxHeader groups (w == 0 when unavailable or hidden for lack of space)
    CuRect read{};
    CuRect write{};
    CuRect ab{};
    CuRect abCopy{};
    CuRect scActive{};
    CuRect scSetup{};
    CuRect midiLed{};
    CuRect presetField{};
    CuRect presetPrev{};
    CuRect presetNext{};
    CuRect presetMenu{};
    // Right-side VSTFxHeader groups + our Close button
    CuRect functions{};
    CuRect modulations{};
    CuRect qc{};
    CuRect qcLock{};
    CuRect qcFocus{};
    CuRect close{};
};

// What a point hits inside the Quick Controls of a card or of an embed's strip.
enum { QH_NONE = 0, QH_LEARN, QH_DEFAULTS, QH_REMOVE, QH_SLOT, QH_KNOB, QH_NAME, QH_VALUE, QH_READ_ALL, QH_WRITE_ALL, QH_ACTIVE };
struct QcHit {
    int    part = QH_NONE;
    int    slot = -1;
    bool   strip = false;     // the embed's strip, not the card
    CuRect box{};             // QH_NAME: the name box (the dropdown's anchor)
    bool operator==(const QcHit& o) const { return part == o.part && slot == o.slot && strip == o.strip; }
};

struct DdItem {
    std::string label;
    uint32_t    id = 0;           // names: the ParamID (item 0, "(none)", has none); values: the step index
    bool        dim = false;      // "(none)" and unnamed parameters
    bool        tick = false;
};

struct Dropdown {             // the name dropdown of one slot, or the step list of a discrete one (drawn by us, over the cards)
    bool     open = false;
    bool     values = false;  // false: parameter names with "(none)" first; true: the steps of the slot's discrete parameter
    CuInsert ins = nullptr;
    int      slot = 0;
    uint32_t paramId = 0;     // values: the parameter
    std::vector<DdItem> items;
    float    scroll = 0;      // px
    int      hover = -1;      // item index, 0 = "(none)"
    CuRect   rect{};
};

struct Confirm {              // "Do you really want to remove all Quick Control assignments?"
    bool     open = false;
    CuInsert ins = nullptr;
    CuTrack  track = nullptr; // set: the question is about a track's own Quick Controls (its drawer's Clear all), not an insert's
    int      hover = 0;       // 1 yes, 2 no
    CuRect   rect{};
};

struct View {
    CuCanvas canvas = nullptr;
    bool isWindow = false;       // the view in the Insert Rack window (an editor window of the core); false = a Lower Zone view
    bool owner = true;           // this view drives the embeds and shows the cards (see applyOwnership); others show a placeholder
    ULONGLONG activeAt = 0;      // last time the user touched this view or it was shown: of several Lower Zone views the latest owns
    float w = 0, h = 0;
    float hscroll = 0;           // the inserts' side (the whole row without modulators beside it)
    float vscroll = 0;           // the rows' vertical scroll (the card area scrolls up by this much)
    std::map<CuInsert, CardView> cv;        // keyed by plugin so filters survive rebuilds
    std::map<CuInsert, EmbedCard> embeds;   // live embedded plug-in GUI cards in this view
    std::map<int, CuTrack> panels;          // Cubase's Modulators panels shown in this canvas: row id (trackModPanel's id) -> its track
    CuInsert focusSearch = nullptr;
    size_t caret = 0;            // byte offset of the caret in the focused search text
    size_t selAnchor = 0;        // other end of the selection (== caret: none)
    ULONGLONG caretT0 = 0;       // caret blink phase starts here (reset by typing)
    bool caretShown = false;     // caret state of the last paint
    bool tiOn = false;           // the core's text input is on for focusSearch (canvasTextInput, Cubays 1.0.0)
    CuInsert tiFor = nullptr;    // ... for this card's field, with its caret at tiCaret (canvas DIPs)
    CuRect tiCaret{};
    ULONGLONG tiRefusedAt = 0;   // the core refused input (an activation handoff ...): one retry soon, then the field lets go
    bool tiRetried = false;
    int hoverItem = -1, hoverRow = -1, hoverBtn = 0;   // hoverItem indexes Model::items
    CuInsert hoverQcIns = nullptr;   // the insert whose Quick Controls (card or strip) the pointer is over
    QcHit hoverQc;
    Dropdown dd;
    Confirm cf;
    CuInsert hoverEmbed = nullptr;
    int hoverEmbedBtn = 0;       // EBTN_*
    int hoverEmbedVBar = 0;      // VBAR_*
    int hoverHBar = 0;           // HBAR_*
    bool hoverDivider = false;   // the pointer is on the modulators' divider
    bool hoverSettingsBtn = false;
    int  hoverHdr = -1;              // Model::rows index of the row header the pointer is over
    bool hoverHdrClose = false;      // ... and over its close box
    bool hoverAdd = false;           // the add-row button
    int  hoverRowsVBar = 0;          // VBAR_* of the rows' scrollbar
    bool hoverWindowBtn = false;     // the header's "open in window" button
    bool hoverPlaceholderBtn = false;   // the placeholder's "bring back" button
    bool hoverPlaceholderIcon = false;  // the placeholder's window icon
    ULONGLONG noDoubleUntil = 0;        // the second press of a double click that folded / unfolded a card lands on other controls: ignored
    bool settingsOpen = false;
    int hoverMenuRow = -1;
    struct RowMenu {              // the right-click menu on a row header ("Quick Controls", "Delete row") or the menu of a track Quick
                                  // Control slot ("Learn", "Clear"); drawn like the settings menu
        bool open = false;
        bool slotMenu = false;    // the menu of slot `slot` of the row's drawer, not the header's
        int rowId = 0;            // the row it was opened on (Row::id: the rows may be rebuilt while it is open)
        int slot = -1;
        CuRect rect{};
        int hot = -1;             // the item under the pointer
    } rm;
    int  hoverTqcRow = -1;           // Model::rows index of the track Quick Controls drawer the pointer is over
    QcHit hoverTqc;                  // ... and what in it
    bool hoverHdrQc = false;         // the row header's QC button
    bool hoverHdrMod = false;        // ... its Mod button (modulators below / beside)
    Drag drag;
    Pan pan;
    CuPoint lastPos{ 0, 0 };     // last mouse position while inside the canvas
    bool mouseIn = false;
    bool inPaint = false;
    bool syncPending = false;
    bool inSync = false;         // syncEmbeds is running (a zone height change re-enters through resized())
    bool syncAgain = false;
    bool syncDeferred = false;   // a plug-in resized itself under the mouse: settle on release
    ULONGLONG retryAt = 0;       // a failed resize negotiation is tried again then
    bool deferHeavy = false;     // newly opened window / ownership handover: paint first frame before opening Modulators panels & embeds
    bool heavyPosted = false;    // postToUi already queued to run Modulators panel open after window first paint
    bool heavyPending = false;   // deferred embeds stepped one per timer tick so WM_PAINT + unpark run between them
    std::set<CuInsert> heavyTried;   // inserts already attempted in the current deferred handover (prevents retry loops on failure)
};

std::vector<View*> g_views;

enum { BTN_NONE = 0, BTN_ACTIVE, BTN_BYPASS, BTN_SELECT, BTN_EDITOR, BTN_SEARCH, BTN_CLEAR, BTN_ADD, BTN_VSCROLL,
       BTN_VIEW_QC, BTN_VIEW_LIST, BTN_QC, BTN_FOLD, BTN_UNFOLD, BTN_STRIP_NAME, BTN_NAME };
enum {
    EBTN_NONE = 0,
    EBTN_ACTIVE,
    EBTN_BYPASS,
    EBTN_READ,
    EBTN_WRITE,
    EBTN_AB,
    EBTN_AB_COPY,
    EBTN_SC_ACTIVE,
    EBTN_SC_SETUP,
    EBTN_MIDI_LED,
    EBTN_PRESET_FIELD,
    EBTN_PRESET_PREV,
    EBTN_PRESET_NEXT,
    EBTN_PRESET_MENU,
    EBTN_FUNCTIONS,
    EBTN_MODULATIONS,
    EBTN_QC,
    EBTN_QC_LOCK,
    EBTN_QC_FOCUS,
    EBTN_CLOSE,
};
enum { HBAR_NONE = 0, HBAR_LEFT, HBAR_RIGHT, HBAR_TRACK, HBAR_THUMB };
enum { VBAR_NONE = 0, VBAR_UP, VBAR_DOWN, VBAR_TRACK, VBAR_THUMB };
enum { EGRIP_NONE = 0, EGRIP_RIGHT, EGRIP_BOTTOM, EGRIP_CORNER };

View& V(CuCanvas c) { return *static_cast<View*>(H->canvasData(c)); }
bool viewAlive(const View* v) { return std::find(g_views.begin(), g_views.end(), v) != g_views.end(); }
template <class Fn>
void forEachView(Fn&& fn)
{
    auto views = g_views;
    for (auto* v : views)
        if (viewAlive(v)) fn(*v);
}
bool inside(CuRect r, CuPoint p) { return p.x >= r.x && p.y >= r.y && p.x < r.x + r.w && p.y < r.y + r.h; }
void invalidateAll() { forEachView([](View& v) { if (!v.inPaint) H->canvasInvalidate(v.canvas); }); }

bool isSelectedIns(CuInsert ins) { return M.selected.count(ins) != 0; }
void clearSelection()
{
    if (M.selected.empty() && !M.selAnchor) return;
    M.selected.clear();
    M.selAnchor = nullptr;
    invalidateAll();
}

bool isEmbedded(const View& v, CuInsert ins) { return ins && v.embeds.count(ins) != 0; }

// ---- rows: which track each shows ---------------------------------------------------------------------------------------
int cardIndex(CuInsert ins);
bool searchLive(const View& v);

int rowIndexOfId(int id)
{
    for (int i = 0; i < (int)M.rows.size(); ++i)
        if (M.rows[i].id == id) return i;
    return -1;
}
int followIndex()
{
    int i = rowIndexOfId(M.followId);
    return i >= 0 ? i : (M.rows.empty() ? -1 : 0);
}
CuTrack followTrack()
{
    int i = followIndex();
    return i >= 0 ? M.rows[i].track : nullptr;
}
const std::string& followName()
{
    static const std::string none;
    int i = followIndex();
    return i >= 0 ? M.rows[i].trackName : none;
}
// The track of the card that shows `ins` (the first one: the same plug-in in two rows is one insert).
CuTrack trackOfInsert(CuInsert ins)
{
    int ci = cardIndex(ins);
    return ci >= 0 ? M.cards[ci].track : nullptr;
}
// A row is built (its cards, items and embeds exist) while it is on screen: every row in the window, only the row that follows the
// selection in the Lower Zone. The other rows keep their track (and their watch) for the next time the window opens.
bool rowBuilt(const Row& r)
{
    if (rowsUi()) return true;
    int fi = followIndex();
    return fi >= 0 && &r == &M.rows[fi];
}
// The inserts of the rows that are not built (the window's other rows while the Lower Zone shows): their per-insert state (view
// mode, open drawers, card selection) is kept for the next time the window opens.
std::set<CuInsert> g_hiddenIns;
bool insertKnown(CuInsert ins) { return cardIndex(ins) >= 0 || g_hiddenIns.count(ins) != 0; }
bool trackShown(CuTrack t)
{
    if (!t) return false;
    for (const Row& r : M.rows)
        if (r.track == t && rowBuilt(r)) return true;
    return false;
}
// The tracks the built rows show, each once.
std::vector<CuTrack> shownTracks()
{
    std::vector<CuTrack> out;
    for (const Row& r : M.rows)
        if (r.track && rowBuilt(r) && std::find(out.begin(), out.end(), r.track) == out.end()) out.push_back(r.track);
    return out;
}

// A row watches its track (core: the track keeps its snapshot, so its cards, power / bypass and embed work while it is not the
// selected track, hidden or in a collapsed folder). The core refuses a track it does not list; it is asked again at every rebuild.
void unwatchRow(Row& r)
{
    if (r.watched && r.track && rowsApi()) H->trackWatch(r.track, 0);
    r.watched = false;
}
void watchRow(Row& r)
{
    if (r.watched || !r.track || !rowsApi()) return;
    int n = H->trackWatch(r.track, 1);
    r.watched = n > 0;
    if (!r.watched) H->log(H, CU_LOG_DEBUG, "row (id %d): track %p not watched (the core refused it: %d)", r.id, (void*)r.track, n);
}
// ---- track Quick Controls: a row's drawer reads its track's 8 slots; Learn is Cubase's own -------------------------------
// Reads the slots (nothing of Cubase's is kept: the next read asks again). True when anything changed.
// When sharedAct is supplied (multiple drawers polled in one timer tick), QCActive is read once and shared.
bool readTrackQc(Row& r, bool* sharedActValid = nullptr, int32_t* sharedAct = nullptr)
{
    CuTrackQcSlot tmp[CU_QC_SLOTS];
    memset(tmp, 0, sizeof tmp);
    tmp[0].structSize = sizeof(CuTrackQcSlot);
    int flags = 0;
    int n = (tqcApi() && r.track && r.enabled) ? H->trackQcRead(r.track, tmp, CU_QC_SLOTS, &flags) : -1;
    bool ok = n >= 0;
    if (!ok) { memset(tmp, 0, sizeof tmp); flags = 0; }
    bool hdrOk = false, defaults = r.qcDefaults;
    int32_t rd = 0, wr = 0, act = 0;
    bool actOk = false;
    if (ok && tqcHeaderApi()) {
        if (sharedActValid && sharedAct && *sharedActValid) {
            actOk = true;
            act = *sharedAct;
        } else {
            actOk = H->trackQcHeader(r.track, "QCActive", 0, &act) == 0;
            if (!actOk) act = 0;
            if (sharedActValid && sharedAct && actOk) { *sharedActValid = true; *sharedAct = act; }
        }
        hdrOk = H->trackQcHeader(r.track, "QCReadAll", 0, &rd) == 0 && H->trackQcHeader(r.track, "QCWriteAll", 0, &wr) == 0;
        if (!hdrOk) { rd = wr = 0; defaults = false; }
        else if (!r.qcDefaultsKnown) {
            int32_t sup = 0;
            defaults = H->trackQcHeader(r.track, "supportSetDefaultFactoryQC", 0, &sup) == 0 && sup == 1;
            r.qcDefaultsKnown = true;
        }
    } else {
        defaults = false;
    }
    bool changed = ok != r.qcOk || flags != r.qcFlags || memcmp(tmp, r.qc, sizeof tmp) != 0 ||
                   hdrOk != r.qcHdrOk || rd != r.qcReadAll || wr != r.qcWriteAll || defaults != r.qcDefaults ||
                   actOk != r.qcActOk || act != r.qcActive;
    if (hdrOk && r.qcHdrOk && (rd != r.qcReadAll || wr != r.qcWriteAll || defaults != r.qcDefaults))   // the Inspector's buttons, or a click here
        H->log(H, CU_LOG_INFO, "track QC header of row (id %d), track %p: Read all %d, Write all %d, defaults %s", r.id, (void*)r.track,
               (int)rd, (int)wr, defaults ? "offered" : "not offered");
    if (ok && r.qcOk)                                                  // an assignment came or went (learn, the Inspector, Clear)
        for (int k = 0; k < CU_QC_SLOTS; ++k)
            if (tmp[k].assigned != r.qc[k].assigned || strcmp(tmp[k].target, r.qc[k].target) || strcmp(tmp[k].name, r.qc[k].name))
                H->log(H, CU_LOG_INFO, "track QC slot %d of row (id %d), track %p: %s%s%s", k + 1, r.id, (void*)r.track,
                       tmp[k].assigned ? tmp[k].target : "(empty)", tmp[k].assigned ? " / " : "", tmp[k].assigned ? tmp[k].name : "");
    r.qcOk = ok;
    r.qcFlags = flags;
    r.qcHdrOk = hdrOk;
    r.qcReadAll = rd;
    r.qcWriteAll = wr;
    r.qcDefaults = defaults;
    if (actOk && r.qcActOk && act != r.qcActive)                       // the Inspector's power button, or another row's
        H->log(H, CU_LOG_INFO, "track QC on / off of row (id %d), track %p: %d", r.id, (void*)r.track, (int)act);
    r.qcActOk = actOk;
    r.qcActive = act;
    memcpy(r.qc, tmp, sizeof tmp);
    if (!(flags & CU_TRACK_QC_FLAG_LEARNING)) r.qcLearnMine = false;   // ended: Esc, the Inspector's button, a touch did it, the core
    for (int k = 0; k < CU_QC_SLOTS; ++k)
        if (r.qc[k].learning) r.qcSel = k;                             // Cubase moves its learning slot on: the selection follows
    return changed;
}

// Cubase's learn on the row's track goes off if it was switched on here (learn the user started in the Inspector stays).
void endRowLearn(Row& r, const char* why)
{
    if (r.qcLearnMine && tqcLearnApi() && r.track && (r.qcFlags & CU_TRACK_QC_FLAG_LEARNING)) {
        int rc = H->trackQcLearn(r.track, -1, 0);
        H->log(H, CU_LOG_INFO, "track QC learn off: row (id %d), track %p (%s): %d", r.id, (void*)r.track, why, rc);
        r.qcFlags &= ~CU_TRACK_QC_FLAG_LEARNING;
    }
    r.qcLearnMine = false;
}

void setRowTrack(Row& r, CuTrack t)
{
    if (r.track == t) { watchRow(r); return; }
    endRowLearn(r, "the row's track changed");
    unwatchRow(r);
    r.track = t;
    r.trackName.clear();
    r.hasColor = false;
    r.enabled = true;
    r.qcOk = false;                     // the drawer stays open and shows the new track's slots at the next read
    r.qcFlags = 0;
    r.qcHdrOk = false;
    r.qcReadAll = r.qcWriteAll = 0;
    r.qcDefaults = false;
    r.qcDefaultsKnown = false;
    r.qcActOk = false;
    r.qcActive = 0;
    memset(r.qc, 0, sizeof r.qc);
    r.qcSel = 0;
    watchRow(r);
}

// ---- Quick Controls: which view a card shows, and its slots (read from Cubase again on every tick) -----------
int viewModeOf(CuInsert ins)
{
    auto it = M.viewMode.find(ins);
    return it == M.viewMode.end() ? 0 : it->second;
}

// A card shows its Quick Controls when the core has them for this insert and the card's view (its own switch, else
// the mod's default) says so; otherwise it is the parameter list.
bool cardQc(const Card& c)
{
    if (!qcApi() || !c.qcOk) return false;
    int m = viewModeOf(c.insert);
    return m == 1 || (m == 0 && S.defaultQc);
}

// Reads the 8 slots (nothing of Cubase's is kept: the next call asks again). True when anything changed.
bool readQc(Card& c)
{
    CuQcSlot tmp[CU_QC_SLOTS];
    memset(tmp, 0, sizeof tmp);
    tmp[0].structSize = sizeof(CuQcSlot);
    int flags = 0;
    int n = qcApi() ? H->insertQcRead(c.insert, tmp, CU_QC_SLOTS, &flags) : -1;
    bool ok = n >= 0;
    if (!ok) { memset(tmp, 0, sizeof tmp); flags = 0; }
    bool changed = ok != c.qcOk || flags != c.qcFlags || memcmp(tmp, c.qc, sizeof tmp) != 0;
    c.qcOk = ok;
    c.qcFlags = flags;
    memcpy(c.qc, tmp, sizeof tmp);
    return changed;
}

// ---- remembered embed helpers --------------------------------------------------------
void rememberInsert(CuTrack t, CuInsert ins, bool wasOpen)
{
    if (!t || !ins) return;
    int ci = cardIndex(ins);
    int pos = ci >= 0 ? M.cards[ci].pos : -1;
    auto& list = M.remembered[t];
    for (auto& r : list) {
        if (r.insert == ins) {
            r.cubaseWindowWasOpen = r.cubaseWindowWasOpen || wasOpen;
            if (pos >= 0) r.pos = pos;
            return;
        }
    }
    RememberedEmbed re;
    re.insert = ins;
    re.cubaseWindowWasOpen = wasOpen;
    re.pos = pos;
    list.push_back(re);
}

void forgetInsert(CuTrack t, CuInsert ins)
{
    if (!t || !ins) return;
    auto it = M.remembered.find(t);
    if (it == M.remembered.end()) return;
    auto& list = it->second;
    list.erase(std::remove_if(list.begin(), list.end(), [&](const RememberedEmbed& r) { return r.insert == ins; }),
               list.end());
    if (list.empty()) M.remembered.erase(it);
}

void rememberUserSize(CuTrack t, CuInsert ins, float w, float h)
{
    auto it = M.remembered.find(t);
    if (it == M.remembered.end()) return;
    for (auto& r : it->second)
        if (r.insert == ins) { r.userW = w; r.userH = h; return; }
}

bool rememberedUserSize(CuTrack t, CuInsert ins, float& w, float& h)
{
    auto it = M.remembered.find(t);
    if (it == M.remembered.end()) return false;
    for (const auto& r : it->second)
        if (r.insert == ins && r.userW > 0.f && r.userH > 0.f) { w = r.userW; h = r.userH; return true; }
    return false;
}

// Entries still waiting for their insert when the track goes: it left with the track.
void forgetLost(CuTrack t)
{
    auto it = M.remembered.find(t);
    if (it == M.remembered.end()) return;
    auto& list = it->second;
    list.erase(std::remove_if(list.begin(), list.end(), [](const RememberedEmbed& r) { return r.lost; }), list.end());
    if (list.empty()) M.remembered.erase(it);
}

void forgetTrack(CuTrack t)
{
    if (t) M.remembered.erase(t);
}

// ---- fold state ----------------------------------------------------------------------
// The user's own choice for an insert of a track, if it has one.
bool foldChoice(CuTrack track, CuInsert ins, bool& folded)
{
    auto t = M.folded.find(track);
    if (t == M.folded.end()) return false;
    auto it = t->second.find(ins);
    if (it == t->second.end()) return false;
    folded = it->second;
    return true;
}

// Without a choice of its own an insert follows the setting "cards start folded" (so a change of it applies at once).
bool isFolded(const Card& c)
{
    bool f = false;
    return foldChoice(c.track, c.insert, f) ? f : S.startFolded;
}
bool isFoldedIns(CuInsert ins)
{
    int ci = cardIndex(ins);
    return ci >= 0 ? isFolded(M.cards[ci]) : S.startFolded;
}

// ---- embed ownership -----------------------------------------------------------------
// Exactly one view drives the embeds: the window's view while that window is open, else one Lower Zone view. The others
// (the Lower Zone views while the window is open, or the views of the other projects) show a placeholder and never hold an
// embed. `View::owner` is the state applyOwnership() last put the view in; everything else reads that, so the embeds and
// what is drawn never disagree.
bool windowOpen()
{
    for (const View* v : g_views)
        if (v->isWindow) return true;
    return false;
}
bool rowsUi() { return rowsApi() && windowOpen(); }
// With no window and several projects open there is one Lower Zone view per project: the owner is the active project's view
// (the core says which project a canvas is in), even while its tab is not the shown one (MixConsole in its Lower Zone: the
// plug-ins close and learn stops, they do not move to another project's view). Without that answer, or among views of
// one project: the one on screen that the user touched last, and a hidden one only when none shows. A view the core puts in an
// inactive project never owns (not even as the only Lower Zone view): the cards are the active project's, it shows the placeholder.
const View* lowerOwner()
{
    const View* best = nullptr;
    bool bestShown = false, bestActive = false;
    for (const View* v : g_views) {
        if (v->isWindow) continue;
        if (CU_HOST_HAS_FN(H, canvasInActiveProject) && H->canvasInActiveProject(v->canvas) == 0) continue;
        bool shown = CU_HOST_HAS_FN(H, canvasVisible) && H->canvasVisible(v->canvas) != 0;
        bool active = CU_HOST_HAS_FN(H, canvasInActiveProject) && H->canvasInActiveProject(v->canvas) == 1;
        bool better = !best || (active != bestActive ? active : shown != bestShown ? shown : v->activeAt > best->activeAt);
        if (better) { best = v; bestShown = shown; bestActive = active; }
    }
    return best;
}
bool wantsOwnership(const View& v) { return v.isWindow || (!windowOpen() && lowerOwner() == &v); }
bool ownsEmbeds(const View& v) { return v.owner; }

// The card's search field is on screen in this view: a card of the shown tracks, unfolded, in parameter list view (not
// Quick Controls), in the view that draws the cards (not the placeholder).
bool searchShown(const View& v, CuInsert ins)
{
    int ci = ins ? cardIndex(ins) : -1;
    return ci >= 0 && ownsEmbeds(v) && !isFolded(M.cards[ci]) && !cardQc(M.cards[ci]);
}

struct Layout;
// Always inset the row by kRowPad in the Lower Zone too (embedded or not), so an embedded insert's
// 1 px groupFrame stays clear of the toolbar line, zone borders and scrollbar without shifting cards when embeds open/close.
float areaPad(const View&) { return kRowPad; }
float areaInset(const View&) { return rowsUi() ? kRowPad + kHdrW + kHdrGap : kRowPad; }
float areaRight(const View& v, const Layout& L);

// The canvas the model measures its text with: the owner's, else any.
CuCanvas modelCanvas()
{
    for (const View* v : g_views)
        if (v->owner) return v->canvas;
    return g_views.empty() ? nullptr : g_views[0]->canvas;
}

// ---- forward declarations ------------------------------------------------------------
void applyOwnership();
void syncEmbeds(View& v);
void syncEmbedBounds(View& v);
void closeAllEmbedsSilent(View& v);
void reembedRemembered(View& v, bool onlyLost = false);
void updateHover(View& v, CuPoint pos);
void rebuildModel(CuCanvas canvas, bool allowEmbedSync);

// ---- embed card chrome: top bar, and the QC strip between it and the plug-in GUI when it is open -------------
bool stripOn(const EmbedCard& ec) { return qcApi() && ec.qcStrip; }
bool modDrawerOn(const EmbedCard& ec) { return modDrawerApi() && ec.modDrawer; }
float drawerH(const EmbedCard& ec) { return stripOn(ec) ? kQcStripH : modDrawerOn(ec) ? kModDrawerH : 0.f; }
float embedTopH(const EmbedCard& ec) { return kEmbedTopBarH + drawerH(ec); }

// The core's drawer window of an insert goes with its card's embed (the state stays in M.modOpen: a reopened embed shows it again).
void closeModDrawerOf(CuInsert ins)
{
    if (modDrawerApi() && H->insertModDrawerOpen(H, ins)) H->insertModDrawerClose(H, ins);
}

// ---- unified row layout --------------------------------------------------------------
int  itemCount() { return (int)M.items.size(); }
// The row's track has modulators (the divider's item stands in its chain): the Mod button and the menu item are there.
bool rowHasModSlot(const Row& r)
{
    for (int i = r.firstItem; i < r.firstItem + r.nItems && i < (int)M.items.size(); ++i)
        if (M.items[i].kind == IK_MOD_DIV) return true;
    return false;
}
bool isTile(int it) { return it >= 0 && it < itemCount() && M.items[it].card < 0; }
int  cardOf(int it) { return (it >= 0 && it < itemCount()) ? M.items[it].card : -1; }
float cardW(int ci) { return isFolded(M.cards[ci]) ? kFoldW : M.cards[ci].bodyW + 2 * kPad; }
float itemW(int it) { return isTile(it) ? kAddW : cardW(cardOf(it)); }
float areaTop() { return kAreaTop; }

// Every card that is not an embed (Quick Controls, list, folded strip, the empty slot column) is as tall as the content of a Quick
// Controls card (header, tool row, 4 slot rows, the card padding), no taller than the area; the list scrolls inside.
float rackCardH(float areaH)
{
    float h = kPad + kU + kPad + kCardToolH + kToolGap + 4 * kQcSlotH + 3 * kQcSlotGap + kPad;
    return std::min(areaH, h);
}

// A row's cards band on the canvas (the vertical scroll applied); the row's header stands left of it, as high as the band and the
// row's open Quick Controls drawer under it (dh: the drawer and the gap above it).
struct Band { int row = 0; float y = 0, h = 0, dh = 0; };
struct Drawer { int row = 0; CuRect rect{}; };   // a row's track Quick Controls drawer, canvas coordinates (not scrolled sideways)

struct Layout {
    std::vector<RowEntry> entries;
    std::vector<Band> bands;
    std::vector<Drawer> drawers;
    CuRect addBtn{};            // the add-row button under the last row (w == 0: none)
    bool hasH = false, hasV = false;   // a scrollbar row under the inserts' side / a vertical bar right of the rows
    // The modulators' divider (0.11.0): the inserts' side is [inset, aRight] and scrolls sideways, the modulators' side [bLeft, the rows' right
    // edge] holds Cubase's panel, which scrolls its own cards. Without a divider (no modulators, the Lower Zone) the inserts' side is the whole row.
    bool split = false;
    float splitX = 0;           // the divider's left edge
    float aRight = 0;           // where the inserts' side is cut on the right
    float bLeft = 0;            // where the modulators' side starts
    float hmax = 0;             // how far the inserts scroll sideways
    float totalH = 0;           // content height from the top of the card area
    float viewW = 0;            // the canvas width left of the vertical scrollbar
    float areaH = 0;            // the height of the card area (above the horizontal scrollbar)
    // Cubase's Modulators panel of a row (0.13.0): not an entry, nothing of ours is drawn or hit there. It fills its side (behind the divider) or
    // the row's width (under the inserts) and does not scroll sideways: it scrolls its own cards.
    struct Panel { int row = 0; bool beside = false; float x = 0, y = 0, w = 0, h = 0, clipL = 0, clipR = 0; };
    std::vector<Panel> panels;
    // The frame around an embedded insert's card and its GUI (0.14.0): scrolls and is cut like the entries it holds.
    struct Group { int row = 0; float x = 0, y = 0, w = 0, h = 0, clipL = 0, clipR = 0; };
    std::vector<Group> groups;
};

// Content coordinates first (x from the canvas left edge before the horizontal scroll, y from the top of the card area), then
// the vertical scroll and the offset are put on y: entries and bands come back in canvas coordinates.
Layout layoutPass(const View& v, bool hasH, bool hasV)
{
    Layout L;
    L.hasH = hasH;
    L.hasV = hasV;
    L.viewW = std::max(0.f, v.w - (hasV ? kVBarW : 0.f));
    L.areaH = std::max(kU + 2 * kPad, v.h - kAreaTop - (hasH ? kHBarH : 0.f));
    if (!ownsEmbeds(v)) return L;   // a placeholder is drawn instead of the cards
    const float areaH = L.areaH;
    const float inset = areaInset(v);
    // The tallest a row gets: with one row (the old rack) the row and the add button fill the area, so nothing scrolls.
    const float pad = areaPad(v);
    const float cap = std::max(kU + 2 * kPad, areaH - addBlockH() - (rowsUi() && v.isWindow ? kCardTopWin : 0.f) - 2 * pad);
    L.entries.reserve(M.items.size() + v.embeds.size());
    const float rightEdge = L.viewW - pad;   // areaRight(v, L)
    float y = pad, widestA = 0, widestB = 0;   // a row's frame is `pad` bigger than its band all round; widestA: the furthest the inserts of the rows with a
                                               // divider reach (x), widestB: the widest their modulators are (from their own start)
    bool anyDiv = false;
    std::vector<char> rowSide(M.rows.size(), 0);   // the row has its modulators behind a divider
    int builtRows = 0;
    for (const Row& r : M.rows) builtRows += rowBuilt(r) ? 1 : 0;
    bool firstBand = true;
    for (int ri = 0; ri < (int)M.rows.size(); ++ri) {
        const Row& row = M.rows[ri];
        if (!rowBuilt(row)) continue;
        if (!firstBand) y += kRowsGap + 2 * pad;
        firstBand = false;
        const float top = y;
        const size_t firstEntry = L.entries.size();
        float x = inset;
        bool any = false, hasDiv = false;
        const bool below = row.modBelow && modUi();   // its modulators in a row under the inserts: no divider, the second line starts under the first
        size_t divEntry = 0;
        float belowOff = 0;                        // how far down that second line starts from the row's top
        float endA = inset;                        // where this row's inserts end
        for (int i = row.firstItem; i < row.firstItem + row.nItems; ++i) {
            const bool isDiv = M.items[i].kind == IK_MOD_DIV;
            if (isDiv && below) {                  // no divider: what follows is a second line of the row
                float aH = 0.f;
                for (size_t k = firstEntry; k < L.entries.size(); ++k) aH = std::max(aH, L.entries[k].h);
                endA = x;
                hasDiv = true;
                belowOff = aH + kTqcGap;
                x = inset;
                any = false;
                continue;
            }
            if (isDiv) {                           // the modulators' divider: as high as the band (set below); what follows is the other side, laid out from 0
                RowEntry e{};
                e.kind = RowKind::Divider;
                e.row = ri;
                e.itemIdx = i;
                e.x = 0; e.y = top; e.w = kModDivW; e.h = rackCardH(cap);
                endA = x;
                divEntry = L.entries.size();
                hasDiv = anyDiv = true;
                L.entries.push_back(e);
                x = 0;
                any = false;
                continue;
            }
            if (M.items[i].kind == IK_MOD_PANEL) {   // the panel: as wide as its side (set below), here what it asks for
                Layout::Panel pn;
                pn.row = ri;
                pn.x = x; pn.y = top; pn.w = kModWantW; pn.h = std::min(cap, kModPanelH);
                x += pn.w;
                any = true;
                L.panels.push_back(pn);
                continue;
            }
            if (any) x += kCardGap;
            any = true;
            if (isTile(i)) {
                RowEntry e{};
                e.kind = RowKind::Tile;
                e.row = ri;
                e.itemIdx = i;
                e.x = x; e.y = top; e.w = kAddW; e.h = rackCardH(cap);
                x += e.w;
                L.entries.push_back(e);
                continue;
            }
            int ci = cardOf(i);
            const Card& card = M.cards[ci];
            auto eit = v.embeds.find(card.insert);
            // This row's card holds the embed: the card and the GUI stand in one frame, the frame as far from the neighbours as a card is.
            const bool group = eit != v.embeds.end() && ci == cardIndex(card.insert);
            const float gp = group ? kGroupPad : 0.f, groupX = x;
            RowEntry ce{};
            ce.kind = RowKind::Card;
            ce.row = ri;
            ce.itemIdx = i;
            ce.cardIdx = ci;
            ce.insert = card.insert;
            ce.x = x + gp; ce.y = top + gp; ce.w = cardW(ci); ce.h = rackCardH(cap - 2 * gp);
            x = ce.x + ce.w;
            L.entries.push_back(ce);

            if (eit == v.embeds.end()) continue;
            x += group ? kGroupGap : kCardGap;
            if (!group) {   // the same plug-in in an earlier row holds the embed: say where
                RowEntry ne{};
                ne.kind = RowKind::Note;
                ne.row = ri;
                ne.itemIdx = i;
                ne.cardIdx = ci;
                ne.insert = card.insert;
                ne.x = x; ne.y = top; ne.w = kNoteW; ne.h = rackCardH(cap);
                x += ne.w;
                L.entries.push_back(ne);
                continue;
            }
            const EmbedCard& ec = eit->second;
            float topH = embedTopH(ec), chrome = 2 * kPad + topH;
            float availPlugH = std::max(0.f, cap - 2 * gp - chrome);
            bool needVBar = !v.isWindow && (ec.plugH > availPlugH + 0.5f) && availPlugH > 0.f;   // the window clips instead
            float baseW = std::max(kEmbedMinInnerW, ec.plugW);
            if (drawerH(ec) > 0.f) baseW = std::max(baseW, kQcStripMinInnerW);
            float innerW = baseW + (needVBar ? kVBarW : 0.f);
            float ew = innerW + 2 * kPad;
            float eh = std::min(cap - 2 * gp, ec.plugH + chrome);   // the plug-in's height plus the top bar (and the QC drawer)
            float plugViewH = std::max(0.f, std::min(ec.plugH, eh - chrome));
            RowEntry ee{};
            ee.kind = RowKind::Embed;
            ee.row = ri;
            ee.itemIdx = i;
            ee.cardIdx = ci;
            ee.insert = card.insert;
            ee.x = x; ee.y = top + gp; ee.w = ew; ee.h = eh;
            ee.needVBar = needVBar;
            ee.plugViewW = baseW;
            ee.plugViewH = plugViewH;
            ee.topH = topH;
            x += ee.w + gp;
            L.entries.push_back(ee);
            L.groups.push_back({ ri, groupX, top, x - groupX, std::max(ce.h, ee.h) + 2 * gp, 0, 0 });
        }
        float maxH = 0.f;
        for (auto& pn : L.panels) {
            if (pn.row != ri) continue;
            pn.beside = !below;
            if (below) pn.y += belowOff;
            maxH = std::max(maxH, pn.y - top + pn.h);
        }
        if (hasDiv && !below) {
            L.entries[divEntry].still = true;
            widestB = std::max(widestB, any ? x : 0.f);
            widestA = std::max(widestA, endA);
            rowSide[ri] = 1;
        }
        for (size_t k = firstEntry; k < L.entries.size(); ++k) maxH = std::max(maxH, L.entries[k].y - top + L.entries[k].h);
        for (const auto& g : L.groups)
            if (g.row == ri) maxH = std::max(maxH, g.y - top + g.h);
        float bandH = L.entries.size() > firstEntry || maxH > 0.f ? maxH : (builtRows == 1 ? cap : kRowMinH);
        for (size_t k = firstEntry; k < L.entries.size(); ++k)
            if (L.entries[k].kind == RowKind::Divider) L.entries[k].h = bandH;
        float dh = 0.f;
        if (row.qcOpen && tqcApi() && rowsUi()) {   // the window: its track's Quick Controls under the cards, from where they start, not scrolled sideways
            dh = kTqcGap + kQcStripH + kTqcCapH;
            float dw = std::min(tqcDrawerW(), std::max(kQcStripMinInnerW, L.viewW - inset - pad));
            L.drawers.push_back({ ri, { inset, top + bandH + kTqcGap, dw, kQcStripH + kTqcCapH } });
        }
        L.bands.push_back({ ri, top, bandH, dh });
        y = top + bandH + dh;
    }
    if (anyDiv) {   // the divider: the width of the inserts' side is the user's (S.splitW), else what the inserts need, the modulators keeping some room
        const float minS = inset + kMinInsW + kModDivGap;
        const float maxS = std::max(minS, rightEdge - kModDivW - kModDivGap - kMinModW);
        float s;
        if (S.splitW > 0) {
            s = inset + S.splitW + kModDivGap;
        } else {
            const float bWant = std::min(widestB, std::max(kMinModW, (rightEdge - inset) * .4f));
            s = std::min(widestA + kModDivGap, rightEdge - kModDivW - kModDivGap - bWant);
        }
        s = std::clamp(s, minS, maxS);
        s = std::max(inset + kModDivGap, std::min(s, rightEdge - kModDivW - kModDivGap));   // a window too narrow for both sides: the divider still stands inside the rows
        L.split = true;
        L.splitX = s;
        L.aRight = s - kModDivGap;
        L.bLeft = s + kModDivW + kModDivGap;
        for (auto& e : L.entries)
            if (e.still) e.x = s;
    } else {
        L.aRight = rightEdge;
    }
    for (auto& e : L.entries) {                // where each entry is cut, and how far the inserts scroll
        if (e.still) { e.clipL = e.x; e.clipR = e.x + e.w; continue; }
        e.clipL = inset;
        e.clipR = L.split && rowSide[e.row] ? L.aRight : rightEdge;
        L.hmax = std::max(L.hmax, e.x + e.w - e.clipR);
    }
    for (auto& g : L.groups) {
        g.clipL = inset;
        g.clipR = L.split && rowSide[g.row] ? L.aRight : rightEdge;
        L.hmax = std::max(L.hmax, g.x + g.w - g.clipR);
    }
    // The rows sit like Modulators' row: the window right under the toolbar band, the Lower Zone centred in the spare height (up to 12 above).
    float contentH = y + pad + (rowsUi() ? kAddGap + kU : 0.f);
    float off = v.isWindow ? kCardTopWin : std::floor(std::clamp((areaH - contentH) * .5f, 0.f, kCardTopZone) + .5f);
    L.totalH = off + contentH;
    float vs = rowsUi() ? std::clamp(v.vscroll, 0.f, std::max(0.f, L.totalH - areaH)) : 0.f;
    float shift = kAreaTop + off - vs;
    for (auto& e : L.entries) e.y += shift;
    for (auto& g : L.groups) g.y += shift;
    for (auto& b : L.bands) b.y += shift;
    for (auto& d : L.drawers) d.rect.y += shift;
    for (auto& pn : L.panels) {
        pn.y += shift;
        pn.x = pn.clipL = pn.beside ? L.bLeft : inset;
        pn.clipR = rightEdge;
        pn.w = std::max(1.f, pn.clipR - pn.x);
    }
    if (rowsUi()) L.addBtn = { pad, y + pad + kAddGap + shift, kHdrW, kU };   // under the last row's frame, in line with the headers
    return L;
}

Layout buildLayout(const View& v)
{
    bool hasH = false, hasV = false;
    Layout L;
    for (int pass = 0; pass < 4; ++pass) {
        L = layoutPass(v, hasH, hasV);
        bool needH = L.hmax > 0.5f;
        bool needV = rowsUi() && L.totalH > L.areaH + 0.5f;
        if (!(needH && !hasH) && !(needV && !hasV)) break;   // only ever adds a bar: no flip-flop
        hasH = hasH || needH;
        hasV = hasV || needV;
    }
    return L;
}

std::vector<RowEntry> buildRowLayout(const View& v)
{
    return std::move(buildLayout(v).entries);
}

float viewWidth(const View& v) { return buildLayout(v).viewW; }          // the canvas width left of the vertical scrollbar
float entryScroll(const View& v, const RowEntry& re) { return re.still ? 0.f : v.hscroll; }   // the divider stands still
// Keeps the sideways scroll inside what the inserts can scroll (the rows may have shrunk, the window may have grown).
void clampHScroll(View& v)
{
    Layout L = buildLayout(v);
    v.hscroll = std::clamp(v.hscroll, 0.f, L.hmax);
}
float maxVScroll(const View& v)
{
    Layout L = buildLayout(v);
    return std::max(0.f, L.totalH - L.areaH);
}
bool hasHScrollbar(const View& v) { return buildLayout(v).hasH; }
bool hasVScrollbar(const View& v) { return buildLayout(v).hasV; }

// The tallest an embed's card (and a card) gets in this view.
float cardH(const View& v)
{
    Layout L = buildLayout(v);
    return std::max(kU + 2 * kPad, L.areaH - addBlockH() - (rowsUi() && v.isWindow ? kCardTopWin : 0.f) - 2 * areaPad(v));
}

CuRect entryScreenRect(const View& v, const RowEntry& re)
{
    return { re.x - entryScroll(v, re), re.y, re.w, re.h };
}

bool findCardEntry(const View& v, int ci, RowEntry& out)
{
    for (const auto& re : buildRowLayout(v)) {
        if (re.kind == RowKind::Card && re.cardIdx == ci) { out = re; return true; }
    }
    return false;
}

bool findEmbedEntry(const View& v, CuInsert ins, RowEntry& out)
{
    for (const auto& re : buildRowLayout(v)) {
        if (re.kind == RowKind::Embed && re.insert == ins) { out = re; return true; }
    }
    return false;
}

CuRect cardRect(const View& v, int ci)
{
    RowEntry re{};
    return findCardEntry(v, ci, re) ? entryScreenRect(v, re) : CuRect{};
}

// Toolbar right end: [settings gear] [open in window], 25x25 each. The window button sits at the right edge like Cubase's own
// (Modulators zone: push-switch openInLowerzoneWindow, arrowTopRightIcon); the window view has the button too, with the arrow
// pointing back (arrowBottomLeftIcon), which does what closing the window does.
bool hasWindowSlot(const View& v) { return v.w >= kFieldW + 2 * kU + kBtnGap + 8.f; }
bool hasWindowBtn(const View& v) { return hasWindowSlot(v); }
CuRect windowBtnRect(const View& v) { return { v.w - kU, kBarTop, kU, kBarH }; }
bool hasSettingsBtn(const View& v) { return v.w >= kFieldW + kU + 8.f; }
CuRect settingsBtnRect(const View& v) { return { v.w - kU - (hasWindowBtn(v) ? kU + kBtnGap : 0.f), kBarTop, kU, kBarH }; }

// Placeholder of a view that does not own the embeds: while the window is open, a line of text, under it the window icon
// (brings the window to the front) and the button that brings the cards back; in an inactive project (no window open),
// only the line of text centred under the toolbar.
struct PhRects { CuRect text, icon, btn; };
const char* placeholderText()
{
    return windowOpen() ? T("Opened in a window", "已在窗口中打开")
                        : T("Shown in the active project", "已在激活的工程中显示");
}
const char* placeholderButton() { return T("Bring back", "收回"); }
PhRects placeholderRects(const View& v)
{
    bool win = windowOpen();
    float bw = std::ceil(v.canvas ? H->measureText(v.canvas, placeholderButton(), CU_FONT_LABEL) : 60.f) + 28.f;
    float total = win ? (kU + kPhGap + kU + kPhGap + kU) : kU;
    float y0 = kAreaTop + std::max(0.f, (v.h - kAreaTop - total) / 2.f);
    return { { 16, y0, std::max(0.f, v.w - 32), kU },
             win ? CuRect{ std::max(0.f, (v.w - kU) / 2.f), y0 + kU + kPhGap, kU, kU } : CuRect{},
             win ? CuRect{ std::max(0.f, (v.w - bw) / 2.f), y0 + 2 * (kU + kPhGap), bw, kU } : CuRect{} };
}

enum SettingsMenuId { SM_REEMBED_TRACK = 0, SM_REEMBED_TAB, SM_REOPEN_WIN, SM_DEFAULT_QC, SM_DEFAULT_LIST, SM_ALWAYS_ON_TOP };
bool alwaysOnTopApi();

std::vector<int> settingsMenuIds()
{
    std::vector<int> ids{ SM_REEMBED_TRACK, SM_REEMBED_TAB, SM_REOPEN_WIN };
    if (qcApi()) { ids.push_back(SM_DEFAULT_QC); ids.push_back(SM_DEFAULT_LIST); }
    if (alwaysOnTopApi()) ids.push_back(SM_ALWAYS_ON_TOP);
    return ids;
}

std::string settingsItemLabel(int id)
{
    switch (id) {
    case SM_REEMBED_TRACK: return T("Re-embed after switching tracks", "切换轨道后回来时重新嵌入");
    case SM_REEMBED_TAB:   return T("Re-embed after switching Lower Zone tabs", "切换下区标签后回来时重新嵌入");
    case SM_REOPEN_WIN:    return T("Reopen Cubase window after closing embed", "关闭嵌入后恢复 Cubase 窗口");
    case SM_DEFAULT_QC:    return T("Default view: Quick Controls", "默认显示：快速控制");
    case SM_DEFAULT_LIST:  return T("Default view: Parameter list", "默认显示：参数列表");
    case SM_ALWAYS_ON_TOP: return trCubase("Always on Top", "总在顶端");
    default: return "";
    }
}

bool settingsItemChecked(int id)
{
    switch (id) {
    case SM_REEMBED_TRACK: return S.reembedOnTrackSwitch;
    case SM_REEMBED_TAB:   return S.reembedOnTabSwitch;
    case SM_REOPEN_WIN:    return S.reopenCubaseWindow;
    case SM_DEFAULT_QC:    return S.defaultQc;
    case SM_DEFAULT_LIST:  return !S.defaultQc;
    case SM_ALWAYS_ON_TOP: return S.alwaysOnTop;
    default: return false;
    }
}

CuRect settingsMenuRect(const View& v)
{
    auto ids = settingsMenuIds();
    float mw = 220.f;
    for (int id : ids) {
        std::string lbl = settingsItemLabel(id);
        float tw = v.canvas ? H->measureText(v.canvas, lbl.c_str(), CU_FONT_LABEL) : 180.f;
        mw = std::max(mw, 26.f + std::ceil(tw) + 16.f);
    }
    mw = std::min(mw, std::max(120.f, v.w - 4.f));
    float mh = (float)ids.size() * kMenuRowH + 2.f * kMenuPadY;
    float mx = std::max(2.f, v.w - mw);
    float my = kBarTop + kBarH + 2.f;
    return { mx, my, mw, mh };
}

int hitSettingsMenu(const View& v, CuPoint p)
{
    if (!v.settingsOpen) return -1;
    CuRect m = settingsMenuRect(v);
    if (!inside(m, p)) return -1;
    auto ids = settingsMenuIds();
    int r = (int)((p.y - (m.y + kMenuPadY)) / kMenuRowH);
    return (r >= 0 && r < (int)ids.size()) ? r : -1;
}

// The row header's right-click menu and the menu of a drawer slot (Cubase has no generic popup menu in the mod API: drawn like the
// settings menu). A header has "Quick Controls" (ticked while the row's drawer is open), "Modulators below" (ticked while they are in a row
// under the inserts; on a track with modulators) and "Delete row" (not on the last row); a
// drawer slot has "Learn" (ticked while Cubase learns into it) and "Clear" (an assigned slot).
void paintRowMenu(const View& v);
enum { MI_QC = 1, MI_DELETE, MI_LEARN, MI_CLEAR, MI_MOD_BELOW };
struct MenuItem { std::string label; bool on = true, tick = false; int id = 0; };
std::vector<MenuItem> rowMenuItems(bool slotMenu, int rowId, int slot)
{
    std::vector<MenuItem> out;
    int ri = rowIndexOfId(rowId);
    const Row* r = ri >= 0 ? &M.rows[ri] : nullptr;
    if (slotMenu) {
        bool ok = r && r->qcOk && slot >= 0 && slot < CU_QC_SLOTS;
        if (tqcLearnApi()) out.push_back({ T("Learn", "学习"), ok, ok && r->qc[slot].learning, MI_LEARN });
        out.push_back({ T("Clear", "清除"), ok && r->qc[slot].assigned, false, MI_CLEAR });
    } else {
        if (tqcApi()) out.push_back({ trCubase("Quick Controls", "快速控制"), r != nullptr, r && r->qcOpen, MI_QC });
        if (modUi() && r && rowHasModSlot(*r)) out.push_back({ T("Modulators below", "调制器放在下面"), true, r->modBelow, MI_MOD_BELOW });
        out.push_back({ T("Delete row", "删除行"), M.rows.size() > 1, false, MI_DELETE });   // the last row cannot be deleted
    }
    return out;
}
std::vector<MenuItem> rowMenuItems(const View& v) { return rowMenuItems(v.rm.slotMenu, v.rm.rowId, v.rm.slot); }
CuRect rowMenuRectAt(const View& v, const std::vector<MenuItem>& items, CuPoint at)
{
    float tw = 80.f;
    for (const auto& it : items) tw = std::max(tw, v.canvas ? H->measureText(v.canvas, it.label.c_str(), CU_FONT_LABEL) : 80.f);
    float mw = std::max(110.f, 26.f + std::ceil(tw) + 16.f);
    float mh = (float)items.size() * kMenuRowH + 2.f * kMenuPadY;
    return { std::clamp(at.x, 2.f, std::max(2.f, v.w - mw - 2.f)), std::clamp(at.y, kAreaTop, std::max(kAreaTop, v.h - mh - 2.f)), mw, mh };
}
CuRect rowMenuItemRect(const CuRect& m, int k) { return { m.x + 2, m.y + kMenuPadY + k * kMenuRowH, m.w - 4, kMenuRowH }; }
int rowMenuItemAt(const View& v, CuPoint p)
{
    int n = (int)rowMenuItems(v).size();
    for (int k = 0; k < n; ++k)
        if (inside(rowMenuItemRect(v.rm.rect, k), p)) return k;
    return -1;
}
// The menu on top of the cards: the settings menu or the row menu (an embedded plug-in's child window is cut around it).
CuRect topMenuRect(const View& v)
{
    return v.settingsOpen ? settingsMenuRect(v) : v.rm.open ? v.rm.rect : CuRect{};
}

// Embedded card top bar layout (Cubase 16 VSTFxHeader in common.xml + a reference capture).
// Left: [Power|Bypass] [R|W] [a/b|<-] [SC|▾] [MIDI] [Preset|↑|↓|▾]
// Right (growing left from our Close button): [Functions ▾] [Mod] [QC|Lock|Focus] [×]
EmbedTopBarLayout embedTopBarLayout(const CuRect& cardR, const EmbedCard& ec)
{
    EmbedTopBarLayout l{};
    l.bar = { cardR.x + kPad, cardR.y + kPad, std::max(0.f, cardR.w - 2 * kPad), kEmbedTopBarH };
    float by = l.bar.y + kEmbedBarPadY;
    l.power  = { l.bar.x + kEmbedBarPadX, by, kEmbedBtnW, kEmbedBtnH };
    l.bypass = { l.power.x + kEmbedBtnW, by, kEmbedBtnW, kEmbedBtnH };

    float rx = l.bar.x + l.bar.w - kEmbedBarPadX;
    float minRightX = l.bypass.x + l.bypass.w + kEmbedGroupGap;

    l.close = { rx - kEmbedBtnW, by, kEmbedBtnW, kEmbedBtnH };
    rx = l.close.x;

    if (ec.hasTopbar) {
        if (ec.tb.hasQuickControls) {
            float gw = kEmbedBtnW + 2.f * kEmbedSmallBtnW; // 25 + 18 + 18 = 61 DIP
            if (rx - kEmbedGroupGap - gw >= minRightX) {
                float gx = rx - kEmbedGroupGap - gw;
                l.qc      = { gx, by, kEmbedBtnW, kEmbedBtnH };
                l.qcLock  = { gx + kEmbedBtnW, by, kEmbedSmallBtnW, kEmbedBtnH };
                l.qcFocus = { gx + kEmbedBtnW + kEmbedSmallBtnW, by, kEmbedSmallBtnW, kEmbedBtnH };
                rx = gx;
            }
        }
        if (ec.tb.supportsModulation) {
            if (rx - kEmbedGroupGap - kEmbedBtnW >= minRightX) {
                float gx = rx - kEmbedGroupGap - kEmbedBtnW;
                l.modulations = { gx, by, kEmbedBtnW, kEmbedBtnH };
                rx = gx;
            }
        }
        if (rx - kEmbedGroupGap - kEmbedBtnW >= minRightX) {
            float gx = rx - kEmbedGroupGap - kEmbedBtnW;
            l.functions = { gx, by, kEmbedBtnW, kEmbedBtnH };
            rx = gx;
        }
    }

    float lx = l.bypass.x + l.bypass.w;
    float maxLeftX = rx - kEmbedGroupGap;

    if (ec.hasTopbar) {
        if (ec.tb.hasAutomation && lx + kEmbedGroupGap + 2.f * kEmbedBtnW <= maxLeftX) {
            lx += kEmbedGroupGap;
            l.read  = { lx, by, kEmbedBtnW, kEmbedBtnH }; lx += kEmbedBtnW;
            l.write = { lx, by, kEmbedBtnW, kEmbedBtnH }; lx += kEmbedBtnW;
        }
        if (ec.tb.hasAB && lx + kEmbedGroupGap + 2.f * kEmbedBtnW <= maxLeftX) {
            lx += kEmbedGroupGap;
            l.ab     = { lx, by, kEmbedBtnW, kEmbedBtnH }; lx += kEmbedBtnW;
            l.abCopy = { lx, by, kEmbedBtnW, kEmbedBtnH }; lx += kEmbedBtnW;
        }
        if (ec.tb.hasSidechain && lx + kEmbedGroupGap + kEmbedBtnW + kEmbedSmallBtnW <= maxLeftX) {
            lx += kEmbedGroupGap;
            l.scActive = { lx, by, kEmbedBtnW, kEmbedBtnH };      lx += kEmbedBtnW;
            l.scSetup  = { lx, by, kEmbedSmallBtnW, kEmbedBtnH }; lx += kEmbedSmallBtnW;
        }
        if (ec.tb.hasMidiInput && lx + kEmbedMidiPadL + kEmbedMidiW <= maxLeftX) {
            lx += kEmbedMidiPadL;
            l.midiLed = { lx, by, kEmbedMidiW, kEmbedBtnH }; lx += kEmbedMidiW;
        }
        float fixedPresetW = 2.f * kEmbedStepBtnW + kEmbedSmallBtnW; // 19 + 19 + 18 = 56 DIP
        float availPresetW = maxLeftX - (lx + kEmbedGroupGap);
        if (availPresetW >= kEmbedPresetMinFieldW + fixedPresetW) {
            lx += kEmbedGroupGap;
            float fw = std::min(kEmbedPresetFieldW, availPresetW - fixedPresetW);
            l.presetField = { lx, by, fw, kEmbedBtnH };              lx += fw;
            l.presetPrev  = { lx, by, kEmbedStepBtnW, kEmbedBtnH };  lx += kEmbedStepBtnW;
            l.presetNext  = { lx, by, kEmbedStepBtnW, kEmbedBtnH };  lx += kEmbedStepBtnW;
            l.presetMenu  = { lx, by, kEmbedSmallBtnW, kEmbedBtnH };
        }
    }
    return l;
}

CuRect embedTopButtonRect(const EmbedTopBarLayout& tb, int ebtn)
{
    switch (ebtn) {
    case EBTN_ACTIVE:       return tb.power;
    case EBTN_BYPASS:       return tb.bypass;
    case EBTN_READ:         return tb.read;
    case EBTN_WRITE:        return tb.write;
    case EBTN_AB:           return tb.ab;
    case EBTN_AB_COPY:      return tb.abCopy;
    case EBTN_SC_ACTIVE:    return tb.scActive;
    case EBTN_SC_SETUP:     return tb.scSetup;
    case EBTN_MIDI_LED:     return tb.midiLed;
    case EBTN_PRESET_FIELD: return tb.presetField;
    case EBTN_PRESET_PREV:  return tb.presetPrev;
    case EBTN_PRESET_NEXT:  return tb.presetNext;
    case EBTN_PRESET_MENU:  return tb.presetMenu;
    case EBTN_FUNCTIONS:    return tb.functions;
    case EBTN_MODULATIONS:  return tb.modulations;
    case EBTN_QC:           return tb.qc;
    case EBTN_QC_LOCK:      return tb.qcLock;
    case EBTN_QC_FOCUS:     return tb.qcFocus;
    case EBTN_CLOSE:        return tb.close;
    default:                return {};
    }
}

void refreshEmbedTopbar(EmbedCard& ec)
{
    if (!topbarApi() || !ec.insert) {
        ec.hasTopbar = false;
        ec.tb = {};
        ec.presetName.clear();
        ec.qcLockedName.clear();
        return;
    }
    CuInsertTopbarState st{};
    st.structSize = sizeof(st);
    if (H->insertTopbarState(ec.insert, &st) == 0) {
        ec.tb = st;
        ec.hasTopbar = true;
    } else {
        ec.hasTopbar = false;
        ec.tb = {};
    }
    char buf[256]{};
    if (H->insertPresetName(ec.insert, buf, sizeof buf) > 0) ec.presetName = buf;
    else ec.presetName.clear();
    buf[0] = 0;
    if (ec.hasTopbar && ec.tb.hasQuickControls && ec.tb.qcFocusLock == CU_QC_FOCUS_LOCKED_OTHER) {
        if (H->insertQcFocusLockedName(ec.insert, buf, sizeof buf) > 0) ec.qcLockedName = buf;
        else ec.qcLockedName.clear();
    } else {
        ec.qcLockedName.clear();
    }
}

void refreshAllEmbedTopbars(View& v)
{
    std::vector<CuInsert> keys;
    keys.reserve(v.embeds.size());
    for (const auto& [ins, ec] : v.embeds) keys.push_back(ins);
    for (CuInsert ins : keys) {
        if (!viewAlive(&v)) return;
        auto it = v.embeds.find(ins);
        if (it == v.embeds.end()) continue;
        refreshEmbedTopbar(it->second);
    }
}

CuRect embedVBarRect(const CuRect& cardR, const RowEntry& re)
{
    if (!re.needVBar) return {};
    return { cardR.x + cardR.w - kPad - kVBarW, cardR.y + kPad + re.topH, kVBarW, re.plugViewH };
}

CuRect embedVBarThumbTrack(CuRect vb)
{
    return { vb.x + 2.f, vb.y + kVArrowH, std::max(0.f, vb.w - 4.f), std::max(0.f, vb.h - 2.f * kVArrowH) };
}

// Card header (one 25 px row, inset 5): single slot cell [power | bypass | N: name | e | ▼]
CuRect headerCellRect(const CuRect& c) { return { c.x + kPad, c.y + kPad, std::max(0.f, c.w - 2 * kPad), kU }; }
CuRect foldBtn(const CuRect& c) { return { c.x + kPad, c.y + kPad, kFoldBtnW, kU }; }   // the section chevron, first in the cell
CuRect activeBtn(const CuRect& c) { return { c.x + kPad + kFoldBtnW, c.y + kPad, kU, kU }; }
CuRect bypassBtn(const CuRect& c) { return { c.x + kPad + kFoldBtnW + kU, c.y + kPad, kU, kU }; }
CuRect selectBtn(const CuRect& c) { return { c.x + c.w - kPad - kU, c.y + kPad, kU, kU }; }
CuRect editorBtn(const CuRect& c)
{
    return { c.x + c.w - kPad - (canAdd() ? 2 : 1) * kU, c.y + kPad, kU, kU };
}
CuRect titleRect(const CuRect& c)
{
    CuRect cell = headerCellRect(c);
    float l = cell.x + kFoldBtnW + 2 * kU;
    return { l, cell.y, std::max(0.f, editorBtn(c).x - l), cell.h };
}
// A folded card: one tall state cell (the header cell stood on its end): chevron, power, bypass from the top, the name
// then e and the plug-in chooser under them, and the name below those reading bottom to top. A low card cannot hold them all:
// they drop in this order as the room shrinks, the plug-in chooser first, then e, bypass and power (the chevron always stays; a click anywhere else on the
// strip unfolds too), so nothing overlaps and every drawn control can be hit. The rects of dropped controls are empty.
CuRect stripCell(const CuRect& c) { return { c.x + kPad, c.y + kPad, kU, std::max(0.f, c.h - 2 * kPad) }; }
struct StripKeep { bool act, byp, ed, sel; };
StripKeep stripKeep(const CuRect& c)
{
    float room = stripCell(c).h - kFoldBtnW;
    StripKeep k{};
    auto take = [&](bool& f) { if (room >= kU) { f = true; room -= kU; } };
    take(k.act);
    if (k.act) take(k.byp);
    if (k.byp) take(k.ed);
    if (k.ed && canAdd()) take(k.sel);
    return k;
}
float stripTopEnd(const CuRect& c)      // below the last control of the top stack
{
    StripKeep k = stripKeep(c);
    return stripCell(c).y + kFoldBtnW + ((k.act ? 1 : 0) + (k.byp ? 1 : 0) + (k.ed ? 1 : 0) + (k.sel ? 1 : 0)) * kU;
}
float stripBottomStart(const CuRect& c) // the name runs to the bottom end of the cell
{
    CuRect s = stripCell(c);
    return s.y + s.h;
}
CuRect stripFoldBtn(const CuRect& c) { CuRect s = stripCell(c); return { s.x, s.y, kU, kFoldBtnW }; }
CuRect stripActiveBtn(const CuRect& c)
{
    CuRect s = stripCell(c);
    return stripKeep(c).act ? CuRect{ s.x, s.y + kFoldBtnW, kU, kU } : CuRect{};
}
CuRect stripBypassBtn(const CuRect& c)
{
    CuRect s = stripCell(c);
    return stripKeep(c).byp ? CuRect{ s.x, s.y + kFoldBtnW + kU, kU, kU } : CuRect{};
}
// The end of the header ([e | v], in that order) follows bypass in the top stack.
CuRect stripEditorBtn(const CuRect& c)
{
    CuRect s = stripCell(c);
    return stripKeep(c).ed ? CuRect{ s.x, s.y + kFoldBtnW + 2 * kU, kU, kU } : CuRect{};
}
CuRect stripSelectBtn(const CuRect& c)
{
    CuRect s = stripCell(c);
    return stripKeep(c).sel ? CuRect{ s.x, s.y + kFoldBtnW + 3 * kU, kU, kU } : CuRect{};
}
CuRect stripNameRect(const CuRect& c)   // the text runs along its height, from the bottom
{
    CuRect s = stripCell(c);
    float top = stripTopEnd(c) + 6.f;
    float bottom = stripBottomStart(c) - 6.f;
    return { s.x, top, kU, std::max(0.f, bottom - top) };
}
CuRect bodyRect(const CuRect& c)   // under the header: the tool row, then what the view shows (no cell of its own)
{
    float y = c.y + kPad + kU + kPad;
    return { c.x + kPad, y, c.w - 2 * kPad, std::max(0.f, c.y + c.h - kPad - y) };
}
constexpr float kSegQcW = 30, kSegListW = 36, kSegW = kSegQcW + kSegListW;
CuRect toolRow(const CuRect& c)   // the fixed tool row at the top of the parameter area, both modes: on the card, 25 high like the header buttons
{
    CuRect b = bodyRect(c);
    return { b.x, b.y, b.w, kCardToolH };
}
CuRect underToolRow(const CuRect& c)   // the cells of the view: the 8 Quick Controls slots, or the parameter list
{
    CuRect b = bodyRect(c);
    float top = b.y + kCardToolH + kToolGap;
    return { b.x, top, b.w, std::max(0.f, b.y + b.h - top) };
}
// [QC | List] at the right end of the tool row
CuRect segQcRect(const CuRect& c)   { CuRect t = toolRow(c); return { t.x + t.w - kSegW, t.y, kSegQcW, kCardToolH }; }
CuRect segListRect(const CuRect& c) { CuRect t = toolRow(c); return { t.x + t.w - kSegListW, t.y, kSegListW, kCardToolH }; }
CuRect qcToolBtn(const CuRect& c, int k) { CuRect t = toolRow(c); return { t.x + k * kQcBtnW, t.y, kQcBtnW, kCardToolH }; }
CuRect searchRect(const CuRect& c)
{
    CuRect t = toolRow(c);
    float seg = qcApi() ? kSegW + kToolGap : 0.f;
    return { t.x, t.y, std::max(0.f, t.w - seg), kCardToolH };
}
CuRect clearBtn(const CuRect& c) { CuRect s = searchRect(c); return { s.x + s.w - 20, s.y, 20, s.h }; }
CuRect searchText(const CuRect& c)   // the text inside the search field (after the icon)
{
    CuRect s = searchRect(c);
    return { s.x + 22, s.y, std::max(0.f, s.w - 46), s.h };
}
CuRect listCell(const CuRect& c) { return underToolRow(c); }   // the rounded cell that holds the parameter list
CuRect listRect(const CuRect& c)   // the rows' area inside that cell (3 above and below)
{
    CuRect cell = listCell(c);
    return { cell.x, cell.y + 3, cell.w, std::max(0.f, cell.h - 6) };
}
// Parameter list overlay scrollbar at the list's right edge; card row h-scrollbar in its own 12 px row below the cards.
CuRect listBar(const CuRect& lr) { return { lr.x + lr.w - kScrollW - 2, lr.y + 2, kScrollW, std::max(0.f, lr.h - 4) }; }
CuRect listBarHit(const CuRect& lr) { return { lr.x + lr.w - kScrollW - 6, lr.y, kScrollW + 6, lr.h }; }
// With the modulators' divider the bar stands under the inserts' side only (the panel beside it scrolls its own cards).
CuRect hbarTrack(const View& v, const Layout& L)
{
    float w = L.split ? L.aRight + rowsPad() : L.viewW;
    return { 0, v.h - kHBarH, std::max(0.f, w), kHBarH };
}
bool hbarOn(const View& v, const Layout& L)
{
    return L.hasH && L.hmax > 0.5f && hbarTrack(v, L).w > 2 * kHArrowW;   // no room for a track: no bar
}
CuRect hbarThumbTrack(const CuRect& b)
{
    return { b.x + kHArrowW, b.y + 2, std::max(0.f, b.w - 2 * kHArrowW), std::max(0.f, b.h - 4) };
}
// Thumb: track length * view / total (min 20), placed at pos / (total - view).
CuRect thumbRect(CuRect t, bool vertical, float view, float total, float pos)
{
    float len = vertical ? t.h : t.w;
    float th = std::min(len, std::max(20.f, len * view / std::max(1.f, total)));
    float at = (len - th) * std::clamp(pos / std::max(1.f, total - view), 0.f, 1.f);
    return vertical ? CuRect{ t.x, t.y + at, t.w, th } : CuRect{ t.x + at, t.y, th, t.h };
}
CuRect hbarThumb(const View& v, const Layout& L)
{
    CuRect b = hbarTrack(v, L);
    return thumbRect(hbarThumbTrack(b), false, b.w, b.w + L.hmax, v.hscroll);
}

// ---- rows: headers, the add button, the vertical scrollbar ----------------------------------------------------------------
CuRect headerRect(const Band& b) { return { rowsPad(), b.y, kHdrW, b.h + b.dh }; }
// A row's frame: the band, its drawer and `rowsPad()` all round, across the canvas (the cards slide under its inner right edge).
CuRect rowFrameRect(const Layout& L, const Band& b) { return { 0, b.y - rowsPad(), L.viewW, b.h + b.dh + 2 * rowsPad() }; }
// Where the cards of a row stop on the right: inside the row's frame.
float rowsRight(const Layout& L) { return L.viewW - rowsPad(); }
float areaRight(const View& v, const Layout& L) { return L.viewW - areaPad(v); }
CuRect headerCloseRect(const CuRect& h) { return { h.x + h.w - 6 - kHdrClose, h.y + 6, kHdrClose, kHdrClose }; }
CuRect headerQcRect(const CuRect& h) { return { h.x + h.w - 6 - kHdrQcW, h.y + 26, kHdrQcW, kToolH }; }   // right of the row number
float headerModY() { return 26 + (tqcApi() ? kToolH + 4 : 0.f); }   // under the QC button when there is one (an older core has none)
CuRect headerModRect(const CuRect& h) { return { h.x + h.w - 6 - kHdrQcW, h.y + headerModY(), kHdrQcW, kToolH }; }   // the modulators below / beside the inserts
bool headerHasMod(const Row& r, const CuRect& h) { return modUi() && rowHasModSlot(r) && h.h >= headerModY() + kToolH + 12; }

// The header (and its close box, only while there is more than one row; its QC button) under `p`, as a Model::rows index.
bool hitHeader(const View& v, CuPoint p, int& rowOut, bool& closeOut, bool* qcOut = nullptr, bool* modOut = nullptr)
{
    if (qcOut) *qcOut = false;
    if (modOut) *modOut = false;
    if (!rowsUi() || !ownsEmbeds(v) || p.y < kAreaTop) return false;
    Layout L = buildLayout(v);
    if (p.y >= kAreaTop + L.areaH || p.x >= L.viewW) return false;
    for (const Band& b : L.bands) {
        CuRect h = headerRect(b);
        if (!inside(h, p)) continue;
        rowOut = b.row;
        closeOut = M.rows.size() > 1 && inside(headerCloseRect(h), p);
        if (qcOut) *qcOut = !closeOut && tqcApi() && inside(headerQcRect(h), p);
        if (modOut) *modOut = !closeOut && headerHasMod(M.rows[b.row], h) && inside(headerModRect(h), p);
        return true;
    }
    return false;
}

bool hitAddBtn(const View& v, CuPoint p)
{
    if (!rowsUi() || !ownsEmbeds(v) || p.y < kAreaTop) return false;
    Layout L = buildLayout(v);
    return p.y < kAreaTop + L.areaH && inside(L.addBtn, p);
}

CuRect rowsVBarTrack(const Layout& L) { return { L.viewW, kAreaTop, kVBarW, L.areaH }; }
int hitRowsVBar(const View& v, CuPoint p)
{
    if (!ownsEmbeds(v)) return VBAR_NONE;
    Layout L = buildLayout(v);
    if (!L.hasV) return VBAR_NONE;
    CuRect b = rowsVBarTrack(L);
    if (!inside(b, p)) return VBAR_NONE;
    if (p.y < b.y + kVArrowH) return VBAR_UP;
    if (p.y >= b.y + b.h - kVArrowH) return VBAR_DOWN;
    CuRect th = thumbRect({ b.x + 2.f, b.y + kVArrowH, std::max(0.f, b.w - 4.f), std::max(0.f, b.h - 2.f * kVArrowH) }, true, L.areaH, L.totalH,
                          std::clamp(v.vscroll, 0.f, std::max(0.f, L.totalH - L.areaH)));
    return inside(th, p) ? VBAR_THUMB : VBAR_TRACK;
}
// "Slot N" tile: 25 px banner, then the plus filling the rest
CuRect tileBanner(const CuRect& c) { return { c.x + kPad, c.y + kPad, c.w - 2 * kPad, kU }; }
CuRect tileCell(const CuRect& c)
{
    float y = c.y + kPad + kU + kPad;
    return { c.x + kPad, y, c.w - 2 * kPad, std::max(0.f, c.y + c.h - kPad - y) };
}

const char* modDividerLabel() { return T("Modulators", "调制器"); }

// ---- model helpers -------------------------------------------------------------------
std::string trimSpaces(const char* s)
{
    if (!s) return {};
    const char* a = s;
    while (*a == ' ' || *a == '\t') ++a;
    const char* b = a + std::strlen(a);
    while (b > a && (b[-1] == ' ' || b[-1] == '\t')) --b;
    return std::string(a, b);
}

bool endsWithStr(const std::string& s, const std::string& suf)
{
    return suf.size() <= s.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

std::string formatParamDisplay(const CuParamInfo& info, double val, const char* raw)
{
    std::string text = trimSpaces(raw);
    if (text.empty()) {
        if (info.stepCount > 0) return std::to_string((int)std::lround(val * info.stepCount));
        char fb[32];
        std::snprintf(fb, sizeof fb, "%.1f%%", val * 100.0);
        return fb;
    }
    std::string u = trimSpaces(info.units);
    if (!u.empty() && !endsWithStr(text, u)) text += " " + u;
    return text;
}

void updateDisplay(const Card& c, Param& p)
{
    char buf[128] = {};
    H->paramToString(c.insert, p.info.id, p.value, buf, sizeof buf);
    p.display = formatParamDisplay(p.info, p.value, buf);
    p.valLoaded = true;
}

void ensureParamVal(const Card& c, Param& p)
{
    if (p.valLoaded) return;
    p.value = H->paramGet(c.insert, p.info.id);
    updateDisplay(c, p);
}

float measurePadded(CuCanvas c, const char* s, CuFontRole f)
{
    if (!c || !s || !*s) return 0.f;
    // +2 DIP absorbs DirectWrite float rounding (trailing alignment near 10000 DIP)
    // and tight glyph-edge clipping at fractional DPI scales.
    return std::ceil(H->measureText(c, s, f)) + 2.f;
}

float rowBodyW(CuCanvas c, const Param& p)
{
    float nw = measurePadded(c, p.info.title, CU_FONT_LABEL);
    float vw = measurePadded(c, p.display.c_str(), CU_FONT_DATA);
    float gap = (nw > 0 && vw > 0) ? kRowGap : 0.f;
    return kRowChromeW + nw + gap + vw;
}

void sizeCard(CuCanvas c, Card& card)
{
    if (M.fixedBodyW > 0) { card.bodyW = M.fixedBodyW; card.sized = true; return; }
    float w = kBodyW;
    if (c) {
        // Check the longest parameter titles first: plug-ins with hundreds/thousands of parameters usually hit kMaxBodyW
        // on the very first candidate instead of measuring hundreds of short rows with DirectWrite.
        constexpr size_t kTopN = 16;
        struct Cand { size_t len; size_t idx; };
        Cand top[kTopN]{};
        size_t nTop = 0;
        for (size_t i = 0; i < card.params.size(); ++i) {
            size_t len = std::strlen(card.params[i].info.title) + std::strlen(card.params[i].info.units);
            if (nTop < kTopN) {
                top[nTop++] = { len, i };
            } else {
                size_t minJ = 0;
                for (size_t j = 1; j < kTopN; ++j) if (top[j].len < top[minJ].len) minJ = j;
                if (len > top[minJ].len) top[minJ] = { len, i };
            }
        }
        std::sort(top, top + nTop, [](const Cand& a, const Cand& b) { return a.len > b.len; });
        for (size_t j = 0; j < nTop; ++j) {
            auto& p = card.params[top[j].idx];
            ensureParamVal(card, p);
            w = std::max(w, rowBodyW(c, p));
            if (w >= kMaxBodyW) break;
        }
        if (w < kMaxBodyW) {
            for (auto& p : card.params) {   // plug-ins can have thousands of parameters: stop at the cap
                ensureParamVal(card, p);
                w = std::max(w, rowBodyW(c, p));
                if (w >= kMaxBodyW) break;
            }
        }
        card.sized = true;
    }
    card.bodyW = std::min(w, kMaxBodyW);
}

bool growCardWidth(CuCanvas c, Card& card, const Param& p)
{
    if (M.fixedBodyW > 0 || !c || card.bodyW >= kMaxBodyW) return false;
    float w = std::min(rowBodyW(c, p), kMaxBodyW);
    if (w <= card.bodyW) return false;
    card.bodyW = w;
    return true;
}

bool paramDrag(const Drag& d)
{
    return d.on && !d.hscroll && !d.vscroll && !d.embedVScroll && !d.rowsVScroll && !d.hbarPart && !d.embedVBarPart && !d.rowsVBarPart &&
           !d.embedGrip && !d.tqc && !d.divider;
}

bool anyParamDrag()
{
    for (const View* vw : g_views)
        if (vw && (paramDrag(vw->drag) || (vw->drag.on && vw->drag.tqc))) return true;
    return false;
}

void flushWheelEdit()
{
    if (!M.wheel.active) return;
    if (M.wheel.tqc) {
        if (M.wheel.tqcTrack)
            H->trackQcEdit(M.wheel.tqcTrack, M.wheel.tqcSlot, CU_QC_EDIT_END, 0);
    } else if (M.wheel.insert) {
        H->paramEndEdit(M.wheel.insert, M.wheel.paramId);
    }
    M.wheel = {};
}

void endDrag(View& v)
{
    if (paramDrag(v.drag) && v.drag.began && v.drag.insert) H->paramEndEdit(v.drag.insert, v.drag.paramId);
    if (v.drag.on && v.drag.tqc && v.drag.began && v.drag.tqcTrack) {
        int rc = H->trackQcEdit(v.drag.tqcTrack, v.drag.tqcSlot, CU_QC_EDIT_END, 0);
        H->log(H, CU_LOG_INFO, "track QC edit: track %p slot %d, gesture ended (%d)", (void*)v.drag.tqcTrack, v.drag.tqcSlot + 1, rc);
    }
    if (v.drag.on && v.drag.vscroll) {
        auto it = v.cv.find(v.drag.insert);
        if (it != v.cv.end()) it->second.barUsed = nowMs();
    }
    if (v.drag.on && v.canvas) H->canvasCaptureMouse(v.canvas, 0);
    if (v.drag.on && v.drag.divider) { saveSplitW(); v.syncDeferred = true; }   // where the divider was let go stays; the embeds are fitted again once it is let go
    if (v.drag.on && v.drag.embedGrip) v.syncDeferred = true;   // the zone follows the user's new size on release (timer)
    v.drag = {};
}

int cardIndex(CuInsert ins)
{
    for (int i = 0; i < (int)M.cards.size(); ++i) if (M.cards[i].insert == ins) return i;
    return -1;
}

void indexParams(Card& c)
{
    c.byId.clear();
    c.byId.reserve(c.params.size() + c.extra.size());
    for (auto& p : c.params) c.byId[p.info.id] = &p;
    for (auto& p : c.extra) c.byId.emplace(p.info.id, &p);   // a QC slot may point at a parameter the list hides
}

void ensureCardParams(CuCanvas canvas, Card& c, bool wantSize)
{
    if (!c.paramsLoaded) {
        int pc = H->paramCount(c.insert);
        c.params.clear();
        c.extra.clear();
        c.params.reserve(pc);
        for (int k = 0; k < pc; ++k) {
            Param p;
            if (H->paramInfo(c.insert, k, &p.info) != 0) continue;
            bool unlisted = (p.info.flags & (kParamHidden | kParamProgramChange | kParamBypass)) != 0;
            p.index = k;
            p.readOnly = (p.info.flags & kParamReadOnly) != 0;
            p.lower = lower(p.info.title);
            (unlisted ? c.extra : c.params).push_back(std::move(p));
        }
        c.paramsLoaded = true;
        c.rawParamCount = pc;
        c.paramsGen = g_nextParamsGen++;
        int cg = H->paramInfo(c.insert, CU_PARAM_GENERATION, nullptr);
        if (cg > 0) c.coreParamGen = cg;
        indexParams(c);
    }
    if (wantSize && !c.sized && (canvas || M.fixedBodyW > 0)) sizeCard(canvas, c);
}

bool sameParamMeta(const CuParamInfo& a, const CuParamInfo& b)
{
    return a.id == b.id && a.stepCount == b.stepCount && a.flags == b.flags &&
           std::fabs(a.defaultNormalized - b.defaultNormalized) <= 1e-9 &&
           std::strcmp(a.title, b.title) == 0 && std::strcmp(a.units, b.units) == 0;
}

// Re-queries a card's parameter list after restartComponent (CU_EVENT_PARAMS_CHANGED) or a paramCount mismatch.
// Leaves the card untouched when count, ids, titles, units, stepCount and flags all match.
bool refreshCardParams(CuCanvas canvas, Card& c)
{
    int pc = H->paramCount(c.insert);
    std::vector<Param> newParams, newExtra;
    newParams.reserve(pc);
    for (int k = 0; k < pc; ++k) {
        Param p;
        if (H->paramInfo(c.insert, k, &p.info) != 0) continue;
        bool unlisted = (p.info.flags & (kParamHidden | kParamProgramChange | kParamBypass)) != 0;
        p.index = k;
        p.readOnly = (p.info.flags & kParamReadOnly) != 0;
        p.lower = lower(p.info.title);
        (unlisted ? newExtra : newParams).push_back(std::move(p));
    }
    int cg = H->paramInfo(c.insert, CU_PARAM_GENERATION, nullptr);
    if (cg > 0) c.coreParamGen = cg;
    c.rawParamCount = pc;
    bool same = newParams.size() == c.params.size() && newExtra.size() == c.extra.size();
    for (size_t i = 0; same && i < newParams.size(); ++i)
        same = sameParamMeta(newParams[i].info, c.params[i].info);
    for (size_t i = 0; same && i < newExtra.size(); ++i)
        same = sameParamMeta(newExtra[i].info, c.extra[i].info);
    if (same) return false;

    c.params = std::move(newParams);
    c.extra = std::move(newExtra);
    c.paramsLoaded = true;
    c.paramsGen = g_nextParamsGen++;
    c.sized = false;
    indexParams(c);
    if (canvas || M.fixedBodyW > 0) sizeCard(canvas, c);
    forEachView([&](View& v) {
        if (paramDrag(v.drag) && v.drag.insert == c.insert && !c.byId.count(v.drag.paramId)) endDrag(v);
    });
    if (M.wheel.active && !M.wheel.tqc && M.wheel.insert == c.insert && !c.byId.count(M.wheel.paramId))
        flushWheelEdit();
    return true;
}

Param* findParam(CuInsert ins, uint32_t id, Card** cardOut = nullptr)
{
    int ci = cardIndex(ins);
    if (ci < 0) return nullptr;
    if (!M.cards[ci].paramsLoaded) ensureCardParams(nullptr, M.cards[ci], false);
    auto it = M.cards[ci].byId.find(id);
    if (it == M.cards[ci].byId.end()) return nullptr;
    ensureParamVal(M.cards[ci], *it->second);
    if (cardOut) *cardOut = &M.cards[ci];
    return it->second;
}

// ---- Quick Controls: learn, name dropdown, remove-all confirmation -------------------------------------
bool isLearning(CuInsert ins)
{
    auto it = M.qcUi.find(ins);
    return it != M.qcUi.end() && it->second.learning;
}

bool anyLearning()
{
    for (const auto& kv : M.qcUi)
        if (kv.second.learning) return true;
    return false;
}

void refreshQcOf(CuInsert ins)
{
    int ci = cardIndex(ins);
    if (ci >= 0 && readQc(M.cards[ci])) invalidateAll();
}

void setLearn(CuInsert ins, bool on, const char* why)
{
    if (!qcApi() || !ins) return;
    auto& u = M.qcUi[ins];
    if (on) {
        if (u.learning) return;
        bool ok = H->insertQcLearn(H, ins, 1) == 0;
        u.learning = ok;
        H->log(H, ok ? CU_LOG_INFO : CU_LOG_WARN, "QC learn %s: insert %p, slot %d selected (%s)",
               ok ? "on" : "could not start", (void*)ins, u.sel + 1, why);
    } else if (u.learning) {
        H->insertQcLearn(H, ins, 0);
        u.learning = false;
        H->log(H, CU_LOG_INFO, "QC learn off: insert %p (%s)", (void*)ins, why);
    }
    invalidateAll();
}

void stopAllLearn(const char* why)
{
    std::vector<CuInsert> on;
    for (const auto& kv : M.qcUi)
        if (kv.second.learning) on.push_back(kv.first);
    for (CuInsert i : on) setLearn(i, false, why);
}

// A touch of a control in the plug-in's own GUI assigns that parameter to the selected slot; the selection moves on
// and learn stays on (the demo's behaviour; Cubase's own learn does not advance). The core ends the session when the
// insert goes, the track or project changes: it then answers -1 and the card shows learn off.
void pumpLearn()
{
    bool changed = false;
    for (auto& [ins, u] : M.qcUi) {
        if (!u.learning) continue;
        for (int guard = 0; guard < 8; ++guard) {
            uint32_t pid = 0;
            int r = H->insertQcLearnPoll(H, ins, &pid);
            if (r < 0) {
                u.learning = false;
                changed = true;
                H->log(H, CU_LOG_INFO, "QC learn ended by the core: insert %p", (void*)ins);
                break;
            }
            if (r == 0) break;
            int slot = std::clamp(u.sel, 0, CU_QC_SLOTS - 1);
            bool ok = H->insertQcAssign(ins, slot, pid) == 0;
            H->log(H, ok ? CU_LOG_INFO : CU_LOG_WARN, "QC learn: ParamID %u touched -> slot %d %s", pid, slot + 1,
                   ok ? "assigned" : "refused");
            if (ok) u.sel = (slot + 1) % CU_QC_SLOTS;
            refreshQcOf(ins);
            changed = true;
        }
    }
    if (changed) invalidateAll();
}

std::string paramLabel(const Param& p)
{
    if (p.info.title[0]) return p.info.title;
    return zh() ? "（无名 " + std::to_string(p.index + 1) + "）"
                : "(unnamed " + std::to_string(p.index + 1) + ")";
}

const char* noneLabel() { return T("(none)", "（无）"); }

void closeDropdown(View& v)
{
    if (!v.dd.open) return;
    v.dd = {};
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
}

void closeConfirm(View& v)
{
    if (!v.cf.open) return;
    v.cf = {};
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
}

// Opens upward from the name box, as Cubase's menus do; with too little room above it flips down.
// Every parameter the list shows, plus those the list hides (hidden / bypass / program change) while a slot points at them,
// in the plug-in's own order; "(none)" first.
std::vector<DdItem> nameItems(const Card& card, int slot)
{
    const CuQcSlot& sl = card.qc[slot];
    std::vector<const Param*> ps;
    ps.reserve(card.params.size() + 4);
    for (const auto& p : card.params) ps.push_back(&p);
    for (const auto& p : card.extra)
        for (int k = 0; k < CU_QC_SLOTS; ++k)
            if (card.qc[k].assigned && card.qc[k].paramKnown && card.qc[k].paramId == p.info.id) { ps.push_back(&p); break; }
    std::stable_sort(ps.begin(), ps.end(), [](const Param* a, const Param* b) { return a->index < b->index; });
    std::vector<DdItem> items;
    items.reserve(ps.size() + 1);
    items.push_back({ noneLabel(), 0, true, !sl.assigned });
    for (const Param* p : ps)
        items.push_back({ paramLabel(*p), p->info.id, p->info.title[0] == 0,
                          sl.assigned && sl.paramKnown && sl.paramId == p->info.id });
    return items;
}

void placeDropdown(View& v, Dropdown& d, CuRect box)
{
    int n = (int)d.items.size();
    float w = std::min(std::min(kDdMaxW, std::max(kDdMinW, box.w + 70.f)), std::max(80.f, v.w - 8.f));
    float rows = (float)std::min(n, kDdMaxRows);
    float top = kAreaTop, bot = v.h - (hasHScrollbar(v) ? kHBarH : 0.f);
    float above = box.y - 2 - top, below = bot - (box.y + box.h + 2);
    float fit = std::max(1.f, std::floor((std::max(above, below) - 2 * kDdPadY) / kDdRowH));
    rows = std::min(rows, fit);
    float h = rows * kDdRowH + 2 * kDdPadY;
    float x = std::clamp(box.x, 4.f, std::max(4.f, v.w - w - 4.f));
    float y;
    if (h <= above) y = box.y - 2 - h;
    else if (h <= below) y = box.y + box.h + 2;
    else y = above >= below ? box.y - 2 - h : box.y + box.h + 2;
    d.rect = { x, y, w, h };
    int cur = 0;
    for (int k = 0; k < n; ++k) if (d.items[k].tick) { cur = k; break; }
    float maxS = std::max(0.f, n * kDdRowH - (h - 2 * kDdPadY));
    d.scroll = std::clamp(cur * kDdRowH - (rows * 0.5f - 0.5f) * kDdRowH, 0.f, maxS);
}

void openDropdown(View& v, Card& card, int slot, CuRect box)
{
    ensureCardParams(v.canvas, card, false);
    v.settingsOpen = false;
    closeConfirm(v);
    Dropdown d;
    d.open = true;
    d.ins = card.insert;
    d.slot = slot;
    d.items = nameItems(card, slot);
    placeDropdown(v, d, box);
    v.dd = std::move(d);
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
}

// A discrete slot (Cubase's down-arrow button): its steps, the current one ticked.
void openValueDropdown(View& v, Card& card, int slot, Param& p, CuRect box)
{
    int steps = p.info.stepCount;
    if (steps <= 0 || steps > 255) return;
    v.settingsOpen = false;
    closeConfirm(v);
    Dropdown d;
    d.open = true;
    d.values = true;
    d.ins = card.insert;
    d.slot = slot;
    d.paramId = p.info.id;
    double cur = H->paramGet(card.insert, p.info.id);
    int curStep = (int)std::lround(cur * steps);
    for (int k = 0; k <= steps; ++k) {
        char buf[96] = {};
        H->paramToString(card.insert, p.info.id, (double)k / steps, buf, sizeof buf);
        std::string txt = trimSpaces(buf);
        d.items.push_back({ txt.empty() ? std::to_string(k) : txt, (uint32_t)k, false, k == curStep });
    }
    placeDropdown(v, d, box);
    v.dd = std::move(d);
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
}

void oneShotEdit(CuCanvas c, Card& card, Param& p, double val);

void ddPick(View& v, int item)
{
    Dropdown d = v.dd;
    int ci = cardIndex(d.ins);
    v.dd = {};
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
    if (ci < 0 || item < 0 || item >= (int)d.items.size()) return;
    Card& card = M.cards[ci];
    if (d.values) {
        if (Param* p = findParam(d.ins, d.paramId)) {
            int steps = std::max(1, p->info.stepCount);
            oneShotEdit(v.canvas, card, *p, (double)d.items[item].id / steps);
        }
        return;
    }
    if (item == 0) {
        int rc = H->insertQcClear(d.ins, d.slot);
        H->log(H, rc == 0 ? CU_LOG_INFO : CU_LOG_WARN, "QC slot %d cleared from the dropdown: %s", d.slot + 1, rc == 0 ? "ok" : "failed");
    } else {
        uint32_t id = d.items[item].id;
        int rc = H->insertQcAssign(d.ins, d.slot, id);
        H->log(H, rc == 0 ? CU_LOG_INFO : CU_LOG_WARN, "QC slot %d <- ParamID %u '%s' from the dropdown: %s", d.slot + 1,
               id, d.items[item].label.c_str(), rc == 0 ? "ok" : "refused");
    }
    refreshQcOf(d.ins);
}
int ddItemAt(const View& v, CuPoint p)
{
    const Dropdown& d = v.dd;
    if (!d.open || !inside(d.rect, p) || p.y < d.rect.y + kDdPadY || p.y >= d.rect.y + d.rect.h - kDdPadY) return -1;
    int n = (int)d.items.size();
    int k = (int)((p.y - d.rect.y - kDdPadY + d.scroll) / kDdRowH);
    return (k >= 0 && k < n) ? k : -1;
}
void ddScrollTo(View& v, int item)   // keeps `item` inside the visible rows
{
    Dropdown& d = v.dd;
    float viewH = d.rect.h - 2 * kDdPadY, total = (float)d.items.size() * kDdRowH;
    float top = item * kDdRowH, bot = top + kDdRowH;
    if (top < d.scroll) d.scroll = top;
    else if (bot > d.scroll + viewH) d.scroll = bot - viewH;
    d.scroll = std::clamp(d.scroll, 0.f, std::max(0.f, total - viewH));
}

void openConfirm(View& v, CuInsert ins, CuRect anchor, CuTrack track = nullptr)
{
    v.settingsOpen = false;
    closeDropdown(v);
    Confirm c;
    c.open = true;
    c.ins = ins;
    c.track = track;
    float w = std::min(400.f, std::max(240.f, v.w - 16.f)), h = 118.f;
    float x = std::clamp(anchor.x + anchor.w * 0.5f - w * 0.5f, 4.f, std::max(4.f, v.w - w - 4.f));
    float y = std::clamp(anchor.y + anchor.h * 0.5f - h * 0.5f, kAreaTop, std::max(kAreaTop, v.h - h - 4.f));
    c.rect = { x, y, w, h };
    v.cf = c;
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
}

CuRect confirmBtn(const CuRect& r, int k)   // 1 yes, 2 no
{
    constexpr float bw = 80, bh = 25, gap = 8, pad = 16;
    float x = r.x + r.w - pad - bw * (3 - k) - gap * (2 - k);
    return { x, r.y + r.h - pad - bh, bw, bh };
}

int confirmHit(const View& v, CuPoint p)
{
    if (!v.cf.open) return 0;
    if (inside(confirmBtn(v.cf.rect, 1), p)) return 1;
    if (inside(confirmBtn(v.cf.rect, 2), p)) return 2;
    return 0;
}

void tqcClear(Row& r, int slot);

void confirmAnswer(View& v, bool yes)
{
    CuInsert ins = v.cf.ins;
    CuTrack track = v.cf.track;
    closeConfirm(v);
    if (!yes) { H->log(H, CU_LOG_INFO, "QC remove all: cancelled"); return; }
    if (track) {                            // the drawer's Clear all
        for (Row& r : M.rows)
            if (r.track == track) { tqcClear(r, CU_TRACK_QC_ALL); break; }
        return;
    }
    int rc = H->insertQcRemoveAll(ins);
    H->log(H, rc == 0 ? CU_LOG_INFO : CU_LOG_WARN, "QC remove all: insert %p: %s", (void*)ins, rc == 0 ? "ok" : "failed");
    refreshQcOf(ins);
}

// ---- embedded plug-in GUI lifecycle --------------------------------------------------
void scheduleEmbedSync(View& v)
{
    if (v.syncPending) return;
    v.syncPending = true;
    View* pv = &v;
    H->postToUi(H, [](void* ctx) {
        auto* view = static_cast<View*>(ctx);
        if (!viewAlive(view)) return;
        view->syncPending = false;
        syncEmbeds(*view);
        H->canvasInvalidate(view->canvas);
    }, pv);
}

// An open dropdown / confirmation is drawn over the cards; an embedded plug-in window would cover it, so the window's
// visible part gives way: the largest rectangle of it that the overlay leaves free.
CuRect overlayRect(const View& v)
{
    if (v.dd.open) return v.dd.rect;
    if (v.cf.open) return v.cf.rect;
    return {};
}

CuRect cutRect(CuRect vp, CuRect cut)
{
    float x0 = std::max(vp.x, cut.x), y0 = std::max(vp.y, cut.y);
    float x1 = std::min(vp.x + vp.w, cut.x + cut.w), y1 = std::min(vp.y + vp.h, cut.y + cut.h);
    if (x1 <= x0 || y1 <= y0) return vp;
    CuRect cand[4] = { { vp.x, vp.y, x0 - vp.x, vp.h },
                       { x1, vp.y, vp.x + vp.w - x1, vp.h },
                       { vp.x, vp.y, vp.w, y0 - vp.y },
                       { vp.x, y1, vp.w, vp.y + vp.h - y1 } };
    CuRect best{ 0, 0, 0, 0 };
    float area = 0;
    for (const CuRect& c : cand)
        if (c.w > 0 && c.h > 0 && c.w * c.h > area) { best = c; area = c.w * c.h; }
    return best;
}

// ---- Cubase's Modulators panels (0.13.0) ------------------------------------------------------------------------------------
// The window's rows with modulators each show their track's panel (core trackModPanel, the row id names it) where the layout puts it, cut to
// what shows of the rows; the toolbar's menu and an open dropdown / confirmation stay over it. A panel no row of the view shows any more closes.
// A track the core refuses (not listed, ...) shows no modulators in that row until its track or the track list changes (M.panelRefused).
// From the shutdown embed close on (Cubays stops: the core is tearing down), no panel is opened or moved any more.
bool g_panelsOff = false;

void closeModPanels(View& v, const char* why)
{
    auto open = std::move(v.panels);
    v.panels.clear();
    if (!CU_HOST_HAS_FN(H, trackModPanel)) return;
    for (const auto& [id, t] : open) {
        H->trackModPanel(H, id, t, v.canvas, nullptr, nullptr, 0);
        H->log(H, CU_LOG_INFO, "row (id %d): Modulators panel of track %p closed (%s)", id, (void*)t, why);
    }
}

void syncModPanels(View& v, const Layout* existingLay = nullptr)
{
    if (!CU_HOST_HAS_FN(H, trackModPanel)) return;
    if (g_panelsOff) {
        if (!v.panels.empty()) closeModPanels(v, "Cubays stops");
        return;
    }
    if (v.deferHeavy && v.panels.empty()) return;   // first paint first; deferred postToUi opens the panels right after
    struct Want { int id; CuTrack t; CuRect r, clip; };
    std::vector<Want> want;
    if (modUi() && v.isWindow && ownsEmbeds(v) && v.canvas && H->canvasVisible(v.canvas)) {
        Layout localLay;
        const Layout& lay = existingLay ? *existingLay : (localLay = buildLayout(v));
        float visTop = kAreaTop, visBot = std::max(visTop, kAreaTop + lay.areaH);
        CuRect menuR = topMenuRect(v);
        for (const auto& pn : lay.panels) {
            const Row& row = M.rows[pn.row];
            float x0 = std::max(pn.x, pn.clipL), x1 = std::min(pn.x + pn.w, pn.clipR);
            float y0 = std::max(pn.y, visTop), y1 = std::min(pn.y + pn.h, visBot);
            for (CuRect over : { menuR, overlayRect(v) }) {       // what is drawn over the panel: it gives way as the embeds do
                if (over.w <= 0.f || over.h <= 0.f || x1 <= x0 || y1 <= y0) continue;
                CuRect cut = cutRect({ x0, y0, x1 - x0, y1 - y0 }, over);
                x0 = cut.x; y0 = cut.y; x1 = cut.x + cut.w; y1 = cut.y + cut.h;
            }
            CuRect clip = (x1 > x0 + 0.5f && y1 > y0 + 0.5f) ? CuRect{ x0, y0, x1 - x0, y1 - y0 } : CuRect{ 0, 0, 0, 0 };
            want.push_back({ row.id, row.track, { pn.x, pn.y, pn.w, pn.h }, clip });
        }
    }
    bool refused = false;
    for (const Want& w : want) {
        int rc = H->trackModPanel(H, w.id, w.t, v.canvas, &w.r, &w.clip, 0);
        if (!viewAlive(&v)) return;
        if (rc < 0) {
            H->log(H, CU_LOG_INFO, "row (id %d): no Modulators panel for track %p (the core refused it: %d); the row shows no modulators until its track or the track list changes",
                   w.id, (void*)w.t, rc);
            v.panels.erase(w.id);
            M.panelRefused[w.id] = w.t;
            refused = true;
            continue;
        }
        if (auto it = v.panels.find(w.id); it == v.panels.end() || it->second != w.t)
            H->log(H, CU_LOG_INFO, "row (id %d): Modulators panel of track %p shown (%.0f x %.0f)", w.id, (void*)w.t, w.r.w, w.r.h);
        v.panels[w.id] = w.t;
    }
    for (auto it = v.panels.begin(); it != v.panels.end();) {
        bool kept = std::any_of(want.begin(), want.end(), [&](const Want& w) { return w.id == it->first && w.t == it->second; });
        if (kept) { ++it; continue; }
        H->trackModPanel(H, it->first, it->second, v.canvas, nullptr, nullptr, 0);
        H->log(H, CU_LOG_INFO, "row (id %d): Modulators panel of track %p closed (no row of this view shows it)", it->first, (void*)it->second);
        it = v.panels.erase(it);
    }
    if (refused) {                    // the row loses its divider and panel at the next rebuild (the timer's)
        M.dirty = true;
        H->canvasInvalidate(v.canvas);
    }
}

double qpcNowMs()
{
    static LARGE_INTEGER fq = [] { LARGE_INTEGER f{}; QueryPerformanceFrequency(&f); return f; }();
    LARGE_INTEGER t{}; QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000.0 / (double)fq.QuadPart;
}

void syncEmbedBounds(View& v)
{
    double t0 = qpcNowMs();
    bool needLayout = !v.embeds.empty() || (modUi() && v.isWindow && ownsEmbeds(v) && !v.deferHeavy);
    Layout lay;
    if (needLayout) {
        lay = buildLayout(v);
        v.hscroll = std::clamp(v.hscroll, 0.f, lay.hmax);
        if (rowsUi()) v.vscroll = std::clamp(v.vscroll, 0.f, std::max(0.f, lay.totalH - lay.areaH));
    }
    syncModPanels(v, needLayout ? &lay : nullptr);
    double tMod = qpcNowMs() - t0;
    if (!viewAlive(&v)) return;
    if (!embedApi() || v.embeds.empty()) {
        if (tMod >= 4.0) H->log(H, CU_LOG_INFO, "perf syncEmbedBounds: total=%.1fms modPanels=%.1fms (0 embeds)", tMod, tMod);
        return;
    }
    const auto& entries = lay.entries;
    // what shows of the card area: right of the row headers, above the horizontal scrollbar, left of the vertical one
    float visTop = kAreaTop;
    float visBot = std::max(visTop, kAreaTop + lay.areaH);
    CuRect menuR = topMenuRect(v);

    struct Op { CuEmbed h; CuRect vp; float sx, sy; };
    std::vector<Op> ops;
    ops.reserve(v.embeds.size());
    struct DrawerOp { CuInsert ins; CuRect rect, clip; };
    std::vector<DrawerOp> drawerOps;

    for (const auto& re : entries) {
        if (re.kind != RowKind::Embed) continue;
        auto it = v.embeds.find(re.insert);
        if (it == v.embeds.end() || !it->second.handle) continue;
        EmbedCard& ec = it->second;
        float maxSY = std::max(0.f, ec.plugH - re.plugViewH);
        ec.innerScrollY = std::clamp(ec.innerScrollY, 0.f, maxSY);

        CuRect cr = entryScreenRect(v, re);
        float px0 = cr.x + kPad;
        float py0 = cr.y + kPad + re.topH;
        float pw = std::min(ec.plugW, re.plugViewW);
        float ph = re.plugViewH;

        const float sideL = re.clipL, sideR = re.clipR;   // between the row headers and the divider, or the divider and the right edge
        float vx0 = std::max(px0, sideL);
        float vx1 = std::min(px0 + pw, sideR);
        float vy0 = std::max(py0, visTop);
        float vy1 = std::min(py0 + ph, visBot);

        // If our settings dropdown menu overlaps this embed horizontally, clip the top
        // edge below the menu so the child HWND never covers our D2D menu.
        if (menuR.w > 0.f && vx1 > menuR.x && vx0 < menuR.x + menuR.w && vy0 < menuR.y + menuR.h)
            vy0 = std::max(vy0, menuR.y + menuR.h);
        if (CuRect ov = overlayRect(v); ov.w > 0 && vx1 > vx0 && vy1 > vy0) {
            CuRect cut = cutRect({ vx0, vy0, vx1 - vx0, vy1 - vy0 }, ov);
            vx0 = cut.x; vy0 = cut.y; vx1 = cut.x + cut.w; vy1 = cut.y + cut.h;
        }

        if (vx1 <= vx0 + 0.5f || vy1 <= vy0 + 0.5f) {
            ops.push_back({ ec.handle, { 0, 0, 0, 0 }, 0.f, 0.f });
        } else {
            float sx = vx0 - px0;
            float sy = ec.innerScrollY + (vy0 - py0);
            ops.push_back({ ec.handle, { vx0, vy0, vx1 - vx0, vy1 - vy0 }, sx, sy });
        }

        if (modDrawerOn(ec)) {
            // Cubase's own view, in a child window: full card width under the top bar, cut to what shows (like the plug-in below it)
            CuRect dr{ cr.x + kPad, cr.y + kPad + kEmbedTopBarH, std::max(1.f, cr.w - 2 * kPad), kModDrawerH };
            float dx0 = std::max(dr.x, sideL), dx1 = std::min(dr.x + dr.w, sideR);
            float dy0 = std::max(dr.y, visTop), dy1 = std::min(dr.y + dr.h, visBot);
            if (menuR.w > 0.f && dx1 > menuR.x && dx0 < menuR.x + menuR.w && dy0 < menuR.y + menuR.h)
                dy0 = std::max(dy0, menuR.y + menuR.h);
            if (CuRect ov = overlayRect(v); ov.w > 0 && dx1 > dx0 && dy1 > dy0) {
                CuRect cut = cutRect({ dx0, dy0, dx1 - dx0, dy1 - dy0 }, ov);
                dx0 = cut.x; dy0 = cut.y; dx1 = cut.x + cut.w; dy1 = cut.y + cut.h;
            }
            CuRect dc = (dx1 > dx0 + 0.5f && dy1 > dy0 + 0.5f) ? CuRect{ dx0, dy0, dx1 - dx0, dy1 - dy0 } : CuRect{ 0, 0, 0, 0 };
            drawerOps.push_back({ ec.insert, dr, dc });
        }
    }

    double tEmb0 = qpcNowMs();
    for (const auto& op : ops) H->embedSetBounds(op.h, op.vp, op.sx, op.sy);
    double tEmb = qpcNowMs() - tEmb0;
    double tDrw0 = qpcNowMs();
    for (const auto& dop : drawerOps) {
        if (!viewAlive(&v)) return;
        auto it = v.embeds.find(dop.ins);
        if (it == v.embeds.end() || !it->second.modDrawer) continue;
        if (H->insertModDrawerSet(H, dop.ins, v.canvas, &dop.rect, &dop.clip) < 0) {
            // Cubase's view could not be hosted: the drawer stays off (no popup instead), the cell shows it
            it->second.modDrawer = false;
            M.modOpen.erase(dop.ins);
            H->log(H, CU_LOG_WARN, "Modulations drawer could not be opened for insert %p", (void*)dop.ins);
            syncEmbeds(v);
            if (!viewAlive(&v)) return;
            H->canvasInvalidate(v.canvas);
            return;
        }
    }
    double tTot = qpcNowMs() - t0;
    if (tTot >= 4.0) {
        H->log(H, CU_LOG_DEBUG, "perf syncEmbedBounds: total=%.1fms modPanels=%.1fms embeds=%.1fms (%zu) drawers=%.1fms (%zu)",
               tTot, tMod, tEmb, ops.size(), qpcNowMs() - tDrw0, drawerOps.size());
    }
}

// ---- embedded GUI sizing (design rules 1-10) -----------
// The plug-in's size is the user's (userW x userH): we never enlarge it. The Lower Zone is pushed taller
// only when that size would be cut off (core: zoneHeightRequestFlex, which also takes the push back); a
// scalable GUI is shrunk in height, for a while, only when the zone cannot give it room, and returns to
// the user's size when it can. A zone height the user dragged is theirs (the core never changes it, except
// up to the floors below).
bool mouseDown() { return (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000) != 0; }

constexpr int kMaxResizeTries = 4;

// Plug-in height the card can show without vertical scrolling (chrome = what the card spends above and below it).
float embedRoom(const View& v, float chrome) { return std::max(0.f, cardH(v) - chrome); }

// Same, from the core's synchronous canvas height: v.h only follows a zone change when Cubase has laid the
// canvas out again, so right after a push it is still the old height and a fit would shrink for nothing.
float embedRoomNow(const View& v, float chrome)
{
    float room = embedRoom(v, chrome);
    if (!zoneHeightApi()) return room;
    CuZoneHeightInfo zi{};
    if (H->zoneHeightInfo(v.canvas, &zi) != 0 || zi.currentCanvasHeight < 1.f) return room;
    float h = std::max(kU + 2 * kPad, zi.currentCanvasHeight - kAreaTop - (hasHScrollbar(v) ? kHBarH : 0.f) - addBlockH() - 2 * areaPad(v));
    return std::max(room, std::max(0.f, h - chrome));
}

// Scalable = the plug-in follows the size asked for, below its current one, continuously (height only, or both
// with the aspect ratio kept). A GUI that snaps (step-scaled) or already sits at its minimum is fixed: it is
// never shrunk, and the zone is lifted for all of it.
void classifyEmbed(EmbedCard& ec)
{
    ec.needClassify = false;
    ec.scalable = false;
    ec.uniform = false;
    ec.minH = ec.userH;
    if (!ec.canResize || !ec.handle || ec.userH < 40.f || ec.userW < 40.f) return;
    CuEmbed h = ec.handle;
    float uw = ec.userW, uh = ec.userH;
    auto answers = [&](bool both, float f) {
        float w = both ? uw * f : uw, hh = uh * f, askW = w, askH = hh;
        if (H->embedCheckSize(h, &w, &hh) != 0) return false;
        return std::fabs(hh - askH) <= 1.5f && (!both || std::fabs(w - askW) <= 1.5f);
    };
    bool heightOnly = answers(false, 0.92f) && answers(false, 0.84f);
    bool both = !heightOnly && answers(true, 0.92f) && answers(true, 0.84f);
    if (!heightOnly && !both) return;
    float w = both ? 1.f : uw, hh = 1.f;
    if (H->embedCheckSize(h, &w, &hh) != 0) return;
    ec.minH = std::min(uh, std::max(hh, 1.f));
    ec.uniform = both;
    ec.scalable = ec.minH < uh - 1.f;
}

// Brings each resizable GUI to its target height for the room the card has now: the user's size when it
// fits, else (scalable ones) the largest that does. Negotiated with the plug-in; failures are logged by
// the core with the plug-in's answer and tried again (backing off), never with a size it rejected.
void fitEmbeds(View& v)
{
    if (!embedApi() || v.embeds.empty() || !H->canvasVisible(v.canvas)) return;
    if (mouseDown()) { v.syncDeferred = true; return; }   // a grip or the divider is being dragged: fit on release
    std::vector<CuInsert> todo;
    for (auto& [ins, ec] : v.embeds)
        if (ec.canResize && ec.handle && ec.userH > 1.f) todo.push_back(ins);

    for (CuInsert ins : todo) {
        auto it = v.embeds.find(ins);
        if (it == v.embeds.end() || !it->second.handle) continue;
        EmbedCard& ec = it->second;
        float room = embedRoomNow(v, 2 * kPad + 2 * kGroupPad + embedTopH(ec));
        float target = ec.userH;
        if (!v.isWindow && ec.scalable && ec.userH > room + 0.5f) target = std::max(ec.minH, room);   // the window never shrinks a plug-in
        if (std::fabs(ec.plugH - target) <= 0.5f) { ec.resizeFails = 0; continue; }

        ULONGLONG now = nowMs();
        if (ec.resizeFails > 0 && std::fabs(target - ec.failTarget) <= 0.5f) {
            if (ec.resizeFails >= kMaxResizeTries) continue;     // gave up on this target (logged); a new one retries
            if (now < ec.nextTryMs) { v.retryAt = v.retryAt ? std::min(v.retryAt, ec.nextTryMs) : ec.nextTryMs; continue; }
        }

        CuEmbed h = ec.handle;
        float tw = ec.uniform ? ec.userW * (target / ec.userH) : ec.userW;
        float cw = tw, ch = target;
        bool ok = H->embedCheckSize(h, &cw, &ch) == 0;
        it = v.embeds.find(ins);
        if (it == v.embeds.end() || it->second.handle != h) continue;
        EmbedCard& e2 = it->second;
        if (ok && ch > target + 0.5f && target < e2.userH - 0.5f && ch > e2.minH + 0.5f) {
            // The plug-in does not go that low: its real floor is higher; the zone has to give it that much.
            H->log(H, CU_LOG_INFO, "embed fit: ins=%p wanted %.1f DIP high, the plug-in's lowest is %.1f: floor raised",
                   (void*)ins, target, ch);
            e2.minH = ch;
            v.syncAgain = true;
        }
        if (ok && std::fabs(cw - e2.plugW) <= 1.f && std::fabs(ch - e2.plugH) <= 1.f) { e2.resizeFails = 0; continue; }
        float aw = e2.plugW, ah = e2.plugH;
        float wasW = e2.plugW, wasH = e2.plugH;
        ok = ok && H->embedResize(h, cw, ch, &aw, &ah) == 0;
        it = v.embeds.find(ins);
        if (it == v.embeds.end() || it->second.handle != h) continue;
        EmbedCard& e3 = it->second;
        if (ok) {
            e3.plugW = aw;
            e3.plugH = ah;
            e3.expectW = aw; e3.expectH = ah; e3.expectUntil = nowMs() + 3000;
            e3.resizeFails = 0;
            H->log(H, CU_LOG_INFO, "embed fit: ins=%p room=%.1f user=%.1fx%.1f was %.1fx%.1f -> %.1fx%.1f DIP (%s)",
                   (void*)ins, room, e3.userW, e3.userH, wasW, wasH, aw, ah,
                   ah < e3.userH - 0.5f ? "shrunk to fit" : "at the user's size");
        } else {
            e3.failTarget = target;
            e3.resizeFails++;
            e3.nextTryMs = nowMs() + (200ULL << std::min(e3.resizeFails, 4));
            v.retryAt = v.retryAt ? std::min(v.retryAt, e3.nextTryMs) : e3.nextTryMs;
            H->log(H, CU_LOG_WARN, "embed fit: ins=%p could not resize %.1fx%.1f -> %.1fx%.1f DIP (try %d of %d%s)",
                   (void*)ins, wasW, wasH, cw, ch, e3.resizeFails, kMaxResizeTries,
                   e3.resizeFails >= kMaxResizeTries ? ", giving up on this size" : "");
        }
    }
}

// One height request per embed: `need` = canvas height that shows it at the user's size, `floor` = the least it
// can live with (its minimum when scalable). The core pushes the zone up for `need` only when it does not fit,
// and takes that back when `need` shrinks or the request is released.
void syncHeightRequests(View& v)
{
    if (v.isWindow || !flexApi() || v.embeds.empty() || !H->canvasVisible(v.canvas)) return;   // the window is as big as the user drags it
    float extraBase = kAreaTop + (hasHScrollbar(v) ? kHBarH : 0.f) + addBlockH() + 2 * areaPad(v);   // the add button sits under the row
    std::vector<CuInsert> all;
    for (auto& [ins, ec] : v.embeds)
        if (ec.handle && ec.userH > 1.f) all.push_back(ins);

    for (CuInsert ins : all) {
        auto it = v.embeds.find(ins);
        if (it == v.embeds.end() || !it->second.handle) continue;
        float extra = extraBase + 2 * kPad + 2 * kGroupPad + embedTopH(it->second);
        // A GUI that cannot resize is as high as it is, also when the core offered it more room than the user's size.
        float need = extra + (it->second.canResize ? it->second.userH : std::max(it->second.userH, it->second.plugH));
        float floor = it->second.scalable ? extra + it->second.minH : need;
        if (it->second.heightToken <= 0) {
            int tok = H->zoneHeightRequestFlex(H, v.canvas, need, floor);
            it = v.embeds.find(ins);
            if (it != v.embeds.end()) {
                it->second.heightToken = tok;
                it->second.lastNeed = need;
                it->second.lastFloor = floor;
            } else if (tok > 0) {
                H->zoneHeightRelease(tok);
            }
        } else if (std::fabs(need - it->second.lastNeed) > 0.5f || std::fabs(floor - it->second.lastFloor) > 0.5f) {
            int tok = it->second.heightToken;
            it->second.lastNeed = need;
            it->second.lastFloor = floor;
            if (H->zoneHeightUpdateFlex(tok, need, floor) != 0) {
                H->zoneHeightRelease(tok);   // never leave a request the core no longer takes updates for
                it = v.embeds.find(ins);
                if (it != v.embeds.end()) it->second.heightToken = 0;   // asked for again next sync
            }
        }
    }
}

// One pass of syncEmbeds. Returns false when the view died meanwhile.
bool syncEmbedsOnce(View& v)
{
    if (!v.embeds.empty()) {
        std::vector<CuInsert> gone;
        for (const auto& [ins, ec] : v.embeds)
            if (cardIndex(ins) < 0 || !ownsEmbeds(v)) gone.push_back(ins);
        for (CuInsert ins : gone) {
            if (!viewAlive(&v)) return false;
            auto it = v.embeds.find(ins);
            if (it == v.embeds.end()) continue;
            CuEmbed h = it->second.handle;
            int tok = it->second.heightToken;
            v.embeds.erase(it);
            closeModDrawerOf(ins);
            if (h && embedApi()) H->embedClose(h, 0);
            if (tok > 0 && zoneHeightApi()) H->zoneHeightRelease(tok);
        }
        if (!viewAlive(&v)) return false;
    }
    for (auto& [ins, ec] : v.embeds)
        if (ec.needClassify) classifyEmbed(ec);
    if (!viewAlive(&v)) return false;
    syncHeightRequests(v);
    if (!viewAlive(&v)) return false;
    fitEmbeds(v);
    if (!viewAlive(&v)) return false;
    clampHScroll(v);
    v.vscroll = std::clamp(v.vscroll, 0.f, maxVScroll(v));
    syncEmbedBounds(v);
    return viewAlive(&v);
}

void syncEmbeds(View& v)
{
    if (v.inPaint) { scheduleEmbedSync(v); return; }
    if (v.inSync) { v.syncAgain = true; return; }   // a zone height change re-entered through resized(): once more after
    v.inSync = true;
    for (int pass = 0; pass < 4; ++pass) {
        v.syncAgain = false;
        if (!syncEmbedsOnce(v)) return;             // the view is gone: nothing left to reset
        if (!v.syncAgain) break;
    }
    v.inSync = false;
    v.syncAgain = false;
}

void onEmbedEvent(void* user, CuEmbed handle, CuEmbedEvent ev, const CuEmbedInfo* info)
{
    auto* v = static_cast<View*>(user);
    if (!v || !viewAlive(v)) return;
    CuInsert found = nullptr;
    for (auto& [ins, ec] : v->embeds) {
        if (ec.handle == handle) { found = ins; break; }
    }
    if (!found) return;

    if (ev == CU_EMBED_RESIZED) {
        if (info && info->width > 0.f && info->height > 0.f) {
            EmbedCard& ec = v->embeds[found];
            // The plug-in's echo of a size we set is ours; anything else is the user's (its grip, Advanced,
            // a zoom menu): that is the size to keep, and to remember for this track.
            bool asked = CU_HOST_HAS_FN(H, insertEmbedded) && info->hostInitiated != 0;   // the core offered room (screen edge)
            bool ours = asked || (ec.expectUntil > nowMs() && std::fabs(info->width - ec.expectW) <= 1.5f &&
                                  std::fabs(info->height - ec.expectH) <= 1.5f);
            ec.plugW = info->width;
            ec.plugH = info->height;
            if (!ours) {
                ec.userW = ec.plugW;
                ec.userH = ec.plugH;
                ec.needClassify = true;
                ec.resizeFails = 0;
                rememberUserSize(trackOfInsert(found), found, ec.userW, ec.userH);
            }
            H->log(H, CU_LOG_INFO, "embed self-resized: ins=%p -> %.1fx%.1f DIP (canResize=%d, %s)",
                   (void*)found, ec.plugW, ec.plugH, ec.canResize ? 1 : 0, asked ? "room the core offered" : ours ? "echo of our resize" : "user's size");
            if (mouseDown()) {
                // Under the mouse (the plug-in's own grip): the zone does not move under the drag; it settles
                // when the button is released (timer).
                v->syncDeferred = true;
                syncEmbedBounds(*v);
            } else {
                syncEmbeds(*v);
            }
            if (viewAlive(v)) H->canvasInvalidate(v->canvas);
        }
        return;
    }

    // Forced teardown: core already detached `handle` synchronously.
    loadSettings();
    CuTrack ownTrack = trackOfInsert(found);
    int tok = v->embeds[found].heightToken;
    v->embeds.erase(found);
    closeModDrawerOf(found);
    if (v->drag.on && (v->drag.embedVScroll || v->drag.embedVBarPart) && v->drag.insert == found)
        endDrag(*v);
    if (v->hoverEmbed == found) {
        v->hoverEmbed = nullptr;
        v->hoverEmbedBtn = EBTN_NONE;
        v->hoverEmbedVBar = VBAR_NONE;
    }
    if (tok > 0 && zoneHeightApi()) H->zoneHeightRelease(tok);

    switch (ev) {
    case CU_EMBED_CLOSED_INSERT_GONE:
        // The insert may only have moved to another slot or been unloaded: it stays remembered as lost, and the next
        // CU_EVENT_INSERTS_CHANGED either prunes it (gone) or embeds it again (reembedRemembered).
        if (auto rit = M.remembered.find(ownTrack); rit != M.remembered.end())
            for (auto& r : rit->second)
                if (r.insert == found) r.lost = true;
        break;
    case CU_EMBED_CLOSED_CUBASE_EDITOR:
        forgetInsert(ownTrack, found);
        break;
    case CU_EMBED_CLOSED_PROJECT_CHANGED:
        M.remembered.clear();
        break;
    case CU_EMBED_CLOSED_SHUTDOWN:
        M.remembered.clear();
        g_panelsOff = true;           // the re-sync below closes the view's panels, opens none
        break;
    case CU_EMBED_CLOSED_CANVAS_HIDDEN:
        // Leave tab (sub-tab or Lower Zone tab): keep remembered only if setting is ON.
        if (!S.reembedOnTabSwitch && !v->isWindow) forgetInsert(ownTrack, found);
        break;
    default:
        break;
    }

    if (viewAlive(v) && H->canvasVisible(v->canvas)) {
        clampHScroll(*v);
        v->vscroll = std::clamp(v->vscroll, 0.f, maxVScroll(*v));
        syncEmbeds(*v);
        if (viewAlive(v)) H->canvasInvalidate(v->canvas);
    }
}

bool openEmbed(View& v, CuInsert ins, bool fromReembed, bool savedWasOpen)
{
    if (!embedApi() || !ins || !v.canvas || !H->canvasVisible(v.canvas)) return false;
    if (!ownsEmbeds(v)) return false;           // only the owner view holds embeds
    if (v.embeds.count(ins)) return true;
    int ci = cardIndex(ins);
    if (ci < 0) return false;
    std::string cardName = M.cards[ci].name;

    CuEmbedDesc d{};
    d.viewport = { 0, 0, 0, 0 };   // placed immediately by syncEmbeds() once sized
    // Where the card is now (its plug-in area, cut to the canvas): the core parks the plug-in for its first measurement
    // on the monitor this is on (nothing is shown before syncEmbeds() places it).
    if (RowEntry ce{}; findCardEntry(v, ci, ce)) {
        CuRect cr = entryScreenRect(v, ce);
        float x0 = std::max(cr.x + kPad, 0.f), x1 = std::min(cr.x + cr.w - kPad, v.w);
        float stripH = (qcApi() && M.stripOpen.count(ins)) ? kQcStripH : (modDrawerApi() && M.modOpen.count(ins)) ? kModDrawerH : 0.f;
        float y0 = std::max(cr.y + kPad + kEmbedTopBarH + stripH, kAreaTop), y1 = std::min(cr.y + cr.h - kPad, v.h);
        if (x1 > x0 + 0.5f && y1 > y0 + 0.5f) d.viewport = { x0, y0, x1 - x0, y1 - y0 };
    }
    d.visible = 1;
    d.onEvent = onEmbedEvent;
    d.user = &v;

    CuEmbedInfo info{};
    double te0 = qpcNowMs();
    CuEmbed h = H->embedOpen(H, v.canvas, ins, &d, &info);
    double teOpen = qpcNowMs() - te0;
    if (!h) {
        H->log(H, CU_LOG_INFO, "embedOpen failed or refused for '%s'", cardName.c_str());
        return false;
    }
    if (!viewAlive(&v)) { H->embedClose(h, 0); return false; }

    EmbedCard ec{};
    ec.insert = ins;
    ec.handle = h;
    ec.plugW = info.width;
    ec.plugH = info.height;
    ec.userW = info.width;
    ec.userH = info.height;
    ec.canResize = info.canResize != 0;
    ec.cubaseWindowWasOpen = fromReembed ? (savedWasOpen || info.cubaseWindowWasOpen != 0)
                                         : (info.cubaseWindowWasOpen != 0);
    ec.qcStrip = qcApi() && M.stripOpen.count(ins) != 0;
    ec.modDrawer = !ec.qcStrip && modDrawerApi() && M.modOpen.count(ins) != 0;
    bool wasOpen = ec.cubaseWindowWasOpen;
    v.embeds[ins] = std::move(ec);

    auto eit = v.embeds.find(ins);
    if (eit != v.embeds.end()) refreshEmbedTopbar(eit->second);
    if (!viewAlive(&v) || !v.embeds.count(ins)) return false;

    // Sync card.editorShown immediately (core closed Cubase's floating window on embedOpen).
    int curCi = cardIndex(ins);
    if (curCi >= 0 && editorApi())
        M.cards[curCi].editorShown = H->insertEditorShown(ins) != 0;

    CuTrack ownTrack = trackOfInsert(ins);
    rememberInsert(ownTrack, ins, wasOpen);

    // Comes back at the size the user gave it on this track (rule 9), if the plug-in takes it.
    float remW = 0, remH = 0;
    auto self = v.embeds.find(ins);
    if (self != v.embeds.end()) {
        EmbedCard& e1 = self->second;
        if (fromReembed && e1.canResize && rememberedUserSize(ownTrack, ins, remW, remH) &&
            (std::fabs(remW - e1.plugW) > 1.f || std::fabs(remH - e1.plugH) > 1.f)) {
            CuEmbed eh = e1.handle;
            float cw = remW, ch = remH, aw = e1.plugW, ah = e1.plugH;
            bool ok = H->embedCheckSize(eh, &cw, &ch) == 0 && H->embedResize(eh, cw, ch, &aw, &ah) == 0;
            self = v.embeds.find(ins);
            if (self != v.embeds.end() && self->second.handle == eh) {
                // The remembered size is the user's either way: when the plug-in did not take it yet (Pro-Q 4
                // refuses its first onSize after opening) the fit in syncEmbeds negotiates it again.
                self->second.userW = remW;
                self->second.userH = remH;
                if (ok) {
                    self->second.plugW = aw;
                    self->second.plugH = ah;
                    self->second.expectW = aw; self->second.expectH = ah; self->second.expectUntil = nowMs() + 3000;
                }
                H->log(H, CU_LOG_INFO, "embed: remembered size %.1fx%.1f DIP for ins=%p: %s (now %.1fx%.1f)",
                       remW, remH, (void*)ins, ok ? "restored" : "the plug-in did not take it yet, retried by the fit",
                       self->second.plugW, self->second.plugH);
            }
        }
        self = v.embeds.find(ins);
        if (self != v.embeds.end()) classifyEmbed(self->second);
        if (self != v.embeds.end())
            H->log(H, CU_LOG_INFO, "embed open: ins=%p %.1fx%.1f DIP canResize=%d scalable=%d minH=%.1f uniform=%d",
                   (void*)ins, self->second.plugW, self->second.plugH, self->second.canResize ? 1 : 0,
                   self->second.scalable ? 1 : 0, self->second.minH, self->second.uniform ? 1 : 0);
    }
    if (!viewAlive(&v) || !v.embeds.count(ins)) return false;

    // Request the Lower Zone height the GUI needs (pushed only if it does not fit), fit it, place the HWND.
    double teSync0 = qpcNowMs();
    syncEmbeds(v);
    double teSync = qpcNowMs() - teSync0;
    H->log(H, CU_LOG_INFO, "perf openEmbed '%s': total=%.1fms embedOpen=%.1fms sync=%.1fms",
           cardName.c_str(), qpcNowMs() - te0, teOpen, teSync);
    if (viewAlive(&v)) H->canvasInvalidate(v.canvas);
    return viewAlive(&v) && v.embeds.count(ins) != 0;
}

void closeEmbedExplicit(View& v, CuInsert ins)
{
    auto it = v.embeds.find(ins);
    if (it == v.embeds.end()) return;
    loadSettings();
    CuEmbed h = it->second.handle;
    int tok = it->second.heightToken;
    bool reopen = it->second.cubaseWindowWasOpen && S.reopenCubaseWindow;
    v.embeds.erase(it);
    closeModDrawerOf(ins);
    forgetInsert(trackOfInsert(ins), ins);

    if (v.drag.on && (v.drag.embedVScroll || v.drag.embedVBarPart) && v.drag.insert == ins)
        endDrag(v);
    if (v.hoverEmbed == ins) {
        v.hoverEmbed = nullptr;
        v.hoverEmbedBtn = EBTN_NONE;
        v.hoverEmbedVBar = VBAR_NONE;
    }

    if (h && embedApi()) H->embedClose(h, reopen ? 1 : 0);
    if (tok > 0 && zoneHeightApi()) H->zoneHeightRelease(tok);

    int ci = cardIndex(ins);
    if (ci >= 0 && editorApi()) M.cards[ci].editorShown = H->insertEditorShown(ins) != 0;

    if (viewAlive(&v)) {
        clampHScroll(v);
        v.vscroll = std::clamp(v.vscroll, 0.f, maxVScroll(v));
        syncEmbeds(v);
        if (viewAlive(&v)) H->canvasInvalidate(v.canvas);
    }
}

void closeAllEmbedsSilent(View& v)
{
    if (v.embeds.empty()) return;
    std::vector<std::pair<CuEmbed, int>> todo;
    todo.reserve(v.embeds.size());
    for (auto& [ins, ec] : v.embeds) { todo.push_back({ ec.handle, ec.heightToken }); closeModDrawerOf(ins); }
    v.embeds.clear();
    if (v.drag.on && (v.drag.embedVScroll || v.drag.embedVBarPart)) endDrag(v);
    v.hoverEmbed = nullptr;
    v.hoverEmbedBtn = EBTN_NONE;
    v.hoverEmbedVBar = VBAR_NONE;
    for (auto& [h, tok] : todo) {
        if (h && embedApi()) H->embedClose(h, 0);
        if (tok > 0 && zoneHeightApi()) H->zoneHeightRelease(tok);   // the core settles the zone a tick later
    }
}

// One insert's embed in this view goes down without reopening Cubase's window (its height request is released at once); the
// entry in M.remembered stays.
void closeEmbedSilent(View& v, CuInsert ins)
{
    auto it = v.embeds.find(ins);
    if (it == v.embeds.end()) return;
    CuEmbed h = it->second.handle;
    int tok = it->second.heightToken;
    v.embeds.erase(it);
    closeModDrawerOf(ins);
    if (v.drag.on && (v.drag.embedVScroll || v.drag.embedVBarPart) && v.drag.insert == ins) endDrag(v);
    if (v.hoverEmbed == ins) {
        v.hoverEmbed = nullptr;
        v.hoverEmbedBtn = EBTN_NONE;
        v.hoverEmbedVBar = VBAR_NONE;
    }
    if (h && embedApi()) H->embedClose(h, 0);
    if (tok > 0 && zoneHeightApi()) H->zoneHeightRelease(tok);
}

// The embeds of the inserts only row `ri` shows go down (the row ends or changes its track); another row on the same track keeps them.
void closeRowEmbeds(int ri)
{
    if (ri < 0 || ri >= (int)M.rows.size()) return;
    std::set<CuInsert> mine;
    for (int ci = M.rows[ri].firstCard; ci < M.rows[ri].firstCard + M.rows[ri].nCards; ++ci) mine.insert(M.cards[ci].insert);
    for (int ci = 0; ci < (int)M.cards.size(); ++ci)
        if (M.cards[ci].row != ri) mine.erase(M.cards[ci].insert);
    if (mine.empty()) return;
    forEachView([&](View& v) {
        for (CuInsert ins : mine) {
            if (!viewAlive(&v)) return;
            closeEmbedSilent(v, ins);
        }
    });
}

// onlyLost: only what the core closed because its insert moved or was unloaded, not what other embeds left behind.
// Every track the rows show gets its remembered embeds back (each once, also when two rows show it).
void reembedTrack(View& v, CuTrack track, bool onlyLost);
void reembedRemembered(View& v, bool onlyLost)
{
    if (!embedApi() || !v.canvas || !H->canvasVisible(v.canvas) || !ownsEmbeds(v)) return;
    for (CuTrack track : shownTracks()) {
        if (!viewAlive(&v) || !trackShown(track) || !H->canvasVisible(v.canvas)) return;
        reembedTrack(v, track, onlyLost);
    }
}

void reembedTrack(View& v, CuTrack track, bool onlyLost)
{
    auto it = M.remembered.find(track);
    if (it == M.remembered.end() || it->second.empty()) return;
    auto list = it->second;   // copy: openEmbed may mutate or fail
    std::vector<RememberedEmbed> keep;
    for (const auto& r : list) {
        if (r.waitsEnable) { keep.push_back(r); continue; }   // its track is disabled: the embed waits for Enable Track
        if (cardIndex(r.insert) < 0) {           // insert removed while away
            H->log(H, CU_LOG_INFO, "re-embed skipped: ins=%p is no longer on the track", (void*)r.insert);
            continue;
        }
        if (onlyLost && !r.lost) { keep.push_back(r); continue; }
        if (!v.embeds.count(r.insert) && !H->insertEditController(r.insert)) {
            H->log(H, CU_LOG_INFO, "re-embed deferred: ins=%p has no editor controller yet (unloaded)", (void*)r.insert);
            keep.push_back(r);                    // unloaded: embedded again once it is loaded
            continue;
        }
        bool ok = v.embeds.count(r.insert) != 0;
        if (!ok) ok = openEmbed(v, r.insert, /*fromReembed=*/true, r.cubaseWindowWasOpen);
        if (!viewAlive(&v) || !trackShown(track) || !H->canvasVisible(v.canvas)) return;
        if (ok) {
            auto eit = v.embeds.find(r.insert);
            if (eit != v.embeds.end()) {
                RememberedEmbed kept = r;
                kept.lost = false;
                kept.cubaseWindowWasOpen = eit->second.cubaseWindowWasOpen;
                kept.userW = eit->second.userW;
                kept.userH = eit->second.userH;
                keep.push_back(kept);
            }
        } else if (CU_HOST_HAS_FN(H, insertEmbedded) && H->insertEmbedded(r.insert) == 1 && !v.embeds.count(r.insert)) {
            // The core still holds the previous view of this insert (its plug-in is busy): it announces
            // CU_EVENT_INSERTS_CHANGED once that view is gone, and the lost entry is embedded again then.
            RememberedEmbed kept = r;
            kept.lost = true;
            keep.push_back(kept);
            H->log(H, CU_LOG_INFO, "re-embed waits: ins=%p is still held by the core (embedOpen refused), kept until it is free",
                   (void*)r.insert);
        } else {
            H->log(H, CU_LOG_INFO, "re-embed skipped: ins=%p could not be embedded again (embedOpen refused or failed)",
                   (void*)r.insert);
        }
    }
    if (!trackShown(track)) return;
    if (keep.empty()) M.remembered.erase(track);
    else M.remembered[track] = std::move(keep);
}

// ---- the window --------------------------------------------------------------------------------------------------
// One editor window of the core (core 0.5.0 API: CU_FLOATWIN_EDITOR with a canvas of our own class), opened by the header's
// push switch of a Lower Zone view and closed by the same switch, the placeholder's "Bring back", its own close box or Alt+F4,
// and by the core with the project. Its view is the embed owner while it exists (applyOwnership).
extern CuCanvasClass g_cls;
CuFloatWindow g_win = nullptr;      // the open window, else null
std::string g_winTitle;
bool g_dying = false;               // the mod is unloading or Cubase is shutting down (set by CU_EVENT_SHUTDOWN / CubaysModExit): no ownership
                                    // moves any more. The core closes the window before it sends SHUTDOWN, so that one applyOwnership still runs

bool windowApi()
{
    return CU_HOST_HAS_FN(H, floatWindowCreate) && CU_HOST_HAS_FN(H, floatWindowDestroy) && CU_HOST_HAS_FN(H, floatWindowShow) &&
           CU_HOST_HAS_FN(H, floatWindowSetTitle) && CU_HOST_HAS_FN(H, floatWindowCanvas) && CU_HOST_HAS_FN(H, canvasFloatWindow);
}

bool alwaysOnTopApi() { return windowApi() && CU_HOST_HAS_FN(H, floatWindowSetAlwaysOnTop); }

// "Insert Rack - <track name>": the track of the selected row (the one that follows Cubase's selection).
std::string windowTitle() { return followName().empty() ? std::string("Insert Rack") : "Insert Rack - " + followName(); }

void updateWindowTitle()
{
    if (!g_win || !windowApi()) return;
    std::string t = windowTitle();
    if (t == g_winTitle) return;
    g_winTitle = t;
    H->floatWindowSetTitle(g_win, t.c_str());
}

// The core destroyed the window (project closed, Cubase shutting down) or we did: the handle is dead, the Lower Zone owns again.
void onWindowDestroyed(void*, CuFloatWindow)
{
    g_win = nullptr;
    if (!g_dying) applyOwnership();
}

// The window's close box / Alt+F4: 0 destroys it (the window canvas's `destroyed` moves the ownership back).
int onWindowClose(void*, CuFloatWindow)
{
    H->log(H, CU_LOG_INFO, "window: closed by the user");
    return 0;
}

void requestOpenWindow(CuCanvas owner)
{
    if (!windowApi()) { H->log(H, CU_LOG_INFO, "open in window: window not available (this core has no window API)"); return; }
    if (g_win || windowOpen() || g_dying) return;
    double t0 = qpcNowMs();
    loadSettings();
    double tSet = qpcNowMs() - t0;
    CuFloatWindowDesc fd{};
    fd.structSize = sizeof(fd);
    g_winTitle = windowTitle();
    fd.title = g_winTitle.c_str();
    fd.w = 960; fd.h = 470;             // first run; afterwards the core's remembered rect
    fd.minW = 320; fd.minH = 200;
    fd.onClose = onWindowClose;
    fd.onDestroyed = onWindowDestroyed;
    fd.flags = CU_FLOATWIN_EDITOR;
    fd.canvas = &g_cls;
    fd.rectKey = "window";
    double tCr0 = qpcNowMs();
    CuFloatWindow w = H->floatWindowCreate(H, owner, &fd);
    double tCr = qpcNowMs() - tCr0;
    if (!w) { H->log(H, CU_LOG_WARN, "open in window: the core did not create the window"); return; }
    g_win = w;
    double tAot0 = qpcNowMs();
    if (alwaysOnTopApi()) H->floatWindowSetAlwaysOnTop(w, S.alwaysOnTop ? 1 : 0);
    double tAot = qpcNowMs() - tAot0;
    H->log(H, CU_LOG_INFO, "window: opened (%s, alwaysOnTop=%s)", g_winTitle.c_str(), S.alwaysOnTop ? "on" : "off");
    double tSh0 = qpcNowMs();
    H->floatWindowShow(w, 1);
    double tSh = qpcNowMs() - tSh0;
    double tOwn0 = qpcNowMs();
    applyOwnership();
    double tOwn = qpcNowMs() - tOwn0;
    H->log(H, CU_LOG_INFO, "perf openWindow: total=%.1fms settings=%.1fms create=%.1fms aot=%.1fms show=%.1fms own=%.1fms",
           qpcNowMs() - t0, tSet, tCr, tAot, tSh, tOwn);
}

void requestCloseWindow()
{
    if (!g_win || !windowApi()) return;
    double t0 = qpcNowMs();
    CuFloatWindow w = g_win;
    H->log(H, CU_LOG_INFO, "window: closed from the Lower Zone");
    H->floatWindowDestroy(w);           // the window canvas's `destroyed` runs inside
    double tDes = qpcNowMs() - t0;
    g_win = nullptr;
    double tOwn0 = qpcNowMs();
    if (!g_dying) applyOwnership();
    H->log(H, CU_LOG_INFO, "perf closeWindow: total=%.1fms destroy=%.1fms own=%.1fms", qpcNowMs() - t0, tDes, qpcNowMs() - tOwn0);
}

// ---- embed ownership: who holds the embeds; the other views show a placeholder ------------------------------------
// Puts every view in the state wantsOwnership() asks for. The embeds of the view that stops being the owner close first
// (their entries in M.remembered stay), then the new owner opens the remembered ones: a plug-in never has two GUIs.
bool g_rowsUiBuilt = false;         // the model was last built for the window (all rows) or for the Lower Zone (the following row)
// Opens at most one pending remembered embed on `v` (returning true if more remain to open), so a newly
// opened window or Lower Zone handover paints immediately and each embed appears without blocking the rest.
// Opens at most one pending remembered embed on `v` in left-to-right card order (returning true if more remain),
// so the leftmost / on-screen plug-in opens first and WM_PAINT + embed::tick run between plug-ins.
bool hasPendingReembed(const View& v);
bool reembedOneStep(View& v)
{
    if (!embedApi() || !v.canvas || !H->canvasVisible(v.canvas) || !ownsEmbeds(v)) return false;
    struct Cand { int ci; CuTrack track; RememberedEmbed rec; };
    std::vector<Cand> cands;
    for (CuTrack track : shownTracks()) {
        auto it = M.remembered.find(track);
        if (it == M.remembered.end() || it->second.empty()) continue;
        for (const auto& r : it->second) {
            int ci = cardIndex(r.insert);
            if (r.waitsEnable || ci < 0) continue;
            if (v.embeds.count(r.insert) || v.heavyTried.count(r.insert)) continue;
            if (!H->insertEditController(r.insert)) continue;
            cands.push_back({ ci, track, r });
        }
    }
    if (cands.empty()) return false;
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.ci < b.ci; });
    const Cand& pick = cands[0];
    v.heavyTried.insert(pick.rec.insert);
    bool ok = openEmbed(v, pick.rec.insert, /*fromReembed=*/true, pick.rec.cubaseWindowWasOpen);
    if (!viewAlive(&v) || !trackShown(pick.track) || !H->canvasVisible(v.canvas)) return false;
    if (ok) {
        auto eit = v.embeds.find(pick.rec.insert);
        if (eit != v.embeds.end()) {
            auto rit = M.remembered.find(pick.track);
            if (rit != M.remembered.end()) {
                for (auto& rr : rit->second) {
                    if (rr.insert == pick.rec.insert) {
                        rr.lost = false;
                        rr.cubaseWindowWasOpen = eit->second.cubaseWindowWasOpen;
                        rr.userW = eit->second.userW;
                        rr.userH = eit->second.userH;
                        break;
                    }
                }
            }
        } else {
            forgetInsert(pick.track, pick.rec.insert);
        }
    } else if (CU_HOST_HAS_FN(H, insertEmbedded) && H->insertEmbedded(pick.rec.insert) == 1 && !v.embeds.count(pick.rec.insert)) {
        auto rit = M.remembered.find(pick.track);
        if (rit != M.remembered.end())
            for (auto& rr : rit->second) if (rr.insert == pick.rec.insert) rr.lost = true;
        H->log(H, CU_LOG_INFO, "re-embed waits: ins=%p is still held by the core (embedOpen refused), kept until it is free",
               (void*)pick.rec.insert);
    } else {
        forgetInsert(pick.track, pick.rec.insert);
        H->log(H, CU_LOG_INFO, "re-embed skipped: ins=%p could not be embedded again (embedOpen refused or failed)",
               (void*)pick.rec.insert);
    }
    return hasPendingReembed(v);
}

bool hasPendingReembed(const View& v)
{
    if (!embedApi()) return false;
    for (CuTrack track : shownTracks()) {
        auto it = M.remembered.find(track);
        if (it == M.remembered.end()) continue;
        for (const auto& r : it->second) {
            if (r.waitsEnable || cardIndex(r.insert) < 0) continue;
            if (v.embeds.count(r.insert) || v.heavyTried.count(r.insert)) continue;
            if (H->insertEditController(r.insert)) return true;
        }
    }
    return false;
}

void scheduleHeavyChildren(View& v)
{
    if (!v.canvas || g_dying) return;
    v.heavyPending = true;
    // Window open already flushed its first frame via UpdateWindow in floatWindowShow: open the Modulators panel
    // immediately via postToUi, then let timer() (which runs after WM_PAINT) step through any embeds one by one.
    // Lower Zone handovers skip postToUi so WM_PAINT paints the cards first before timer() opens embeds.
    if (!v.isWindow || v.heavyPosted) return;
    v.heavyPosted = true;
    CuCanvas target = v.canvas;
    H->postToUi(H, [](void* p) {
        if (g_dying) return;
        CuCanvas cv = static_cast<CuCanvas>(p);
        View* vw = nullptr;
        for (View* cand : g_views) if (cand && cand->canvas == cv) { vw = cand; break; }
        if (!vw) return;
        vw->heavyPosted = false;
        vw->deferHeavy = false;
        if (!vw->owner || !H->canvasVisible(vw->canvas)) return;
        if (vw->isWindow && modUi()) {
            syncModPanels(*vw);
            if (!viewAlive(vw)) return;
        }
        if (!hasPendingReembed(*vw)) {
            vw->heavyPending = false;
            vw->heavyTried.clear();
            syncEmbeds(*vw);
        }
        if (viewAlive(vw)) H->canvasInvalidate(vw->canvas);
    }, target);
}

void applyOwnership()
{
    bool any = false;
    forEachView([&](View& v) {
        bool want = wantsOwnership(v);
        if (want == v.owner) return;
        any = true;
        v.owner = want;
        if (want) {
            v.deferHeavy = true;
            v.heavyPending = false;
            v.heavyTried.clear();
        } else {
            v.deferHeavy = false;
            v.heavyPending = false;
            v.heavyTried.clear();
        }
        H->log(H, CU_LOG_INFO, "embed owner: view %p %s (%s; project: %s)", (void*)&v,
               want ? "is the owner now (cards and embeds)" : "is not the owner any more (placeholder)",
               v.isWindow ? "window" : "Lower Zone",
               !CU_HOST_HAS_FN(H, canvasInActiveProject) ? "unknown" : H->canvasInActiveProject(v.canvas) == 1 ? "active" : H->canvasInActiveProject(v.canvas) == 0 ? "not active" : "unknown");
        endDrag(v);
        if (v.pan.on) { v.pan = {}; H->canvasCaptureMouse(v.canvas, 0); H->canvasSetCursor(v.canvas, 0); }
        closeDropdown(v);
        closeConfirm(v);
        v.focusSearch = nullptr;
        v.settingsOpen = false;
        v.rm = {};
        v.hoverItem = v.hoverRow = -1;
        v.hoverBtn = 0;
        v.hoverQcIns = nullptr;
        v.hoverQc = {};
        v.hoverEmbed = nullptr;
        v.hoverEmbedBtn = EBTN_NONE;
        v.hoverEmbedVBar = VBAR_NONE;
        v.hoverHBar = HBAR_NONE;
        v.hoverWindowBtn = v.hoverPlaceholderBtn = v.hoverPlaceholderIcon = false;
        v.hoverHdr = -1; v.hoverHdrClose = false; v.hoverAdd = false; v.hoverRowsVBar = VBAR_NONE;
        if (tooltipApi()) H->canvasSetTooltip(v.canvas, nullptr, nullptr);
        if (!want) { closeAllEmbedsSilent(v); closeModPanels(v, "the view no longer shows the rows"); }
        H->canvasInvalidate(v.canvas);
    });
    if (rowsUi() != g_rowsUiBuilt) {
        // The window opened (every row is built now, its embeds come with the remembered ones below) or went (only the following
        // row is built; the other rows keep their track, and their remembered embeds stay for the next opening).
        g_rowsUiBuilt = rowsUi();
        any = true;
        if (!g_rowsUiBuilt)                    // the drawers went with the window: learn switched on from one of them goes off
            for (Row& r : M.rows) endRowLearn(r, "the window closed");
        H->log(H, CU_LOG_INFO, "rows: %s", g_rowsUiBuilt ? "the window shows all of them" : "the Lower Zone shows the following one, the others are kept");
        rebuildModel(modelCanvas(), /*allowEmbedSync=*/true);
    }
    if (!any) return;
    forEachView([&](View& v) {
        if (!v.owner) return;
        clampHScroll(v);
        if (v.deferHeavy) {
            if (H->canvasVisible(v.canvas)) scheduleHeavyChildren(v);
            H->canvasInvalidate(v.canvas);
            return;
        }
        if (embedApi() && H->canvasVisible(v.canvas)) reembedRemembered(v);
        if (!viewAlive(&v)) return;
        syncEmbeds(v);
        if (viewAlive(&v)) H->canvasInvalidate(v.canvas);
    });
}

// ---- fold -------------------------------------------------------------------------
// After a fold state changed (a card, or the setting for the cards without a choice of their own): the embeds stay open (a
// folded card's GUI sits beside its strip), and what pointed at a folded card goes.
void settleFolds(View& v)
{
    if (!viewAlive(&v)) return;
    if (v.drag.on && v.drag.insert && isFoldedIns(v.drag.insert)) endDrag(v);   // a knob / bar drag on a card that just folded (the setting changed mid-drag)
    if (v.focusSearch && isFoldedIns(v.focusSearch)) v.focusSearch = nullptr;
    if (v.dd.open && isFoldedIns(v.dd.ins)) closeDropdown(v);
    if (v.cf.open && isFoldedIns(v.cf.ins)) closeConfirm(v);
    syncEmbeds(v);
    if (!viewAlive(&v)) return;
    if (ownsEmbeds(v) && embedApi() && H->canvasVisible(v.canvas)) reembedRemembered(v);
    if (!viewAlive(&v)) return;
    clampHScroll(v);
    v.hoverItem = v.hoverRow = -1;
    v.hoverBtn = 0;
    v.hoverQcIns = nullptr;
    v.hoverQc = {};
    syncEmbedBounds(v);
    if (viewAlive(&v) && v.mouseIn && !v.drag.on) updateHover(v, v.lastPos);
    if (viewAlive(&v)) H->canvasInvalidate(v.canvas);
}

void setFolded(CuInsert ins, bool folded)
{
    CuTrack track = trackOfInsert(ins);
    if (!track) return;
    M.folded[track][ins] = folded;
    if (folded) setLearn(ins, false, "the card was folded");
    else if (int ci = cardIndex(ins); ci >= 0)
        ensureCardParams(modelCanvas(), M.cards[ci], /*wantSize=*/true);
    H->log(H, CU_LOG_INFO, "card %p %s", (void*)ins, folded ? "folded" : "unfolded");
    forEachView([](View& v) { settleFolds(v); });
}

// "Cards start folded" changed: the cards without a choice of their own follow it.
bool g_foldDefaultApplied = false;
int g_settingToken = 0;
void applyFoldDefault()
{
    if (g_foldDefaultApplied == S.startFolded) return;
    g_foldDefaultApplied = S.startFolded;
    H->log(H, CU_LOG_INFO, "cards start %s", S.startFolded ? "folded" : "unfolded");
    for (auto& c : M.cards) {
        if (isFolded(c)) setLearn(c.insert, false, "the card was folded");
        else ensureCardParams(modelCanvas(), c, /*wantSize=*/true);
    }
    forEachView([](View& v) { settleFolds(v); });
}

// "Default view" changed, on the page or in the settings menu: the cards that follow it change view (a learn on one that goes
// back to the list ends); every view repaints, an open settings menu shows the new tick.
bool g_defaultQcApplied = true;
void applyDefaultView()
{
    if (g_defaultQcApplied == S.defaultQc) return;
    g_defaultQcApplied = S.defaultQc;
    for (const auto& c : M.cards)
        if (isLearning(c.insert) && !cardQc(c)) setLearn(c.insert, false, "default view changed");
    H->log(H, CU_LOG_INFO, "default parameter view: %s", S.defaultQc ? "Quick Controls" : "parameter list");
    invalidateAll();
}

// "Always on Top" changed, on the page or in the settings menu: the open window follows at once.
bool g_alwaysOnTopApplied = true;
void applyAlwaysOnTop()
{
    if (g_alwaysOnTopApplied == S.alwaysOnTop) return;
    g_alwaysOnTopApplied = S.alwaysOnTop;
    if (g_win && alwaysOnTopApi()) H->floatWindowSetAlwaysOnTop(g_win, S.alwaysOnTop ? 1 : 0);
    H->log(H, CU_LOG_INFO, "window always on top: %s", S.alwaysOnTop ? "on" : "off");
    invalidateAll();
}

// The settings the mod reacts to: read again (at most once a second, force: now) from any view's timer, and when the
// host says the page changed. The file is the truth: a hand edit of it applies too.
void pollSettings(bool force)
{
    static ULONGLONG last = 0;
    ULONGLONG now = nowMs();
    if (!force && now - last < 1000) return;
    last = now;
    loadSettings();
    applyFoldDefault();
    applyDefaultView();
    applyAlwaysOnTop();
    applyOwnership();
}

void onSettingChanged(void*, const char*)
{
    pollSettings(true);
    invalidateAll();                    // an open settings menu shows the ticks of the page's change
}

// The placeholder's button: the window closes, the owner is the Lower Zone view again.
void bringBack()
{
    requestCloseWindow();
    applyOwnership();
}

// The placeholder's window icon (shown only while the window is open): brings the window to the front (restored when minimised;
// the core takes it to the front only while Cubase has the foreground, i.e. after the user's click).
void placeholderIconClick(View&)
{
    if (!windowOpen()) return;
    if (g_win && windowApi()) {
        H->log(H, CU_LOG_INFO, "window: brought to the front from the Lower Zone placeholder");
        H->floatWindowShow(g_win, 1);
    }
}

// The key command "Open / close window" (mod.json `commands`): the window opens, or goes back to the Lower Zone when it is open (the
// same as the toolbar's push switch). The call comes inside Cubase's key handling, so the work is posted.
void onToggleWindowCommand(void*, const char*)
{
    H->postToUi(H, [](void*) {
        if (g_dying) return;
        if (windowOpen()) {
            H->log(H, CU_LOG_INFO, "window: closed by the key command");
            bringBack();
        } else {
            const View* o = lowerOwner();
            H->log(H, CU_LOG_INFO, "window: opened by the key command");
            requestOpenWindow(o ? o->canvas : nullptr);
        }
    }, nullptr);
}

void onCanvasVis(void*, CuCanvas c, int visible)
{
    View* v = static_cast<View*>(H->canvasData(c));
    if (!v || !viewAlive(v)) return;
    if (visible) v->activeAt = nowMs();
    loadSettings();
    applyFoldDefault();
    applyOwnership();
    if (!viewAlive(v)) return;
    if (!visible) {
        // Only the owner's view leaving is a tab switch of the cards that are on screen: a hidden placeholder (the Lower Zone
        // tab left while the window is open, or the view of another project) holds nothing to forget or to stop.
        if (v->owner) {
            if (!S.reembedOnTabSwitch && !v->isWindow)    // a minimised or closing window is no tab switch
                for (CuTrack t : shownTracks()) forgetTrack(t);
            stopAllLearn("the tab was left");
        }
        v->settingsOpen = false;
        closeDropdown(*v);
        closeConfirm(*v);
        return;
    }
    // Canvas became visible (initial show, sub-tab return, or Lower Zone tab return):
    CuRect b = H->canvasBounds(c);
    v->w = b.w; v->h = b.h;
    if (M.dirty || M.needsMeasure) rebuildModel(c, /*allowEmbedSync=*/false);
    if (!viewAlive(v)) return;
    if (v->deferHeavy) {
        scheduleHeavyChildren(*v);
        if (viewAlive(v)) H->canvasInvalidate(c);
        return;
    }
    if (S.reembedOnTabSwitch || v->isWindow) reembedRemembered(*v);
    if (!viewAlive(v)) return;
    syncEmbeds(*v);
    if (viewAlive(v)) H->canvasInvalidate(c);
}

// ---- model -------------------------------------------------------------------
// The row that follows the selection takes the selected track (the selection changed, the project changed, the mod started).
void followSelection()
{
    int fi = followIndex();
    if (fi < 0) return;
    setRowTrack(M.rows[fi], H->activeTrack());
}

// Row `ri` ends: its embeds go (unless another row shows the same plug-ins), its watch ends; the follow goes to a neighbour.
void closeRow(int ri)
{
    if (ri < 0 || ri >= (int)M.rows.size() || M.rows.size() <= 1) return;
    closeRowEmbeds(ri);
    bool wasFollow = M.rows[ri].id == M.followId;
    CuTrack t = M.rows[ri].track;
    endRowLearn(M.rows[ri], "the row closed");
    unwatchRow(M.rows[ri]);
    M.rows.erase(M.rows.begin() + ri);
    if (wasFollow) M.followId = M.rows[std::max(0, ri - 1)].id;
    H->log(H, CU_LOG_INFO, "row %d closed (track %p); %d row(s) left, row %d follows the selection", ri + 1, (void*)t, (int)M.rows.size(),
           followIndex() + 1);
}

// Rows whose track was deleted: the row closes (undo does not bring it back); the one that follows the selection goes to the
// selected track instead (it was the selection that moved on).
void reconcileRows()
{
    if (!rowsApi()) return;
    CuTrack act = H->activeTrack();
    for (int ri = 0; ri < (int)M.rows.size();) {
        Row& r = M.rows[ri];
        if (!r.track) { ++ri; continue; }
        watchRow(r);                                         // the core refused it before (not listed then): again
        CuTrackInfo ti{};
        ti.structSize = sizeof ti;
        if (H->trackInfo(r.track, &ti) != 0 || r.track == act) { ++ri; continue; }
        CuTrack gone = r.track;
        H->log(H, CU_LOG_INFO, "row %d: track %p is gone", ri + 1, (void*)gone);
        if (r.id == M.followId || M.rows.size() <= 1) {
            closeRowEmbeds(ri);
            setRowTrack(r, act);
            ++ri;
        } else {
            closeRow(ri);                                    // not ++ri: the next row moved up
        }
        forgetTrack(gone);
        M.folded.erase(gone);
    }
}

void rebuildModel(CuCanvas canvas, bool allowEmbedSync)
{
    if (M.rebuilding) {
        M.dirty = true;
        return;
    }
    double tRm0 = qpcNowMs(), tParams = 0, tQc = 0, tViews = 0;
    int totalParams = 0;
    M.rebuilding = true;
    struct RebuildGuard { bool& f; ~RebuildGuard() { f = false; } } rguard{ M.rebuilding };

    if (M.syncFollow) {
        M.syncFollow = false;
        followSelection();
    }
    for (int pass = 0; pass < 2; ++pass) {
        M.dirty = false;                       // first: events raised while rebuilding re-arm it
        M.needsMeasure = false;
        g_hiddenIns.clear();
        reconcileRows();
        // Reuse loaded parameter metadata & measured widths of cards that are still in the rack.
        std::unordered_map<CuInsert, Card> prevCards;
        prevCards.reserve(M.cards.size());
        for (auto& old : M.cards)
            if (old.insert && old.paramsLoaded) prevCards.emplace(old.insert, std::move(old));
        std::vector<Card> newCards;
        std::vector<Item> newItems;
        char buf[256];
        for (int ri = 0; ri < (int)M.rows.size(); ++ri) {
            Row& row = M.rows[ri];
            row.qcDefaultsKnown = false;       // track inserts / instrument may have changed
            CuTrack t = row.track;
            row.trackName.clear();
            row.hasColor = false;
            row.enabled = true;
            if (t) { H->trackName(t, buf, sizeof buf); row.trackName = buf; }
            if (t && rowsApi()) {
                CuTrackInfo ti{};
                ti.structSize = sizeof ti;
                if (H->trackInfo(t, &ti) != 0) {
                    row.enabled = (ti.flags & CU_TRACK_ENABLED) != 0;       // Disable Track: no channel, no slots
                    row.hasColor = (ti.flags & CU_TRACK_HAS_COLOR) != 0;
                    row.color = 0xFF000000u | ti.colorArgb;
                }
            }
            row.firstItem = (int)newItems.size();
            row.firstCard = (int)newCards.size();
            int n = (t && row.enabled) ? H->insertCount(t) : 0;
            if (!rowBuilt(row)) {                  // the Lower Zone shows the following row only: this one is built when the window opens
                for (int i = 0; i < n; ++i)
                    if (CuInsert ins = H->insertAt(t, i)) g_hiddenIns.insert(ins);
                row.nItems = row.nCards = 0;
                continue;
            }
            bool add = t && row.enabled && canAdd();
            int run = -1;                          // first slot of the current run of empty slots
            for (int i = 0; i < n; ++i) {
                CuInsert ins = H->insertAt(t, i);
                if (!ins) { if (run < 0) run = i; continue; }
                if (run >= 0 && add) newItems.push_back({ -1, ri, run, i - 1, false });
                run = -1;
                Card c;
                if (auto pit = prevCards.find(ins); pit != prevCards.end() &&
                    (!pit->second.paramsLoaded || H->paramCount(ins) == pit->second.rawParamCount)) {
                    c = std::move(pit->second);
                    prevCards.erase(pit);
                }
                c.insert = ins;
                c.track = t;
                c.row = ri;
                c.pos = i;
                c.item = (int)newItems.size();
                newItems.push_back({ (int)newCards.size(), ri, i, i, false });
                H->insertName(ins, buf, sizeof buf);
                c.name = buf[0] ? buf : std::string(T("Insert ", "插槽 ")) + std::to_string(i + 1);
                c.active = H->insertActive(ins) != 0;
                c.bypassed = H->insertBypassed(ins) != 0;
                c.editorShown = editorApi() && H->insertEditorShown(ins) != 0;
                double tp0 = qpcNowMs();
                readQc(c);
                double tp1 = qpcNowMs();
                // Load parameter list & measure width only for unfolded cards (folded strips have fixed kFoldW width).
                if (!isFolded(c)) {
                    ensureCardParams(canvas, c, /*wantSize=*/true);
                    totalParams += (int)(c.params.size() + c.extra.size());
                    if (!c.sized && !canvas && M.fixedBodyW <= 0) M.needsMeasure = true;
                }
                double tp2 = qpcNowMs();
                tQc += tp1 - tp0; tParams += tp2 - tp1;
                newCards.push_back(std::move(c));
            }
            if (run >= 0 && add) newItems.push_back({ -1, ri, run, n - 1, true });
            if (t && row.enabled && modUi() && H->modulatorCount(t) > 0) {   // the modulators: the divider and Cubase's panel (a track without them shows neither)
                auto rf = M.panelRefused.find(row.id);
                if (rf == M.panelRefused.end() || rf->second != t) {
                    newItems.push_back({ -1, ri, 0, 0, false, IK_MOD_DIV });
                    newItems.push_back({ -1, ri, 0, 0, false, IK_MOD_PANEL });
                }
            }
            row.nItems = (int)newItems.size() - row.firstItem;
            row.nCards = (int)newCards.size() - row.firstCard;
            if (row.qcOpen && rowsUi()) readTrackQc(row);
        }
        M.cards = std::move(newCards);
        for (auto& c : M.cards) if (c.paramsLoaded) indexParams(c);    // the vectors moved: the pointers are made again
        M.items = std::move(newItems);
        M.anyTrackSelected = false;
        if (followName().empty() && rowsApi()) {
            int tn = H->trackList(nullptr, 0);
            if (tn > 0) {
                std::vector<CuTrack> tl((size_t)tn);
                int got = H->trackList(tl.data(), tn);
                for (int ti = 0; ti < got; ++ti) {
                    CuTrackInfo info{};
                    info.structSize = sizeof info;
                    if (H->trackInfo(tl[ti], &info) != 0 && (info.flags & CU_TRACK_SELECTED)) {
                        M.anyTrackSelected = true;
                        break;
                    }
                }
            }
        }
        if (!M.dirty) break;
    }

    if (M.wheel.active) {
        bool ok = M.wheel.tqc ? trackShown(M.wheel.tqcTrack) : (cardIndex(M.wheel.insert) >= 0);
        if (!ok) flushWheelEdit();
    }

    // Quick Controls UI state of inserts that are gone (the core ended their learn sessions).
    for (auto it = M.viewMode.begin(); it != M.viewMode.end();) it = !insertKnown(it->first) ? M.viewMode.erase(it) : std::next(it);
    for (auto it = M.qcUi.begin(); it != M.qcUi.end();) it = !insertKnown(it->first) ? M.qcUi.erase(it) : std::next(it);
    for (auto it = M.stripOpen.begin(); it != M.stripOpen.end();) it = !insertKnown(*it) ? M.stripOpen.erase(it) : std::next(it);
    for (auto it = M.selected.begin(); it != M.selected.end();) it = !insertKnown(*it) ? M.selected.erase(it) : std::next(it);
    if (M.selAnchor && !insertKnown(M.selAnchor)) M.selAnchor = nullptr;
    for (auto it = M.modOpen.begin(); it != M.modOpen.end();) it = !insertKnown(*it) ? M.modOpen.erase(it) : std::next(it);
    for (auto it = M.panelRefused.begin(); it != M.panelRefused.end();) {   // a row that went or shows another track is asked again
        int ri = rowIndexOfId(it->first);
        it = ri < 0 || M.rows[ri].track != it->second ? M.panelRefused.erase(it) : std::next(it);
    }

    // Prune remembered entries on the shown tracks whose insert no longer exists.
    for (CuTrack t : shownTracks()) {
        auto rit = M.remembered.find(t);
        if (rit != M.remembered.end()) {
            auto& list = rit->second;
            bool off = false;                  // a disabled track has no inserts for now: its embeds wait for Enable Track
            for (const Row& row : M.rows)
                if (row.track == t && !row.enabled) off = true;
            for (auto& r : list) {
                if (cardIndex(r.insert) >= 0) continue;
                if (off) { r.waitsEnable = true; r.lost = true; continue; }
                if (!r.waitsEnable) continue;
                r.waitsEnable = false;         // enabled again: its inserts are new objects, the one in the old slot takes the embed
                for (const Card& c : M.cards)
                    if (c.track == t && c.pos == r.pos) { r.insert = c.insert; r.lost = true; break; }
            }
            list.erase(std::remove_if(list.begin(), list.end(),
                                      [](const RememberedEmbed& r) { return cardIndex(r.insert) < 0 && !r.waitsEnable; }),
                       list.end());
            if (list.empty()) M.remembered.erase(rit);
        }
        auto fit = M.folded.find(t);
        if (fit != M.folded.end()) {
            for (auto it = fit->second.begin(); it != fit->second.end();) it = !insertKnown(it->first) ? fit->second.erase(it) : std::next(it);
            if (fit->second.empty()) M.folded.erase(fit);
        }
    }

    double tv0 = qpcNowMs();
    // Views: drop state for plugins that are gone, close edits/embeds whose plugin vanished.
    forEachView([allowEmbedSync](View& v) {
        if (v.dd.open && cardIndex(v.dd.ins) < 0) closeDropdown(v);
        if (v.cf.open && (v.cf.track ? !trackShown(v.cf.track) : cardIndex(v.cf.ins) < 0)) closeConfirm(v);
        for (auto it = v.cv.begin(); it != v.cv.end();) {
            bool alive = insertKnown(it->first);
            it = alive ? std::next(it) : v.cv.erase(it);
        }
        if (allowEmbedSync) {
            std::vector<CuInsert> gone;
            for (auto& [ins, ec] : v.embeds)
                if (cardIndex(ins) < 0) gone.push_back(ins);
            for (CuInsert ins : gone) {
                if (!viewAlive(&v)) return;
                auto it = v.embeds.find(ins);
                if (it == v.embeds.end()) continue;
                CuEmbed h = it->second.handle;
                int tok = it->second.heightToken;
                v.embeds.erase(it);
                closeModDrawerOf(ins);
                if (h && embedApi()) H->embedClose(h, 0);
                if (tok > 0 && zoneHeightApi()) H->zoneHeightRelease(tok);
            }
            if (!viewAlive(&v)) return;
        }
        refreshAllEmbedTopbars(v);
        if (!viewAlive(&v)) return;
        if (v.drag.on && !v.drag.hscroll && !v.drag.hbarPart && !v.drag.divider && !v.drag.rowsVScroll && !v.drag.rowsVBarPart && !v.drag.tqc &&
            cardIndex(v.drag.insert) < 0)
            endDrag(v);
        if (v.drag.on && v.drag.tqc && !trackShown(v.drag.tqcTrack)) endDrag(v);   // its row went or shows another track
        if (!viewAlive(&v)) return;
        if (v.focusSearch && (!v.cv.count(v.focusSearch) || !searchShown(v, v.focusSearch))) v.focusSearch = nullptr;   // its card left the view
        v.hoverItem = v.hoverRow = -1;
        v.hoverBtn = 0;
        v.hoverHdr = -1;
        v.hoverHdrClose = false;
        v.hoverAdd = false;
        v.hoverEmbed = nullptr;
        v.hoverEmbedBtn = EBTN_NONE;
        v.hoverEmbedVBar = VBAR_NONE;
        clampHScroll(v);   // the rows may have shrunk
        v.vscroll = std::clamp(v.vscroll, 0.f, maxVScroll(v));
        if (allowEmbedSync) syncEmbeds(v);
        else if (!v.embeds.empty() || !v.panels.empty()) scheduleEmbedSync(v);   // the panels move with the layout too
        if (viewAlive(&v) && v.mouseIn && !v.drag.on) updateHover(v, v.lastPos);  // indices changed: re-hit
    });
    tViews = qpcNowMs() - tv0;
    updateWindowTitle();
    invalidateAll();
    double tRmTot = qpcNowMs() - tRm0;
    if (tRmTot >= 2.0) {
        H->log(H, CU_LOG_INFO, "perf rebuildModel: total=%.1fms rows=%zu cards=%zu params=%d (params+size=%.1fms qc=%.1fms views=%.1fms)",
               tRmTot, M.rows.size(), M.cards.size(), totalParams, tParams, tQc, tViews);
    }
}

// "+ add row": a new row under the last one shows the selected track and takes over the following of the selection.
void addRow()
{
    if (!rowsUi() || g_dying) return;
    Row r;
    r.id = M.nextRowId++;
    M.rows.push_back(r);
    setRowTrack(M.rows.back(), H->activeTrack());
    M.followId = r.id;
    H->log(H, CU_LOG_INFO, "row %d added (track %p, watched %d); %d rows, it follows the selection", (int)M.rows.size(), (void*)M.rows.back().track,
           M.rows.back().watched ? 1 : 0, (int)M.rows.size());
    rebuildModel(modelCanvas(), /*allowEmbedSync=*/true);
    forEachView([](View& v) { v.vscroll = maxVScroll(v); syncEmbedBounds(v); });   // the new row comes into view
    invalidateAll();
}

// Click on a row's header: the following of the selection goes to it; it keeps its track until Cubase's selection changes.
void selectRow(int ri)
{
    if (ri < 0 || ri >= (int)M.rows.size() || M.rows[ri].id == M.followId) return;
    M.followId = M.rows[ri].id;
    H->log(H, CU_LOG_INFO, "row %d follows the selection now (track %p), the others keep theirs", ri + 1, (void*)M.rows[ri].track);
    updateWindowTitle();
    invalidateAll();
}

// ---- track Quick Controls: the drawer's actions ---------------------------------------------------------------------------
// The row's drawer opens or closes (the window); the rows are laid out again and the embeds follow.
void setTqcOpen(int ri, bool open, const char* why)
{
    if (ri < 0 || ri >= (int)M.rows.size() || !tqcApi()) return;
    Row& r = M.rows[ri];
    if (r.qcOpen == open) return;
    r.qcOpen = open;
    CuTrack t = r.track;
    if (open) readTrackQc(r);
    else endRowLearn(r, "the drawer closed");
    H->log(H, CU_LOG_INFO, "row %d (track %p): Quick Controls drawer %s (%s)", ri + 1, (void*)t, open ? "open" : "closed", why);
    forEachView([open, t](View& v) {
        if (!open && v.drag.on && v.drag.tqc && v.drag.tqcTrack == t) endDrag(v);
        v.vscroll = std::clamp(v.vscroll, 0.f, maxVScroll(v));
        if (!v.embeds.empty()) syncEmbeds(v);
        else syncEmbedBounds(v);
    });
    invalidateAll();
}

// The row's modulators in a row under its inserts (the Mod button, the row menu) or beside them behind the divider. The choice is the one
// new rows and the next session start with (S.modBelow, kept in the mod's settings).
void setModBelow(int ri, bool below, const char* why)
{
    if (ri < 0 || ri >= (int)M.rows.size() || !modApi()) return;
    Row& r = M.rows[ri];
    if (r.modBelow == below) return;
    r.modBelow = below;
    S.modBelow = below;
    saveBoolSetting(kSetModBelow, below);
    H->log(H, CU_LOG_INFO, "row %d (track %p): modulators %s the inserts (%s)", ri + 1, (void*)r.track, below ? "below" : "beside", why);
    forEachView([](View& v) {
        clampHScroll(v);
        v.vscroll = std::clamp(v.vscroll, 0.f, maxVScroll(v));
        if (!v.embeds.empty()) syncEmbeds(v);
        else syncEmbedBounds(v);
    });
    invalidateAll();
}

// Cubase's own learn on the row's track (what the Inspector's Learn does): on into `slot` (moved there when it is on), or off (slot < 0).
// A touched parameter of the track (an insert's GUI, a card's knob, the channel) is assigned to the learning slot by Cubase.
void tqcLearn(Row& r, int slot, const char* why)
{
    if (!tqcLearnApi() || !r.track) return;
    int rc;
    if (slot < 0) {
        rc = H->trackQcLearn(r.track, -1, 0);
        r.qcLearnMine = false;
    } else {
        rc = H->trackQcLearn(r.track, slot, 1);
        if (rc == 0) { r.qcLearnMine = true; r.qcSel = slot; }
    }
    H->log(H, rc == 0 ? CU_LOG_INFO : CU_LOG_WARN, "track QC learn %s: row (id %d), track %p%s%s (%s): %d", slot < 0 ? "off" : "on",
           r.id, (void*)r.track, slot < 0 ? "" : ", slot ", slot < 0 ? "" : std::to_string(slot + 1).c_str(), why, rc);
    readTrackQc(r);
    invalidateAll();
}

// Empties one slot of the row's track, or all of them (CU_TRACK_QC_ALL: asked first, as Cubase does).
void tqcClear(Row& r, int slot)
{
    if (!tqcApi() || !r.track) return;
    int rc = H->trackQcClear(r.track, slot);
    if (slot == CU_TRACK_QC_ALL) H->log(H, rc == 0 ? CU_LOG_INFO : CU_LOG_WARN, "track QC clear all: track %p: %d", (void*)r.track, rc);
    else H->log(H, rc == 0 ? CU_LOG_INFO : CU_LOG_WARN, "track QC slot %d cleared: track %p: %d", slot + 1, (void*)r.track, rc);
    for (Row& o : M.rows)                  // another row may show the same track
        if (o.track == r.track && o.qcOpen) readTrackQc(o);
    invalidateAll();
}

// The Inspector header's Read all / Write all of the row's track, and "Get Default QCs from Plug-in": Cubase's own values, so the
// Inspector's buttons follow at once and the other rows of the same track are read again. Write all on turns Read all on with it; off
// leaves it, as in the Inspector. Nothing is asked: neither has a dialog in Cubase.
void tqcHeaderSet(Row& r, const char* name, int32_t value, const char* why)
{
    if (!tqcHeaderApi() || !r.track || !r.qcOk) return;
    int32_t v = value;
    int rc = H->trackQcHeader(r.track, name, 1, &v);
    H->log(H, rc == 0 ? CU_LOG_INFO : CU_LOG_WARN, "track QC header %s = %d: row (id %d), track %p (%s): %d (reads %d)", name, (int)value, r.id,
           (void*)r.track, why, rc, rc == 0 ? (int)v : -1);
    bool global = strcmp(name, "QCActive") == 0;      // one value for every track: every open drawer reads it again
    for (Row& o : M.rows)                  // another row may show the same track
        if ((global || o.track == r.track) && o.qcOpen) readTrackQc(o);
    invalidateAll();
}

// A press on a slot's knob or value line: a gesture on the track Quick Control (trackQcEdit: automation like the Inspector's knob),
// dragged until the release; an on / off slot flips at once. Cubase's learn would take the gesture for a touch and assign the
// slot's own parameter to the learning slot: it goes off first.
void tqcStartEdit(View& v, int ri, int slot, CuPoint pos, int modifiers)
{
    if (ri < 0 || ri >= (int)M.rows.size() || slot < 0 || slot >= CU_QC_SLOTS) return;
    Row& r = M.rows[ri];
    if (!r.qcOk || !r.qc[slot].assigned || !r.track) return;
    endDrag(v);
    if ((r.qcFlags & CU_TRACK_QC_FLAG_LEARNING) && tqcLearnApi()) tqcLearn(r, -1, "an edit on the drawer");
    r.qcSel = slot;
    if (r.qc[slot].style == 1) {           // on / off
        flushWheelEdit();
        if (H->trackQcEdit(r.track, slot, CU_QC_EDIT_BEGIN, 0) != 0) {
            H->log(H, CU_LOG_WARN, "track QC edit: slot %d of track %p refused", slot + 1, (void*)r.track);
            return;
        }
        H->trackQcEdit(r.track, slot, CU_QC_EDIT_PERFORM, r.qc[slot].normalized > .5 ? 0.0 : 1.0);
        H->trackQcEdit(r.track, slot, CU_QC_EDIT_END, 0);
        readTrackQc(r);
        invalidateAll();
        return;
    }
    v.drag.on = true;
    v.drag.tqc = true;
    v.drag.began = false;
    v.drag.tqcTrack = r.track;
    v.drag.tqcSlot = slot;
    v.drag.start = pos.y;
    v.drag.lastY = pos.y;
    v.drag.startValue = r.qc[slot].normalized;
    v.drag.curValue = r.qc[slot].normalized;
    v.drag.shift = (modifiers & CU_MOD_SHIFT) != 0;
    H->canvasCaptureMouse(v.canvas, 1);
}

// Coalesced Ctrl + wheel on a track Quick Control slot: notches within kWheelEditIdleMs share one gesture.
void wheelTqcEdit(Row& r, int slot, double delta)
{
    if (anyParamDrag()) return;
    if (!r.qcOk || slot < 0 || slot >= CU_QC_SLOTS || !r.qc[slot].assigned || !r.track) return;
    if ((r.qcFlags & CU_TRACK_QC_FLAG_LEARNING) && tqcLearnApi()) tqcLearn(r, -1, "an edit on the drawer");
    r.qcSel = slot;
    double nv = std::clamp(r.qc[slot].normalized + delta, 0.0, 1.0);
    bool same = M.wheel.active && M.wheel.tqc && M.wheel.tqcTrack == r.track && M.wheel.tqcSlot == slot;
    if (!same) flushWheelEdit();
    if (std::fabs(nv - r.qc[slot].normalized) <= 1e-6) {
        if (M.wheel.active) M.wheel.lastMs = nowMs();
        return;
    }
    if (!M.wheel.active) {
        if (H->trackQcEdit(r.track, slot, CU_QC_EDIT_BEGIN, 0) != 0) return;
        M.wheel = { true, true, nullptr, 0, r.track, slot, nowMs() };
    }
    if (H->trackQcEdit(r.track, slot, CU_QC_EDIT_PERFORM, nv) == 0) {
        for (Row& o : M.rows)
            if (o.track == r.track) o.qc[slot].normalized = nv;
    }
    M.wheel.lastMs = nowMs();
    readTrackQc(r);
    invalidateAll();
}

// Fast-path for CU_EVENT_INSERTS_CHANGED when no insert was added, removed, moved or swapped (e.g. Bypass / Active toggle):
// updates active/bypassed/editorShown/name in-place and skips full rebuildModel().
bool tryQuickUpdateInserts()
{
    if (M.rebuilding || M.dirty || M.needsMeasure || !g_hiddenIns.empty()) return false;
    for (const auto& [t, list] : M.remembered)
        for (const auto& r : list)
            if (r.lost || r.waitsEnable) return false;
    size_t ci = 0;
    for (int ri = 0; ri < (int)M.rows.size(); ++ri) {
        const Row& row = M.rows[ri];
        if (!rowBuilt(row)) return false;
        int n = (row.track && row.enabled) ? H->insertCount(row.track) : 0;
        for (int pos = 0; pos < n; ++pos) {
            CuInsert ins = H->insertAt(row.track, pos);
            if (!ins) continue;
            if (ci >= M.cards.size()) return false;
            const Card& c = M.cards[ci];
            if (c.row != ri || c.track != row.track || c.pos != pos || c.insert != ins) return false;
            if (c.paramsLoaded && H->paramCount(ins) != c.rawParamCount) return false;
            ++ci;
        }
    }
    if (ci != M.cards.size()) return false;

    double t0 = qpcNowMs();
    char buf[256];
    for (Card& c : M.cards) {
        H->insertName(c.insert, buf, sizeof buf);
        c.name = buf[0] ? buf : std::string(T("Insert ", "插槽 ")) + std::to_string(c.pos + 1);
        c.active = H->insertActive(c.insert) != 0;
        c.bypassed = H->insertBypassed(c.insert) != 0;
        c.editorShown = editorApi() && H->insertEditorShown(c.insert) != 0;
    }
    forEachView([](View& v) {
        refreshAllEmbedTopbars(v);
        if (viewAlive(&v) && v.mouseIn && !v.drag.on) updateHover(v, v.lastPos);
    });
    invalidateAll();
    double dt = qpcNowMs() - t0;
    if (dt >= 2.0)
        H->log(H, CU_LOG_INFO, "perf quickUpdateInserts: total=%.1fms cards=%zu", dt, M.cards.size());
    return true;
}

void onEvent(void*, CuEvent ev)
{
    if (ev == CU_EVENT_SHUTDOWN) {
        g_dying = true;
        g_panelsOff = true;
        flushWheelEdit();
        forEachView([](View& v) { endDrag(v); closeAllEmbedsSilent(v); closeModPanels(v, "Cubase is shutting down"); });
        M.cards.clear();
        M.items.clear();
        for (Row& r : M.rows) { r.nItems = r.nCards = 0; r.watched = false; r.track = nullptr; }   // the core drops the watches itself
        M.remembered.clear();
        M.folded.clear();
        M.selected.clear();
        M.selAnchor = nullptr;
        M.panelRefused.clear();
        return;
    }
    if (ev == CU_EVENT_PROJECT_CHANGED) {
        double tp0 = qpcNowMs();
        flushWheelEdit();
        forEachView([](View& v) { endDrag(v); closeAllEmbedsSilent(v); closeModPanels(v, "the project changed"); v.vscroll = 0; });
        M.remembered.clear();
        M.folded.clear();
        M.selected.clear();
        M.selAnchor = nullptr;
        M.panelRefused.clear();
        // One row again (rows are not kept across projects); the core ended every watch with the project.
        M.rows.clear();
        Row r;
        r.id = M.nextRowId++;
        M.rows.push_back(r);
        M.followId = r.id;
        M.syncFollow = true;
        applyOwnership();               // the active project's Lower Zone view owns now
        CuCanvas c = modelCanvas();
        rebuildModel(c, /*allowEmbedSync=*/true);
        H->log(H, CU_LOG_INFO, "perf PROJECT_CHANGED: total=%.1fms", qpcNowMs() - tp0);
        return;
    }
    if (ev == CU_EVENT_ACTIVE_TRACK_CHANGED) {
        loadSettings();
        int fi = followIndex();
        CuTrack oldTrack = fi >= 0 ? M.rows[fi].track : nullptr;
        CuTrack newTrack = H->activeTrack();
        CuCanvas c = modelCanvas();
        if (fi < 0 || newTrack == oldTrack) {
            rebuildModel(c, /*allowEmbedSync=*/true);
            return;
        }
        // Only the selected row moves to the new track. Its old track's embeds go down cleanly without reopening Cubase's
        // floating windows (their height requests are released at once; the core settles the zone a tick later, so the new
        // track's embeds, requested meanwhile, do not bounce it); the other rows keep theirs, embeds included.
        closeRowEmbeds(fi);
        clearSelection();
        bool oldKept = false;                  // another row shows the old track too
        for (int i = 0; i < (int)M.rows.size(); ++i)
            if (i != fi && M.rows[i].track == oldTrack) oldKept = true;
        if (oldTrack && !oldKept) {
            forgetLost(oldTrack);
            if (!S.reembedOnTrackSwitch) forgetTrack(oldTrack);
        }
        setRowTrack(M.rows[fi], newTrack);
        H->log(H, CU_LOG_INFO, "selection moved: row %d (the selected row) follows, track %p -> %p; the other %d row(s) keep theirs",
               fi + 1, (void*)oldTrack, (void*)newTrack, (int)M.rows.size() - 1);
        c = modelCanvas();
        rebuildModel(c, /*allowEmbedSync=*/true);
        if (S.reembedOnTrackSwitch) {
            forEachView([](View& v) {
                if (embedApi() && H->canvasVisible(v.canvas)) reembedRemembered(v);
            });
        }
        return;
    }
    if (ev == CU_EVENT_TRACK_QC_CHANGED) {      // an assignment or Cubase's learn changed on a track: the open drawers read again
        bool any = false;
        for (Row& r : M.rows) {
            r.qcDefaultsKnown = false;
            if (r.qcOpen && rowsUi() && readTrackQc(r)) any = true;
        }
        if (any) invalidateAll();
        return;
    }
    if (ev == CU_EVENT_INSERT_TOPBAR_CHANGED) {
        forEachView([](View& v) {
            refreshAllEmbedTopbars(v);
            if (viewAlive(&v) && v.mouseIn && !v.drag.on) updateHover(v, v.lastPos);
        });
        invalidateAll();
        return;
    }
    if (ev == CU_EVENT_MOD_PANEL_CLOSED) {      // Cubase closed a panel of ours (its track went or was disabled, its own pin or track picker, ...):
        forEachView([](View& v) {               // laid out again, each row's panel opens anew where it can (a refused track drops its row's)
            syncModPanels(v);
            if (viewAlive(&v)) H->canvasInvalidate(v.canvas);
        });
        return;
    }
    if (ev == CU_EVENT_PARAMS_CHANGED) {
        CuCanvas c = modelCanvas();
        bool any = false;
        for (Card& card : M.cards) {
            if (!card.paramsLoaded) continue;
            int cg = H->paramInfo(card.insert, CU_PARAM_GENERATION, nullptr);
            if (cg > 0 && card.coreParamGen > 0 && cg == card.coreParamGen) continue;
            if (cg > 0) card.coreParamGen = cg;
            if (refreshCardParams(c, card)) {
                readQc(card);
                any = true;
            }
        }
        if (any) {
            forEachView([](View& v) { syncEmbedBounds(v); });
            invalidateAll();
        }
        return;
    }
    if (ev == CU_EVENT_INSERTS_CHANGED && tryQuickUpdateInserts()) return;
    // CU_EVENT_INSERTS_CHANGED, CU_EVENT_TRACKS_CHANGED (a rename, a colour, disabled / enabled, deleted; the rows are read again)
    if (ev == CU_EVENT_TRACKS_CHANGED) M.panelRefused.clear();   // a track the core refused a panel for may be listed now (a folder opened, ...)
    CuCanvas c = modelCanvas();
    rebuildModel(c, /*allowEmbedSync=*/true);
    // An embed the core closed because its insert moved slots or was unloaded comes back with it.
    forEachView([](View& v) {
        if (embedApi() && H->canvasVisible(v.canvas)) reembedRemembered(v, /*onlyLost=*/true);
    });
}

// Filter + clamp for one card in one view (cached by search query + card.paramsGen).
CardView& cardView(View& v, int ci)
{
    Card& card = M.cards[ci];
    ensureCardParams(v.canvas, card, /*wantSize=*/true);
    CardView& cv = v.cv[card.insert];
    if (!cv.filterValid || cv.filteredGen != card.paramsGen || cv.filteredQuery != cv.search) {
        cv.visible.clear();
        std::string q = lower(cv.search);
        for (int i = 0; i < (int)card.params.size(); ++i)
            if (q.empty() || card.params[i].lower.find(q) != std::string::npos) cv.visible.push_back(i);
        cv.filteredQuery = cv.search;
        cv.filteredGen = card.paramsGen;
        cv.filterValid = true;
    }
    float maxScroll = std::max(0.f, cv.visible.size() * kRowH - listRect(cardRect(v, ci)).h);
    cv.scroll = std::clamp(cv.scroll, 0.f, maxScroll);
    return cv;
}

int rowAt(View& v, int ci, CuRect cr, CuPoint p)
{
    CuRect l = listRect(cr);
    if (!inside(l, p)) return -1;
    CardView& cv = cardView(v, ci);
    int r = (int)((p.y - l.y + cv.scroll) / kRowH);
    if (r < 0 || r >= (int)cv.visible.size()) return -1;
    int pi = cv.visible[r];
    return (pi >= 0 && pi < (int)M.cards[ci].params.size()) ? pi : -1;
}

// ---- painting -------------------------------------------------------------------------
// Small knob (ours, after the Modulators macro knob's proportions): 270 deg track arc and the
// value arc in ACCENT, face = the cell + 15 % white, pointer from 0.2 to 0.9 of the face radius.
void drawKnob(CuCanvas c, CuPoint ctr, double v, bool enabled)
{
    const float start = -135.f, sweep = 270.f, face = kKnobR - 2.5f;
    H->drawArc(c, ctr, kKnobR, start, sweep, col(CU_COL_KNOB_TRACK), 2.5f);
    CuColor val = enabled ? col(CU_COL_KNOB_VALUE) : col(CU_COL_TEXT_DISABLED);   // KNOB_VALUE = accent by default
    if (v > 0.001) H->drawArc(c, ctr, kKnobR, start, (float)(sweep * v), val, 2.5f);
    H->drawCircle(c, ctr, face, cuOverlay(col(CU_COL_BACKGROUND), fg(), .15f), 1, 0);
    float a = (float)((start + sweep * v - 90.0) * 3.14159265 / 180.0);
    CuPoint p0{ ctr.x + face * .2f * std::cos(a), ctr.y + face * .2f * std::sin(a) };
    CuPoint p1{ ctr.x + face * .9f * std::cos(a), ctr.y + face * .9f * std::sin(a) };
    CuColor ink = col(CU_COL_TEXT);
    H->drawLine(c, p0, p1, ink, 2);
    H->drawCircle(c, p0, 1, ink, 1, 0);   // round ends
    H->drawCircle(c, p1, 1, ink, 1, 0);
}

// Card: 2 px PANEL_BORDER frame (outer radius 5) around the PANEL fill, darker than the zone.
void cardFrame(CuCanvas c, CuRect r)
{
    H->drawFillRect(c, r, col(CU_COL_PANEL_BORDER), 5);
    H->drawFillRect(c, { r.x + kFrame, r.y + kFrame, r.w - 2 * kFrame, r.h - 2 * kFrame }, col(CU_COL_PANEL), 3);
}

// A row's frame (the window): the zone's colour with a 1 px outline, so the header, the cards and the drawer of a row read as one
// panel on the window's darker ground and the cards' dark frames stand out as they do in the Lower Zone. The row that follows the
// selection has the selection's outline.
void rowFrame(CuCanvas c, CuRect r, bool selected)
{
    H->drawFillRect(c, r, selected ? selectionBorder() : popupBorder(), 5);
    H->drawFillRect(c, { r.x + 1, r.y + 1, r.w - 2, r.h - 2 }, col(CU_COL_BACKGROUND), 4);
}

// The frame around an embedded insert's card and its GUI: a 1 px outline in Cubase's divider colour (the row frame's own outline is
// too faint to hold two cards together on the Lower Zone's ground) on the same ground, so the two read as one unit.
void groupFrame(CuCanvas c, CuRect r)
{
    H->drawFillRect(c, r, divider(), 5);
    H->drawFillRect(c, { r.x + 1, r.y + 1, r.w - 2, r.h - 2 }, col(CU_COL_BACKGROUND), 4);
}

// Name banner: 1 px BANNER_EDGE all round, PANEL_HEADER inside, 13 bold text centred.
void banner(CuCanvas c, CuRect b, const char* text, CuColor ink, CuColor fill = 0, CuColor edge = 0)
{
    H->drawFillRect(c, b, edge ? edge : bannerEdge(), 3);
    H->drawFillRect(c, { b.x + 1, b.y + 1, b.w - 2, b.h - 2 }, fill ? fill : col(CU_COL_PANEL_HEADER), 2);
    H->drawText(c, { b.x + 4, b.y, std::max(0.f, b.w - 8), b.h }, text, CU_FONT_BANNER, ink, CU_ALIGN_CENTER);
}

// One cell of a Cubase VSTFxHeader button group (outer corners rounded radius 3, inner corners square).
// Inset 0.15 DIP vertically to align the 18 DIP layout slot's solid edge with Cubase's VSTFxHeader button edge.
void drawTopBarCell(CuCanvas c, CuRect r, bool first, bool last, CuColor fill, CuColor edge, bool stroke)
{
    constexpr float ext = 8.f;
    CuRect box{ r.x, r.y + 0.15f, r.w, std::max(0.f, r.h - 0.3f) };
    float sx = first ? box.x : box.x - ext;
    float sr = last ? (box.x + box.w) : (box.x + box.w + ext);
    H->pushClip(c, box);
    H->drawFillRect(c, { sx, box.y, sr - sx, box.h }, fill, 3.f);
    if (stroke) H->drawStrokeRect(c, { sx, box.y, sr - sx, box.h }, edge, 3.f, 1.f);
    H->popClip(c);
}

// Overlay scrollbar opacity: 1.0 while hovered or dragged, then 1.0 -> 0.3 over 0.25 s
// (skin scrollbar-opacity="1.0,0.3"). An older core's SCROLLBAR is already the faded colour.
float scrollOpacity(ULONGLONG used, bool held)
{
    if (held || !livePalette()) return 1.f;
    float t = (float)(nowMs() - used) / kFadeMs;
    return 1.f - .7f * std::clamp(t, 0.f, 1.f);
}
bool fading(ULONGLONG used) { return nowMs() - used < (ULONGLONG)kFadeMs + 50; }

// The bar fades as one layer: the track is painted only beside the thumb, so the thumb
// is SCROLLBAR over the surface (244 at 0.3 over the zone = 100), not over the track.
void overlayScrollbar(CuCanvas c, CuRect t, CuRect th, bool vertical, float opacity)
{
    const float rad = kScrollW / 2;
    CuColor track = withAlpha(scrollTrack(), opacity), thumb = withAlpha(col(CU_COL_SCROLLBAR), opacity);
    if (!livePalette()) { H->drawFillRect(c, th, thumb, rad); return; }   // older core: thumb only, as before
    if (vertical) {
        if (th.y > t.y) H->drawFillRect(c, { t.x, t.y, t.w, th.y - t.y + rad }, track, rad);
        float e = th.y + th.h, te = t.y + t.h;
        if (te > e) H->drawFillRect(c, { t.x, e - rad, t.w, te - e + rad }, track, rad);
    } else {
        if (th.x > t.x) H->drawFillRect(c, { t.x, t.y, th.x - t.x + rad, t.h }, track, rad);
        float e = th.x + th.w, te = t.x + t.w;
        if (te > e) H->drawFillRect(c, { e - rad, t.y, te - e + rad, t.h }, track, rad);
    }
    H->drawFillRect(c, th, thumb, rad);
}

bool caretVisible(const View& v)
{
    UINT blink = GetCaretBlinkTime();
    if (blink == 0 || blink == INFINITE) return true;
    return ((nowMs() - v.caretT0) / blink) % 2 == 0;
}

std::string tileLabel(const Item& it)
{
    std::string s = std::string(T("Slot ", "插槽 ")) + std::to_string(it.first + 1);
    if (!it.trailing && it.last > it.first) s += "\xE2\x80\x93" + std::to_string(it.last + 1);   // en dash
    return s;
}

// Solid triangle arrow matching Cubase's project-window scrollbar (a reference capture).
void drawScrollArrowH(CuCanvas c, CuRect box, bool left, CuColor ink)
{
    constexpr float w = 4.f, hh = 2.75f;
    constexpr int steps = 6;
    float cx = box.x + box.w * 0.5f, cy = box.y + box.h * 0.5f;
    float tipX = left ? cx - w * 0.5f : cx + w * 0.5f;
    float sw = w / steps;
    for (int i = 0; i < steps; ++i) {
        float t = (i + 0.5f) / steps;
        float x = left ? (tipX + i * sw) : (tipX - (i + 1) * sw);
        float rw = left ? ((i + 1 < steps) ? sw + 0.5f : sw) : ((i > 0) ? sw + 0.5f : sw);
        float h = 2.f * hh * t;
        H->drawFillRect(c, { x, cy - h * 0.5f, rw, h }, ink, 0);
    }
}

void drawScrollArrowV(CuCanvas c, CuRect box, bool up, CuColor ink)
{
    constexpr float h = 4.f, hw = 2.75f;
    constexpr int steps = 6;
    float cx = box.x + box.w * 0.5f, cy = box.y + box.h * 0.5f;
    float tipY = up ? cy - h * 0.5f : cy + h * 0.5f;
    float sh = h / steps;
    for (int i = 0; i < steps; ++i) {
        float t = (i + 0.5f) / steps;
        float y = up ? (tipY + i * sh) : (tipY - (i + 1) * sh);
        float rh = up ? ((i + 1 < steps) ? sh + 0.5f : sh) : ((i > 0) ? sh + 0.5f : sh);
        float w = 2.f * hw * t;
        H->drawFillRect(c, { cx - w * 0.5f, y, w, rh }, ink, 0);
    }
}

// ---- Quick Controls: layout -------------------------------------------------------------
// One slot, in the card (knob left, two-line box right) or in the strip (knob over the box, as in Cubase's own strip).
constexpr float kStripCellTop = 5.6f, kStripCellH = 99.2f, kStripCellGap = 3.2f, kStripPlate = 52.8f, kStripPlateTop = 4.f, kStripBoxH = 32.8f;
struct QcSlotRects { CuRect cell, ctl, box, name, value; };

QcSlotRects qcSlotRects(CuRect cell, bool strip)
{
    QcSlotRects r{};
    r.cell = cell;
    if (!strip) {
        float side = 2 * kQcKnobR;
        r.ctl = { cell.x + 3, cell.y + (cell.h - side) * .5f, side, side };
        float bx = r.ctl.x + side + 4;
        r.box = { bx, cell.y + (cell.h - kQcBoxH) * .5f, std::max(0.f, cell.x + cell.w - 3 - bx), kQcBoxH };
    } else {
        float bh = kStripBoxH;
        float side = std::max(0.f, std::min(kStripPlate, std::min(cell.w - 8.f, cell.h - bh - 8.f)));
        r.ctl = { cell.x + (cell.w - side) * .5f, cell.y + kStripPlateTop, side, side };
        r.box = { cell.x + kStripCellGap, cell.y + cell.h - bh - kStripCellGap, std::max(0.f, cell.w - 2 * kStripCellGap), bh };
    }
    float bh2 = strip ? kStripBoxH : kQcBoxH;
    r.name = { r.box.x, r.box.y, r.box.w, bh2 * .5f };
    r.value = { r.box.x, r.box.y + bh2 * .5f, r.box.w, bh2 * .5f };
    return r;
}

CuRect qcCardGrid(const CuRect& c) { return underToolRow(c); }

CuRect qcCardSlot(const CuRect& c, int i)   // 2 columns x 4 rows, row by row
{
    CuRect g = qcCardGrid(c);
    float h = std::clamp((g.h - 3 * kQcSlotGap) / 4.f, kQcSlotMinH, kQcSlotH);
    float w = (g.w - kQcSlotGap) / 2.f;
    return { g.x + (i & 1) * (w + kQcSlotGap), g.y + (i >> 1) * (h + kQcSlotGap), w, h };
}

CuRect stripRect(const CuRect& cardR) { return { cardR.x + kPad, cardR.y + kPad + kEmbedTopBarH, std::max(0.f, cardR.w - 2 * kPad), kQcStripH }; }

// Cubase's QC drawer, measured on its plug-in window at 125 % (a reference capture, window 525 -> 662 px high with
// the drawer = 110 DIP): buttons 25 x 18.4 DIP at pitch 24, 5.6 from the left; slot cells from x 34.4, pitch 92, 88.8 wide,
// 5.6 below the top, 99.2 high; knob plate 52.8 across, 4 below the cell top; the box 81.6 x 32.8, 3.2 above the cell's foot.
constexpr float kStripBtnX = 5.6f, kStripBtnPitch = 24.f, kStripSlotsX = 34.4f, kStripRightMargin = 6.4f;
CuRect stripBtn(const CuRect& s, int k)
{
    float y0 = s.y + (s.h - (kToolH + 2 * kStripBtnPitch)) * .5f;
    return { s.x + kStripBtnX, y0 + k * kStripBtnPitch, kQcBtnW, kToolH };
}
// The track drawer's buttons, in the Inspector header's order: Learn, Get Default QCs from Plug-in (only where the track has factory
// Quick Controls), Remove all, then Read all | Write all as the joined pair the Inspector has (two cells side by side, a fence between). They
// are rows at the strip's pitch, centred as for three rows at least (so without the header API, Learn and Remove all sit exactly where
// 0.9.0 had them); the pair makes the slots start one cell further right. 124 DIP hold four rows at pitch 24.
float tqcSlotsX() { return kStripSlotsX + (tqcHeaderApi() ? kTqcPairExtra : 0.f); }
struct TqcBtn { int part; CuRect r; };
int tqcButtons(const Row& r, const CuRect& s, TqcBtn* out)
{
    int parts[3], col = 0;
    bool pair = tqcHeaderApi();
    parts[col++] = QH_LEARN;
    if (r.qcDefaults) parts[col++] = QH_DEFAULTS;
    parts[col++] = QH_REMOVE;
    int rows = col + (pair ? 1 : 0);
    float y0 = s.y + (s.h - (kToolH + (std::max(rows, 3) - 1) * kStripBtnPitch)) * .5f;
    int n = 0;
    // The header's first row is the Quick Controls power button, then Learn (the Inspector's order): two cells like the R | W pair.
    float learnDx = pair ? kQcBtnW : 0.f;
    if (pair) out[n++] = { QH_ACTIVE, { s.x + kStripBtnX, y0, kQcBtnW, kToolH } };
    for (int k = 0; k < col; ++k)
        out[n++] = { parts[k], { s.x + kStripBtnX + (k == 0 ? learnDx : 0.f), y0 + k * kStripBtnPitch, kQcBtnW, kToolH } };
    if (pair) {
        float y = y0 + col * kStripBtnPitch;
        out[n++] = { QH_READ_ALL, { s.x + kStripBtnX, y, kQcBtnW, kToolH } };
        out[n++] = { QH_WRITE_ALL, { s.x + kStripBtnX + kQcBtnW, y, kQcBtnW, kToolH } };
    }
    return n;
}
CuRect stripSlotAt(const CuRect& s, int i, float slotsX)
{
    float pitch = std::max(0.f, s.w - slotsX - kStripRightMargin + kStripCellGap) / (float)CU_QC_SLOTS;
    return { s.x + slotsX + i * pitch, s.y + kStripCellTop, pitch - kStripCellGap, std::min(kStripCellH, s.h - kStripCellTop - 2) };
}
CuRect stripSlot(const CuRect& s, int i) { return stripSlotAt(s, i, kStripSlotsX); }

// ---- Quick Controls: drawing ---------------------------------------------------------------
// A cell of a button group: on the zone colour like the embedded card's top-bar buttons (VSTFxHeader), on the strip ground, or
// (card) as a button on the card, which is what the card's tool row is made of.
void drawToolCell(View& v, CuRect box, bool first, bool last, bool on, bool hot, bool disabled, const char* icon, float em, bool strip = false, bool card = false,
                  CuColor onFillColor = 0)
{
    CuCanvas c = v.canvas;
    CuColor barBg = col(CU_COL_BACKGROUND);
    // Cubase's drawer buttons sit darker than the top bar's: 61,62,63 on the strip ground (measured on its plug-in window)
    CuColor offFill = strip ? cuOverlay(col(CU_COL_PANEL_BORDER), fg(), .16f) : card ? buttonFill() : buttonZone();
    CuColor offEdge = card ? buttonBorder() : divider(), offGlyph = card ? glyph() : cuOverlay(offFill, fg(), .80f);
    CuColor onFill = cuOverlay(barBg, fg(), .80f), onGlyph = cuOverlay(onFill, bgInk(), .80f);
    if (onFillColor) { onFill = onFillColor; onGlyph = cuOverlay(onFill, CU_BLACK, .80f); }   // a coloured switch (R, W), as on the top bar
    CuColor fill = on ? onFill : offFill;
    if (hot && !disabled) fill = cuOverlay(fill, on ? CU_WHITE : fg(), on ? .08f : .05f);
    CuColor ink = on ? onGlyph : disabled ? col(CU_COL_TEXT_DISABLED) : offGlyph;
    drawTopBarCell(c, box, first, last, fill, offEdge, !on);
    H->drawIcon(c, { box.x, box.y - 0.5f, box.w, box.h }, H->iconGlyph(icon), ink, em);
}

// One half of the [QC | List] switch: the shown view is the selection colour.
void drawSegCell(View& v, CuRect box, bool first, bool last, bool sel, bool hot, bool disabled, const char* label)
{
    CuCanvas c = v.canvas;
    CuColor fill = sel ? selection() : buttonFill();      // a button on the card, like the header buttons
    CuColor edge = sel ? selectionBorder() : buttonBorder();
    if (hot && !sel && !disabled) fill = cuOverlay(fill, fg(), .05f);
    CuColor ink = sel ? cuOverlay(fill, fg(), .95f) : disabled ? col(CU_COL_TEXT_DISABLED) : cuOverlay(fill, fg(), .80f);
    drawTopBarCell(c, box, first, last, fill, edge, true);
    H->drawText(c, box, label, CU_FONT_LABEL, ink, CU_ALIGN_CENTER);
}

std::string fitText(CuCanvas c, const std::string& s, CuFontRole f, float avail)
{
    if (s.empty() || avail <= 0.f) return {};
    if (H->measureText(c, s.c_str(), f) <= avail) return s;
    std::string t = s;
    while (!t.empty()) {
        size_t cut = t.size() - 1;
        while (cut > 0 && ((unsigned char)t[cut] & 0xC0) == 0x80) --cut;
        t.erase(cut);
        std::string u = t + "\xE2\x80\xA6";   // ellipsis
        if (H->measureText(c, u.c_str(), f) <= avail) return u;
    }
    return {};
}

// 5 x 3 solid triangle (the value box's up / down arrows).
void drawTri(CuCanvas c, CuPoint ctr, bool up, CuColor ink)
{
    for (int r = 0; r < 3; ++r) {
        float w = 5.f * (up ? (r + 1) : (3 - r)) / 3.f;
        H->drawFillRect(c, { ctr.x - w * .5f, ctr.y - 1.5f + r, w, 1.f }, ink, 0);
    }
}

// strip = the knob of Cubase's own QC strip (measured on its plug-in window: plate 23,24,25, track 61, value arc 118 grey, face
// 66); the card's knobs keep the rack's accent arc.
void drawQcKnob(CuCanvas c, CuPoint ctr, float R, double v, bool enabled, bool assigned, bool strip = false)
{
    const float start = -135.f, sweep = 270.f;
    float aw = R >= 20 ? 3.5f : 3.f;
    float ring = R - aw * .5f, face = std::max(2.f, R - aw - 1.5f);
    if (strip) {
        H->drawCircle(c, ctr, R, col(CU_COL_KNOB_PLATE), 1, 0);
        ring = R - aw * .5f - 2.f;
        face = std::max(2.f, R - aw - 4.f);
    }
    CuColor arc = strip ? cuOverlay(col(CU_COL_PANEL), fg(), .48f) : col(CU_COL_KNOB_VALUE);
    H->drawArc(c, ctr, ring, start, sweep, col(CU_COL_KNOB_TRACK), aw);
    if (assigned && v > 0.001)
        H->drawArc(c, ctr, ring, start, (float)(sweep * v), enabled ? arc : col(CU_COL_TEXT_DISABLED), aw);
    H->drawCircle(c, ctr, face, strip ? cuOverlay(col(CU_COL_PANEL), fg(), assigned ? .21f : .12f)
                                      : cuOverlay(col(CU_COL_BACKGROUND), fg(), assigned ? .15f : .08f), 1, 0);
    if (!assigned) return;
    float a = (float)((start + sweep * v - 90.0) * 3.14159265 / 180.0);
    CuPoint p0{ ctr.x + face * .2f * std::cos(a), ctr.y + face * .2f * std::sin(a) };
    CuPoint p1{ ctr.x + face * .9f * std::cos(a), ctr.y + face * .9f * std::sin(a) };
    CuColor ink = enabled ? col(CU_COL_TEXT) : col(CU_COL_TEXT_DISABLED);
    H->drawLine(c, p0, p1, ink, 2);
    H->drawCircle(c, p0, 1, ink, 1, 0);
    H->drawCircle(c, p1, 1, ink, 1, 0);
}

void drawQcToggle(CuCanvas c, CuRect r, bool on, bool enabled)
{
    // off: Cubase's strip draws the On/Off plate at 61,62,63 with the glyph at 216 (measured on its plug-in window, value "Active")
    CuColor fill = on ? cuOverlay(col(CU_COL_BACKGROUND), fg(), .80f) : cuOverlay(col(CU_COL_PANEL), fg(), .16f);
    CuColor ink = on ? cuOverlay(fill, bgInk(), .80f) : enabled ? col(CU_COL_TEXT) : col(CU_COL_TEXT_DISABLED);
    float s = std::min(r.w, r.h);
    CuRect b{ r.x + (r.w - s) * .5f, r.y + (r.h - s) * .5f, s, s };
    H->drawFillRect(c, b, fill, 4);
    H->drawStrokeRect(c, b, buttonBorder(), 4, 1);
    H->drawIcon(c, b, H->iconGlyph("onOffIcon"), ink, std::max(10.f, s * .5f));
}

// A discrete parameter (QDestVaStyle 3): Cubase draws a dark square with a white down arrow; a click opens the list of steps.
void drawQcDiscrete(CuCanvas c, CuRect r, bool enabled, bool hot)
{
    float s = std::min(r.w, r.h);
    CuRect b{ r.x + (r.w - s) * .5f, r.y + (r.h - s) * .5f, s, s };
    CuColor fill = hot ? cuOverlay(fieldDeep(), fg(), .06f) : fieldDeep();
    H->drawFillRect(c, b, fill, 4);
    H->drawStrokeRect(c, b, buttonBorder(), 4, 1);
    CuColor ink = enabled ? col(CU_COL_TEXT) : col(CU_COL_TEXT_DISABLED);
    float t = std::max(8.f, s * .38f);
    CuPoint ctr{ b.x + b.w * .5f, b.y + b.h * .5f };
    float hgt = t * .62f;                       // a down-pointing triangle, built from half-DIP slices (no polygon call)
    int rows = std::max(8, (int)(hgt * 2.f));
    for (int k = 0; k < rows; ++k) {
        float w = t * (float)(rows - k) / (float)rows;
        H->drawFillRect(c, { ctr.x - w * .5f, ctr.y - hgt * .5f + k * hgt / rows, w, hgt / rows + .35f }, ink, 0);
    }
}

void paintQcSlot(View& v, Card& card, int i, const QcSlotRects& r, bool strip)
{
    CuCanvas c = v.canvas;
    const CuQcSlot& s = card.qc[i];
    auto uit = M.qcUi.find(card.insert);
    bool sel = uit != M.qcUi.end() && uit->second.sel == i;
    bool learning = uit != M.qcUi.end() && uit->second.learning;
    bool hereHot = v.hoverQcIns == card.insert && v.hoverQc.strip == strip && v.hoverQc.slot == i;
    int hp = hereHot ? v.hoverQc.part : QH_NONE;
    Param* p = (s.assigned && s.paramKnown) ? findParam(card.insert, s.paramId) : nullptr;
    double val = p ? p->value : 0.0;
    bool editable = p && !p->readOnly && card.active;

    if (!strip) H->drawFillRect(c, r.cell, col(CU_COL_BACKGROUND), 3);   // a rounded cell on the card: the zone colour, like Modulators' cells
    else H->drawFillRect(c, r.cell, cuOverlay(col(CU_COL_PANEL_BORDER), col(CU_COL_BACKGROUND), .6f), 3);   // Cubase's slot cell on the strip: 33,34,35
    if (sel) H->drawStrokeRect(c, r.cell, learning ? col(CU_COL_ACCENT) : selectionBorder(), 3, 1);

    // an empty slot of the card is one big plus in its cell (Cubase's plusIcon, as on the empty slot column); a click on it opens
    // the same parameter dropdown as the name box
    if (!strip && !s.assigned) {
        if (hp == QH_NAME) H->drawFillRect(c, r.cell, cuOverlay(col(CU_COL_BACKGROUND), fg(), .05f), 3);
        CuColor plusCol = cuOverlay(col(CU_COL_BACKGROUND), fg(), .80f);
        H->drawIcon(c, { r.cell.x, r.cell.y + 1.f, r.cell.w, r.cell.h }, H->iconGlyph("plusIcon"), plusCol, 20);
        return;
    }

    // control: knob, or the toggle button of an on/off parameter
    CuPoint ctr{ r.ctl.x + r.ctl.w * .5f, r.ctl.y + r.ctl.h * .5f };
    if (s.assigned && s.style == 1) drawQcToggle(c, r.ctl, val > .5, editable);
    else if (s.assigned && s.style == 3 && p && p->info.stepCount > 0) drawQcDiscrete(c, r.ctl, editable, hp == QH_KNOB);
    else drawQcKnob(c, ctr, r.ctl.w * .5f, val, editable, s.assigned != 0 && p != nullptr, strip);

    // box: name line (with the dropdown caret) over value line (with the up / down arrows)
    CuColor deep = fieldDeep();
    H->drawFillRect(c, r.box, deep, 3);
    H->drawStrokeRect(c, r.box, buttonBorder(), 3, 1);
    if (hp == QH_NAME) H->drawFillRect(c, { r.name.x + 1, r.name.y + 1, r.name.w - 2, r.name.h - 1 }, cuOverlay(deep, fg(), .06f), 2);
    H->drawLine(c, { r.box.x + 1, r.name.y + r.name.h }, { r.box.x + r.box.w - 1, r.name.y + r.name.h }, col(CU_COL_FIELD), 1);
    CuColor ink = s.assigned ? col(CU_COL_TEXT) : col(CU_COL_TEXT_DISABLED);
    CuColor dim = cuOverlay(deep, fg(), .55f);
    std::string nm = s.assigned ? fitText(c, s.name, CU_FONT_SMALL, std::max(0.f, r.name.w - 20.f)) : std::string("-");
    H->drawText(c, { r.name.x + 3, r.name.y, std::max(0.f, r.name.w - 3 - 11), r.name.h }, nm.c_str(), CU_FONT_SMALL, ink, CU_ALIGN_CENTER);
    H->drawIcon(c, { r.name.x + r.name.w - 13, r.name.y, 10, r.name.h }, H->iconGlyph("popupArrowIcon"), dim, 8);
    if (s.assigned) {
        std::string vl = fitText(c, s.value, CU_FONT_SMALL, std::max(0.f, r.value.w - 20.f));
        H->drawText(c, { r.value.x + 3, r.value.y, std::max(0.f, r.value.w - 3 - 11), r.value.h }, vl.c_str(), CU_FONT_SMALL,
                    cuOverlay(deep, fg(), .78f), CU_ALIGN_CENTER);
        if (editable) {
            CuPoint ac{ r.value.x + r.value.w - 7.f, r.value.y + r.value.h * .5f };
            drawTri(c, { ac.x, ac.y - 3.f }, true, dim);
            drawTri(c, { ac.x, ac.y + 3.f }, false, dim);
        }
    }
}

void paintQcCard(View& v, Card& card, const CuRect& r)
{
    for (int i = 0; i < CU_QC_SLOTS; ++i) {
        CuRect cell = qcCardSlot(r, i);
        if (cell.w <= 0 || cell.h <= 0) continue;
        paintQcSlot(v, card, i, qcSlotRects(cell, false), false);
    }
}

// The tool row: Learn / Get defaults / Remove all on the left in QC mode (the search field in list mode), and the
// [QC | List] switch at the right end in both.
void paintToolRow(View& v, Card& card, const CuRect& r, bool qcMode, bool hov)
{
    bool hotBtn = hov && v.hoverBtn == BTN_QC;
    auto hotQ = [&](int part) { return v.hoverQcIns == card.insert && !v.hoverQc.strip && v.hoverQc.part == part; };
    if (qcApi()) {
        bool q = hov && v.hoverBtn == BTN_VIEW_QC, l = hov && v.hoverBtn == BTN_VIEW_LIST;
        drawSegCell(v, segQcRect(r), true, false, qcMode, q, !card.qcOk, "QC");
        drawSegCell(v, segListRect(r), false, true, !qcMode, l, false, T("List", "列表"));
    }
    if (!qcMode) return;
    bool learning = isLearning(card.insert);
    bool defaults = (card.qcFlags & CU_QC_FLAG_HAS_DEFAULTS) != 0;
    drawToolCell(v, qcToolBtn(r, 0), true, false, learning, hotBtn && hotQ(QH_LEARN), false, "learnIcon", 15, false, true);
    drawToolCell(v, qcToolBtn(r, 1), false, false, false, hotBtn && hotQ(QH_DEFAULTS), !defaults, "refreshIcon", 15, false, true);
    drawToolCell(v, qcToolBtn(r, 2), false, true, false, hotBtn && hotQ(QH_REMOVE), false, "trashcanIcon", 15, false, true);
}

// The QC strip of an embedded card: Cubase's own plug-in window has it between its top bar and the plug-in GUI.
void paintQcStrip(View& v, Card& card, const CuRect& s)
{
    CuCanvas c = v.canvas;
    H->drawFillRect(c, s, col(CU_COL_PANEL_BORDER), 0);   // Cubase's strip ground: 25,26,27
    bool learning = isLearning(card.insert);
    bool defaults = (card.qcFlags & CU_QC_FLAG_HAS_DEFAULTS) != 0;
    auto hot = [&](int part) {
        return v.hoverQcIns == card.insert && v.hoverQc.strip && v.hoverQc.part == part;
    };
    drawToolCell(v, stripBtn(s, 0), true, true, learning, hot(QH_LEARN), false, "learnIcon", 13, true);
    drawToolCell(v, stripBtn(s, 1), true, true, false, hot(QH_DEFAULTS), !defaults, "refreshIcon", 13, true);
    drawToolCell(v, stripBtn(s, 2), true, true, false, hot(QH_REMOVE), false, "trashcanIcon", 13, true);
    for (int i = 0; i < CU_QC_SLOTS; ++i) {
        CuRect cell = stripSlot(s, i);
        if (cell.w <= 0) continue;
        paintQcSlot(v, card, i, qcSlotRects(cell, true), true);
    }
}

// ---- track Quick Controls: the drawer under a row ---------------------------------------------------------------------------
// A drawer slot: the cell of Cubase's strip with a line on top for what the slot drives, then the knob and the name / value box.
struct TqcCell { CuRect cell, cap; QcSlotRects r; };
TqcCell tqcCell(const CuRect& s, int i)
{
    CuRect c = stripSlotAt(s, i, tqcSlotsX());
    c.h = std::max(0.f, std::min(kStripCellH + kTqcCapH, s.h - kStripCellTop - 2));
    TqcCell t;
    t.cell = c;
    t.cap = { c.x + 3, c.y + 2, std::max(0.f, c.w - 6), kTqcCapH };
    t.r = qcSlotRects({ c.x, c.y + kTqcCapH, c.w, std::max(0.f, c.h - kTqcCapH) }, true);
    t.r.cell = c;
    return t;
}

// The parameter's own name: Cubase names an instrument's parameter "<plug-in> - <parameter>"; the plug-in is on the line above.
std::string tqcParamName(const CuTrackQcSlot& s)
{
    std::string n = s.name, pre = std::string(s.target) + " - ";
    if (s.target[0] && n.size() > pre.size() && n.compare(0, pre.size(), pre) == 0) n.erase(0, pre.size());
    return n;
}
// A slot drawn like a slot of Cubase's QC strip (the embed's strip): the knob (or the on / off button) over the name / value box; an
// empty slot is Cubase's plus. The slot Cubase learns into has the accent edge, the selected one (where Learn starts) the selection's.
void paintTqcSlot(View& v, const Row& row, int ri, int i, const TqcCell& tc)
{
    CuCanvas c = v.canvas;
    const QcSlotRects& r = tc.r;
    const CuTrackQcSlot& s = row.qc[i];
    int hp = (v.hoverTqcRow == ri && v.hoverTqc.slot == i) ? v.hoverTqc.part : QH_NONE;
    CuColor ground = cuOverlay(col(CU_COL_PANEL_BORDER), col(CU_COL_BACKGROUND), .6f);   // Cubase's slot cell on the strip
    H->drawFillRect(c, r.cell, ground, 3);
    if (!s.assigned && hp != QH_NONE) H->drawFillRect(c, r.cell, cuOverlay(ground, fg(), .05f), 3);
    if (s.learning) H->drawStrokeRect(c, r.cell, col(CU_COL_ACCENT), 3, 1);
    else if (i == row.qcSel) H->drawStrokeRect(c, r.cell, selectionBorder(), 3, 1);
    if (!s.assigned) {                     // a click on it starts Cubase's learn into it
        H->drawIcon(c, { r.cell.x, r.cell.y + 1.f, r.cell.w, r.cell.h }, H->iconGlyph("plusIcon"), cuOverlay(ground, fg(), .80f), 20);
        return;
    }
    std::string tg = fitText(c, s.target, CU_FONT_SMALL, tc.cap.w);
    H->drawText(c, tc.cap, tg.c_str(), CU_FONT_SMALL, col(CU_COL_TEXT_DIM), CU_ALIGN_CENTER);
    CuPoint ctr{ r.ctl.x + r.ctl.w * .5f, r.ctl.y + r.ctl.h * .5f };
    if (s.style == 1) drawQcToggle(c, r.ctl, s.normalized > .5, true);
    else drawQcKnob(c, ctr, r.ctl.w * .5f, s.normalized, true, true, true);

    // box: name line (its menu: Learn, Clear) over value line (drag or Ctrl + wheel)
    CuColor deep = fieldDeep();
    H->drawFillRect(c, r.box, deep, 3);
    H->drawStrokeRect(c, r.box, buttonBorder(), 3, 1);
    if (hp == QH_NAME) H->drawFillRect(c, { r.name.x + 1, r.name.y + 1, r.name.w - 2, r.name.h - 1 }, cuOverlay(deep, fg(), .06f), 2);
    H->drawLine(c, { r.box.x + 1, r.name.y + r.name.h }, { r.box.x + r.box.w - 1, r.name.y + r.name.h }, col(CU_COL_FIELD), 1);
    CuColor dim = cuOverlay(deep, fg(), .55f);
    std::string nm = fitText(c, tqcParamName(s), CU_FONT_SMALL, std::max(0.f, r.name.w - 20.f));
    H->drawText(c, { r.name.x + 3, r.name.y, std::max(0.f, r.name.w - 3 - 11), r.name.h }, nm.c_str(), CU_FONT_SMALL, col(CU_COL_TEXT), CU_ALIGN_CENTER);
    H->drawIcon(c, { r.name.x + r.name.w - 13, r.name.y, 10, r.name.h }, H->iconGlyph("popupArrowIcon"), dim, 8);
    std::string vl = fitText(c, s.value, CU_FONT_SMALL, std::max(0.f, r.value.w - 20.f));
    H->drawText(c, { r.value.x + 3, r.value.y, std::max(0.f, r.value.w - 3 - 11), r.value.h }, vl.c_str(), CU_FONT_SMALL,
                cuOverlay(deep, fg(), .78f), CU_ALIGN_CENTER);
    CuPoint ac{ r.value.x + r.value.w - 7.f, r.value.y + r.value.h * .5f };
    drawTri(c, { ac.x, ac.y - 3.f }, true, dim);
    drawTri(c, { ac.x, ac.y + 3.f }, false, dim);
}

// The drawer: the strip ground, the Inspector header's buttons (tqcButtons) where the plug-in strip has its own, the 8 slots.
void paintTqcDrawer(View& v, int ri, const CuRect& s)
{
    CuCanvas c = v.canvas;
    const Row& row = M.rows[ri];
    H->drawFillRect(c, s, col(CU_COL_PANEL_BORDER), 3);
    bool learning = (row.qcFlags & CU_TRACK_QC_FLAG_LEARNING) != 0;
    auto hot = [&](int part) { return v.hoverTqcRow == ri && v.hoverTqc.part == part; };
    TqcBtn btns[6];
    int nb = tqcButtons(row, s, btns);
    for (int k = 0; k < nb; ++k) {
        const CuRect& b = btns[k].r;
        switch (btns[k].part) {
        case QH_ACTIVE:   drawToolCell(v, b, true, true, row.qcActive != 0, hot(QH_ACTIVE), !row.qcActOk, "onOffIcon", 13, true); break;
        case QH_LEARN:    drawToolCell(v, b, true, true, learning, hot(QH_LEARN), !row.qcOk || !tqcLearnApi(), "learnIcon", 13, true); break;
        case QH_DEFAULTS: drawToolCell(v, b, true, true, false, hot(QH_DEFAULTS), !row.qcOk, "refreshIcon", 13, true); break;
        case QH_REMOVE:   drawToolCell(v, b, true, true, false, hot(QH_REMOVE), !row.qcOk, "trashcanIcon", 13, true); break;
        case QH_READ_ALL:   // the joined pair: R is the left cell, W the right one, a fence between (lit or not as on the top bar)
            drawToolCell(v, b, true, false, row.qcReadAll != 0, hot(QH_READ_ALL), !row.qcHdrOk, "readIcon", 12, true, false,
                         H->skinColor("sequencer.read", 0xFF33B333u));
            break;
        case QH_WRITE_ALL:
            drawToolCell(v, b, false, true, row.qcWriteAll != 0, hot(QH_WRITE_ALL), !row.qcHdrOk, "writeIcon", 12, true, false,
                         H->skinColor("sequencer.write", 0xFFD94E36u));
            H->drawLine(c, { b.x, b.y + 0.5f }, { b.x, b.y + b.h - 0.5f },
                        (row.qcReadAll || row.qcWriteAll) ? withAlpha(col(CU_COL_BACKGROUND), .35f) : divider(), 1.f);
            break;
        }
    }
    if (!row.qcOk) {                       // a MIDI or folder track, a disabled one, none
        const char* msg = !row.track ? "" : !row.enabled ? T("Track disabled", "轨道已停用")
                                                         : T("This track has no Quick Controls.", "这条轨道没有快速控制。");
        H->drawText(c, { s.x + tqcSlotsX(), s.y, std::max(0.f, s.w - tqcSlotsX() - kStripRightMargin), s.h }, msg, CU_FONT_LABEL,
                    col(CU_COL_TEXT_DIM), CU_ALIGN_CENTER);
        return;
    }
    for (int i = 0; i < CU_QC_SLOTS; ++i) {
        TqcCell tc = tqcCell(s, i);
        if (tc.cell.w > 0) paintTqcSlot(v, row, ri, i, tc);
    }
}

void paintDropdown(View& v)
{
    const Dropdown& d = v.dd;
    int ci = cardIndex(d.ins);
    if (!d.open || ci < 0) return;
    CuCanvas c = v.canvas;
    CuRect m = d.rect;
    H->drawFillRect(c, m, col(CU_COL_FIELD), 3.f);
    H->drawStrokeRect(c, m, divider(), 3.f, 1.f);
    int n = (int)d.items.size();
    CuRect rowsR{ m.x + 1, m.y + kDdPadY, m.w - 2, m.h - 2 * kDdPadY };
    H->pushClip(c, rowsR);
    int first = std::max(0, (int)(d.scroll / kDdRowH));
    float y = rowsR.y - std::fmod(d.scroll, kDdRowH);
    for (int k = first; k < n && y < rowsR.y + rowsR.h; ++k, y += kDdRowH) {
        const DdItem& it = d.items[k];
        bool hot = d.hover == k;
        if (hot) H->drawFillRect(c, { m.x + 2, y, m.w - 4, kDdRowH }, selection(), 2.f);
        CuColor tc = hot ? cuOverlay(selection(), fg(), .80f) : it.dim ? col(CU_COL_TEXT_DIM) : col(CU_COL_TEXT);
        if (it.tick) H->drawIcon(c, { m.x + 6, y, 16, kDdRowH }, H->iconGlyph("checkmarkIcon"), tc, 12);
        H->drawText(c, { m.x + 26, y, std::max(0.f, m.w - 26 - 12), kDdRowH }, it.label.c_str(), CU_FONT_LABEL, tc, CU_ALIGN_LEFT);
    }
    H->popClip(c);
    float total = n * kDdRowH;
    if (total > rowsR.h) {
        CuRect t{ m.x + m.w - kDdBarW - 2, rowsR.y + 1, kDdBarW, rowsR.h - 2 };
        overlayScrollbar(c, t, thumbRect(t, true, rowsR.h, total, d.scroll), true, 1.f);
    }
}

// The remove-all question, with Cubase's own wording and a dim over the canvas: it is modal here as it is in Cubase.
void paintConfirm(View& v)
{
    if (!v.cf.open) return;
    CuCanvas c = v.canvas;
    H->drawFillRect(c, { 0, 0, v.w, v.h }, withAlpha(CU_BLACK, .35f), 0);
    CuRect m = v.cf.rect;
    H->drawFillRect(c, m, col(CU_COL_FIELD), 4.f);
    H->drawStrokeRect(c, m, divider(), 4.f, 1.f);
    CuColor accent = col(CU_COL_ACCENT);
    CuPoint ic{ m.x + 16 + 16, m.y + 16 + 18 };
    H->drawCircle(c, ic, 15, accent, 0, 2.f);
    H->drawText(c, { ic.x - 15, ic.y - 15, 30, 30 }, "?", CU_FONT_BANNER, accent, CU_ALIGN_CENTER);
    std::string q = trCubase("Do you really want to remove all Quick Control assignments?",
                             "你真的想删除所有快速控制任务吗？");
    CuRect tr{ m.x + 16 + 40, m.y + 14, std::max(0.f, m.w - 16 - 40 - 16), m.h - 14 - 16 - 25 - 6 };
    std::vector<std::string> lines;
    if (H->measureText(c, q.c_str(), CU_FONT_LABEL) <= tr.w) lines.push_back(q);
    else {   // two lines: break at the space nearest the middle, else in the middle of the text
        size_t mid = q.size() / 2, at = std::string::npos;
        for (size_t d = 0; d < q.size() && at == std::string::npos; ++d) {
            if (mid + d < q.size() && q[mid + d] == ' ') at = mid + d;
            else if (mid >= d && q[mid - d] == ' ') at = mid - d;
        }
        if (at == std::string::npos) { at = mid; while (at > 0 && ((unsigned char)q[at] & 0xC0) == 0x80) --at; }
        lines.push_back(q.substr(0, at));
        lines.push_back(q.substr(at + (q[at] == ' ' ? 1 : 0)));
    }
    float lh = 18.f, y0 = tr.y + (tr.h - lh * lines.size()) * .5f;
    for (size_t k = 0; k < lines.size(); ++k)
        H->drawText(c, { tr.x, y0 + k * lh, tr.w, lh }, lines[k].c_str(), CU_FONT_LABEL, col(CU_COL_TEXT), CU_ALIGN_LEFT);
    for (int k = 1; k <= 2; ++k) {
        CuRect b = confirmBtn(m, k);
        bool hot = v.cf.hover == k;
        CuColor fill = hot ? cuOverlay(buttonZone(), fg(), .08f) : buttonZone();
        H->drawFillRect(c, b, fill, 3.f);
        H->drawStrokeRect(c, b, k == 1 ? selectionBorder() : divider(), 3.f, 1.f);
        std::string lab = k == 1 ? trCubase("Yes", "是") : trCubase("No", "否");
        H->drawText(c, b, lab.c_str(), CU_FONT_LABEL, cuOverlay(fill, fg(), .85f), CU_ALIGN_CENTER);
    }
}

void paintTile(View& v, const RowEntry& re)
{
    CuCanvas c = v.canvas;
    CuRect r = entryScreenRect(v, re);
    if (r.x > v.w || r.x + r.w < 0) return;
    bool hot = v.hoverItem == re.itemIdx && v.hoverBtn == BTN_ADD;
    cardFrame(c, r);
    banner(c, tileBanner(r), tileLabel(M.items[re.itemIdx]).c_str(), col(CU_COL_TEXT));
    // Cubase AddModulatorSlotPlusTileStateView (SymbolSwitchGadget, gadget-color="none"):
    // normal = transparent over PANEL (27,28,29); hover = card + 25% fg fill (83,84,85) +
    // 1 px card + 10% fg outline (49,50,51), radius 2.5; '+' stays child-base (49,50,51) + 80% fg = (214,214,214).
    CuRect cell = tileCell(r);
    CuColor tileEdge = onCard(fg(), .10f);
    if (hot) {
        H->drawFillRect(c, cell, onCard(fg(), .25f), 2.5f);
        H->drawStrokeRect(c, cell, tileEdge, 2.5f, 1.f);
    }
    CuColor plusCol = cuOverlay(tileEdge, fg(), .80f);
    H->drawIcon(c, { cell.x, cell.y + 1.5f, cell.w, cell.h }, H->iconGlyph("plusIcon"), plusCol, 26);
}

// The slot cell of Cubase's Inspector / Channel Settings (a reference capture): fill and outline by the slot's state.
struct SlotLook { CuColor fill, edge, ink, glyph, onGlyph; };
SlotLook slotLook(const Card& card)
{
    return { !card.active ? 0xFF232425u : card.bypassed ? 0xFF40464Du : 0xFF267186u,
             !card.active ? 0xFF111212u : card.bypassed ? 0xFF3C4147u : 0xFF215C6Cu,
             (!card.active || card.bypassed) ? 0xFFB7C1CCu : 0xFFD9DFE5u,
             0xFFC8C8C8u,    // palette[5] = (200,200,200)
             0xFF505050u };  // palette[11] = (80,80,80)
}

// A selected card: its header / strip cell lit with the selection colours of the style, outlined.
void drawSelectedCell(CuCanvas c, CuRect cell)
{
    H->drawFillRect(c, cell, withAlpha(col(CU_COL_SELECTION), .55f), 2.f);
    H->drawStrokeRect(c, cell, col(CU_COL_SELECTION_BORDER), 2.f, 2.f);
}

// Cubase's section chevron (Inspector accordion header: ">" when folded, "v" when open): two strokes.
void drawChevron(CuCanvas c, CuRect box, bool right, CuColor ink)
{
    CuPoint m{ box.x + box.w * .5f, box.y + box.h * .5f };
    constexpr float along = 3.2f, deep = 1.7f, sw = 1.2f;
    CuPoint a = right ? CuPoint{ m.x - deep, m.y - along } : CuPoint{ m.x - along, m.y - deep };
    CuPoint t = right ? CuPoint{ m.x + deep, m.y } : CuPoint{ m.x, m.y + deep };
    CuPoint b = right ? CuPoint{ m.x - deep, m.y + along } : CuPoint{ m.x + along, m.y - deep };
    H->drawLine(c, a, t, ink, sw);
    H->drawLine(c, t, b, ink, sw);
    H->drawCircle(c, t, sw * .5f, ink, 1, 0);
}

// A folded card: the same slot cell as a card's header, standing on its end ([chevron / power / bypass / e / v], then "N: name" reading
// bottom to top), so the state shows in its colours like in the header; a click anywhere on it unfolds (as on a folded Inspector section).
void paintFoldedCard(View& v, const RowEntry& re)
{
    CuCanvas c = v.canvas;
    Card& card = M.cards[re.cardIdx];
    CuRect r = entryScreenRect(v, re);
    bool hov = v.hoverItem == card.item;
    auto hb = [&](int b) { return hov && v.hoverBtn == b; };
    cardFrame(c, r);

    const SlotLook sl = slotLook(card);
    CuRect cell = stripCell(r);
    CuRect inner{ cell.x + 1, cell.y + 1, std::max(0.f, cell.w - 2), std::max(0.f, cell.h - 2) };
    H->drawFillRect(c, cell, sl.edge, 2.f);
    H->drawFillRect(c, inner, sl.fill, 1.5f);
    if (isSelectedIns(card.insert)) drawSelectedCell(c, cell);

    const bool sel = canAdd();
    CuRect fld = stripFoldBtn(r), act = stripActiveBtn(r), byp = stripBypassBtn(r), nm = stripNameRect(r);
    CuRect ed = stripEditorBtn(r), sb = stripSelectBtn(r);
    CuRect hovRect{};
    if (hb(BTN_UNFOLD)) hovRect = fld;
    else if (hb(BTN_ACTIVE)) hovRect = act;
    else if (hb(BTN_BYPASS)) hovRect = byp;
    else if (hb(BTN_EDITOR)) hovRect = ed;
    else if (sel && hb(BTN_SELECT)) hovRect = sb;
    else if (hb(BTN_STRIP_NAME)) hovRect = { cell.x, stripTopEnd(r), cell.w, std::max(0.f, stripBottomStart(r) - stripTopEnd(r)) };
    if (hovRect.w > 0) {
        H->pushClip(c, hovRect);
        H->drawFillRect(c, cell, withAlpha(kSlotHover, .40f), 2.f);
        H->popClip(c);
        H->drawStrokeRect(c, cell, withAlpha(sl.glyph, .25f), 2.f, 1.f);
    }

    drawChevron(c, fld, true, sl.glyph);
    if (act.w > 0) H->drawIcon(c, act, H->iconGlyph("onOffIcon"), sl.glyph, 18);
    if (byp.w > 0) {
        if (card.bypassed) {
            float sz = std::max(0.f, std::min(byp.w, byp.h) - 2.f);
            H->drawFillRect(c, { byp.x + (byp.w - sz) * .5f, byp.y + (byp.h - sz) * .5f, sz, sz }, sl.glyph, std::max(2.f, std::floor(sz / 5.f)));
            H->drawIcon(c, byp, H->iconGlyph("bypassIcon"), sl.onGlyph, 18);
        } else {
            H->drawIcon(c, byp, H->iconGlyph("bypassIcon"), sl.glyph, 18);
        }
    }
    // "e" and the plug-in chooser: the header's glyphs, sizes and states ("e" inverted while Cubase's window or the embed is open)
    if (ed.w > 0) {
        if (card.editorShown || isEmbedded(v, card.insert)) {
            float sz = std::max(0.f, std::min(ed.w, ed.h) - 2.f);
            H->drawFillRect(c, { ed.x + (ed.w - sz) * .5f, ed.y + (ed.h - sz) * .5f, sz, sz }, sl.glyph, std::max(2.f, std::floor(sz / 5.f)));
            H->drawIcon(c, ed, H->iconGlyph("openEditorIcon"), sl.onGlyph, 16.f);
        } else {
            H->drawIcon(c, ed, H->iconGlyph("openEditorIcon"), sl.glyph, 16.f);
        }
    }
    if (sel && sb.w > 0) H->drawIcon(c, sb, H->iconGlyph("downArrowIcon"), sl.glyph, 12);
    std::string title = fitText(c, std::to_string(card.pos + 1) + ": " + card.name, CU_FONT_BANNER, nm.h);
    if (!title.empty()) H->drawTextRotated(c, nm, title.c_str(), CU_FONT_BANNER, sl.ink);
}

void paintCard(View& v, const RowEntry& re)
{
    CuCanvas c = v.canvas;
    int idx = re.cardIdx;
    Card& card = M.cards[idx];
    CuRect r = entryScreenRect(v, re);
    if (r.x > v.w || r.x + r.w < 0) return;
    if (isFolded(card)) { paintFoldedCard(v, re); return; }
    bool enabled = card.active;   // bypass keeps the name and knobs bright (Cubase: bypassed slot text 183,193,204)
    bool hov = v.hoverItem == card.item;
    auto hb = [&](int b) { return hov && v.hoverBtn == b; };

    cardFrame(c, r);

    // header: [power | bypass | N: name | e | ▼] on one slot cell matching Cubase's Inspector/Channel Settings slot
    // (a reference capture): radius 2, 1 px line, glyphs 200; toggled-on icons (bypass, open/embedded e)
    // draw a centered rounded square s=min(w,h)-2, r=floor(s/5) in 200 with 80 glyph, over any hover fill.
    const SlotLook sl = slotLook(card);
    const CuColor kSlotGlyph = sl.glyph, kSlotOnGlyph = sl.onGlyph, cellFill = sl.fill, cellEdge = sl.edge, cellInk = sl.ink;

    CuRect cell = headerCellRect(r);
    CuRect inner{ cell.x + 1, cell.y + 1, std::max(0.f, cell.w - 2), std::max(0.f, cell.h - 2) };
    H->drawFillRect(c, cell, cellEdge, 2.f);
    H->drawFillRect(c, inner, cellFill, 1.5f);
    if (isSelectedIns(card.insert)) drawSelectedCell(c, cell);

    bool sel = canAdd();
    CuRect fld = foldBtn(r), act = activeBtn(r), byp = bypassBtn(r), ed = editorBtn(r), sb = selectBtn(r);
    CuRect hovRect{};
    if (hb(BTN_FOLD)) hovRect = fld;
    else if (hb(BTN_ACTIVE)) hovRect = act;
    else if (hb(BTN_BYPASS)) hovRect = byp;
    else if (hb(BTN_EDITOR)) hovRect = ed;
    else if (sel && hb(BTN_SELECT)) hovRect = sb;
    if (hovRect.w > 0) {
        H->pushClip(c, hovRect);
        H->drawFillRect(c, cell, withAlpha(kSlotHover, .40f), 2.f);
        H->popClip(c);
        H->drawStrokeRect(c, cell, withAlpha(kSlotGlyph, .25f), 2.f, 1.f);
    }

    auto drawSlotIcon = [&](CuRect box, const char* iconName, float em, bool inverted) {
        if (inverted) {
            float s = std::max(0.f, std::min(box.w, box.h) - 2.f);
            CuRect pill{ box.x + (box.w - s) * 0.5f, box.y + (box.h - s) * 0.5f, s, s };
            float rad = std::max(2.f, std::floor(s / 5.f));
            H->drawFillRect(c, pill, kSlotGlyph, rad);
            H->drawIcon(c, box, H->iconGlyph(iconName), kSlotOnGlyph, em);
        } else {
            H->drawIcon(c, box, H->iconGlyph(iconName), kSlotGlyph, em);
        }
    };

    drawChevron(c, fld, false, kSlotGlyph);
    H->drawIcon(c, act, H->iconGlyph("onOffIcon"), kSlotGlyph, 18);
    drawSlotIcon(byp, "bypassIcon", 18.f, card.bypassed);
    std::string title = std::to_string(card.pos + 1) + ": " + card.name;
    CuRect nr = titleRect(r);
    H->drawText(c, { nr.x + 4, nr.y, std::max(0.f, nr.w - 8), nr.h }, title.c_str(), CU_FONT_BANNER, cellInk,
                CU_ALIGN_CENTER);

    // Cubase's "e" (openEditorIcon): inverted grey pill (200 fill / 80 glyph) while either Cubase's floating
    // window or our embedded GUI card is open — matches Cubase's insert slot.
    bool editorOpen = card.editorShown || isEmbedded(v, card.insert);
    drawSlotIcon(ed, "openEditorIcon", 16.f, editorOpen);
    if (sel)
        H->drawIcon(c, sb, H->iconGlyph("downArrowIcon"), kSlotGlyph, 12);

    // body: no cell of its own. The tool row sits on the card; Quick Controls: 8 rounded cells; list: the search field in the tool row,
    // the parameter list in one rounded cell (zone colour)
    bool qcMode = cardQc(card);
    paintToolRow(v, card, r, qcMode, hov);
    if (qcMode) { paintQcCard(v, card, r); return; }
    CardView& cv = cardView(v, idx);
    H->drawFillRect(c, listCell(r), col(CU_COL_BACKGROUND), 3);

    CuRect sr = searchRect(r);
    bool focused = v.focusSearch == card.insert && searchLive(v);
    CuColor deep = fieldDeep();
    CuColor deepInk = cuOverlay(deep, fg(), .80f), deepDim = cuOverlay(deep, fg(), .30f);
    H->drawFillRect(c, sr, deep, 3);
    H->drawStrokeRect(c, sr, buttonBorder(), 3, 1);
    H->drawIcon(c, { sr.x + 3, sr.y, 18, sr.h }, H->iconGlyph("searchIcon"), deepInk, 12);
    CuRect tr = searchText(r);
    bool placeholder = cv.search.empty() && !focused;
    const char* shown = placeholder ? T("Search parameters", "搜索参数") : cv.search.c_str();
    H->drawText(c, tr, shown, CU_FONT_LABEL, placeholder ? deepDim : col(CU_COL_TEXT), CU_ALIGN_LEFT);
    if (focused) {
        auto xAt = [&](size_t at) {
            std::string before = cv.search.substr(0, std::min(at, cv.search.size()));
            return std::min(tr.x + H->measureText(c, before.c_str(), CU_FONT_LABEL), tr.x + tr.w);
        };
        if (v.selAnchor != v.caret) {
            float x0 = xAt(std::min(v.caret, v.selAnchor)), x1 = xAt(std::max(v.caret, v.selAnchor));
            CuRect selR{ x0, sr.y + 2, x1 - x0, sr.h - 4 };
            H->drawFillRect(c, selR, selection(), 0);
            H->pushClip(c, selR);
            H->drawText(c, tr, shown, CU_FONT_LABEL, cuOverlay(selection(), fg(), .80f), CU_ALIGN_LEFT);
            H->popClip(c);
        }
        v.caretShown = caretVisible(v);
        if (v.caretShown) {
            float x = std::floor(xAt(v.caret)) + 0.5f;
            H->drawLine(c, { x, sr.y + 3 }, { x, sr.y + sr.h - 3 }, col(CU_COL_TEXT), 1);
        }
    }
    if (!cv.search.empty())
        H->drawIcon(c, clearBtn(r), H->iconGlyph("crossIcon"), deepInk, 10);
    else {
        std::string count = std::to_string(cv.visible.size());
        H->drawText(c, { sr.x, sr.y, sr.w - kRowRightPad, sr.h }, count.c_str(), CU_FONT_SMALL, deepDim, CU_ALIGN_RIGHT);
    }

    // parameter rows (ours): knob, name left, value right, one 25 px line
    CuRect lr = listRect(r);
    H->pushClip(c, lr);
    int first = (int)(cv.scroll / kRowH);
    float y = lr.y - std::fmod(cv.scroll, kRowH);
    for (int row = first; row < (int)cv.visible.size() && y < lr.y + lr.h; ++row, y += kRowH) {
        int pi = cv.visible[row];
        if (pi < 0 || pi >= (int)card.params.size()) continue;
        Param& p = card.params[pi];
        ensureParamVal(card, p);
        bool hot = hov && v.hoverRow == pi;
        bool dragging = paramDrag(v.drag) && v.drag.insert == card.insert && v.drag.paramId == p.info.id;
        if ((hot && !p.readOnly) || dragging)
            H->drawFillRect(c, { lr.x + 2, y + 1, lr.w - 4, kRowH - 2 }, col(CU_COL_ROW_HOVER), 3);
        drawKnob(c, { lr.x + 5 + kKnobR, y + kRowH / 2 }, p.value, enabled && !p.readOnly);
        float tx = lr.x + 5 + 2 * kKnobR + 6, right = lr.x + lr.w - kRowRightPad;
        float avail = std::max(0.f, right - tx);
        float needName = measurePadded(c, p.info.title, CU_FONT_LABEL);
        float needVal = measurePadded(c, p.display.c_str(), CU_FONT_DATA);
        float minName = std::min(needName, std::min(kMinNameW, avail * 0.4f));
        float maxVal = std::max(0.f, avail - minName - (minName > 0 ? kRowGap : 0.f));
        float vw = std::min(needVal, maxVal);
        float nw = std::max(0.f, avail - vw - (vw > 0 ? kRowGap : 0.f));
        if (vw > 0)
            H->drawText(c, { right - vw, y, vw, kRowH }, p.display.c_str(), CU_FONT_DATA, col(CU_COL_TEXT_DIM), CU_ALIGN_RIGHT);
        if (nw > 0)
            H->drawText(c, { tx, y, nw, kRowH }, p.info.title, CU_FONT_LABEL,
                        p.readOnly ? col(CU_COL_TEXT_DIM) : col(CU_COL_TEXT), CU_ALIGN_LEFT);
    }
    if (card.params.empty()) {
        const char* emptyMsg = card.extra.empty()
            ? T("No VST3 parameters - use the editor", "无 VST3 参数，请使用插件界面")
            : T("No editable parameters", "没有可编辑的参数");
        H->drawText(c, { lr.x + 10, lr.y, lr.w - 20, kRowH }, emptyMsg,
                    CU_FONT_SMALL, col(CU_COL_TEXT_DISABLED), CU_ALIGN_LEFT);
    } else if (cv.visible.empty()) {
        H->drawText(c, { lr.x + 10, lr.y, lr.w - 20, kRowH }, T("No matching parameters", "没有匹配的参数"),
                    CU_FONT_SMALL, col(CU_COL_TEXT_DISABLED), CU_ALIGN_LEFT);
    }
    H->popClip(c);

    float total = cv.visible.size() * kRowH;
    if (total > lr.h && lr.h > 0) {
        CuRect t = listBar(lr);
        bool held = hb(BTN_VSCROLL) || (v.drag.on && v.drag.vscroll && v.drag.insert == card.insert);
        overlayScrollbar(c, t, thumbRect(t, true, lr.h, total, cv.scroll), true, scrollOpacity(cv.barUsed, held));
    }
}

void paintEmbedCard(View& v, const RowEntry& re)
{
    CuCanvas c = v.canvas;
    CuRect r = entryScreenRect(v, re);
    if (r.x > v.w || r.x + r.w < 0) return;
    auto eit = v.embeds.find(re.insert);
    if (eit == v.embeds.end()) return;
    const EmbedCard& ec = eit->second;
    Card& card = M.cards[re.cardIdx];

    cardFrame(c, r);
    // The plug-in's own frame: a 1 px outline in the card's padding, just outside what the card holds (top bar, QC strip, the GUI and its
    // scrollbar), so the GUI reads as a rectangle of its own whatever its colours; it touches no pixel of the plug-in.
    CuRect well{ r.x + kPad - 1, r.y + kPad - 1, r.w - 2 * kPad + 2, r.h - 2 * kPad + 2 };
    H->drawFillRect(c, well, popupBorder(), 3);
    H->drawFillRect(c, { well.x + 1, well.y + 1, well.w - 2, well.h - 2 }, col(CU_COL_PANEL), 2);

    // Top bar modelled directly on Cubase's plug-in window top bar (VSTFxHeader in common.xml,
    // pixel-verified against a reference capture and live Cubase state captures):
    // 28 DIP high, CU_COL_BACKGROUND (38,40,41), 18 DIP controls with 5 DIP top/bottom padding and 4 DIP side padding.
    EmbedTopBarLayout tb = embedTopBarLayout(r, ec);
    CuColor barBg = col(CU_COL_BACKGROUND);
    H->drawFillRect(c, tb.bar, barBg, 2.f);
    H->drawFillRect(c, { tb.bar.x, tb.bar.y + tb.bar.h - 4.f, tb.bar.w, 4.f }, barBg, 0);

    CuColor offFill = buttonZone();                                 // (70,72,73)
    CuColor offEdge = divider();                                    // (92,93,94)
    CuColor offGlyph = cuOverlay(offFill, fg(), .80f);              // (218,218,219)
    CuColor sunkenFill = col(CU_COL_FIELD);                         // (29,30,31)
    CuColor sunkenInk = col(CU_COL_TEXT);                           // (210,210,210)
    // Uncolored onoff-switch ON (measured 212,212,212 fill / 42,42,42 glyph): surface + 80 % fg.
    CuColor pwrOnFill = cuOverlay(barBg, fg(), .80f);               // (212,212,212)
    CuColor pwrOnGlyph = cuOverlay(pwrOnFill, bgInk(), .80f);       // (42,42,42)
    // Colored VSTFxHeader switch ON (measured directly on live Cubase 16 Delay BRIGADE):
    // Bypass dims sequencer.bypass ~23.2 % toward black (186,173,111 / glyph 37,35,22),
    // while R (51,179,51), W (217,78,54), and B/Side-Chain/W-writing (240,150,60) use unshaded
    // skin sequencer.* colours with an 80 % black glyph.
    auto colorOnGlyph = [](CuColor fill) { return cuOverlay(fill, CU_BLACK, .80f); };
    CuColor bypOnFill   = cuOverlay(col(CU_COL_BYPASS), CU_BLACK, .232f);
    CuColor readOnFill  = H->skinColor("sequencer.read", 0xFF33B333u);
    CuColor writeOnFill = H->skinColor("sequencer.write", 0xFFD94E36u);
    CuColor warnOnFill  = col(CU_COL_WARNING);

    bool hov = (v.hoverEmbed == re.insert);
    auto lift = [&](CuColor f, bool isOn) {
        return cuOverlay(f, isOn ? CU_WHITE : fg(), isOn ? .08f : .05f);
    };
    auto isHot = [&](int ebtn) { return hov && v.hoverEmbedBtn == ebtn; };
    auto drawFence = [&](float fx, float y, float h, bool anyLit) {
        CuColor fc = anyLit ? withAlpha(barBg, .35f) : offEdge;
        H->drawLine(c, { fx, y + 0.5f }, { fx, y + h - 0.5f }, fc, 1.f);
    };
    auto drawSwitch = [&](CuRect box, bool first, bool last, bool on, CuColor onFill, CuColor onGlyph,
                          int ebtn, const char* iconName, float em, CuColor offIconOverride = 0) {
        CuColor fill = on ? onFill : offFill;
        if (isHot(ebtn)) fill = lift(fill, on);
        CuColor ink = on ? onGlyph : (offIconOverride ? offIconOverride : offGlyph);
        drawTopBarCell(c, box, first, last, fill, offEdge, /*stroke=*/!on);
        H->drawIcon(c, { box.x, box.y - 0.5f, box.w, box.h }, H->iconGlyph(iconName), ink, em);
    };
    auto drawSunkenMenu = [&](CuRect box, bool first, bool last, int ebtn, float arrowShiftX) {
        CuColor fill = isHot(ebtn) ? lift(sunkenFill, false) : sunkenFill;
        drawTopBarCell(c, box, first, last, fill, offEdge, /*stroke=*/true);
        H->drawIcon(c, { box.x + arrowShiftX, box.y, box.w, box.h }, H->iconGlyph("popupArrowIcon"), sunkenInk, 10.5f);
    };

    // G0: [Power | Bypass] joined 2-cell group (25x18 + 25x18)
    drawSwitch(tb.power, true, false, card.active, pwrOnFill, pwrOnGlyph, EBTN_ACTIVE, "onOffIcon", 12.f);
    drawSwitch(tb.bypass, false, true, card.bypassed, bypOnFill, colorOnGlyph(bypOnFill), EBTN_BYPASS, "bypassIcon", 12.f);
    drawFence(tb.bypass.x, tb.power.y, tb.power.h, card.active || card.bypassed);

    // G1: [R | W] automation switches (25x18 + 25x18)
    if (tb.read.w > 0.f) {
        bool rOn = ec.tb.readEnabled != 0;
        bool wOn = ec.tb.writeEnabled != 0 || ec.tb.writeActive != 0;
        CuColor wf = ec.tb.writeActive ? warnOnFill : writeOnFill;
        drawSwitch(tb.read, true, false, rOn, readOnFill, colorOnGlyph(readOnFill), EBTN_READ, "readIcon", 12.f);
        drawSwitch(tb.write, false, true, wOn, wf, colorOnGlyph(wf), EBTN_WRITE, "writeIcon", 12.f);
        drawFence(tb.write.x, tb.read.y, tb.read.h, rOn || wOn);
    }

    // G2: [a/b | <-] A/B snapshot toggle + Copy A<->B (25x18 + 25x18)
    if (tb.ab.w > 0.f) {
        bool isB = ec.tb.abIsB != 0;
        drawSwitch(tb.ab, true, false, isB, warnOnFill, colorOnGlyph(warnOnFill), EBTN_AB,
                   isB ? "versionBIcon" : "versionAIcon", 12.f);
        drawSwitch(tb.abCopy, false, true, false, offFill, offGlyph, EBTN_AB_COPY, "moveLeftIcon", 12.f);
        drawFence(tb.abCopy.x, tb.ab.y, tb.ab.h, isB);
    }

    // G2b: [Side-Chain | ▾] conditional when hasSidechain (25x18 + 18x18 sunken)
    if (tb.scActive.w > 0.f) {
        bool scOn = ec.tb.sidechainActive != 0;
        drawSwitch(tb.scActive, true, false, scOn, warnOnFill, colorOnGlyph(warnOnFill),
                   EBTN_SC_ACTIVE, "sideChainIcon", 12.f);
        drawSunkenMenu(tb.scSetup, false, true, EBTN_SC_SETUP, 0.f);
        drawFence(tb.scSetup.x, tb.scActive.y, tb.scActive.h, scOn);
    }

    // G3: MIDI Event Received Indicator LED
    if (tb.midiLed.w > 0.f) {
        CuPoint ctr{ tb.midiLed.x + tb.midiLed.w * 0.5f, tb.midiLed.y + tb.midiLed.h * 0.5f };
        bool lit = ec.tb.midiSignal != 0;
        H->drawCircle(c, ctr, 6.2f, cuOverlay(barBg, CU_BLACK, .55f), 1, 0);
        H->drawCircle(c, ctr, 5.0f, lit ? 0xFFFE6200u : 0xFF41556Bu, 1, 0);
        H->drawCircle(c, { ctr.x - 1.2f, ctr.y - 1.2f }, 2.3f,
                      lit ? 0xFFFFBB92u : withAlpha(0xFF758494u, .80f), 1, 0);
    }

    // G4: [Preset field | ↑ | ↓ | ▾] joined 4-cell group (NO divider between ↑ and ↓, matching common.xml)
    if (tb.presetField.w > 0.f) {
        CuColor pf = isHot(EBTN_PRESET_FIELD) ? lift(sunkenFill, false) : sunkenFill;
        drawTopBarCell(c, tb.presetField, true, false, pf, offEdge, /*stroke=*/true);
        if (!ec.presetName.empty()) {
            H->drawText(c, { tb.presetField.x + 4.f, tb.presetField.y,
                             std::max(0.f, tb.presetField.w - 8.f), tb.presetField.h },
                        ec.presetName.c_str(), CU_FONT_LABEL, sunkenInk, CU_ALIGN_LEFT);
        }
        drawSwitch(tb.presetPrev, false, false, false, offFill, offGlyph, EBTN_PRESET_PREV, "moveUpIcon", 12.f);
        drawSwitch(tb.presetNext, false, false, false, offFill, offGlyph, EBTN_PRESET_NEXT, "moveDownIcon", 12.f);
        drawSunkenMenu(tb.presetMenu, false, true, EBTN_PRESET_MENU, 0.f);
        drawFence(tb.presetPrev.x, tb.presetField.y, tb.presetField.h, false);
        drawFence(tb.presetMenu.x, tb.presetField.y, tb.presetField.h, false);
    }

    // G5 (right): Functions dropdown [▾] (25x18 sunken, arrow right-of-center per a reference capture)
    if (tb.functions.w > 0.f) {
        drawSunkenMenu(tb.functions, true, true, EBTN_FUNCTIONS, 3.3f);
    }

    // G6 (right): Modulation Connections toggle (25x18, glyph turns sequencer.active when connections exist)
    if (tb.modulations.w > 0.f) {
        bool mOpen = modDrawerApi() ? ec.modDrawer : ec.tb.modulationsOpen != 0;
        CuColor connGlyph = ec.tb.hasModulationConnections ? col(CU_COL_ACCENT) : offGlyph;
        drawSwitch(tb.modulations, true, true, mOpen, pwrOnFill, pwrOnGlyph,
                   EBTN_MODULATIONS, "modulatorsIcon", 12.f, connGlyph);
    }

    // G7 (right): Unified [QC 25 | Lock 18 | Focus 18] 3-cell group
    if (tb.qc.w > 0.f) {
        bool qcOpen = qcApi() ? ec.qcStrip : ec.tb.quickControlsOpen != 0;   // the strip is ours; Cubase's popup only on an older core
        bool lockHere = ec.tb.qcFocusLock == CU_QC_FOCUS_LOCKED_HERE;
        const char* lockIcon = ec.tb.qcFocusLock == CU_QC_FOCUS_LOCKED_HERE  ? "lockIcon"
                             : ec.tb.qcFocusLock == CU_QC_FOCUS_LOCKED_OTHER ? "lock2Icon"
                                                                              : "unlockIcon";
        drawSwitch(tb.qc, true, false, qcOpen, pwrOnFill, pwrOnGlyph, EBTN_QC, "quickControlIcon", 12.f);
        drawSwitch(tb.qcLock, false, false, lockHere, pwrOnFill, pwrOnGlyph, EBTN_QC_LOCK, lockIcon, 12.f);
        // Focus QC indicator cell: zone background inside unified frame + centered #2596BE square when active
        drawTopBarCell(c, tb.qcFocus, false, true, barBg, offEdge, /*stroke=*/true);
        if (ec.tb.qcFocusActive) {
            constexpr float insetX = 2.6f, insetY = 2.8f;
            CuRect sq{ tb.qcFocus.x + insetX, tb.qcFocus.y + insetY,
                       std::max(0.f, tb.qcFocus.w - 2.f * insetX), std::max(0.f, tb.qcFocus.h - 2.f * insetY) };
            H->drawFillRect(c, sq, 0xFF2596BEu, 1.f); // common.xml focusIndicator literal #2596BE
        }
        drawFence(tb.qcLock.x, tb.qc.y, tb.qc.h, qcOpen || lockHere);
        drawFence(tb.qcFocus.x, tb.qc.y, tb.qc.h, lockHere);
    }

    // Far right: Close embed button (25x18 raised button matching VSTFxHeader single buttons)
    drawSwitch(tb.close, true, true, false, offFill, offGlyph, EBTN_CLOSE, "crossIcon", 9.5f);

    // QC strip between the top bar and the plug-in GUI, as in Cubase's own plug-in window
    if (stripOn(ec)) paintQcStrip(v, card, stripRect(r));

    // Inner vertical scrollbar (Cubase project-window scrollbar style) when fixed-size/min-height exceeds card height
    if (re.needVBar) {
        CuRect vb = embedVBarRect(r, re);
        CuColor track = buttonZone();
        CuColor divCol = divider();
        CuColor thumbBase = colOr(CU_COL_SCROLLBAR_THUMB_HI, 0xFFF4F4F4u);
        H->drawFillRect(c, vb, track, 2.f);
        auto drawArrowBtn = [&](CuRect box, bool up, int part) {
            bool down = v.drag.on && v.drag.embedVBarPart == part && v.drag.insert == re.insert;
            bool hot = !down && !v.drag.on && hov && v.hoverEmbedVBar == part;
            if (down || hot) H->drawFillRect(c, box, down ? thumbBase : divCol, 2.f);
            drawScrollArrowV(c, box, up, down ? track : thumbBase);
        };
        drawArrowBtn({ vb.x, vb.y, vb.w, kVArrowH }, true, VBAR_UP);
        drawArrowBtn({ vb.x, vb.y + vb.h - kVArrowH, vb.w, kVArrowH }, false, VBAR_DOWN);
        CuRect tr = embedVBarThumbTrack(vb);
        bool thumbHot = (hov && (v.hoverEmbedVBar == VBAR_TRACK || v.hoverEmbedVBar == VBAR_THUMB)) ||
                        (v.drag.on && v.drag.embedVScroll && v.drag.insert == re.insert);
        if (thumbHot) H->drawFillRect(c, tr, divCol, 2.f);
        CuRect th = thumbRect(tr, true, re.plugViewH, ec.plugH, ec.innerScrollY);
        H->drawFillRect(c, th, thumbBase, th.w / 2.f);
    }
}

// The modulators' divider: a line, the label standing on its end (reading bottom to top, as on a folded card), a line.
void paintModDivider(View& v, const RowEntry& re)
{
    CuCanvas c = v.canvas;
    CuRect r = entryScreenRect(v, re);
    if (r.x > v.w || r.x + r.w < 0) return;
    std::string lab = fitText(c, modDividerLabel(), CU_FONT_SMALL, std::max(0.f, r.h - 24.f));
    float len = lab.empty() ? 0.f : std::ceil(H->measureText(c, lab.c_str(), CU_FONT_SMALL)) + 2.f;
    float x = std::floor(r.x + r.w * .5f);
    float y0 = r.y + std::max(0.f, (r.h - len) * .5f), y1 = y0 + len;
    const bool hot = v.hoverDivider || (v.drag.on && v.drag.divider);   // the splitter lights while it can be (or is being) dragged
    CuColor ln = hot ? glyph() : divider();
    if (len > 0.f) H->drawTextRotated(c, { r.x, y0, r.w, len }, lab.c_str(), CU_FONT_SMALL, hot ? col(CU_COL_TEXT) : col(CU_COL_TEXT_DIM));
    float gap = len > 0.f ? 4.f : 0.f;
    H->drawFillRect(c, { x, r.y + 2, 1, std::max(0.f, y0 - gap - r.y - 2) }, ln, 0);
    H->drawFillRect(c, { x, y1 + gap, 1, std::max(0.f, r.y + r.h - 2 - y1 - gap) }, ln, 0);
}

void paintBar(View& v)
{
    CuCanvas c = v.canvas;
    // Track field where the Modulators zone has its pin + track selector (225 x 25; the pin is
    // not drawn, it would have no function): FIELD with the zone's control outline (DIVIDER),
    CuRect f{ kMargin, kBarTop, std::max(0.f, std::min(kFieldW, v.w)), kBarH };
    H->drawFillRect(c, f, col(CU_COL_FIELD), 3);
    H->drawStrokeRect(c, f, divider(), 3, 1);
    std::string tn = followName().empty()
        ? std::string(M.anyTrackSelected ? T("No audio track selected", "未选中音频轨道") : T("No track selected", "未选中轨道"))
        : followName();
    H->drawText(c, { f.x + 8, f.y, std::max(0.f, f.w - 16), f.h }, tn.c_str(), CU_FONT_TITLE,
                followName().empty() ? col(CU_COL_TEXT_DIM) : col(CU_COL_TEXT), CU_ALIGN_LEFT);

    // Right-aligned settings button (Cubase zone toolbar button 25x25, reference 2.1)
    if (hasSettingsBtn(v)) {
        CuRect sb = settingsBtnRect(v);
        CuColor fill = v.settingsOpen ? selection()
                     : v.hoverSettingsBtn ? cuOverlay(buttonZone(), fg(), .05f) : buttonZone();
        CuColor edge = v.settingsOpen ? selectionBorder() : divider();
        H->drawFillRect(c, sb, fill, 3);
        H->drawStrokeRect(c, sb, edge, 3, 1);
        H->drawIcon(c, sb, H->iconGlyph("settingsIcon"), cuOverlay(fill, fg(), .80f), 14);
    }

    // "Open in window" at the right edge: Cubase's push-switch of the zone toolbars (same fill / outline as the gear)
    if (hasWindowBtn(v)) {
        CuRect wb = windowBtnRect(v);
        bool lit = windowOpen() && !v.isWindow;      // a push switch: on while the window is open (the window's own button only brings back)
        CuColor fill = lit ? selection() : v.hoverWindowBtn ? cuOverlay(buttonZone(), fg(), .05f) : buttonZone();
        H->drawFillRect(c, wb, fill, 3);
        H->drawStrokeRect(c, wb, lit ? selectionBorder() : divider(), 3, 1);
        H->drawIcon(c, { wb.x - .8f, wb.y + .8f, wb.w, wb.h }, H->iconGlyph(v.isWindow ? "arrowBottomLeftIcon" : "arrowTopRightIcon"), cuOverlay(fill, fg(), .80f), kWindowGlyph);   // Cubase's ink sits 1 px left of and below the font's centre (measured)
    }

    // divider band (6 px) under the toolbar: the 1 px line at y 29, across the canvas
    H->drawLine(c, { 0, kDivY + 0.5f }, { v.w, kDivY + 0.5f }, divider(), 1);
}

// The view does not own the embeds (the window is open, or another project is active): a line of text and, with the window,
// the window icon and a button that brings the cards back.
void paintPlaceholder(View& v)
{
    CuCanvas c = v.canvas;
    PhRects ph = placeholderRects(v);
    H->drawText(c, ph.text, placeholderText(), CU_FONT_TITLE, col(CU_COL_TEXT_DIM), CU_ALIGN_CENTER);
    if (ph.icon.w > 0) {
        // the window icon: Cubase's "open in separate window" glyph on a toolbar button, like the toolbar's own window button
        CuColor fill = v.hoverPlaceholderIcon ? cuOverlay(buttonZone(), fg(), .05f) : buttonZone();
        H->drawFillRect(c, ph.icon, fill, 3);
        H->drawStrokeRect(c, ph.icon, divider(), 3, 1);
        H->drawIcon(c, { ph.icon.x - .8f, ph.icon.y + .8f, ph.icon.w, ph.icon.h }, H->iconGlyph("arrowTopRightIcon"), cuOverlay(fill, fg(), .80f), kWindowGlyph);
    }
    if (ph.btn.w <= 0) return;
    CuColor fill = v.hoverPlaceholderBtn ? cuOverlay(buttonZone(), fg(), .08f) : buttonZone();
    H->drawFillRect(c, ph.btn, fill, 3.f);
    H->drawStrokeRect(c, ph.btn, divider(), 3.f, 1.f);
    H->drawText(c, ph.btn, placeholderButton(), CU_FONT_LABEL, cuOverlay(fill, fg(), .85f), CU_ALIGN_CENTER);
}

void paintSettingsMenu(const View& v)
{
    if (!v.settingsOpen) return;
    CuCanvas c = v.canvas;
    CuRect m = settingsMenuRect(v);
    auto ids = settingsMenuIds();
    // Cubase command menu (PopupFrame)
    H->drawFillRect(c, m, col(CU_COL_FIELD), 3.f);
    H->drawStrokeRect(c, m, divider(), 3.f, 1.f);
    float y = m.y + kMenuPadY;
    for (int i = 0; i < (int)ids.size(); ++i, y += kMenuRowH) {
        bool hot = (i == v.hoverMenuRow);
        if (hot) H->drawFillRect(c, { m.x + 2, y, m.w - 4, kMenuRowH }, selection(), 2.f);
        CuColor tc = hot ? cuOverlay(selection(), fg(), .80f) : col(CU_COL_TEXT);
        if (settingsItemChecked(ids[i]))
            H->drawIcon(c, { m.x + 6, y, 16, kMenuRowH }, H->iconGlyph("checkmarkIcon"), tc, 12);
        std::string lbl = settingsItemLabel(ids[i]);
        H->drawText(c, { m.x + 26, y, std::max(0.f, m.w - 36), kMenuRowH }, lbl.c_str(),
                    CU_FONT_LABEL, tc, CU_ALIGN_LEFT);
    }
}

// Cubase project-window h-scrollbar (AppUI::ScrollBar, verified in a reference capture)
void paintHScrollbar(const View& v, const Layout& L)
{
    CuCanvas c = v.canvas;
    CuRect b = hbarTrack(v, L);
    CuColor track = buttonZone();
    CuColor divCol = divider();
    CuColor thumbBase = colOr(CU_COL_SCROLLBAR_THUMB_HI, 0xFFF4F4F4u);   // measured 244,244,244
    H->drawFillRect(c, b, track, 2.f);
    auto drawArrowBtn = [&](CuRect box, bool left, int part) {
        bool down = v.drag.on && v.drag.hbarPart == part;
        bool hot = !down && !v.drag.on && v.hoverHBar == part;
        if (down || hot) H->drawFillRect(c, box, down ? thumbBase : divCol, 2.f);
        drawScrollArrowH(c, box, left, down ? track : thumbBase);
    };
    drawArrowBtn({ b.x, b.y, kHArrowW, b.h }, true, HBAR_LEFT);
    drawArrowBtn({ b.x + b.w - kHArrowW, b.y, kHArrowW, b.h }, false, HBAR_RIGHT);
    CuRect tr = hbarThumbTrack(b);
    if (v.hoverHBar == HBAR_TRACK || v.hoverHBar == HBAR_THUMB || (v.drag.on && v.drag.hscroll))
        H->drawFillRect(c, tr, divCol, 2.f);
    CuRect th = hbarThumb(v, L);
    H->drawFillRect(c, th, thumbBase, th.h / 2.f);
}

std::string rowLabel(int n) { return zh() ? "第 " + std::to_string(n) + " 行" : "Row " + std::to_string(n); }

// A row's header: the track's colour as a stripe, its name, the row number, the close box (not on the only row). The selected row
// (the one that follows Cubase's track selection) is lit like a selected card.
void paintRowHeader(View& v, const Band& b)
{
    CuCanvas c = v.canvas;
    const Row& row = M.rows[b.row];
    CuRect r = headerRect(b);
    if (r.y > v.h || r.y + r.h < kAreaTop) return;
    bool sel = row.id == M.followId, hot = v.hoverHdr == b.row;
    cardFrame(c, r);
    if (sel) drawSelectedCell(c, { r.x + 2, r.y + 2, r.w - 4, r.h - 4 });
    else if (hot) H->drawFillRect(c, { r.x + 2, r.y + 2, r.w - 4, r.h - 4 }, cuOverlay(col(CU_COL_PANEL), fg(), .06f), 3);
    CuRect stripe{ r.x + kFrame + 1, r.y + kFrame + 1, 5, std::max(0.f, r.h - 2 * kFrame - 2) };
    H->drawFillRect(c, stripe, row.hasColor ? row.color : divider(), 2.5f);
    bool closable = M.rows.size() > 1;
    float tx = r.x + kFrame + 1 + 5 + 7;
    float tw = std::max(0.f, r.x + r.w - 6 - (closable ? kHdrClose + 4 : 0.f) - tx);
    std::string nm = row.track ? row.trackName : std::string(T("No track", "无轨道"));
    std::string shown = fitText(c, nm, CU_FONT_BANNER, tw);
    H->drawText(c, { tx, r.y + 6, tw, 20 }, shown.c_str(), CU_FONT_BANNER, row.track ? col(CU_COL_TEXT) : col(CU_COL_TEXT_DIM), CU_ALIGN_LEFT);
    std::string lab = rowLabel(b.row + 1);
    bool qcBtn = tqcApi();
    H->drawText(c, { tx, r.y + 27, std::max(0.f, r.x + r.w - 6 - (qcBtn ? kHdrQcW + 4 : 0.f) - tx), 16 }, lab.c_str(), CU_FONT_SMALL,
                col(CU_COL_TEXT_DIM), CU_ALIGN_LEFT);
    if (qcBtn)                             // the row's track Quick Controls drawer: lit while open, like a card's QC switch
        drawSegCell(v, headerQcRect(r), true, true, row.qcOpen, hot && v.hoverHdrQc, false, "QC");
    if (headerHasMod(row, r))              // the modulators in a row under the inserts: lit while they are there, like the QC switch above it
        drawSegCell(v, headerModRect(r), true, true, row.modBelow, hot && v.hoverHdrMod, false, T("Mod", "调制"));
    if (closable) {
        CuRect x = headerCloseRect(r);
        bool xh = hot && v.hoverHdrClose;
        if (xh) {                          // lit like Cubase's close buttons: a raised cell under the cross
            H->drawFillRect(c, x, cuOverlay(col(CU_COL_PANEL), fg(), .30f), 3);
            H->drawStrokeRect(c, x, divider(), 3.f, 1.f);
        }
        H->drawIcon(c, x, H->iconGlyph("crossIcon"), xh ? fg() : cuOverlay(col(CU_COL_PANEL), fg(), .60f), 9.5f);
    }
}

// "+ add row" under the last row: Cubase's plus icon and the label, as a toolbar button.
void paintAddButton(View& v, const Layout& L)
{
    CuCanvas c = v.canvas;
    CuRect b = L.addBtn;
    if (b.w <= 0 || b.y > v.h || b.y + b.h < kAreaTop) return;
    CuColor fill = v.hoverAdd ? cuOverlay(buttonZone(), fg(), .08f) : buttonZone();
    H->drawFillRect(c, b, fill, 3);
    H->drawStrokeRect(c, b, divider(), 3, 1);
    CuColor ink = cuOverlay(fill, fg(), .80f);
    H->drawIcon(c, { b.x + 4, b.y + .5f, 22, b.h }, H->iconGlyph("plusIcon"), ink, 14);
    H->drawText(c, { b.x + 28, b.y, std::max(0.f, b.w - 32), b.h }, T("Add row", "添加行"), CU_FONT_LABEL, ink, CU_ALIGN_LEFT);
}

// Where an embed would be, when the plug-in's GUI is open in an earlier row (a plug-in has one GUI).
void paintNote(View& v, const RowEntry& re)
{
    CuCanvas c = v.canvas;
    CuRect r = entryScreenRect(v, re);
    if (r.x > v.w || r.x + r.w < 0) return;
    cardFrame(c, r);
    int first = cardIndex(re.insert);
    int n = first >= 0 ? M.cards[first].row + 1 : 0;
    std::string t = zh() ? "已在第 " + std::to_string(n) + " 行打开" : "Open in row " + std::to_string(n);
    H->drawText(c, { r.x + kPad + 4, r.y, std::max(0.f, r.w - 2 * kPad - 8), r.h }, t.c_str(), CU_FONT_LABEL, col(CU_COL_TEXT_DIM), CU_ALIGN_CENTER);
}

// The rows' vertical scrollbar, like the embedded card's (Cubase's project-window scrollbar).
void paintRowsVScrollbar(const View& v, const Layout& L)
{
    CuCanvas c = v.canvas;
    CuRect vb = rowsVBarTrack(L);
    CuColor track = buttonZone();
    CuColor divCol = divider();
    CuColor thumbBase = colOr(CU_COL_SCROLLBAR_THUMB_HI, 0xFFF4F4F4u);
    H->drawFillRect(c, vb, track, 2.f);
    auto drawArrowBtn = [&](CuRect box, bool up, int part) {
        bool down = v.drag.on && v.drag.rowsVBarPart == part;
        bool hot = !down && !v.drag.on && v.hoverRowsVBar == part;
        if (down || hot) H->drawFillRect(c, box, down ? thumbBase : divCol, 2.f);
        drawScrollArrowV(c, box, up, down ? track : thumbBase);
    };
    drawArrowBtn({ vb.x, vb.y, vb.w, kVArrowH }, true, VBAR_UP);
    drawArrowBtn({ vb.x, vb.y + vb.h - kVArrowH, vb.w, kVArrowH }, false, VBAR_DOWN);
    CuRect tr = embedVBarThumbTrack(vb);
    if (v.hoverRowsVBar == VBAR_TRACK || v.hoverRowsVBar == VBAR_THUMB || (v.drag.on && v.drag.rowsVScroll))
        H->drawFillRect(c, tr, divCol, 2.f);
    CuRect th = thumbRect(tr, true, L.areaH, L.totalH, v.vscroll);
    H->drawFillRect(c, th, thumbBase, th.w / 2.f);
}

void paint(void*, CuCanvas c)
{
    View& v = V(c);
    v.inPaint = true;
    struct PaintGuard { bool& f; ~PaintGuard() { f = false; } } pguard{ v.inPaint };
    if (M.dirty || M.needsMeasure) rebuildModel(c, /*allowEmbedSync=*/false);

    Layout L = buildLayout(v);
    v.hscroll = std::clamp(v.hscroll, 0.f, L.hmax);
    v.vscroll = std::clamp(v.vscroll, 0.f, std::max(0.f, L.totalH - L.areaH));

    // the window's ground is the field colour (Modulators' window: 29,30,31), darker than the zone
    H->drawFillRect(c, { 0, 0, v.w, v.h }, v.isWindow ? col(CU_COL_FIELD) : col(CU_COL_BACKGROUND), 0);
    paintBar(v);

    float top = areaTop();
    if (!ownsEmbeds(v)) {
        paintPlaceholder(v);
        if (v.settingsOpen) paintSettingsMenu(v);
        return;
    }
    const float inset = areaInset(v), right = areaRight(v, L);
    if (rowsUi()) {   // each row in its frame
        H->pushClip(c, { 0, top, L.viewW, L.areaH });
        for (const Band& b : L.bands) {
            CuRect fr = rowFrameRect(L, b);
            if (fr.y < v.h && fr.y + fr.h > top) rowFrame(c, fr, M.rows[b.row].id == M.followId);
        }
        H->popClip(c);
    }
    // the cards, under the row headers (which stand fixed at the left while the cards scroll sideways), inside the rows' frames
    H->pushClip(c, { inset, top, std::max(0.f, right - inset), L.areaH });
    for (const Band& b : L.bands) {
        const Row& row = M.rows[b.row];
        if (row.nItems > 0) continue;
        const char* msg = !row.track ? T("Select an audio or instrument track to see its inserts.", "选择一条音频或乐器轨道来查看它的插入效果。")
                        : !row.enabled ? T("Track disabled", "轨道已停用")
                                       : T("This track has no insert effects.", "这条轨道没有插入效果。");
        H->drawText(c, { inset + 16, b.y, std::max(0.f, right - inset - 32), b.h }, msg, CU_FONT_LABEL, col(CU_COL_TEXT_DIM), CU_ALIGN_CENTER);
    }
    for (const auto& g : L.groups) {
        CuRect gr{ g.x - v.hscroll, g.y, g.w, g.h };
        if (gr.x + gr.w < g.clipL || gr.x > g.clipR || gr.y + gr.h < top || gr.y > v.h) continue;
        H->pushClip(c, { g.clipL, top, std::max(0.f, g.clipR - g.clipL), L.areaH });
        groupFrame(c, gr);
        H->popClip(c);
    }
    for (const auto& re : L.entries) {
        const bool cut = !re.still;                  // the cards are cut at the row headers, the divider and the rows' right edge
        if (cut) H->pushClip(c, { re.clipL, top, std::max(0.f, re.clipR - re.clipL), L.areaH });
        if (re.kind == RowKind::Tile) paintTile(v, re);
        else if (re.kind == RowKind::Card) paintCard(v, re);
        else if (re.kind == RowKind::Note) paintNote(v, re);
        else if (re.kind == RowKind::Divider) paintModDivider(v, re);
        else paintEmbedCard(v, re);
        if (cut) H->popClip(c);
    }
    for (const Drawer& d : L.drawers) {
        // the 1 px divider of Cubase's toolbar band, in the gap between the row's cards / modulators and its Quick Controls drawer
        const float ly = std::floor(d.rect.y - kTqcGap * .5f) + .5f;
        H->drawLine(c, { inset, ly }, { right, ly }, divider(), 1);
        paintTqcDrawer(v, d.row, d.rect);
    }
    H->popClip(c);

    if (rowsUi()) {
        H->pushClip(c, { 0, top, L.viewW, L.areaH });
        for (const Band& b : L.bands) paintRowHeader(v, b);
        paintAddButton(v, L);
        H->popClip(c);
    }

    if (hbarOn(v, L)) paintHScrollbar(v, L);
    if (L.hasV) paintRowsVScrollbar(v, L);
    if (v.settingsOpen) paintSettingsMenu(v);
    if (v.dd.open) paintDropdown(v);
    if (v.cf.open) paintConfirm(v);
    if (v.rm.open) paintRowMenu(v);
}

// ---- interaction -------------------------------------------------------------------
double quantizeParam(const Param& p, double val)
{
    val = std::clamp(val, 0.0, 1.0);
    if (p.info.stepCount > 0) val = std::round(val * p.info.stepCount) / p.info.stepCount;
    return val;
}

void setParam(CuCanvas c, Card& card, Param& p, double val)
{
    if (p.readOnly) return;
    val = quantizeParam(p, val);
    if (val == p.value) return;
    p.value = val;
    H->paramPerformEdit(card.insert, p.info.id, val);
    updateDisplay(card, p);
    if (growCardWidth(c, card, p)) {
        forEachView([](View& vw) { syncEmbedBounds(vw); });
        invalidateAll();
    }
}

void oneShotEdit(CuCanvas c, Card& card, Param& p, double val)
{
    if (p.readOnly) return;
    double qv = quantizeParam(p, val);
    if (qv == p.value) return;
    flushWheelEdit();
    H->paramBeginEdit(card.insert, p.info.id);
    setParam(c, card, p, qv);
    H->paramEndEdit(card.insert, p.info.id);
}

void wheelParamEdit(CuCanvas c, Card& card, Param& p, double val)
{
    if (p.readOnly || anyParamDrag()) return;
    double qv = quantizeParam(p, val);
    bool same = M.wheel.active && !M.wheel.tqc && M.wheel.insert == card.insert && M.wheel.paramId == p.info.id;
    if (!same) flushWheelEdit();
    if (qv == p.value) {
        if (M.wheel.active) M.wheel.lastMs = nowMs();
        return;
    }
    if (!M.wheel.active) {
        H->paramBeginEdit(card.insert, p.info.id);
        M.wheel = { true, false, card.insert, p.info.id, nullptr, -1, nowMs() };
    }
    setParam(c, card, p, qv);
    M.wheel.lastMs = nowMs();
}

// The divider's grab area: its 14 px and a little into the gaps beside it, across the height of the rows (a row without modulators has none).
bool hitDivider(const View& v, CuPoint p, int* rowOut = nullptr)
{
    if (!rowsUi() || !ownsEmbeds(v) || p.y < areaTop()) return false;
    Layout L = buildLayout(v);
    if (!L.split || p.y >= areaTop() + L.areaH) return false;
    for (const auto& re : L.entries) {
        if (re.kind != RowKind::Divider) continue;
        if (p.x >= re.x - kModDivGrab && p.x < re.x + re.w + kModDivGrab && p.y >= re.y && p.y < re.y + re.h) { if (rowOut) *rowOut = re.row; return true; }
    }
    return false;
}

bool hitRowEntry(const View& v, CuPoint p, RowEntry& out)
{
    if (p.y < areaTop()) return false;
    Layout L = buildLayout(v);
    if (p.y >= areaTop() + L.areaH || p.x < areaInset(v) || p.x >= areaRight(v, L)) return false;   // headers, the frames' edge, the scrollbars: not cards
    for (const auto& re : L.entries) {
        if (!re.still && (p.x < re.clipL || p.x >= re.clipR)) continue;    // a card cut off at the divider is not there
        if (inside(entryScreenRect(v, re), p)) { out = re; return true; }
    }
    return false;
}

QcHit hitQcSlot(const QcSlotRects& r, int i, bool strip, CuPoint p)
{
    QcHit h;
    h.slot = i;
    h.strip = strip;
    if (inside(r.name, p)) { h.part = QH_NAME; h.box = r.box; }
    else if (inside(r.value, p)) h.part = QH_VALUE;
    else if (inside(r.ctl, p)) h.part = QH_KNOB;
    else if (inside(r.cell, p)) h.part = QH_SLOT;
    return h;
}

QcHit hitQcCard(const CuRect& r, CuPoint p, const Card& card)
{
    QcHit h;
    for (int k = 0; k < 3; ++k)
        if (inside(qcToolBtn(r, k), p)) { h.part = k == 0 ? QH_LEARN : k == 1 ? QH_DEFAULTS : QH_REMOVE; return h; }
    for (int i = 0; i < CU_QC_SLOTS; ++i) {
        CuRect cell = qcCardSlot(r, i);
        if (!inside(cell, p)) continue;
        if (!card.qc[i].assigned) { h.part = QH_NAME; h.slot = i; h.box = cell; return h; }   // the plus cell: the whole cell opens the dropdown
        return hitQcSlot(qcSlotRects(cell, false), i, false, p);
    }
    return h;
}

QcHit hitQcStrip(const CuRect& s, CuPoint p)
{
    QcHit h;
    h.strip = true;
    for (int k = 0; k < 3; ++k)
        if (inside(stripBtn(s, k), p)) { h.part = k == 0 ? QH_LEARN : k == 1 ? QH_DEFAULTS : QH_REMOVE; return h; }
    for (int i = 0; i < CU_QC_SLOTS; ++i) {
        CuRect cell = stripSlot(s, i);
        if (!inside(cell, p)) continue;
        return hitQcSlot(qcSlotRects(cell, true), i, true, p);
    }
    return h;
}

// The track Quick Controls drawer under `p`: its row (Model::rows index) and what in it (QH_LEARN, QH_DEFAULTS, QH_REMOVE = Clear all, QH_READ_ALL, QH_WRITE_ALL, a slot's
// parts; an empty slot is QH_SLOT all over).
bool hitTqc(const View& v, CuPoint p, int& rowOut, QcHit& h)
{
    h = {};
    if (!tqcApi() || !ownsEmbeds(v) || p.y < kAreaTop) return false;
    Layout L = buildLayout(v);
    if (p.y >= kAreaTop + L.areaH || p.x < areaInset(v) || p.x >= areaRight(v, L)) return false;
    for (const Drawer& d : L.drawers) {
        if (!inside(d.rect, p)) continue;
        rowOut = d.row;
        const Row& r = M.rows[d.row];
        TqcBtn btns[6];
        int nb = tqcButtons(r, d.rect, btns);
        for (int k = 0; k < nb; ++k)
            if (inside(btns[k].r, p)) { h.part = btns[k].part; h.box = d.rect; return true; }
        if (!r.qcOk) return true;
        for (int i = 0; i < CU_QC_SLOTS; ++i) {
            TqcCell tc = tqcCell(d.rect, i);
            if (!inside(tc.cell, p)) continue;
            if (!r.qc[i].assigned) { h.part = QH_SLOT; h.slot = i; h.box = tc.cell; return true; }
            h = hitQcSlot(tc.r, i, true, p);
            return true;
        }
        return true;
    }
    return false;
}

int hitCardButton(View& v, const RowEntry& re, CuPoint p, QcHit* qh = nullptr)
{
    CuRect r = entryScreenRect(v, re);
    if (re.kind == RowKind::Tile) return inside(tileCell(r), p) || inside(tileBanner(r), p) ? BTN_ADD : BTN_NONE;
    int ci = re.cardIdx;
    if (isFolded(M.cards[ci])) {       // the strip: power, bypass, e, the chooser, the chevron (unfolds); the rest of its cell is the name
        if (inside(stripActiveBtn(r), p)) return BTN_ACTIVE;
        if (inside(stripBypassBtn(r), p)) return BTN_BYPASS;
        if (canAdd() && inside(stripSelectBtn(r), p)) return BTN_SELECT;
        if (inside(stripEditorBtn(r), p)) return BTN_EDITOR;
        if (inside(stripFoldBtn(r), p)) return BTN_UNFOLD;
        return inside(stripCell(r), p) ? BTN_STRIP_NAME : BTN_NONE;
    }
    if (inside(foldBtn(r), p)) return BTN_FOLD;
    if (inside(activeBtn(r), p)) return BTN_ACTIVE;
    if (inside(bypassBtn(r), p)) return BTN_BYPASS;
    if (canAdd() && inside(selectBtn(r), p)) return BTN_SELECT;
    if (inside(editorBtn(r), p)) return BTN_EDITOR;
    if (inside(titleRect(r), p)) return BTN_NAME;
    if (qcApi() && M.cards[ci].qcOk) {
        if (inside(segQcRect(r), p)) return BTN_VIEW_QC;
        if (inside(segListRect(r), p)) return BTN_VIEW_LIST;
    }
    if (cardQc(M.cards[ci])) {
        QcHit h = hitQcCard(r, p, M.cards[ci]);
        if (h.part == QH_NONE) return BTN_NONE;
        if (qh) *qh = h;
        return BTN_QC;
    }
    if (!v.cv[M.cards[ci].insert].search.empty() && inside(clearBtn(r), p)) return BTN_CLEAR;
    if (inside(searchRect(r), p)) return BTN_SEARCH;
    CuRect lr = listRect(r);
    if (lr.h > 0 && cardView(v, ci).visible.size() * kRowH > lr.h && inside(listBarHit(lr), p)) return BTN_VSCROLL;
    return BTN_NONE;
}

int hitEmbedTopButton(const CuRect& cardR, const EmbedCard& ec, CuPoint p)
{
    EmbedTopBarLayout tb = embedTopBarLayout(cardR, ec);
    if (!inside(tb.bar, p)) return EBTN_NONE;
    if (inside(tb.power, p)) return EBTN_ACTIVE;
    if (inside(tb.bypass, p)) return EBTN_BYPASS;
    if (tb.read.w > 0.f && inside(tb.read, p)) return EBTN_READ;
    if (tb.write.w > 0.f && inside(tb.write, p)) return EBTN_WRITE;
    if (tb.ab.w > 0.f && inside(tb.ab, p)) return EBTN_AB;
    if (tb.abCopy.w > 0.f && inside(tb.abCopy, p)) return EBTN_AB_COPY;
    if (tb.scActive.w > 0.f && inside(tb.scActive, p)) return EBTN_SC_ACTIVE;
    if (tb.scSetup.w > 0.f && inside(tb.scSetup, p)) return EBTN_SC_SETUP;
    if (tb.midiLed.w > 0.f && inside(tb.midiLed, p)) return EBTN_MIDI_LED;
    if (tb.presetField.w > 0.f && inside(tb.presetField, p)) return EBTN_PRESET_FIELD;
    if (tb.presetPrev.w > 0.f && inside(tb.presetPrev, p)) return EBTN_PRESET_PREV;
    if (tb.presetNext.w > 0.f && inside(tb.presetNext, p)) return EBTN_PRESET_NEXT;
    if (tb.presetMenu.w > 0.f && inside(tb.presetMenu, p)) return EBTN_PRESET_MENU;
    if (tb.functions.w > 0.f && inside(tb.functions, p)) return EBTN_FUNCTIONS;
    if (tb.modulations.w > 0.f && inside(tb.modulations, p)) return EBTN_MODULATIONS;
    if (tb.qc.w > 0.f && inside(tb.qc, p)) return EBTN_QC;
    if (tb.qcLock.w > 0.f && inside(tb.qcLock, p)) return EBTN_QC_LOCK;
    if (tb.qcFocus.w > 0.f && inside(tb.qcFocus, p)) return EBTN_QC_FOCUS;
    if (inside(tb.close, p)) return EBTN_CLOSE;
    return EBTN_NONE;
}

bool isEmbedTopClickable(int ebtn)
{
    return ebtn != EBTN_NONE && ebtn != EBTN_MIDI_LED && ebtn != EBTN_QC_FOCUS;
}

std::string embedTopTooltip(const EmbedCard& ec, int ebtn)
{
    switch (ebtn) {
    case EBTN_ACTIVE:       return trCubase("Activate Effect", "激活效果");
    case EBTN_BYPASS:       return trCubase("Bypass Effect", "旁通效果");
    case EBTN_READ:         return trCubase("Read Automation", "读取自动化");
    case EBTN_WRITE:        return ec.tb.writeActive
                                ? trCubase("Write Automation: Is Writing", "写入自动化：正在写入")
                                : trCubase("Write Automation", "写入自动化");
    case EBTN_AB:           return trCubase("Switch between A/B Settings", "在 A/B 设置间切换");
    case EBTN_AB_COPY:      return trCubase("Apply Current Settings to A and B", "应用当前设置到A和B");
    case EBTN_SC_ACTIVE:    return trCubase("Activate/Deactivate Side-Chaining", "启用/停用侧链");
    case EBTN_SC_SETUP:     return trCubase("Set up Side-Chain Routing", "设置侧链路由");
    case EBTN_MIDI_LED:     return trCubase("Event Received Indicator", "事件接受指示器");
    case EBTN_PRESET_FIELD: return trCubase("Select Preset", "选择预置");
    case EBTN_PRESET_PREV:  return trCubase("Load previous Program", "加载前一个程序");
    case EBTN_PRESET_NEXT:  return trCubase("Load next Program", "加载下一个程序");
    case EBTN_PRESET_MENU:  return trCubase("Preset Management", "预置管理");
    case EBTN_FUNCTIONS:    return trCubase("Functions", "功能");
    case EBTN_MODULATIONS: {
        // Try Cubase's combined multi-line key first, then per-line keys, then Cubays i18n fallback.
        const char* kFull = "Show/Hide Modulation Connections\nIndicates if connections are active";
        if (CU_HOST_HAS_FN(H, cubaseTranslate)) {
            char buf[512]{};
            H->cubaseTranslate(kFull, buf, sizeof buf);
            if (buf[0] && strcmp(buf, kFull) != 0) return buf;
        }
        return trCubase("Show/Hide Modulation Connections", "显示/隐藏调制连接") + "\n" +
               trCubase("Indicates if connections are active", "指示连接是否激活");
    }
    case EBTN_QC:           return trCubase("Show/Hide VST Quick Controls", "显示/隐藏 VST 快速控制");
    case EBTN_QC_LOCK: {
        std::string state;
        if (ec.tb.qcFocusLock == CU_QC_FOCUS_LOCKED_HERE) {
            state = trCubase("Locked", "锁定");
        } else if (ec.tb.qcFocusLock == CU_QC_FOCUS_LOCKED_OTHER) {
            std::string other = ec.qcLockedName.empty() ? std::string("?") : ec.qcLockedName;
            state = replaceFmtS(trCubase("Locked to \"%s\"", "锁定到 \"%s\""), other);
        } else {
            state = trCubase("Unlocked", "已解锁");
        }
        return replaceFmtS(trCubase("Focus Quick Controls Lock State: %s", "关注快速控制锁定状态：%s"), state);
    }
    case EBTN_QC_FOCUS:     return trCubase("Focus Quick Controls Indicator", "关注快速控制指示器");
    case EBTN_CLOSE:        return T("Close Embedded Editor", "关闭嵌入编辑器");
    default:                return {};
    }
}

int hitEmbedVBar(const View& v, const RowEntry& re, CuPoint p)
{
    if (!re.needVBar) return VBAR_NONE;
    CuRect r = entryScreenRect(v, re);
    CuRect vb = embedVBarRect(r, re);
    if (!inside(vb, p)) return VBAR_NONE;
    if (p.y < vb.y + kVArrowH) return VBAR_UP;
    if (p.y >= vb.y + vb.h - kVArrowH) return VBAR_DOWN;
    auto it = v.embeds.find(re.insert);
    if (it == v.embeds.end()) return VBAR_TRACK;
    CuRect th = thumbRect(embedVBarThumbTrack(vb), true, re.plugViewH, it->second.plugH, it->second.innerScrollY);
    return inside(th, p) ? VBAR_THUMB : VBAR_TRACK;
}

// Host resize border (see kGripOut): which part of a resizable embed's border is under `p`, and which embed. The right
// band lies beyond the inner scrollbar when there is one; the bottom band ends above the card row's scrollbar.
int hitEmbedGrip(const View& v, CuPoint p, CuInsert* insOut)
{
    if (!embedApi() || v.embeds.empty() || p.y < areaTop() || (v.settingsOpen && inside(settingsMenuRect(v), p)) || (v.rm.open && inside(v.rm.rect, p))) return EGRIP_NONE;
    Layout L = buildLayout(v);
    float visBot = kAreaTop + L.areaH;
    if (p.x < areaInset(v) || p.x >= L.viewW || p.y >= visBot) return EGRIP_NONE;   // the band beyond the last card lies in its row's frame padding
    for (const auto& re : L.entries) {
        if (re.kind != RowKind::Embed) continue;
        if (p.x < re.clipL || p.x >= re.clipR + (L.split && re.clipR < areaRight(v, L) - 0.5f ? kModDivGrab : areaPad(v))) continue;   // cut off by the divider (its grab area starts there)
        auto it = v.embeds.find(re.insert);
        if (it == v.embeds.end() || !it->second.canResize || !it->second.handle) continue;
        CuRect cr = entryScreenRect(v, re);
        float px0 = cr.x + kPad, py0 = cr.y + kPad + re.topH;
        float plugR = px0 + std::min(it->second.plugW, re.plugViewW);
        float plugB = py0 + re.plugViewH;
        float rightX0 = re.needVBar ? cr.x + cr.w - kPad : plugR;
        float rightX1 = cr.x + cr.w + (kGripOut - kPad);
        float botY1 = std::min(plugB + kGripOut, visBot);
        bool inRight = p.x >= rightX0 && p.x < rightX1 && p.y >= py0 && p.y < botY1;
        bool inBottom = p.y >= plugB && p.y < botY1 && p.x >= px0 && p.x < rightX1;
        if (!inRight && !inBottom) continue;
        if (insOut) *insOut = re.insert;
        if ((inRight && p.y >= plugB - kGripCorner) || (inBottom && p.x >= plugR - kGripCorner)) return EGRIP_CORNER;
        return inRight ? EGRIP_RIGHT : EGRIP_BOTTOM;
    }
    return EGRIP_NONE;
}

// One step of a host resize border drag: the size under the pointer, as the plug-in accepts it (checkSizeConstraint
// before onSize, in the core). The result is the user's size; the zone follows on release (rule 2).
void dragEmbedGrip(View& v, CuPoint pos)
{
    auto it = v.embeds.find(v.drag.insert);
    if (it == v.embeds.end() || !it->second.handle || !it->second.canResize) { endDrag(v); return; }
    CuEmbed h = it->second.handle;
    CuInsert ins = v.drag.insert;
    float w = v.drag.startW, hh = v.drag.startH;
    if (v.drag.embedGrip != EGRIP_BOTTOM) w = std::max(40.f, v.drag.startW + (pos.x - v.drag.start));
    if (v.drag.embedGrip != EGRIP_RIGHT) hh = std::max(40.f, v.drag.startH + (pos.y - v.drag.startY));
    float cw = w, ch = hh;
    if (H->embedCheckSize(h, &cw, &ch) != 0) return;
    it = v.embeds.find(ins);
    if (it == v.embeds.end() || it->second.handle != h) { endDrag(v); return; }
    if (std::fabs(cw - it->second.plugW) <= 0.5f && std::fabs(ch - it->second.plugH) <= 0.5f) return;
    float aw = it->second.plugW, ah = it->second.plugH;
    bool ok = H->embedResize(h, cw, ch, &aw, &ah) == 0;
    it = v.embeds.find(ins);
    if (it == v.embeds.end() || it->second.handle != h) { endDrag(v); return; }
    if (!ok) return;
    EmbedCard& ec = it->second;
    ec.plugW = aw; ec.plugH = ah;
    ec.userW = aw;
    // A width-only drag keeps the user's height: the shown height may be a temporary shrink (rule 5 grows it back).
    // Only a height the plug-in changed along with the width (its aspect ratio) becomes the user's.
    if (v.drag.embedGrip != EGRIP_RIGHT || std::fabs(ah - v.drag.startH) > 0.5f) ec.userH = ah;
    ec.innerScrollY = 0.f;
    ec.needClassify = true;
    ec.resizeFails = 0;
    rememberUserSize(trackOfInsert(ins), ins, ec.userW, ec.userH);
    v.syncDeferred = true;
    syncEmbedBounds(v);
}

// The card row's scrollbar takes its own 12 px row under the inserts while they overflow.
int hitHBar(const View& v, CuPoint p)
{
    if (p.y < v.h - kHBarH) return HBAR_NONE;
    Layout L = buildLayout(v);
    if (!hbarOn(v, L)) return HBAR_NONE;
    CuRect b = hbarTrack(v, L);
    if (!inside(b, p)) return HBAR_NONE;
    if (p.x < b.x + kHArrowW) return HBAR_LEFT;
    if (p.x >= b.x + b.w - kHArrowW) return HBAR_RIGHT;
    return inside(hbarThumb(v, L), p) ? HBAR_THUMB : HBAR_TRACK;
}

void stepHScroll(View& v, int dir)
{
    Layout L = buildLayout(v);
    float mx = L.hmax;
    float origin = areaInset(v);          // a card at scroll s sits at x - s: this is the scroll that puts it right of the headers
    float& hs = v.hscroll;
    if (dir > 0) {
        for (const auto& re : L.entries) {
            if (!re.still && re.x - origin > hs + 1.f) { hs = std::min(re.x - origin, mx); return; }
        }
        hs = mx;
    } else {
        for (int i = (int)L.entries.size() - 1; i >= 0; --i) {
            if (!L.entries[i].still && L.entries[i].x - origin < hs - 1.f) { hs = std::max(0.f, L.entries[i].x - origin); return; }
        }
        hs = 0.f;
    }
}

void appendUtf8(std::string& s, uint32_t cp)
{
    if (cp >= 0xD800 && cp <= 0xDFFF) return;
    if (cp < 0x80) s += (char)cp;
    else if (cp < 0x800) { s += (char)(0xC0 | (cp >> 6)); s += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { s += (char)(0xE0 | (cp >> 12)); s += (char)(0x80 | ((cp >> 6) & 0x3F)); s += (char)(0x80 | (cp & 0x3F)); }
    else if (cp <= 0x10FFFF) {
        s += (char)(0xF0 | (cp >> 18)); s += (char)(0x80 | ((cp >> 12) & 0x3F));
        s += (char)(0x80 | ((cp >> 6) & 0x3F)); s += (char)(0x80 | (cp & 0x3F));
    }
}

size_t prevChar(const std::string& s, size_t i)
{
    if (i == 0) return 0;
    do --i; while (i > 0 && ((unsigned char)s[i] & 0xC0) == 0x80);
    return i;
}
size_t nextChar(const std::string& s, size_t i)
{
    if (i >= s.size()) return s.size();
    do ++i; while (i < s.size() && ((unsigned char)s[i] & 0xC0) == 0x80);
    return i;
}

size_t caretAt(CuCanvas c, const std::string& s, float dx)
{
    size_t at = 0;
    float w = 0;
    while (at < s.size()) {
        size_t n = nextChar(s, at);
        float nw = H->measureText(c, s.substr(0, n).c_str(), CU_FONT_LABEL);
        if (nw >= dx) return dx - w < nw - dx ? at : n;
        at = n; w = nw;
    }
    return at;
}

// The core's text input (CuHost.canvasTextInput, Cubays 1.0.0): while a search field shows its caret in a docked view
// the core takes typing away from Cubase's key commands (e opened Channel Settings, Space played) and gives every
// shortcut back once the field is left; the IME's windows go to the caret. A floating window gets every key already.
// On an older core nothing changes: keys bound in Cubase reach Cubase.
bool textInputApi() { return CU_HOST_HAS_FN(H, canvasTextInput); }

bool searchCaretRect(View& v, CuRect& out)
{
    int ci = cardIndex(v.focusSearch);
    if (ci < 0) return false;
    CuRect cr = cardRect(v, ci);
    if (cr.w <= 0.f || cr.h <= 0.f) return false;
    CuRect sr = searchRect(cr), tr = searchText(cr);
    float x = tr.x;
    if (auto it = v.cv.find(v.focusSearch); it != v.cv.end()) {
        const std::string& s = it->second.search;
        x = std::min(tr.x + H->measureText(v.canvas, s.substr(0, std::min(v.caret, s.size())).c_str(), CU_FONT_LABEL), tr.x + tr.w);
    }
    out = { std::floor(x), sr.y + 3, 1, std::max(1.f, sr.h - 6) };
    return true;
}

// The search field shows its caret: always without the core's text input (older core, window view), else only while
// the input is on (a caret with Cubase's shortcuts live would look like typing).
bool searchLive(const View& v)
{
    return !textInputApi() || v.isWindow || v.tiOn;
}

// The core refused the field's input for good: the field lets go.
void dropSearch(View& v)
{
    v.focusSearch = nullptr;
    v.tiFor = nullptr;
    v.tiRefusedAt = 0;
    v.tiRetried = false;
    H->canvasInvalidate(v.canvas);
}

// Begins, moves or ends the core's text input to match focusSearch (after every key, click, focus change and timer tick).
void syncTextInput(View& v)
{
    if (!v.canvas || !viewAlive(&v)) return;
    if (v.focusSearch && !g_dying && !searchShown(v, v.focusSearch)) {   // its card went, folded or shows Quick Controls
        v.focusSearch = nullptr;
        H->canvasInvalidate(v.canvas);
    }
    if (!textInputApi() || v.isWindow) return;
    bool want = v.focusSearch && v.cv.count(v.focusSearch) && !g_dying;
    if (!want) {
        if (v.tiOn || v.tiFor) {
            v.tiOn = false;
            v.tiFor = nullptr;
            H->canvasTextInput(v.canvas, 0, nullptr);
        }
        return;
    }
    CuRect caret{};
    bool haveCaret = searchCaretRect(v, caret);
    bool moved = v.tiFor != v.focusSearch || (haveCaret && (caret.x != v.tiCaret.x || caret.y != v.tiCaret.y || caret.h != v.tiCaret.h));
    if (!moved && v.tiOn) return;
    // A refused begin is asked once more within the handoff window (kTiRetryMs .. kTiGiveUpMs), never later: a late
    // retry would take the keys from Cubase long after the click. Then the field lets go (no caret, shortcuts live).
    constexpr ULONGLONG kTiRetryMs = 100, kTiGiveUpMs = 300;
    if (!moved && v.tiRefusedAt) {
        ULONGLONG age = nowMs() - v.tiRefusedAt;
        if (age < kTiRetryMs) return;
        if (v.tiRetried || age > kTiGiveUpMs) { dropSearch(v); return; }
        v.tiRetried = true;
    }
    v.tiFor = v.focusSearch;
    if (haveCaret) v.tiCaret = caret;
    v.tiOn = H->canvasTextInput(v.canvas, 1, haveCaret ? &caret : nullptr) != 0;
    if (v.tiOn) { v.tiRefusedAt = 0; v.tiRetried = false; return; }
    if (!v.tiRefusedAt) v.tiRefusedAt = nowMs();
    if (v.tiRetried || !H->canvasVisible(v.canvas)) dropSearch(v);
}

void focusSearchField(View& v, CuInsert ins, size_t at)
{
    v.focusSearch = ins;
    v.caret = v.selAnchor = std::min(at, v.cv[ins].search.size());
    v.caretT0 = nowMs();
    H->canvasFocus(v.canvas);
    v.tiFor = nullptr;                   // a click in the field always asks the core again
    v.tiRefusedAt = 0;
    v.tiRetried = false;
    syncTextInput(v);
}

// The field loses its caret before a press opens or starts anything (a menu, a selector, a drag): the core's text input
// ends first, so nothing runs while the field still takes the keys.
void leaveSearch(View& v)
{
    if (!v.focusSearch) return;
    v.focusSearch = nullptr;
    syncTextInput(v);
}

void markListBar(View& v, int it)
{
    int ci = isTile(it) ? -1 : cardOf(it);
    if (ci >= 0) v.cv[M.cards[ci].insert].barUsed = nowMs();
}

void openSelector(CuTrack track, int pos)
{
    if (!canAdd() || !track) return;
    int rc = H->insertOpenSelector(track, pos);
    if (rc < 0) H->log(H, CU_LOG_WARN, "plug-in selector for slot %d: %d", pos + 1, rc);
}

// ---- Quick Controls: what a press does ---------------------------------------------------------------
// Knob drag and value-line drag change the destination parameter through the same begin / perform / end edit path the
// parameter list uses (automation-correct); nothing writes the QC value itself.
void qcStartEdit(View& v, Card& card, int slot, int part, bool dbl, CuPoint pos, int modifiers)
{
    const CuQcSlot& s = card.qc[slot];
    if (!s.assigned || !s.paramKnown || !card.active) return;
    Param* p = findParam(card.insert, s.paramId);
    if (!p || p->readOnly) return;
    p->value = H->paramGet(card.insert, p->info.id);
    endDrag(v);
    if (s.style == 1 && part == QH_KNOB) { oneShotEdit(v.canvas, card, *p, p->value > .5 ? 0.0 : 1.0); return; }
    if (dbl) { oneShotEdit(v.canvas, card, *p, p->info.defaultNormalized); return; }
    v.drag.on = true;
    v.drag.began = false;
    v.drag.insert = card.insert;
    v.drag.paramId = p->info.id;
    v.drag.start = pos.y;
    v.drag.lastY = pos.y;
    v.drag.startValue = p->value;
    v.drag.curValue = p->value;
    v.drag.shift = (modifiers & CU_MOD_SHIFT) != 0;
    H->canvasCaptureMouse(v.canvas, 1);
}

void qcPress(View& v, Card& card, const QcHit& h, CuPoint pos, bool dbl, const CuRect& anchor, int modifiers)
{
    CuInsert ins = card.insert;
    auto& ui = M.qcUi[ins];
    switch (h.part) {
    case QH_LEARN:
        setLearn(ins, !ui.learning, "Learn button");
        if (ui.learning) H->canvasFocus(v.canvas);   // so Esc reaches us
        break;
    case QH_DEFAULTS: {
        if (!(card.qcFlags & CU_QC_FLAG_HAS_DEFAULTS)) break;
        setLearn(ins, false, "get defaults");   // Cubase turns learn off as well
        int rc = H->insertQcGetDefaults(ins);
        H->log(H, rc == 0 ? CU_LOG_INFO : CU_LOG_WARN, "QC get defaults: insert %p: %s", (void*)ins, rc == 0 ? "ok" : "failed");
        refreshQcOf(ins);
        break;
    }
    case QH_REMOVE:
        openConfirm(v, ins, anchor);
        break;
    case QH_NAME:
        ui.sel = h.slot;
        if (v.dd.open && v.dd.ins == ins && v.dd.slot == h.slot) closeDropdown(v);
        else openDropdown(v, card, h.slot, h.box);
        break;
    case QH_SLOT:
        ui.sel = h.slot;
        break;
    case QH_KNOB:
    case QH_VALUE: {
        ui.sel = h.slot;
        const CuQcSlot& qs = card.qc[h.slot];
        Param* dp = (qs.assigned && qs.paramKnown && qs.style == 3 && h.part == QH_KNOB && card.active) ? findParam(ins, qs.paramId) : nullptr;
        if (dp && !dp->readOnly && dp->info.stepCount > 0) {     // a discrete slot's button lists its steps
            if (v.dd.open && v.dd.ins == ins && v.dd.slot == h.slot && v.dd.values) closeDropdown(v);
            else openValueDropdown(v, card, h.slot, *dp, h.box);
            break;
        }
        qcStartEdit(v, card, h.slot, h.part, dbl, pos, modifiers);
        break;
    }
    }
    H->canvasInvalidate(v.canvas);
}

void setViewMode(View& v, Card& card, int mode)
{
    M.viewMode[card.insert] = mode;
    closeDropdown(v);
    if (mode == 2) {
        setLearn(card.insert, false, "switched to the list");
        ensureCardParams(v.canvas, card, /*wantSize=*/true);
    }
    v.focusSearch = nullptr;
    H->log(H, CU_LOG_INFO, "card %p view: %s", (void*)card.insert, mode == 1 ? "Quick Controls" : "parameter list");
    invalidateAll();
}

// The drawer under the top bar is one of: nothing, the QC strip, Cubase's Modulations view (as in Cubase's plug-in window).
void toggleModDrawer(View& v, CuInsert ins)
{
    auto it = v.embeds.find(ins);
    if (it == v.embeds.end() || !modDrawerApi()) return;
    bool on = !it->second.modDrawer;
    it->second.modDrawer = on;
    if (on) { M.modOpen.insert(ins); it->second.qcStrip = false; M.stripOpen.erase(ins); }
    else { M.modOpen.erase(ins); closeModDrawerOf(ins); }
    closeDropdown(v);
    H->log(H, CU_LOG_INFO, "Modulations drawer %s: insert %p", on ? "open" : "closed", (void*)ins);
    syncEmbeds(v);
    if (viewAlive(&v)) H->canvasInvalidate(v.canvas);
}

void toggleStrip(View& v, CuInsert ins)
{
    auto it = v.embeds.find(ins);
    if (it == v.embeds.end()) return;
    it->second.qcStrip = !it->second.qcStrip;
    if (it->second.qcStrip) {
        M.stripOpen.insert(ins);
        it->second.modDrawer = false;           // one drawer at a time
        M.modOpen.erase(ins);
        closeModDrawerOf(ins);
    } else {
        M.stripOpen.erase(ins);
    }
    closeDropdown(v);
    refreshQcOf(ins);
    H->log(H, CU_LOG_INFO, "QC strip %s: insert %p", it->second.qcStrip ? "open" : "closed", (void*)ins);
    syncEmbeds(v);
    if (viewAlive(&v)) H->canvasInvalidate(v.canvas);
}

// A click on a card's name: plain = only this card, Ctrl = add / remove it, Shift = every card from the anchor to it.
void selectByName(CuInsert ins, int modifiers)
{
    int to = cardIndex(ins), from = M.selAnchor ? cardIndex(M.selAnchor) : -1;
    if (to < 0) return;
    if ((modifiers & CU_MOD_SHIFT) && from >= 0 && M.cards[from].row == M.cards[to].row) {   // a range is within one row
        M.selected.clear();
        for (int i = std::min(from, to); i <= std::max(from, to); ++i) M.selected.insert(M.cards[i].insert);
        return;                                   // the anchor stays, as in a list
    }
    if (modifiers & CU_MOD_CTRL) {
        if (!M.selected.erase(ins)) M.selected.insert(ins);
    } else {
        M.selected.clear();
        M.selected.insert(ins);
    }
    M.selAnchor = ins;
}

// The cards a power / bypass / fold button acts on: the whole selection when the card is in one of 2 or more, else the card.
std::vector<CuInsert> groupOf(CuInsert ins)
{
    if (M.selected.size() >= 2 && M.selected.count(ins)) return std::vector<CuInsert>(M.selected.begin(), M.selected.end());
    return { ins };
}


void pressButton(View& v, const RowEntry& re, int btn, CuPoint pos, int modifiers)
{
    if (btn == BTN_ADD) { openSelector(M.rows[M.items[re.itemIdx].row].track, M.items[re.itemIdx].first); return; }
    Card& card = M.cards[re.cardIdx];
    CardView& cv = v.cv[card.insert];
    switch (btn) {
    case BTN_ACTIVE: {
        bool nv = !card.active;
        for (CuInsert ins : groupOf(card.insert)) {
            int i = cardIndex(ins);
            if (i >= 0 && M.cards[i].active != nv) { H->setInsertActive(ins, nv); M.cards[i].active = nv; }
        }
        break;
    }
    case BTN_BYPASS: {
        bool nv = !card.bypassed;
        for (CuInsert ins : groupOf(card.insert)) {
            int i = cardIndex(ins);
            if (i >= 0 && M.cards[i].bypassed != nv) { H->setInsertBypassed(ins, nv); M.cards[i].bypassed = nv; }
        }
        break;
    }
    case BTN_SELECT: openSelector(card.track, card.pos); break;
    case BTN_FOLD:
    case BTN_UNFOLD:
        v.noDoubleUntil = nowMs() + GetDoubleClickTime();
        for (CuInsert ins : groupOf(card.insert)) setFolded(ins, btn == BTN_FOLD);
        break;
    case BTN_NAME:
    case BTN_STRIP_NAME: selectByName(card.insert, modifiers); break;
    case BTN_EDITOR:
        if ((modifiers & CU_MOD_CTRL) && embedApi()) {
            if (isEmbedded(v, card.insert)) closeEmbedExplicit(v, card.insert);   // a folded card keeps its GUI beside the strip
            else openEmbed(v, card.insert, /*fromReembed=*/false, /*savedWasOpen=*/false);
        } else if (editorApi()) {
            // Normal click on e: toggles Cubase's own floating window.
            // If embedded, card.editorShown is false so this opens Cubase's window (core detaches embed first).
            bool wantShow = !card.editorShown;
            card.editorShown = wantShow;
            H->showInsertEditor(card.insert, wantShow ? 1 : 0);
        } else {
            H->openInsertEditor(card.insert);
        }
        break;
    case BTN_VIEW_QC:   setViewMode(v, card, 1); break;
    case BTN_VIEW_LIST: setViewMode(v, card, 2); break;
    case BTN_CLEAR:  cv.search.clear(); cv.scroll = 0; focusSearchField(v, card.insert, 0); break;
    case BTN_SEARCH:
        focusSearchField(v, card.insert, caretAt(v.canvas, cv.search, pos.x - searchText(entryScreenRect(v, re)).x));
        break;
    }
}

void toggleSettingsMenuRow(View& v, int row)
{
    auto ids = settingsMenuIds();
    if (row < 0 || row >= (int)ids.size()) return;
    switch (ids[row]) {
    case SM_REEMBED_TRACK: S.reembedOnTrackSwitch = !S.reembedOnTrackSwitch; saveBoolSetting(kSetReembedTrack, S.reembedOnTrackSwitch); break;
    case SM_REEMBED_TAB:   S.reembedOnTabSwitch   = !S.reembedOnTabSwitch;   saveBoolSetting(kSetReembedTab, S.reembedOnTabSwitch); break;
    case SM_REOPEN_WIN:    S.reopenCubaseWindow   = !S.reopenCubaseWindow;   saveBoolSetting(kSetReopenWin, S.reopenCubaseWindow); break;
    case SM_DEFAULT_QC:
    case SM_DEFAULT_LIST: {
        bool qc = ids[row] == SM_DEFAULT_QC;
        if (S.defaultQc != qc) {
            S.defaultQc = qc;
            saveDefaultView(qc);
            applyDefaultView();         // cards that follow the default change view: a learn on one that goes back to the list ends
        }
        break;
    }
    case SM_ALWAYS_ON_TOP:
        S.alwaysOnTop = !S.alwaysOnTop;
        saveBoolSetting(kSetAlwaysOnTop, S.alwaysOnTop);
        applyAlwaysOnTop();
        break;
    }
    H->canvasInvalidate(v.canvas);
}

void setSettingsOpen(View& v, bool open)
{
    if (v.settingsOpen == open) return;
    if (open) {
        loadSettings();
        if (tooltipApi()) H->canvasSetTooltip(v.canvas, nullptr, nullptr);
    }
    v.settingsOpen = open;
    v.hoverMenuRow = -1;
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
}

void closeRowMenu(View& v)
{
    if (!v.rm.open) return;
    v.rm = {};
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
}

// The header's menu (slot < 0) or the menu of slot `slot` of the row's drawer.
void openRowMenu(View& v, int rowIdx, CuPoint at, int slot = -1)
{
    if (rowIdx < 0 || rowIdx >= (int)M.rows.size()) return;
    if (v.settingsOpen) setSettingsOpen(v, false);
    if (tooltipApi()) H->canvasSetTooltip(v.canvas, nullptr, nullptr);
    v.rm.open = true;
    v.rm.slotMenu = slot >= 0;
    v.rm.slot = slot;
    v.rm.rowId = M.rows[rowIdx].id;
    v.rm.rect = rowMenuRectAt(v, rowMenuItems(v), at);
    v.rm.hot = rowMenuItemAt(v, at);
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
}

// "Delete row" does what the header's x does; "Quick Controls" what its QC button does; "Learn" and "Clear" act on the slot.
void rowMenuActivate(View& v, int k)
{
    std::vector<MenuItem> items = rowMenuItems(v);
    int id = v.rm.rowId, slot = v.rm.slot;
    closeRowMenu(v);
    int ri = rowIndexOfId(id);
    if (ri < 0 || k < 0 || k >= (int)items.size() || !items[k].on) return;
    switch (items[k].id) {
    case MI_DELETE:
        closeRow(ri);
        rebuildModel(modelCanvas(), /*allowEmbedSync=*/true);
        break;
    case MI_QC:
        setTqcOpen(ri, !M.rows[ri].qcOpen, "the row menu");
        break;
    case MI_MOD_BELOW:
        setModBelow(ri, !M.rows[ri].modBelow, "the row menu");
        break;
    case MI_LEARN:
        tqcLearn(M.rows[ri], items[k].tick ? -1 : slot, "the slot menu");
        break;
    case MI_CLEAR:
        tqcClear(M.rows[ri], slot);
        break;
    }
}

void paintRowMenu(const View& v)
{
    if (!v.rm.open) return;
    CuCanvas c = v.canvas;
    const CuRect& m = v.rm.rect;
    H->drawFillRect(c, m, col(CU_COL_FIELD), 3.f);
    H->drawStrokeRect(c, m, divider(), 3.f, 1.f);
    std::vector<MenuItem> items = rowMenuItems(v);
    for (int k = 0; k < (int)items.size(); ++k) {
        bool on = items[k].on, hot = on && v.rm.hot == k;
        CuRect it = rowMenuItemRect(m, k);
        if (hot) H->drawFillRect(c, it, selection(), 2.f);
        CuColor tc = hot ? cuOverlay(selection(), fg(), .80f) : on ? col(CU_COL_TEXT) : col(CU_COL_TEXT_DIM);
        if (items[k].tick) H->drawIcon(c, { m.x + 6, it.y, 16, kMenuRowH }, H->iconGlyph("checkmarkIcon"), tc, 12);
        H->drawText(c, { m.x + 26, it.y, std::max(0.f, m.w - 36), kMenuRowH }, items[k].label.c_str(), CU_FONT_LABEL, tc, CU_ALIGN_LEFT);
    }
}

// A press in a row's track Quick Controls drawer.
void tqcPress(View& v, int ri, const QcHit& h, CuPoint pos, bool dbl, int modifiers)
{
    if (ri < 0 || ri >= (int)M.rows.size()) return;
    Row& r = M.rows[ri];
    bool learning = (r.qcFlags & CU_TRACK_QC_FLAG_LEARNING) != 0;
    switch (h.part) {
    case QH_LEARN:                         // the Inspector's Learn: into the selected slot
        if (!dbl && r.qcOk) tqcLearn(r, learning ? -1 : r.qcSel, "Learn button");
        break;
    case QH_REMOVE:                        // Clear all, asked first as Cubase does
        if (!dbl && r.qcOk) openConfirm(v, nullptr, h.box, r.track);
        break;
    case QH_DEFAULTS:                      // the plug-in's factory 8 (Cubase asks nothing and keeps no undo)
        if (!dbl && r.qcOk && r.qcDefaults) tqcHeaderSet(r, "resetToDefault", 1, "Get Default QCs button");
        break;
    case QH_ACTIVE:                        // Quick Controls on / off: one global value, every drawer and the Inspector follow
        if (!dbl && r.qcOk && r.qcActOk) tqcHeaderSet(r, "QCActive", r.qcActive ? 0 : 1, "Quick Controls on/off button");
        break;
    case QH_READ_ALL:
        if (!dbl && r.qcOk && r.qcHdrOk) tqcHeaderSet(r, "QCReadAll", r.qcReadAll ? 0 : 1, "Read all button");
        break;
    case QH_WRITE_ALL:
        if (!dbl && r.qcOk && r.qcHdrOk) tqcHeaderSet(r, "QCWriteAll", r.qcWriteAll ? 0 : 1, "Write all button");
        break;
    case QH_SLOT:
        if (dbl || h.slot < 0) break;
        if (!r.qc[h.slot].assigned)        // the plus: learn into it (pressed again while it learns: off)
            tqcLearn(r, learning && r.qc[h.slot].learning ? -1 : h.slot, "the empty slot");
        else if (learning && !r.qc[h.slot].learning)
            tqcLearn(r, h.slot, "a slot chosen while learning");
        else
            r.qcSel = h.slot;
        break;
    case QH_NAME:                          // the slot's menu: Learn, Clear
        if (dbl || h.slot < 0) break;
        if (!learning) r.qcSel = h.slot;
        openRowMenu(v, ri, { h.box.x, h.box.y + h.box.h }, h.slot);
        break;
    case QH_KNOB:
    case QH_VALUE:
        tqcStartEdit(v, ri, h.slot, pos, modifiers);
        break;
    }
    invalidateAll();
}

void updateHover(View& v, CuPoint pos)
{
    if (v.rm.open) {                       // the row menu is modal: nothing else is hot
        int hot = rowMenuItemAt(v, pos);
        if (hot != v.rm.hot) { v.rm.hot = hot; H->canvasInvalidate(v.canvas); }
        return;
    }
    bool sbHot = hasSettingsBtn(v) && inside(settingsBtnRect(v), pos);
    bool wbHot = !sbHot && hasWindowBtn(v) && inside(windowBtnRect(v), pos);
    bool phHot = !ownsEmbeds(v) && !v.settingsOpen && inside(placeholderRects(v).btn, pos);
    bool phIconHot = !ownsEmbeds(v) && !v.settingsOpen && !sbHot && !wbHot && inside(placeholderRects(v).icon, pos);
    int menuRow = hitSettingsMenu(v, pos);
    bool inMenu = v.settingsOpen && inside(settingsMenuRect(v), pos);

    int hbar = (sbHot || inMenu) ? HBAR_NONE : hitHBar(v, pos);
    bool divHot = !sbHot && !wbHot && !inMenu && !hbar && ownsEmbeds(v) && hitDivider(v, pos);
    int hdr = -1, rvbar = VBAR_NONE, tqcRow = -1;
    bool hdrClose = false, hdrQc = false, hdrMod = false, addHot = false;
    QcHit tqcHit;
    if (!sbHot && !wbHot && !inMenu && ownsEmbeds(v)) {
        if (!hitHeader(v, pos, hdr, hdrClose, &hdrQc, &hdrMod)) hdr = -1;
        addHot = hdr < 0 && hitAddBtn(v, pos);
        if (!hbar) rvbar = hitRowsVBar(v, pos);
        if (hdr < 0 && !addHot && !hbar && rvbar == VBAR_NONE && !hitTqc(v, pos, tqcRow, tqcHit)) tqcRow = -1;
    }
    int it = -1, row = -1, btn = BTN_NONE;
    CuInsert emb = nullptr;
    int embBtn = EBTN_NONE, embVBar = VBAR_NONE;
    std::string tipText;
    CuRect tipAnchor{};
    QcHit qh;
    CuInsert qhIns = nullptr;
    CuRect qhRect{};

    RowEntry re{};
    if (sbHot) {
        tipText = T("Insert Rack Settings", "Insert Rack 设置");
        tipAnchor = settingsBtnRect(v);
    } else if (wbHot) {
        tipText = v.isWindow ? std::string(T("Bring back to the Lower Zone", "放回下区")) : trCubase("Open in Separate Window", "在独立窗口中打开");
        tipAnchor = windowBtnRect(v);
    } else if (phIconHot) {
        tipText = T("Bring the Insert Rack window to the front", "把 Insert Rack 窗口置于最前");
        tipAnchor = placeholderRects(v).icon;
    } else if (tqcRow >= 0) {
        const Row& tr = M.rows[tqcRow];
        if (tqcHit.part == QH_ACTIVE) tipText = trCubase("Quick Controls on/off", "快速控制开/关");
        else if (tqcHit.part == QH_LEARN) tipText = trCubase("QC Learn Mode", "QC 学习模式");
        else if (tqcHit.part == QH_DEFAULTS) tipText = trCubase("Get Default QCs from Plug-in", "从插件取回默认 QC");
        else if (tqcHit.part == QH_REMOVE) tipText = trRemoveAllQc();
        else if (tqcHit.part == QH_READ_ALL) tipText = trCubase("Read Automation", "读取自动化");
        else if (tqcHit.part == QH_WRITE_ALL) tipText = trCubase("Write Automation", "写入自动化");
        else if (tqcHit.slot >= 0 && tr.qcOk) {
            const CuTrackQcSlot& ts = tr.qc[tqcHit.slot];
            if (!ts.assigned) tipText = T("Learn: touch a parameter of the track", "学习：触碰这条轨道的一个参数");
            else {                         // what it drives: the insert or the channel, the parameter, its value
                tipText = ts.target[0] ? std::string(ts.target) + ": " + ts.name : std::string(ts.name);
                tipText += std::string("\n") + ts.value;
            }
        }
        Layout L = buildLayout(v);
        for (const Drawer& d : L.drawers)
            if (d.row == tqcRow) {
                TqcBtn btns[6];
                int nb = tqcButtons(tr, d.rect, btns);
                tipAnchor = tqcHit.slot >= 0 ? tqcCell(d.rect, tqcHit.slot).cell : d.rect;
                for (int k = 0; k < nb; ++k)
                    if (btns[k].part == tqcHit.part) tipAnchor = btns[k].r;
            }
    } else if (hdr >= 0) {
        const Row& hr = M.rows[hdr];
        if (hdrMod) {
            tipText = hr.modBelow ? T("Show the track's modulators beside the inserts", "把轨道的调制器显示在插入效果旁边")
                                  : T("Show the track's modulators in a row below the inserts", "把轨道的调制器显示在插入效果下面一行");
            Layout L = buildLayout(v);
            for (const Band& b : L.bands) if (b.row == hdr) tipAnchor = headerModRect(headerRect(b));
        } else if (hdrQc) {
            tipText = T("Show / hide the track's Quick Controls", "显示/隐藏轨道的快速控制");
            Layout L = buildLayout(v);
            for (const Band& b : L.bands) if (b.row == hdr) tipAnchor = headerQcRect(headerRect(b));
        } else if (hdrClose) {
            tipText = T("Delete row", "删除行");
            Layout L = buildLayout(v);
            for (const Band& b : L.bands) if (b.row == hdr) tipAnchor = headerCloseRect(headerRect(b));
        } else {
            std::string head = hr.track ? hr.trackName : std::string(T("No track", "无轨道"));
            head += "\n";
            head += hr.id == M.followId ? T("Follows the selected track in Cubase", "跟随 Cubase 里选中的轨道")
                                        : T("Click: follow the selected track in Cubase here", "点击：让 Cubase 里选中的轨道跟到这一行");
            tipText = head;
            Layout L = buildLayout(v);
            for (const Band& b : L.bands) if (b.row == hdr) tipAnchor = headerRect(b);
        }
    } else if (addHot) {
        tipText = T("Add a row for the selected track", "为选中的轨道添加一行");
        tipAnchor = buildLayout(v).addBtn;
    } else if (!inMenu && !hbar && rvbar == VBAR_NONE && hitRowEntry(v, pos, re)) {
        CuRect sr = entryScreenRect(v, re);
        if (re.kind == RowKind::Note) {
            // nothing to press: the GUI is open in another row
        } else if (re.kind == RowKind::Embed) {
            emb = re.insert;
            auto eit = v.embeds.find(re.insert);
            if (eit != v.embeds.end()) {
                embBtn = hitEmbedTopButton(sr, eit->second, pos);
                if (embBtn != EBTN_NONE) {
                    tipText = embedTopTooltip(eit->second, embBtn);
                    tipAnchor = embedTopButtonRect(embedTopBarLayout(sr, eit->second), embBtn);
                }
            }
            if (!embBtn && eit != v.embeds.end() && stripOn(eit->second)) {
                CuRect st = stripRect(sr);
                if (inside(st, pos)) { qh = hitQcStrip(st, pos); qhIns = re.insert; qhRect = st; }
            }
            if (!embBtn && qh.part == QH_NONE) embVBar = hitEmbedVBar(v, re, pos);
        } else if (re.kind == RowKind::Divider) {
            tipText = T("Modulators\nDrag to resize, double-click to reset", "调制器\n拖动调整宽度，双击恢复默认");
            tipAnchor = sr;
        } else {
            it = re.itemIdx;
            btn = hitCardButton(v, re, pos, &qh);
            if (btn == BTN_QC) { qhIns = M.cards[re.cardIdx].insert; qhRect = sr; }
            row = (btn || re.kind == RowKind::Tile || cardQc(M.cards[re.cardIdx])) ? -1 : rowAt(v, re.cardIdx, sr, pos);
            bool folded = re.kind == RowKind::Card && isFolded(M.cards[re.cardIdx]);
            if (btn == BTN_ADD) {
                tipText = trCubase("Add Plug-in", "添加插件");
                tipAnchor = tileCell(sr);
            } else if (btn == BTN_ACTIVE) {
                tipText = trCubase("Activate Effect", "激活效果");
                tipAnchor = folded ? stripActiveBtn(sr) : activeBtn(sr);
            } else if (btn == BTN_BYPASS) {
                tipText = trCubase("Bypass Effect", "旁通效果");
                tipAnchor = folded ? stripBypassBtn(sr) : bypassBtn(sr);
            } else if (btn == BTN_FOLD) {
                tipText = T("Fold card", "折叠卡片");
                tipAnchor = foldBtn(sr);
            } else if (btn == BTN_UNFOLD) {
                tipText = T("Unfold card", "展开卡片");
                tipAnchor = stripFoldBtn(sr);
            } else if (btn == BTN_STRIP_NAME) {      // the name can be cut short in the strip: the tip has all of it
                tipText = std::to_string(M.cards[re.cardIdx].pos + 1) + ": " + M.cards[re.cardIdx].name;
                tipAnchor = stripNameRect(sr);
            } else if (btn == BTN_EDITOR) {
                tipText = trCubase("Open/Close Insert Effect Editor", "打开/关闭 插入效果编辑器");
                tipAnchor = folded ? stripEditorBtn(sr) : editorBtn(sr);
            } else if (btn == BTN_SELECT) {
                tipText = trCubase("Add Plug-in", "添加插件");
                tipAnchor = folded ? stripSelectBtn(sr) : selectBtn(sr);
            } else if (btn == BTN_VIEW_QC) {
                tipText = T("Show the Quick Controls", "显示快速控制");
                tipAnchor = segQcRect(sr);
            } else if (btn == BTN_VIEW_LIST) {
                tipText = T("Show the parameter list", "显示参数列表");
                tipAnchor = segListRect(sr);
            }
        }
        if (qh.part == QH_LEARN) tipText = trCubase("QC Learn Mode", "QC 学习模式");
        else if (qh.part == QH_DEFAULTS) tipText = trCubase("Get Default QCs from Plug-in", "从插件取回默认 QC");
        else if (qh.part == QH_REMOVE) tipText = trRemoveAllQc();
        if (qh.part == QH_LEARN || qh.part == QH_DEFAULTS || qh.part == QH_REMOVE)
            tipAnchor = qh.strip ? stripBtn(qhRect, qh.part == QH_LEARN ? 0 : qh.part == QH_DEFAULTS ? 1 : 2)
                                 : qcToolBtn(qhRect, qh.part == QH_LEARN ? 0 : qh.part == QH_DEFAULTS ? 1 : 2);
    }

    bool dirty = false;
    if (sbHot != v.hoverSettingsBtn) { v.hoverSettingsBtn = sbHot; dirty = true; }
    if (wbHot != v.hoverWindowBtn) { v.hoverWindowBtn = wbHot; dirty = true; }
    if (phHot != v.hoverPlaceholderBtn) { v.hoverPlaceholderBtn = phHot; dirty = true; }
    if (phIconHot != v.hoverPlaceholderIcon) { v.hoverPlaceholderIcon = phIconHot; dirty = true; }
    if (menuRow != v.hoverMenuRow) { v.hoverMenuRow = menuRow; dirty = true; }
    if (hbar != v.hoverHBar) { v.hoverHBar = hbar; dirty = true; }
    if (divHot != v.hoverDivider) { v.hoverDivider = divHot; dirty = true; }
    if (hdr != v.hoverHdr || hdrClose != v.hoverHdrClose || hdrQc != v.hoverHdrQc || hdrMod != v.hoverHdrMod) {
        v.hoverHdr = hdr; v.hoverHdrClose = hdrClose; v.hoverHdrQc = hdrQc; v.hoverHdrMod = hdrMod;
        dirty = true;
    }
    if (tqcRow != v.hoverTqcRow || !(tqcHit == v.hoverTqc)) { v.hoverTqcRow = tqcRow; v.hoverTqc = tqcHit; dirty = true; }
    if (addHot != v.hoverAdd) { v.hoverAdd = addHot; dirty = true; }
    if (rvbar != v.hoverRowsVBar) { v.hoverRowsVBar = rvbar; dirty = true; }
    if (emb != v.hoverEmbed || embBtn != v.hoverEmbedBtn || embVBar != v.hoverEmbedVBar) {
        v.hoverEmbed = emb; v.hoverEmbedBtn = embBtn; v.hoverEmbedVBar = embVBar;
        dirty = true;
    }
    if (qhIns != v.hoverQcIns || !(qh == v.hoverQc)) { v.hoverQcIns = qhIns; v.hoverQc = qh; dirty = true; }
    if (it != v.hoverItem || row != v.hoverRow || btn != v.hoverBtn) {
        if (v.hoverBtn == BTN_VSCROLL) markListBar(v, v.hoverItem);
        v.hoverItem = it; v.hoverRow = row; v.hoverBtn = btn;
        dirty = true;
    }
    if (dirty) H->canvasInvalidate(v.canvas);

    if (tooltipApi()) {
        if (!tipText.empty() && !v.settingsOpen)
            H->canvasSetTooltip(v.canvas, tipText.c_str(), &tipAnchor);
        else
            H->canvasSetTooltip(v.canvas, nullptr, nullptr);
    }

    bool editable = row >= 0 && !M.cards[cardOf(it)].params[row].readOnly;
    int grip = (sbHot || inMenu) ? EGRIP_NONE : hitEmbedGrip(v, pos, nullptr);
    int cur = 0;
    if (divHot) cur = 4;                                  // the size-we cursor of the embed's right edge
    else if (grip == EGRIP_CORNER) cur = 5;
    else if (grip == EGRIP_RIGHT) cur = 4;
    else if (grip == EGRIP_BOTTOM) cur = 3;
    else if (sbHot || wbHot || phHot || phIconHot || menuRow >= 0 || isEmbedTopClickable(embBtn) || hdr >= 0 || addHot || rvbar != VBAR_NONE) cur = 1;
    else if (tqcRow >= 0) cur = (tqcHit.part == QH_KNOB || tqcHit.part == QH_VALUE) ? 3
                              : (tqcHit.part == QH_NONE || (tqcHit.part == QH_SLOT && M.rows[tqcRow].qc[tqcHit.slot].assigned)) ? 0 : 1;
    else if (btn == BTN_SEARCH) cur = 2;
    else if (btn == BTN_VSCROLL) cur = 0;
    else if (qh.part == QH_KNOB || qh.part == QH_VALUE) cur = 3;
    else if (qh.part == QH_SLOT) cur = 0;
    else if (qh.part != QH_NONE) cur = 1;
    else if (btn) cur = 1;
    else if (editable) cur = 3;
    H->canvasSetCursor(v.canvas, cur);
}

// ---- the modulators' divider ---------------------------------------------------------------------------------------
// Dragging moves the divider: the inserts' side gets the width, the modulators' side the rest (each side scrolls on its own when its cards
// do not fit). The layout keeps both sides at their minimum width; the width kept is the one it allowed.
void dragDivider(View& v, CuPoint pos)
{
    Layout L0 = buildLayout(v);
    if (!L0.split) { endDrag(v); return; }
    S.splitW = std::max(kMinInsW, pos.x - v.drag.dividerGrab - kModDivGap - rowsInset());
    Layout L = buildLayout(v);
    S.splitW = std::max(kMinInsW, L.aRight - rowsInset());     // what the layout allowed
    clampHScroll(v);
    H->canvasSetCursor(v.canvas, 4);
    syncEmbedBounds(v);
    // A bar that comes or goes changes the height the cards have: the embeds are fitted again (fitEmbeds waits for the button to go up).
    if (L.hasH != L0.hasH) v.syncDeferred = true;
}

// ---- middle-button drag: pan like the hand tool ----------------------------------------------------
// Over a plug-in's own GUI the plug-in's window gets the middle button itself (it is a child window above the canvas, the
// canvas never sees it); over our own surfaces and hosted Modulators panels (core forwards middle-button press) it pans.
void startPan(View& v, CuPoint pos)
{
    closeDropdown(v);
    if (v.settingsOpen) setSettingsOpen(v, false);
    if (v.rm.open) closeRowMenu(v);
    endDrag(v);
    Pan pn;
    pn.on = true;
    pn.start = pos;
    pn.hscroll0 = v.hscroll;
    pn.vscroll0 = v.vscroll;
    RowEntry re{};
    if (hitRowEntry(v, pos, re)) {
        if (re.kind == RowKind::Card) {
            Card& card = M.cards[re.cardIdx];
            if (!isFolded(card) && !cardQc(card)) {
                CardView& cv = cardView(v, re.cardIdx);
                CuRect lr = listRect(entryScreenRect(v, re));
                if (!cv.visible.empty() && inside(lr, pos) && cv.visible.size() * kRowH > lr.h + 0.5f) {
                    pn.listIns = card.insert;
                    pn.listScroll0 = cv.scroll;
                }
            }
        } else if (re.kind == RowKind::Embed && re.needVBar) {
            auto eit = v.embeds.find(re.insert);
            if (eit != v.embeds.end()) {
                pn.embedIns = re.insert;
                pn.embedScroll0 = eit->second.innerScrollY;
            }
        }
    }
    v.pan = pn;
    H->canvasCaptureMouse(v.canvas, 1);
    H->canvasSetCursor(v.canvas, 1);    // the hand (Cubase's own grabbing-hand cursor is a resource of its own: not reachable)
    H->canvasInvalidate(v.canvas);
}

void panTo(View& v, CuPoint pos)
{
    Pan& pn = v.pan;
    v.hscroll = std::clamp(pn.hscroll0 - (pos.x - pn.start.x), 0.f, buildLayout(v).hmax);
    if (!pn.listIns && !pn.embedIns) v.vscroll = std::clamp(pn.vscroll0 - (pos.y - pn.start.y), 0.f, maxVScroll(v));   // up and down move the rows
    if (pn.listIns) {
        int ci = cardIndex(pn.listIns);
        if (ci >= 0) {
            CardView& cv = cardView(v, ci);
            CuRect r = cardRect(v, ci);
            float maxS = std::max(0.f, cv.visible.size() * kRowH - listRect(r).h);
            cv.scroll = std::clamp(pn.listScroll0 - (pos.y - pn.start.y), 0.f, maxS);
            cv.barUsed = nowMs();
        }
    }
    if (pn.embedIns) {
        auto eit = v.embeds.find(pn.embedIns);
        RowEntry re{};
        if (eit != v.embeds.end() && findEmbedEntry(v, pn.embedIns, re)) {
            float maxS = std::max(0.f, eit->second.plugH - re.plugViewH);
            eit->second.innerScrollY = std::clamp(pn.embedScroll0 - (pos.y - pn.start.y), 0.f, maxS);
        }
    }
    syncEmbedBounds(v);
    H->canvasInvalidate(v.canvas);
}

void endPan(View& v)
{
    if (!v.pan.on) return;
    v.pan = {};
    H->canvasCaptureMouse(v.canvas, 0);
    H->canvasSetCursor(v.canvas, 0);
}

void mouseImpl(CuCanvas c, const CuMouseEvent* e)
{
    if (M.dirty) rebuildModel(c, /*allowEmbedSync=*/true);
    View& v = V(c);
    v.activeAt = nowMs();
    switch (e->kind) {
    case CU_MOUSE_CAPTURE_LOST:
        if (v.pan.on) { v.pan = {}; H->canvasSetCursor(c, 0); }       // the capture is gone already: only the hand cursor is left to undo
        endDrag(v);
        H->canvasInvalidate(c);
        return;
    case CU_MOUSE_MOVE: {
        if (v.cf.open) {
            int h = confirmHit(v, e->pos);
            if (h != v.cf.hover) { v.cf.hover = h; H->canvasInvalidate(c); }
            H->canvasSetCursor(c, h ? 1 : 0);
            return;
        }
        if (v.dd.open && !v.drag.on) {
            int k = ddItemAt(v, e->pos);
            if (k != v.dd.hover) { v.dd.hover = k; H->canvasInvalidate(c); }
            H->canvasSetCursor(c, k >= 0 ? 1 : 0);
            return;
        }
        if (v.pan.on) {
            if (!(e->buttons & CU_BUTTON_MIDDLE)) { endPan(v); H->canvasInvalidate(c); return; }   // missed the UP
            panTo(v, e->pos);
            return;
        }
        if (v.drag.on) {
            if (!(e->buttons & CU_BUTTON_LEFT)) { endDrag(v); H->canvasInvalidate(c); return; }   // missed the UP
            if (v.drag.divider) {
                dragDivider(v, e->pos);
                if (!viewAlive(&v)) return;
            } else if (v.drag.hscroll) {
                Layout L = buildLayout(v);
                CuRect tr = hbarThumbTrack(hbarTrack(v, L)), th = hbarThumb(v, L);
                float ratio = L.hmax / std::max(1.f, tr.w - th.w);
                v.hscroll = std::clamp(v.drag.startScroll + (e->pos.x - v.drag.start) * ratio, 0.f, L.hmax);
                syncEmbedBounds(v);
            } else if (v.drag.rowsVScroll) {
                Layout L = buildLayout(v);
                CuRect tr = embedVBarThumbTrack(rowsVBarTrack(L)), th = thumbRect(tr, true, L.areaH, L.totalH, v.vscroll);
                float maxS = std::max(0.f, L.totalH - L.areaH);
                v.vscroll = std::clamp(v.drag.startScroll + (e->pos.y - v.drag.start) * maxS / std::max(1.f, tr.h - th.h), 0.f, maxS);
                syncEmbedBounds(v);
            } else if (v.drag.embedVScroll) {
                auto eit = v.embeds.find(v.drag.insert);
                RowEntry re{};
                if (eit == v.embeds.end() || !findEmbedEntry(v, v.drag.insert, re) || !re.needVBar) {
                    endDrag(v); H->canvasInvalidate(c); return;
                }
                CuRect vb = embedVBarRect(entryScreenRect(v, re), re);
                CuRect tr = embedVBarThumbTrack(vb);
                float maxS = std::max(0.f, eit->second.plugH - re.plugViewH);
                CuRect th = thumbRect(tr, true, re.plugViewH, eit->second.plugH, eit->second.innerScrollY);
                eit->second.innerScrollY = std::clamp(
                    v.drag.startScroll + (e->pos.y - v.drag.start) * maxS / std::max(1.f, tr.h - th.h), 0.f, maxS);
                syncEmbedBounds(v);
            } else if (v.drag.vscroll) {
                int ci = cardIndex(v.drag.insert);
                if (ci < 0) { endDrag(v); H->canvasInvalidate(c); return; }
                CuRect lr = listRect(cardRect(v, ci));
                CardView& cv = cardView(v, ci);
                float total = cv.visible.size() * kRowH, maxS = std::max(0.f, total - lr.h);
                CuRect t = listBar(lr), th = thumbRect(t, true, lr.h, total, cv.scroll);
                cv.scroll = std::clamp(v.drag.startScroll + (e->pos.y - v.drag.start) * maxS / std::max(1.f, t.h - th.h),
                                       0.f, maxS);
                cv.barUsed = nowMs();
            } else if (v.drag.embedGrip) {
                dragEmbedGrip(v, e->pos);
                if (!viewAlive(&v)) return;
            } else if (v.drag.hbarPart || v.drag.embedVBarPart || v.drag.rowsVBarPart) {
            } else if (v.drag.tqc) {           // a track Quick Control: lazy gesture begin + smooth Shift fine-drag re-anchor
                bool curShift = (e->modifiers & CU_MOD_SHIFT) != 0;
                if (v.drag.began && curShift != v.drag.shift) {
                    v.drag.start = v.drag.lastY;
                    v.drag.startValue = v.drag.curValue;
                    v.drag.shift = curShift;
                } else if (!v.drag.began) {
                    v.drag.shift = curShift;
                }
                float range = curShift ? 2000.f : 200.f;
                double nv = std::clamp(v.drag.startValue + (v.drag.start - e->pos.y) / range, 0.0, 1.0);
                if (!v.drag.began) {
                    if (std::fabs(e->pos.y - v.drag.start) < 2.f || std::fabs(nv - v.drag.startValue) <= 1e-6) {
                        return;
                    }
                    flushWheelEdit();
                    if (H->trackQcEdit(v.drag.tqcTrack, v.drag.tqcSlot, CU_QC_EDIT_BEGIN, 0) != 0) {
                        H->log(H, CU_LOG_WARN, "track QC edit: slot %d of track %p refused", v.drag.tqcSlot + 1, (void*)v.drag.tqcTrack);
                        endDrag(v);
                        H->canvasInvalidate(c);
                        return;
                    }
                    v.drag.began = true;
                }
                v.drag.lastY = e->pos.y;
                v.drag.curValue = nv;
                if (H->trackQcEdit(v.drag.tqcTrack, v.drag.tqcSlot, CU_QC_EDIT_PERFORM, nv) == 0)
                    for (Row& r : M.rows)
                        if (r.track == v.drag.tqcTrack) r.qc[v.drag.tqcSlot].normalized = nv;
            } else {
                Card* card = nullptr;
                if (Param* p = findParam(v.drag.insert, v.drag.paramId, &card)) {
                    bool curShift = (e->modifiers & CU_MOD_SHIFT) != 0;
                    if (v.drag.began && curShift != v.drag.shift) {
                        v.drag.start = v.drag.lastY;
                        v.drag.startValue = v.drag.curValue;
                        v.drag.shift = curShift;
                    } else if (!v.drag.began) {
                        v.drag.shift = curShift;
                    }
                    float range = curShift ? 2000.f : 200.f;
                    double raw = std::clamp(v.drag.startValue + (v.drag.start - e->pos.y) / range, 0.0, 1.0);
                    double qv = quantizeParam(*p, raw);
                    if (!v.drag.began) {
                        if (std::fabs(e->pos.y - v.drag.start) < 2.f || qv == p->value) {
                            return;
                        }
                        flushWheelEdit();
                        H->paramBeginEdit(card->insert, v.drag.paramId);
                        v.drag.began = true;
                    }
                    v.drag.lastY = e->pos.y;
                    v.drag.curValue = raw;
                    setParam(c, *card, *p, raw);
                }
            }
            H->canvasInvalidate(c);
            return;
        }
        v.lastPos = e->pos; v.mouseIn = true;
        updateHover(v, e->pos);
        return;
    }
    case CU_MOUSE_LEAVE:
        v.mouseIn = false;
        if (tooltipApi()) H->canvasSetTooltip(c, nullptr, nullptr);
        if (!v.drag.on) {
            if (v.hoverBtn == BTN_VSCROLL) markListBar(v, v.hoverItem);
            v.hoverItem = v.hoverRow = -1; v.hoverBtn = 0; v.hoverHBar = HBAR_NONE; v.hoverDivider = false;
            v.hoverEmbed = nullptr; v.hoverEmbedBtn = EBTN_NONE; v.hoverEmbedVBar = VBAR_NONE;
            v.hoverSettingsBtn = false; v.hoverMenuRow = -1;
            v.hoverWindowBtn = v.hoverPlaceholderBtn = v.hoverPlaceholderIcon = false;
            v.hoverHdr = -1; v.hoverHdrClose = false; v.hoverAdd = false; v.hoverRowsVBar = VBAR_NONE;
            v.hoverHdrQc = v.hoverHdrMod = false; v.hoverTqcRow = -1; v.hoverTqc = {};
            H->canvasInvalidate(c);
        }
        return;
    case CU_MOUSE_DOWN:
    case CU_MOUSE_DOUBLE: {
        if (e->buttons == CU_BUTTON_MIDDLE && e->kind == CU_MOUSE_DOWN && !v.cf.open && !v.drag.on && ownsEmbeds(v)) {
            startPan(v, e->pos);
            return;
        }
        if (v.pan.on) return;       // a left click while the middle button pans must not start a knob edit or any other press
        if (e->kind == CU_MOUSE_DOUBLE && nowMs() < v.noDoubleUntil) return;   // second press of the click that (un)folded a card
        if (e->buttons == CU_BUTTON_RIGHT && e->kind == CU_MOUSE_DOWN) {
            if (v.rm.open) { closeRowMenu(v); return; }
            int hr = -1;
            bool xc = false;
            int dr = -1;
            QcHit th;
            if (!v.cf.open && !v.dd.open && !v.drag.on && ownsEmbeds(v) && hitHeader(v, e->pos, hr, xc)) {
                leaveSearch(v);
                openRowMenu(v, hr, e->pos);
            } else if (!v.cf.open && !v.dd.open && !v.drag.on && hitTqc(v, e->pos, dr, th) && th.slot >= 0 && M.rows[dr].qcOk) {
                leaveSearch(v);
                openRowMenu(v, dr, e->pos, th.slot);   // a drawer slot: Learn, Clear
            }
            return;
        }
        if (e->buttons != CU_BUTTON_LEFT) return;
        if (v.rm.open) {                   // a click anywhere ends the row menu; on an item it does what the item says
            if (e->kind == CU_MOUSE_DOWN) {
                int k = rowMenuItemAt(v, e->pos);
                if (k >= 0) rowMenuActivate(v, k);
                else closeRowMenu(v);
            }
            return;
        }

        // The remove-all question is modal; the name dropdown closes on a click outside it
        if (v.cf.open) {
            if (e->kind == CU_MOUSE_DOWN)
                if (int h = confirmHit(v, e->pos)) confirmAnswer(v, h == 1);
            return;
        }
        if (v.dd.open) {
            if (inside(v.dd.rect, e->pos)) {
                int k = ddItemAt(v, e->pos);
                if (e->kind == CU_MOUSE_DOWN && k >= 0) ddPick(v, k);
            } else {
                closeDropdown(v);
            }
            return;
        }

        // Settings menu & gear button
        if (hasSettingsBtn(v) && inside(settingsBtnRect(v), e->pos)) {
            if (e->kind == CU_MOUSE_DOWN) {
                leaveSearch(v);
                setSettingsOpen(v, !v.settingsOpen);
            }
            return;
        }
        if (hasWindowBtn(v) && inside(windowBtnRect(v), e->pos)) {
            if (e->kind == CU_MOUSE_DOWN) {
                leaveSearch(v);
                if (v.settingsOpen) setSettingsOpen(v, false);
                if (v.isWindow) H->postToUi(H, [](void*) { H->log(H, CU_LOG_INFO, "window: brought back to the Lower Zone"); bringBack(); }, nullptr);   // not while this canvas handles the click: closing destroys it
                else if (windowOpen()) requestCloseWindow();
                else requestOpenWindow(v.canvas);
            }
            return;
        }
        if (v.settingsOpen) {
            int mr = hitSettingsMenu(v, e->pos);
            if (mr >= 0) {
                if (e->kind == CU_MOUSE_DOWN) toggleSettingsMenuRow(v, mr);
                return;
            }
            setSettingsOpen(v, false);
            // Fall through so clicking outside also acts normally if desired, or return cleanly.
            if (inside(settingsMenuRect(v), e->pos)) return;
        }

        if (!ownsEmbeds(v)) {                  // placeholder: its icon and its button are all there is
            if (e->kind == CU_MOUSE_DOWN && inside(placeholderRects(v).icon, e->pos)) placeholderIconClick(v);
            else if (e->kind == CU_MOUSE_DOWN && inside(placeholderRects(v).btn, e->pos)) bringBack();
            return;
        }

        CuInsert gripIns = nullptr;
        if (int grip = hitEmbedGrip(v, e->pos, &gripIns)) {
            leaveSearch(v);
            auto git = v.embeds.find(gripIns);
            if (e->kind == CU_MOUSE_DOWN && git != v.embeds.end()) {
                endDrag(v);
                v.drag.on = true; v.drag.embedGrip = grip; v.drag.insert = gripIns;
                v.drag.start = e->pos.x; v.drag.startY = e->pos.y;
                v.drag.startW = git->second.plugW; v.drag.startH = git->second.plugH;
                H->canvasCaptureMouse(c, 1);
                H->log(H, CU_LOG_INFO, "embed border drag (%s): ins=%p from %.1fx%.1f DIP", grip == EGRIP_CORNER ? "corner" :
                       grip == EGRIP_RIGHT ? "right edge" : "bottom edge", (void*)gripIns, v.drag.startW, v.drag.startH);
            }
            H->canvasInvalidate(c);
            return;
        }

        if (int part = hitHBar(v, e->pos)) {
            leaveSearch(v);
            if (part == HBAR_THUMB && e->kind == CU_MOUSE_DOWN) {
                v.drag = {};
                v.drag.on = true; v.drag.hscroll = true; v.drag.start = e->pos.x; v.drag.startScroll = v.hscroll;
                H->canvasCaptureMouse(c, 1);
            } else if (part == HBAR_LEFT || part == HBAR_RIGHT) {
                stepHScroll(v, part == HBAR_LEFT ? -1 : 1);
                syncEmbedBounds(v);
                if (e->kind == CU_MOUSE_DOWN) {
                    v.drag = {};
                    v.drag.on = true; v.drag.hbarPart = part;
                    H->canvasCaptureMouse(c, 1);
                }
            } else if (part == HBAR_TRACK) {
                Layout L = buildLayout(v);
                CuRect th = hbarThumb(v, L);
                float vw = hbarTrack(v, L).w;
                v.hscroll = std::clamp(v.hscroll + (e->pos.x < th.x ? -vw : vw), 0.f, L.hmax);
                syncEmbedBounds(v);
            }
            H->canvasInvalidate(c);
            return;
        }

        // the rows' vertical scrollbar
        if (int part = hitRowsVBar(v, e->pos)) {
            leaveSearch(v);
            Layout L = buildLayout(v);
            float maxS = std::max(0.f, L.totalH - L.areaH);
            if (part == VBAR_THUMB && e->kind == CU_MOUSE_DOWN) {
                v.drag = {};
                v.drag.on = true; v.drag.rowsVScroll = true; v.drag.start = e->pos.y; v.drag.startScroll = v.vscroll;
                H->canvasCaptureMouse(c, 1);
            } else if (part == VBAR_UP || part == VBAR_DOWN) {
                v.vscroll = std::clamp(v.vscroll + (part == VBAR_UP ? -kRowH * 2 : kRowH * 2), 0.f, maxS);
                syncEmbedBounds(v);
                if (e->kind == CU_MOUSE_DOWN) {
                    v.drag = {};
                    v.drag.on = true; v.drag.rowsVBarPart = part;
                    H->canvasCaptureMouse(c, 1);
                }
            } else if (part == VBAR_TRACK) {
                CuRect th = thumbRect(embedVBarThumbTrack(rowsVBarTrack(L)), true, L.areaH, L.totalH, v.vscroll);
                v.vscroll = std::clamp(v.vscroll + (e->pos.y < th.y ? -L.areaH : L.areaH), 0.f, maxS);
                syncEmbedBounds(v);
            }
            H->canvasInvalidate(c);
            return;
        }

        // the modulators' divider: drag it to resize the two sides, double-click to go back to the automatic width
        if (hitDivider(v, e->pos)) {
            leaveSearch(v);
            if (e->kind == CU_MOUSE_DOUBLE) {
                if (S.splitW > 0) {
                    S.splitW = 0;
                    saveSplitW();
                    H->log(H, CU_LOG_INFO, "divider: back to the automatic width");
                    clampHScroll(v);
                    syncEmbeds(v);
                }
            } else if (e->kind == CU_MOUSE_DOWN) {
                endDrag(v);
                Layout L = buildLayout(v);
                v.drag.on = true; v.drag.divider = true; v.drag.dividerGrab = e->pos.x - L.splitX;
                H->canvasCaptureMouse(c, 1);
                H->canvasSetCursor(c, 4);
            }
            if (viewAlive(&v)) H->canvasInvalidate(c);
            return;
        }

        // a row's header (follow / close) and the add-row button
        if (rowsUi()) {
            int hr = -1;
            bool close = false, qc = false, mod = false;
            if (hitHeader(v, e->pos, hr, close, &qc, &mod)) {
                leaveSearch(v);
                if (e->kind == CU_MOUSE_DOWN) {
                    if (close) closeRow(hr), rebuildModel(modelCanvas(), /*allowEmbedSync=*/true);
                    else if (qc) setTqcOpen(hr, !M.rows[hr].qcOpen, "the row header's QC button");
                    else if (mod) setModBelow(hr, !M.rows[hr].modBelow, "the row header's Mod button");
                    else selectRow(hr);
                }
                H->canvasInvalidate(c);
                return;
            }
            if (hitAddBtn(v, e->pos)) {
                leaveSearch(v);
                if (e->kind == CU_MOUSE_DOWN) addRow();
                H->canvasInvalidate(c);
                return;
            }
        }

        {                                       // a row's track Quick Controls drawer
            int dr = -1;
            QcHit th;
            if (hitTqc(v, e->pos, dr, th)) {
                leaveSearch(v);
                clearSelection();
                tqcPress(v, dr, th, e->pos, e->kind == CU_MOUSE_DOUBLE, e->modifiers);
                if (viewAlive(&v)) H->canvasInvalidate(c);
                return;
            }
        }

        // The search field keeps its input for presses on a search field or its clear button (caret moves, another card's
        // field); any other press leaves it first, before a menu, selector, drawer or drag starts.
        CuInsert prevFocus = v.focusSearch;
        RowEntry re{};
        if (!hitRowEntry(v, e->pos, re)) { leaveSearch(v); clearSelection(); if (prevFocus) H->canvasInvalidate(c); return; }
        if (re.kind == RowKind::Note || re.kind == RowKind::Divider) { leaveSearch(v); clearSelection(); if (prevFocus) H->canvasInvalidate(c); return; }

        if (re.kind == RowKind::Embed) {
            leaveSearch(v);
            CuRect er = entryScreenRect(v, re);
            auto eit = v.embeds.find(re.insert);
            if (eit == v.embeds.end()) return;
            int ebtn = hitEmbedTopButton(er, eit->second, e->pos);
            if (ebtn == EBTN_NONE) clearSelection();
            if (ebtn != EBTN_NONE) {
                if (!isEmbedTopClickable(ebtn)) return;
                bool isPopupOrClose = (ebtn == EBTN_CLOSE || ebtn == EBTN_SC_SETUP ||
                                       ebtn == EBTN_PRESET_FIELD || ebtn == EBTN_PRESET_MENU ||
                                       ebtn == EBTN_FUNCTIONS || ebtn == EBTN_MODULATIONS ||
                                       ebtn == EBTN_QC ||
                                       (ebtn == EBTN_QC_LOCK && eit->second.tb.qcFocusLock == CU_QC_FOCUS_LOCKED_OTHER));
                if (isPopupOrClose && e->kind == CU_MOUSE_DOUBLE) return;

                Card& card = M.cards[re.cardIdx];
                CuInsert ins = card.insert;
                EmbedTopBarLayout tb = embedTopBarLayout(er, eit->second);
                CuRect br = embedTopButtonRect(tb, ebtn);
                CuPoint anchor{ br.x, br.y + br.h };

                switch (ebtn) {
                case EBTN_ACTIVE:
                    H->setInsertActive(ins, !card.active);
                    card.active = !card.active;
                    break;
                case EBTN_BYPASS:
                    H->setInsertBypassed(ins, !card.bypassed);
                    card.bypassed = !card.bypassed;
                    break;
                case EBTN_CLOSE:
                    closeEmbedExplicit(v, re.insert);
                    return;
                case EBTN_READ:
                    if (topbarApi()) H->setInsertReadEnabled(ins, eit->second.tb.readEnabled ? 0 : 1);
                    break;
                case EBTN_WRITE:
                    if (topbarApi()) H->setInsertWriteEnabled(ins, eit->second.tb.writeEnabled ? 0 : 1);
                    break;
                case EBTN_AB:
                    if (topbarApi()) H->setInsertAB(ins, eit->second.tb.abIsB ? 0 : 1);
                    break;
                case EBTN_AB_COPY:
                    if (topbarApi()) H->insertCopyAB(ins);
                    break;
                case EBTN_SC_ACTIVE:
                    if (topbarApi()) H->setInsertSidechainActive(ins, eit->second.tb.sidechainActive ? 0 : 1);
                    break;
                case EBTN_SC_SETUP:
                    if (topbarApi()) H->insertOpenSidechainSetup(ins, c, &anchor);
                    break;
                case EBTN_PRESET_FIELD:
                    if (topbarApi()) H->insertOpenPresetBrowser(ins, c, &anchor);
                    break;
                case EBTN_PRESET_PREV:
                    if (topbarApi()) H->insertStepPreset(ins, -1);
                    break;
                case EBTN_PRESET_NEXT:
                    if (topbarApi()) H->insertStepPreset(ins, +1);
                    break;
                case EBTN_PRESET_MENU:
                    if (topbarApi()) H->insertOpenPresetMenu(ins, c, &anchor);
                    break;
                case EBTN_FUNCTIONS:
                    if (topbarApi()) H->insertOpenFunctionsMenu(ins, c, &anchor);
                    break;
                case EBTN_MODULATIONS:
                    // The view is Cubase's own, hosted in the card's drawer row (a loose popup floated over the cards)
                    if (modDrawerApi()) toggleModDrawer(v, ins);
                    else if (topbarApi()) H->insertToggleModulations(H, ins, c, &anchor);
                    break;
                case EBTN_QC:
                    // The strip is ours (Cubase's view in a loose popup floated over the cards and could not be placed)
                    if (qcApi()) toggleStrip(v, ins);
                    else if (topbarApi()) H->insertToggleQuickControls(H, ins, c, &anchor);
                    break;
                case EBTN_QC_LOCK:
                    if (topbarApi()) {
                        int st = eit->second.tb.qcFocusLock;
                        if (st == CU_QC_FOCUS_UNLOCKED) H->setInsertQcFocusLock(ins, 1);
                        else if (st == CU_QC_FOCUS_LOCKED_HERE) H->setInsertQcFocusLock(ins, 0);
                        else H->insertOpenQcFocusLockMenu(ins, c, &anchor);
                    }
                    break;
                }
                // Re-lookup after possible modal popup / re-entrant events
                if (viewAlive(&v)) {
                    refreshAllEmbedTopbars(v);
                    invalidateAll();
                }
                return;
            }
            if (stripOn(eit->second)) {
                CuRect st = stripRect(er);
                if (inside(st, e->pos)) {
                    QcHit sh = hitQcStrip(st, e->pos);
                    if (sh.part != QH_NONE) qcPress(v, M.cards[re.cardIdx], sh, e->pos, e->kind == CU_MOUSE_DOUBLE, st, e->modifiers);
                    return;
                }
            }
            int vpart = hitEmbedVBar(v, re, e->pos);
            if (vpart != VBAR_NONE) {
                auto eit = v.embeds.find(re.insert);
                if (eit == v.embeds.end()) return;
                float maxS = std::max(0.f, eit->second.plugH - re.plugViewH);
                if (vpart == VBAR_THUMB && e->kind == CU_MOUSE_DOWN) {
                    v.drag = {};
                    v.drag.on = true; v.drag.embedVScroll = true; v.drag.insert = re.insert;
                    v.drag.start = e->pos.y; v.drag.startScroll = eit->second.innerScrollY;
                    H->canvasCaptureMouse(c, 1);
                } else if (vpart == VBAR_UP || vpart == VBAR_DOWN) {
                    eit->second.innerScrollY = std::clamp(eit->second.innerScrollY + (vpart == VBAR_UP ? -48.f : 48.f), 0.f, maxS);
                    syncEmbedBounds(v);
                    if (e->kind == CU_MOUSE_DOWN) {
                        v.drag = {};
                        v.drag.on = true; v.drag.embedVBarPart = vpart; v.drag.insert = re.insert;
                        H->canvasCaptureMouse(c, 1);
                    }
                } else if (vpart == VBAR_TRACK) {
                    CuRect vb = embedVBarRect(er, re);
                    CuRect th = thumbRect(embedVBarThumbTrack(vb), true, re.plugViewH, eit->second.plugH, eit->second.innerScrollY);
                    eit->second.innerScrollY = std::clamp(eit->second.innerScrollY + (e->pos.y < th.y ? -re.plugViewH : re.plugViewH), 0.f, maxS);
                    syncEmbedBounds(v);
                }
                H->canvasInvalidate(c);
                return;
            }
            if (prevFocus) H->canvasInvalidate(c);
            return;
        }

        QcHit qh;
        int btn = hitCardButton(v, re, e->pos, &qh);
        if (btn != BTN_SEARCH && btn != BTN_CLEAR) leaveSearch(v);
        // The selection stays while the buttons of the cards are used; a click on anything else of the rack clears it.
        if (btn == BTN_NAME || btn == BTN_STRIP_NAME) {
            if (e->kind == CU_MOUSE_DOWN) {
                pressButton(v, re, btn, e->pos, e->modifiers);
                H->canvasInvalidate(c);
                invalidateAll();
            }
            return;
        }
        if (btn != BTN_ACTIVE && btn != BTN_BYPASS && btn != BTN_SELECT && btn != BTN_EDITOR && btn != BTN_FOLD && btn != BTN_UNFOLD &&
            btn != BTN_VIEW_QC && btn != BTN_VIEW_LIST && btn != BTN_ADD)
            clearSelection();
        if (btn == BTN_QC) {
            qcPress(v, M.cards[re.cardIdx], qh, e->pos, e->kind == CU_MOUSE_DOUBLE, entryScreenRect(v, re), e->modifiers);
            return;
        }
        if (btn == BTN_VSCROLL) {
            if (e->kind == CU_MOUSE_DOWN) {
                endDrag(v);
                CuInsert ins = M.cards[re.cardIdx].insert;
                v.drag.on = true; v.drag.vscroll = true; v.drag.insert = ins;
                v.drag.start = e->pos.y; v.drag.startScroll = v.cv[ins].scroll;
                v.cv[ins].barUsed = nowMs();
                H->canvasCaptureMouse(c, 1);
            }
            H->canvasInvalidate(c);
            return;
        }
        bool popup = btn == BTN_ADD || btn == BTN_SELECT;
        bool ctrlEditorDbl = btn == BTN_EDITOR && (e->modifiers & CU_MOD_CTRL) && e->kind == CU_MOUSE_DOUBLE;
        if (btn != BTN_NONE && !(popup && e->kind == CU_MOUSE_DOUBLE) && !ctrlEditorDbl) {
            pressButton(v, re, btn, e->pos, e->modifiers);
            H->canvasInvalidate(c);
            return;
        }
        if (re.kind == RowKind::Tile || btn != BTN_NONE) { if (prevFocus) H->canvasInvalidate(c); return; }
        int ci = re.cardIdx;
        Card& card = M.cards[ci];
        if (cardQc(card)) { if (prevFocus) H->canvasInvalidate(c); return; }   // no list under the Quick Controls
        int p = rowAt(v, ci, entryScreenRect(v, re), e->pos);
        if (p < 0 || p >= (int)card.params.size() || card.params[p].readOnly) { H->canvasInvalidate(c); return; }
        ensureParamVal(card, card.params[p]);
        if (e->kind == CU_MOUSE_DOUBLE) {
            endDrag(v);
            oneShotEdit(c, card, card.params[p], card.params[p].info.defaultNormalized);
        } else {
            endDrag(v);
            v.drag.on = true;
            v.drag.began = false;
            v.drag.insert = card.insert;
            v.drag.paramId = card.params[p].info.id;
            v.drag.start = e->pos.y;
            v.drag.lastY = e->pos.y;
            v.drag.startValue = card.params[p].value;
            v.drag.curValue = card.params[p].value;
            v.drag.shift = (e->modifiers & CU_MOD_SHIFT) != 0;
            H->canvasCaptureMouse(c, 1);
        }
        H->canvasInvalidate(c);
        return;
    }
    case CU_MOUSE_UP:
        if (v.pan.on && e->buttons == CU_BUTTON_MIDDLE) { endPan(v); H->canvasInvalidate(c); return; }
        if (v.drag.on && e->buttons == CU_BUTTON_LEFT) {
            if (v.drag.embedGrip) {
                auto git = v.embeds.find(v.drag.insert);
                if (git != v.embeds.end())
                    H->log(H, CU_LOG_INFO, "embed border drag ended: ins=%p at %.1fx%.1f DIP, user's size %.1fx%.1f", (void*)v.drag.insert,
                           git->second.plugW, git->second.plugH, git->second.userW, git->second.userH);
            }
            endDrag(v);
            H->canvasInvalidate(c);
        }
        return;
    case CU_MOUSE_WHEEL: {
        if (v.cf.open) return;
        closeRowMenu(v);
        if (v.dd.open) {
            if (inside(v.dd.rect, e->pos)) {
                float viewH = v.dd.rect.h - 2 * kDdPadY;
                float total = (float)v.dd.items.size() * kDdRowH;
                v.dd.scroll = std::clamp(v.dd.scroll - e->wheelY * kDdRowH * 3.f, 0.f, std::max(0.f, total - viewH));
                v.dd.hover = ddItemAt(v, e->pos);
            } else {
                closeDropdown(v);
            }
            H->canvasInvalidate(c);
            return;
        }
        {                                       // Ctrl + wheel over a drawer slot steps its value
            int dr = -1;
            QcHit th;
            if ((e->modifiers & CU_MOD_CTRL) && hitTqc(v, e->pos, dr, th) && th.slot >= 0) {
                wheelTqcEdit(M.rows[dr], th.slot, e->wheelY * 0.01);
                H->canvasInvalidate(c);
                return;
            }
        }
        RowEntry re{};
        bool hit = hitRowEntry(v, e->pos, re);
        // Ctrl + wheel over a Quick Controls slot moves its parameter (as Ctrl + wheel over a list row does)
        if (hit && (e->modifiers & CU_MOD_CTRL) && qcApi() && re.kind != RowKind::Tile && re.kind != RowKind::Divider) {
            Card& wc = M.cards[re.cardIdx];
            QcHit wh;
            CuRect er = entryScreenRect(v, re);
            if (re.kind == RowKind::Card && !isFolded(wc) && cardQc(wc)) wh = hitQcCard(er, e->pos, wc);
            else if (re.kind == RowKind::Embed) {
                auto wit = v.embeds.find(re.insert);
                if (wit != v.embeds.end() && stripOn(wit->second) && inside(stripRect(er), e->pos)) wh = hitQcStrip(stripRect(er), e->pos);
            }
            if (wh.slot >= 0) {
                if (!anyParamDrag()) {
                    M.qcUi[wc.insert].sel = wh.slot;
                    const CuQcSlot& s = wc.qc[wh.slot];
                    if (Param* prm = (s.assigned && s.paramKnown && wc.active) ? findParam(wc.insert, s.paramId) : nullptr) {
                        prm->value = H->paramGet(wc.insert, prm->info.id);
                        double step = prm->info.stepCount > 0 ? 1.0 / prm->info.stepCount : 0.01;
                        wheelParamEdit(c, wc, *prm, prm->value + e->wheelY * step);
                    }
                    H->canvasInvalidate(c);
                }
                return;
            }
        }
        bool overList = hit && re.kind == RowKind::Card && !isFolded(M.cards[re.cardIdx]) && !cardQc(M.cards[re.cardIdx]) &&
                        inside(listRect(entryScreenRect(v, re)), e->pos);
        bool overEmbedVScroll = hit && re.kind == RowKind::Embed && re.needVBar &&
                                !(e->modifiers & CU_MOD_SHIFT) && e->wheelX == 0;
        if (overEmbedVScroll) {
            auto eit = v.embeds.find(re.insert);
            if (eit != v.embeds.end()) {
                float maxS = std::max(0.f, eit->second.plugH - re.plugViewH);
                eit->second.innerScrollY = std::clamp(eit->second.innerScrollY - e->wheelY * 48.f, 0.f, maxS);
                syncEmbedBounds(v);
            }
        } else if (!overList && e->wheelX == 0 && !(e->modifiers & CU_MOD_SHIFT) && hasVScrollbar(v)) {
            // many rows: the wheel moves them up and down (Shift: sideways, as always)
            v.vscroll = std::clamp(v.vscroll - e->wheelY * 60.f, 0.f, maxVScroll(v));
            syncEmbedBounds(v);
        } else {
            bool horizontal = e->wheelX != 0 || (e->modifiers & CU_MOD_SHIFT) || !overList;
            if (horizontal) {
                float d = e->wheelX != 0 ? -e->wheelX : e->wheelY;
                v.hscroll = std::clamp(v.hscroll - d * 60.f, 0.f, buildLayout(v).hmax);
                syncEmbedBounds(v);
            } else {
                Card& card = M.cards[re.cardIdx];
                int p = rowAt(v, re.cardIdx, entryScreenRect(v, re), e->pos);
                if ((e->modifiers & CU_MOD_CTRL) && p >= 0 && p < (int)card.params.size()) {
                    Param& prm = card.params[p];
                    ensureParamVal(card, prm);
                    double step = prm.info.stepCount > 0 ? 1.0 / prm.info.stepCount : 0.01;
                    wheelParamEdit(c, card, prm, prm.value + e->wheelY * step);
                } else {
                    CardView& cv = cardView(v, re.cardIdx);
                    float maxS = std::max(0.f, cv.visible.size() * kRowH - listRect(entryScreenRect(v, re)).h);
                    cv.scroll = std::clamp(cv.scroll - e->wheelY * kRowH * 2, 0.f, maxS);
                    cv.barUsed = nowMs();
                }
            }
        }
        if (!v.drag.on) updateHover(v, e->pos);
        H->canvasInvalidate(c);
        return;
    }
    }
}

size_t pasteAt(std::string& s, size_t at)
{
    if (!OpenClipboard(nullptr)) return at;
    std::string u;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* w = static_cast<const wchar_t*>(GlobalLock(h))) {
            for (size_t i = 0; w[i] && w[i] != L'\r' && w[i] != L'\n'; ++i) {
                uint32_t cp = w[i];
                if (cp >= 0xD800 && cp <= 0xDBFF && w[i + 1] >= 0xDC00 && w[i + 1] <= 0xDFFF)
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (w[++i] - 0xDC00);
                if (cp >= 32) appendUtf8(u, cp);
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    s.insert(at, u);
    return at + u.size();
}

void copyText(const std::string& u)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, u.c_str(), (int)u.size(), nullptr, 0);
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (n + 1) * sizeof(wchar_t));
    if (!g) return;
    wchar_t* w = static_cast<wchar_t*>(GlobalLock(g));
    if (!w) { GlobalFree(g); return; }
    MultiByteToWideChar(CP_UTF8, 0, u.c_str(), (int)u.size(), w, n);
    w[n] = 0;
    GlobalUnlock(g);
    if (!OpenClipboard(GetActiveWindow())) { GlobalFree(g); return; }
    EmptyClipboard();
    if (!SetClipboardData(CF_UNICODETEXT, g)) GlobalFree(g);
    CloseClipboard();
}

int key(void*, CuCanvas c, const CuKeyEvent* e)
{
    View& v = V(c);
    syncTextInput(v);                     // a field cleared meanwhile ends input first
    if (v.cf.open) {                      // the remove-all question: Enter = yes, Esc = no, nothing else gets through
        if (e->down && e->vkey == VK_ESCAPE) confirmAnswer(v, false);
        else if (e->down && e->vkey == VK_RETURN) confirmAnswer(v, true);
        return 1;
    }
    if (v.dd.open) {                      // the name dropdown
        if (!e->down) return 1;
        int n = (int)v.dd.items.size();
        int rows = std::max(1, (int)((v.dd.rect.h - 2 * kDdPadY) / kDdRowH));
        int h = v.dd.hover;
        if (e->vkey == VK_ESCAPE) { closeDropdown(v); return 1; }
        if (e->vkey == VK_RETURN) { if (h >= 0 && h < n) ddPick(v, h); else closeDropdown(v); return 1; }
        if (e->vkey == VK_DOWN) h = h < 0 ? 0 : std::min(n - 1, h + 1);
        else if (e->vkey == VK_UP) h = h < 0 ? n - 1 : std::max(0, h - 1);
        else if (e->vkey == VK_NEXT) h = h < 0 ? 0 : std::min(n - 1, h + rows);
        else if (e->vkey == VK_PRIOR) h = h < 0 ? 0 : std::max(0, h - rows);
        else if (e->vkey == VK_HOME) h = 0;
        else if (e->vkey == VK_END) h = n - 1;
        else return 1;
        v.dd.hover = h;
        ddScrollTo(v, h);
        H->canvasInvalidate(c);
        return 1;
    }
    if (e->down && anyLearning() && !(e->modifiers & (CU_MOD_CTRL | CU_MOD_ALT))) {
        // Cubase's learn keyboard hook, kept: Esc ends learn, Tab / arrows move the selected slot, Delete clears it.
        // A search field that has the focus keeps its keys (arrows, Backspace, Delete): only Esc is learn's then.
        bool typing = v.focusSearch && v.cv.count(v.focusSearch) && searchLive(v);
        std::vector<CuInsert> on;
        for (const auto& kv : M.qcUi) if (kv.second.learning) on.push_back(kv.first);
        if (e->vkey == VK_ESCAPE) { stopAllLearn("Esc"); return 1; }
        if (typing) goto notLearnKey;
        int step = (e->vkey == VK_TAB && !(e->modifiers & CU_MOD_SHIFT)) || e->vkey == VK_RIGHT || e->vkey == VK_DOWN ? 1
                 : (e->vkey == VK_TAB || e->vkey == VK_LEFT || e->vkey == VK_UP) ? -1 : 0;
        if (step) {
            for (CuInsert i : on) { auto& u = M.qcUi[i]; u.sel = (u.sel + step + CU_QC_SLOTS) % CU_QC_SLOTS; }
            H->canvasInvalidate(c);
            return 1;
        }
        if (e->vkey == VK_DELETE || e->vkey == VK_BACK) {
            for (CuInsert i : on) {
                int rc = H->insertQcClear(i, std::clamp(M.qcUi[i].sel, 0, CU_QC_SLOTS - 1));
                H->log(H, CU_LOG_INFO, "QC learn: Delete clears slot %d: %s", M.qcUi[i].sel + 1, rc == 0 ? "ok" : "failed");
                refreshQcOf(i);
            }
            return 1;
        }
    }
notLearnKey:
    if (v.settingsOpen && e->down && e->vkey == VK_ESCAPE) {
        setSettingsOpen(v, false);
        return 1;
    }
    if (v.rm.open && e->down && e->vkey == VK_ESCAPE) {
        closeRowMenu(v);
        return 1;
    }
    if (!v.focusSearch || !v.cv.count(v.focusSearch) || !searchLive(v)) return 0;   // no caret: the keys are Cubase's
    CardView& cv = v.cv[v.focusSearch];
    std::string& s = cv.search;
    size_t& at = v.caret;
    size_t& anchor = v.selAnchor;
    at = std::min(at, s.size());
    anchor = std::min(anchor, s.size());
    bool ctrl = (e->modifiers & CU_MOD_CTRL) && !(e->modifiers & CU_MOD_ALT);
    bool shift = (e->modifiers & CU_MOD_SHIFT) != 0;
    auto ctrlKey = [&](char k) { return e->down && ctrl && (e->vkey == (uint32_t)k || e->ch == (uint32_t)k || e->ch == (uint32_t)(k + 32)); };
    size_t lo = std::min(at, anchor), hi = std::max(at, anchor);
    bool hasSel = lo != hi;
    auto eraseSel = [&] { s.erase(lo, hi - lo); at = anchor = lo; };
    auto moveTo = [&](size_t p) { at = p; if (!shift) anchor = p; };
    bool edited = true;
    if (ctrlKey('V')) { if (hasSel) eraseSel(); at = anchor = pasteAt(s, at); }
    else if (ctrlKey('A')) { anchor = 0; at = s.size(); edited = false; }
    else if (ctrlKey('C')) { if (hasSel) copyText(s.substr(lo, hi - lo)); edited = false; }
    else if (ctrlKey('X')) { if (hasSel) { copyText(s.substr(lo, hi - lo)); eraseSel(); } else edited = false; }
    else if (e->down && ctrl && e->ch) return 1;
    else if (e->down && e->ch >= 32) {
        if (hasSel) eraseSel();
        std::string u; appendUtf8(u, e->ch); s.insert(at, u); at += u.size(); anchor = at;
    }
    else if (e->down && e->vkey == VK_BACK) {
        if (hasSel) eraseSel();
        else { size_t p = prevChar(s, at); s.erase(p, at - p); at = anchor = p; }
    }
    else if (e->down && e->vkey == VK_DELETE) {
        if (hasSel) eraseSel();
        else { s.erase(at, nextChar(s, at) - at); anchor = at; }
    }
    else if (e->down && e->vkey == VK_LEFT) { moveTo(hasSel && !shift ? lo : prevChar(s, at)); edited = false; }
    else if (e->down && e->vkey == VK_RIGHT) { moveTo(hasSel && !shift ? hi : nextChar(s, at)); edited = false; }
    else if (e->down && e->vkey == VK_HOME) { moveTo(0); edited = false; }
    else if (e->down && e->vkey == VK_END) { moveTo(s.size()); edited = false; }
    else if (e->down && e->vkey == VK_ESCAPE) { if (s.empty()) v.focusSearch = nullptr; s.clear(); at = anchor = 0; }
    else if (e->down && (e->vkey == VK_RETURN || e->vkey == VK_TAB)) v.focusSearch = nullptr;
    else return (e->down && !v.tiOn) ? 1 : 0;   // with the core's text input the core keeps it from Cubase anyway
    v.caretT0 = nowMs();
    if (edited) cv.scroll = 0;
    H->canvasInvalidate(c);
    syncTextInput(v);                     // caret moved, or Enter / Esc / Tab left the field
    return 1;
}

void focus(void*, CuCanvas c, int focused)
{
    View& v = V(c);
    if (focused) v.activeAt = nowMs();
    bool changed = false;
    if (!focused && v.focusSearch) { v.focusSearch = nullptr; changed = true; }
    syncTextInput(v);                     // the core ended input (it calls focus(c, 0)) or the canvas lost the focus
    if (!focused && v.dd.open) { closeDropdown(v); return; }
    if (!focused && v.settingsOpen) { setSettingsOpen(v, false); return; }
    if (!focused && v.rm.open) { closeRowMenu(v); return; }
    if (changed) H->canvasInvalidate(c);
}

// Esc ends learn also while the plug-in's own window has the keyboard (the canvas then never sees the key): polled while
// learn is on and the foreground window is one of Cubase's.
bool escPressedNow()
{
    static bool was = false;
    bool down = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
    bool edge = down && !was;
    was = down;
    if (!edge) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

const LARGE_INTEGER& qpcFreq() { static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }(); return f; }

// The cost of one tick's Quick Controls reads, logged once a minute: ticks counted, the cheapest, the dearest and the
// mean (microseconds, over the ticks that read anything), and how many cards / strips the dearest one read.
void noteQcCost(double us, int reads)
{
    static double mn = 1e18, mx = 0, sum = 0;
    static int n = 0, mxReads = 0;
    static ULONGLONG since = 0;
    if (!since) since = nowMs();
    mn = std::min(mn, us); sum += us; ++n;
    if (us > mx) { mx = us; mxReads = reads; }
    if (nowMs() - since >= 60000) {
        H->log(H, CU_LOG_INFO, "QC read cost per tick over %d ticks: min %.0f us, mean %.0f us, max %.0f us (%d cards / strips read in the dearest)",
               n, mn, sum / n, mx, mxReads);
        mn = 1e18; mx = 0; sum = 0; n = 0; mxReads = 0; since = nowMs();
    }
}

void timer(void*, CuCanvas c)
{
    pollSettings(false);
    if (!viewAlive(static_cast<View*>(H->canvasData(c)))) return;
    syncTextInput(V(c));              // a field cleared by a model change, a fold or a view switch ends input here
    if (M.wheel.active && nowMs() - M.wheel.lastMs >= kWheelEditIdleMs) flushWheelEdit();
    if (M.dirty || M.needsMeasure) {
        rebuildModel(c, /*allowEmbedSync=*/true);
        if (View* rv = static_cast<View*>(H->canvasData(c)); viewAlive(rv)) syncTextInput(*rv);   // a focused card that left
        return;
    }
    View& v = V(c);
    if (!ownsEmbeds(v)) return;       // a placeholder: nothing of the cards is on screen to keep current
    if (v.heavyPending && H->canvasVisible(c)) {
        v.deferHeavy = false;
        if (v.isWindow && modUi()) {
            syncModPanels(v);
            if (!viewAlive(&v)) return;
        }
        if (embedApi() && H->canvasVisible(c)) {
            if (reembedOneStep(v)) {
                if (viewAlive(&v)) H->canvasInvalidate(c);
                return;               // one embed per tick so WM_PAINT + unpark run before the next
            }
            if (!viewAlive(&v)) return;
        }
        v.heavyPending = false;
        v.heavyTried.clear();
        syncEmbeds(v);
        if (viewAlive(&v)) H->canvasInvalidate(c);
        return;
    }
    Layout L = buildLayout(v);
    if (v.isWindow && modUi() && !v.deferHeavy && L.panels.size() != v.panels.size()) {   // a canvas not shown yet, a panel Cubase closed: opened now
        syncModPanels(v, &L);
        if (!viewAlive(&v)) return;
        L = buildLayout(v);
    }
    if (anyLearning()) {
        if (escPressedNow()) stopAllLearn("Esc");
        else pumpLearn();
        if (!viewAlive(&v)) return;
    }
    // A plug-in resized itself under the mouse (its grip): settle the zone and the fit once it is released.
    // Also the retry of a failed resize negotiation.
    if (!v.embeds.empty() && !mouseDown() && (v.syncDeferred || (v.retryAt && nowMs() >= v.retryAt))) {
        v.syncDeferred = false;
        v.retryAt = 0;
        syncEmbeds(v);
        if (!viewAlive(&v)) return;
        H->canvasInvalidate(c);
        L = buildLayout(v);
    }
    bool changed = false;
    bool widthGrew = false;
    double qcUs = 0;    // this tick's Quick Controls reads (cards in QC mode and strips on screen), measured
    int qcRead = 0;
    auto entryRectIn = [&](RowKind kind, int ci, CuInsert ins, CuRect& out) -> bool {
        for (const auto& re : L.entries) {
            if (kind == RowKind::Card && re.kind == RowKind::Card && re.cardIdx == ci) { out = entryScreenRect(v, re); return true; }
            if (kind == RowKind::Embed && re.kind == RowKind::Embed && re.insert == ins) { out = entryScreenRect(v, re); return true; }
        }
        return false;
    };
    for (int ci = 0; ci < (int)M.cards.size(); ++ci) {
        Card& card = M.cards[ci];
        if (editorApi()) {
            bool shown = H->insertEditorShown(card.insert) != 0;
            if (shown != card.editorShown) { card.editorShown = shown; changed = true; }
        }
        CuRect r{};
        entryRectIn(RowKind::Card, ci, nullptr, r);
        bool onScreen = r.w > 0.f && !(r.x > v.w || r.x + r.w < 0 || r.y > v.h || r.y + r.h < kAreaTop);   // also scrolled out of sight vertically
        auto eit = v.embeds.find(card.insert);
        // The strip belongs to the embed item, not to the card: a wide plug-in can leave the card off screen with the
        // strip in view (refresh it), or the other way round (do not read it).
        bool strip = false;
        if (eit != v.embeds.end() && stripOn(eit->second)) {
            CuRect er{};
            if (entryRectIn(RowKind::Embed, -1, card.insert, er)) {
                strip = !(er.x > v.w || er.x + er.w < 0 || er.y > v.h || er.y + er.h < kAreaTop);
            }
        }
        bool folded = isFolded(card);
        bool qcShown = onScreen && !folded && cardQc(card);
        if (qcShown || strip) {
            LARGE_INTEGER q0; QueryPerformanceCounter(&q0);
            ++qcRead;
            // The 8 slots are read from Cubase again each tick (its QC strip, MIDI Remote or another card may have
            // changed them), and the knobs follow their parameters.
            if (readQc(card)) changed = true;
            for (int k = 0; k < CU_QC_SLOTS; ++k) {
                const CuQcSlot& s = card.qc[k];
                if (!s.assigned || !s.paramKnown) continue;
                Param* p = findParam(card.insert, s.paramId);
                if (!p || (paramDrag(v.drag) && v.drag.insert == card.insert && v.drag.paramId == p->info.id)) continue;
                if (M.wheel.active && !M.wheel.tqc && M.wheel.insert == card.insert && M.wheel.paramId == p->info.id) continue;
                double val = H->paramGet(card.insert, p->info.id);
                if (std::fabs(val - p->value) > 1e-6) { p->value = val; updateDisplay(card, *p); changed = true; }
            }
            LARGE_INTEGER q1; QueryPerformanceCounter(&q1);
            qcUs += (double)(q1.QuadPart - q0.QuadPart) * 1e6 / (double)qpcFreq().QuadPart;
        }
        if (!onScreen || folded || cardQc(card)) continue;
        // Fallback for plug-ins that change parameter count without calling restartComponent (or on older cores).
        if (card.paramsLoaded && H->paramCount(card.insert) != card.rawParamCount) {
            if (refreshCardParams(c, card)) { widthGrew = true; changed = true; }
        }
        CardView& cv = cardView(v, ci);
        if (cv.visible.empty()) continue;
        CuRect lr = listRect(r);
        int first = std::max(0, (int)(cv.scroll / kRowH));
        int last = std::min((int)cv.visible.size(), first + std::max(0, (int)(lr.h / kRowH)) + 2);
        for (int row = first; row < last; ++row) {
            int pi = cv.visible[row];
            if (pi < 0 || pi >= (int)card.params.size()) break;
            Param& p = card.params[pi];
            if (paramDrag(v.drag) && v.drag.insert == card.insert && v.drag.paramId == p.info.id) continue;
            if (M.wheel.active && !M.wheel.tqc && M.wheel.insert == card.insert && M.wheel.paramId == p.info.id) continue;
            ensureParamVal(card, p);
            double val = H->paramGet(card.insert, p.info.id);
            if (std::fabs(val - p.value) > 1e-6) {
                p.value = val;
                updateDisplay(card, p);
                if (growCardWidth(c, card, p)) widthGrew = true;
                changed = true;
            }
        }
    }
    // The rows' track Quick Controls drawers on screen: their slots, learn and values are read again (values change without an event).
    if (tqcApi()) {
        bool sharedActValid = false;
        int32_t sharedAct = 0;
        for (const Drawer& d : L.drawers) {
            if (d.rect.y > v.h || d.rect.y + d.rect.h < kAreaTop) continue;
            LARGE_INTEGER q0; QueryPerformanceCounter(&q0);
            ++qcRead;
            if (readTrackQc(M.rows[d.row], &sharedActValid, &sharedAct)) changed = true;
            LARGE_INTEGER q1; QueryPerformanceCounter(&q1);
            qcUs += (double)(q1.QuadPart - q0.QuadPart) * 1e6 / (double)qpcFreq().QuadPart;
        }
    }
    if (qcRead > 0) noteQcCost(qcUs, qcRead);
    if (widthGrew) forEachView([](View& vw) { syncEmbedBounds(vw); });
    if (!viewAlive(&v)) return;
    if (changed) invalidateAll();
    bool anim = false;
    for (auto& kv : v.cv) anim = anim || fading(kv.second.barUsed);
    if (v.focusSearch && caretVisible(v) != v.caretShown) anim = true;
    if (anim && !changed) H->canvasInvalidate(c);
}

void resized(void*, CuCanvas c, float w, float h)
{
    View& v = V(c);
    v.w = w; v.h = h;
    clampHScroll(v);
    v.vscroll = std::clamp(v.vscroll, 0.f, maxVScroll(v));
    for (int ci = 0; ci < (int)M.cards.size(); ++ci)
        if (v.cv.count(M.cards[ci].insert)) cardView(v, ci);
    if (!v.embeds.empty()) syncEmbeds(v);
    else syncModPanels(v);            // the panels fill their side: they follow the width
}

void created(void*, CuCanvas c)
{
    auto* v = new View();
    v->canvas = c;
    CuRect b = H->canvasBounds(c);
    v->w = b.w; v->h = b.h;
    H->canvasSetData(c, v);
    g_views.push_back(v);
    v->isWindow = CU_HOST_HAS_FN(H, canvasFloatWindow) && H->canvasFloatWindow(c) != nullptr;   // known from `created` on
    v->deferHeavy = v->isWindow;        // paint the window's first frame before opening Modulators panels & embeds
    v->activeAt = nowMs();
    v->owner = wantsOwnership(*v);      // a Lower Zone view made while the window is open starts as the placeholder
    if (visApi()) H->canvasSetVisibilityCallback(c, onCanvasVis, nullptr);
}

void detached(void*, CuCanvas c)
{
    View& v = V(c);
    flushWheelEdit();
    endDrag(v);
    v.settingsOpen = false;
    v.dd = {};
    v.cf = {};
}

void destroyed(void*, CuCanvas c)
{
    View* v = static_cast<View*>(H->canvasData(c));
    if (!v) return;
    if (visApi()) H->canvasSetVisibilityCallback(c, nullptr, nullptr);
    flushWheelEdit();
    endDrag(*v);
    stopAllLearn("the card view was destroyed");
    closeAllEmbedsSilent(*v);
    closeModPanels(*v, "the view was destroyed");
    g_views.erase(std::remove(g_views.begin(), g_views.end(), v), g_views.end());
    bool wasWindow = v->isWindow;
    H->canvasSetData(c, nullptr);
    delete v;
    if (wasWindow) {                    // the window is gone: the Lower Zone view owns the cards and the remembered embeds again
        g_win = nullptr;
        if (!g_dying) applyOwnership();
    }
}

void mouse(void*, CuCanvas c, const CuMouseEvent* e)
{
    mouseImpl(c, e);
    View* v = static_cast<View*>(H->canvasData(c));
    if (viewAlive(v)) syncTextInput(*v);   // a click in a field begins or moves input, a click elsewhere ends it
}

CuCanvasClass g_cls{ nullptr, paint, resized, mouse, key, focus, timer, destroyed, created, detached };

} // namespace

extern "C" CU_EXPORT int CubaysModMain(const CuHost* host)
{
    if (!host || host->apiVersion < 1 || host->structSize < offsetof(CuHost, valueAddText)) return 1;
    H = host;
    char buf[32];
    // cardWidth = fixed width of the card body (0 = auto-fit per card, 282..420)
    float fixedBodyW = 0;
    if (H->settingGet(H, "cardWidth", buf, sizeof buf) > 0) fixedBodyW = std::clamp((float)atof(buf), 180.f, 600.f);
    M = Model{};
    g_views.clear();
    g_rowsUiBuilt = false;
    M.fixedBodyW = fixedBodyW;
    loadSplitW();                       // the divider and the modulators' placement (a row starts with the last placement chosen)
    Row first;                          // one row, the one that follows the selection; it takes the selected track at the first rebuild
    first.id = M.nextRowId++;
    M.rows.push_back(first);
    M.followId = first.id;
    normalizeStoredSettings();
    loadSettings();
    g_foldDefaultApplied = S.startFolded;
    g_defaultQcApplied = S.defaultQc;
    g_alwaysOnTopApplied = S.alwaysOnTop;
    M.token = H->subscribe(H, onEvent, nullptr);
    if (!CU_HOST_HAS_FN(H, commandSetHandler))
        H->log(H, CU_LOG_INFO, "key command unavailable: this core has no commandSetHandler");
    else if (H->commandSetHandler(H, "toggleWindow", onToggleWindowCommand, nullptr) == 0)
        H->log(H, CU_LOG_WARN, "key command toggleWindow is not declared in mod.json");
    if (CU_HOST_HAS_FN(H, settingSubscribe)) g_settingToken = H->settingSubscribe(H, onSettingChanged, nullptr);   // the page's settings (cards start folded, default view, always on top, ...)

    CuZoneTabDesc d{};
    d.id = "InsertRackID";
    d.title = L"Inserts";            // the mod's own name stays English in every language
    d.priority = 1060;               // right after Modulators (1050)
    d.canvas = &g_cls;
    int rc = H->zoneTabRegister(H, &d);
    H->log(H, rc == 0 ? CU_LOG_INFO : CU_LOG_ERROR,
           "Insert Rack %s tab registration: %d (add: %s, embed: %s, zoneHeight: %s, quickControls: %s, default view: %s, "
           "cards start %s, window: %s, rows: %s)",
           kVersion, rc, canAdd() ? "yes" : "no", embedApi() ? "yes" : "no", zoneHeightApi() ? "yes" : "no",
           qcApi() ? "yes" : "no (core without them: parameter lists only)", S.defaultQc ? "QC" : "list",
           S.startFolded ? "folded" : "unfolded", windowApi() ? "yes" : "no",
           rowsApi() ? "yes" : "no (core without the track API: one row)");
    return rc == 0 ? 0 : 2;
}

extern "C" CU_EXPORT void CubaysModExit(void)
{
    g_dying = true;                     // the core destroys the window after this: no ownership moves, the Lower Zone views go with the mod
    flushWheelEdit();
    stopAllLearn("the mod unloads");
    forEachView([](View& v) {
        if (visApi()) H->canvasSetVisibilityCallback(v.canvas, nullptr, nullptr);
        endDrag(v);
        closeAllEmbedsSilent(v);
        closeModPanels(v, "the mod unloads");
    });
    M.remembered.clear();
    if (H && M.token) H->unsubscribe(M.token);
    M.token = 0;
    if (H && g_settingToken && CU_HOST_HAS_FN(H, settingUnsubscribe)) H->settingUnsubscribe(g_settingToken);
    g_settingToken = 0;
}
