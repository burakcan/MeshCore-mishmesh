/*
 * BLE HID Keyboard Client for nRF52 (Bluefruit)
 * Adafruit_nRF52_Arduino / Bluefruit52Lib
 *
 */

#ifdef NRF52_PLATFORM
#include <bluefruit.h>
#include "Bluefruit_KB.h"

static const uint8_t MAX_REPORT_SLOTS = 5; // Bluefruit's array-discover max per call

BLEClientService hidService(UUID16_SVC_HUMAN_INTERFACE_DEVICE);
BLEClientCharacteristic kbdBootInput(UUID16_CHR_BOOT_KEYBOARD_INPUT_REPORT);
BLEClientCharacteristic reportSlots[MAX_REPORT_SLOTS] =
    {
        BLEClientCharacteristic(UUID16_CHR_REPORT),
        BLEClientCharacteristic(UUID16_CHR_REPORT),
        BLEClientCharacteristic(UUID16_CHR_REPORT),
        BLEClientCharacteristic(UUID16_CHR_REPORT),
        BLEClientCharacteristic(UUID16_CHR_REPORT),
};

BluefruitKeyboard *BluefruitKeyboard::instance_ptr = nullptr;

// Restore the main role's MITM and IOCaps as they are temporarily overriden to pair the keyboard
// Security settings are only used during pairing and persist for the device
// However they need to be returned to the calling device's settings so that it can use its own BLE
void BluefruitKeyboard::restoreMainRoleSecurity()
{
    DBG("Restoring main-role security settings...\n");
    Bluefruit.Security.setMITM(_mitm);
    Bluefruit.Security.setIOCaps(_display, _yes_no, _keyboard);
}

void BluefruitKeyboard::_kbdNotifyCB(BLEClientCharacteristic *chr, uint8_t *data, uint16_t len)
{
#if KBD_DEBUG
    DBG("[RAW %u bytes from handle %u] ", (unsigned)len, chr->valueHandle());
    for (uint16_t i = 0; i < len; i++)
        DBG("%02X ", data[i]);
    DBG("\n");
#endif

    if (len == sizeof(hid_boot_keyboard_t))
    {
        hid_boot_keyboard_t r;
        memcpy(&r, data, sizeof(r));
        handleKeyReport(r.modifier, r.keycode);
    }
    else if (len == sizeof(hid_report_keyboard_t))
    {
        hid_report_keyboard_t r;
        memcpy(&r, data, sizeof(r));
        handleKeyReport(r.modifier, r.keycode);
    }
    // Any other length (media-key / vendor reports, etc.) is ignored.
}

// --- Post-auth setup ---
void BluefruitKeyboard::tryPostAuthSetup()
{
    if (subscribed)
        return;

    restoreMainRoleSecurity();

    bool anySubscribed = false;

    if (kbdBootInput.discovered())
    {
        kbdBootInput.setNotifyCallback(kbdNotifyCB);
        bool ok = kbdBootInput.enableNotify();
        DBG("Boot keyboard subscribe %s\n", ok ? "succeeded" : "failed");
        anySubscribed |= ok;
    }

    for (uint8_t i = 0; i < MAX_REPORT_SLOTS; i++)
    {
        if (!reportSlots[i].discovered())
            continue;
        reportSlots[i].setNotifyCallback(kbdNotifyCB);
        bool ok = reportSlots[i].enableNotify();
        DBG("Report slot %u subscribe %s\n", i, ok ? "succeeded" : "failed");
        anySubscribed |= ok;
    }

    subscribed = anySubscribed;

    if (anySubscribed)
    {
        connState = KeyboardConnectionState::Paired;
        Serial.printf("[Keyboard] Paired and ready.\n");
    }
}

// Connection is polled for 'secured', NOT via the shared
// Bluefruit.Security.setSecuredCallback() singleton, since that
// callback slot may already be owned by another role
void BluefruitKeyboard::pollHidSecurity()
{
    if (hidConnHandle == BLE_CONN_HANDLE_INVALID || hidSecuredHandled)
        return;

    static uint32_t lastPollLog = 0;
    BLEConnection *conn = Bluefruit.Connection(hidConnHandle);

#if KBD_DEBUG
    uint32_t now = millis();
    if (now - lastPollLog > 1000)
    { // log once a second while waiting, not every loop() tick
        DBG("Polling security: conn=%p secured=%s\n", (void *)conn, (conn && conn->secured()) ? "true" : "false");
        lastPollLog = now;
    }
#endif

    if (conn && conn->secured())
    {
        hidSecuredHandled = true;
        tryPostAuthSetup();
    }
}

void BluefruitKeyboard::_connect_callback(uint16_t conn_handle)
{
    DBG("[CB] Connected, handle=%u\n", conn_handle);
    hidConnHandle = conn_handle;
    hidSecuredHandled = false;
    subscribed = false;
    connState = KeyboardConnectionState::Connecting;

    BLEConnection *conn = Bluefruit.Connection(conn_handle);

    DBG("Discovering HID service...\n");
    if (!hidService.discover(conn_handle))
    {
        DBG("HID service not found\n");
        conn->disconnect();
        return;
    }

    kbdBootInput.discover();
    DBG("Boot keyboard input discovered: %s\n", kbdBootInput.discovered() ? "yes" : "no");

    BLEClientCharacteristic *reportPtrs[MAX_REPORT_SLOTS];
    for (uint8_t i = 0; i < MAX_REPORT_SLOTS; i++)
    {
        reportPtrs[i] = &reportSlots[i];
    }
    uint8_t foundCount = Bluefruit.Discovery.discoverCharacteristic(conn_handle, reportPtrs, MAX_REPORT_SLOTS);
    DBG("Discovered %u Report (0x2A4D) characteristic(s)\n", foundCount);

    if (!kbdBootInput.discovered() && foundCount == 0)
    {
        DBG("No usable keyboard input characteristic found\n");
        conn->disconnect();
        return;
    }

    // Temporarily force Just Works for this pairing request
    // Most keyboards only support Just Works or PIN
    DBG("Switching security to Just Works for HID pairing...\n");
    Bluefruit.Security.setMITM(false);
    Bluefruit.Security.setIOCaps(false, false, false); // display=no, yesno=no, keyboard=no -> IO_CAPS_NONE

    DBG("Requesting pairing...\n");
    bool pairOk = conn->requestPairing();
    DBG("requestPairing() returned: %s\n", pairOk ? "true" : "false");
}

void BluefruitKeyboard::_disconnect_callback(uint16_t conn_handle, uint8_t reason)
{
    DBG("[CB] Disconnected, reason = 0x%02X\n", reason);
    if (conn_handle == hidConnHandle)
    {
        hidConnHandle = BLE_CONN_HANDLE_INVALID;
        hidSecuredHandled = false;
        subscribed = false;
    }
    connState = KeyboardConnectionState::Scanning;
}

static void scan_callback(ble_gap_evt_adv_report_t *report)
{
    DBG("Found HID device, connecting...\n");
    Bluefruit.Central.connect(report);
}

// Call this BEFORE your existing Bluefruit.begin(1, 1).
void BluefruitKeyboard::registerServices()
{
    hidService.begin();

    kbdBootInput.begin(&hidService);

    for (uint8_t i = 0; i < MAX_REPORT_SLOTS; i++)
    {
        reportSlots[i].begin(&hidService);
    }
}

// Call this AFTER your existing Bluefruit.begin(1, 1).
void BluefruitKeyboard::begin()
{

    Bluefruit.Central.setConnectCallback(connect_callback);
    Bluefruit.Central.setDisconnectCallback(disconnect_callback);

    Bluefruit.Scanner.setRxCallback(scan_callback);
    Bluefruit.Scanner.restartOnDisconnect(true);
    Bluefruit.Scanner.setInterval(160, 80);
    Bluefruit.Scanner.filterService(hidService);
    Bluefruit.Scanner.useActiveScan(true);
    Bluefruit.Scanner.start(0);

    connState = KeyboardConnectionState::Scanning;
    DBG("Scanning for HID devices\n");
}

void BluefruitKeyboard::loop()
{
    pollHidSecurity();
}
#endif