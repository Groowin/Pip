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

#define LINK_SVC "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define LINK_RX  "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define LINK_TX  "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
#define LINK_QN        6          // кезектегі жолдар саны
#define LINK_LINE_MAX  4000       // бір жолдың ең үлкен ұзындығы

class Link : public BLEServerCallbacks, public BLECharacteristicCallbacks {
 public:
  volatile bool connected = false;
  bool up = false;                // true = жарнама (advertising) рұқсат етілген

  void begin(const char *name) {
    if (!inited) {
      BLEDevice::init(name);
      BLEDevice::setMTU(185);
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
    if (connected) server->disconnect(server->getConnId());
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
  void onConnect(BLEServer *) override { connected = true; chunk = 20; }
  void onDisconnect(BLEServer *) override {
    connected = false;
    acc = ""; drop = false;
    if (up) BLEDevice::startAdvertising();
  }
  void onMtuChanged(BLEServer *, esp_ble_gatts_cb_param_t *param) override {
    int m = (int)param->mtu.mtu - 3;
    if (m > 20 && m < 400) chunk = (size_t)m;
  }
  void onWrite(BLECharacteristic *c) override {
    String v = c->getValue();
    for (size_t i = 0; i < v.length(); i++) feed(v[i]);
  }

 private:
  bool inited = false;
  BLEServer *server = nullptr;
  BLECharacteristic *tx = nullptr;
  volatile size_t chunk = 20;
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
