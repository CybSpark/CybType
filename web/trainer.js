(function (root) {
  "use strict";
  const lessons = Object.freeze({
    ru: [
      { title: "Базовый ряд", text: "фыва олдж фыва олдж ва ол ды жф алов фыва" },
      { title: "Верхний и нижний ряды", text: "йцу кен гш щз ячс мит ьбю щука чай мир день" },
      { title: "Слова и пробелы", text: "дом лес окно книга весна дорога дерево город" },
      { title: "Предложения", text: "Сегодня тихое утро. Мы открыли окно, услышали птиц и начали новый день." },
      { title: "Пунктуация", text: "Привет! Как дела? Если будет тепло, мы пойдём в парк. Там светло и спокойно." },
      { title: "Длинный текст", text: "Утром я ставлю чайник и открываю книгу. Каждая страница знакомит меня с новым миром, а тихие звуки дождя помогают сосредоточиться." }
    ],
    en: [
      { title: "Home row", text: "asdf jkl; asdf jkl; fdsa lkj; fall dad ask salad" },
      { title: "Top and bottom rows", text: "qwe rty uio pzx cvb nm quick warm quiet move" },
      { title: "Words and spaces", text: "home tree window book spring garden morning city" },
      { title: "Sentences", text: "Today the sky is clear. We open the window, hear the birds and enjoy the morning." },
      { title: "Punctuation", text: "Hello! How are you? If the sun comes out, we can walk to the park. It is nearby." },
      { title: "Long text", text: "In the morning I make a cup of tea and open a book. Each page reveals a new world, while the quiet sound of rain helps me concentrate." }
    ]
  });
  const chars = value => Array.from(value);
  function commonPrefix(left, right) {
    const a = chars(left), b = chars(right);
    let count = 0;
    while (count < a.length && count < b.length && a[count] === b[count]) count++;
    return count;
  }
  function diffInsert(previous, next) {
    const a = chars(previous), b = chars(next), start = commonPrefix(previous, next);
    let end = 0;
    while (a.length - end > start && b.length - end > start && a[a.length - end - 1] === b[b.length - end - 1]) end++;
    return { start, removed: a.slice(start, a.length - end).join(""), inserted: b.slice(start, b.length - end).join("") };
  }
  function recordDelta(stats, delta, target, keyErrors=null) {
    const { start, inserted } = delta, expected = chars(target);
    let attempts = stats.attempts, errors = stats.errors;
    for (const [i, ch] of chars(inserted).entries()) {
      attempts++;
      const key=expected[start+i];
      if (ch !== key) {
        errors++;
        // Count only the expected character from the built-in lesson.
        // Never retain the typed erroneous character, text, time or event.
        // Extra input past the target has no expected key.
        if(keyErrors&&key!==undefined)keyErrors.set(key,Math.min(10000000,(keyErrors.get(key)||0)+1));
      }
    }
    return { attempts, errors };
  }
  function recordInput(stats, previous, next, target) {
    return recordDelta(stats,diffInsert(previous,next),target);
  }
  function weakestKeys(counts){
    return [...counts].filter(([,n])=>n>0).sort((a,b)=>b[1]-a[1]||(a[0]<b[0]?-1:a[0]>b[0]?1:0))
      .slice(0,3).map(([key,errors])=>({key,errors}));
  }
  function practiceText(trouble,language) {
    // All keys come from the predefined exercise target, not typed input.
    // The short drill uses fixed home-row scaffolding and never becomes a
    // normal lesson result or a storage bucket.
    const home=language==="ru"?"фыва":"asdf";
    const keys=trouble.map(item=>item.key).filter(key=>key!==" ").slice(0,3);
    if(!keys.length)return home.slice(0,2)+" "+home.slice(2)+" "+home+" "+home.slice(0,2)+" "+home.slice(2);
    return keys.map(key=>key.repeat(3)+" "+home[0]+key+home[1]+" "+key+home[2]+key).join(" ");
  }
  function metrics(stats, elapsedMs, display, target) {
    const seconds = Math.max(0, elapsedMs / 1000), minutes = seconds / 60;
    const correct = stats.attempts - stats.errors;
    const total = chars(target).length, prefix = commonPrefix(display, target);
    return {
      seconds, cpm: minutes ? Math.round(stats.attempts / minutes) : 0,
      wpm: minutes ? Math.round(stats.attempts / 5 / minutes) : 0,
      accuracy: stats.attempts ? Math.round(1000 * correct / stats.attempts) / 10 : 100,
      errors: stats.errors, attempts: stats.attempts, correct, prefix,
      progress: total ? Math.floor(100 * prefix / total) : 100, complete: display === target
    };
  }
  // Closed schema: a maximum of 24 fixed language/lesson/mode buckets.
  // Never save entered text, individual events, timestamps or target text.
  const aggregateKey = "cybtype-trainer-aggregate-v1";
  const limits = { sessions: 10000, attempts: 10000000, errors: 10000000, ms: 8640000000, fixes: 10000000 };
  function validBucket(value) {
    return value && typeof value === "object" &&
      Object.keys(limits).every(k => Number.isSafeInteger(value[k]) && value[k] >= 0 && value[k] <= limits[k]) &&
      value.sessions > 0 && value.attempts > 0 && value.ms >= value.sessions &&
      value.errors <= value.attempts;
  }
  function sanitizeAggregates(value) {
    const clean = Object.create(null);
    if (!value || typeof value !== "object") return clean;
    for (const language of Object.keys(lessons)) {
      for (let index = 0; index < lessons[language].length; index++) {
        for (const mode of ["raw", "assist"]) {
          const key = language + ":" + index + ":" + mode;
          if (!Object.prototype.hasOwnProperty.call(value, key)) continue;
          const record = value[key];
          if (validBucket(record) && (mode !== "raw" || record.fixes === 0)) {
            clean[key] = Object.fromEntries(Object.keys(limits).map(k => [k, record[k]]));
          }
        }
      }
    }
    return clean;
  }
  function addResult(records, key, result) {
    const current = sanitizeAggregates(records);
    const previous = current[key] || { sessions:0, attempts:0, errors:0, ms:0, fixes:0 };
    if (!result || !validBucket({ ...result, sessions:1 })) return current;
    const updated = { sessions:previous.sessions+1 };
    for (const k of ["attempts","errors","ms","fixes"]) updated[k] = previous[k] + result[k];
    if (validBucket(updated)) {
      const proposed = sanitizeAggregates({ ...current, [key]:updated });
      if (proposed[key]) return proposed;
    }
    return current;
  }
  function aggregateMetrics(record) {
    if (!validBucket(record)) return null;
    return { sessions:record.sessions, cpm:Math.round(record.attempts*60000/record.ms),
      accuracy:Math.round((record.attempts-record.errors)*1000/record.attempts)/10, fixes:record.fixes };
  }
  const fingers = ["левый мизинец","левый безымянный","левый средний","левый указательный",
    "правый указательный","правый средний","правый безымянный","правый мизинец"];
  const keyGroups = {
    ru:["ёйфя1","цыч2","увс3","кеапми45","нгроть67","шлб8","щдю9","зхъэж.0"],
    en:["`qaz1","wsx2","edc3","rfvtgb45","yhnujm67","ik,8","ol.9","p;[]'/0"]
  };
  function keyHint(key, language) {
    if (!key) return "—";
    if (key === " ") return "ПРОБЕЛ • большой палец";
    const shifted = key.toLowerCase() !== key || "!?".includes(key) || (language === "ru" && key === ",");
    const base = key === "!" ? "1" : key === "?" ? (language === "ru" ? "7" : "/") : (language === "ru" && key === "," ? "." : key.toLowerCase());
    const finger = (keyGroups[language] || keyGroups.en).findIndex(group => group.includes(base));
    return key + (shifted ? " (Shift)" : "") + (finger >= 0 ? " • " + fingers[finger] : "");
  }
  function mount(container, options = {}) {
    const doc = container.ownerDocument || root.document;
    const make = (tag, cls, text) => {
      const element = doc.createElement(tag);
      if (cls) element.className = "ct-trainer-" + cls;
      if (text !== undefined) element.textContent = text;
      return element;
    };
    const field = (labelText, element) => {
      const label = make("label", "field");
      label.append(make("span", "", labelText), element);
      return label;
    };
    const select = (items) => {
      const element = make("select", "select");
      for (const [value, label] of items) {
        const option = make("option", "", label);
        option.value = value;
        element.append(option);
      }
      return element;
    };
    const checkbox = checked => {
      const element = make("input");
      element.type = "checkbox"; element.checked = checked;
      return element;
    };
    const button = text => {
      const element = make("button", "button", text);
      element.type = "button";
      return element;
    };
    const box = make("section", "panel");
    box.append(make("h2", "title", "Слепая печать"));
    const description = make("p", "description", "Тренируйтесь без подсказчика или проверяйте работу исправлений. Скорость и точность считаются по введённым символам, а прогресс — по совпавшему тексту. Автозамены учитываются отдельно. Галочка «С помощником» действует только при включённом основном помощнике. Если основной помощник выключить или поставить на паузу в процессе урока, смешанный результат не попадёт в итоги.");
    box.append(description);
    const controls = make("div", "controls");
    const language = select([["ru", "Русский"], ["en", "English"]]);
    language.value = "ru";
    const lesson = select([]);
    const assisted = checkbox(false), guidance = checkbox(true), lite = checkbox(false);
    controls.append(field("Язык", language), field("Урок", lesson),
      field("С помощником", assisted), field("Подсказка клавиши", guidance), field("Лёгкий режим", lite));
    box.append(controls);
    const status = make("p", "status");
    status.setAttribute("role", "status");
    const prompt = make("div", "prompt");
    prompt.setAttribute("aria-label", "Текст упражнения");
    const guide = make("p", "guide");
    guide.id = "ct-trainer-key-hint";
    const input = make("textarea", "input");
    input.rows = 3; input.placeholder = "Начните печатать здесь…";
    input.setAttribute("aria-describedby", guide.id);
    input.setAttribute("aria-label", "Поле тренировки"); input.setAttribute("spellcheck", "false");
    input.setAttribute("autocomplete", "off"); input.setAttribute("autocorrect", "off");
    input.setAttribute("autocapitalize", "off");
    const statsBox = make("div", "stats");
    const values = {};
    for (const [key, name] of [["cpm","Введено симв./мин"],["wpm","Слов/мин (5 симв.)"],["accuracy","Точность ввода"],["errors","Ошибки"],["corrections","Автозамены"],["progress","Прогресс"],["time","Время"]]) {
      const card = make("div", "stat");
      values[key] = make("strong", "value", "0");
      card.append(values[key], make("span", "stat-label", name));
      statsBox.append(card);
    }
    const weak=make("p","weak-keys");
    weak.setAttribute("aria-label","Сложные клавиши текущего урока");
    const progress = make("progress", "progress");
    progress.max = 100; progress.setAttribute("aria-label", "Прогресс урока");
    const actions = make("div", "actions"), pause = button("Пауза"), reset = button("Сначала"), advance = button("Следующий урок"), practice=button("Тренировать сложные клавиши");
    actions.append(pause, reset, advance, practice);
    const history = make("section", "history");
    history.append(make("h3", "history-title", "Результаты текущего урока"));
    const summary = make("div", "history-summary");
    const remember = checkbox(false), erase = button("Очистить результаты");
    const historyControls = make("div", "history-controls");
    historyControls.append(field("Хранить итоги на этом устройстве", remember), erase);
    history.append(summary, historyControls, make("p", "description", "Сохраняются только суммарные числа завершённых уроков, без текста и истории ввода. По умолчанию — только до закрытия страницы. Сложные клавиши показываются только в текущем уроке и не сохраняются."));
    box.append(prompt, guide, input, statsBox, weak, progress, actions, status, history);
    container.append(box);
    let target, display, stats, corrections, started, activeSince, elapsed, paused, complete, composing, timer, startMode, mixedMode, keyErrors, drillTarget;
    let message = "", records = sanitizeAggregates(null);
    let storage;
    try {
      storage = options.storage || root.localStorage;
      const saved = storage && storage.getItem(aggregateKey);
      if (saved && saved.length <= 16000) {
        try { records = sanitizeAggregates(JSON.parse(saved)); remember.checked = true; }
        catch { message = "Сохранённые итоги повреждены. Их можно очистить."; }
      } else if (saved) message = "Сохранённые итоги превышают допустимый размер. Их можно очистить.";
    } catch { storage = undefined; }
    function persist() {
      try {
        if (!storage) throw Error("storage unavailable");
        if (remember.checked) storage.setItem(aggregateKey, JSON.stringify(records));
        else storage.removeItem(aggregateKey);
      } catch {
        message = remember.checked ?
          "Не удалось записать итоги. Доступность сохранённой копии не подтверждена." :
          "Не удалось удалить сохранённые итоги. Очистите данные этого приложения в браузере.";
        remember.checked = false;
      }
    }
    function modeKey(mode) { return language.value + ":" + lesson.value + ":" + mode; }
    function renderHistory() {
      summary.textContent = "";
      for (const [mode, label] of [["raw","Без помощника"],["assist","С помощником"]]) {
        const row = make("p", "history-row");
        const m = aggregateMetrics(records[modeKey(mode)]);
        row.append(make("strong", "", label), make("span","", m ?
          "Завершено: " + m.sessions + " · " + m.cpm + " симв./мин · точность " + m.accuracy + "%" + (mode==="assist" ? " · автозамен: " + m.fixes : "") : "Нет завершённых попыток"));
        summary.append(row);
      }
    }
    const now = typeof options.now === "function" ? options.now : Date.now;
    function age() { return elapsed + (activeSince === null ? 0 : Math.max(0, now() - activeSince)); }
    function settings() { return typeof options.getSettings === "function" ? (options.getSettings() || {}) : {}; }
    function isLite() { return lite.checked || settings().mode === "lite"; }
    // The global off/pause state is a hard veto. The trainer checkbox is an
    // additional opt-in, not a bypass. Treat a mid-lesson change as mixed.
    function activeMode(config = settings()) { return assisted.checked && config.mode !== "off" ? "assist" : "raw"; }
    function updateClock() {
      if (timer !== undefined) { clearInterval(timer); timer = undefined; }
      if (!paused && !complete && started && !isLite()) {
        timer = setInterval(renderMetrics, 1000);
        if (typeof timer.unref === "function") timer.unref();
      }
    }
    function renderMetrics() {
      const m = metrics(stats, age(), display, target);
      values.cpm.textContent = String(m.cpm);
      values.wpm.textContent = String(m.wpm);
      values.accuracy.textContent = m.accuracy + "%";
      values.errors.textContent = String(m.errors);
      values.corrections.textContent = String(corrections);
      values.progress.textContent = m.progress + "%";
      const seconds = Math.floor(m.seconds);
      values.time.textContent = Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0");
      progress.value = m.progress;
      return m;
    }
    function render() {
      const m = renderMetrics(), expected = chars(target);
      prompt.textContent = "";
      const correct = make("span", "correct", expected.slice(0, m.prefix).join(""));
      const next = make("span", "next", expected[m.prefix] || "");
      const remaining = make("span", "remaining", expected.slice(m.prefix + 1).join(""));
      prompt.append(correct, next, remaining);
      prompt.style.whiteSpace = "pre-wrap";
      guide.hidden = !guidance.checked || m.complete;
      input.setAttribute("aria-describedby", guide.hidden ? "" : guide.id);
      const key = expected[m.prefix];
      guide.textContent = "Следующая клавиша: " + keyHint(key, language.value);
      const trouble=weakestKeys(keyErrors);
      weak.hidden=!started;
      const feedback=trouble.length
        ? "Сложные клавиши: "+trouble.map(({key,errors})=>(key===" "?"Пробел":key)+" — "+errors).join(" · ")
        : "Ошибок на конкретных клавишах пока нет.";
      if(weak.textContent!==feedback)weak.textContent=feedback;
      renderHistory();
      input.disabled = paused || complete;
      pause.disabled = complete;
      pause.textContent = paused ? "Продолжить" : "Пауза";
      advance.disabled = !complete || (!drillTarget&&Number(lesson.value) >= lessons[language.value].length - 1);
      advance.textContent=drillTarget?"Вернуться к уроку":"Следующий урок";
      practice.disabled=!complete||!trouble.length;
      const statusText = message || (mixedMode ? "Режим помощника изменился. Для этого урока итоги не сохраняются." :
        complete ? (drillTarget?"Разминка завершена. Итог обычного урока не изменился.":"Урок завершён! Отличная работа.") : paused ? "Тренировка на паузе." :
        assisted.checked && activeMode() === "raw" ? "Основной помощник выключен. Сейчас тренировка без исправлений." :
        drillTarget?"Разминка по сложным клавишам · отдельно от итогов уроков":
        "Урок " + (Number(lesson.value) + 1) + " из " + lessons[language.value].length);
      // Do not repeatedly announce identical status on every keystroke.
      if (status.textContent !== statusText) status.textContent = statusText;
    }
    function startLesson(focus = false,practiceTarget=null) {
      drillTarget=practiceTarget;
      target = drillTarget||lessons[language.value][Number(lesson.value)].text;
      display = ""; input.value = ""; stats = { attempts: 0, errors: 0 };keyErrors=new Map();
      corrections = 0; started = false; activeSince = null; elapsed = 0;
      paused = false; complete = false; composing = false; startMode = null; mixedMode = false; message = "";
      updateClock(); render();
      if (focus) input.focus();
    }
    function initLessons() {
      lesson.textContent = "";
      lessons[language.value].forEach((item, index) => {
        const itemOption = make("option", "", (index + 1) + ". " + item.title);
        itemOption.value = String(index); lesson.append(itemOption);
      });
      lesson.value = "0";
      startLesson();
    }
    function stopTime() { elapsed = age(); activeSince = null; updateClock(); }
    function processInput() {
      if (paused || complete || composing) return;
      let raw = input.value;
      if (raw.length > target.length + 256) {
        input.value = display;
        message = "Удалите лишние символы и продолжите.";
        render(); return;
      }
      if (raw === display) return;
      const config = settings(), mode = activeMode(config);
      if (!started) { activeSince = now(); started = true; startMode = mode; updateClock(); }
      else if (mode !== startMode) mixedMode = true;
      const delta = diffInsert(display,raw);
      stats = recordDelta(stats,delta,target,keyErrors);
      message = "";
      if (mode === "assist" && delta.inserted && !delta.removed &&
          delta.start + chars(delta.inserted).length === chars(raw).length &&
          !target.startsWith(raw) && root.CybTypeEngine && typeof root.CybTypeEngine.correctTail === "function") {
        try {
          const result = root.CybTypeEngine.correctTail(raw, { ...config, mode: lite.checked || config.mode === "lite" ? "lite" : "smart" });
          if (result && typeof result.text === "string" && result.text !== raw && commonPrefix(result.text,target)>commonPrefix(raw,target)) {
            corrections += Array.isArray(result.changes) ? Math.max(1, result.changes.length) : 1;
            raw = result.text; input.value = raw;
          }
        } catch { message = "Помощник недоступен. Тренировка продолжается."; }
      }
      display = raw;
      if (display === target) {
        complete = true; stopTime();
        const duration = Math.round(elapsed);
        // Ignore zero-duration programmatic fills and excessively long sessions.
        if (!drillTarget && !mixedMode && duration >= 1000 && duration <= 86400000) {
          records = addResult(records, modeKey(startMode),
            { ...stats, ms:duration, fixes:corrections });
          if (remember.checked) persist();
        }
      }
      render();
    }
    function rejectPaste(event) {
      event.preventDefault();
      message = "Для объективной статистики вставка и перетаскивание текста отключены.";
      render();
    }
    input.addEventListener("paste", rejectPaste);
    input.addEventListener("drop", rejectPaste);
    input.addEventListener("beforeinput", event => {
      if (event.inputType === "insertFromPaste" || event.inputType === "insertFromDrop") rejectPaste(event);
    });
    input.addEventListener("compositionstart", () => { composing = true; });
    input.addEventListener("compositionend", () => { composing = false; processInput(); });
    input.addEventListener("input", processInput);
    language.addEventListener("change", initLessons);
    lesson.addEventListener("change", () => startLesson());
    assisted.addEventListener("change", () => {
      if (started) {
        startLesson(false,drillTarget);
        message = "Режим изменён. Урок начат сначала для раздельной статистики.";
      }
      render();
    });
    remember.addEventListener("change", () => { message = ""; persist(); render(); });
    erase.addEventListener("click", () => {
      records = sanitizeAggregates(null);
      message = "Итоги всех уроков очищены.";
      persist(); render();
    });
    guidance.addEventListener("change", render);
    lite.addEventListener("change", () => { updateClock(); render(); });
    pause.addEventListener("click", () => {
      if (complete) return;
      paused = !paused; message = "";
      if (paused) stopTime();
      else if (started) activeSince = now();
      updateClock(); render();
      if (!paused) input.focus();
    });
    reset.addEventListener("click", () => startLesson(true,drillTarget));
    practice.addEventListener("click",()=>{
      if(!complete||!keyErrors.size)return;
      startLesson(true,practiceText(weakestKeys(keyErrors),language.value));
    });
    advance.addEventListener("click", () => {
      if(!complete)return;
      if(drillTarget){startLesson(true);return;}
      if(Number(lesson.value) >= lessons[language.value].length - 1)return;
      lesson.value = String(Number(lesson.value) + 1); startLesson(true);
    });
    const startupMessage = message;
    initLessons();
    if (startupMessage) { message = startupMessage; render(); }
    return {
      reset: startLesson,
      getMetrics: () => ({ ...metrics(stats, age(), display, target), corrections, paused, mixedMode }),
      getWeakKeys: () => weakestKeys(keyErrors),
      isPractice:()=>!!drillTarget,
      destroy() { if (timer !== undefined) clearInterval(timer); keyErrors.clear(); box.remove(); }
    };
  }
  const api = { mount, lessons, commonPrefix, diffInsert, recordInput, metrics, sanitizeAggregates, addResult, aggregateMetrics, keyHint, practiceText };
  root.CybTypeTrainer = api;
  if (typeof module !== "undefined" && module.exports) module.exports = api;
})(globalThis);
