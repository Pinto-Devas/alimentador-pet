const API_MODE =
  window.location.protocol === "file:" ||
  window.location.hostname === "localhost" ||
  window.location.hostname === "127.0.0.1"
    ? "mock"
    : "esp32";
// Futuramente, quando o ESP32 estiver servindo os endpoints reais:
// const API_MODE = "esp32";

const STORAGE_KEY = "alimentador_pet_schedules_v1";
const EVENT_STORAGE_KEY = "alimentador_pet_events_v1";
const MIN_FEED_DURATION_SEC = 1;
const MAX_FEED_DURATION_SEC = 60;
const DEFAULT_SCHEDULE_DURATION_SEC = 30;
const MANUAL_FEED_UI_DURATION_MS = 30000;
const SHOW_TECHNICAL_PANELS = false;

const state = {
  schedules: [],
  systemState: "Carregando...",
  isFeeding: false,
  powerMode: "Rede elétrica",
  rtcValid: true,
  currentTime: "--:--:--",
  currentDate: "---- -- --",
  nextFeed: "--:--",
  eventLog: []
};

const elements = {
  currentTime: document.getElementById("currentTime"),
  currentDate: document.getElementById("currentDate"),
  nextFeed: document.getElementById("nextFeed"),
  systemState: document.getElementById("systemState"),
  scheduleCount: document.getElementById("scheduleCount"),
  powerMode: document.getElementById("powerMode"),
  rtcStatus: document.getElementById("rtcStatus"),

  scheduleForm: document.getElementById("scheduleForm"),
  timeInput: document.getElementById("timeInput"),
  durationInput: document.getElementById("durationInput"),
  scheduleList: document.getElementById("scheduleList"),
  emptyState: document.getElementById("emptyState"),

  saveButton: document.getElementById("saveButton"),
  feedNowButton: document.getElementById("feedNowButton"),
  clearButton: document.getElementById("clearButton"),
  messageBox: document.getElementById("messageBox"),

  payloadPreview: document.getElementById("payloadPreview"),
  copyPayloadButton: document.getElementById("copyPayloadButton"),

  simulateBatteryButton: document.getElementById("simulateBatteryButton"),
  simulatePowerReturnButton: document.getElementById("simulatePowerReturnButton"),
  simulateRtcErrorButton: document.getElementById("simulateRtcErrorButton"),
  simulateAutoFeedButton: document.getElementById("simulateAutoFeedButton"),
  restoreSystemButton: document.getElementById("restoreSystemButton"),
  clearEventsButton: document.getElementById("clearEventsButton"),
  eventLog: document.getElementById("eventLog"),

  integrationPanel: document.getElementById("integrationPanel"),
  demoPanel: document.getElementById("demoPanel"),
  footerInfo: document.getElementById("footerInfo"),
  connectionBadge: document.getElementById("connectionBadge")
};

function applyInterfaceMode() {
  if (!SHOW_TECHNICAL_PANELS) {
    elements.integrationPanel?.classList.add("hidden");
    elements.demoPanel?.classList.add("hidden");
    elements.footerInfo?.classList.add("hidden");
    elements.connectionBadge?.classList.add("hidden");
    return;
  }

  elements.integrationPanel?.classList.remove("hidden");
  elements.demoPanel?.classList.remove("hidden");
  elements.footerInfo?.classList.remove("hidden");
  elements.connectionBadge?.classList.remove("hidden");
}

const api = API_MODE === "mock" ? createMockApi() : createEsp32Api();

async function startApp() {
  bindEvents();
  applyInterfaceMode();

  try {
    await loadInitialData();
    loadEventsFromLocalStorage();

    render();
    updateClock();

    setInterval(updateClock, 1000);
    setInterval(refreshStatus, 1000);

    if (API_MODE === "mock") {
      showMessage("Interface iniciada em modo de API simulada.", "info");
    }
  } catch (error) {
    console.error(error);
    showMessage("Erro ao iniciar a interface.", "error");
  }
}

function bindEvents() {
  elements.scheduleForm.addEventListener("submit", handleAddSchedule);
  elements.saveButton.addEventListener("click", handleSaveSchedule);
  elements.feedNowButton.addEventListener("click", handleFeedNow);
  elements.clearButton.addEventListener("click", handleClearSchedules);
  elements.copyPayloadButton.addEventListener("click", handleCopyPayload);

  elements.simulateBatteryButton.addEventListener("click", handleSimulateBattery);
  elements.simulatePowerReturnButton.addEventListener("click", handleSimulatePowerReturn);
  elements.simulateRtcErrorButton.addEventListener("click", handleSimulateRtcError);
  elements.simulateAutoFeedButton.addEventListener("click", handleSimulateAutoFeed);
  elements.restoreSystemButton.addEventListener("click", handleRestoreSystem);
  elements.clearEventsButton.addEventListener("click", handleClearEvents);
}

function applyStatusResponse(response) {
  if (!response || !response.ok) {
    return;
  }

  if (!state.isFeeding && response.state) {
    state.systemState = response.state;
  }

  if (response.powerMode) {
    state.powerMode = response.powerMode;
  }

  if (typeof response.rtcValid === "boolean") {
    state.rtcValid = response.rtcValid;
  }

  if (response.currentTime) {
    state.currentTime = response.currentTime;
  }

  if (response.currentDate) {
    state.currentDate = response.currentDate;
  }

  if (response.nextFeed) {
    state.nextFeed = response.nextFeed;
  }
}

async function loadInitialData() {
  const schedulesResponse = await api.getSchedules();

  if (!schedulesResponse.ok) {
    throw new Error(schedulesResponse.error || "Erro ao carregar agenda");
  }

  state.schedules = schedulesResponse.schedules;
  sortSchedules();

  const statusResponse = await api.getStatus();

  if (statusResponse.ok) {
    applyStatusResponse(statusResponse);
  } else {
    state.systemState = "Status indisponível";
  }
}

async function refreshStatus() {
  try {
    const response = await api.getStatus();

    if (!response.ok) {
      return;
    }

    applyStatusResponse(response);
    renderStatus();
  } catch (error) {
    console.warn("Falha ao atualizar status:", error);
  }
}

function createMockApi() {
  return {
    async getStatus() {
      await simulateDelay(200);

      const now = new Date();

      return {
        ok: true,
        source: "mock",
        state: calculateMockSystemState(),
        currentTime: formatTime(now),
        currentDate: formatDate(now),
        powerMode: state.powerMode,
        rtcValid: state.rtcValid,
        wifi: true
      };
    },

    async getSchedules() {
      await simulateDelay(200);

      const schedules = loadSchedulesFromLocalStorage();

      return {
        ok: true,
        source: "mock",
        schedules
      };
    },

    async saveSchedules(payload) {
      await simulateDelay(400);

      const validation = validateSchedulePayload(payload);

      if (!validation.ok) {
        return {
          ok: false,
          error: validation.message
        };
      }

      localStorage.setItem(STORAGE_KEY, JSON.stringify(payload.schedules));

      console.log("Payload simulado que será enviado ao ESP32 futuramente:");
      console.log(JSON.stringify(payload, null, 2));

      return {
        ok: true,
        source: "mock",
        message: "Agenda salva no navegador em modo simulado.",
        count: payload.schedules.length
      };
    },

    async feedNow() {
      await simulateDelay(300);

      return {
        ok: true,
        source: "mock",
        message: "Comando de alimentação manual aceito em modo simulado."
      };
    }
  };
}

function createEsp32Api() {
  return {
    async getStatus() {
      const response = await fetch("/api/status");
      return response.json();
    },

    async getSchedules() {
      const response = await fetch("/api/schedules");
      return response.json();
    },

    async saveSchedules(payload) {
      const response = await fetch("/api/schedules", {
        method: "POST",
        headers: {
          "Content-Type": "application/json"
        },
        body: JSON.stringify(payload)
      });

      return response.json();
    },

    async feedNow() {
      const response = await fetch("/api/feed-now", {
        method: "POST"
      });

      return response.json();
    }
  };
}

function calculateMockSystemState() {
  if (state.isFeeding) {
    return state.systemState;
  }

  if (!state.rtcValid) {
    return "RTC indisponível";
  }

  if (state.powerMode === "Bateria") {
    return "Operando em bateria";
  }

  if (state.schedules.length > 0) {
    return "Aguardando próximo horário";
  }

  return "Aguardando agenda";
}

function loadSchedulesFromLocalStorage() {
  const raw = localStorage.getItem(STORAGE_KEY);

  if (!raw) {
    return [
      {
        id: Date.now(),
        time: "08:00",
        durationSec: DEFAULT_SCHEDULE_DURATION_SEC,
        enabled: true
      }
    ];
  }

  try {
    const parsed = JSON.parse(raw);

    if (!Array.isArray(parsed)) {
      throw new Error("Formato inválido");
    }

    return parsed.map(normalizeSchedule);
  } catch (error) {
    localStorage.removeItem(STORAGE_KEY);
    return [];
  }
}

function normalizeSchedule(item, index = 0) {
  return {
    id: item.id || Date.now() + index,
    time: item.time,
    durationSec: Number(item.durationSec),
    enabled: Boolean(item.enabled)
  };
}

function loadEventsFromLocalStorage() {
  const raw = localStorage.getItem(EVENT_STORAGE_KEY);

  if (!raw) {
    state.eventLog = [];
    return;
  }

  try {
    const parsed = JSON.parse(raw);

    if (!Array.isArray(parsed)) {
      throw new Error("Formato inválido");
    }

    state.eventLog = parsed;
  } catch (error) {
    state.eventLog = [];
    localStorage.removeItem(EVENT_STORAGE_KEY);
  }
}

function saveEventsToLocalStorage() {
  localStorage.setItem(EVENT_STORAGE_KEY, JSON.stringify(state.eventLog));
}

function handleAddSchedule(event) {
  event.preventDefault();

  const time = elements.timeInput.value;
  const durationSec = Number(elements.durationInput.value);

  const validation = validateNewSchedule(time, durationSec);

  if (!validation.ok) {
    showMessage(validation.message, "error");
    return;
  }

  state.schedules.push({
    id: Date.now(),
    time,
    durationSec,
    enabled: true
  });

  sortSchedules();
  render();

  elements.scheduleForm.reset();
  elements.durationInput.value = DEFAULT_SCHEDULE_DURATION_SEC;

  showMessage(`Horário ${time} adicionado à lista.`, "success");
}

async function handleSaveSchedule() {
  const payload = buildSchedulesPayload();

  const validation = validateSchedulePayload(payload);

  if (!validation.ok) {
    showMessage(validation.message, "error");
    return;
  }

  try {
    elements.saveButton.disabled = true;
    elements.saveButton.textContent = "Salvando...";

    const response = await api.saveSchedules(payload);

    if (!response.ok) {
      showMessage(response.error || "Erro ao salvar agenda.", "error");
      return;
    }

    addEvent(
      "Configuração",
      "success",
      `Agenda salva com ${payload.schedules.length} horário(s).`
    );

    showMessage(response.message || "Agenda salva com sucesso.", "success");
  } catch (error) {
    console.error(error);
    showMessage("Falha de comunicação ao salvar agenda.", "error");
  } finally {
    elements.saveButton.disabled = false;
    elements.saveButton.textContent = "Salvar agenda";
  }
}

async function handleFeedNow() {
  if (state.isFeeding) {
    showMessage("Já existe uma alimentação em andamento.", "error");
    return;
  }

  try {
    state.isFeeding = true;
    state.systemState = "Alimentando manualmente";
    render();

    const response = await api.feedNow();

    if (!response.ok) {
      state.isFeeding = false;
      state.systemState = calculateMockSystemState();
      render();

      showMessage(response.error || "Comando manual recusado.", "error");
      return;
    }

    addEvent(
      "Alimentação manual",
      "info",
      "Comando manual de alimentação enviado pela interface."
    );

    showMessage(response.message || "Alimentação manual iniciada.", "info");

    setTimeout(() => {
      state.isFeeding = false;
      state.systemState = calculateMockSystemState();

      addEvent(
        "Alimentação manual",
        "success",
        "Alimentação manual simulada concluída."
      );

      render();
      showMessage("Alimentação manual simulada concluída.", "success");
    }, MANUAL_FEED_UI_DURATION_MS);
  } catch (error) {
    console.error(error);

    state.isFeeding = false;
    state.systemState = "Erro de comunicação";
    render();

    showMessage("Falha ao enviar comando de alimentação manual.", "error");
  }
}

function handleClearSchedules() {
  if (state.schedules.length === 0) {
    showMessage("Não há horários para limpar.", "info");
    return;
  }

  const confirmed = confirm("Deseja remover todos os horários cadastrados?");

  if (!confirmed) {
    return;
  }

  state.schedules = [];
  render();

  showMessage("Lista de horários limpa. Clique em salvar para confirmar.", "success");
}

async function handleCopyPayload() {
  const payload = buildSchedulesPayload();
  const text = JSON.stringify(payload, null, 2);

  try {
    await navigator.clipboard.writeText(text);
    showMessage("JSON da agenda copiado para a área de transferência.", "success");
  } catch (error) {
    console.error(error);
    showMessage("Não foi possível copiar automaticamente. Selecione o texto manualmente.", "error");
  }
}

function handleSimulateBattery() {
  state.powerMode = "Bateria";
  state.systemState = "Operando em bateria";

  addEvent(
    "Energia",
    "warning",
    "Alerta: Alimentador operando em bateria."
  );

  render();
  showMessage("Queda de energia simulada. Sistema em bateria.", "info");
}

function handleSimulatePowerReturn() {
  state.powerMode = "Rede elétrica";

  if (state.rtcValid) {
    state.systemState = state.schedules.length > 0
      ? "Aguardando próximo horário"
      : "Aguardando agenda";
  }

  addEvent(
    "Energia",
    "success",
    "Fonte principal restaurada. Sistema voltou para rede elétrica."
  );

  render();
  showMessage("Retorno de energia simulado.", "success");
}

function handleSimulateRtcError() {
  state.rtcValid = false;
  state.systemState = "RTC indisponível";

  addEvent(
    "RTC",
    "error",
    "Falha simulada no RTC. Alimentações automáticas devem ser bloqueadas até correção."
  );

  render();
  showMessage("Erro de RTC simulado.", "error");
}

function handleSimulateAutoFeed() {
  if (!state.rtcValid) {
    addEvent(
      "Alimentação automática",
      "error",
      "Tentativa de alimentação automática bloqueada porque o RTC está inválido."
    );

    render();
    showMessage("Alimentação automática bloqueada: RTC inválido.", "error");
    return;
  }

  if (state.isFeeding) {
    showMessage("Já existe alimentação em andamento.", "error");
    return;
  }

  state.isFeeding = true;
  state.systemState = "Alimentando automaticamente";

  addEvent(
    "Alimentação automática",
    "info",
    "Ciclo automático de alimentação iniciado em modo simulado."
  );

  render();

  setTimeout(() => {
    state.isFeeding = false;
    state.systemState = calculateMockSystemState();

    addEvent(
      "Alimentação automática",
      "success",
      "Ciclo automático de alimentação concluído em modo simulado."
    );

    render();
    showMessage("Alimentação automática simulada concluída.", "success");
  }, MANUAL_FEED_UI_DURATION_MS);
}

function handleRestoreSystem() {
  state.powerMode = "Rede elétrica";
  state.rtcValid = true;
  state.isFeeding = false;
  state.systemState = state.schedules.length > 0
    ? "Aguardando próximo horário"
    : "Aguardando agenda";

  addEvent(
    "Sistema",
    "success",
    "Sistema restaurado para estado normal de demonstração."
  );

  render();
  showMessage("Sistema restaurado.", "success");
}

function handleClearEvents() {
  if (state.eventLog.length === 0) {
    showMessage("Não há eventos para limpar.", "info");
    return;
  }

  const confirmed = confirm("Deseja limpar o histórico de eventos?");

  if (!confirmed) {
    return;
  }

  state.eventLog = [];
  saveEventsToLocalStorage();
  renderEventLog();

  showMessage("Histórico de eventos limpo.", "success");
}

function addEvent(type, severity, message) {
  const event = {
    id: Date.now(),
    type,
    severity,
    message,
    timestamp: new Date().toLocaleString("pt-BR")
  };

  state.eventLog.unshift(event);

  if (state.eventLog.length > 20) {
    state.eventLog = state.eventLog.slice(0, 20);
  }

  saveEventsToLocalStorage();
  renderEventLog();
}

function buildSchedulesPayload() {
  return {
    schedules: state.schedules.map((item) => ({
      time: item.time,
      durationSec: item.durationSec,
      enabled: item.enabled
    }))
  };
}

function validateNewSchedule(time, durationSec) {
  if (!time) {
    return {
      ok: false,
      message: "Informe um horário válido."
    };
  }

  if (!isValidTimeFormat(time)) {
    return {
      ok: false,
      message: "O horário deve estar no formato HH:MM."
    };
  }

  if (
    !Number.isInteger(durationSec) ||
    durationSec < MIN_FEED_DURATION_SEC ||
    durationSec > MAX_FEED_DURATION_SEC
  ) {
    return {
      ok: false,
      message: "A duração deve ser um número inteiro entre 1 e 60 segundos."
    };
  }

  if (state.schedules.length >= 8) {
    return {
      ok: false,
      message: "Limite máximo de 8 horários atingido."
    };
  }

  const alreadyExists = state.schedules.some((item) => item.time === time);

  if (alreadyExists) {
    return {
      ok: false,
      message: `O horário ${time} já está cadastrado.`
    };
  }

  return {
    ok: true,
    message: "Horário válido."
  };
}

function validateSchedulePayload(payload) {
  if (!payload || !Array.isArray(payload.schedules)) {
    return {
      ok: false,
      message: "Payload inválido: schedules deve ser uma lista."
    };
  }

  if (payload.schedules.length > 8) {
    return {
      ok: false,
      message: "A agenda pode ter no máximo 8 horários."
    };
  }

  const seenTimes = new Set();

  for (const item of payload.schedules) {
    if (!isValidTimeFormat(item.time)) {
      return {
        ok: false,
        message: `Horário inválido: ${item.time}`
      };
    }

    if (
      !Number.isInteger(item.durationSec) ||
      item.durationSec < MIN_FEED_DURATION_SEC ||
      item.durationSec > MAX_FEED_DURATION_SEC
    ) {
      return {
        ok: false,
        message: `Duração inválida para ${item.time}. Use de 1 a 60 segundos.`
      };
    }

    if (seenTimes.has(item.time)) {
      return {
        ok: false,
        message: `Horário duplicado: ${item.time}`
      };
    }

    seenTimes.add(item.time);
  }

  return {
    ok: true,
    message: "Payload válido."
  };
}

function isValidTimeFormat(time) {
  const regex = /^([01]\d|2[0-3]):([0-5]\d)$/;
  return regex.test(time);
}

function toggleSchedule(id) {
  state.schedules = state.schedules.map((item) => {
    if (item.id !== id) {
      return item;
    }

    return {
      ...item,
      enabled: !item.enabled
    };
  });

  render();
}

function removeSchedule(id) {
  const item = state.schedules.find((schedule) => schedule.id === id);

  state.schedules = state.schedules.filter((schedule) => schedule.id !== id);
  render();

  if (item) {
    showMessage(`Horário ${item.time} removido. Clique em salvar para confirmar.`, "success");
  }
}

function render() {
  renderStatus();
  renderScheduleList();
  renderPayloadPreview();
  renderEventLog();
}

function renderStatus() {
  const enabledSchedules = state.schedules.filter((item) => item.enabled);

  elements.currentTime.textContent = state.currentTime;
  elements.currentDate.textContent = state.currentDate;
  elements.scheduleCount.textContent = String(state.schedules.length);
  elements.systemState.textContent = state.systemState;
  elements.nextFeed.textContent = state.nextFeed || calculateNextFeed(enabledSchedules);
  elements.powerMode.textContent = state.powerMode;
  elements.rtcStatus.textContent = state.rtcValid ? "Válido" : "Erro";
}

function renderScheduleList() {
  elements.scheduleList.innerHTML = "";

  if (state.schedules.length === 0) {
    elements.emptyState.classList.remove("hidden");
    return;
  }

  elements.emptyState.classList.add("hidden");

  state.schedules.forEach((item) => {
    const row = document.createElement("div");
    row.className = "schedule-item";

    const statusText = item.enabled ? "Ativo" : "Inativo";
    const toggleText = item.enabled ? "Desativar" : "Ativar";

    row.innerHTML = `
      <div>
        <div class="schedule-time">${item.time}</div>
        <div class="schedule-duration">${item.durationSec}s de dosagem • ${statusText}</div>
      </div>

      <button class="button ghost" type="button" data-action="toggle">
        ${toggleText}
      </button>

      <button class="button danger" type="button" data-action="remove">
        Remover
      </button>
    `;

    row.querySelector('[data-action="toggle"]').addEventListener("click", () => {
      toggleSchedule(item.id);
    });

    row.querySelector('[data-action="remove"]').addEventListener("click", () => {
      removeSchedule(item.id);
    });

    elements.scheduleList.appendChild(row);
  });
}

function renderPayloadPreview() {
  const payload = buildSchedulesPayload();
  elements.payloadPreview.textContent = JSON.stringify(payload, null, 2);
}

function renderEventLog() {
  elements.eventLog.innerHTML = "";

  if (state.eventLog.length === 0) {
    elements.eventLog.innerHTML = '<div class="empty">Nenhum evento registrado ainda.</div>';
    return;
  }

  state.eventLog.forEach((event) => {
    const item = document.createElement("div");
    item.className = "event-item";

    item.innerHTML = `
      <span class="event-severity ${event.severity}">${event.severity}</span>
      <div class="event-content">
        <strong>${event.type}</strong>
        <div>${event.message}</div>
        <small>${event.timestamp}</small>
      </div>
    `;

    elements.eventLog.appendChild(item);
  });
}

function updateClock() {
  if (API_MODE === "mock") {
    const now = new Date();

    state.currentTime = formatTime(now);
    state.currentDate = formatDate(now);

    renderStatus();
  }
}

function formatTime(date) {
  return date.toLocaleTimeString("pt-BR", {
    hour: "2-digit",
    minute: "2-digit",
    second: "2-digit"
  });
}

function formatDate(date) {
  const year = date.getFullYear();
  const month = String(date.getMonth() + 1).padStart(2, "0");
  const day = String(date.getDate()).padStart(2, "0");

  return `${year}-${month}-${day}`;
}

function calculateNextFeed(enabledSchedules) {
  if (!state.rtcValid) {
    return "Bloqueado";
  }

  if (enabledSchedules.length === 0) {
    return "--:--";
  }

  const now = new Date();
  const currentMinutes = now.getHours() * 60 + now.getMinutes();

  const sorted = [...enabledSchedules].sort(
    (a, b) => timeToMinutes(a.time) - timeToMinutes(b.time)
  );

  const nextToday = sorted.find((item) => timeToMinutes(item.time) > currentMinutes);

  if (nextToday) {
    return nextToday.time;
  }

  return `${sorted[0].time} amanhã`;
}

function timeToMinutes(time) {
  const [hours, minutes] = time.split(":").map(Number);
  return hours * 60 + minutes;
}

function sortSchedules() {
  state.schedules.sort((a, b) => timeToMinutes(a.time) - timeToMinutes(b.time));
}

function showMessage(text, type) {
  elements.messageBox.textContent = text;
  elements.messageBox.className = `message ${type}`;

  setTimeout(() => {
    elements.messageBox.classList.add("hidden");
  }, 5000);
}

function simulateDelay(ms) {
  return new Promise((resolve) => {
    setTimeout(resolve, ms);
  });
}

startApp();