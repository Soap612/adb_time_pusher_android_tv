# 📺 ESP32 ADB Time Pusher for Android TV

> **Automated, hardware-based System Clock & Timezone Synchronizer for Android TV (Dialog Viu Mini) via Native ADB TCP & RSA Authentication.**

---

## 🌟 Background & Problem Statement

In certain network setups—such as using **modded 4G LTE routers (e.g., Dialog ZLT S50)** running **V2Ray / Transparent Proxies**—raw UDP DNS (port 53) and NTP requests from IoT devices and Smart TVs are blocked or dropped during startup.

When an **Android TV (such as Dialog Viu Mini, Xiaomi Mi Box, Android 9/10/11 TV)** boots up without working NTP/DNS:
* The system date resets to default factory time (e.g., **Year 2021**).
* **YouTube, Netflix, Disney+, and Google Play Store fail completely** with SSL certificate errors (`NET::ERR_CERT_DATE_INVALID`).
* Standard Android TV settings block non-root applications from modifying the system clock.

---

## ⚡ How It Works

This project turns an inexpensive **ESP32 microcontroller** into a dedicated network time daemon:

1. **Direct IP HTTP Time Fetch (Bypasses Router DNS):**  
   Fetches true UTC epoch timestamp directly from Microsoft/Google Direct IPs (`http://13.107.246.70` with `Host: aka.ms`), completely bypassing broken router DNS servers.
2. **Native ADB TCP Socket Connection:**  
   Connects to Android TV ADB daemon on `192.168.x.x:5555`.
3. **Embedded `mbedtls` RSA-2048 Handshake:**  
   Signs Android ADB 20-byte authentication tokens using your authorized PC RSA private key (`~/.android/adbkey`).
4. **Instant Clock Injection:**  
   Disables automatic time sync and executes shell commands (`cmd alarm set-timezone` & `cmd alarm set-time`) to force-update the Android system clock instantly!

---

## 🛠️ Hardware Requirements

* **ESP32 Development Module** (ESP32-WROOM-32, NodeMCU ESP32, ESP32-C3/S3).
* Micro-USB or USB-C Cable (Can be powered directly from the TV's USB port!).

---

## 🚀 Quick Setup Guide

### 1. Extract your PC's Authorized ADB Key

If you have connected to your TV via ADB from your PC before, your PC's authorized key is stored at:
* **Windows:** `C:\Users\<YourUsername>\.android\adbkey` and `adbkey.pub`
* **Linux / macOS:** `~/.android/adbkey` and `adbkey.pub`

*(If you haven't connected PC to TV before, run `adb connect <TV_IP>:5555` once from your PC and accept the prompt on the TV screen).*

### 2. Configure Credentials

Open `src/main.cpp` (PlatformIO) or `esp32_adb_time_sync.ino` (Arduino IDE):

```cpp
// ===== CONFIGURATION =====
const char *WIFI_SSID = "YOUR_WIFI_SSID";
const char *WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char *TV_IP     = "192.168.8.200"; // Your Android TV IP address
const int   ADB_PORT  = 5555;

// RSA Private Key PEM (~/.android/adbkey)
const char *PRIVATE_KEY_PEM = 
  "-----BEGIN PRIVATE KEY-----\n"
  "YOUR_PEM_PRIVATE_KEY_CONTENTS_HERE\n"
  "-----END PRIVATE KEY-----\n";

// Authorized Public Key string (~/.android/adbkey.pub)
const char *PUBLIC_KEY_STR = "YOUR_PUBLIC_KEY_STRING_HERE";
```

### 3. Flash to ESP32

#### Option A: PlatformIO (Recommended)
```bash
pio run -t upload
```

#### Option B: Arduino IDE
1. Install **ESP32 Board Support** (`https://dl.espressif.com/dl/package_esp32_index.json`).
2. Select Board: **ESP32 Dev Module**.
3. Open `esp32_adb_time_sync.ino` and click **Upload**.

---

## 🔬 Serial Monitor Output Example

```text
--- ESP32 ADB Time Pusher Started ---
Connecting to Wi-Fi...
Wi-Fi Connected! IP: 192.168.8.142
Attempting time sync to TV...
Fetching Date header from: http://13.107.246.70
Success! HTTP Date Header: Wed, 05 Aug 2026 17:45:00 GMT
Fetched Epoch Millis (UTC): 1785932700000
  -> TV requested ADB RSA Auth Token. Reading 20-byte token...
  -> Token signed directly! Sending RSA Signature to TV...
  -> RSA Signature Accepted! TV is now CONNECTED & AUTHENTICATED!
  -> Disabling Android Auto Time...
  -> Setting Timezone to Asia/Colombo...
  -> Setting Clock Time (cmd alarm)...
>>> Time & Timezone Synced! Sleeping for 6 hours... <<<
```

---

## ❓ Troubleshooting

| Issue | Cause | Solution |
|---|---|---|
| `Access is denied (COM port busy)` | Serial monitor is open | Close PlatformIO / Arduino Serial Monitor before flashing. |
| `ADB TCP connect failed` | ADB disabled or wrong IP | Enable Wireless Debugging / ADB Debugging in Android TV Developer Options. |
| `TV Auth Failed` | RSA Key mismatch | Re-copy `adbkey` and `adbkey.pub` from the PC that is authorized on the TV. |

---

## 📜 License

MIT License. Free to use, modify, and distribute for personal or commercial projects!
