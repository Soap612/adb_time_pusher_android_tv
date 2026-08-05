# 📺 ESP32 Automatic Time Fixer for Android TV (Dialog Viu Mini)

> **Fix YouTube, Netflix & Play Store SSL errors on Android TV when behind modded 4G routers or V2Ray proxies — 100% automatically using a $3 ESP32 board!**

---

## ❓ What is the Problem?

If you use a **modded 4G LTE router (like Dialog ZLT S50, V2Ray, or transparent proxies)**, your router drops time-check requests (UDP DNS & NTP). 

When your **Android TV (Dialog Viu Mini, Xiaomi Mi Box, etc.)** turns on:
* 🕒 The TV date resets to **Year 2021**.
* ❌ **YouTube, Netflix, Disney+, and Google Play Store break** with `SSL / Certificate Expired` errors.
* 🔒 Android TV blocks normal apps from changing system time unless rooted.

---

## 💡 How This ESP32 Solution Fixes It

You plug a cheap **ESP32 microcontroller** into the back USB port of your TV:
1. Every time the TV turns on, the ESP32 connects to your Wi-Fi.
2. It fetches the exact world time directly via HTTP (bypassing router blocks).
3. It connects to your TV over local Wi-Fi ADB and sets the TV clock and timezone automatically in 2 seconds!

---

## 🛒 What You Need

* **ESP32 Board** (NodeMCU ESP32, ESP-WROOM-32, etc. Costs ~$3 - $5).
* **USB Cable** to plug ESP32 into your TV's USB port.
* **A PC / Laptop** (Windows or Mac) for 5 minutes of one-time setup.

---

## 🚀 Beginner Setup Guide (10 Minutes)

### Step 1: Find Your TV's IP Address & Enable ADB

1. Turn on your Android TV.
2. Go to **Settings ⚙️ -> Network & Internet -> Wi-Fi**.
3. Click your Wi-Fi network and write down the **IP Address** (e.g., `192.168.8.200`).
4. Enable **Developer Options**:
   * Go to **Settings ⚙️ -> Device Preferences -> About**.
   * Scroll down to **Build** and click OK on your remote **7 times** until it says *"You are now a developer!"*.
5. Go back to **Device Preferences -> Developer Options** -> Turn **ON** `Network Debugging` (or `ADB Debugging`).

---

### Step 2: Connect PC to TV Once (Authorization)

1. On your PC, download [Android Platform Tools (ADB)](https://developer.android.com/tools/releases/platform-tools).
2. Extract the zip file, open Command Prompt (`cmd`) inside the folder, and type:
   ```cmd
   adb connect 192.168.8.200:5555
   ```
   *(Replace `192.168.8.200` with your TV's IP).*
3. **Look at your TV Screen**: A prompt will pop up. Check **"Always allow from this computer"** and click **OK**.

---

### Step 3: Copy Your Key Secrets into Code

When you completed Step 2, your PC created authorized keys in your user folder:
* **Windows path:** `C:\Users\<YourUsername>\.android\`

Open `src/main.cpp` (or `esp32_adb_time_sync.ino`):

1. Put your **Wi-Fi SSID, Password & TV IP**:
   ```cpp
   const char *WIFI_SSID = "MyHomeWiFi";
   const char *WIFI_PASS = "MyPassword123";
   const char *TV_IP     = "192.168.8.200";
   ```

2. Open `C:\Users\<YourUsername>\.android\adbkey` in Notepad, copy everything, and paste it into `PRIVATE_KEY_PEM`:
   ```cpp
   const char *PRIVATE_KEY_PEM =
       "-----BEGIN PRIVATE KEY-----\n"
       "MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQDgkIGwV/kGm1Oo\n"
       "... (your key lines) ...\n"
       "-----END PRIVATE KEY-----\n";
   ```

3. Open `C:\Users\<YourUsername>\.android\adbkey.pub` in Notepad, copy the single line of text, and paste it into `PUBLIC_KEY_STR`:
   ```cpp
   const char *PUBLIC_KEY_STR = "QAAAAFe8wFu... (your public key) ...";
   ```

---

### Step 4: Flash the ESP32

#### Option A: Using Arduino IDE (Easiest for Beginners)
1. Open [Arduino IDE](https://www.arduino.cc/en/software).
2. Go to **File -> Preferences**, and add this URL to *Additional Boards Manager URLs*:  
   `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
3. Go to **Tools -> Board -> Boards Manager**, search for `esp32` and install it.
4. Select Board: **ESP32 Dev Module**, select your COM port, open `esp32_adb_time_sync.ino`, and click **Upload ➔**.

#### Option B: Using PlatformIO (VS Code)
```bash
pio run -t upload
```

---

### Step 5: Plug It into Your TV! 🔌

Unplug the ESP32 from your PC and plug it into **any USB port behind your Android TV**.

That's it! Every time your TV powers on:
* ESP32 turns on with the TV.
* Fixes TV time & timezone in 2 seconds.
* YouTube and Netflix open without any date/SSL errors! 🎉

---

## ❓ Frequently Asked Questions

* **Does this require rooting the TV?**  
  No! It uses standard Android Developer ADB commands. Your TV stays 100% stock and Netflix HD / Widevine L1 keys remain intact.
* **Can I power the ESP32 from the TV USB port?**  
  Yes! The TV USB port powers the ESP32 automatically whenever the TV is on.

---

## 📜 License
MIT License - Free for everyone!
