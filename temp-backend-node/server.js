// Temperature backend (Node.js + Express).
//
// POST /readings  - the Pico W sends a temperature, the server saves it
// GET  /readings  - returns the saved readings, newest first
// GET  /          - the dashboard page (frontend)
// WS   /ws        - WebSocket: pushes every new reading to open dashboards
//
// Run:  npm install   (first time only)
//       node server.js
const path = require("node:path");
const fs = require("node:fs");
const http = require("node:http");

// Read settings (API_KEY, DATABASE_PATH, WEBHOOK_URL) from the .env file.
// The .env file is in .gitignore, so the key is never pushed to GitHub.
const envFile = path.join(__dirname, ".env");
if (fs.existsSync(envFile)) {
  process.loadEnvFile(envFile);
}

const express = require("express");
const { WebSocketServer } = require("ws");
const database = require("./database");

const API_KEY = process.env.API_KEY;
if (!API_KEY) {
  console.error("API_KEY is not set. Copy .env.example to .env and choose a key.");
  process.exit(1);
}

const PORT = 8000;
const ALARM_LIMIT_C = 30;
const WEBHOOK_URL = process.env.WEBHOOK_URL || ""; // optional: called when the alarm goes off

const app = express();
app.use(express.json()); // read JSON request bodies

// ---------------------------------------------------------------------------
// POST /readings  - save one reading
// Body:   {"temperature": 31.2}
// Header: X-API-Key: <key from .env>
// ---------------------------------------------------------------------------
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
  if (alarm) callWebhook(saved);    // notify (webhook), runs in the background

  res.status(201).json(saved);
});

// ---------------------------------------------------------------------------
// GET /readings?limit=50  - the newest readings, newest first
// ---------------------------------------------------------------------------
app.get("/readings", (req, res) => {
  const limit = req.query.limit === undefined ? 50 : Number(req.query.limit);
  if (!Number.isInteger(limit) || limit < 1 || limit > 1000) {
    return res.status(422).json({ detail: "limit must be a whole number from 1 to 1000" });
  }
  res.json(database.getReadings(limit));
});

// ---------------------------------------------------------------------------
// GET /  - the dashboard (frontend)
// ---------------------------------------------------------------------------
app.get("/", (req, res) => {
  res.sendFile(path.join(__dirname, "dashboard.html"));
});

// Bad JSON in a request body -> clear error instead of a crash page.
app.use((err, req, res, next) => {
  if (err.type === "entity.parse.failed") {
    return res.status(400).json({ detail: "Request body is not valid JSON" });
  }
  console.error(err);
  res.status(500).json({ detail: "Server error" });
});

// ---------------------------------------------------------------------------
// WebSocket /ws  - open dashboards receive each new reading immediately
// ---------------------------------------------------------------------------
const server = http.createServer(app);
const wss = new WebSocketServer({ server, path: "/ws" });

function pushToDashboards(reading) {
  const message = JSON.stringify(reading);
  for (const client of wss.clients) {
    if (client.readyState === client.OPEN) client.send(message);
  }
}

// ---------------------------------------------------------------------------
// Webhook  - tell another service that the alarm went off (if WEBHOOK_URL is set)
// ---------------------------------------------------------------------------
function callWebhook(reading) {
  if (!WEBHOOK_URL) return;
  fetch(WEBHOOK_URL, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ event: "temperature_alarm", ...reading }),
  }).catch((error) => console.error("Webhook failed:", error.message));
}

// Log every request in the terminal, so you can see what arrives.
server.on("request", (req, res) => {
  res.on("finish", () => {
    console.log(`${req.socket.remoteAddress} - "${req.method} ${req.url}" ${res.statusCode}`);
  });
});

server.listen(PORT, "0.0.0.0", () => {
  console.log(`Temperature backend running on http://localhost:${PORT}`);
});
