#pragma once

#ifdef ESP32
#include "NimBLE/NimBLE_KB.h"
using BLEKeyboard = NimBLEKeyboard;
#elif defined(NRF52_PLATFORM)
#include "Bluefruit/Bluefruit_KB.h"
using BLEKeyboard = BluefruitKeyboard;
#endif

extern BLEKeyboard ble_kb;
