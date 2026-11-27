#pragma once
#ifdef ESP32

#include <NimBLEDevice.h>
#include "Base_KB.h"

#if KBD_DEBUG
#define DBG(...) Serial.printf(__VA_ARGS__)
#else
#define DBG(...)
#endif

// --- Standard HID UUIDs (16-bit) ---
static const NimBLEUUID UUID_SVC_HID((uint16_t)0x1812);
static const NimBLEUUID UUID_CHR_BOOT_KBD_INPUT((uint16_t)0x2A22);
static const NimBLEUUID UUID_DSC_REPORT_REF((uint16_t)0x2908);

class NimBLEKeyboard : public BaseKeyboard
{
public:
    void begin();
    void loop();

private:
    // Characteristics
    NimBLERemoteCharacteristic *bootInputChr = nullptr;   // boot (0x2A22)
    NimBLERemoteCharacteristic *reportInputChr = nullptr; // report-mode (0x2A4D, reportID=1, input)

    // Connection state
    const NimBLEAdvertisedDevice *kbdDevice = nullptr;
    bool doConnect = false;
    bool subscribed = false;
    bool readyForPostAuth = false;

    uint32_t scanTimeMs = 5000;

    void tryPostAuthSetup();
    bool connectToKeyboard();
    void kbdNotifyCB(NimBLERemoteCharacteristic *chr, uint8_t *data, size_t len, bool isNotify);

    class ClientCallbacks : public NimBLEClientCallbacks
    {
        NimBLEKeyboard *_self;

    public:
        ClientCallbacks(NimBLEKeyboard *self) : _self(self) {}

        void onConnect(NimBLEClient *pClient) override
        {
            DBG("[CB] onConnect\n");
            _self->subscribed = false;
            _self->connState = KeyboardConnectionState::Connecting;
        }

        void onDisconnect(NimBLEClient *pClient, int reason) override
        {
            DBG("[CB] onDisconnect, reason = %d - restarting scan\n", reason);
            _self->connState = KeyboardConnectionState::Scanning;
            NimBLEDevice::getScan()->start(_self->scanTimeMs, false, true);
        }

        void onAuthenticationComplete(NimBLEConnInfo &connInfo) override
        {
            DBG("[CB] onAuthenticationComplete — encrypted=%d bonded=%d\n",
                connInfo.isEncrypted(), connInfo.isBonded());
            if (!connInfo.isEncrypted())
            {
                NimBLEDevice::getClientByHandle(connInfo.getConnHandle())->disconnect();
                return;
            }
            // Don't call blocking GATT ops here — runs on the BT host task.
            _self->readyForPostAuth = true;
        }
    };
    ClientCallbacks clientCallbacks{this};

    class ScanCallbacks : public NimBLEScanCallbacks
    {

        NimBLEKeyboard *_self;

    public:
        ScanCallbacks(NimBLEKeyboard *self) : _self(self) {}

        void onResult(const NimBLEAdvertisedDevice *advertisedDevice) override
        {
            if (advertisedDevice->isAdvertisingService(UUID_SVC_HID))
            {
                DBG("Found HID device: %s\n", advertisedDevice->toString().c_str());
                NimBLEDevice::getScan()->stop();
                _self->kbdDevice = advertisedDevice;
                _self->doConnect = true;
            }
        }

        void onScanEnd(const NimBLEScanResults &results, int reason) override
        {
            DBG("Scan ended (reason %d) - restarting\n", reason);
            NimBLEDevice::getScan()->start(_self->scanTimeMs, false, true);
        }
    };
    ScanCallbacks scanCallbacks{this};
};

#endif