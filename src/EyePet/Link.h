// Link.h - телефонмен (Android Chrome, Web Bluetooth) BLE байланысы.
//
// КҮЙІ: платада да, құрастырғышта да ӘЛІ СЫНАЛМАҒАН. API Arduino-ESP32 3.3.11 ресми UART мысалынан алынған.
// Протокол: Nordic UART Service. Телефон RX-ке жол жазады (әр команда \n-мен аяқталады),
// жауап TX арқылы notify болып келеді. Команда пішімі Serial командаларымен бірдей.
//
// Ескерту: PcControl.h (блютуз пернетақта) да BLEDevice::init шақырады. Екеуін бірге қоспа:
// ENABLE_PC_CONTROL 0 күйінде қалсын.
#pragma once
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <BLESecurity.h>
#include "BLEHIDDevice.h"

#define LINK_SVC "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define LINK_RX  "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define LINK_TX  "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
#define LINK_QN        6          // кезектегі жолдар саны
#define LINK_LINE_MAX  4000       // бір жолдың ең үлкен ұзындығы

// Телефонға «Дауыс командасы» (Consumer Control 0xCF) пернесін жіберетін HID сипаттамасы: Android Google Assistant-ты ашады
static const uint8_t LINK_HID_MAP[] = {
  0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01, 0x15, 0x00, 0x26, 0xFF, 0x03,
  0x19, 0x00, 0x2A, 0xFF, 0x03, 0x75, 0x10, 0x95, 0x01, 0x81, 0x00, 0xC0};

class Link : public BLEServerCallbacks, public BLECharacteristicCallbacks {
 public:
  volatile bool connected = false;
  volatile uint8_t conns = 0;     // қосылған клиент саны (телефонның HID және Link беті бір мезгілде болуы мүмкін)
  volatile uint32_t lastRxAt = 0;
  bool up = false;                // true = жарнама (advertising) рұқсат етілген
  bool hidWanted = false;         // begin()-ге дейін қойылады: Bluetooth пернетақта (Google шақыру) қосулы
  // Link беті шынымен сөйлесіп тұр ма (HID ғана қосылған кезде процессорды жылдамдатпаймыз)
  bool active() { return connected && (millis() - lastRxAt < 120000UL); }
  bool advNeeded() { return up && conns < (hidWanted ? 2 : 1); }
  // Телефонға «Дауыс командасы» пернесін басып-жіберу
  // Телефон HID-қа жазылған ба (Link беті ғана қосылса, HID перне телефонға жетпейді)
  bool hidReady() {
    if (!hidInput || conns == 0) return false;
    BLE2902 *d = (BLE2902 *)hidInput->getDescriptorByUUID(BLEUUID((uint16_t)0x2902));
    return d && d->getNotifications();
  }
  // Телефон жұптасу тізімін тазалау (жұптасу бұзылса: телефоннан «Ұмыту» + осы)
  int forgetBonds() {
    int n = esp_ble_get_bond_device_num();
    if (n <= 0) return 0;
    esp_ble_bond_dev_t *list = (esp_ble_bond_dev_t *)malloc(sizeof(esp_ble_bond_dev_t) * n);
    if (!list) return -1;
    int k = n;
    esp_ble_get_bond_device_list(&k, list);
    for (int i = 0; i < k; i++) esp_ble_remove_bond_device(list[i].bd_addr);
    free(list);
    return k;
  }
  int bonds() { return inited ? esp_ble_get_bond_device_num() : 0; }
  bool voiceKey() {
    if (!hidReady()) return false;
    uint8_t on[2] = {0xCF, 0x00}, off[2] = {0x00, 0x00};
    hidInput->setValue(on, 2); hidInput->notify();
    delay(120);
    hidInput->setValue(off, 2); hidInput->notify();
    return true;
  }

  void begin(const char *name) {
    if (!inited) {
      BLEDevice::init(name);
      server = BLEDevice::createServer();
      server->setCallbacks(this);
      BLEService *svc = server->createService(LINK_SVC);
      tx = svc->createCharacteristic(LINK_TX, BLECharacteristic::PROPERTY_NOTIFY);
      tx->addDescriptor(new BLE2902());
      BLECharacteristic *rx = svc->createCharacteristic(
        LINK_RX, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
      rx->setCallbacks(this);
      svc->start();
      BLEAdvertising *adv = server->getAdvertising();
      adv->addServiceUUID(LINK_SVC);
      adv->setScanResponse(true);
      if (hidWanted) {
        hid = new BLEHIDDevice(server);
        hidInput = hid->inputReport(1);
        hid->manufacturer()->setValue("EyePet");
        hid->pnp(0x02, 0xe502, 0xa111, 0x0210);
        hid->hidInfo(0x00, 0x01);
        BLESecurity *sec = new BLESecurity();
        sec->setAuthenticationMode(ESP_LE_AUTH_BOND);
        sec->setCapability(ESP_IO_CAP_NONE);                                   // «Just Works»: Android PIN сұрамай жұптасады
        sec->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
        sec->setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
        hid->reportMap((uint8_t *)LINK_HID_MAP, sizeof(LINK_HID_MAP));
        hid->startServices();
        hid->setBatteryLevel(100);
        adv->setAppearance(0x03C1);
        adv->addServiceUUID(hid->hidService()->getUUID());
      }
      inited = true;
    }
    up = true;
    server->getAdvertising()->start();
  }

  // Өшіру: жарнаманы тоқтатып, қосылған телефонды ажыратады (стек жадта қалады, сондықтан қайта қосу сенімді).
  void end() {
    up = false;
    if (!inited) return;
    BLEDevice::stopAdvertising();
    if (connected) { server->disconnect(server->getConnId()); }
  }

  // Дайын жолды кезектен алу (loop ішінен шақырылады)
  bool pop(String &out) {
    if (tail == head) return false;
    out = q[tail];
    q[tail] = "";
    portENTER_CRITICAL(&mux);
    tail = (tail + 1) % LINK_QN;
    portEXIT_CRITICAL(&mux);
    return true;
  }

  // Телефонға бір жол жіберу (notify, MTU бойынша бөліп)
  void send(const String &s) {
    if (!connected || !tx) return;
    String t = s + "\n";
    size_t n = t.length(), off = 0;
    while (off < n) {
      size_t k = n - off;
      if (k > chunk) k = chunk;
      tx->setValue((uint8_t *)t.c_str() + off, k);
      tx->notify();
      off += k;
      delay(6);
    }
  }

  // ---- BLE callbacks (BLE тапсырмасында орындалады) ----
  void onConnect(BLEServer *) override {
    conns++;
    connected = true;
    lastRxAt = millis();
    if (hidWanted && conns < 2 && up) BLEDevice::startAdvertising();      // екінші клиентке (Link беті) орын қалдырамыз
  }
  void onDisconnect(BLEServer *) override {
    if (conns) conns--;
    connected = conns > 0;
    if (!connected) {
      acc = ""; drop = false;
      if (hidInput) { BLE2902 *d = (BLE2902 *)hidInput->getDescriptorByUUID(BLEUUID((uint16_t)0x2902)); if (d) d->setNotifications(false); }   // ескі жазылым қалмасын
    }
    if (up) BLEDevice::startAdvertising();
  }
  void onWrite(BLECharacteristic *c) override {
    lastRxAt = millis();
    String v = c->getValue();
    for (size_t i = 0; i < v.length(); i++) feed(v[i]);
  }

 private:
  bool inited = false;
  BLEServer *server = nullptr;
  BLECharacteristic *tx = nullptr;
  BLEHIDDevice *hid = nullptr;
  BLECharacteristic *hidInput = nullptr;
  static const size_t chunk = 20;   // әр MTU-да жұмыс істейтін notify өлшемі
  String acc;                      // жиналып жатқан жол
  bool drop = false;               // тым ұзын жолдың қалғанын \n-ге дейін тастау
  String q[LINK_QN];
  volatile uint8_t head = 0, tail = 0;
  portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

  void feed(char ch) {
    if (ch == '\n' || ch == '\r') {
      if (!drop && acc.length()) {
        uint8_t nh = (head + 1) % LINK_QN;
        if (nh != tail) {          // кезек толса, жолды тастаймыз
          q[head] = acc;
          portENTER_CRITICAL(&mux);
          head = nh;
          portEXIT_CRITICAL(&mux);
        }
      }
      acc = ""; drop = false;
    } else if (!drop) {
      if (acc.length() < LINK_LINE_MAX) acc += ch;
      else { acc = ""; drop = true; }
    }
  }
};
