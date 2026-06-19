#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include <WiFi.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <Wire.h>
#include <RTClib.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

#define MAX_SCHEDULES 8
#define I2C_SDA_PIN 21
#define I2C_SCL_PIN 22

#define RELAY_PIN 26
#define BUTTON_PIN 27

const char *WIFI_SSID = "SEU_WIFI";
const char *WIFI_PASSWORD = "SUA_SENHA";

const char *AP_SSID = "AlimentadorPET";
const char *AP_PASSWORD = "alimentador123";

AsyncWebServer server(80);
Preferences preferences;
RTC_DS3231 rtc;

String schedulesJson = "{\"schedules\":[]}";
bool isFeeding = false;
bool rtcValid = true;
String powerMode = "Rede elétrica";

String feedingSource = "";
String feedingScheduleTime = "";
unsigned long feedingEndMillis = 0;

int lastFedDateKey = -1;
int lastFedMinute = -1;

const unsigned long SCHEDULE_CHECK_INTERVAL_MS = 1000;

const int MIN_FEED_DURATION_SEC = 1;
const int MAX_FEED_DURATION_SEC = 60;
const int DEFAULT_MANUAL_FEED_DURATION_SEC = 30;

const bool RELAY_ACTIVE_LOW = false;
const unsigned long BUTTON_DEBOUNCE_MS = 60;
const unsigned long BUTTON_LOCKOUT_MS = 1000;

bool relayActive = false;

SemaphoreHandle_t stateMutex = NULL;
SemaphoreHandle_t rtcMutex = NULL;
QueueHandle_t feedingQueue = NULL;

TaskHandle_t feedingTaskHandle = NULL;
TaskHandle_t buttonTaskHandle = NULL;
TaskHandle_t schedulerTaskHandle = NULL;

struct FeedingCommand {
  char source[16];
  char scheduleTime[8];
  int durationSec;
};

enum FeedingRequestResult {
  FEED_REQUEST_OK,
  FEED_REQUEST_BUSY,
  FEED_REQUEST_QUEUE_ERROR
};

enum FeederState {
  FEEDER_STATE_BOOTING,
  FEEDER_STATE_WAITING_AGENDA,
  FEEDER_STATE_WAITING_NEXT_FEED,
  FEEDER_STATE_FEEDING_MANUAL_WEB,
  FEEDER_STATE_FEEDING_BUTTON,
  FEEDER_STATE_FEEDING_AUTOMATIC,
  FEEDER_STATE_RTC_UNAVAILABLE,
  FEEDER_STATE_BATTERY,
  FEEDER_STATE_ERROR
};

FeederState currentState = FEEDER_STATE_BOOTING;

void lockState();
void unlockState();
bool getRtcValidSnapshot();
String getSchedulesJsonSnapshot();
void setRtcValidState(bool value);

const char *feederStateToCode(FeederState state);
const char *feederStateToText(FeederState state);
FeederState getFeederStateSnapshot();
FeederState feedingStateFromSource(const String &source);
FeederState computeOperationalStateFromSnapshot(
  bool localRtcValid,
  const String &localPowerMode,
  const String &localSchedulesJson
);
void printStateTransition(FeederState previousState, FeederState nextState, const String &reason);
void transitionToState(FeederState nextState, const String &reason);
void refreshOperationalState(const String &reason);

void sendJson(AsyncWebServerRequest *request, int statusCode, const String &json);

void setRelayOff();
void setRelayOn();
void setupActuatorPins();

void createRtosObjects();
void createApplicationTasks();

void taskFeeding(void *parameter);
void taskButton(void *parameter);
void taskScheduler(void *parameter);

FeedingRequestResult requestFeedingCycle(
  const String &source,
  int durationSec,
  const String &scheduleTime
);

void printFeedingStart(const FeedingCommand &command);
void printFeedingEnd(const FeedingCommand &command);

bool isValidTime(const String &time);
bool validateSchedulesPayload(const String &body, String &errorMessage);

void loadSchedulesFromPreferences();
bool saveSchedulesToPreferences(const String &body);

bool readRtcNow(DateTime &now);
String getCurrentTimeString();
String getCurrentDateString();

int dateKeyFromRtc(const DateTime &now);
int timeStringToMinutes(const String &time);
int currentRtcMinuteOfDay();

String calculateNextFeed();
String getSystemState();

void handleStatus(AsyncWebServerRequest *request);
void handleGetSchedules(AsyncWebServerRequest *request);
void handleSaveSchedules(AsyncWebServerRequest *request, const String &body);
void handleFeedNow(AsyncWebServerRequest *request);

void checkScheduledFeeding();

void setupRoutes();
void connectWiFiOrStartAccessPoint();
void setupRtc();

void lockState() {
  if (stateMutex != NULL) {
    xSemaphoreTake(stateMutex, portMAX_DELAY);
  }
}

void unlockState() {
  if (stateMutex != NULL) {
    xSemaphoreGive(stateMutex);
  }
}

bool getRtcValidSnapshot() {
  bool value;

  lockState();
  value = rtcValid;
  unlockState();

  return value;
}

String getSchedulesJsonSnapshot() {
  String snapshot;

  lockState();
  snapshot = schedulesJson;
  unlockState();

  return snapshot;
}

void setRtcValidState(bool value) {
  lockState();
  rtcValid = value;
  unlockState();

  refreshOperationalState(value ? "RTC válido" : "RTC indisponível");
}

const char *feederStateToCode(FeederState state) {
  switch (state) {
    case FEEDER_STATE_BOOTING:
      return "BOOTING";

    case FEEDER_STATE_WAITING_AGENDA:
      return "WAITING_AGENDA";

    case FEEDER_STATE_WAITING_NEXT_FEED:
      return "WAITING_NEXT_FEED";

    case FEEDER_STATE_FEEDING_MANUAL_WEB:
      return "FEEDING_MANUAL_WEB";

    case FEEDER_STATE_FEEDING_BUTTON:
      return "FEEDING_BUTTON";

    case FEEDER_STATE_FEEDING_AUTOMATIC:
      return "FEEDING_AUTOMATIC";

    case FEEDER_STATE_RTC_UNAVAILABLE:
      return "RTC_UNAVAILABLE";

    case FEEDER_STATE_BATTERY:
      return "BATTERY";

    case FEEDER_STATE_ERROR:
    default:
      return "ERROR";
  }
}

const char *feederStateToText(FeederState state) {
  switch (state) {
    case FEEDER_STATE_BOOTING:
      return "Inicializando";

    case FEEDER_STATE_WAITING_AGENDA:
      return "Aguardando agenda";

    case FEEDER_STATE_WAITING_NEXT_FEED:
      return "Aguardando próximo horário";

    case FEEDER_STATE_FEEDING_MANUAL_WEB:
      return "Alimentando manualmente";

    case FEEDER_STATE_FEEDING_BUTTON:
      return "Alimentando por botão físico";

    case FEEDER_STATE_FEEDING_AUTOMATIC:
      return "Alimentando automaticamente";

    case FEEDER_STATE_RTC_UNAVAILABLE:
      return "RTC indisponível";

    case FEEDER_STATE_BATTERY:
      return "Operando em bateria";

    case FEEDER_STATE_ERROR:
    default:
      return "Erro do sistema";
  }
}

FeederState getFeederStateSnapshot() {
  FeederState state;

  lockState();
  state = currentState;
  unlockState();

  return state;
}

FeederState feedingStateFromSource(const String &source) {
  if (source == "automatic") {
    return FEEDER_STATE_FEEDING_AUTOMATIC;
  }

  if (source == "button") {
    return FEEDER_STATE_FEEDING_BUTTON;
  }

  return FEEDER_STATE_FEEDING_MANUAL_WEB;
}

FeederState computeOperationalStateFromSnapshot(
  bool localRtcValid,
  const String &localPowerMode,
  const String &localSchedulesJson
) {
  if (!localRtcValid) {
    return FEEDER_STATE_RTC_UNAVAILABLE;
  }

  if (localPowerMode == "Bateria") {
    return FEEDER_STATE_BATTERY;
  }

  DynamicJsonDocument doc(2048);
  DeserializationError error = deserializeJson(doc, localSchedulesJson);

  if (error) {
    return FEEDER_STATE_ERROR;
  }

  JsonArray schedules = doc["schedules"].as<JsonArray>();

  if (schedules.isNull() || schedules.size() == 0) {
    return FEEDER_STATE_WAITING_AGENDA;
  }

  bool hasEnabledSchedule = false;

  for (JsonObject item : schedules) {
    if (item["enabled"].as<bool>()) {
      hasEnabledSchedule = true;
      break;
    }
  }

  if (!hasEnabledSchedule) {
    return FEEDER_STATE_WAITING_AGENDA;
  }

  return FEEDER_STATE_WAITING_NEXT_FEED;
}

void printStateTransition(FeederState previousState, FeederState nextState, const String &reason) {
  if (previousState == nextState) {
    return;
  }

  Serial.print("FSM: ");
  Serial.print(feederStateToCode(previousState));
  Serial.print(" -> ");
  Serial.print(feederStateToCode(nextState));
  Serial.print(" | ");
  Serial.println(reason);
}

void transitionToState(FeederState nextState, const String &reason) {
  FeederState previousState;
  bool changed = false;

  lockState();

  previousState = currentState;

  if (currentState != nextState) {
    currentState = nextState;
    changed = true;
  }

  unlockState();

  if (changed) {
    printStateTransition(previousState, nextState, reason);
  }
}

void refreshOperationalState(const String &reason) {
  bool localIsFeeding;
  bool localRtcValid;
  String localPowerMode;
  String localSchedulesJson;

  lockState();
  localIsFeeding = isFeeding;
  localRtcValid = rtcValid;
  localPowerMode = powerMode;
  localSchedulesJson = schedulesJson;
  unlockState();

  if (localIsFeeding) {
    return;
  }

  FeederState nextState = computeOperationalStateFromSnapshot(
    localRtcValid,
    localPowerMode,
    localSchedulesJson
  );

  transitionToState(nextState, reason);
}

void sendJson(AsyncWebServerRequest *request, int statusCode, const String &json) {
  request->send(statusCode, "application/json", json);
}

void setRelayOff() {
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? HIGH : LOW);

  lockState();
  relayActive = false;
  unlockState();
}

void setRelayOn() {
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? LOW : HIGH);

  lockState();
  relayActive = true;
  unlockState();
}

void setupActuatorPins() {
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? HIGH : LOW);
  pinMode(RELAY_PIN, OUTPUT);

  lockState();
  relayActive = false;
  unlockState();

  pinMode(BUTTON_PIN, INPUT_PULLUP);

  Serial.println("GPIOs de atuacao configurados.");
  Serial.print("Pino do rele: GPIO ");
  Serial.println(RELAY_PIN);
  Serial.print("Pino do botao manual: GPIO ");
  Serial.println(BUTTON_PIN);
  Serial.print("Logica do rele: ");
  Serial.println(RELAY_ACTIVE_LOW ? "ativo em LOW" : "ativo em HIGH");
}

void createRtosObjects() {
  stateMutex = xSemaphoreCreateMutex();
  rtcMutex = xSemaphoreCreateMutex();
  feedingQueue = xQueueCreate(5, sizeof(FeedingCommand));

  if (stateMutex == NULL || rtcMutex == NULL || feedingQueue == NULL) {
    Serial.println("ERRO: falha ao criar objetos FreeRTOS.");

    while (true) {
      delay(1000);
    }
  }

  Serial.println("Objetos FreeRTOS criados: mutex de estado, mutex do RTC e fila de alimentacao.");
}

void createApplicationTasks() {
  BaseType_t result;

  result = xTaskCreatePinnedToCore(
    taskFeeding,
    "TaskFeeding",
    4096,
    NULL,
    3,
    &feedingTaskHandle,
    1
  );

  if (result != pdPASS) {
    Serial.println("ERRO: falha ao criar TaskFeeding.");
  }

  result = xTaskCreatePinnedToCore(
    taskButton,
    "TaskButton",
    3072,
    NULL,
    2,
    &buttonTaskHandle,
    1
  );

  if (result != pdPASS) {
    Serial.println("ERRO: falha ao criar TaskButton.");
  }

  result = xTaskCreatePinnedToCore(
    taskScheduler,
    "TaskScheduler",
    6144,
    NULL,
    2,
    &schedulerTaskHandle,
    1
  );

  if (result != pdPASS) {
    Serial.println("ERRO: falha ao criar TaskScheduler.");
  }

  Serial.println("Tasks FreeRTOS da aplicacao criadas.");
}

bool isValidTime(const String &time) {
  if (time.length() != 5) {
    return false;
  }

  if (time.charAt(2) != ':') {
    return false;
  }

  if (!isDigit(time.charAt(0)) || !isDigit(time.charAt(1)) ||
      !isDigit(time.charAt(3)) || !isDigit(time.charAt(4))) {
    return false;
  }

  int hour = time.substring(0, 2).toInt();
  int minute = time.substring(3, 5).toInt();

  return hour >= 0 && hour <= 23 && minute >= 0 && minute <= 59;
}

bool validateSchedulesPayload(const String &body, String &errorMessage) {
  DynamicJsonDocument doc(2048);
  DeserializationError error = deserializeJson(doc, body);

  if (error) {
    errorMessage = "JSON inválido.";
    return false;
  }

  if (!doc.containsKey("schedules")) {
    errorMessage = "Campo schedules ausente.";
    return false;
  }

  JsonArray schedules = doc["schedules"].as<JsonArray>();

  if (schedules.isNull()) {
    errorMessage = "schedules deve ser uma lista.";
    return false;
  }

  if (schedules.size() > MAX_SCHEDULES) {
    errorMessage = "A agenda pode ter no máximo 8 horários.";
    return false;
  }

  String seenTimes[MAX_SCHEDULES];
  int seenCount = 0;

  for (JsonObject item : schedules) {
    if (!item.containsKey("time")) {
      errorMessage = "Item sem campo time.";
      return false;
    }

    if (!item.containsKey("durationSec")) {
      errorMessage = "Item sem campo durationSec.";
      return false;
    }

    if (!item.containsKey("enabled")) {
      errorMessage = "Item sem campo enabled.";
      return false;
    }

    String time = item["time"].as<String>();
    int durationSec = item["durationSec"].as<int>();

    if (!isValidTime(time)) {
      errorMessage = "Horário inválido: " + time;
      return false;
    }

    if (durationSec < MIN_FEED_DURATION_SEC || durationSec > MAX_FEED_DURATION_SEC) {
      errorMessage = "Duração inválida para " + time + ". Use de 1 a 60 segundos.";
      return false;
    }

    for (int i = 0; i < seenCount; i++) {
      if (seenTimes[i] == time) {
        errorMessage = "Horário duplicado: " + time;
        return false;
      }
    }

    seenTimes[seenCount] = time;
    seenCount++;
  }

  return true;
}

void loadSchedulesFromPreferences() {
  preferences.begin("petfeeder", true);
  String loadedSchedules = preferences.getString("schedules", "{\"schedules\":[]}");
  preferences.end();

  lockState();
  schedulesJson = loadedSchedules;
  unlockState();

  Serial.println("Agenda carregada:");
  Serial.println(loadedSchedules);

  refreshOperationalState("Agenda carregada da memória");
}

bool saveSchedulesToPreferences(const String &body) {
  preferences.begin("petfeeder", false);
  bool ok = preferences.putString("schedules", body) > 0;
  preferences.end();

  if (ok) {
    lockState();
    schedulesJson = body;
    unlockState();

    refreshOperationalState("Agenda salva na memória");
  }

  return ok;
}

bool readRtcNow(DateTime &now) {
  if (!getRtcValidSnapshot()) {
    return false;
  }

  if (rtcMutex != NULL) {
    xSemaphoreTake(rtcMutex, portMAX_DELAY);
  }

  now = rtc.now();

  if (rtcMutex != NULL) {
    xSemaphoreGive(rtcMutex);
  }

  return true;
}

String getCurrentTimeString() {
  DateTime now(2000, 1, 1, 0, 0, 0);

  if (!readRtcNow(now)) {
    return "--:--:--";
  }

  char buffer[9];
  snprintf(
    buffer,
    sizeof(buffer),
    "%02d:%02d:%02d",
    now.hour(),
    now.minute(),
    now.second()
  );

  return String(buffer);
}

String getCurrentDateString() {
  DateTime now(2000, 1, 1, 0, 0, 0);

  if (!readRtcNow(now)) {
    return "---- -- --";
  }

  char buffer[11];
  snprintf(
    buffer,
    sizeof(buffer),
    "%04d-%02d-%02d",
    now.year(),
    now.month(),
    now.day()
  );

  return String(buffer);
}

int dateKeyFromRtc(const DateTime &now) {
  return now.year() * 10000 + now.month() * 100 + now.day();
}

int timeStringToMinutes(const String &time) {
  if (!isValidTime(time)) {
    return -1;
  }

  int hour = time.substring(0, 2).toInt();
  int minute = time.substring(3, 5).toInt();

  return hour * 60 + minute;
}

int currentRtcMinuteOfDay() {
  DateTime now(2000, 1, 1, 0, 0, 0);

  if (!readRtcNow(now)) {
    return -1;
  }

  return now.hour() * 60 + now.minute();
}

String calculateNextFeed() {
  if (!getRtcValidSnapshot()) {
    return "Bloqueado";
  }

  String scheduleSnapshot = getSchedulesJsonSnapshot();

  DynamicJsonDocument doc(2048);
  DeserializationError error = deserializeJson(doc, scheduleSnapshot);

  if (error) {
    return "--:--";
  }

  JsonArray schedules = doc["schedules"].as<JsonArray>();

  if (schedules.isNull() || schedules.size() == 0) {
    return "--:--";
  }

  int nowMinute = currentRtcMinuteOfDay();

  if (nowMinute < 0) {
    return "--:--";
  }

  String firstEnabledTime = "";
  int firstEnabledMinute = 24 * 60 + 1;

  String nextTodayTime = "";
  int nextTodayMinute = 24 * 60 + 1;

  for (JsonObject item : schedules) {
    bool enabled = item["enabled"].as<bool>();

    if (!enabled) {
      continue;
    }

    String time = item["time"].as<String>();
    int scheduleMinute = timeStringToMinutes(time);

    if (scheduleMinute < 0) {
      continue;
    }

    if (scheduleMinute < firstEnabledMinute) {
      firstEnabledMinute = scheduleMinute;
      firstEnabledTime = time;
    }

    if (scheduleMinute > nowMinute && scheduleMinute < nextTodayMinute) {
      nextTodayMinute = scheduleMinute;
      nextTodayTime = time;
    }
  }

  if (nextTodayTime.length() > 0) {
    return nextTodayTime;
  }

  if (firstEnabledTime.length() > 0) {
    return firstEnabledTime + " amanhã";
  }

  return "--:--";
}

String getSystemState() {
  refreshOperationalState("Consulta de status");

  FeederState state = getFeederStateSnapshot();
  return String(feederStateToText(state));
}

void handleStatus(AsyncWebServerRequest *request) {
  bool localRelayActive;
  bool localRtcValid;
  String localPowerMode;
  FeederState localState;

  refreshOperationalState("GET /api/status");

  lockState();
  localRelayActive = relayActive;
  localRtcValid = rtcValid;
  localPowerMode = powerMode;
  localState = currentState;
  unlockState();

  DynamicJsonDocument doc(896);

  doc["ok"] = true;
  doc["state"] = String(feederStateToText(localState));
  doc["stateCode"] = String(feederStateToCode(localState));
  doc["currentTime"] = getCurrentTimeString();
  doc["currentDate"] = getCurrentDateString();
  doc["nextFeed"] = calculateNextFeed();
  doc["wifi"] = WiFi.status() == WL_CONNECTED;
  doc["rtcValid"] = localRtcValid;
  doc["powerMode"] = localPowerMode;
  doc["relayActive"] = localRelayActive;
  doc["relayPin"] = RELAY_PIN;
  doc["buttonPin"] = BUTTON_PIN;

  String response;
  serializeJson(doc, response);

  sendJson(request, 200, response);
}

void handleGetSchedules(AsyncWebServerRequest *request) {
  String scheduleSnapshot = getSchedulesJsonSnapshot();

  DynamicJsonDocument storedDoc(2048);
  DeserializationError error = deserializeJson(storedDoc, scheduleSnapshot);

  DynamicJsonDocument responseDoc(2048);
  responseDoc["ok"] = true;

  if (error || !storedDoc.containsKey("schedules")) {
    responseDoc.createNestedArray("schedules");
  } else {
    responseDoc["schedules"] = storedDoc["schedules"];
  }

  String response;
  serializeJson(responseDoc, response);

  sendJson(request, 200, response);
}

void handleSaveSchedules(AsyncWebServerRequest *request, const String &body) {
  String errorMessage;

  if (!validateSchedulesPayload(body, errorMessage)) {
    DynamicJsonDocument errorDoc(256);
    errorDoc["ok"] = false;
    errorDoc["error"] = errorMessage;

    String response;
    serializeJson(errorDoc, response);

    sendJson(request, 400, response);
    return;
  }

  bool saved = saveSchedulesToPreferences(body);

  if (!saved) {
    sendJson(request, 500, "{\"ok\":false,\"error\":\"Falha ao salvar agenda na memória.\"}");
    return;
  }

  DynamicJsonDocument requestDoc(2048);
  deserializeJson(requestDoc, body);
  int count = requestDoc["schedules"].as<JsonArray>().size();

  DynamicJsonDocument responseDoc(256);
  responseDoc["ok"] = true;
  responseDoc["message"] = "Agenda salva e aplicada";
  responseDoc["count"] = count;

  String response;
  serializeJson(responseDoc, response);

  sendJson(request, 200, response);
}

FeedingRequestResult requestFeedingCycle(
  const String &source,
  int durationSec,
  const String &scheduleTime
) {
  if (durationSec < MIN_FEED_DURATION_SEC) {
    durationSec = MIN_FEED_DURATION_SEC;
  }

  if (durationSec > MAX_FEED_DURATION_SEC) {
    durationSec = MAX_FEED_DURATION_SEC;
  }

  lockState();

  if (isFeeding) {
    unlockState();
    return FEED_REQUEST_BUSY;
  }

  isFeeding = true;
  feedingSource = source;
  feedingScheduleTime = scheduleTime;
  feedingEndMillis = millis() + static_cast<unsigned long>(durationSec) * 1000UL;

  unlockState();

  FeedingCommand command;
  memset(&command, 0, sizeof(command));

  source.toCharArray(command.source, sizeof(command.source));
  scheduleTime.toCharArray(command.scheduleTime, sizeof(command.scheduleTime));
  command.durationSec = durationSec;

  if (xQueueSend(feedingQueue, &command, pdMS_TO_TICKS(100)) != pdPASS) {
    lockState();
    isFeeding = false;
    feedingSource = "";
    feedingScheduleTime = "";
    feedingEndMillis = 0;
    unlockState();

    return FEED_REQUEST_QUEUE_ERROR;
  }

  return FEED_REQUEST_OK;
}

void printFeedingStart(const FeedingCommand &command) {
  Serial.println();
  Serial.println("=== CICLO DE ALIMENTACAO INICIADO ===");

  if (strcmp(command.source, "automatic") == 0) {
    Serial.println("Origem: agenda automatica");
    Serial.print("Horario programado: ");
    Serial.println(command.scheduleTime);
  } else if (strcmp(command.source, "manual") == 0) {
    Serial.println("Origem: comando manual pela pagina web");
  } else if (strcmp(command.source, "button") == 0) {
    Serial.println("Origem: push button fisico");
  } else {
    Serial.println("Origem: desconhecida");
  }

  Serial.print("Duracao: ");
  Serial.print(command.durationSec);
  Serial.println(" segundo(s)");
  Serial.println("Rele/motor acionado pela TaskFeeding.");
  Serial.println("=====================================");
  Serial.println();
}

void printFeedingEnd(const FeedingCommand &command) {
  Serial.println();
  Serial.println("=== CICLO DE ALIMENTACAO FINALIZADO ===");

  if (strcmp(command.source, "automatic") == 0) {
    Serial.println("Origem: agenda automatica");
    Serial.print("Horario programado: ");
    Serial.println(command.scheduleTime);
  } else if (strcmp(command.source, "manual") == 0) {
    Serial.println("Origem: comando manual");
  } else if (strcmp(command.source, "button") == 0) {
    Serial.println("Origem: push button fisico");
  }

  Serial.println("Rele/motor desligado pela TaskFeeding.");
  Serial.println("===========================================");
  Serial.println();
}

void taskFeeding(void *parameter) {
  FeedingCommand command;

  for (;;) {
    if (xQueueReceive(feedingQueue, &command, portMAX_DELAY) != pdPASS) {
      continue;
    }

    if (command.durationSec < MIN_FEED_DURATION_SEC) {
      command.durationSec = MIN_FEED_DURATION_SEC;
    }

    if (command.durationSec > MAX_FEED_DURATION_SEC) {
      command.durationSec = MAX_FEED_DURATION_SEC;
    }

    lockState();
    isFeeding = true;
    feedingSource = String(command.source);
    feedingScheduleTime = String(command.scheduleTime);
    feedingEndMillis = millis() + static_cast<unsigned long>(command.durationSec) * 1000UL;
    currentState = feedingStateFromSource(String(command.source));
    unlockState();

    setRelayOn();
    printFeedingStart(command);

    vTaskDelay(pdMS_TO_TICKS(static_cast<uint32_t>(command.durationSec) * 1000UL));

    setRelayOff();
    printFeedingEnd(command);

    lockState();
    isFeeding = false;
    feedingSource = "";
    feedingScheduleTime = "";
    feedingEndMillis = 0;
    unlockState();

    refreshOperationalState("Ciclo de alimentação finalizado");
  }
}

void handleFeedNow(AsyncWebServerRequest *request) {
  if (!getRtcValidSnapshot()) {
    sendJson(request, 409, "{\"ok\":false,\"error\":\"RTC inválido. Comando recusado.\"}");
    return;
  }

  FeedingRequestResult result = requestFeedingCycle(
    "manual",
    DEFAULT_MANUAL_FEED_DURATION_SEC,
    ""
  );

  if (result == FEED_REQUEST_BUSY) {
    sendJson(request, 409, "{\"ok\":false,\"error\":\"Já existe uma alimentação em andamento.\"}");
    return;
  }

  if (result == FEED_REQUEST_QUEUE_ERROR) {
    sendJson(request, 500, "{\"ok\":false,\"error\":\"Falha ao enfileirar comando de alimentação.\"}");
    return;
  }

  sendJson(request, 200, "{\"ok\":true,\"message\":\"Alimentação manual recebida pelo ESP32\"}");
}

void taskButton(void *parameter) {
  int lastButtonReadingLocal = HIGH;
  int stableButtonStateLocal = HIGH;
  unsigned long lastButtonChangeMillisLocal = 0;
  unsigned long lastButtonAcceptedMillisLocal = 0;

  for (;;) {
    int reading = digitalRead(BUTTON_PIN);
    unsigned long nowMillis = millis();

    if (reading != lastButtonReadingLocal) {
      lastButtonChangeMillisLocal = nowMillis;
      lastButtonReadingLocal = reading;
    }

    if (nowMillis - lastButtonChangeMillisLocal >= BUTTON_DEBOUNCE_MS &&
        reading != stableButtonStateLocal) {
      stableButtonStateLocal = reading;

      if (stableButtonStateLocal == LOW &&
          nowMillis - lastButtonAcceptedMillisLocal >= BUTTON_LOCKOUT_MS) {
        lastButtonAcceptedMillisLocal = nowMillis;

        Serial.println();
        Serial.println("Push button pressionado.");

        if (!getRtcValidSnapshot()) {
          Serial.println("Comando do botao ignorado: RTC invalido.");
        } else {
          FeedingRequestResult result = requestFeedingCycle(
            "button",
            DEFAULT_MANUAL_FEED_DURATION_SEC,
            ""
          );

          if (result == FEED_REQUEST_BUSY) {
            Serial.println("Comando do botao ignorado: ciclo de alimentacao em andamento.");
          } else if (result == FEED_REQUEST_QUEUE_ERROR) {
            Serial.println("Comando do botao ignorado: fila de alimentacao indisponivel.");
          }
        }
      }
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void checkScheduledFeeding() {
  if (!getRtcValidSnapshot()) {
    refreshOperationalState("TaskScheduler detectou RTC inválido");
    return;
  }

  bool localIsFeeding;

  lockState();
  localIsFeeding = isFeeding;
  unlockState();

  if (localIsFeeding) {
    return;
  }

  DateTime now(2000, 1, 1, 0, 0, 0);

  if (!readRtcNow(now)) {
    refreshOperationalState("Falha ao ler RTC");
    return;
  }

  int currentMinute = now.hour() * 60 + now.minute();
  int currentDateKey = dateKeyFromRtc(now);

  String scheduleSnapshot = getSchedulesJsonSnapshot();

  DynamicJsonDocument doc(2048);
  DeserializationError error = deserializeJson(doc, scheduleSnapshot);

  if (error) {
    transitionToState(FEEDER_STATE_ERROR, "Erro ao ler agenda JSON durante verificação automática");
    Serial.println("Erro ao ler agenda JSON durante verificacao automatica.");
    return;
  }

  JsonArray schedules = doc["schedules"].as<JsonArray>();

  if (schedules.isNull() || schedules.size() == 0) {
    refreshOperationalState("Agenda vazia durante verificação automática");
    return;
  }

  for (JsonObject item : schedules) {
    bool enabled = item["enabled"].as<bool>();

    if (!enabled) {
      continue;
    }

    String scheduleTime = item["time"].as<String>();
    int durationSec = item["durationSec"].as<int>();
    int scheduleMinute = timeStringToMinutes(scheduleTime);

    if (scheduleMinute < 0) {
      continue;
    }

    if (scheduleMinute != currentMinute) {
      continue;
    }

    lockState();
    bool alreadyFedThisMinute = lastFedDateKey == currentDateKey &&
                                lastFedMinute == currentMinute;
    unlockState();

    if (alreadyFedThisMinute) {
      return;
    }

    Serial.println();
    Serial.println("Horario programado detectado pelo RTC.");
    Serial.print("Data: ");
    Serial.print(now.year());
    Serial.print("-");
    Serial.print(now.month());
    Serial.print("-");
    Serial.println(now.day());

    Serial.print("Hora atual: ");
    Serial.print(now.hour());
    Serial.print(":");
    Serial.println(now.minute());

    Serial.print("Horario da agenda: ");
    Serial.println(scheduleTime);

    FeedingRequestResult result = requestFeedingCycle(
      "automatic",
      durationSec,
      scheduleTime
    );

    if (result == FEED_REQUEST_OK) {
      lockState();
      lastFedDateKey = currentDateKey;
      lastFedMinute = currentMinute;
      unlockState();
    }

    return;
  }

  refreshOperationalState("TaskScheduler aguardando próximo horário");
}

void taskScheduler(void *parameter) {
  for (;;) {
    checkScheduledFeeding();
    vTaskDelay(pdMS_TO_TICKS(SCHEDULE_CHECK_INTERVAL_MS));
  }
}

void setupRoutes() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(LittleFS, "/index.html", "text/html");
  });

  server.serveStatic("/", LittleFS, "/");

  server.on("/api/status", HTTP_GET, handleStatus);

  server.on("/api/schedules", HTTP_GET, handleGetSchedules);

  server.on(
    "/api/schedules",
    HTTP_POST,
    [](AsyncWebServerRequest *request) {},
    NULL,
    [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
      static String body;

      if (index == 0) {
        body = "";
      }

      for (size_t i = 0; i < len; i++) {
        body += static_cast<char>(data[i]);
      }

      if (index + len == total) {
        handleSaveSchedules(request, body);
        body = "";
      }
    }
  );

  server.on("/api/feed-now", HTTP_POST, handleFeedNow);

  server.onNotFound([](AsyncWebServerRequest *request) {
    sendJson(request, 404, "{\"ok\":false,\"error\":\"Rota não encontrada.\"}");
  });
}

void connectWiFiOrStartAccessPoint() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Conectando ao Wi-Fi");

  unsigned long startAttempt = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 10000) {
    Serial.print(".");
    delay(500);
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Wi-Fi conectado.");
    Serial.print("IP do ESP32: ");
    Serial.println(WiFi.localIP());
    return;
  }

  Serial.println("Falha ao conectar no Wi-Fi.");
  Serial.println("Iniciando modo Access Point...");

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.print("SSID do AP: ");
  Serial.println(AP_SSID);

  Serial.print("Senha do AP: ");
  Serial.println(AP_PASSWORD);

  Serial.print("IP do AP: ");
  Serial.println(WiFi.softAPIP());
}

void setupRtc() {
  Serial.println("Inicializando barramento I2C...");
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);

  Serial.println("Inicializando RTC DS3231...");

  if (rtcMutex != NULL) {
    xSemaphoreTake(rtcMutex, portMAX_DELAY);
  }

  bool rtcBeginOk = rtc.begin();

  if (rtcMutex != NULL) {
    xSemaphoreGive(rtcMutex);
  }

  if (!rtcBeginOk) {
    Serial.println("ERRO: RTC DS3231 não encontrado.");
    setRtcValidState(false);
    return;
  }

  Serial.println("RTC DS3231 encontrado.");

  if (rtcMutex != NULL) {
    xSemaphoreTake(rtcMutex, portMAX_DELAY);
  }

  bool lostPower = rtc.lostPower();

  if (lostPower) {
    Serial.println("RTC perdeu energia ou ainda não foi ajustado.");
    Serial.println("Ajustando RTC para data/hora de compilação do firmware.");

    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  DateTime now = rtc.now();

  if (rtcMutex != NULL) {
    xSemaphoreGive(rtcMutex);
  }

  Serial.print("Hora atual do RTC: ");
  Serial.print(now.year());
  Serial.print("-");
  Serial.print(now.month());
  Serial.print("-");
  Serial.print(now.day());
  Serial.print(" ");
  Serial.print(now.hour());
  Serial.print(":");
  Serial.print(now.minute());
  Serial.print(":");
  Serial.println(now.second());

  setRtcValidState(true);
}

void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("Inicializando Alimentador Automático de PET com FreeRTOS e máquina de estados...");

  createRtosObjects();

  transitionToState(FEEDER_STATE_BOOTING, "Inicialização do firmware");

  setupActuatorPins();

  if (!LittleFS.begin(true)) {
    Serial.println("Falha ao montar LittleFS.");
  } else {
    Serial.println("LittleFS montado com sucesso.");
  }

  setupRtc();

  loadSchedulesFromPreferences();
  connectWiFiOrStartAccessPoint();

  setupRoutes();

  server.begin();
  Serial.println("Servidor HTTP iniciado.");

  refreshOperationalState("Inicialização concluída");

  createApplicationTasks();

  Serial.println("Sistema inicializado. O loop principal ficara livre; rotinas rodam em tasks FreeRTOS.");
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
