/*
 * NimBLE HID Keyboard Client for ESP32
 *
 * Connects to generic keyboards using BLE
 *
 * Set KBD_DEBUG to 1 for verbose scan/pairing/raw-byte logging.
 */

#ifdef ESP32

#include <Arduino.h>
#include "NimBLE_KB.h"

void NimBLEKeyboard::kbdNotifyCB(NimBLERemoteCharacteristic *chr, uint8_t *data, size_t len, bool isNotify)
{
#if KBD_DEBUG
  DBG("[RAW %u bytes] ", (unsigned)len);
  for (size_t i = 0; i < len; i++)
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

// Post-auth setup, run from loop() to avoid blocking the BT host task
void NimBLEKeyboard::tryPostAuthSetup()
{
  if (subscribed)
    return;

  bool anySubscribed = false;
  if (bootInputChr && bootInputChr->canNotify())
  {
    bool ok = bootInputChr->subscribe(true, [this](NimBLERemoteCharacteristic *chr, uint8_t *data, size_t len, bool isNotify)
                                      { kbdNotifyCB(chr, data, len, isNotify); });
    DBG("Boot keyboard subscribe %s\n", ok ? "succeeded" : "failed");
    anySubscribed |= ok;
  }
  if (reportInputChr && reportInputChr->canNotify())
  {
    bool ok = reportInputChr->subscribe(true, [this](NimBLERemoteCharacteristic *chr, uint8_t *data, size_t len, bool isNotify)
                                        { kbdNotifyCB(chr, data, len, isNotify); });
    DBG("Report (ID 1) subscribe %s\n", ok ? "succeeded" : "failed");
    anySubscribed |= ok;
  }
  subscribed = anySubscribed;

  if (anySubscribed)
  {
    connState = KeyboardConnectionState::Paired;
    DBG("Keyboard Paired");
  }
}

bool NimBLEKeyboard::connectToKeyboard()
{
  NimBLEClient *pClient = nullptr;

  if (NimBLEDevice::getCreatedClientCount())
  {
    pClient = NimBLEDevice::getClientByPeerAddress(kbdDevice->getAddress());
    if (pClient)
    {
      if (!pClient->connect(kbdDevice, false))
        return false;
    }
    else
    {
      pClient = NimBLEDevice::getDisconnectedClient();
    }
  }

  if (!pClient)
  {
    if (NimBLEDevice::getCreatedClientCount() >= NIMBLE_MAX_CONNECTIONS)
      return false;
    pClient = NimBLEDevice::createClient();
    pClient->setClientCallbacks(&clientCallbacks, false);
    pClient->setConnectTimeout(5 * 1000);

    if (!pClient->connect(kbdDevice))
    {
      NimBLEDevice::deleteClient(pClient);
      return false;
    }
  }

  if (!pClient->isConnected() && !pClient->connect(kbdDevice))
  {
    return false;
  }

  DBG("Connected to: %s\n", pClient->getPeerAddress().toString().c_str());

  NimBLERemoteService *hidSvc = pClient->getService(UUID_SVC_HID);
  if (!hidSvc)
  {
    pClient->disconnect();
    return false;
  }

  bootInputChr = hidSvc->getCharacteristic(UUID_CHR_BOOT_KBD_INPUT);
  reportInputChr = nullptr;

  for (auto &chr : hidSvc->getCharacteristics(true))
  {
    NimBLERemoteDescriptor *reportRef = chr->getDescriptor(UUID_DSC_REPORT_REF);
    if (!reportRef)
      continue;
    std::string val = reportRef->readValue();
    if (val.size() < 2)
      continue;
    uint8_t reportId = (uint8_t)val[0];
    uint8_t reportType = (uint8_t)val[1];
    if (reportId == 1 && reportType == 1 && chr->canNotify())
    {
      reportInputChr = chr;
      break;
    }
  }

  if (!bootInputChr && !reportInputChr)
  {
    DBG("No usable keyboard input characteristic found\n");
    pClient->disconnect();
    return false;
  }

  DBG("Requesting secure connection...\n");
  if (!pClient->secureConnection())
  {
    pClient->disconnect();
    return false;
  }

  return true;
}

void NimBLEKeyboard::begin()
{
  NimBLEDevice::init("ESP32-HID-Client");
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEDevice::setSecurityAuth(true, false, false); // bond, no MITM, legacy pairing

  NimBLEScan *pScan = NimBLEDevice::getScan();
  pScan->setScanCallbacks(&scanCallbacks, false);
  pScan->setInterval(100);
  pScan->setWindow(100);
  pScan->setActiveScan(true);
  pScan->start(scanTimeMs);

  connState = KeyboardConnectionState::Scanning;
  DBG("Scanning for HID devices\n");
}

void NimBLEKeyboard::loop()
{
  if (readyForPostAuth)
  {
    readyForPostAuth = false;
    tryPostAuthSetup();
  }

  if (doConnect)
  {
    doConnect = false;
    if (!connectToKeyboard())
    {
      connState = KeyboardConnectionState::Scanning;
      NimBLEDevice::getScan()->start(scanTimeMs, false, true);
    }
  }
}

#endif