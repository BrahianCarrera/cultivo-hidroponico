#include <Arduino.h>
#include <WiFi.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include "DHT.h"
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>

// =================== CONFIGURACIÓN FIREBASE ===================
#define ENABLE_USER_AUTH
#define ENABLE_DATABASE
#include <FirebaseClient.h>

#define FIREBASE_URL "https://cultivo-hidro-default-rtdb.firebaseio.com/"
#define FIREBASE_EMAIL "cultivohidro759@gmail.com"
#define FIREBASE_PASSWORD "3148860071h"
#define FIREBASE_API_KEY "AIzaSyAMBLi6pqFIEx6uOP4wRgfZtVtM49DxDek"

// Objetos Firebase
WiFiClientSecure ssl_client;
AsyncClientClass async_client;
UserAuth user_auth(FIREBASE_API_KEY, FIREBASE_EMAIL, FIREBASE_PASSWORD);
FirebaseApp app;
RealtimeDatabase Database;

bool firebaseInitialized = false;
unsigned long lastFirebaseDataSend = 0;
const unsigned long FIREBASE_DATA_INTERVAL = 120000; // 2 minutos
unsigned long lastFirebaseHistorySend = 0;
const unsigned long FIREBASE_HISTORY_INTERVAL = 600000; // 10 minutos
unsigned long lastFirebaseControlRead = 0;
const unsigned long FIREBASE_CONTROL_INTERVAL = 5000; // 5 segundos

// =================== CONFIGURACIÓN ===================
#define WIFI_SSID "Poco Andres"
#define WIFI_PASSWORD "Andres1999"

// Pines sensores y actuadores
#define PH_PIN 10
#define SOIL_PIN 11
#define LED_WIFI_PIN 12
#define DHT_PIN 4
#define NIVEL_PIN 17
#define RELAY_BOMBA 18
#define RELAY_VALVULA 5

// DHT
#define DHTTYPE DHT22
DHT dht(DHT_PIN, DHTTYPE);

// =================== TELEGRAM ===================
#define BOT_TOKEN "8455839717:AAHnAR2C6LH_YLYbgEUoCTqUm8qy4YPD7C8"
#define CHAT_ID "1595976531"

// Lista de usuarios autorizados
// const char* CHAT_IDS[] = {"1595976531", "7162242048"}; //real
const char *CHAT_IDS[] = {"1595976531"}; // prueba
const int NUM_CHAT_IDS = 1;

WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);

// =================== RTOS ===================
#define RTOS_DELAY(ms) vTaskDelay((ms) / portTICK_PERIOD_MS)

TaskHandle_t TaskSensorsHandle = NULL;
TaskHandle_t TaskRiegoHandle = NULL;
TaskHandle_t TaskWifiHandle = NULL;
TaskHandle_t TaskTelegramHandle = NULL;
TaskHandle_t TaskFirebaseHandle = NULL;

// =================== WIFI + NTP ===================
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "time.nist.gov", -5 * 3600, 60000);

// =================== VARIABLES GLOBALES ===================
volatile float lastPH = 0.0;
volatile int lastSoil = 0;
volatile float lastTemp = 0.0;
volatile float lastHum = 0.0;
volatile bool nivelAguaOK = false;
volatile bool wifiConectado = false;

// Control de sistema
volatile bool cicloActivo = false;
volatile unsigned long cicloStart = 0;
volatile unsigned long lastPumpActivation = 0;
volatile bool bombaEncendida = false;
volatile bool llenandoTanque = false;
volatile bool valvulaManual = false;
volatile bool bombaManual = false;
volatile bool valvulaManual = false;
volatile bool bombaManual = false;

// Control de tiempo
volatile unsigned long ultimaHoraSincronizada = 0;
volatile int ultimaHora = 7;
// Control de tiempo
volatile unsigned long ultimaHoraSincronizada = 0;
volatile int ultimaHora = 7;
volatile int ultimoMinuto = 0;
volatile int ultimoSegundo = 0;
volatile bool horaSincronizada = false;

// Configuraciones del usuario
volatile unsigned long TIEMPO_RIEGO = 10 * 60 * 1000;
volatile unsigned long TIEMPO_DESCANSO = 8 * 60 * 1000;
volatile unsigned long TIEMPO_RIEGO = 10 * 60 * 1000;
volatile unsigned long TIEMPO_DESCANSO = 8 * 60 * 1000;
volatile int HORA_INICIO_RIEGO = 7;
volatile int HORA_FIN_RIEGO = 17;
volatile int HORA_INICIO_LLENADO = 18;
volatile int HORA_FIN_LLENADO = 6;
volatile int HORA_ext_ini1 = 21;
volatile int HORA_ext_ini2 = 3;
volatile int HORA_ext_ini3 = 23;
volatile int HORA_ext_ini1 = 21;
volatile int HORA_ext_ini2 = 3;
volatile int HORA_ext_ini3 = 23;
volatile bool MEDIR_PH = true;

// Sensor de humedad del suelo
volatile int SOIL_WET_VALUE = 1200;
volatile int SOIL_DRY_VALUE = 4095;
// Sensor de humedad del suelo
volatile int SOIL_WET_VALUE = 1200;
volatile int SOIL_DRY_VALUE = 4095;
volatile int lastSoilPercent = 0;

// =================== FUNCIONES AUXILIARES ===================
String formatTime(int hours, int minutes, int seconds)
{
  String h = hours < 10 ? "0" + String(hours) : String(hours);
  String m = minutes < 10 ? "0" + String(minutes) : String(minutes);
  String s = seconds < 10 ? "0" + String(seconds) : String(seconds);
  return h + ":" + m + ":" + s;
}

String getISOTime()
{
  unsigned long epochTime = timeClient.getEpochTime();
  struct tm *ptm = gmtime((time_t *)&epochTime);

  char buf[30];
  // Formato ISO 8601: YYYY-MM-DDTHH:MM:SSZ
  snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
           ptm->tm_year + 1900,
           ptm->tm_mon + 1,
           ptm->tm_mday,
           ptm->tm_hour,
           ptm->tm_min,
           ptm->tm_sec);

  return String(buf);
}

bool autorizado(String id)
{
  for (int i = 0; i < NUM_CHAT_IDS; i++)
  {
    if (id == CHAT_IDS[i])
      return true;
  }
  return false;
}

void obtenerHoraActual(int &hora, int &minuto, int &segundo)
{
  if (wifiConectado)
  {
    if (!horaSincronizada || (millis() - ultimaHoraSincronizada > 30 * 60 * 1000))
    {
      if (timeClient.update())
      {
        hora = timeClient.getHours();
        minuto = timeClient.getMinutes();
        segundo = timeClient.getSeconds();

        ultimaHora = hora;
        ultimoMinuto = minuto;
        ultimoSegundo = segundo;
        ultimaHoraSincronizada = millis();
        horaSincronizada = true;

        Serial.printf("[NTP] Hora sincronizada: %s\n", formatTime(hora, minuto, segundo).c_str());
        return;
      }
      else
      {
        Serial.println("[NTP] Falló sincronización, usando hora local");
      }
    }
    else
    {
      hora = timeClient.getHours();
      minuto = timeClient.getMinutes();
      segundo = timeClient.getSeconds();
      return;
    }
  }

  // FALLBACK: calcular hora basada en última sincronización
  unsigned long tiempoTranscurrido = millis() - ultimaHoraSincronizada;
  unsigned long segundosTotales = (ultimaHora * 3600UL) + (ultimoMinuto * 60UL) + ultimoSegundo;
  segundosTotales += (tiempoTranscurrido / 1000);

  hora = (segundosTotales / 3600) % 24;
  minuto = (segundosTotales % 3600) / 60;
  segundo = segundosTotales % 60;
}

// =================== TAREA FIREBASE ===================
void firebaseProcessData(AsyncResult &aResult)
{
  if (!aResult.isResult())
    return;

  if (aResult.isEvent())
  {
    Serial.printf("[Firebase] Evento: %s, msg: %s, code: %d\n",
                  aResult.uid().c_str(),
                  aResult.eventLog().message().c_str(),
                  aResult.eventLog().code());
  }

  if (aResult.isDebug())
  {
    Serial.printf("[Firebase] Debug: %s, msg: %s\n",
                  aResult.uid().c_str(),
                  aResult.debug().c_str());
  }

  if (aResult.isError())
  {
    Serial.printf("[Firebase] Error: %s, msg: %s, code: %d\n",
                  aResult.uid().c_str(),
                  aResult.error().message().c_str(),
                  aResult.error().code());
  }

  if (aResult.available())
  {
    Serial.printf("[Firebase] ✅ Task completado: %s\n", aResult.uid().c_str());
  }
}

void firebaseControlCallback(AsyncResult &aResult)
{
  if (!aResult.isResult())
    return;

  if (aResult.available())
  {
    String valStr = aResult.c_str();
    Serial.printf("[Firebase] Control Válvula: %s\n", valStr.c_str());

    bool abrir = (valStr == "true");

    if (abrir)
    {
      if (digitalRead(RELAY_VALVULA) != LOW)
      {
        digitalWrite(RELAY_VALVULA, LOW);
        valvulaManual = true;
        llenandoTanque = true;
        Serial.println("[Firebase] 🚰 Válvula ABIERTA (Manual)");
      }
    }
    else
    {
      // Si estaba en manual y nos dicen false, cerramos y volvemos a auto
      if (valvulaManual)
      {
        digitalWrite(RELAY_VALVULA, HIGH);
        valvulaManual = false;
        llenandoTanque = false;
        Serial.println("[Firebase] 🚰 Válvula CERRADA (Auto)");
      }
    }
  }
}

void sendPumpActivationToFirebase()
{
  if (!firebaseInitialized || !app.ready())
    return;

  // Enviar timestamp de última activación
  Database.set<number_t>(async_client, "/cultivo/estado/ultima_bomba", number_t(lastPumpActivation), firebaseProcessData, "pumpTimeSet");
}

void firebasePumpCallback(AsyncResult &aResult)
{
  if (!aResult.isResult())
    return;

  if (aResult.available())
  {
    String valStr = aResult.c_str();
    Serial.printf("[Firebase] Control Bomba: %s\n", valStr.c_str());

    bool encender = (valStr == "true");

    if (encender)
    {
      if (!bombaEncendida)
      {
        digitalWrite(RELAY_BOMBA, LOW);
        bombaManual = true;
        bombaEncendida = true;
        lastPumpActivation = timeClient.getEpochTime();
        sendPumpActivationToFirebase();
        Serial.println("[Firebase] 🔌 Bomba ENCENDIDA (Manual)");
      }
    }
    else
    {
      // Si estaba en manual y nos dicen false, apagamos y volvemos a auto
      if (bombaManual)
      {
        digitalWrite(RELAY_BOMBA, HIGH);
        bombaManual = false;
        bombaEncendida = false;
        Serial.println("[Firebase] 🔌 Bomba APAGADA (Auto)");
      }
    }
  }
}

void firebasePHCallback(AsyncResult &aResult)
{
  if (!aResult.isResult())
    return;

  if (aResult.available())
  {
    String valStr = aResult.c_str();
    Serial.printf("[Firebase] Control pH: %s\n", valStr.c_str());

    if (valStr == "true")
    {
      if (MEDIR_PH)
      {
        // Leer pH (simple lectura instantánea para el modo manual)
        int phRaw = analogRead(PH_PIN);
        float voltage = phRaw * (3.3 / 4095.0);
        float currentPH = 7.0 + ((voltage - 2.5) / 0.18);

        Serial.printf("[Firebase] 🧪 pH Manual medido: %.2f\n", currentPH);

        // Enviar a nodo específico
        char payload[128];
        snprintf(payload, sizeof(payload),
                 "{\"ph\":%.2f,\"timestamp\":%lu}",
                 currentPH,
                 timeClient.getEpochTime());

        object_t jsonObj(payload);
        Database.push<object_t>(async_client, "/cultivo/ph_manual", jsonObj, firebaseProcessData, "phManualPush");

        // Resetear el trigger
        Database.set<bool>(async_client, "/cultivo/control/medir_ph", false, firebaseProcessData, "phReset");
      }
    }
  }
}

void sendDataToFirebase()
{
  if (!firebaseInitialized || !app.ready())
    return;

  int hora, minuto, segundo;
  obtenerHoraActual(hora, minuto, segundo);
  String timestampStr = formatTime(hora, minuto, segundo);

  // --- Construir JSON manualmente en un buffer ---
  // Ajusta el tamaño del buffer si esperas campos más largos
  char payload[512];
  int nivel = nivelAguaOK ? 100 : 0;
  const char *valvula_str = (digitalRead(RELAY_VALVULA) == LOW) ? "true" : "false";
  const char *bomba_str = bombaEncendida ? "true" : "false";

  // Usamos snprintf para evitar problemas con concatenación y tipos.
  // NOTA: timestampStr.c_str() es seguro aquí porque lo convertimos a C-string.
  snprintf(payload, sizeof(payload),
           "{\"humedad_aire\":%d,"
           "\"humedad_suelo\":%d,"
           "\"nivel_agua\":%d,"
           "\"temperatura\":%.2f,"
           "\"ph\":%.2f,"
           "\"timestamp\":\"%s\","
           "\"valvula\":%s,"
           "\"bomba\":%s}",
           (int)lastHum,
           lastSoilPercent,
           nivel,
           lastTemp,
           lastPH,
           getISOTime().c_str(),
           valvula_str,
           bomba_str);

  Serial.println("[Firebase] Payload JSON:");
  Serial.println(payload);

  // --- Convertir la cadena JSON a object_t (tipo del FirebaseClient) ---
  object_t jsonObj(payload); // crea object_t desde JSON serializado

  // UNA SOLA ESCRITURA: escribe todo el objeto en /cultivo/datos
  Database.set<object_t>(async_client,
                         "/cultivo/datos",
                         jsonObj,
                         firebaseProcessData,
                         "fbSingleWrite");
}
String normalizeTimestamp(String t)
{
  t.replace(":", "_");
  return t;
}

void sendHistoricoToFirebase()
{
  if (!firebaseInitialized || !app.ready())
    return;

  // --- Construir JSON manualmente en buffer ---
  char payload[512];
  int nivel = nivelAguaOK ? 100 : 0;

  snprintf(payload, sizeof(payload),
           "{\"humedad_aire\":%d,"
           "\"humedad_suelo\":%d,"
           "\"nivel_agua\":%d,"
           "\"temperatura\":%.2f,"
           "\"ph\":%.2f,"
           "\"timestamp\":%lu}", // Timestamp numérico (Unix)
           (int)lastHum,
           lastSoilPercent,
           nivel,
           lastTemp,
           lastPH,
           timeClient.getEpochTime());

  Serial.println("[Firebase] Enviando histórico (Push)...");
  Serial.println(payload);

  // Convertir a object_t
  object_t jsonObj(payload);

  // USAR PUSH para generar ID único
  Database.push<object_t>(
      async_client,
      "/cultivo/historico",
      jsonObj,
      firebaseProcessData,
      "historicoPush");
}

void FirebaseTask(void *pvParameters)
{
  (void)pvParameters;

  Serial.println("[Firebase] Iniciando tarea Firebase...");

  // Esperar a que WiFi esté conectado
  while (!wifiConectado)
  {
    RTOS_DELAY(1000);
  }

  // Configurar cliente SSL
  ssl_client.setInsecure();
  ssl_client.setTimeout(1000);
  async_client.setClient(ssl_client);

  // Inicializar Firebase
  initializeApp(async_client, app, getAuth(user_auth), firebaseProcessData, "fbAuth");
  app.getApp<RealtimeDatabase>(Database);
  Database.url(FIREBASE_URL);

  // Esperar autenticación
  Serial.println("[Firebase] Esperando autenticación...");
  while (!app.ready())
  {
    app.loop();
    RTOS_DELAY(100);
  }

  firebaseInitialized = true;
  Serial.println("[Firebase] ✅ Autenticación exitosa");

  for (;;)
  {
    app.loop();

    if (firebaseInitialized && app.ready())
    {
      unsigned long currentMillis = millis();
      if (currentMillis - lastFirebaseDataSend >= FIREBASE_DATA_INTERVAL)
      {
        lastFirebaseDataSend = currentMillis;
        sendDataToFirebase();
      }

      if (currentMillis - lastFirebaseHistorySend >= FIREBASE_HISTORY_INTERVAL)
      {
        lastFirebaseHistorySend = currentMillis;
        sendHistoricoToFirebase();
      }

      if (currentMillis - lastFirebaseControlRead >= FIREBASE_CONTROL_INTERVAL)
      {
        lastFirebaseControlRead = currentMillis;
        Database.get(async_client, "/cultivo/control/valvula", firebaseControlCallback, "fbControlRead");
        Database.get(async_client, "/cultivo/control/bomba", firebasePumpCallback, "fbPumpRead");
        Database.get(async_client, "/cultivo/control/medir_ph", firebasePHCallback, "fbPHRead");
      }
    }

    RTOS_DELAY(1000);
  }
}

// =================== TAREAS EXISTENTES (MODIFICADAS) ===================
// --- Tarea de Sensores ---
void SensoresTask(void *pvParameters)
{
  (void)pvParameters;

  pinMode(PH_PIN, INPUT);
  pinMode(SOIL_PIN, INPUT);
  pinMode(NIVEL_PIN, INPUT_PULLUP);
  dht.begin();

  Serial.println("[Sensores] Tarea iniciada");

  unsigned long lastSensorRead = 0;
  unsigned long lastPrint = 0;

  for (;;)
  {
    unsigned long currentMillis = millis();

    if (currentMillis - lastSensorRead >= 2000)
    {
      lastSensorRead = currentMillis;

      // Leer sensor de nivel
      bool nivelLeido = (digitalRead(NIVEL_PIN) == LOW);
      if (nivelLeido != nivelAguaOK)
      {
        nivelAguaOK = nivelLeido;
        Serial.printf("[Sensores] Nivel agua: %s\n", nivelAguaOK ? "OK" : "BAJO");
      }

      // Leer humedad suelo
      int soilRaw = analogRead(SOIL_PIN);
      int soilPercent = map(soilRaw, SOIL_DRY_VALUE, SOIL_WET_VALUE, 0, 100);
      soilPercent = constrain(soilPercent, 0, 100);

      if (soilPercent != lastSoilPercent)
      {
        lastSoilPercent = soilPercent;
        lastSoil = soilRaw;
      }

      // Leer DHT22
      float temp = dht.readTemperature();
      float hum = dht.readHumidity();

      if (!isnan(temp))
        lastTemp = temp;
      if (!isnan(hum))
        lastHum = hum;

      // Leer pH
      if (MEDIR_PH)
      {
        int phRaw = analogRead(PH_PIN);
        float voltage = phRaw * (3.3 / 4095.0);
        lastPH = 7.0 + ((voltage - 2.5) / 0.18);
      }
    }

    if (currentMillis - lastPrint >= 10000)
    {
      lastPrint = currentMillis;

      int hora, minuto, segundo;
      obtenerHoraActual(hora, minuto, segundo);
      String timestamp = formatTime(hora, minuto, segundo);

      String modo = wifiConectado ? "" : " [SIN WIFI]";
      String ntpStatus = horaSincronizada ? " [NTP OK]" : " [HORA LOCAL]";

      Serial.printf("[%s] pH=%.2f, Humedad=%d%%, Temp=%.1f°C, HumAire=%.1f%%, Nivel=%s%s%s\n",
                    timestamp.c_str(), lastPH, lastSoilPercent,
                    lastTemp, lastHum, nivelAguaOK ? "OK" : "BAJO", modo.c_str(), ntpStatus.c_str());
    }

    RTOS_DELAY(500);
    RTOS_DELAY(500);
  }
}

// --- Tarea de Riego ---
void RiegoTask(void *pvParameters)
{
  (void)pvParameters;

  pinMode(RELAY_BOMBA, OUTPUT);
  pinMode(RELAY_VALVULA, OUTPUT);
  digitalWrite(RELAY_BOMBA, HIGH);
  digitalWrite(RELAY_VALVULA, HIGH);

  Serial.println("[Riego] Tarea iniciada - Control automático de bomba");

  unsigned long lastControlTime = 0;
  unsigned long inicioExtemporaneo = 0;
  bool extemporaneoActivo = false;
  bool extemporaneoRealizado[3] = {false, false, false};
  const unsigned long DURACION_EXTEMPORANEO = 4 * 60 * 1000; // 4 minutos

  for (;;)
  {
    unsigned long currentMillis = millis();

    if (currentMillis - lastControlTime >= 2000)
    {
      lastControlTime = currentMillis;

      int horaActual, minutoActual, segundoActual;
      obtenerHoraActual(horaActual, minutoActual, segundoActual);

      // RESETEAR MARCAS DE RIEGOS EXTRA A MEDIA NOCHE
      if (horaActual == 0 && minutoActual == 0 && segundoActual < 5)
      {
        for (int i = 0; i < 3; i++)
          extemporaneoRealizado[i] = false;
      }

      if (bombaManual)
        continue;

      // CONTROL DE VÁLVULA
      if (!valvulaManual)
      {
        bool dentroHorarioLlenado = (horaActual >= HORA_INICIO_LLENADO || horaActual < HORA_FIN_LLENADO);

        if (dentroHorarioLlenado && !nivelAguaOK && !llenandoTanque)
        {
          Serial.println("[Riego] Iniciando llenado automático");
          llenandoTanque = true;
          digitalWrite(RELAY_VALVULA, LOW);
        }

        if (llenandoTanque && (nivelAguaOK || !dentroHorarioLlenado))
        {
          Serial.println("[Riego] Deteniendo llenado automático");
          digitalWrite(RELAY_VALVULA, HIGH);
          llenandoTanque = false;
        }
      }

      // CONTROL DE RIEGOS EXTEMPORÁNEOS
      int horasExt[3] = {HORA_ext_ini1, HORA_ext_ini2, HORA_ext_ini3};

      for (int i = 0; i < 3; i++)
      {
        if (!extemporaneoRealizado[i] && horaActual == horasExt[i] && minutoActual == 0)
        {
          Serial.printf("[Riego] 💦 Iniciando riego extemporáneo %d a las %02d:00\n", i + 1, horasExt[i]);
          extemporaneoActivo = true;
          inicioExtemporaneo = currentMillis;
          bombaEncendida = true;
          digitalWrite(RELAY_BOMBA, LOW);
          lastPumpActivation = timeClient.getEpochTime();
          sendPumpActivationToFirebase();
          extemporaneoRealizado[i] = true;
        }
      }

      if (extemporaneoActivo)
      {
        if (currentMillis - inicioExtemporaneo >= DURACION_EXTEMPORANEO)
        {
          extemporaneoActivo = false;
          bombaEncendida = false;
          digitalWrite(RELAY_BOMBA, HIGH);
          Serial.println("[Riego] 💧 Riego extemporáneo finalizado");
        }
      }

      // SISTEMA DE RIEGO PRINCIPAL
      bool dentroHorarioRiego = (horaActual >= HORA_INICIO_RIEGO && horaActual < HORA_FIN_RIEGO);

      if (dentroHorarioRiego && !extemporaneoActivo)
      {
        if (!cicloActivo)
        {
          cicloActivo = true;
          bombaEncendida = true;
          cicloStart = currentMillis;
          digitalWrite(RELAY_BOMBA, LOW);
          lastPumpActivation = timeClient.getEpochTime();
          sendPumpActivationToFirebase();
          Serial.printf("[Riego] 💧 BOMBA ENCENDIDA - Ciclo %lu min encendido / %lu min apagado\n",
                        TIEMPO_RIEGO / 60000, TIEMPO_DESCANSO / 60000);
        }
        else
        {
          unsigned long tiempoTranscurrido = currentMillis - cicloStart;

          if (bombaEncendida && tiempoTranscurrido >= TIEMPO_RIEGO)
          {
            bombaEncendida = false;
            cicloStart = currentMillis;
            digitalWrite(RELAY_BOMBA, HIGH);
            Serial.printf("[Riego] 💧 Bomba APAGADA - Descanso %lu min\n", TIEMPO_DESCANSO / 60000);
          }
          else if (!bombaEncendida && tiempoTranscurrido >= TIEMPO_DESCANSO)
          {
            bombaEncendida = true;
            cicloStart = currentMillis;
            digitalWrite(RELAY_BOMBA, LOW);
            lastPumpActivation = timeClient.getEpochTime();
            sendPumpActivationToFirebase();
            Serial.printf("[Riego] 💧 BOMBA ENCENDIDA - Ciclo %lu min\n", TIEMPO_RIEGO / 60000);
          }
        }
      }
      else if (!dentroHorarioRiego && !extemporaneoActivo)
      {
        if (cicloActivo || bombaEncendida)
        {
          cicloActivo = false;
          bombaEncendida = false;
          digitalWrite(RELAY_BOMBA, HIGH);
          Serial.println("[Riego] 💧 Riego DETENIDO - Fuera de horario");
        }
      }
    }

    RTOS_DELAY(500);
    RTOS_DELAY(500);
  }
}

// --- Tarea WiFi ---
void WifiTask(void *pvParameters)
{
  (void)pvParameters;

  pinMode(LED_WIFI_PIN, OUTPUT);
  digitalWrite(LED_WIFI_PIN, LOW);
  Serial.println("[WiFi] Iniciando conexión...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  bool conectado = false;
  unsigned long lastReconnectAttempt = 0;

  for (;;)
  {
    unsigned long currentMillis = millis();

    if (WiFi.status() == WL_CONNECTED)
    {
      if (!conectado)
      {
        conectado = true;
        wifiConectado = true;
        digitalWrite(LED_WIFI_PIN, HIGH);
        Serial.println("[WiFi] ✅ CONECTADO");
        Serial.println("[WiFi] ✅ CONECTADO");
        Serial.print("[WiFi] IP: ");
        Serial.println(WiFi.localIP());

        timeClient.begin();
        RTOS_DELAY(1000);

        if (timeClient.update())
        {
          ultimaHora = timeClient.getHours();
          ultimoMinuto = timeClient.getMinutes();
          ultimoSegundo = timeClient.getSeconds();
          ultimaHoraSincronizada = currentMillis;
          horaSincronizada = true;
          Serial.printf("[NTP] ✅ Hora inicial: %s\n",
                        formatTime(ultimaHora, ultimoMinuto, ultimoSegundo).c_str());
        }
        else
        {
          Serial.println("[NTP]  Falló sincronización inicial");
        }
      }

      digitalWrite(LED_WIFI_PIN, HIGH);
    }
    else
    {
      if (conectado)
      {
        conectado = false;
        wifiConectado = false;
        horaSincronizada = false;
        firebaseInitialized = false;
        Serial.println("[WiFi]  DESCONECTADO");
      }

      digitalWrite(LED_WIFI_PIN, (currentMillis % 2000 < 1000) ? HIGH : LOW);

      if (currentMillis - lastReconnectAttempt >= 30000)
      {
        Serial.println("[WiFi] 🔄 Intentando reconectar...");
        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        lastReconnectAttempt = currentMillis;
        lastReconnectAttempt = currentMillis;
      }
    }

    RTOS_DELAY(1000);
  }
}

// --- Tarea Telegram ---
void TelegramTask(void *pvParameters)
{
  (void)pvParameters;
  client.setInsecure();
  Serial.println("[Telegram] Tarea iniciada");
  bool primerMensajeEnviado = false;
  unsigned long lastTelegramCheck = 0;

  for (;;)
  {
    unsigned long currentMillis = millis();

    if (wifiConectado)
    {
      if (!primerMensajeEnviado)
      {
        String ip = WiFi.localIP().toString();
        String mensaje = "🤖 *Sistema de Riego Conectado!* 🌱\n\n";
        mensaje += "📡 IP: " + ip + "\n";
        mensaje += "🇨🇴 *Zona Horaria:* Colombia (UTC-5)\n";
        mensaje += "⏰ *Hora Sistema:* " + formatTime(ultimaHora, ultimoMinuto, ultimoSegundo) + "\n";
        mensaje += "💧 *Modo:* Riego automático \n";
        mensaje += "⏱️ *Ciclo:* " + String(TIEMPO_RIEGO / 60000) + "min ON / " + String(TIEMPO_DESCANSO / 60000) + "min OFF\n";
        mensaje += "📊 *Firebase:* " + String(firebaseInitialized ? "✅ CONECTADO" : "⏳ CONECTANDO") + "\n\n";
        mensaje += "Usa /help para ver comandos";

        bot.sendMessage(CHAT_ID, mensaje, "Markdown");
        primerMensajeEnviado = true;
        Serial.println("[Telegram] Mensaje de bienvenida enviado");
      }

      if (currentMillis - lastTelegramCheck >= 3000)
      {
        lastTelegramCheck = currentMillis;

        try
        {
          int numNewMessages = bot.getUpdates(bot.last_message_received + 1);

          if (numNewMessages > 0)
          {
            Serial.printf("[Telegram] %d mensajes nuevos\n", numNewMessages);

            for (int i = 0; i < numNewMessages; i++)
            {
              String chat_id = String(bot.messages[i].chat_id);
              String text = bot.messages[i].text;

              if (!autorizado(chat_id))
              {
                bot.sendMessage(chat_id, "⛔ Acceso denegado", "");
                continue;
              }

              if (text == "/start" || text == "/help")
              {
                String welcome = "🌱 *Sistema de Riego Automático* 🤖\n\n";
                welcome += "💧 *MODO ESPECIAL:* Riego \n\n";
                welcome += "📋 *Comandos:*\n";
                welcome += "/estado - Estado del sistema\n";
                welcome += "/abrirvalvula - Abrir válvula (modo manual)\n";
                welcome += "/cerrarvalvula - Cerrar válvula (modo manual)\n";
                welcome += "/encenderbomba - encender bomba (modo manual)\n";
                welcome += "/apagarbomba - apagar bomba (modo manual)\n";
                welcome += "/config - Configuración actual\n";
                welcome += "/help - Ayuda";
                bot.sendMessage(chat_id, welcome, "Markdown");
              }
              else if (text == "/estado")
              {
                int hora, minuto, segundo;
                obtenerHoraActual(hora, minuto, segundo);
                String estado = "📊 *ESTADO DEL SISTEMA*\n";
                estado += "⏰ " + formatTime(hora, minuto, segundo) + "\n\n";
                estado += "💧 *Humedad de la Raiz:* " + String(lastSoilPercent) + "%\n";
                estado += "🌡️ *Temperatura:* " + String(lastTemp, 1) + "°C\n";
                estado += "💦 *Humedad Aire:* " + String(lastHum, 1) + "%\n";
                estado += "🧪 *pH:* " + String(lastPH, 2) + "\n";
                estado += "💧 *Nivel Agua:* " + String(nivelAguaOK ? "✅ OK" : "⚠️ BAJO") + "\n";
                estado += "🔌 *Bomba:* " + String(bombaEncendida ? "✅ ENCENDIDA" : "❌ APAGADA");
                estado += String(bombaManual ? " (MANUAL)" : " (AUTO)") + "\n";
                estado += "🚰 *Válvula:* " + String((digitalRead(RELAY_VALVULA) == LOW) ? "✅ ABIERTA" : "❌ CERRADA");
                estado += String(valvulaManual ? " (MANUAL)" : " (AUTO)") + "\n";
                estado += "📊 *Firebase:* " + String(firebaseInitialized ? "✅ CONECTADO" : "❌ DESCONECTADO") + "\n";
                bot.sendMessage(chat_id, estado, "Markdown");
              }
              else if (text == "/abrirvalvula")
              {
                digitalWrite(RELAY_VALVULA, LOW);
                valvulaManual = true;
                llenandoTanque = true;
                bot.sendMessage(chat_id, "✅ *Válvula abierta en modo MANUAL*\n\nSe mantendrá abierta hasta que uses /cerrarvalvula", "Markdown");
              }
              else if (text == "/cerrarvalvula")
              {
                digitalWrite(RELAY_VALVULA, HIGH);
                valvulaManual = false;
                llenandoTanque = false;
                bot.sendMessage(chat_id, " *Válvula cerrada - Modo AUTOMÁTICO activado*", "Markdown");
              }
              else if (text == "/encenderbomba")
              {
                digitalWrite(RELAY_BOMBA, LOW);
                bombaManual = true;
                bombaEncendida = true;
                lastPumpActivation = timeClient.getEpochTime();
                sendPumpActivationToFirebase();
                bot.sendMessage(chat_id, " *Bomba abierta en modo MANUAL*\n\nSe mantendrá abierta hasta que uses /apagarbomba", "Markdown");
              }
              else if (text == "/apagarbomba")
              {
                digitalWrite(RELAY_BOMBA, HIGH);
                bombaManual = false;
                bombaEncendida = false;
                bot.sendMessage(chat_id, " *BOMBA APAGADA*\n\nModo AUTOMÁTICO restaurado", "Markdown");
              }

              else if (text == "/config")
              {
                String config = "⚙️ *CONFIGURACIÓN ACTUAL*\n\n";
                config += "🕒 *Horario Riego:* " + String(HORA_INICIO_RIEGO) + ":00 - " + String(HORA_FIN_RIEGO) + ":00\n";
                config += "💧 *Horario Llenado:* " + String(HORA_INICIO_LLENADO) + ":00 - " + String(HORA_FIN_LLENADO) + ":00\n";
                config += "⏱️ *Ciclo Riego:* " + String(TIEMPO_RIEGO / 60000) + "min ON / " + String(TIEMPO_DESCANSO / 60000) + "min OFF\n";
                config += "💡 *MODO ESPECIAL:* Riego SIN verificación de nivel\n";
                config += "🚰 *Modo Bomba:* " + String(bombaManual ? "MANUAL" : "AUTOMÁTICO");
                config += "🚰 *Modo Válvula:* " + String(valvulaManual ? "MANUAL" : "AUTOMÁTICO");
                config += "📊 *Firebase:* " + String(firebaseInitialized ? "✅ CONECTADO" : "❌ DESCONECTADO") + "\n";
                bot.sendMessage(chat_id, config, "Markdown");
              }
            }
          }
        }
        catch (...)
        {
          Serial.println("[Telegram] Error temporal");
        }
      }
    }
    else
    {
      primerMensajeEnviado = false;
    }

    RTOS_DELAY(1000);
  }
}

// =================== SETUP ===================
void setup()
{
  Serial.begin(115200);
  delay(2000);

  Serial.println("\n" + String(80, '='));
  Serial.println("🌱 SISTEMA DE RIEGO + TELEGRAM + FIREBASE 🤖");
  Serial.println("🇨🇴 Zona Horaria: Colombia (UTC-5)");
  Serial.println("💧 MODO: Riego automático");
  Serial.println("⏱️  Ciclo: " + String(TIEMPO_RIEGO / 60000) + "min ON / " + String(TIEMPO_DESCANSO / 60000) + "min OFF");
  Serial.println("📊 Firebase: Habilitado cada minuto");
  Serial.println(String(80, '='));

  // Inicializar tiempo por defecto
  // Inicializar tiempo por defecto
  ultimaHora = HORA_INICIO_RIEGO;
  ultimoMinuto = 0;
  ultimoSegundo = 0;
  ultimaHoraSincronizada = millis();

  // Configurar pines
  pinMode(RELAY_BOMBA, OUTPUT);
  pinMode(RELAY_VALVULA, OUTPUT);
  pinMode(LED_WIFI_PIN, OUTPUT);
  digitalWrite(RELAY_BOMBA, HIGH);
  digitalWrite(RELAY_VALVULA, HIGH);
  digitalWrite(LED_WIFI_PIN, LOW);

  dht.begin();

  // Configurar pines
  pinMode(RELAY_BOMBA, OUTPUT);
  pinMode(RELAY_VALVULA, OUTPUT);
  pinMode(LED_WIFI_PIN, OUTPUT);
  digitalWrite(RELAY_BOMBA, HIGH);
  digitalWrite(RELAY_VALVULA, HIGH);
  digitalWrite(LED_WIFI_PIN, LOW);

  dht.begin();

  // Crear tareas
  xTaskCreatePinnedToCore(SensoresTask, "Sensores", 6144, NULL, 1, &TaskSensorsHandle, 1);
  xTaskCreatePinnedToCore(RiegoTask, "Riego", 6144, NULL, 2, &TaskRiegoHandle, 1);
  xTaskCreatePinnedToCore(WifiTask, "WiFi", 6144, NULL, 1, &TaskWifiHandle, 0);
  xTaskCreatePinnedToCore(TelegramTask, "Telegram", 8192, NULL, 1, &TaskTelegramHandle, 1);
  xTaskCreatePinnedToCore(FirebaseTask, "Firebase", 8192, NULL, 1, &TaskFirebaseHandle, 1);
  xTaskCreatePinnedToCore(SensoresTask, "Sensores", 6144, NULL, 1, &TaskSensorsHandle, 1);
  xTaskCreatePinnedToCore(RiegoTask, "Riego", 6144, NULL, 2, &TaskRiegoHandle, 1);
  xTaskCreatePinnedToCore(WifiTask, "WiFi", 6144, NULL, 1, &TaskWifiHandle, 0);
  xTaskCreatePinnedToCore(TelegramTask, "Telegram", 8192, NULL, 1, &TaskTelegramHandle, 1);
  xTaskCreatePinnedToCore(FirebaseTask, "Firebase", 8192, NULL, 1, &TaskFirebaseHandle, 1);

  Serial.println("✅ Sistema iniciado - Riego automático + Firebase activos");
  Serial.println("✅ Sistema iniciado - Riego automático + Firebase activos");
}

void loop()
{
  static unsigned long lastStatus = 0;
  if (millis() - lastStatus > 30000)
  {
    int hora, minuto, segundo;
    obtenerHoraActual(hora, minuto, segundo);
    Serial.printf("[Sistema] Hora: %s, WiFi: %s, NTP: %s, Firebase: %s, Bomba: %s, Válvula: %s %s\n",
                  formatTime(hora, minuto, segundo).c_str(),
                  wifiConectado ? "OK" : "NO",
                  horaSincronizada ? "OK" : "LOCAL",
                  firebaseInitialized ? "OK" : "NO",
                  bombaEncendida ? "ON" : "OFF",
                  (digitalRead(RELAY_VALVULA) == LOW) ? "OPEN" : "CLOSED",
                  valvulaManual ? "(MANUAL)" : "(AUTO)");
    lastStatus = millis();
  }

  RTOS_DELAY(5000);
}