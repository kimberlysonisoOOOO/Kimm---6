
#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <FirebaseClient.h>
#include <DHT.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>

#define API_KEY       "AIzaSyCxIAtN-u44ftpWa_K4U6eKr-aUnRdfy6E"
#define USER_EMAIL    "kimberlysoniso7@gmail.com"
#define USER_PASSWORD "KIMBERLYSONISO2005"

#define DATABASE_URL \
  "https://kimberly-dd5cb-default-rtdb.europe-west1.firebasedatabase.app"

// ============================================================
// WIFI PORTAL SETTINGS
// ============================================================

const char* AP_SSID = "Kimberly esp";

// ============================================================
// HARDWARE PINS
// ============================================================

#define DHT_PIN 4
#define DHT_TYPE DHT11

#define RELAY1_PIN 26
#define RELAY2_PIN 27

// Relay module is ACTIVE LOW.
#define RELAY_ON LOW
#define RELAY_OFF HIGH

// ============================================================
// TIMING
// ============================================================

const unsigned long SAMPLE_INTERVAL_MS = 10000;

const unsigned long RELAY_SYNC_INTERVAL_MS = 1000;

const long GMT_OFFSET_SEC = 8L * 60L * 60L;
const int DAYLIGHT_OFFSET_SEC = 0;

// ============================================================
// OBJECTS
// ============================================================

DHT dht(DHT_PIN, DHT_TYPE);

WebServer server(80);

Preferences preferences;

WiFiClientSecure ssl_client;

using AsyncClient = AsyncClientClass;
AsyncClient aClient(ssl_client);

UserAuth user_auth(
  API_KEY,
  USER_EMAIL,
  USER_PASSWORD
);

FirebaseApp app;

RealtimeDatabase Database;

// ============================================================
// VARIABLES
// ============================================================

bool relay1State = false;
bool relay2State = false;

unsigned long lastSampleMs = 0;
unsigned long lastRelaySyncMs = 0;

bool firebaseRelayInitialized = false;

// ============================================================
// TIME FUNCTIONS
// ============================================================

bool isValidEpoch(time_t epoch) {

  return epoch >= 1704067200;

}

String dateFromEpoch(time_t epoch) {

  struct tm timeinfo;

  localtime_r(&epoch, &timeinfo);

  char buffer[16];

  strftime(
    buffer,
    sizeof(buffer),
    "%Y-%m-%d",
    &timeinfo
  );

  return String(buffer);

}

String timeFromEpoch(time_t epoch) {

  struct tm timeinfo;

  localtime_r(&epoch, &timeinfo);

  char buffer[16];

  strftime(
    buffer,
    sizeof(buffer),
    "%H:%M:%S",
    &timeinfo
  );

  return String(buffer);

}

void initializeTime() {

  configTime(
    GMT_OFFSET_SEC,
    DAYLIGHT_OFFSET_SEC,
    "pool.ntp.org",
    "time.google.com"
  );

  Serial.println("[TIME] Synchronizing time...");

  struct tm timeinfo;

  if (getLocalTime(&timeinfo, 15000)) {

    Serial.println("[TIME] Synchronized.");

    Serial.println(
      dateFromEpoch(time(nullptr)) +
      " " +
      timeFromEpoch(time(nullptr))
    );

  } else {

    Serial.println(
      "[TIME ERROR] NTP synchronization failed."
    );

  }

}

// ============================================================
// WEBSITE FILE HANDLER
// ============================================================

void handleFile(String path, String contentType) {

  if (!LittleFS.exists(path)) {

    server.send(
      404,
      "text/plain",
      "File not found: " + path
    );

    Serial.println("[FILE ERROR] Missing: " + path);

    return;

  }

  File file = LittleFS.open(path, "r");

  server.streamFile(file, contentType);

  file.close();

}

// ============================================================
// CUSTOM WIFI PORTAL
// ============================================================

void startWiFiPortal() {

  Serial.println();

  Serial.println("====================================");
  Serial.println("[Wi-Fi] STARTING KIMBERLY WIFI PORTAL");
  Serial.println("====================================");

  WiFi.disconnect(true);

  WiFi.mode(WIFI_AP);

  bool apStarted = WiFi.softAP(AP_SSID);

  if (!apStarted) {

    Serial.println(
      "[Wi-Fi ERROR] Failed to start access point."
    );

    delay(3000);

    ESP.restart();

    return;

  }

  Serial.println("[Wi-Fi] Access Point Started.");

  Serial.print("[Wi-Fi] Name: ");
  Serial.println(AP_SSID);

  Serial.print("[Wi-Fi] Open browser: http://");
  Serial.println(WiFi.softAPIP());

  // WiFi configuration page
  server.on("/", HTTP_GET, []() {

    handleFile("/wifi.html", "text/html");

  });

  // Save WiFi credentials
  server.on("/save", HTTP_POST, []() {

    String ssid = server.arg("ssid");

    String password = server.arg("pass");

    ssid.trim();

    if (ssid.length() == 0) {

      server.send(
        400,
        "text/plain",
        "WiFi network name is required."
      );

      return;

    }

    if (password.length() > 0 && password.length() < 8) {

      server.send(
        400,
        "text/plain",
        "WiFi password must be at least 8 characters."
      );

      return;

    }

    Serial.println("[Wi-Fi] Saving new credentials...");

    preferences.begin("wifi", false);

    preferences.putString("ssid", ssid);

    preferences.putString("password", password);

    preferences.end();

    server.send(
      200,
      "text/html",
      "<!DOCTYPE html>"
      "<html><head>"
      "<meta name='viewport' content='width=device-width, initial-scale=1'>"
      "<title>WiFi Saved</title>"
      "</head>"
      "<body style='font-family:Arial;text-align:center;padding:40px;"
      "background:#fff0f6;color:#c02670;'>"
      "<h2>WiFi Settings Saved! 💗</h2>"
      "<p>Kimberly ESP32 is restarting.</p>"
      "<p>Please wait while it connects to your WiFi.</p>"
      "</body></html>"
    );

    Serial.println("[Wi-Fi] Credentials saved.");

    Serial.println("[Wi-Fi] Restarting ESP32...");

    delay(2000);

    ESP.restart();

  });

  server.onNotFound([]() {

    server.sendHeader(
      "Location",
      "http://192.168.4.1/",
      true
    );

    server.send(
      302,
      "text/plain",
      ""
    );

  });

  server.begin();

  Serial.println("[WEB SERVER] WiFi portal is ready.");

  // Keep portal running while configuring WiFi
  while (true) {

    server.handleClient();

    delay(2);

  }

}

// ============================================================
// WIFI INITIALIZATION
// ============================================================

void initializeWiFi() {

  Serial.println();

  Serial.println("[Wi-Fi] Checking saved credentials...");

  preferences.begin("wifi", true);

  String savedSSID =
    preferences.getString("ssid", "");

  String savedPassword =
    preferences.getString("password", "");

  preferences.end();

  // No saved credentials
  if (savedSSID.length() == 0) {

    Serial.println(
      "[Wi-Fi] No saved WiFi credentials."
    );

    startWiFiPortal();

    return;

  }

  // Connect to saved WiFi
  WiFi.mode(WIFI_STA);

  Serial.print("[Wi-Fi] Connecting to: ");

  Serial.println(savedSSID);

  WiFi.begin(
    savedSSID.c_str(),
    savedPassword.c_str()
  );

  unsigned long startTime = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startTime < 20000
  ) {

    delay(500);

    Serial.print(".");

  }

  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("[Wi-Fi ERROR] Connection failed.");

    Serial.println(
      "[Wi-Fi] Opening Kimberly setup portal."
    );

    startWiFiPortal();

    return;

  }

  Serial.println("[Wi-Fi] Connected successfully!");

  Serial.print("[Wi-Fi] IP Address: ");

  Serial.println(WiFi.localIP());

}

// ============================================================
// FIREBASE INITIALIZATION
// ============================================================

void initializeFirebase() {

  Serial.println("[Firebase] Initializing...");

  ssl_client.setInsecure();

  initializeApp(
    aClient,
    app,
    getAuth(user_auth)
  );

  app.getApp<RealtimeDatabase>(Database);

  Database.url(DATABASE_URL);

  Serial.println("[Firebase] Initialization started.");

}

// ============================================================
// FIREBASE UPLOAD SENSOR READING
// ============================================================

bool uploadReading(float temperature, float humidity) {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("[Firebase] No WiFi connection.");

    return false;

  }

  if (!app.ready()) {

    Serial.println(
      "[Firebase] Authentication not ready."
    );

    return false;

  }

  time_t now = time(nullptr);

  if (!isValidEpoch(now)) {

    Serial.println("[TIME ERROR] Invalid timestamp.");

    return false;

  }

  String path =
    "/ESP32_Data/" +
    dateFromEpoch(now) +
    "/" +
    timeFromEpoch(now);

  String json =
    "{\"temperature\":" +
    String(temperature, 2) +
    ",\"humidity\":" +
    String(humidity, 2) +
    "}";

  bool success = Database.set<object_t>(
    aClient,
    path,
    object_t(json)
  );

  if (success) {

    Serial.println("[Firebase] Upload successful.");

    Serial.println("[Firebase] Path: " + path);

    return true;

  }

  Serial.printf(
    "[Firebase ERROR] Code: %d | %s\n",
    aClient.lastError().code(),
    aClient.lastError().message().c_str()
  );

  return false;

}

// ============================================================
// DHT11 SENSOR
// ============================================================

void sampleSensor() {

  float temperature = dht.readTemperature();

  float humidity = dht.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {

    Serial.println(
      "[DHT11 ERROR] Failed to read sensor. Check wiring."
    );

    return;

  }

  Serial.println();

  Serial.println("========== SENSOR READING ==========");

  Serial.printf(
    "Temperature: %.1f C\n",
    temperature
  );

  Serial.printf(
    "Humidity: %.1f %%\n",
    humidity
  );

  if (!isValidEpoch(time(nullptr))) {

    Serial.println(
      "[TIME ERROR] Waiting for valid time."
    );

    return;

  }

  uploadReading(temperature, humidity);

  Serial.println("====================================");

}

// ============================================================
// RELAY CONTROL
// ============================================================

void applyRelayStates() {

  digitalWrite(
    RELAY1_PIN,
    relay1State ? RELAY_ON : RELAY_OFF
  );

  digitalWrite(
    RELAY2_PIN,
    relay2State ? RELAY_ON : RELAY_OFF
  );

}

void setRelay(int relayNumber, bool state) {

  if (relayNumber == 1) {

    relay1State = state;

    digitalWrite(
      RELAY1_PIN,
      relay1State ? RELAY_ON : RELAY_OFF
    );

    Serial.printf(
      "[RELAY] LED 1: %s\n",
      relay1State ? "ON" : "OFF"
    );

  }

  else if (relayNumber == 2) {

    relay2State = state;

    digitalWrite(
      RELAY2_PIN,
      relay2State ? RELAY_ON : RELAY_OFF
    );

    Serial.printf(
      "[RELAY] LED 2: %s\n",
      relay2State ? "ON" : "OFF"
    );

  }

}

// ============================================================
// FIREBASE RELAY SYNCHRONIZATION
// ============================================================

void syncRelaysFromFirebase() {

  if (WiFi.status() != WL_CONNECTED) {

    return;

  }

  if (!app.ready()) {

    return;

  }

  // ==========================================
  // READ LED 1 COMMAND
  // ==========================================

  bool led1Command = Database.get<bool>(
    aClient,
    "/LED_Control/LED1"
  );

  if (aClient.lastError().code() != 0) {

    Serial.printf(
      "[Firebase ERROR] LED1 Read: %d | %s\n",
      aClient.lastError().code(),
      aClient.lastError().message().c_str()
    );

    return;

  }

  // ==========================================
  // READ LED 2 COMMAND
  // ==========================================

  bool led2Command = Database.get<bool>(
    aClient,
    "/LED_Control/LED2"
  );

  if (aClient.lastError().code() != 0) {

    Serial.printf(
      "[Firebase ERROR] LED2 Read: %d | %s\n",
      aClient.lastError().code(),
      aClient.lastError().message().c_str()
    );

    return;

  }

  // ==========================================
  // APPLY LED 1 COMMAND
  // ==========================================

  if (
    !firebaseRelayInitialized ||
    relay1State != led1Command
  ) {

    setRelay(1, led1Command);

    bool statusSaved = Database.set<bool>(
      aClient,
      "/LED_Status/LED1",
      led1Command
    );

    if (statusSaved) {

      Serial.println(
        "[Firebase] LED1 status updated."
      );

    } else {

      Serial.printf(
        "[Firebase ERROR] LED1 status: %d | %s\n",
        aClient.lastError().code(),
        aClient.lastError().message().c_str()
      );

    }

  }

  // ==========================================
  // APPLY LED 2 COMMAND
  // ==========================================

  if (
    !firebaseRelayInitialized ||
    relay2State != led2Command
  ) {

    setRelay(2, led2Command);

    bool statusSaved = Database.set<bool>(
      aClient,
      "/LED_Status/LED2",
      led2Command
    );

    if (statusSaved) {

      Serial.println(
        "[Firebase] LED2 status updated."
      );

    } else {

      Serial.printf(
        "[Firebase ERROR] LED2 status: %d | %s\n",
        aClient.lastError().code(),
        aClient.lastError().message().c_str()
      );

    }

  }

  firebaseRelayInitialized = true;

  Serial.println(
    "[Firebase] Relay synchronization completed."
  );

}

// ============================================================
// WEBSITE ROUTES
// ============================================================

void setupWebRoutes() {

  // Main dashboard
  server.on("/", HTTP_GET, []() {

    handleFile("/index.html", "text/html");

  });

  // CSS
  server.on("/style.css", HTTP_GET, []() {

    handleFile("/style.css", "text/css");

  });

  // JavaScript
  server.on("/app.js", HTTP_GET, []() {

    handleFile("/app.js", "application/javascript");

  });

  // WiFi page
  server.on("/wifi.html", HTTP_GET, []() {

    handleFile("/wifi.html", "text/html");

  });

  // Local relay status
  server.on("/relay-status", HTTP_GET, []() {

    String json = "{";

    json += "\"LED1\":";
    json += relay1State ? "true" : "false";

    json += ",\"LED2\":";
    json += relay2State ? "true" : "false";

    json += "}";

    server.send(
      200,
      "application/json",
      json
    );

  });

  // Local relay control
  server.on("/relay", HTTP_GET, []() {

    if (
      !server.hasArg("relay") ||
      !server.hasArg("state")
    ) {

      server.send(
        400,
        "application/json",
        "{\"success\":false,\"message\":\"Missing parameters\"}"
      );

      return;

    }

    int relayNumber =
      server.arg("relay").toInt();

    String state =
      server.arg("state");

    state.toLowerCase();

    if (relayNumber != 1 && relayNumber != 2) {

      server.send(
        400,
        "application/json",
        "{\"success\":false,\"message\":\"Invalid relay\"}"
      );

      return;

    }

    if (state != "on" && state != "off") {

      server.send(
        400,
        "application/json",
        "{\"success\":false,\"message\":\"Invalid state\"}"
      );

      return;

    }

    bool turnOn = (state == "on");

    setRelay(relayNumber, turnOn);

    String json = "{\"success\":true,";

    json += "\"relay\":";
    json += String(relayNumber);

    json += ",\"state\":\"";
    json += state;
    json += "\"}";

    server.send(
      200,
      "application/json",
      json
    );

  });

  // Unknown pages
  server.onNotFound([]() {

    server.send(
      404,
      "text/plain",
      "404 - Page not found"
    );

  });

  server.begin();

  Serial.println("[WEB SERVER] Started.");

}

// ============================================================
// LITTLEFS INITIALIZATION
// ============================================================

void initializeLittleFS() {

  Serial.println("[LittleFS] Mounting filesystem...");

  if (!LittleFS.begin(true)) {

    Serial.println("[LittleFS ERROR] Mount failed.");

    return;

  }

  Serial.println("[LittleFS] Mounted successfully.");

  Serial.println("[LittleFS] Website files:");

  Serial.println(
    LittleFS.exists("/index.html")
      ? "  index.html FOUND"
      : "  index.html MISSING"
  );

  Serial.println(
    LittleFS.exists("/style.css")
      ? "  style.css FOUND"
      : "  style.css MISSING"
  );

  Serial.println(
    LittleFS.exists("/app.js")
      ? "  app.js FOUND"
      : "  app.js MISSING"
  );

  Serial.println(
    LittleFS.exists("/wifi.html")
      ? "  wifi.html FOUND"
      : "  wifi.html MISSING"
  );

}

// ============================================================
// SETUP
// ============================================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();

  Serial.println("====================================");

  Serial.println("       KIMBERLY ACTIVITY 6");

  Serial.println(" ESP32 + DHT11 + FIREBASE + RELAY");

  Serial.println("====================================");

  // ==========================================
  // INITIALIZE RELAY PINS SAFELY
  // ==========================================

  pinMode(RELAY1_PIN, OUTPUT);

  pinMode(RELAY2_PIN, OUTPUT);

  digitalWrite(RELAY1_PIN, RELAY_OFF);

  digitalWrite(RELAY2_PIN, RELAY_OFF);

  relay1State = false;

  relay2State = false;

  Serial.println("[RELAY] Both LEDs initialized OFF.");

  // ==========================================
  // INITIALIZE DHT11
  // ==========================================

  dht.begin();

  Serial.println("[DHT11] Initialized.");

  // ==========================================
  // INITIALIZE LITTLEFS
  // ==========================================

  initializeLittleFS();

  // ==========================================
  // CONNECT WIFI OR START PORTAL
  // ==========================================

  initializeWiFi();

  // ==========================================
  // SYNCHRONIZE TIME
  // ==========================================

  initializeTime();

  // ==========================================
  // INITIALIZE FIREBASE
  // ==========================================

  initializeFirebase();

  // ==========================================
  // START DASHBOARD ROUTES
  // ==========================================

  setupWebRoutes();

  Serial.println();

  Serial.println("====================================");

  Serial.println("[SYSTEM] ACTIVITY 6 READY");

  Serial.print("[WEBSITE] http://");

  Serial.println(WiFi.localIP());

  Serial.println("[Firebase] Waiting for authentication...");

  Serial.println("====================================");

}

// ============================================================
// LOOP
// ============================================================

void loop() {

  // Firebase background processing
  app.loop();

  // Website requests
  server.handleClient();

  // ==========================================
  // FIREBASE RELAY CONTROL
  // ==========================================

  if (
    millis() - lastRelaySyncMs >= RELAY_SYNC_INTERVAL_MS
  ) {

    lastRelaySyncMs = millis();

    syncRelaysFromFirebase();

  }

  // ==========================================
  // DHT11 SENSOR READING
  // ==========================================

  if (
    millis() - lastSampleMs >= SAMPLE_INTERVAL_MS
  ) {

    lastSampleMs = millis();

    sampleSensor();

  }

  delay(2);

}
