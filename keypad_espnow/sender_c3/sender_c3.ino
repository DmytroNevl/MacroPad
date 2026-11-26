/*
 * ПЕРЕДАВАЧ (ESP32-C3)
 * Матриця 4 рядки x 3 стовпці (12 кнопок)
 */
 
#include <WiFi.h>
#include <esp_now.h>
 
// КОНСТАНТИ
const uint8_t ROWS = 4;
const uint8_t COLS = 3;
const uint8_t NUM_KEYS = ROWS * COLS;

const uint8_t rowPins[ROWS] = {4, 5, 6, 7};  
const uint8_t colPins[COLS] = {0, 1, 3};     
 
const uint32_t DEBOUNCE_MS = 20;           
 
// MAC-адреса приймача S3
uint8_t receiverMac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
 
// ПАКЕТ ДАНИХ
typedef struct __attribute__((packed)) {
  uint8_t  key;      // номер кнопки 0..11 яка змінила стан
  uint8_t  pressed;  // 1 = натиснуто 0 = відпущено
  uint16_t mask;     // біти всіх кнопок що зараз затиснуті 
} KeyMessage;
 
// СТАН 
bool rawState[NUM_KEYS];       // останнє читання
bool stableState[NUM_KEYS];    // стан
uint32_t changedAt[NUM_KEYS];  // коли останнє значення востаннє змінилося
bool espNowReady = false;
 
// СКАНУВАННЯ МАТРИЦІ
void scanMatrix(bool out[]) {
  for (uint8_t c = 0; c < COLS; c++) {
    pinMode(colPins[c], OUTPUT);
    digitalWrite(colPins[c], LOW);
    delayMicroseconds(10); 
 
    for (uint8_t r = 0; r < ROWS; r++) {
      out[r * COLS + c] = (digitalRead(rowPins[r]) == LOW);
    }
 
    pinMode(colPins[c], INPUT); 
  }
}
 
// ВІДПРАВКА 
void sendKeyEvent(uint8_t key, bool pressed) {
  KeyMessage msg;
  msg.key = key;
  msg.pressed = pressed ? 1 : 0;
  msg.mask = 0;
  for (uint8_t i = 0; i < NUM_KEYS; i++) {
    if (stableState[i]) msg.mask |= (uint16_t)(1u << i);
  }
 
  Serial.printf("Кнопка %u %s (mask=0x%03X)\n", key, pressed ? "натиснута" : "відпущена", msg.mask);
 
  if (!espNowReady) return;
 
  esp_err_t result = esp_now_send(receiverMac, (const uint8_t *)&msg, sizeof(msg));
  if (result != ESP_OK) {
    Serial.printf("Помилка esp_now_send: %d\n", result);
  }
}
 
// SETUP / LOOP
void setup() {
  Serial.begin(115200);
  delay(500);
 
  for (uint8_t r = 0; r < ROWS; r++) pinMode(rowPins[r], INPUT_PULLUP);
  for (uint8_t c = 0; c < COLS; c++) pinMode(colPins[c], INPUT);
 
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  Serial.print("MAC цієї плати: ");
  Serial.println(WiFi.macAddress());
 
  if (esp_now_init() != ESP_OK) {
    Serial.println("Не вдалося запустити ESP-NOW");
    return;
  }
 
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, receiverMac, 6);
  peer.channel = 0;      // 0 = поточний канал
  peer.encrypt = false;
 
  if (esp_now_add_peer(&peer) != ESP_OK) {
    Serial.println("Не вдалося додати приймач (peer)");
    return;
  }
 
  espNowReady = true;
  Serial.println("Передавач готовий");
}
 
void loop() {
  bool current[NUM_KEYS];
  scanMatrix(current);
  uint32_t now = millis();
 
  for (uint8_t i = 0; i < NUM_KEYS; i++) {
    //  Зміну сигналу, скид таймер
    if (current[i] != rawState[i]) {
      rawState[i] = current[i];
      changedAt[i] = now;
    }
 
    // Сигнал не змінюється значить зміна стану
    if (rawState[i] != stableState[i] && (now - changedAt[i]) >= DEBOUNCE_MS) {
      stableState[i] = rawState[i];
      sendKeyEvent(i, stableState[i]);
    }
  }
 
  delay(1);
}
 