#include "Base_KB.h"

// --- Decode + queue ---
void BaseKeyboard::handleKeyReport(uint8_t modifier, const uint8_t *keycodes)
{
    bool shift = modifier & 0x22; // either left or right shift

    for (int i = 0; i < 6; i++)
    {
        uint8_t kc = keycodes[i];
        if (kc == 0)
            continue;

        bool wasAlreadyPressed = false;
        for (int j = 0; j < 6; j++)
        {
            if (lastKeycodes[j] == kc)
            {
                wasAlreadyPressed = true;
                break;
            }
        }
        if (wasAlreadyPressed)
            continue;

        switch (kc)
        {
        case 0x28: // Enter -> event, Shift+Enter -> '\n'
            if (shift)
                keyQueue.push('\n');
            else
                keyEventQueue.push(KeyEvent::Enter);
            break;
        case 0x29:
            keyEventQueue.push(KeyEvent::Escape);
            break; // was '\e' in the char table
        case 0x4A:
            keyEventQueue.push(KeyEvent::Home);
            break;
        case 0x4C:
            keyEventQueue.push(KeyEvent::Delete);
            break;
        case 0x4D:
            keyEventQueue.push(KeyEvent::End);
            break;
        case 0x4F:
            keyEventQueue.push(KeyEvent::Right);
            break;
        case 0x50:
            keyEventQueue.push(KeyEvent::Left);
            break;
        case 0x51:
            keyEventQueue.push(KeyEvent::Down);
            break;
        case 0x52:
            keyEventQueue.push(KeyEvent::Up);
            break;
        case 0x4B:
            keyEventQueue.push(KeyEvent::PageUp);
            break;
        case 0x4E:
            keyEventQueue.push(KeyEvent::PageDown);
            break;
        default:
            if (kc < sizeof(keycode_to_ascii))
            {
                char c = shift ? keycode_to_ascii_shifted[kc] : keycode_to_ascii[kc];
                if (c != 0)
                    keyQueue.push(c);
            }
            break;
        }

        // Unrecognized keycodes (F-keys, media keys, etc.) are silently
        // dropped for now
    }
    memcpy(lastKeycodes, keycodes, 6);
}

size_t BaseKeyboard::available()
{
    return keyQueue.available();
}

bool BaseKeyboard::readChar(char &c)
{
    return keyQueue.pop(c);
}

size_t BaseKeyboard::availableEvent()
{
    return keyEventQueue.available();
}

bool BaseKeyboard::readEvent(KeyEvent &c)
{
    return keyEventQueue.pop(c);
}

bool BaseKeyboard::connected()
{
    return connState == KeyboardConnectionState::Paired;
}