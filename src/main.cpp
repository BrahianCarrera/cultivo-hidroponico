#include <Arduino.h>
#include <WiFi.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include "DHT.h"
#include <WiFiClientSecure.h>
#include <PubSubClient.h>

// =================== CONFIGURACIÓN ===================
#define WIFI_SSID "DAMARIS.2.4"
#define WIFI_PASSWORD "43910355"

/// topicos ///
const char *topic = "sensor/temperatura";
const char *topic1 = "sensor/humedad_aire";
const char *topic3 = "sensor/nivel";
const char *topic4 = "sensor/ph";
const char *topic5 = "sensor/humedad_raiz";
const char *topic6 = "sensor/bomba";

/// certificado ///
const char *ca_cert =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIEAzCCAuugAwIBAgIUPPvcTW7UsaUzuNZON0q+d4FE1K8wDQYJKoZIhvcNAQEL\n"
    "BQAwgZAxCzAJBgNVBAYTAkNPMRIwEAYDVQQIDAlBbnRpb3F1aWExETAPBgNVBAcM\n"
    "CE1lZGVsbGluMQ0wCwYDVQQKDARVZGVBMQwwCgYDVQQLDANJb1QxETAPBgNVBAMM\n"
    "CENBLVNvZmlhMSowKAYJKoZIhvcNAQkBFhticmFoaWFuLmNhcnJlcmFAdWRlYS5l\n"
    "ZHUuY28wHhcNMjUxMTEwMDE0MTU4WhcNMjYxMTEwMDE0MTU4WjCBkDELMAkGA1UE\n"
    "BhMCQ08xEjAQBgNVBAgMCUFudGlvcXVpYTERMA8GA1UEBwwITWVkZWxsaW4xDTAL\n"
    "BgNVBAoMBFVkZUExDDAKBgNVBAsMA0lvVDERMA8GA1UEAwwIQ0EtU29maWExKjAo\n"
    "BgkqhkiG9w0BCQEWG2JyYWhpYW4uY2FycmVyYUB1ZGVhLmVkdS5jbzCCASIwDQYJ\n"
    "KoZIhvcNAQEBBQADggEPADCCAQoCggEBAInZZKJArR714BYbgPg26qh8RzW9RVNl\n"
    "8ChgRDUlYvizge1P2Wq/htPtQXqE4YdZfp+dEcWT30HKl/aH08RGFedHTN0Ptbyv\n"
    "qr88s3lDlsOUtpSv0vgpHM/Zlb517ayoI3yNmp+bDT1MZDjoT59nNhJL1msWe10H\n"
    "BiwP9h0UXSCuSv/3L2RobHi7GcTKfsIzfZugTT0cbU44eUsO08Xy7hnZEUkiJ+Px\n"
    "uBdqRfQYg+Xh1Fv37HY0q1CFSosn+VDefWVoYxJCxvIe0R/8IfIdcsLRxlph5Vsz\n"
    "bKhJRk7grgoDFjbJOfNpeXTcpM77+OiTWUF+5ogKYCWk/65oq24xEe0CAwEAAaNT\n"
    "MFEwHQYDVR0OBBYEFO/IkCAxRi+b/6r3Q2lgkqupuraWMB8GA1UdIwQYMBaAFO/I\n"
    "kCAxRi+b/6r3Q2lgkqupuraWMA8GA1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQEL\n"
    "BQADggEBAIch5wbIi8rJhMVOP1PZMJjWM1LJaHp7LAHlzXxRQBhfKNtOozJ5hyl7\n"
    "1k8GLoASM1rGTaKQwpw41H+ZyIaoAAQn+wFVjIleuEp57NzHfWmjslmHQS/Z2gO6\n"
    "ncGxBNMlrFoi7+f/jETQcBFnPhkaycAugUOnSxLYuwuNDiP5oEHdS8ddNSRsnMj2\n"
    "9ZVvaoBBlpXuKnsstA7gm+ZzARoLYCgiDx0QtoR1uwiU82S1SdEK1P8cCqiVJ3vK\n"
    "TZtMvZ8iYRWxci5WfHsL+HE9VMylzZ9Kjuw6wNZpmxQo3INaS51aqppZkBFRXkmQ\n"
    "8+f3FAZ8FR/gIf5C/O0QqsO7BdUPR3Y=\n"
    "-----END CERTIFICATE-----\n";

const char *client_cert =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIDrjCCApYCFCaszUzVY89uUz/D6J1R5cVdtV33MA0GCSqGSIb3DQEBCwUAMIGQ\n"
    "MQswCQYDVQQGEwJDTzESMBAGA1UECAwJQW50aW9xdWlhMREwDwYDVQQHDAhNZWRl\n"
    "bGxpbjENMAsGA1UECgwEVWRlQTEMMAoGA1UECwwDSW9UMREwDwYDVQQDDAhDQS1T\n"
    "b2ZpYTEqMCgGCSqGSIb3DQEJARYbYnJhaGlhbi5jYXJyZXJhQHVkZWEuZWR1LmNv\n"
    "MB4XDTI1MTExMDAyNTcwM1oXDTI2MTExMDAyNTcwM1owgZUxCzAJBgNVBAYTAkNP\n"
    "MRIwEAYDVQQIDAlBbnRpb3F1aWExETAPBgNVBAcMCE1lZGVsbGluMQ0wCwYDVQQK\n"
    "DARVZGVBMQwwCgYDVQQLDANJb1QxFjAUBgNVBAMMDUVTUDMyLUFOU09CUkExKjAo\n"
    "BgkqhkiG9w0BCQEWG2JyYWhpYW4uY2FycmVyYUB1ZGVhLmVkdS5jbzCCASIwDQYJ\n"
    "KoZIhvcNAQEBBQADggEPADCCAQoCggEBALRaVj6DYmxq5ss/el/4eJzCcHePGPFe\n"
    "BdglcXMhnFx1tPRSvw02/RYs6/Trphlx/1UtrRiUr1vdDxJX6PcwwyElc+YwB2kh\n"
    "qN5LYsel9ouw/GQOKB6l+tiHnA5awfv1dPyuQfRhqE0f/jX1OcrDmhGQp8YQfquN\n"
    "DTDaVPpaT2gFqR4mI3H9B9CtuRfiuSzXzBPRGlFmfhvsfC3B+hpQZ8AtW3TbEVoR\n"
    "nH0/S4/0/ovbEVEHvPehB5kTv8J1dp/ntr1PqdHj8I+gpaX8eAqjCkwvlNuRheoS\n"
    "Nh4GqleDgLaktfUZWaGpUzm3wxoXWlL8XxZvOQJnQY/bzoy7/Orrkw0CAwEAATAN\n"
    "BgkqhkiG9w0BAQsFAAOCAQEAFyaNtt+jL0T1/ZZa0wlbflS/MOctFlYYRIIzH3Vz\n"
    "GDZMz1kxghJUsTKP7xWo+w8XCHbL9Va9FoFvvKIx4/Tk5LhoQqmnX6xYuVVgtfel\n"
    "4FXnaRxdVh0rGAp9+WJhHDI1nOoANmsdSZJKqFgrk0R/tXINpXyCqwGjUscU2SU0\n"
    "vHQOIM/21UYHrzAhD/dGmO1YHanfbJlsG4YnzYePyPk/8q8hKYkT2oR2VdN+RbqM\n"
    "2+8jy62ZFPWxmuvr9QH123nfO0mEO8ZuRHBXzdw/+wkxHPGlRjThtC7xDkgDGqW2\n"
    "iw4fociVYusJ/bH7S/y6VXI07P7EqYKKlGZty4JngBSGYA==\n"
    "-----END CERTIFICATE-----\n";

const char *client_key =

    "-----BEGIN PRIVATE KEY-----\n"
    "MIIEvAIBADANBgkqhkiG9w0BAQEFAASCBKYwggSiAgEAAoIBAQC0WlY+g2JsaubL\n"
    "P3pf+HicwnB3jxjxXgXYJXFzIZxcdbT0Ur8NNv0WLOv066YZcf9VLa0YlK9b3Q8S\n"
    "V+j3MMMhJXPmMAdpIajeS2LHpfaLsPxkDigepfrYh5wOWsH79XT8rkH0YahNH/41\n"
    "9TnKw5oRkKfGEH6rjQ0w2lT6Wk9oBakeJiNx/QfQrbkX4rks18wT0RpRZn4b7Hwt\n"
    "wfoaUGfALVt02xFaEZx9P0uP9P6L2xFRB7z3oQeZE7/CdXaf57a9T6nR4/CPoKWl\n"
    "/HgKowpML5TbkYXqEjYeBqpXg4C2pLX1GVmhqVM5t8MaF1pS/F8WbzkCZ0GP286M\n"
    "u/zq65MNAgMBAAECgf8UoiStS4P0Fcu2BZxoeFxbzOByS/TsONkbSsuit+ZJrTDO\n"
    "qpFrBfp47KezcfRuvt40NIA6Ale7KkiF+nTnvYAkhKzOGPXN07uXk3lU2K2F87YY\n"
    "qIBegQOH1pu9xPzsuoVrQxkOEeUlLdbMlKTm50gPIjdWVBvKKIXIw6vyo/eCgHvf\n"
    "HbSe8tDyaHVD7PL0+rteSB/g2iNhu1e+oug+0tsegA7DA/lINwFX2LSYdXmIOCdH\n"
    "Fuq4o7SEdhHwU6UQlYodY7G0++n5nSlqquC0Llsrpt7Hsid37Ex4vO75XPsPqKQH\n"
    "QQdXr+A5NoV4Bytv2gfo5TLfGlyjeP9pA6ro0rECgYEA6cMq2gZfk5B1xwUlWjqm\n"
    "Qmg+agTXzl+SPLA+tFClccSRjwcVKaBWP5YRbjWio2ybeTBIE3D8LL4EJApeHink\n"
    "SSxAmqV2BV0Nt6vWeZKUIn/sRhTIKJgWClXU4XxFno+O6qseXjqo8MZbi1Vmqori\n"
    "fPM+4LNqSE3nnTABtK+NWnsCgYEAxYJ77MVnJy0tQ4rVY5Hjl7rm6uus86/LpMmQ\n"
    "YHPZQQff0FejSlQhQNO+eC1SH7x5f3g0TMCrPc1xYWpaV7KR9LvI5FSV5daJGNt1\n"
    "TTnfYEsmjqsBJYKyKe5UNmqDF5RS7QZdaWYHSSrMdnLEwQojgT4XOa2GLUjtHqDY\n"
    "YHYfthcCgYBFlD0GBk2ei6oy4fo7QCfKrmKdhfGCUPojLEaNv09vbJXy36XR7RKe\n"
    "/JkVl8tgH2yrhs59Uu0MmEZ9P8TB77Aug4h7P3LAp/D0UaaWKyYCmtcGCRuG0bYF\n"
    "v4SM1UOXrZ1ZhjOU0psEh9Ypw/K6InrFvFVj5qNlACNHq0lmsbY+TwKBgQCVBabL\n"
    "NwZloMiONapbvi+iw/qHNdsA4psccpjkrYQ2dOKCKB2kb2XHq/wCYO+d0m85plCP\n"
    "uK97qg7qGXygvrMxnJ4u6UNQb1Zx0uPmqMvJs+obqxrqWnpi+NfBVwwiNl97R1oj\n"
    "tD+7DPfIRz/9BtFTKq4LbsnWUTfX7DRWU8oJcQKBgQDmdvGFyxPOdU5RKLSHPFUX\n"
    "b5gQCRv8fNlU4nvWlfETOdNSBbOe2K8tfheq8qRSx8nsHmGOM8D5dNDyc2hXeymt\n"
    "DXL3S0upYaPyt07mRXkEpvVfv4gHZzrEzt4ySImjR47I3V+fS37wfjWe8/wn+BfU\n"
    "mnyISI9Oe3xfRBFek/+8ag==\n"
    "-----END PRIVATE KEY-----\n";

// IP del broker Mosquitto en la Raspberry Pi
const char *mqtt_server = "sofia.local";
const int mqtt_port = 8883;

WiFiClientSecure espClient;
PubSubClient client(espClient);

// Pines sensores y actuadores
#define PH_PIN 33
#define SOIL_PIN 32
#define LED_WIFI_PIN 12
#define DHT_PIN 4
#define NIVEL_PIN 17
#define RELAY_BOMBA 18
#define RELAY_VALVULA 5

// DHT
#define DHTTYPE DHT22
DHT dht(DHT_PIN, DHTTYPE);

// =================== RTOS ===================
#define RTOS_DELAY(ms) vTaskDelay((ms) / portTICK_PERIOD_MS)

TaskHandle_t TaskSensorsHandle = NULL;
TaskHandle_t TaskRiegoHandle = NULL;
TaskHandle_t TaskWifiHandle = NULL;

// =================== WIFI + NTP ===================
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "time.nist.gov", -5 * 3600, 60000);

// =================== VARIABLES GLOBALES ===================
// Variables atómicas para compartir entre tareas
volatile float lastPH = 0.0;
volatile int lastSoil = 0;
volatile float lastTemp = 0.0;
volatile float lastHum = 0.0;
volatile bool nivelAguaOK = false;
volatile bool wifiConectado = false;

// Control de sistema
volatile bool cicloActivo = false;
volatile unsigned long cicloStart = 0;
volatile bool bombaEncendida = false;
volatile bool llenandoTanque = false;
volatile bool medicionNivelRealizada = false;
volatile bool primerArranque = true;

// Control de tiempo MEJORADO
volatile unsigned long ultimaHoraSincronizada = 0; // Timestamp de la última sincronización
volatile unsigned long tiempoBaseSincronizado = 0; // Tiempo base basado en la última hora real
volatile int ultimaHora = 7;                       // Última hora conocida (por defecto 7:00 AM)
volatile int ultimoMinuto = 0;
volatile int ultimoSegundo = 0;
volatile bool horaSincronizada = false;

// Configuraciones del usuario
volatile unsigned long TIEMPO_RIEGO = 3 * 60 * 1000;
volatile unsigned long TIEMPO_DESCANSO = 5 * 60 * 1000;
volatile int HORA_INICIO_RIEGO = 7;
volatile int HORA_FIN_RIEGO = 17;
volatile int HORA_INICIO_LLENADO = 18;
volatile int HORA_FIN_LLENADO = 6;
volatile bool MEDIR_PH = true;

// sensor de humedad del suelo
volatile int SOIL_WET_VALUE = 1200; // Valor cuando está en agua (muy húmedo)
volatile int SOIL_DRY_VALUE = 4095; // Valor cuando está completamente seco
volatile int lastSoilPercent = 0;

// =================== TAREAS ===================

// Función para formatear hora con dos dígitos
String formatTime(int hours, int minutes, int seconds)
{
  String h = hours < 10 ? "0" + String(hours) : String(hours);
  String m = minutes < 10 ? "0" + String(minutes) : String(minutes);
  String s = seconds < 10 ? "0" + String(seconds) : String(seconds);
  return h + ":" + m + ":" + s;
}

// Función para obtener hora actual (con o sin WiFi)
void obtenerHoraActual(int &hora, int &minuto, int &segundo)
{
  if (wifiConectado && horaSincronizada)
  {
    // Usar hora NTP sincronizada
    timeClient.update();
    hora = timeClient.getHours();
    minuto = timeClient.getMinutes();
    segundo = timeClient.getSeconds();

    // Actualizar última hora conocida
    ultimaHora = hora;
    ultimoMinuto = minuto;
    ultimoSegundo = segundo;
    ultimaHoraSincronizada = millis();
  }
  else
  {
    // Calcular hora basada en la última sincronización
    unsigned long tiempoTranscurrido = millis() - ultimaHoraSincronizada;
    unsigned long segundosTotales = (ultimaHora * 3600UL) + (ultimoMinuto * 60UL) + ultimoSegundo;
    segundosTotales += (tiempoTranscurrido / 1000);

    hora = (segundosTotales / 3600) % 24;
    minuto = (segundosTotales % 3600) / 60;
    segundo = segundosTotales % 60;
  }
}

// --- Tarea de Sensores ---
void SensoresTask(void *pvParameters)
{
  (void)pvParameters;

  pinMode(PH_PIN, INPUT);
  pinMode(SOIL_PIN, INPUT);
  pinMode(NIVEL_PIN, INPUT_PULLUP);

  dht.begin();

  RTOS_DELAY(2000);

  Serial.println("[Sensores] Tarea de sensores iniciada");

  for (;;)
  {
    // Leer sensor de nivel
    bool nivelLeido = (digitalRead(NIVEL_PIN) == LOW);
    if (nivelLeido != nivelAguaOK)
    {
      nivelAguaOK = nivelLeido;
      Serial.printf("[Sensores] Cambio en nivel de agua: %s\n", nivelAguaOK ? "OK" : "BAJO");
    }

    // Leer humedad suelo
    int soilRaw = analogRead(SOIL_PIN);

    // Para sistemas con alta humedad, ajustamos el mapeo
    // 0% = completamente seco, 100% = completamente sumergido en agua
    int soilPercent = map(soilRaw, SOIL_DRY_VALUE, SOIL_WET_VALUE, 0, 100);
    soilPercent = constrain(soilPercent, 0, 100);

    // En sistemas hidropónicos, valores altos son normales
    if (soilPercent != lastSoilPercent)
    {
      lastSoilPercent = soilPercent;
      lastSoil = soilRaw; // Guardar valor crudo también
    }

    // Leer DHT22
    float temp = dht.readTemperature();
    float hum = dht.readHumidity();

    if (!isnan(temp) && temp != lastTemp)
    {
      lastTemp = temp;
    }
    if (!isnan(hum) && hum != lastHum)
    {
      lastHum = hum;
    }

    // Leer pH
    if (MEDIR_PH)
    {
      int phRaw = analogRead(PH_PIN);
      float voltage = phRaw * (3.3 / 4095.0);
      float phCalculado = 7.0 + ((voltage - 2.5) / 0.18);
      if (phCalculado != lastPH)
      {
        lastPH = phCalculado;
      }
    }

    // Debug cada 5 segundos
    static unsigned long lastPrint = 0;
    if (millis() - lastPrint > 5000)
    {
      lastPrint = millis();

      int hora, minuto, segundo;
      obtenerHoraActual(hora, minuto, segundo);
      String timestamp = formatTime(hora, minuto, segundo);

      String modo = wifiConectado ? "" : " [EMERGENCIA]";
      Serial.printf("[%s] pH=%.2f, Humedad=%d%%, Temp=%.1f°C, HumAire=%.1f%%, Nivel=%s%s\n",
                    timestamp.c_str(), lastPH, lastSoilPercent,
                    lastTemp, lastHum, nivelAguaOK ? "OK" : "BAJO", modo.c_str());
    }

    RTOS_DELAY(1000);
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

  Serial.println("[Riego] Tarea de riego iniciada");

  for (;;)
  {
    // Obtener hora actual
    int horaActual, minutoActual, segundoActual;
    obtenerHoraActual(horaActual, minutoActual, segundoActual);
    String timestamp = formatTime(horaActual, minutoActual, segundoActual);

    // === CONTROL DE NIVEL DE AGUA ===
    bool dentroHorarioLlenado = (horaActual >= HORA_INICIO_LLENADO || horaActual < HORA_FIN_LLENADO);

    // Solo llenar si estamos en horario de llenado Y el nivel está bajo
    if (dentroHorarioLlenado && !nivelAguaOK && !llenandoTanque)
    {
      Serial.printf("[Riego %s] Iniciando llenado automático - Nivel bajo\n", timestamp.c_str());
      llenandoTanque = true;
      digitalWrite(RELAY_VALVULA, LOW);
    }

    // Detener llenado si el nivel está OK o fuera de horario
    if (llenandoTanque && (nivelAguaOK || !dentroHorarioLlenado))
    {
      if (nivelAguaOK)
      {
        Serial.printf("[Riego %s] Tanque LLENO, cerrando válvula\n", timestamp.c_str());
      }
      else
      {
        Serial.printf("[Riego %s] Fuera de horario de llenado, cerrando válvula\n", timestamp.c_str());
      }
      digitalWrite(RELAY_VALVULA, HIGH);
      llenandoTanque = false;
    }

    // No regar mientras se llena el tanque
    if (llenandoTanque)
    {
      RTOS_DELAY(1000);
      continue;
    }

    // === SISTEMA DE RIEGO PRINCIPAL ===
    bool dentroHorarioRiego = (horaActual >= HORA_INICIO_RIEGO && horaActual < HORA_FIN_RIEGO);

    if (dentroHorarioRiego)
    {
      if (!cicloActivo)
      {
        cicloActivo = true;
        bombaEncendida = true;
        cicloStart = millis();
        digitalWrite(RELAY_BOMBA, LOW);
        Serial.printf("[Riego %s] Bomba ENCENDIDA - Ciclo de %lu min\n",
                      timestamp.c_str(), TIEMPO_RIEGO / 60000);
      }
      else
      {
        unsigned long tiempoTranscurrido = millis() - cicloStart;

        if (bombaEncendida && tiempoTranscurrido >= TIEMPO_RIEGO)
        {
          bombaEncendida = false;
          cicloStart = millis();
          digitalWrite(RELAY_BOMBA, HIGH);
          Serial.printf("[Riego %s] Bomba APAGADA - Descanso de %lu min\n",
                        timestamp.c_str(), TIEMPO_DESCANSO / 60000);
        }
        else if (!bombaEncendida && tiempoTranscurrido >= TIEMPO_DESCANSO)
        {
          bombaEncendida = true;
          cicloStart = millis();
          digitalWrite(RELAY_BOMBA, LOW);
          Serial.printf("[Riego %s] Bomba ENCENDIDA - Ciclo de %lu min\n",
                        timestamp.c_str(), TIEMPO_RIEGO / 60000);
        }
      }
    }
    else
    {
      if (cicloActivo || bombaEncendida)
      {
        cicloActivo = false;
        bombaEncendida = false;
        digitalWrite(RELAY_BOMBA, HIGH);
        Serial.printf("[Riego %s] Riego DETENIDO - %s\n", timestamp.c_str(),
                      !nivelAguaOK ? "Nivel bajo" : "Fuera de horario");
      }
    }

    RTOS_DELAY(1000);
  }
}

// --- Tarea WiFi + NTP ---
void WifiTask(void *pvParameters)
{
  (void)pvParameters;

  pinMode(LED_WIFI_PIN, OUTPUT);
  digitalWrite(LED_WIFI_PIN, LOW);

  Serial.println("[WiFi] Iniciando conexión...");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  bool conectado = false;
  unsigned long lastReconnectAttempt = 0;
  const unsigned long RECONNECT_INTERVAL = 30000;

  for (;;)
  {
    if (WiFi.status() == WL_CONNECTED)
    {
      if (!conectado)
      {
        conectado = true;
        wifiConectado = true;
        digitalWrite(LED_WIFI_PIN, HIGH);
        Serial.println("[WiFi] Conectado!");
        Serial.print("[WiFi] IP: ");
        Serial.println(WiFi.localIP());

        timeClient.begin();
        timeClient.forceUpdate();
        RTOS_DELAY(1000);

        // SINCRONIZAR HORA POR PRIMERA VEZ
        timeClient.update();
        ultimaHora = timeClient.getHours();
        ultimoMinuto = timeClient.getMinutes();
        ultimoSegundo = timeClient.getSeconds();
        ultimaHoraSincronizada = millis();
        horaSincronizada = true;

        Serial.printf("[NTP] Hora sincronizada: %s\n",
                      formatTime(ultimaHora, ultimoMinuto, ultimoSegundo).c_str());
      }

      // Mantener sincronización periódica
      timeClient.update();
      digitalWrite(LED_WIFI_PIN, HIGH);
    }
    else
    {
      if (conectado)
      {
        conectado = false;
        wifiConectado = false;
        Serial.println("[WiFi] Desconectado! Continuando con última hora conocida");
        Serial.printf("[WiFi] Última hora: %s\n",
                      formatTime(ultimaHora, ultimoMinuto, ultimoSegundo).c_str());
      }

      digitalWrite(LED_WIFI_PIN, (millis() % 2000 < 1000) ? HIGH : LOW);

      if (millis() - lastReconnectAttempt > RECONNECT_INTERVAL)
      {
        Serial.println("[WiFi] Intentando reconectar...");
        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        lastReconnectAttempt = millis();
      }
    }

    RTOS_DELAY(1000);
  }
}

// =================== FUNCIONES AUXILIARES ===================
TaskHandle_t TaskMQTTHandle = NULL;

void MQTTTask(void *pvParameters)
{

  (void)pvParameters;

  for (;;)
  {
    if (!wifiConectado)
    {
      RTOS_DELAY(5000);
      continue;
    }

    if (!client.connected())
    {
      while (!client.connected())
      {
        Serial.print("Conectando al broker MQTT...");
        if (client.connect("ESP32Client"))
        {
          Serial.println("Conectado");
        }
        else
        {
          Serial.print("Fallo, rc=");
          Serial.print(client.state());
          Serial.println(" Reintentando en 5 segundos...");
          delay(5000);
        }
      }
    }

    client.loop();

    // Publicar temperatura
    char tempStr[10];
    dtostrf(lastTemp, 4, 2, tempStr);
    client.publish(topic, tempStr);

    // Publicar humedad del aire
    char humStr[10];
    dtostrf(lastHum, 4, 2, humStr);
    client.publish(topic1, humStr);

    // Publicar nivel de agua
    client.publish(topic3, nivelAguaOK ? "1" : "0");

    // Publicar pH
    char phStr[10];
    dtostrf(lastPH, 4, 2, phStr);
    client.publish(topic4, phStr);

    // Publicar humedad del suelo
    char soilStr[10];
    itoa(lastSoilPercent, soilStr, 10);
    client.publish(topic5, soilStr);

    // Publicar estado de la bomba
    client.publish(topic6, bombaEncendida ? "1" : "0");

    // Esperar 10 segundos entre publicaciones
    RTOS_DELAY(10000);
  }
}

void mostrarEstadoSistema()
{
  int horaActual, minutoActual, segundoActual;
  obtenerHoraActual(horaActual, minutoActual, segundoActual);
  String timestamp = formatTime(horaActual, minutoActual, segundoActual);

  Serial.println("\n=== ESTADO DEL SISTEMA [" + timestamp + "] ===");
  Serial.printf("WiFi: %s\n", wifiConectado ? "CONECTADO" : "DESCONECTADO");
  Serial.printf("Hora Sincronizada: %s\n", horaSincronizada ? "SI" : "NO");
  Serial.printf("Nivel agua: %s\n", nivelAguaOK ? "OK" : "BAJO");
  Serial.printf("Llenando tanque: %s\n", llenandoTanque ? "SI" : "NO");
  Serial.printf("Bomba riego: %s\n", bombaEncendida ? "ENCENDIDA" : "APAGADA");
  Serial.printf("Ciclo activo: %s\n", cicloActivo ? "SI" : "NO");
  Serial.printf("Horario riego: %d:00 - %d:00\n", HORA_INICIO_RIEGO, HORA_FIN_RIEGO);
  Serial.printf("Horario llenado: %d:00 - %d:00\n", HORA_INICIO_LLENADO, HORA_FIN_LLENADO);
  Serial.println("==========================\n");
}

// =================== SETUP ===================
void setup()
{
  Serial.begin(115200);
  Serial.println("\n=== SISTEMA DE RIEGO AUTOMÁTICO INICIADO ===");
  Serial.println("Inicializando tareas...");
  espClient.setCACert(ca_cert);
  espClient.setCertificate(client_cert);
  espClient.setPrivateKey(client_key);
  client.setServer(mqtt_server, mqtt_port);

  // Inicializar tiempo por defecto (7:00 AM)
  ultimaHora = HORA_INICIO_RIEGO;
  ultimoMinuto = 0;
  ultimoSegundo = 0;
  ultimaHoraSincronizada = millis();

  // Crear tareas
  xTaskCreatePinnedToCore(SensoresTask, "SensoresTask", 4096, NULL, 1, &TaskSensorsHandle, 1);
  xTaskCreatePinnedToCore(RiegoTask, "RiegoTask", 4096, NULL, 2, &TaskRiegoHandle, 1);
  xTaskCreatePinnedToCore(WifiTask, "WifiTask", 4096, NULL, 1, &TaskWifiHandle, 0);
  xTaskCreatePinnedToCore(MQTTTask, "MQTTTask", 4096, NULL, 1, &TaskMQTTHandle, 1);

  Serial.println("Tareas creadas - Sistema operativo");

  RTOS_DELAY(5000);
  mostrarEstadoSistema();
}

void loop()
{
  static unsigned long lastStatus = 0;
  if (millis() - lastStatus > 30000)
  {
    mostrarEstadoSistema();
    lastStatus = millis();
  }

  RTOS_DELAY(1000);
}