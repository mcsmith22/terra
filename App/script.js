// script.js — uses browser geolocation, vibe-aware prompt, expanded durations

let selectedCoordinates = ""; // "lat,lon" once geolocation succeeds

function setStatus(id, msg, visible = true) {
  const el = document.getElementById(id);
  if (!el) return;
  el.textContent = msg || "";
  el.style.visibility = visible ? "visible" : "hidden";
  el.style.opacity = visible ? "1" : "0";
  if (id === "routeMessage") {
    el.style.display = visible ? "block" : "none";
  }
}

function setInlineStatus(msg) {
  const el = document.getElementById("locStatus");
  if (!el) return;
  el.textContent = msg;
}

// Map minutes → # of stops (tweak as you like; more time ⇒ more stops)
function stopsForDuration(minutes) {
  const m = Number(minutes);
  if (m <= 5) return 5;
  if (m <= 10) return 6;
  if (m <= 15) return 7;
  if (m <= 30) return 8;
  if (m <= 45) return 9;
  if (m <= 60) return 10;
  if (m <= 75) return 11;
  if (m <= 90) return 12;
  // 120 minutes (or anything above)
  return 14;
}

// Get location on load
window.addEventListener("DOMContentLoaded", () => {
  setInlineStatus("Detecting your location…");

  if (!("geolocation" in navigator)) {
    setInlineStatus("Geolocation not supported by your browser. Please enable it or try a different browser.");
    return;
  }

  navigator.geolocation.getCurrentPosition(
    (pos) => {
      const lat = pos.coords.latitude;
      const lon = pos.coords.longitude;
      selectedCoordinates = `${lat},${lon}`;
      setInlineStatus(`Using your current location: ${lat.toFixed(5)}, ${lon.toFixed(5)}`);
    },
    (err) => {
      console.warn("Geolocation failed:", err);
      setInlineStatus("Couldn't get your location. Check site permissions (Location) and reload.");
    },
    { enableHighAccuracy: true, timeout: 10000, maximumAge: 0 }
  );
});

document.addEventListener("DOMContentLoaded", function () {
  const form = document.getElementById("address-form");
  const warningMessageDiv = document.getElementById("warningMessage");
  const routeMsg = document.getElementById("routeMessage");
  const btn = document.querySelector(".btn");
  const timeSelection = document.getElementById("time-selection");
  const vibeInput = document.getElementById("vibe-input");

  form.addEventListener("submit", async function (event) {
    event.preventDefault();

    const time = timeSelection?.value;
    const vibe = (vibeInput?.value || "").trim();

    // Validation
    if (!time || time === "default") {
      setStatus("warningMessage", "Please choose a duration.");
      return;
    }
    if (!selectedCoordinates) {
      setStatus("warningMessage", "Still waiting on your location… allow Location or reload the page.");
      return;
    }
    setStatus("warningMessage", "", false);

    // Hide UI while generating
    if (timeSelection) timeSelection.disabled = true;
    if (vibeInput) vibeInput.disabled = true;
    if (btn) btn.disabled = true;
    setStatus("routeMessage", "GENERATING ROUTE...", true);

    // # of stops from duration
    const stops = stopsForDuration(time);

    // Build a vibe-aware prompt
    // The vibe hint is optional—only added if user typed something.
    const vibeLine = vibe
      ? `\nPrioritize the following vibe: "${vibe}". Prefer paths/POIs consistent with this vibe where possible.`
      : "";

    const prompt =
      `Generate a ${time} minute walking trail starting from ${selectedCoordinates} including ${stops} stops that ends again at the starting point.` +
      `${vibeLine}\n` +
      `Format the route by listing only the GPS coordinates, no additional text. ` +
      `Include the GPS coordinate of the start point at the beginning and end of the list. ` +
      `Label them "start point: ", "checkpoint 1: ", "checkpoint 2 ", etc., followed by "end point: ".`;

    try {
      const response = await fetch("http://localhost:3000/generate-trail", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ prompt }),
      });

      if (!response.ok) {
        const errText = await response.text().catch(() => "");
        throw new Error(`Network response was not ok (${response.status}) ${errText}`);
      }

      const data = await response.json();
      const formattedResponse =
        data?.choices?.[0]?.message?.content ??
        data?.message?.content ??
        "";

      if (!formattedResponse) {
        throw new Error("Empty response from model.");
      }

      // Parse labeled coordinates
      const parsed = parseCoordinatesFromResponse(formattedResponse);
      if (!parsed) throw new Error("Failed to parse coordinates from the AI response.");

      let { startLat, startLon, stopLats, stopLons } = parsed;

      // Ensure loop by appending start to end (if not already closed)
      const lastLat = stopLats[stopLats.length - 1];
      const lastLon = stopLons[stopLons.length - 1];
      const isClosed =
        typeof lastLat === "number" &&
        typeof lastLon === "number" &&
        Math.abs(lastLat - startLat) < 1e-6 &&
        Math.abs(lastLon - startLon) < 1e-6;

      if (!isClosed) {
        stopLats.push(startLat);
        stopLons.push(startLon);
      }

      // Build config.h content
      const formatArray = (arr) => arr.join(", ");
      const configContent = [
        "// config.h",
        "#ifndef CONFIG_H",
        "#define CONFIG_H",
        "",
        `const double startLat = ${startLat};`,
        `const double startLon = ${startLon};`,
        "",
        `const double stopLats[] = { ${formatArray(stopLats)} };`,
        `const double stopLons[] = { ${formatArray(stopLons)} };`,
        "",
        `const int numberOfStops = ${stopLats.length};`,
        "",
        "#endif",
      ].join("\n");

      // Create downloadable file
      const blob = new Blob([configContent], { type: "text/plain" });
      const fileUrl = URL.createObjectURL(blob);

      // Create or update the download button
      let downloadBtn = document.getElementById("download-btn");
      if (!downloadBtn) {
        downloadBtn = document.createElement("a");
        downloadBtn.id = "download-btn";
        downloadBtn.textContent = "DOWNLOAD TRAIL FILE";
        downloadBtn.className = "btn";
        (document.getElementById("content") || document.body).appendChild(downloadBtn);
      }
      downloadBtn.setAttribute("href", fileUrl);
      downloadBtn.setAttribute("download", "config.h");

      // Show download
      setStatus("routeMessage", "", false);
      downloadBtn.style.display = "flex";
    } catch (error) {
      console.error("Error:", error);
      setStatus("routeMessage", "", false);
      setStatus("warningMessage", `Error generating route: ${error.message || error}`, true);
    } finally {
      // Re-enable inputs
      if (timeSelection) timeSelection.disabled = false;
      if (vibeInput) vibeInput.disabled = false;
      if (btn) btn.disabled = false;
    }
  });
});

// --- Parsing helper (labels: start point / checkpoint N / end point) ---
function parseCoordinatesFromResponse(formattedResponse) {
  const regex = /(?:start point|checkpoint \d+|end point):\s*([+-]?\d+\.\d+),\s*([+-]?\d+\.\d+)/gi;

  let match;
  const startEnd = [];
  const stopLats = [];
  const stopLons = [];

  const textLower = String(formattedResponse || "").toLowerCase();

  while ((match = regex.exec(textLower)) !== null) {
    const lat = parseFloat(match[1]);
    const lon = parseFloat(match[2]);
    const label = match[0];
    if (label.includes("start point") || label.includes("end point")) {
      startEnd.push({ lat, lon });
    } else {
      stopLats.push(lat);
      stopLons.push(lon);
    }
  }

  if (startEnd.length === 0) {
    console.error("No start or end point found in response.");
    return null;
  }

  const { lat: startLat, lon: startLon } = startEnd[0];
  return { startLat, startLon, stopLats, stopLons };
}
