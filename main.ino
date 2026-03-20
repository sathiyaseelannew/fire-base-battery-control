#include <WiFi.h>
#include <Firebase_ESP_Client.h>

// ================= WIFI =================
#define WIFI_SSID "vivo"
#define WIFI_PASSWORD "nosignal"

// ================= FIREBASE =================
#define API_KEY "AIzaSyDW9O00O0aKPIOKM4E8v1ARpKlTAxrjBa0"
#define DATABASE_URL "https://esp32-c4997-default-rtdb.asia-southeast1.firebasedatabase.app/"

// ================= UART =================
#define RXD2 16
#define TXD2 17

// ================= RELAY =================
#define RELAY1 2
#define RELAY2 5

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

bool signupOK = false;
bool firebaseInit;
// ================= DATA =================
volatile float realVoltage = 0;
volatile int adcValue = 0;
bool firebaseEnable = true;
void firebaseiniti(){
    // Firebase config
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  if (Firebase.signUp(&config, &auth, "", "")) {
    Serial.println("Firebase signup OK");
    signupOK = true;
  } else {
    Serial.printf("Signup error: %s\n", config.signer.signupError.message.c_str());
  }
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
}
void wificonnect(){
   WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
   Serial.println("\nWiFi Connected");
}
// ================= UART TASK =================
void Task_UART(void *pvParameters) {

  char buffer[50];

  while (1) {

    if (Serial2.available()) {

      int len = Serial2.readBytesUntil('\n', buffer, sizeof(buffer) - 1);
      buffer[len] = '\0';

      int adc, v_int, v_dec;

      if (sscanf(buffer, "%d,%d.%d", &adc, &v_int, &v_dec) == 3) {
        adcValue = adc;
        realVoltage = v_int + (v_dec / 1000.0);
      }

      Serial.print("ADC: ");
      Serial.println(adcValue);

      Serial.print("Voltage: ");
      Serial.println(realVoltage, 3);
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// ================= SINGLE FIREBASE TASK =================
void Task_Firebase(void *pvParameters) {

  while (1) {
    //wifi reconnect
    if (WiFi.status() != WL_CONNECTED) {
       wificonnect();
      firebaseInit = false;
    }

    // 🔥 Firebase reconnect
    if (!firebaseInit) {
      Serial.println("Reconnecting Firebase...");
      firebaseiniti();
    }
    if (signupOK && Firebase.ready()) {

      // 🔹 Read enable flag
      if (Firebase.RTDB.getInt(&fbdo, "/control/firebase_enable")) {
        firebaseEnable = fbdo.intData();
      }

      // 🔹 Relay control
      if (Firebase.RTDB.getInt(&fbdo, "/control/relay1")) {
        digitalWrite(RELAY1, fbdo.intData() ? LOW : HIGH);
      }

      if (Firebase.RTDB.getInt(&fbdo, "/control/relay2")) {
        digitalWrite(RELAY2, fbdo.intData() ? LOW : HIGH);
      }

      // 🔹 Send data
      if (firebaseEnable) {
        Firebase.RTDB.setFloat(&fbdo, "/sensor/voltage", realVoltage);
        Firebase.RTDB.setInt(&fbdo, "/sensor/raw", adcValue);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(500)); // 🔥 important (reduce load)
  }
}

// ================= SETUP =================
void setup() {

  Serial.begin(115200);
  Serial2.begin(115200, SERIAL_8N1, RXD2, TXD2);

  pinMode(RELAY1, OUTPUT);
  pinMode(RELAY2, OUTPUT);

  digitalWrite(RELAY1, HIGH); // OFF
  digitalWrite(RELAY2, HIGH); // OFF

  // WiFi connect
  wificonnect();
  firebaseiniti();

  // ================= TASKS =================
  xTaskCreatePinnedToCore(Task_UART, "UART", 4096, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(Task_Firebase, "Firebase", 10000, NULL, 1, NULL, 0);
}

void loop() {}
