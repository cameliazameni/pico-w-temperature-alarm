// Database access for the temperature backend (SQLite, built into Node.js).
//
// Every query uses "?" placeholders (parameterized SQL). The values are sent
// to the database separately from the SQL text, so input can never change the
// query itself. This is what prevents SQL injection.
const { DatabaseSync } = require("node:sqlite");

const db = new DatabaseSync(process.env.DATABASE_PATH || "readings.db");

// Create the readings table the first time the server starts.
db.exec(`
  CREATE TABLE IF NOT EXISTS readings (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    time        TEXT    NOT NULL,
    temperature REAL    NOT NULL,
    alarm       INTEGER NOT NULL
  )
`);

// Prepared statements: the SQL is fixed, only the "?" values change.
const insertReading = db.prepare(
  "INSERT INTO readings (time, temperature, alarm) VALUES (?, ?, ?)"
);
const selectReadings = db.prepare(
  "SELECT id, time, temperature, alarm FROM readings ORDER BY id DESC LIMIT ?"
);

// Save one reading and return its id.
function addReading(time, temperature, alarm) {
  const result = insertReading.run(time, temperature, alarm ? 1 : 0);
  return Number(result.lastInsertRowid);
}

// Return the newest readings, newest first.
function getReadings(limit) {
  return selectReadings.all(limit).map((row) => ({
    id: row.id,
    time: row.time,
    temperature: row.temperature,
    alarm: row.alarm === 1,
  }));
}

module.exports = { addReading, getReadings };
