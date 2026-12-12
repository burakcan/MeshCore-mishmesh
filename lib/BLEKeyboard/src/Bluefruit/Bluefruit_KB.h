#pragma once
#ifdef NRF52_PLATFORM

#include <bluefruit.h>
#include "Base_KB.h"

#if KBD_DEBUG
#define DBG(...) Serial.printf(__VA_ARGS__)
#else
#define DBG(...)
#endif

class BluefruitKeyboard : public BaseKeyboard
{
public:
    BluefruitKeyboard()
    {
        instance_ptr = this;
    }
    ~BluefruitKeyboard()
    {
        instance_ptr = nullptr;
    }
    void registerServices();
    void begin();
    void loop();
    void setMainSecurity(bool mitm, bool display, bool yes_no, bool keyboard)
    {
        _mitm = mitm;
        _display = display;
        _yes_no = yes_no;
        _keyboard = keyboard;
    }

private:
    static BluefruitKeyboard *instance_ptr;
    uint16_t hidConnHandle = BLE_CONN_HANDLE_INVALID;
    bool hidSecuredHandled = false;
    bool subscribed = false;
    bool _mitm = false, _display = false, _yes_no = false, _keyboard = false;

    void pollHidSecurity();
    void tryPostAuthSetup();
    void restoreMainRoleSecurity();
    void _kbdNotifyCB(BLEClientCharacteristic *chr, uint8_t *data, uint16_t len);
    void _connect_callback(uint16_t conn_handle);
    void _disconnect_callback(uint16_t conn_handle, uint8_t reason);

    static void kbdNotifyCB(BLEClientCharacteristic *chr, uint8_t *data, uint16_t len)
    {
        instance_ptr->_kbdNotifyCB(chr, data, len);
    }

    static void connect_callback(uint16_t conn_handle)
    {
        instance_ptr->_connect_callback(conn_handle);
    }

    static void disconnect_callback(uint16_t conn_handle, uint8_t reason)
    {
        instance_ptr->_disconnect_callback(conn_handle, reason);
    }
};

#endif