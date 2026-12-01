// PcControl.h - платаны блютуз арқылы компьютердің "медиа пернетақтасы" ету (дыбыс, play/pause).
//
// КҮЙІ: Arduino-ESP32 3.3.11 ядросымен нақты құрастыру (compile) тексерілген, қате жоқ.
// Бірақ НАҚТЫ ПЛАТАДА жұмыс істейтіні әлі тексерілмеген (жұптау, дыбыс деңгейі).
// Құрастыру қатесі шықса, EyePet.ino ішінде ENABLE_PC_CONTROL 0 күйінде қалдыр.
//
// Қосқаннан кейін: компьютердің Bluetooth баптауларынан "EyePet" құрылғысын тауып, жұпта (pair).
#pragma once
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLEHIDDevice.h>

// Consumer Control (мультимедиа) HID сипаттамасы: 16 биттік бір пернелік код, report ID = 1
static const uint8_t PC_REPORT_MAP[] = {
  0x05, 0x0C,        // Usage Page (Consumer)
  0x09, 0x01,        // Usage (Consumer Control)
  0xA1, 0x01,        // Collection (Application)
  0x85, 0x01,        //   Report ID (1)
  0x15, 0x00,        //   Logical Minimum (0)
  0x26, 0xFF, 0x03,  //   Logical Maximum (0x03FF)
  0x19, 0x00,        //   Usage Minimum (0)
  0x2A, 0xFF, 0x03,  //   Usage Maximum (0x03FF)
  0x75, 0x10,        //   Report Size (16)
  0x95, 0x01,        //   Report Count (1)
  0x81, 0x00,        //   Input (Data, Array)
  0xC0               // End Collection
};

#define PC_VOL_UP       0x00E9
#define PC_VOL_DOWN     0x00EA
#define PC_MUTE         0x00E2
#define PC_PLAY_PAUSE   0x00CD
#define PC_NEXT         0x00B5
#define PC_PREV         0x00B6

class PcControl : public BLEServerCallbacks {
 public:
  volatile bool connected = false;

  void begin(const char *name) {
    BLEDevice::init(name);
    server = BLEDevice::createServer();
    server->setCallbacks(this);
    hid = new BLEHIDDevice(server);
    input = hid->inputReport(1);
    hid->pnp(0x02, 0xe502, 0xa111, 0x0210);
    hid->hidInfo(0x00, 0x01);
    hid->reportMap((uint8_t *)PC_REPORT_MAP, sizeof(PC_REPORT_MAP));
    hid->startServices();
    hid->setBatteryLevel(100);

    BLEAdvertising *adv = server->getAdvertising();
    adv->setAppearance(0x03C0);                 // Generic HID
    adv->addServiceUUID(hid->hidService()->getUUID());
    adv->start();
  }

  // Бір рет басу: кодты жібер, содан кейін босат
  void press(uint16_t code) {
    if (!connected || !input) return;
    uint8_t down[2] = {(uint8_t)(code & 0xFF), (uint8_t)(code >> 8)};
    uint8_t up[2] = {0, 0};
    input->setValue(down, 2);
    input->notify();
    delay(10);
    input->setValue(up, 2);
    input->notify();
  }

  void onConnect(BLEServer *) override { connected = true; }
  void onDisconnect(BLEServer *) override {
    connected = false;
    BLEDevice::startAdvertising();
  }

 private:
  BLEServer *server = nullptr;
  BLEHIDDevice *hid = nullptr;
  BLECharacteristic *input = nullptr;
};
