
import {
  initializeApp
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-app.js";

import {
  getDatabase,
  ref,
  onValue,
  set
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-database.js";

import {
  getAuth,
  signInAnonymously,
  onAuthStateChanged
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-auth.js";

// =====================================================
// FIREBASE CONFIGURATION
// =====================================================

const firebaseConfig = {
  apiKey: "AIzaSyCxIAtN-u44ftpWa_K4U6eKr-aUnRdfy6E",
  authDomain: "kimberly-dd5cb.firebaseapp.com",
  databaseURL: "https://kimberly-dd5cb-default-rtdb.europe-west1.firebasedatabase.app",
  projectId: "kimberly-dd5cb",
  storageBucket: "kimberly-dd5cb.firebasestorage.app",
  messagingSenderId: "564438981800",
  appId: "1:564438981800:web:da3a85cb4b1f405173b69d"
};

// =====================================================
// INITIALIZE FIREBASE
// =====================================================

const app = initializeApp(firebaseConfig);
const database = getDatabase(app);
const auth = getAuth(app);

// Firebase references
const sensorRef = ref(database, "ESP32_Data");
const led1StatusRef = ref(database, "LED_Status/LED1");
const led2StatusRef = ref(database, "LED_Status/LED2");

// =====================================================
// VARIABLES
// =====================================================

let allReadings = [];
let sensorChart = null;

let relayStates = {
  1: false,
  2: false
};

let authReady = false;

// =====================================================
// DOM ELEMENTS
// =====================================================

const temperatureElement =
  document.getElementById("temperature");

const humidityElement =
  document.getElementById("humidity");

const connectionStatus =
  document.getElementById("connectionStatus");

const historyTable =
  document.getElementById("historyTable");

const graphDate =
  document.getElementById("graphDate");

const historyDate =
  document.getElementById("historyDate");

// =====================================================
// FIREBASE AUTHENTICATION
// =====================================================

onAuthStateChanged(auth, (user) => {

  if (user) {

    authReady = true;

    console.log("[Firebase] Anonymous authentication successful.");

    connectionStatus.textContent =
      "Connected to Firebase";

    connectionStatus.style.color = "#15803d";

    initializeMonitoring();

  } else {

    authReady = false;

    signInAnonymously(auth).catch((error) => {

      console.error("[Firebase Auth Error]", error);

      connectionStatus.textContent =
        "Firebase authentication failed";

      connectionStatus.style.color = "#dc2626";

    });

  }

});

// =====================================================
// INITIALIZE MONITORING
// =====================================================

let monitoringInitialized = false;

function initializeMonitoring() {

  if (monitoringInitialized) return;

  monitoringInitialized = true;

  // SENSOR DATA LISTENER
  onValue(
    sensorRef,
    (snapshot) => {

      const data = snapshot.val();

      allReadings = flattenReadings(data);

      connectionStatus.textContent =
        "Connected to Firebase";

      connectionStatus.style.color = "#15803d";

      if (allReadings.length > 0) {

        const latest =
          allReadings[allReadings.length - 1];

        temperatureElement.textContent =
          latest.temperature.toFixed(1);

        humidityElement.textContent =
          latest.humidity.toFixed(1);

        const today = latest.date;

        if (!graphDate.value) {
          graphDate.value = today;
        }

        if (!historyDate.value) {
          historyDate.value = today;
        }

        renderGraph();
        renderHistory();

      } else {

        temperatureElement.textContent = "--";
        humidityElement.textContent = "--";

        historyTable.innerHTML =
          '<tr><td colspan="3">No sensor records found.</td></tr>';

      }

    },
    (error) => {

      console.error("[Sensor Firebase Error]", error);

      connectionStatus.textContent =
        "Firebase connection error";

      connectionStatus.style.color = "#dc2626";

    }
  );

  // LED 1 REALTIME STATUS
  onValue(
    led1StatusRef,
    (snapshot) => {

      const state = snapshot.val() === true;

      updateRelayDisplay(1, state);

    },
    (error) => {

      console.error("[LED 1 Status Error]", error);

    }
  );

  // LED 2 REALTIME STATUS
  onValue(
    led2StatusRef,
    (snapshot) => {

      const state = snapshot.val() === true;

      updateRelayDisplay(2, state);

    },
    (error) => {

      console.error("[LED 2 Status Error]", error);

    }
  );

}

// =====================================================
// FORMAT FIREBASE SENSOR DATA
// =====================================================

function flattenReadings(data) {

  const readings = [];

  if (!data) return readings;

  Object.entries(data).forEach(([date, times]) => {

    if (!times || typeof times !== "object") return;

    Object.entries(times).forEach(([time, value]) => {

      if (
        value &&
        typeof value.temperature === "number" &&
        typeof value.humidity === "number"
      ) {

        readings.push({
          date,
          time,
          temperature: value.temperature,
          humidity: value.humidity
        });

      }

    });

  });

  readings.sort((a, b) => {

    return (
      (a.date + " " + a.time).localeCompare(
        b.date + " " + b.time
      )
    );

  });

  return readings;

}

// =====================================================
// TEMPERATURE AND HUMIDITY GRAPH
// =====================================================

function renderGraph() {

  const selectedDate = graphDate.value;

  const records = allReadings.filter(
    item => item.date === selectedDate
  );

  const labels = records.map(item => item.time);

  const temperatures = records.map(
    item => item.temperature
  );

  const humidities = records.map(
    item => item.humidity
  );

  const ctx = document
    .getElementById("sensorChart")
    .getContext("2d");

  if (sensorChart) {
    sensorChart.destroy();
  }

  sensorChart = new Chart(ctx, {

    type: "line",

    data: {

      labels,

      datasets: [

        {
          label: "Temperature (°C)",
          data: temperatures,
          borderColor: "#e11d48",
          backgroundColor: "rgba(225,29,72,0.1)",
          tension: 0.3
        },

        {
          label: "Humidity (%)",
          data: humidities,
          borderColor: "#9333ea",
          backgroundColor: "rgba(147,51,234,0.1)",
          tension: 0.3
        }

      ]

    },

    options: {

      responsive: true,

      maintainAspectRatio: true,

      interaction: {
        intersect: false,
        mode: "index"
      },

      scales: {
        y: {
          beginAtZero: true
        }
      }

    }

  });

}

// =====================================================
// SENSOR HISTORY
// =====================================================

function renderHistory() {

  const selectedDate = historyDate.value;

  const records = allReadings.filter(
    item => item.date === selectedDate
  );

  if (records.length === 0) {

    historyTable.innerHTML =
      '<tr><td colspan="3">No records for this date.</td></tr>';

    return;

  }

  historyTable.innerHTML = records
    .slice()
    .reverse()
    .map(item => `

      <tr>
        <td>${item.time}</td>
        <td>${item.temperature.toFixed(1)}</td>
        <td>${item.humidity.toFixed(1)}</td>
      </tr>

    `)
    .join("");

}

// =====================================================
// DATE FILTERS
// =====================================================

graphDate.addEventListener("change", renderGraph);

historyDate.addEventListener("change", renderHistory);

// =====================================================
// UPDATE LED DISPLAY
// =====================================================

function updateRelayDisplay(relay, isOn) {

  relayStates[relay] = isOn;

  const status = document.getElementById(
    relay === 1 ? "led1Status" : "led2Status"
  );

  const button = document.getElementById(
    relay === 1 ? "led1Button" : "led2Button"
  );

  if (!status || !button) return;

  status.textContent = isOn ? "ON" : "OFF";

  status.className =
    "led-status " + (isOn ? "on" : "off");

  button.textContent =
    isOn ? "Turn OFF" : "Turn ON";

}

// =====================================================
// FIREBASE LED CONTROL
// =====================================================

async function toggleRelay(relay) {

  if (!authReady) {

    document.getElementById("relayMessage").textContent =
      "Connecting to Firebase. Please wait.";

    return;

  }

  if (relay !== 1 && relay !== 2) return;

  const button = document.getElementById(
    relay === 1 ? "led1Button" : "led2Button"
  );

  const message = document.getElementById("relayMessage");

  button.disabled = true;

  try {

    // Get current status from Firebase
    const currentState = relayStates[relay];

    // Determine next state
    const nextState = !currentState;

    // Send command to Firebase
    const controlRef = ref(
      database,
      `LED_Control/LED${relay}`
    );

    await set(controlRef, nextState);

    message.textContent =
      `LED ${relay} command sent: ${nextState ? "ON" : "OFF"}.`;

    console.log(
      `[Firebase] LED ${relay}: ${nextState ? "ON" : "OFF"}`
    );

    // The actual status display will update
    // when ESP32 writes to LED_Status.

  } catch (error) {

    console.error("[LED CONTROL ERROR]", error);

    message.textContent =
      "Unable to send LED command. Check Firebase connection.";

  } finally {

    button.disabled = false;

  }

}

// =====================================================
// MAKE FUNCTION AVAILABLE TO HTML
// =====================================================

window.toggleRelay = toggleRelay;

console.log("[SYSTEM] Kimberly Monitoring System Loaded.");
