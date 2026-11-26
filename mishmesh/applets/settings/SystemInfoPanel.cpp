#include <mishmesh/applets/settings/SystemInfoPanel.h>
#include <mishmesh/core/Canvas.h>
#include <stdio.h>

namespace mishmesh {

static const uint32_t REBUILD_MS = 1000;
static const int ACTION_ROW_H = 12;
static const int ACTIONS_H    = 2 * ACTION_ROW_H;   // exactly two rows

static const char* const RESET_LABELS[2] = {
  "Factory Reset (keep identity)",
  "Factory Reset (full wipe)",
};

void SystemInfoPanel::rebuild(uint32_t now, bool keepScroll) {
  _lastBuilt = now;
  _built = true;
  _stats.clear(keepScroll);
  SystemStats s;
  if (!(_app && _app->systemStats(s))) {
    _stats.addLine("Stats unavailable");
    return;
  }
  // Self identity up top: the full 32-byte public key so it can be read off / shared
  // from the device. 8 bytes (16 hex) per row so it fits the display width without
  // ellipsis, matching the Discover detail layout. Skipped when the companion exposes
  // no key (default AppServices writes "").
  char key[65];
  key[0] = 0;
  _app->selfPublicKeyHex(key, sizeof(key), 32);
  if (key[0]) {
    _stats.addLine("Public key:");
    for (int i = 0; key[i]; i += 16) _stats.addf("%.16s", key + i);
  }
  char lines[SYSSTATS_MAX_LINES][SYSSTATS_LINE_LEN];
  int n = formatSystemStats(s, lines, SYSSTATS_MAX_LINES);
  for (int i = 0; i < n; i++) _stats.addLine(lines[i]);
}

void SystemInfoPanel::begin(AppletContext& ctx) {
  _app = ctx.app;
  _built = false;
  _confirming = false;
  _pendingRow = -1;
  _focus = Focus::Stats;
  _stats.clear();
  _actions.set(RESET_LABELS, 2);
  _list.setRowHeight(ACTION_ROW_H);
  _list.setModel(&_actions);
  _list.resetSelection();
  _list.setDrawSelection(false);   // stats region has focus first
  // The actions ride at the end of the scrolled content, not pinned to the
  // viewport: they scroll into view after the last stat line.
  _stats.setFooter(&_list, ACTIONS_H, /*divider=*/true);
}

int SystemInfoPanel::renderBody(Canvas& c, int x, int y, int w, int h) {
  uint32_t now = c.now();
  if (!_built) rebuild(now, false);
  else if (now - _lastBuilt >= REBUILD_MS) rebuild(now, true);

  _list.setDrawSelection(_focus == Focus::Actions);
  _stats.draw(c, x, y, w, h);   // actions ride as a scrolling footer inside the stats view

  if (_confirming) { _confirm.draw(c, 0, 0, c.width(), c.height()); return 100; }

  bool anim = _stats.needsAnimation() || _list.needsAnimation();
  return anim ? 33 : (int)REBUILD_MS;
}

void SystemInfoPanel::openConfirm(int row) {
  _pendingRow = row;
  // Kept short: the confirm box holds ~2 body lines, so long copy overflows behind
  // the buttons. The menu row already names which reset this is.
  _confirm.configure(row == 0
    ? "Erase data, keep identity. Can't undo."
    : "Erase all incl. identity. Can't undo.",
    /*defaultSel=*/0);   // open on Cancel: irreversible wipe, don't confirm on a stray Select
  _confirming = true;
}

bool SystemInfoPanel::onInput(InputEvent ev) {
  if (_confirming) {
    if (_confirm.onInput(ev)) {
      ConfirmResult r = _confirm.result();
      if (r != ConfirmResult::None) {
        if (r == ConfirmResult::Confirmed && _app) _app->factoryReset(_pendingRow == 0);
        _confirming = false; _pendingRow = -1;
      }
    }
    return true;   // modal swallows all input while open
  }

  if (_focus == Focus::Stats) {
    if (ev == InputEvent::NavDown && _stats.atBottom()) {
      _focus = Focus::Actions;
      _list.setSelected(0);
      return true;
    }
    return _stats.onInput(ev);   // scroll; false (Back / NavUp at top) bubbles
  }

  // Focus::Actions
  if (ev == InputEvent::NavUp && _list.selected() == 0) {
    _focus = Focus::Stats;
    return true;
  }
  if (_list.onInput(ev)) return true;   // move between the two rows
  // Select must be checked after _list.onInput: ListMenu leaves Select unconsumed
  // (only handles Nav), so it falls through here to open the confirm.
  if (ev == InputEvent::Select) { openConfirm(_list.selected()); return true; }
  return false;   // Back bubbles -> host pops the panel
}

SystemInfoPanel& systemInfoSettings() {
  static SystemInfoPanel s;
  return s;
}

}  // namespace mishmesh
