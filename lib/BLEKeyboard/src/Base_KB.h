#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Unshifted and shifted ASCII, indexed by HID keyboard usage ID.
// Covers 0x04-0x38 (letters, digits, and the common punctuation/control keys).
// Note that Shift+Enter is handled with a special branch so that Enter can be an event
static const char keycode_to_ascii[] = {
    /*0x00*/ 0, 0, 0, 0,
    /*0x04*/ 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
    'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
    /*0x1e*/ '1', '2', '3', '4', '5', '6', '7', '8', '9', '0',
    /*0x28*/ 0, 0, '\b', '\t', ' ', '-', '=', '[', ']', '\\', '#', ';', '\'', '`', ',', '.', '/'};

static const char keycode_to_ascii_shifted[] = {
    /*0x00*/ 0, 0, 0, 0,
    /*0x04*/ 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
    'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
    /*0x1e*/ '!', '@', '#', '$', '%', '^', '&', '*', '(', ')',
    /*0x28*/ '\n', 0, '\b', '\t', ' ', '_', '+', '{', '}', '|', '~', ':', '"', '~', '<', '>', '?'};

template <typename T, uint8_t N>
class CharRingBuffer
{
public:
    static constexpr size_t CAPACITY = 32;

    bool push(T v)
    {
        size_t nextHead = (head_ + 1) % CAPACITY;
        if (nextHead == tail_)
        {
            tail_ = (tail_ + 1) % CAPACITY; // drop oldest rather than block
        }
        buf_[head_] = v;
        head_ = nextHead;
        return true;
    }

    bool pop(T &v)
    {
        if (tail_ == head_)
            return false;
        v = buf_[tail_];
        tail_ = (tail_ + 1) % CAPACITY;
        return true;
    }

    size_t available() const
    {
        size_t h = head_, t = tail_; // snapshot once, in case producer writes concurrently
        return (h >= t) ? (h - t) : (CAPACITY - t + h);
    }

    bool empty() const { return head_ == tail_; }

private:
    T buf_[CAPACITY] = {};
    volatile size_t head_ = 0;
    volatile size_t tail_ = 0;
};

enum class KeyboardConnectionState
{
    Disconnected,
    Scanning,
    Connecting,
    Paired
};

enum class KeyEvent : uint8_t
{
    None = 0,
    Up,
    Down,
    Left,
    Right,
    Delete, // forward delete, HID 0x4C
    Home,
    End,
    PageUp,
    PageDown,
    Escape,
    Enter,
};

// --- Two possible input report shapes ---
typedef struct __attribute__((packed))
{
    uint8_t modifier;
    uint8_t reserved;
    uint8_t keycode[6];
} hid_boot_keyboard_t; // 8 bytes — standard HOGP boot report

typedef struct __attribute__((packed))
{
    uint8_t modifier;
    uint8_t keycode[6];
} hid_report_keyboard_t; // 7 bytes — Report-mode input, no reserved byte

class BaseKeyboard
{
public:
    KeyboardConnectionState connState = KeyboardConnectionState::Disconnected;

    size_t available();
    size_t availableEvent();
    bool readChar(char &c);
    bool readEvent(KeyEvent &c);
    bool connected();
    virtual void begin();
    virtual void loop();

protected:
    void handleKeyReport(uint8_t modifier, const uint8_t *keycodes);

    uint8_t lastKeycodes[6] = {0};
    CharRingBuffer<char, 32> keyQueue;
    CharRingBuffer<KeyEvent, 8> keyEventQueue;
};
