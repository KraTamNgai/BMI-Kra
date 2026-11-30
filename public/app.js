const weightInput = document.getElementById("weight");
const weightRange = document.getElementById("weight-range");
const heightInput = document.getElementById("height");
const heightRange = document.getElementById("height-range");
const form = document.getElementById("bmi-form");
const errorBox = document.getElementById("error-box");

const bmiValueEl = document.getElementById("bmi-value");
const bmiBadgeEl = document.getElementById("bmi-badge");
const bmiRiskEl = document.getElementById("bmi-risk");
const gaugePointerEl = document.getElementById("gauge-pointer");
const gaugeLabelsEl = document.getElementById("gauge-labels");
const idealRangeEl = document.getElementById("ideal-range");
const weightDiffEl = document.getElementById("weight-diff");
const adviceTextEl = document.getElementById("advice-text");
const referenceBodyEl = document.getElementById("reference-body");
const tableTitleEl = document.getElementById("table-title");
const historyListEl = document.getElementById("history-list");
const clearHistoryBtn = document.getElementById("clear-history");
const stdButtons = document.querySelectorAll(".std-btn");
const engineLabelEl = document.getElementById("engine-label");

let currentStandard = "asia";
const HISTORY_KEY = "cpp_bmi_history_v1";
let backendMode = null; // "http" | "wasm"
let wasmModulePromise = null;

const REFERENCES = {
  asia: {
    title: "ตารางเกณฑ์ BMI (มาตรฐานเอเชีย / กรมอนามัย)",
    labels: ["<18.5", "18.5", "23.0", "25.0", "30.0+"],
    rows: [
      { key: "underweight", range: "น้อยกว่า 18.5", label: "น้ำหนักน้อย / ผอม", risk: "มากกว่าคนปกติ (ขาดสารอาหาร)" },
      { key: "normal", range: "18.5 – 22.9", label: "ปกติ (สุขภาพดี)", risk: "เท่าคนปกติ" },
      { key: "overweight", range: "23.0 – 24.9", label: "ท้วม / น้ำหนักเกิน", risk: "อันตรายระดับ 1" },
      { key: "obese1", range: "25.0 – 29.9", label: "อ้วนระดับ 1", risk: "อันตรายระดับ 2" },
      { key: "obese2", range: "30.0 ขึ้นไป", label: "อ้วนระดับ 2", risk: "อันตรายระดับ 3" }
    ]
  },
  who: {
    title: "ตารางเกณฑ์ BMI (มาตรฐานสากล WHO)",
    labels: ["<18.5", "18.5", "25.0", "30.0", "35.0+"],
    rows: [
      { key: "underweight", range: "น้อยกว่า 18.5", label: "น้ำหนักน้อย / ผอม", risk: "ต่ำ (แต่เสี่ยงขาดสารอาหาร)" },
      { key: "normal", range: "18.5 – 24.9", label: "ปกติ (สุขภาพดี)", risk: "ปกติ" },
      { key: "overweight", range: "25.0 – 29.9", label: "น้ำหนักเกิน", risk: "เพิ่มขึ้น" },
      { key: "obese1", range: "30.0 – 34.9", label: "อ้วนระดับ 1", risk: "สูง" },
      { key: "obese2", range: "35.0 ขึ้นไป", label: "อ้วนระดับ 2 ขึ้นไป", risk: "สูงมาก" }
    ]
  }
};

function syncPair(numInput, rangeInput) {
  numInput.addEventListener("input", () => {
    const val = parseFloat(numInput.value);
    if (!Number.isNaN(val)) {
      rangeInput.value = Math.min(Math.max(val, parseFloat(rangeInput.min)), parseFloat(rangeInput.max));
    }
  });
  rangeInput.addEventListener("input", () => {
    numInput.value = rangeInput.value;
  });
}

syncPair(weightInput, weightRange);
syncPair(heightInput, heightRange);

stdButtons.forEach((btn) => {
  btn.addEventListener("click", () => {
    stdButtons.forEach((b) => b.classList.remove("active"));
    btn.classList.add("active");
    currentStandard = btn.dataset.std;
    renderReferenceTable(null);
    calculateBMI(false);
  });
});

function renderReferenceTable(activeLevelKey) {
  const ref = REFERENCES[currentStandard];
  tableTitleEl.textContent = ref.title;
  gaugeLabelsEl.innerHTML = ref.labels.map((l) => `<span>${l}</span>`).join("");

  referenceBodyEl.innerHTML = ref.rows
    .map(
      (r) => `
      <tr class="${r.key === activeLevelKey ? "active-row" : ""}">
        <td>${r.range}</td>
        <td>${r.label}</td>
        <td>${r.risk}</td>
      </tr>
    `
    )
    .join("");
}

function computePointerPercent(bmi) {
  const thresholds =
    currentStandard === "asia"
      ? [14, 18.5, 23.0, 25.0, 30.0, 35.0]
      : [14, 18.5, 25.0, 30.0, 35.0, 40.0];
  // Matches the flex ratios of .seg-under, .seg-normal, .seg-over, .seg-obese1, .seg-obese2
  const segStarts = [0, 19.44, 44.44, 59.72, 80.56, 100];

  if (bmi <= thresholds[0]) return 0;
  if (bmi >= thresholds[thresholds.length - 1]) return 100;

  for (let i = 0; i < thresholds.length - 1; i++) {
    const low = thresholds[i];
    const high = thresholds[i + 1];
    if (bmi <= high) {
      const ratio = (bmi - low) / (high - low);
      return segStarts[i] + ratio * (segStarts[i + 1] - segStarts[i]);
    }
  }
  return 100;
}

function showError(msg) {
  errorBox.textContent = msg;
  errorBox.classList.remove("hidden");
}

function clearError() {
  errorBox.textContent = "";
  errorBox.classList.add("hidden");
}

function loadHistory() {
  try {
    return JSON.parse(localStorage.getItem(HISTORY_KEY) || "[]");
  } catch {
    return [];
  }
}

function saveHistoryItem(data) {
  const items = loadHistory();
  items.unshift({
    weightKg: data.weightKg,
    heightCm: data.heightCm,
    bmi: data.bmi,
    categoryTh: data.categoryTh,
    color: data.color,
    standard: data.standard,
    time: new Date().toLocaleTimeString("th-TH", { hour: "2-digit", minute: "2-digit" })
  });
  localStorage.setItem(HISTORY_KEY, JSON.stringify(items.slice(0, 6)));
  renderHistory();
}

function renderHistory() {
  const items = loadHistory();
  if (!items.length) {
    historyListEl.innerHTML = `<li class="history-empty">ยังไม่มีประวัติการคำนวณ</li>`;
    return;
  }
  historyListEl.innerHTML = items
    .map(
      (item, idx) => `
      <li class="history-item" data-idx="${idx}">
        <span>${item.weightKg} กก. / ${item.heightCm} ซม. (${item.time})</span>
        <strong style="color:${item.color}">BMI ${item.bmi.toFixed(2)} • ${item.categoryTh}</strong>
      </li>
    `
    )
    .join("");

  document.querySelectorAll(".history-item").forEach((el) => {
    el.addEventListener("click", () => {
      const item = items[Number(el.dataset.idx)];
      if (!item) return;
      weightInput.value = item.weightKg;
      weightRange.value = item.weightKg;
      heightInput.value = item.heightCm;
      heightRange.value = item.heightCm;
      currentStandard = item.standard || "asia";
      stdButtons.forEach((b) => b.classList.toggle("active", b.dataset.std === currentStandard));
      calculateBMI(false);
    });
  });
}

clearHistoryBtn.addEventListener("click", () => {
  localStorage.removeItem(HISTORY_KEY);
  renderHistory();
});

function loadWasmModule() {
  if (!wasmModulePromise) {
    wasmModulePromise = new Promise((resolve, reject) => {
      if (typeof window.createBmiModule === "function") {
        window.createBmiModule().then(resolve).catch(reject);
        return;
      }
      const script = document.createElement("script");
      script.src = "./bmi_core.js";
      script.async = true;
      script.onload = () => {
        if (typeof window.createBmiModule === "function") {
          window.createBmiModule().then(resolve).catch(reject);
        } else {
          reject(new Error("createBmiModule not found"));
        }
      };
      script.onerror = () => reject(new Error("Failed to load bmi_core.js"));
      document.head.appendChild(script);
    });
  }
  return wasmModulePromise;
}

async function evaluateViaWasm(weight, height, standard) {
  const mod = await loadWasmModule();
  const jsonStr = mod.ccall(
    "calculate_bmi_json",
    "string",
    ["number", "number", "string"],
    [Number.isFinite(weight) ? weight : -1, Number.isFinite(height) ? height : -1, standard]
  );
  return JSON.parse(jsonStr);
}

async function requestBmiCalculation(weight, height, standard) {
  if (backendMode === "wasm" || window.location.hostname.endsWith(".github.io")) {
    backendMode = "wasm";
    if (engineLabelEl) engineLabelEl.textContent = "ขับเคลื่อนด้วย C++17 WebAssembly (GitHub Pages)";
    return evaluateViaWasm(weight, height, standard);
  }

  try {
    const res = await fetch("./api/bmi", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ weight, height, standard })
    });
    const ctype = res.headers.get("content-type") || "";
    if (ctype.includes("application/json")) {
      backendMode = "http";
      if (engineLabelEl) engineLabelEl.textContent = "ขับเคลื่อนด้วย C++17 HTTP Server";
      return await res.json();
    }
  } catch {
    // Static host (e.g. GitHub Pages) or file:// without /api/bmi -> fall through to C++ WebAssembly
  }

  backendMode = "wasm";
  if (engineLabelEl) engineLabelEl.textContent = "ขับเคลื่อนด้วย C++17 WebAssembly (GitHub Pages)";
  return evaluateViaWasm(weight, height, standard);
}

async function calculateBMI(saveToHistory = true) {
  clearError();
  const weight = parseFloat(weightInput.value);
  const height = parseFloat(heightInput.value);

  try {
    const data = await requestBmiCalculation(weight, height, currentStandard);

    if (!data.ok) {
      showError(data.error || "เกิดข้อผิดพลาดในการคำนวณ");
      return;
    }

    bmiValueEl.textContent = data.bmi.toFixed(2);
    bmiValueEl.style.color = data.color;
    bmiBadgeEl.textContent = data.categoryTh;
    bmiBadgeEl.style.background = `${data.color}26`;
    bmiBadgeEl.style.color = data.color;
    bmiRiskEl.textContent = data.riskTh;

    gaugePointerEl.style.left = `${computePointerPercent(data.bmi)}%`;
    idealRangeEl.textContent = `${data.idealMinKg.toFixed(1)} – ${data.idealMaxKg.toFixed(1)} กก.`;

    if (data.weightDiffKg === 0) {
      weightDiffEl.textContent = "อยู่ในเกณฑ์พอดีแล้ว";
      weightDiffEl.style.color = "#22c55e";
    } else if (data.weightDiffKg > 0) {
      weightDiffEl.textContent = `ควรเพิ่มอีก ${data.weightDiffKg.toFixed(1)} กก.`;
      weightDiffEl.style.color = "#38bdf8";
    } else {
      weightDiffEl.textContent = `ควรลดลง ${Math.abs(data.weightDiffKg).toFixed(1)} กก.`;
      weightDiffEl.style.color = "#f97316";
    }

    adviceTextEl.textContent = data.adviceTh;
    renderReferenceTable(data.levelKey);

    if (saveToHistory) {
      saveHistoryItem(data);
    }
  } catch (err) {
    showError("ไม่สามารถเรียกใช้โมดูลคำนวณ C++ ได้ (กรุณารันผ่านเซิร์ฟเวอร์ C++ หรือ GitHub Pages)");
  }
}

form.addEventListener("submit", (e) => {
  e.preventDefault();
  calculateBMI(true);
});

// Initial setup
renderReferenceTable(null);
renderHistory();
calculateBMI(false);
