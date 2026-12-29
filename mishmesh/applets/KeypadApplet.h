#pragma once

#include <mishmesh/core/Anim.h>

#include <stdint.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/text/Fonts.h>
#include <mishmesh/core/EmojiCatalog.h>
#include <mishmesh/widgets/GridView.h>
#include <mishmesh/widgets/ConfirmDialog.h>
#include <mishmesh/widgets/ListMenu.h>

namespace mishmesh {

typedef void (*KeypadConfirmFn)(void* ctx, const char* text);

class Canvas;

// Nokia-3310-style multi-tap text entry on a 4x4 GridView. Standalone for now
// (menu launch edits an internal buffer; configure() lets a future caller edit
// its own). Driven entirely off semantic InputEvents.
class KeypadApplet : public Applet, public GridModel {
public:
  static const uint16_t KP_MAX = 160;          // matches message char limit
  static const uint32_t TAP_TIMEOUT_MS = 800;  // multi-tap commit timeout
  // A tap only becomes visible when the frame reaches the panel, which on e-ink is
  // a few hundred ms after the press. Cycling to 'c' needs a window wide enough to
  // cover three of those, or the letter commits while you are still tapping.
  static uint32_t tapTimeout() { return reducedMotion() ? TAP_TIMEOUT_MS * 2 : TAP_TIMEOUT_MS; }

  // Shift = "Abc": one-shot capitalize - the next letter is upper, then it
  // reverts to Lower automatically once that letter is committed.
  enum class Mode : uint8_t { Lower, Shift, Upper, Num };

  KeypadApplet();

  // GridModel
  int rows() const override { return 4; }
  int cols() const override { return _hexOnly ? 5 : 4; }
  const char* cellLabel(int r, int c) const override;
  uint16_t cellIcon(int r, int c) const override;

  // Applet
  // Text being typed outlives a nap: popping to home mid-message would throw
  // away the draft along with the screen it was going to.
  bool keepOnWake() const override { return true; }

  void onStart(AppletContext& ctx) override;
  void onStop() override;
  int  onRender(Canvas& c) override;
  bool onInput(InputEvent ev) override;
  bool onTextInput(char ch) override;
  bool onPadKey(char key, bool held) override;

  // Future integration seam (unused by the menu launch). Call before push().
  // onConfirm (if set) receives the buffer on OK, before the host pops.
  void configure(char* dst, uint16_t cap, const char* title,
                 KeypadConfirmFn onConfirm = nullptr, void* ctx = nullptr,
                 bool selectConfirmsWhileTyping = false);

  // Locks the keypad to numeric entry: digits + '.' + '-', letter/sym modes off.
  // Reuses the configure() buffer/onConfirm seam. Call before push().
  void configureNumeric(char* dst, uint16_t cap, const char* title,
                        KeypadConfirmFn onConfirm = nullptr, void* ctx = nullptr);

  // Locks the keypad to hex entry on a 4x5 grid: 0-F in the left four columns,
  // DEL / left / right / OK down the right one so they sit where they do on the
  // normal layout. Every key types one character; no modes, no language button.
  void configureHex(char* dst, uint16_t cap, const char* title,
                    KeypadConfirmFn onConfirm = nullptr, void* ctx = nullptr);

  void setFocusForTest(int r, int c) { _grid.setFocus(r, c); }

  // Accessors / logic (also used by tests).
  const char* text() const { return _buf; }
  const char* title() const { return _title; }   // placeholder text shown when empty
  uint16_t length() const { return _len; }
  uint16_t cursor() const { return _cursor; }
  Mode mode() const { return _mode; }
  bool symPage() const { return _symPage; }
  bool emojiPage() const { return _emojiPage; }
  int  emojiPageCount() const;              // ceil(count/12); 0 when no catalog
  int  langIndex() const { return _langIdx; }
  bool langFocused() const { return _langFocused; }
  bool typing() const { return _typing; }
  bool langPicking() const { return _langPicking; }
  const char* langCode() const;                 // active layout's code
  void setLanguageByIndex(int i);               // clamps to [0, count)
  bool setLanguageByCode(const char* code);     // false if unknown (no change)
  uint8_t emojiPageIndex() const { return _emojiPageIdx; }
  void cycleBottomLeft();                   // letters -> sym -> emoji(if any) -> letters
  void nextEmojiPage();                     // wraps
  void prevEmojiPage();                     // wraps
  void insertEmojiCell(int cell);           // cell 0..11 of the current page (no-op if blank)
  void cycleMode();      // Lower -> Upper -> Num -> Lower; exits sym page
  void toggleSymPage();  // letters <-> symbols

  // UTF-8 codepoint -> bytes (1..4), NUL-terminated. Public for tests.
  static int utf8Encode(uint32_t cp, char out[5]);

private:
  AppletContext* _ctx;
  char  _own[KP_MAX + 1];  // the working buffer; the keypad only ever edits this
  char* _buf;            // always points at _own (kept for call-site brevity)
  char* _src;            // configure() destination; written only on OK. null = standalone
  uint16_t _cap;
  const char* _title;
  KeypadConfirmFn _onConfirm;
  void* _onConfirmCtx;
  uint16_t _len;
  uint16_t _cursor;      // insertion index, 0.._len
  Mode _mode;
  bool _symPage;
  bool _emojiPage = false;
  uint8_t _emojiPageIdx = 0;
  char _emojiCells[12][5];                   // UTF-8 of the current page's cells ("" = empty)
  bool _numericOnly = false;   // configureNumeric(): digits + . - only, no mode switch
  bool _hexOnly = false;       // configureHex(): 0-9 A-F on the 4x5 grid
  // The last key came from a physical keyboard: the grid gives way to the whole
  // text. Any joystick press that needs the grid brings it back.
  bool _typing = false;
  bool _selectConfirmsWhileTyping = false;
  bool _gridUsed = false;      // the grid has been navigated since the keypad opened
  uint8_t _langIdx = 0;        // index into the KbdLayout table (0 = EN)
  bool _langLoaded = false;    // one-shot: language read from storage once
  bool _langFocused = false;   // top-right language button has focus

  // Read-only ListModel over the KbdLayout table, for the picker overlay.
  struct LangListModel : public ListModel {
    int count() const override;
    const char* label(int i) const override;
    bool isRadio(int i) const override { return true; }
    bool radioOn(int i) const override { return i == active; }
    int active = 0;
  };
  LangListModel _langModel;
  ListMenu _langMenu;
  bool _langPicking = false;

  GridView _grid;

  // pending multi-tap state
  bool _pending;
  uint16_t _pendingPos;  // index in _buf of the cycling char
  int _tapGroupCell;     // char-cell index 0..8 currently cycling, -1 = none
  uint8_t _tapIndex;     // position within the group
  uint32_t _lastTapMs;
  bool _tapStampPending; // a tap occurred; (re)stamp _lastTapMs on the next render (fresh clock)
  uint32_t _now;         // cached frame clock, for input-time timing

  // Discard-changes guard. Back exits the keypad (like everywhere else); if the
  // working buffer differs from the untouched source, confirm before dropping it.
  ConfirmDialog _confirm;
  bool _confirming;

  void openLanguagePicker();
  void fillEmojiCells();
  bool isDirty() const;
  const char* groupAt(int charIndex) const;   // group string for char cell 0..8
  int  groupCpCount(const char* g) const;                       // codepoints in a group
  const char* groupCpAt(const char* g, int i, int* len) const;  // ptr to cp i; *len = its bytes
  bool insertCharAt(uint16_t pos, char ch);   // false when the buffer is full
  void deleteCharAt(uint16_t pos);
  void insertString(uint16_t pos, const char* s);      // multi-byte insert at pos
  uint16_t prevCodepoint(uint16_t pos) const;          // codepoint boundary before pos
  uint16_t nextCodepoint(uint16_t pos) const;          // codepoint boundary at/after pos
  void commitPending();
  void deleteBeforeCursor();
  void handleSelect();
  void handleHexSelect();
  void handleSelectLong();   // long-press: type the focused cell's digit (1..9, or 0)
  void handleCharCell(int charIndex);
  void confirmAndExit();
  void openTyping();
  void typeChar(char ch);
  uint16_t lineEnd(const Canvas& c, uint16_t from, int w) const;   // end of the wrapped line starting at from
  void drawTyping(Canvas& c);
  void drawBuffer(Canvas& c, int x, int y, int w, int h);
};

KeypadApplet& keypadApplet();

}  // namespace mishmesh
