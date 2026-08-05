/*
 * ESP32 ADB Time Pusher for Android TV (Dialog Viu Mini)
 * Full Spec-Compliant ADB Session Manager with Correct RSA Signature & RSA Key Fallback
 */

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <mbedtls/pk.h>
#include <time.h>

// ===== CONFIGURATION =====
const char *WIFI_SSID = "YOUR_WIFI_SSID";
const char *WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char *TV_IP     = "192.168.1.100"; // Your Android TV IP address
const int   ADB_PORT  = 5555;

// Direct IP endpoints (Bypasses Router DNS Completely!)
const char *TIME_SERVERS[] = {
    "http://13.107.246.70",  // Direct IP for aka.ms (Microsoft)
    "http://20.112.250.133", // Backup Direct IP for Microsoft
    "http://142.250.190.46"  // Direct IP for Google
};
const int NUM_SERVERS = 3;

// ADB Protocol Constants
#define A_CNXN 0x4E584E43 // "CNXN"
#define A_AUTH 0x48545541 // "AUTH"
#define A_OPEN 0x4E45504F // "OPEN"
#define A_OKAY 0x59414B4F // "OKAY"
#define A_CLSE 0x45534C43 // "CLSE"
#define A_WRTE 0x45545257 // "WRTE"

#define ADB_AUTH_TOKEN     1
#define ADB_AUTH_SIGNATURE 2
#define ADB_AUTH_RSAKEY    3

// Authorized RSA Private Key from PC (~/.android/adbkey)
const char *PRIVATE_KEY_PEM =
    "-----BEGIN PRIVATE KEY-----\n"
    "YOUR_RSA_PRIVATE_KEY_PEM_HERE\n"
    "-----END PRIVATE KEY-----\n";

// Authorized Public Key string from PC (~/.android/adbkey.pub)
const char *PUBLIC_KEY_STR = "YOUR_RSA_PUBLIC_KEY_STRING_HERE";

struct AdbHeader {
  uint32_t command;
  uint32_t arg0;
  uint32_t arg1;
  uint32_t data_length;
  uint32_t data_crc32;
  uint32_t magic;
};

// Function Prototypes
bool syncTimeToTV();
long long fetchEpochFromHTTP();
long long parseHttpDateToEpoch(String dateStr);
bool executeAdbSession(long long epochMillis);
bool sendAdbPacket(WiFiClient &client, uint32_t cmd, uint32_t arg0,
                   uint32_t arg1, const uint8_t *payload, size_t payloadLen);
bool readAdbHeader(WiFiClient &client, AdbHeader &header);
bool readBytesExact(WiFiClient &client, uint8_t *buf, size_t len);
bool signAdbToken(const uint8_t *token, size_t tokenLen, uint8_t *sigOut,
                  size_t *sigLen);
void runSingleAdbCommand(WiFiClient &client, uint32_t localId, String cmdStr);

bool isSynced = false;

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n--- ESP32 ADB Time Pusher Started ---");

  setenv("TZ", "UTC0", 1);
  tzset();

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to Wi-Fi...");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi Connected! IP: " + WiFi.localIP().toString());
}

void loop() {
  if (!isSynced) {
    Serial.println("Attempting time sync to TV...");
    isSynced = syncTimeToTV();

    if (!isSynced) {
      Serial.println("Sync pending (Internet or TV ADB loading). Retrying in 15 seconds...");
      delay(15000);
    } else {
      Serial.println(">>> Time & Timezone Synced! Sleeping for 6 hours... <<<");
    }
  } else {
    delay(6 * 3600 * 1000);
    isSynced = false;
  }
}

bool syncTimeToTV() {
  long long epochMillis = fetchEpochFromHTTP();
  if (epochMillis <= 0) {
    Serial.println("Failed to fetch time over HTTP from all servers.");
    return false;
  }

  Serial.printf("Fetched Epoch Millis (UTC): %lld\n", epochMillis);

  return executeAdbSession(epochMillis);
}

long long fetchEpochFromHTTP() {
  for (int i = 0; i < NUM_SERVERS; i++) {
    const char *url = TIME_SERVERS[i];
    Serial.printf("Fetching Date header from: %s\n", url);

    HTTPClient http;
    http.begin(url);
    http.setTimeout(5000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.addHeader("Host", "aka.ms");

    const char *headerKeys[] = {"Date", "date"};
    http.collectHeaders(headerKeys, 2);

    int httpCode = http.GET();
    long long epochMs = 0;

    if (httpCode > 0) {
      String dateHeader = http.header("Date");
      if (dateHeader.length() < 20) {
        dateHeader = http.header("date");
      }

      if (dateHeader.length() >= 20) {
        Serial.println("Success! HTTP Date Header: " + dateHeader);
        epochMs = parseHttpDateToEpoch(dateHeader);
        http.end();
        if (epochMs > 0)
          return epochMs;
      }
    } else {
      Serial.printf("HTTP GET to %s failed: %s\n", url,
                    http.errorToString(httpCode).c_str());
    }

    http.end();
    delay(500);
  }

  return 0;
}

long long parseHttpDateToEpoch(String dateStr) {
  if (dateStr.length() < 25)
    return 0;

  struct tm tm;
  memset(&tm, 0, sizeof(tm));

  int day = dateStr.substring(5, 7).toInt();
  String monthStr = dateStr.substring(8, 11);
  int year = dateStr.substring(12, 16).toInt();
  int hour = dateStr.substring(17, 19).toInt();
  int min = dateStr.substring(20, 22).toInt();
  int sec = dateStr.substring(23, 25).toInt();

  const char *months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int month = 0;
  for (int i = 0; i < 12; i++) {
    if (monthStr.equalsIgnoreCase(months[i])) {
      month = i;
      break;
    }
  }

  tm.tm_mday = day;
  tm.tm_mon = month;
  tm.tm_year = year - 1900;
  tm.tm_hour = hour;
  tm.tm_min = min;
  tm.tm_sec = sec;

  time_t t = mktime(&tm);
  return ((long long)t) * 1000LL;
}

uint32_t calcAdbChecksum(const uint8_t *data, size_t len) {
  uint32_t sum = 0;
  for (size_t i = 0; i < len; i++) {
    sum += data[i];
  }
  return sum;
}

bool sendAdbPacket(WiFiClient &client, uint32_t cmd, uint32_t arg0,
                   uint32_t arg1, const uint8_t *payload, size_t payloadLen) {
  uint32_t crc =
      (payload && payloadLen > 0) ? calcAdbChecksum(payload, payloadLen) : 0;

  AdbHeader header;
  header.command = cmd;
  header.arg0 = arg0;
  header.arg1 = arg1;
  header.data_length = payloadLen;
  header.data_crc32 = crc;
  header.magic = cmd ^ 0xFFFFFFFF;

  size_t written = client.write((const uint8_t *)&header, sizeof(header));
  if (written != sizeof(header))
    return false;

  if (payload && payloadLen > 0) {
    client.write(payload, payloadLen);
  }
  client.flush();
  return true;
}

bool readAdbHeader(WiFiClient &client, AdbHeader &header) {
  unsigned long start = millis();
  while (client.available() < (int)sizeof(AdbHeader) &&
         millis() - start < 3000) {
    delay(10);
  }

  if (client.available() >= (int)sizeof(AdbHeader)) {
    client.read((uint8_t *)&header, sizeof(header));
    return true;
  }
  return false;
}

bool readBytesExact(WiFiClient &client, uint8_t *buf, size_t len) {
  unsigned long start = millis();
  size_t readCount = 0;
  while (readCount < len && millis() - start < 2000) {
    if (client.available()) {
      buf[readCount++] = client.read();
    } else {
      delay(5);
    }
  }
  return readCount == len;
}

// Signs ADB token using PC's RSA-2048 private key DIRECTLY (without hashing token twice)
bool signAdbToken(const uint8_t *token, size_t tokenLen, uint8_t *sigOut,
                  size_t *sigLen) {
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);

  int ret = mbedtls_pk_parse_key(&pk, (const uint8_t *)PRIVATE_KEY_PEM,
                                 strlen(PRIVATE_KEY_PEM) + 1, NULL, 0);
  if (ret != 0) {
    mbedtls_pk_free(&pk);
    return false;
  }

  ret = mbedtls_pk_sign(&pk, MBEDTLS_MD_SHA1, token, tokenLen, sigOut, sigLen,
                        NULL, NULL);
  mbedtls_pk_free(&pk);

  return (ret == 0);
}

void runSingleAdbCommand(WiFiClient &client, uint32_t localId, String cmdStr) {
  String openPayload = "shell:" + cmdStr;
  sendAdbPacket(client, A_OPEN, localId, 0,
                (const uint8_t *)openPayload.c_str(), openPayload.length() + 1);

  // Read response packet header
  AdbHeader resp;
  if (readAdbHeader(client, resp)) {
    if (resp.command == A_OKAY) {
      Serial.println("    -> Command ACCEPTED by TV!");
    } else {
      Serial.printf("    -> TV returned status: 0x%08X\n", resp.command);
    }

    // Flush any incoming payload bytes
    if (resp.data_length > 0) {
      uint8_t dummy[128];
      size_t toRead =
          resp.data_length > sizeof(dummy) ? sizeof(dummy) : resp.data_length;
      readBytesExact(client, dummy, toRead);
    }
  }
  delay(150);
}

bool executeAdbSession(long long epochMillis) {
  WiFiClient client;
  if (!client.connect(TV_IP, ADB_PORT)) {
    Serial.println("ADB TCP connect failed.");
    return false;
  }

  // 1. Send CNXN
  const char *hostPayload = "host::";
  if (!sendAdbPacket(client, A_CNXN, 0x01000000, 0x00001000,
                     (const uint8_t *)hostPayload, strlen(hostPayload) + 1)) {
    client.stop();
    return false;
  }

  // 2. Read TV handshake response
  AdbHeader resp;
  if (!readAdbHeader(client, resp)) {
    Serial.println("No handshake response from TV.");
    client.stop();
    return false;
  }

  // 3. Handle RSA Authentication Handshake
  if (resp.command == A_AUTH && resp.arg0 == ADB_AUTH_TOKEN) {
    Serial.println("  -> TV requested ADB RSA Auth Token. Reading 20-byte token...");
    uint8_t token[64];
    size_t tokenLen =
        resp.data_length > sizeof(token) ? sizeof(token) : resp.data_length;
    readBytesExact(client, token, tokenLen);

    // Sign 20-byte token directly using mbedtls
    uint8_t signature[256];
    size_t sigLen = sizeof(signature);
    if (!signAdbToken(token, tokenLen, signature, &sigLen)) {
      Serial.println("  -> RSA Signing Failed.");
      client.stop();
      return false;
    }

    Serial.println("  -> Token signed directly! Sending RSA Signature to TV...");
    sendAdbPacket(client, A_AUTH, ADB_AUTH_SIGNATURE, 0, signature, sigLen);

    // Read TV response to RSA signature
    if (!readAdbHeader(client, resp)) {
      Serial.println("  -> No response from TV after signature.");
      client.stop();
      return false;
    }

    // IF TV asks for Public Key (arg0 == ADB_AUTH_TOKEN or AUTH again), send Public Key!
    if (resp.command == A_AUTH) {
      Serial.println("  -> TV requested RSA Public Key (arg0 = 3). Sending Public Key...");
      sendAdbPacket(client, A_AUTH, ADB_AUTH_RSAKEY, 0,
                    (const uint8_t *)PUBLIC_KEY_STR,
                    strlen(PUBLIC_KEY_STR) + 1);

      // Read final A_CNXN response
      if (!readAdbHeader(client, resp)) {
        Serial.println("  -> No response from TV after public key.");
        client.stop();
        return false;
      }
    }

    if (resp.command != A_CNXN) {
      Serial.printf("  -> TV Auth Failed! Expected CNXN (0x4E584E43), got: 0x%08X (arg0: %d)\n",
                    resp.command, resp.arg0);
      client.stop();
      return false;
    }

    Serial.println("  -> RSA Signature Accepted! TV is now CONNECTED & AUTHENTICATED!");
  } else if (resp.command != A_CNXN) {
    Serial.printf("  -> Unexpected TV handshake response: 0x%08X\n",
                  resp.command);
    client.stop();
    return false;
  }

  // 4. NOW RUN COMMANDS ON AUTHENTICATED SESSION
  long epochSec = epochMillis / 1000;

  Serial.println("  -> Disabling Android Auto Time...");
  runSingleAdbCommand(client, 1, "settings put global auto_time 0");

  Serial.println("  -> Setting Timezone to Asia/Colombo...");
  runSingleAdbCommand(client, 2, "cmd alarm set-timezone Asia/Colombo");

  Serial.println("  -> Setting Clock Time (cmd alarm)...");
  runSingleAdbCommand(client, 3, "cmd alarm set-time " + String(epochMillis));

  Serial.println("  -> Setting Clock Time (date -s)...");
  runSingleAdbCommand(client, 4, "date -s @" + String(epochSec));

  Serial.println("  -> Persisting Timezone property...");
  runSingleAdbCommand(client, 5, "setprop persist.sys.timezone Asia/Colombo");

  client.stop();
  return true;
}
