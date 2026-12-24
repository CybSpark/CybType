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
  function recordInput(stats, previous, next, target) {
    const { start, inserted } = diffInsert(previous, next);
    const expected = chars(target);
    let attempts = stats.attempts, errors = stats.errors;
    for (const [i, ch] of chars(inserted).entries()) {
      attempts++;
      if (ch !== expected[start + i]) errors++;
    }
    return { attempts, errors };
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
    const description = make("p", "description", "Тренируйтесь без подсказчика или проверяйте работу исправлений. Скорость, точность и ошибки учитываются по реальным нажатиям, отдельно от автозамен.");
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
    const input = make("textarea", "input");
    input.rows = 3; input.placeholder = "Начните печатать здесь…";
    input.setAttribute("aria-label", "Поле тренировки"); input.setAttribute("spellcheck", "false");
    input.setAttribute("autocomplete", "off"); input.setAttribute("autocorrect", "off");
    input.setAttribute("autocapitalize", "off");
    const statsBox = make("div", "stats");
    const values = {};
    for (const [key, name] of [["cpm","Симв./мин"],["wpm","Слов/мин (5 симв.)"],["accuracy","Точность"],["errors","Ошибки"],["corrections","Автозамены"],["progress","Прогресс"],["time","Время"]]) {
      const card = make("div", "stat");
      values[key] = make("strong", "value", "0");
      card.append(values[key], make("span", "stat-label", name));
      statsBox.append(card);
    }
    const progress = make("progress", "progress");
    progress.max = 100; progress.setAttribute("aria-label", "Прогресс урока");
    const actions = make("div", "actions"), pause = button("Пауза"), reset = button("Сначала"), advance = button("Следующий урок");
    actions.append(pause, reset, advance);
    box.append(prompt, guide, input, statsBox, progress, actions, status);
    container.append(box);
    let target, display, stats, corrections, started, activeSince, elapsed, paused, complete, composing, timer;
    let message = "";
    const now = typeof options.now === "function" ? options.now : Date.now;
    function age() { return elapsed + (activeSince === null ? 0 : Math.max(0, now() - activeSince)); }
    function settings() { return typeof options.getSettings === "function" ? (options.getSettings() || {}) : {}; }
    function isLite() { return lite.checked || settings().mode === "lite"; }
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
      const key = expected[m.prefix];
      guide.textContent = "Следующая клавиша: " + (key === " " ? "ПРОБЕЛ" : key || "—") + (key && key.toLowerCase() !== key ? " (Shift)" : "");
      input.disabled = paused || complete;
      pause.disabled = complete;
      pause.textContent = paused ? "Продолжить" : "Пауза";
      advance.disabled = !complete || Number(lesson.value) >= lessons[language.value].length - 1;
      status.textContent = message || (complete ? "Урок завершён! Отличная работа." : paused ? "Тренировка на паузе." : "Урок " + (Number(lesson.value) + 1) + " из " + lessons[language.value].length);
    }
    function startLesson(focus = false) {
      target = lessons[language.value][Number(lesson.value)].text;
      display = ""; input.value = ""; stats = { attempts: 0, errors: 0 };
      corrections = 0; started = false; activeSince = null; elapsed = 0;
      paused = false; complete = false; composing = false; message = "";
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
      if (raw === display) return;
      if (!started) { activeSince = now(); started = true; updateClock(); }
      stats = recordInput(stats, display, raw, target);
      message = "";
      const delta = diffInsert(display, raw);
      if (assisted.checked && delta.inserted && !delta.removed &&
          delta.start + chars(delta.inserted).length === chars(raw).length &&
          !target.startsWith(raw) && root.CybTypeEngine && typeof root.CybTypeEngine.correctTail === "function") {
        const config = settings();
        try {
          const result = root.CybTypeEngine.correctTail(raw, { ...config, mode: isLite() ? "lite" : "smart" });
          if (result && typeof result.text === "string" && result.text !== raw && commonPrefix(result.text,target)>commonPrefix(raw,target)) {
            corrections += Array.isArray(result.changes) ? Math.max(1, result.changes.length) : 1;
            raw = result.text; input.value = raw;
          }
        } catch { message = "Помощник недоступен. Тренировка продолжается."; }
      }
      display = raw;
      if (display === target) { complete = true; stopTime(); }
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
    assisted.addEventListener("change", () => { message = ""; render(); });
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
    reset.addEventListener("click", () => startLesson(true));
    advance.addEventListener("click", () => {
      if (!complete || Number(lesson.value) >= lessons[language.value].length - 1) return;
      lesson.value = String(Number(lesson.value) + 1); startLesson(true);
    });
    initLessons();
    return {
      reset: startLesson,
      getMetrics: () => ({ ...metrics(stats, age(), display, target), corrections, paused }),
      destroy() { if (timer !== undefined) clearInterval(timer); box.remove(); }
    };
  }
  const api = { mount, lessons, commonPrefix, diffInsert, recordInput, metrics };
  root.CybTypeTrainer = api;
  if (typeof module !== "undefined" && module.exports) module.exports = api;
})(globalThis);
