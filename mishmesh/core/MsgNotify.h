#pragma once

#include <stdint.h>

namespace mishmesh {

// How an incoming message is shown. Both UIs route through this so a message
// wakes, banners or bubbles under the same rules everywhere.
enum class MsgAlert : uint8_t { None, WakeAndBanner, Banner, Bubble };

// A dark panel stays dark unless the chat may wake it; a lit one banners on
// the home screen and only bubbles over anything else.
inline MsgAlert msgAlertFor(bool panelOn, bool wakeAllowed, bool atHome) {
  if (!panelOn) return wakeAllowed ? MsgAlert::WakeAndBanner : MsgAlert::None;
  return atHome ? MsgAlert::Banner : MsgAlert::Bubble;
}

}  // namespace mishmesh
