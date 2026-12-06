# Pico W Temperature Alarm

A full IoT system built with a **Raspberry Pi Pico W**. The Pico shows a temperature on
its screen, raises an alarm with lights and a buzzer when it goes above **30 °C**, and
sends every reading over Wi-Fi to a **Node.js + Express** backend. The backend stores the
readings in an **SQLite** database and shows them live on a web **dashboard**.

**Team:** Camelia Zameni & Nayeem

---

## Contents

- [Course requirements checklist](#course-requirements-checklist)
- [Project timeline](#project-timeline)
- [How it works](#how-it-works)
- [Project structure](#project-structure)
- [API endpoints](#api-endpoints)
  - [POST /readings](#post-readings)
  - [GET /readings](#get-readings)
- [Important code explained](#important-code-explained)
  - [Hardware (C++)](#1-hardware-c)
  - [Backend (Node.js + Express)](#2-backend-nodejs--express)
  - [Database (SQLite)](#3-database-sqlite)
  - [Frontend (dashboard)](#4-frontend-dashboard)
- [Security](#security)
- [Getting started](#getting-started)
- [Testing with Postman](#testing-with-postman)
- [Troubleshooting](#troubleshooting)
- [Next steps](#next-steps)

---

## Course requirements checklist

Where each requirement from the course can be found in this repository.

| Requirement | Done | Where to find it |
|---|:---:|---|
| Wiring (Joy-IT Explorer Board, no extra wiring) | ✅ | [Hardware table](#hardware) |
| Hardware with MicroPython, then rewritten in C++ | ✅ | [`pico-w-temp-monitor/smarthome.cpp`](pico-w-temp-monitor/smarthome.cpp) |
| C++ environment set up (VS Code, Pico SDK, CMake) | ✅ | [`pico-w-temp-monitor/CMakeLists.txt`](pico-w-temp-monitor/CMakeLists.txt) |
| Hardware sends data to the backend | ✅ | [`pico-w-temp-monitor/src/wifi_sender.cpp`](pico-w-temp-monitor/src/wifi_sender.cpp) |
| Backend server with **Node.js** and **Express** | ✅ | [`temp-backend-node/server.js`](temp-backend-node/server.js) |
| Backend **receives**, **stores** and **gives** the data | ✅ | [API endpoints](#api-endpoints) |
| **POST** and **GET** requests (endpoints) | ✅ | [`POST /readings`](#post-readings), [`GET /readings`](#get-readings) |
| Database | ✅ | [`temp-backend-node/database.js`](temp-backend-node/database.js) (SQLite) |
| **Prevent SQL injection** with **parameterized SQL** | ✅ | [Database](#3-database-sqlite), [Security](#security) |
| **No `.env` files or passwords in GitHub** | ✅ | [`.gitignore`](.gitignore), [Security](#security) |
| Tested with **Postman** | ✅ | [`temp-backend-node/postman_collection.json`](temp-backend-node/postman_collection.json) |
| Frontend: **dashboard** | ✅ | [`temp-backend-node/dashboard.html`](temp-backend-node/dashboard.html) |
| Frontend: **WebSockets** | ✅ | [WebSocket code](#2-backend-nodejs--express) and [dashboard](#4-frontend-dashboard) |
| Frontend: **webhooks** | ✅ | `callWebhook()` in `server.js` (optional, enabled with `WEBHOOK_URL`) |

---

## Project timeline

The course milestones, and what this project delivers for each.

| Date | Course milestone | In this project |
|---|---|---|
| 9.11.2026 | Hardware completed, backend server running | Pico W on the Explorer Board with screen, LEDs and buzzer |
| 16.11.2026 | Backend: POST and GET requests, prevent SQL injection | `POST /readings`, `GET /readings`, parameterized SQL |
| 30.11.2026 | Frontend: dashboard, WebSockets, webhooks | Live dashboard over a WebSocket, optional alarm webhook |
| 30.11.2026 | Final presentation | Full system shown live: Pico → Wi-Fi → backend → database → dashboard |
| 7.12.2026 | Code submitted to GitHub | This repository, with this README |

---

## How it works

```mermaid
flowchart LR
    A["Pico W<br/>(C++)"] -- "HTTP POST /readings<br/>over Wi-Fi" --> B["Backend server<br/>(Node.js + Express)"]
    B -- "parameterized SQL" --> C[("SQLite<br/>readings.db")]
    D["Dashboard<br/>(browser)"] -- "GET /readings" --> B
    B -- "WebSocket /ws<br/>live updates" --> D
```

1. **Input:** the temperature is typed in the serial monitor (0–99 °C).
2. **Hardware:** the Pico W shows the value on its screen with **OK** or **ALERT**. Above
   30 °C the RGB LEDs flash red and the buzzer beeps.
3. **Send:** the Pico connects to Wi-Fi and sends the reading to the backend with an
   HTTP **POST** request.
4. **Backend:** the Express server checks the API key and the value, adds the time,
   decides if it is an alarm, and saves it in the database.
5. **Live update:** the server pushes the new reading to every open dashboard over a
   **WebSocket**.
6. **Frontend:** the dashboard shows the latest value, a chart and a table. It loads the
   history with a **GET** request.

The alarm is decided **on the Pico itself**, so the lights and buzzer still work when the
Wi-Fi or the server is down.

### Hardware

| Part | Details |
|---|---|
| Microcontroller | Raspberry Pi Pico W (RP2040 + CYW43439 Wi-Fi chip) |
| Board | Joy-IT Explorer Board (RB-P-XPLR) |
| Screen | 1.8" TFT (ST7735) on SPI: CS GP17, DC GP3, RES GP6, BL GP2, SCK GP18, MOSI GP19 |
| LEDs | 4 × WS2812 RGB LEDs on GP1 |
| Buzzer | GP27 (the board's BUZZER switch must be ON) |

---

## Project structure

```
pico-w-temperature-alarm/
├── README.md                     This file
├── .gitignore                    Keeps secrets and generated files out of git
│
├── pico-w-temp-monitor/          HARDWARE: firmware for the Pico W (C++)
│   ├── smarthome.cpp             Main program: screen, LEDs, buzzer, alarm, input
│   ├── src/
│   │   └── wifi_sender.cpp       Wi-Fi connection and the HTTP POST to the backend
│   ├── include/
│   │   ├── backend.hpp           Functions offered by wifi_sender.cpp
│   │   ├── lwipopts.h            Settings for the lwIP network stack
│   │   └── secrets.example.h     Template for secrets.h (Wi-Fi, server IP, API key)
│   ├── ws2812.pio                PIO program that drives the RGB LEDs
│   ├── CMakeLists.txt            Build configuration (Pico SDK 2.3.1, board pico_w)
│   ├── pico_sdk_import.cmake     Finds the Pico SDK
│   └── .gitignore                Keeps build/ and secrets.h out of git
│
└── temp-backend-node/            BACKEND + FRONTEND (Node.js)
    ├── server.js                 Express server: endpoints, WebSocket, webhook
    ├── database.js               All SQL, with parameterized queries
    ├── dashboard.html            Frontend: live dashboard (HTML, CSS, JavaScript)
    ├── package.json              Project info and packages (express, ws)
    ├── .env.example              Template for .env (API key, database file)
    ├── postman_collection.json   Ready-made Postman requests
    ├── start.bat                 Windows: installs packages and starts the server
    └── .gitignore                Keeps .env, the database and node_modules out of git
```

Files that are **not** in the repository (listed in `.gitignore`): `secrets.h`, `.env`,
`readings.db`, `node_modules/` and `build/`.

---

## API endpoints

The backend runs on **port 8000**. It has two endpoints.

| Method | Endpoint | Used by | Purpose |
|---|---|---|---|
| `POST` | `/readings` | Pico W, Postman | Save a new temperature reading |
| `GET` | `/readings` | Dashboard, Postman | Get the saved readings, newest first |

It also serves the dashboard at `GET /` and a WebSocket at `/ws`.

### `POST /readings`

Saves one temperature reading. **Requires the API key.**

**Request**

```http
POST /readings HTTP/1.1
Host: 192.168.x.x:8000
Content-Type: application/json
X-API-Key: <your API key>

{"temperature": 35}
```

| Part | Value |
|---|---|
| Header `X-API-Key` | The key from the backend's `.env` file |
| Body `temperature` | A number from -40 to 125 |

**Response: `201 Created`**

```json
{
  "id": 6,
  "time": "2026-11-29T14:52:45+00:00",
  "temperature": 35,
  "alarm": true
}
```

The server adds `id` and `time` itself, and sets `alarm` to `true` when the
temperature is above 30 °C.

**Possible answers**

| Status | Meaning | Example cause |
|---|---|---|
| `201 Created` | Saved | Valid request |
| `401 Unauthorized` | Wrong or missing API key | No `X-API-Key` header |
| `422 Unprocessable Entity` | Invalid value | `"temperature": "abc"` or `500` |
| `400 Bad Request` | Body is not valid JSON | `{bad` |

**Try it with curl**

```bash
curl -X POST http://localhost:8000/readings \
  -H "Content-Type: application/json" \
  -H "X-API-Key: <your API key>" \
  -d '{"temperature": 35}'
```

### `GET /readings`

Returns the saved readings, **newest first**. No API key needed.

**Request**

```http
GET /readings?limit=10 HTTP/1.1
Host: localhost:8000
```

| Query parameter | Default | Allowed |
|---|---|---|
| `limit` | 50 | Whole number from 1 to 1000 |

**Response: `200 OK`**

```json
[
  { "id": 7, "time": "2026-11-29T14:53:15+00:00", "temperature": 23, "alarm": false },
  { "id": 6, "time": "2026-11-29T14:52:45+00:00", "temperature": 37, "alarm": true }
]
```

A `limit` that is not a whole number from 1 to 1000 returns `422`.

**Try it with curl**

```bash
curl http://localhost:8000/readings?limit=10
```

---

## Important code explained

### 1. Hardware (C++)

#### `pico-w-temp-monitor/smarthome.cpp`: the main program

**Pins and alarm settings**

```cpp
#define LED_PIN     1      // 4 RGB LEDs (one data pin)
#define BUZZER_PIN  27
#define TEMP_LIMIT      30       // alarm only when the temperature is ABOVE this
#define BLINK_MS        300      // each LED/buzzer on or off step
#define BURST_MS        3000     // blink and beep for 3 seconds
#define PAUSE_MS        3000     // then take a break
#define ALARM_TOTAL_MS  600000   // stop completely after 10 minutes
```

The pin numbers match the Joy-IT Explorer Board. The alarm blinks and beeps for 3 seconds,
pauses for 3 seconds, and repeats until 10 minutes have passed.

**Hardware drivers**

| Function | What it does |
|---|---|
| `tft_init()`, `draw_text()` | Starts the ST7735 screen over SPI and draws text with a small built-in font |
| `buzzer_init()`, `buzzer(on)` | Makes a 2 kHz tone on GP27 with **PWM** |
| `leds_init()`, `leds_all(r, g, b)` | Drives the WS2812 LEDs with the Pico's **PIO** (program in `ws2812.pio`) |
| `read_temperature(temp)` | Reads what is typed in the serial monitor and accepts a number from 0 to 99 |
| `show_temp(temp)` | Shows the value and **OK** (green) or **ALERT** (red) on the screen |

**The main loop**

```cpp
backend_connect_wifi();               // join the Wi-Fi once at start-up

while (true) {
    if (read_temperature(temp)) {      // a new temperature was typed
        show_temp(temp);                 // 1. show it on the screen
        backend_send_temperature(temp);  // 2. POST it to the backend
        alarm_running = temp > TEMP_LIMIT; // 3. start or stop the alarm
        ...
    }
    if (alarm_running) {
        // burst / pause pattern: red LEDs and buzzer on and off together
    }
    sleep_ms(20);
}
```

#### `pico-w-temp-monitor/src/wifi_sender.cpp`: sending data to the backend

```cpp
bool backend_connect_wifi();              // join the Wi-Fi network from secrets.h
bool backend_send_temperature(int temp);  // send one reading with HTTP POST
```

- **`backend_connect_wifi()`** starts the Wi-Fi chip in *station mode* (joins an
  existing network) and connects with the name and password from `secrets.h`.
- **`backend_send_temperature()`** opens a TCP connection to `SERVER_IP:8000` with the
  **lwIP** network stack and sends this request:

```cpp
"POST /readings HTTP/1.1\r\n"
"Host: %s:%d\r\n"
"Content-Type: application/json\r\n"
"X-API-Key: %s\r\n"
"Content-Length: %d\r\n"
"Connection: close\r\n"
"\r\n"
"{\"temperature\": %d}"
```

- If the Wi-Fi is not connected, it tries again and prints the result. Every step is
  printed in the serial monitor, for example `Backend: answered with status 201`.

#### `pico-w-temp-monitor/include/secrets.h`: private settings

```cpp
#define WIFI_SSID      "your-wifi-name"
#define WIFI_PASSWORD  "your-wifi-password"
#define SERVER_IP      "192.168.1.100"   // the computer that runs the backend
#define SERVER_PORT    8000
#define API_KEY        "your-api-key"    // same as API_KEY in the backend's .env
```

This file is **not** in the repository. Copy `secrets.example.h` to `secrets.h` and fill
it in.

### 2. Backend (Node.js + Express)

#### `temp-backend-node/server.js`

**Settings and app**

```js
process.loadEnvFile(envFile);         // read API_KEY from .env
const app = express();
app.use(express.json());              // read JSON request bodies
```

**POST /readings: three steps**

```js
app.post("/readings", (req, res) => {
  // 1. Only devices that know the key may add data.
  if (req.get("X-API-Key") !== API_KEY) {
    return res.status(401).json({ detail: "Wrong or missing API key" });
  }

  // 2. Check the input before it reaches the database.
  const temperature = req.body ? req.body.temperature : undefined;
  if (typeof temperature !== "number" || !Number.isFinite(temperature)) {
    return res.status(422).json({ detail: "temperature must be a number" });
  }
  if (temperature < -40 || temperature > 125) {
    return res.status(422).json({ detail: "temperature must be between -40 and 125" });
  }

  // 3. Add the time, decide the alarm, save it.
  const time = new Date().toISOString().replace(/\.\d{3}Z$/, "+00:00");
  const alarm = temperature > ALARM_LIMIT_C;
  const id = database.addReading(time, temperature, alarm);
  const saved = { id, time, temperature, alarm };

  pushToDashboards(saved);          // live update (WebSocket)
  if (alarm) callWebhook(saved);    // notify (webhook)

  res.status(201).json(saved);
});
```

**GET /readings**

```js
app.get("/readings", (req, res) => {
  const limit = req.query.limit === undefined ? 50 : Number(req.query.limit);
  if (!Number.isInteger(limit) || limit < 1 || limit > 1000) {
    return res.status(422).json({ detail: "limit must be a whole number from 1 to 1000" });
  }
  res.json(database.getReadings(limit));
});
```

**WebSocket: live updates for the dashboard**

```js
const server = http.createServer(app);
const wss = new WebSocketServer({ server, path: "/ws" });

function pushToDashboards(reading) {
  const message = JSON.stringify(reading);
  for (const client of wss.clients) {
    if (client.readyState === client.OPEN) client.send(message);
  }
}
```

**Webhook (optional):** when `WEBHOOK_URL` is set in `.env`, the server sends a POST with
`"event": "temperature_alarm"` to that address every time a reading is an alarm.

**Start**

```js
server.listen(PORT, "0.0.0.0", ...);   // 0.0.0.0 = reachable from the Pico over Wi-Fi
```

### 3. Database (SQLite)

#### `temp-backend-node/database.js`

Uses the SQLite module **built into Node.js** (`node:sqlite`), so no extra database server
is needed. The data is stored in one file, `readings.db`, with one table:

```sql
CREATE TABLE IF NOT EXISTS readings (
  id          INTEGER PRIMARY KEY AUTOINCREMENT,
  time        TEXT    NOT NULL,   -- ISO time, UTC
  temperature REAL    NOT NULL,   -- degrees Celsius
  alarm       INTEGER NOT NULL    -- 1 = above 30 °C, 0 = normal
)
```

Every query is a **prepared statement** with `?` placeholders:

```js
const insertReading = db.prepare(
  "INSERT INTO readings (time, temperature, alarm) VALUES (?, ?, ?)"
);
const selectReadings = db.prepare(
  "SELECT id, time, temperature, alarm FROM readings ORDER BY id DESC LIMIT ?"
);
```

### 4. Frontend (dashboard)

#### `temp-backend-node/dashboard.html`

One page in plain **HTML, CSS and JavaScript**, served by Express at
`http://localhost:8000`. It shows:

- the **latest reading** with a green **OK** or red **ALERT** label,
- a **chart** of the temperature over time, with a dashed alarm line at 30 °C
  (drawn as SVG, with a tooltip on hover),
- a **table** of the last 10 readings,
- a **Live** indicator for the connection to the backend.

It works in two steps (simplified):

```js
// 1. Load the history with a normal GET request
const response = await fetch("/readings?limit=50");

// 2. Then listen for new readings over a WebSocket
const socket = new WebSocket("ws://" + location.host + "/ws");
socket.onmessage = (event) => {
  readings.push(JSON.parse(event.data));
  render();
};
```

New readings appear immediately, without refreshing the page. If the connection drops,
the page reconnects after 3 seconds.

---

## Security

| Measure | How |
|---|---|
| **SQL injection prevented** | All queries in `database.js` use **parameterized SQL** (`?` placeholders). Values are sent to the database separately from the SQL text, so input can never change the query. |
| **Input validation** | The temperature must be a number from -40 to 125, and `limit` a whole number from 1 to 1000. Anything else is rejected with `422` before it reaches the database. |
| **API key** | Only requests with the right `X-API-Key` header can add data. Others get `401`. |
| **No secrets in GitHub** | The API key is in `.env` and the Wi-Fi password in `secrets.h`. Both are in `.gitignore`. Only the templates `.env.example` and `secrets.example.h` are committed. |

Example: sending `{"temperature": "25); DROP TABLE readings;--"}` returns `422`, and the
table is not touched.

> **Note:** the Pico talks to the backend over plain HTTP on the local network. For use
> on the internet, HTTPS should be added.

---

## Getting started

### Requirements

- Raspberry Pi Pico W (on the Joy-IT Explorer Board)
- VS Code with the **Raspberry Pi Pico** extension (Pico SDK 2.3.1)
- **Node.js 22.13 or newer** (LTS recommended)
- **Postman** (optional, for testing)
- A **2.4 GHz WPA2** Wi-Fi network (the Pico W does not support 5 GHz or WPA3).
  A phone hotspot works well.

### 1. Start the backend

```bash
cd temp-backend-node
npm install
cp .env.example .env        # Windows: copy .env.example .env
# open .env and write a long random text after API_KEY=
npm start
```

On Windows you can double-click **`start.bat`** instead. It installs the packages, creates
`.env` if needed, shows the API key and the computer's IP address, and starts the server.

You should see:

```
Temperature backend running on http://localhost:8000
```

Open **http://localhost:8000** to see the dashboard.

### 2. Allow the Pico through the firewall (Windows)

Run this once in a Command Prompt **as administrator**:

```
netsh advfirewall firewall add rule name="Temperature backend" dir=in action=allow protocol=TCP localport=8000
```

### 3. Build and upload the firmware

1. Copy `pico-w-temp-monitor/include/secrets.example.h` to `secrets.h` and fill in your
   Wi-Fi name and password, the computer's IP address (`ipconfig` → IPv4 Address) and the
   same API key as in `.env`.
2. Open `pico-w-temp-monitor` in VS Code and click **Compile**.
3. Hold **BOOTSEL** on the Pico while plugging it in, then copy
   `build/smarthome.uf2` to the **RPI-RP2** drive.

### 4. Run it

Open the **Serial Monitor** in VS Code, choose the Pico's COM port and type a temperature:

```
Enter temperature (0-99): 35
35 C is ABOVE 30: buzzer and LEDs ON
Backend: sending 35 C...
Backend: answered with status 201
```

The dashboard updates immediately.

---

## Testing with Postman

Import **`temp-backend-node/postman_collection.json`** into Postman. Open the collection's
**Variables** and set `api_key` to the key from `.env`.

| Request | Expected result |
|---|---|
| 1. POST a normal reading (25 C) | `201`, `"alarm": false` |
| 2. POST a hot reading (35 C) | `201`, `"alarm": true` |
| 3. GET all readings | `200`, list of readings |
| 4. Security: POST without API key | `401` |
| 5. Security: POST invalid value (SQL injection attempt) | `422` |

---

## Troubleshooting

| Message in the serial monitor | Cause and fix |
|---|---|
| `Wi-Fi: connection failed (error -2)` | The Pico could not join the network. Use **2.4 GHz** and **WPA2**, and check the name and password in `secrets.h`. |
| `could not reach ... (error -13)` | Wrong `SERVER_IP`, the backend is not running, or the firewall blocks port 8000. |
| `answered with status 401` | The API key in `secrets.h` is not the same as in `.env`. |
| Dashboard does not open | The backend is not running. Start it with `npm start` or `start.bat`. |

---

## Next steps

- Read a real sensor (the DHT11 on the board) instead of typing the temperature
- Host the backend online (for example on Azure) so it works from anywhere
- Use HTTPS between the Pico and the backend
- Send a notification through the webhook when the alarm goes off
- Add a CI/CD pipeline with automatic tests
