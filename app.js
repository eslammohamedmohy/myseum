(() => {
  "use strict";
  const DEMO = window.DEMO_CONTENT;
  if (Array.isArray(window.USER_MEDIA) && window.USER_MEDIA.length) {
    DEMO.pins = window.USER_MEDIA;
    DEMO.defaultSaved = [];
    DEMO.boards = [{ id: "our-memories", title: "Our memories", description: "Little moments, gathered together.", pinIds: DEMO.pins.map(pin => pin.id) }];
  }
  try {
    const hiddenPins = JSON.parse(localStorage.getItem("myseum-hidden") || "[]");
    if (Array.isArray(hiddenPins)) {
      DEMO.pins = DEMO.pins.filter(pin => !hiddenPins.includes(pin.id));
      DEMO.boards.forEach(board => { board.pinIds = board.pinIds.filter(id => !hiddenPins.includes(id)); });
    }
  } catch {}
  const $ = (selector, root = document) => root.querySelector(selector);
  const $$ = (selector, root = document) => [...root.querySelectorAll(selector)];
  const saved = new Set(loadList("myseum-saved", DEMO.defaultSaved));
  let activePage = "home";
  let activeCategory = "All moments";
  let activeBoard = null;
  let currentPin = null;
  let toastTimer = 0;
  let currentTrackId = DEMO.tracks[0].id;
  let noCount = 0;
  let lastNoIndex = -1;
  let wrongPasscodeCount = 0;
  let flowerHeart = null;
  let revealStarted = false;
  const pageContent = $("#page-content");
  const searchInput = $("#search-input");
  const modal = $("#pin-modal");
  const audio = $("#audio-player");

  function loadList(key, fallback) {
    try {
      const value = JSON.parse(localStorage.getItem(key));
      return Array.isArray(value) ? value : fallback;
    } catch { return fallback; }
  }
  function saveSaved() { try { localStorage.setItem("myseum-saved", JSON.stringify([...saved])); } catch {} }
  function escapeHtml(value) {
    return String(value ?? "").replace(/[&<>"']/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
  }
  function pinById(id) { return DEMO.pins.find(pin => pin.id === id); }
  function trackById(id) { return DEMO.tracks.find(track => track.id === id) || DEMO.tracks[0]; }
  function formatDate(value) {
    const date = new Date(`${value}T12:00:00`);
    return new Intl.DateTimeFormat("en", { month: "long", day: "numeric", year: "numeric" }).format(date);
  }
  function formatTime(value) {
    if (!Number.isFinite(value)) return "0:00";
    const seconds = Math.floor(value);
    return `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, "0")}`;
  }
  function notify(message) {
    const node = $("#toast");
    node.textContent = message;
    node.classList.add("is-visible");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => node.classList.remove("is-visible"), 2600);
  }
  function showScreen(id) {
    ["surprise-screen", "passcode-screen", "cinematic-screen"].forEach(screenId => {
      const screen = document.getElementById(screenId);
      screen.hidden = screenId !== id;
      screen.classList.toggle("screen-visible", screenId === id && screenId !== "cinematic-screen");
    });
  }
  function setTheme(theme) {
    document.documentElement.dataset.theme = theme;
    try { localStorage.setItem("myseum-theme", theme); } catch {}
    $$(".theme-toggle").forEach(button => {
      button.textContent = theme === "dark" ? "☼" : "☾";
      button.setAttribute("aria-label", theme === "dark" ? "Switch to light theme" : "Switch to dark theme");
      button.title = theme === "dark" ? "Switch to light theme" : "Switch to dark theme";
    });
  }
  $$(".theme-toggle").forEach(button => button.addEventListener("click", () => {
    setTheme(document.documentElement.dataset.theme === "dark" ? "light" : "dark");
  }));
  setTheme(document.documentElement.dataset.theme || "dark");

  const noMessages = [
    "Are you sure? 🥺", "Think about it again…", "That's not the right answer!", "You're making the YES button nervous.",
    "I think you know what to choose ♡", "The flowers are already getting excited.", "Just one tiny YES?", "The surprise asked me to try again.",
    "I saved the best part for after YES.", "A little bird says YES looks good on you.", "The NO button is being very brave today.", "The heart says… maybe YES?"
  ];
  $("#no-button").addEventListener("click", () => {
    let index = noCount % noMessages.length;
    if (index === lastNoIndex) index = (index + 1) % noMessages.length;
    lastNoIndex = index;
    noCount++;
    $("#playful-message").textContent = noMessages[index];
    $("#playful-message").classList.remove("message-pop");
    void $("#playful-message").offsetWidth;
    $("#playful-message").classList.add("message-pop");
    $("#yes-button").style.setProperty("--yes-scale", String(1 + Math.min(noCount * .075, .7)));
    $("#yes-button").classList.add("yes-glow");
    const countLabel = noCount === 1 ? "time" : "times";
    $("#no-count").textContent = `You've chosen NO ${noCount} ${countLabel}. The YES button is still here ♡`;
    const card = $("#surprise-screen .entry-card");
    const sparkle = document.createElement("span");
    sparkle.className = "answer-sparkle";
    sparkle.textContent = ["♡", "✦", "✧", "🌸"][noCount % 4];
    sparkle.style.left = `${23 + (noCount * 29) % 56}%`;
    card.append(sparkle);
    setTimeout(() => sparkle.remove(), 1250);
    const noButton = $("#no-button");
    noButton.classList.remove("button-wiggle");
    void noButton.offsetWidth;
    noButton.classList.add("button-wiggle");
  });
  $("#yes-button").addEventListener("click", () => {
    const screen = $("#surprise-screen");
    screen.classList.add("yes-portal-open");
    $("#yes-button").disabled = true;
    $("#no-button").disabled = true;
    setTimeout(() => {
      screen.classList.remove("yes-portal-open");
      $("#yes-button").disabled = false;
      $("#no-button").disabled = false;
      showScreen("passcode-screen");
      $("#passcode-screen .entry-card").classList.remove("passcode-arrive");
      requestAnimationFrame(() => $("#passcode-screen .entry-card").classList.add("passcode-arrive"));
      $("#passcode-input").focus();
    }, 780);
  });
  $("#back-to-surprise").addEventListener("click", () => showScreen("surprise-screen"));
  $("#passcode-form").addEventListener("submit", event => {
    event.preventDefault();
    const entered = $("#passcode-input").value.trim().toUpperCase();
    if (entered !== DEMO.demoPasscode.toUpperCase()) {
      const wrongMessages = ["Not quite. The little door is still listening.", "That word didn't fit the lock. Try the demo word again.", "The flowers are holding their breath… try once more.", "Close. The secret word is in the README."];
      $("#passcode-error").textContent = wrongMessages[wrongPasscodeCount % wrongMessages.length];
      wrongPasscodeCount++;
      $("#passcode-input").classList.remove("input-wiggle");
      void $("#passcode-input").offsetWidth;
      $("#passcode-input").classList.add("input-wiggle");
      $("#passcode-input").select();
      return;
    }
    $("#passcode-error").textContent = "";
    $("#passcode-form").classList.add("is-unlocking");
    $("#passcode-screen .entry-card").classList.add("unlock-flash");
    setTimeout(() => {
      showScreen("cinematic-screen");
      $("#cinematic-screen").classList.remove("cinematic-start", "release-to-gallery");
      $("#heart-message").hidden = true;
      $("#enter-gallery").hidden = true;
      $("#heart-status").textContent = "Planting each flower, one by one…";
      $("#heart-progress-fill").style.width = "0%";
      $("#passcode-form").classList.remove("is-unlocking");
      $("#passcode-screen .entry-card").classList.remove("unlock-flash");
      requestAnimationFrame(() => $("#cinematic-screen").classList.add("cinematic-start"));
      if (!flowerHeart) {
        flowerHeart = window.FlowerHeart.create($("#flower-heart-image"), {
          onProgress: (progress, count) => {
            $("#heart-progress-fill").style.width = `${Math.round(progress * 100)}%`;
            $("#heart-status").textContent = progress < .58 ? `Planting ${count.toLocaleString()} spider lilies…` : "A blue flower is waking inside the heart…";
          },
          onComplete: count => {
            $("#heart-status").textContent = `${count.toLocaleString()} spider lilies. One little heart.`;
            $("#heart-message").hidden = false;
            $("#enter-gallery").hidden = false;
            $("#skip-heart").textContent = "Enter now →";
          }
        });
      }
      flowerHeart.start();
    }, 750);
  });
  function revealGallery() {
    if (revealStarted) return;
    revealStarted = true;
    const cinematic = $("#cinematic-screen");
    const app = $("#app-shell");
    cinematic.classList.add("release-to-gallery");
    app.hidden = false;
    app.classList.add("from-heart");
    activePage = "home";
    renderPage();
    requestAnimationFrame(() => app.classList.add("is-revealed"));
    setTimeout(() => {
      cinematic.hidden = true;
      app.classList.remove("from-heart", "is-revealed");
      flowerHeart?.stop();
      revealStarted = false;
    }, 1150);
  }
  $("#enter-gallery").addEventListener("click", revealGallery);
  $("#skip-heart").addEventListener("click", revealGallery);

  function categoriesForPage() {
    return ["All moments", ...new Set(DEMO.pins.map(pin => pin.category))];
  }
  function visiblePins() {
    const query = searchInput.value.trim().toLowerCase();
    let pins = [...DEMO.pins];
    if (activePage === "saved") pins = pins.filter(pin => saved.has(pin.id));
    if (activePage === "board" && activeBoard) pins = pins.filter(pin => activeBoard.pinIds.includes(pin.id));
    if (["home", "explore"].includes(activePage) && activeCategory !== "All moments") pins = pins.filter(pin => pin.category === activeCategory);
    if (query) pins = pins.filter(pin => [pin.title, pin.description, pin.category, pin.note, ...pin.tags].join(" ").toLowerCase().includes(query));
    return pins;
  }
  function cardMarkup(pin, index) {
    const isSaved = saved.has(pin.id);
    return `<article class="pin-card" data-pin-card="${escapeHtml(pin.id)}" style="animation-delay:${Math.min(index * 24, 240)}ms">
      <button class="pin-image-button" type="button" data-open-pin="${escapeHtml(pin.id)}" aria-label="Open ${escapeHtml(pin.title)}">
        <img class="pin-image" src="${escapeHtml(pin.photo)}" data-fallback="${escapeHtml(pin.fallback || "assets/video-poster.svg")}" alt="${escapeHtml(pin.alt)}" loading="lazy" decoding="async">
        <span class="image-shade"></span><span class="image-category">${escapeHtml(pin.category)}</span>
        ${pin.type === "video" ? '<span class="image-video-badge">▶ VIDEO</span>' : ""}
        <span class="image-save ${isSaved ? "is-saved" : ""}" data-save-pin="${escapeHtml(pin.id)}" role="button" tabindex="0" aria-label="${isSaved ? "Unsave" : "Save"} ${escapeHtml(pin.title)}">${isSaved ? "♥" : "♡"}</span>
      </button>
      <div class="pin-copy"><h3>${escapeHtml(pin.title)}</h3><p>${escapeHtml(pin.description)}</p>
        <div class="pin-copy-meta"><span>${escapeHtml(formatDate(pin.date))}</span><span>${escapeHtml(pin.board)}</span></div></div>
    </article>`;
  }
  function heading(eyebrow, title, subtitle, meta = "") {
    return `<header class="page-heading"><div><p class="eyebrow">${escapeHtml(eyebrow)}</p><h1>${escapeHtml(title)}</h1><p>${escapeHtml(subtitle)}</p></div>${meta ? `<span class="heading-meta">${escapeHtml(meta)}</span>` : ""}</header>`;
  }
  function categoryMarkup() {
    return `<div class="category-row" aria-label="Filter by category">${categoriesForPage().map(category => `<button type="button" class="category-chip ${activeCategory === category ? "is-selected" : ""}" data-category="${escapeHtml(category)}">${escapeHtml(category)}</button>`).join("")}</div>`;
  }
  function galleryMarkup(pins) {
    if (!pins.length) return `<div class="empty-state"><strong>Nothing here just yet.</strong>Try another search or save a few memories.</div>`;
    return `<div class="gallery-grid">${pins.map(cardMarkup).join("")}</div>`;
  }
  function renderBoards() {
    const query = searchInput.value.trim().toLowerCase();
    const boards = DEMO.boards.filter(board => `${board.title} ${board.description}`.toLowerCase().includes(query));
    return `${heading("GATHERED IN LITTLE WORLDS", "Boards", "A few small collections for different kinds of days.", `${DEMO.boards.length} COLLECTIONS`)}
      <div class="board-grid">${boards.map(board => {
        const cover = pinById(board.pinIds[0]);
        return `<button class="board-card" type="button" data-open-board="${escapeHtml(board.id)}"><img src="${escapeHtml(cover.photo)}" data-fallback="${escapeHtml(cover.fallback)}" alt="" loading="lazy"><span class="board-card-copy"><strong>${escapeHtml(board.title)}</strong><small>${escapeHtml(board.description)}</small><em>${board.pinIds.length} memories · Open board →</em></span></button>`;
      }).join("")}</div>${boards.length ? "" : `<div class="empty-state"><strong>No board found.</strong>Try a different search.</div>`}`;
  }
  function renderProfile() {
    const notesCount = DEMO.pins.filter(pin => pin.note).length;
    const matchingPins = visiblePins().slice(0, 9);
    return `${heading("A LITTLE ABOUT THIS SPACE", "Profile", "A tiny archive of what felt worth keeping.")}
      <section class="profile-hero"><div class="profile-avatar-large"><img src="assets/myseum-mark.svg" alt=""></div><div><h2>${escapeHtml(DEMO.recipient)}</h2><p>Collector of flowers, places, songs, and small happy accidents.</p></div><div class="profile-stats"><span class="profile-stat"><strong>${DEMO.pins.length}</strong>memories</span><span class="profile-stat"><strong>${saved.size}</strong>saved</span><span class="profile-stat"><strong>${notesCount}</strong>notes</span></div></section>
      ${heading("A FEW THINGS TO KEEP", "Little favorites", "A selection from the archive.")}${galleryMarkup(matchingPins)}`;
  }
  function renderPage() {
    $$(".nav-item[data-page]").forEach(button => button.classList.toggle("is-active", button.dataset.page === (activePage === "board" ? "boards" : activePage)));
    if (activePage === "boards") {
      pageContent.innerHTML = renderBoards();
      return;
    }
    if (activePage === "profile") {
      pageContent.innerHTML = renderProfile();
      return;
    }
    if (activePage === "board" && activeBoard) {
      const pins = visiblePins();
      pageContent.innerHTML = `<button class="board-back" type="button" data-back-boards>← All boards</button>${heading("A PERSONAL COLLECTION", activeBoard.title, activeBoard.description, `${pins.length} MEMORIES`)}${galleryMarkup(pins)}`;
      return;
    }
    const pins = visiblePins();
    if (activePage === "saved") {
      pageContent.innerHTML = `${heading("KEPT CLOSE", "Saved memories", "Your little shelf of things you never wanted to lose.", `${pins.length} SAVED`)}${galleryMarkup(pins)}`;
      return;
    }
    const isExplore = activePage === "explore";
    const top = isExplore
      ? heading("WANDER A LITTLE", "Explore the archive", "Follow a color, a place, or a feeling.", `${DEMO.pins.length} MOMENTS`)
      : `${heading("A PRIVATE COLLECTION", "Our little archive", "Every good memory deserves a soft place to land.", `${DEMO.pins.length} MOMENTS`)}
         <section class="hero-note"><div class="hero-note-copy"><div class="hero-note-icon">✿</div><div><h2>For the days we want to remember.</h2><p>Small moments, kept somewhere gentle.</p></div></div><div class="hero-note-actions"><button class="button button-quiet" type="button" data-page="boards">Browse boards ↗</button><a class="button button-quiet" href="media-manager.html">Add photos &amp; videos ＋</a></div></section>`;
    pageContent.innerHTML = `${top}${categoryMarkup()}${galleryMarkup(pins)}`;
  }
  function navigate(page) {
    activePage = page;
    activeBoard = null;
    activeCategory = "All moments";
    searchInput.value = "";
    renderPage();
    window.scrollTo({ top: 0, behavior: "smooth" });
  }
  function toggleSaved(id) {
    if (saved.has(id)) {
      saved.delete(id);
      notify("Removed from your saved memories.");
    } else {
      saved.add(id);
      notify("Saved to your little collection.");
    }
    saveSaved();
    if (currentPin?.id === id) updateModalSave();
    renderPage();
  }
  function updateModalSave() {
    const button = $("#modal-save");
    button.textContent = saved.has(currentPin.id) ? "♥ Saved" : "♡ Save";
    button.classList.toggle("is-saved", saved.has(currentPin.id));
  }
  function openPin(id) {
    const pin = pinById(id);
    if (!pin) return;
    currentPin = pin;
    const image = $("#modal-image");
    const video = $("#modal-video");
    image.dataset.fallbackUsed = "";
    image.alt = pin.alt;
    video.pause();
    video.removeAttribute("src");
    video.load();
    if (pin.type === "video" && pin.media) {
      image.hidden = true;
      video.hidden = false;
      video.poster = pin.photo || "assets/video-poster.svg";
      video.src = pin.media;
      video.load();
    } else {
      video.hidden = true;
      video.removeAttribute("poster");
      image.hidden = false;
      image.dataset.fallback = pin.fallback || "assets/video-poster.svg";
      image.src = pin.photo;
    }
    $("#modal-category").textContent = `${pin.category} · ${pin.tags.slice(0, 2).join(" · ")}`;
    $("#modal-title").textContent = pin.title;
    $("#modal-description").textContent = pin.description;
    $("#modal-date").textContent = formatDate(pin.date);
    $("#modal-board").textContent = pin.board;
    $("#modal-note").textContent = `“${pin.note}”`;
    updateModalSave();
    setTrack(pin.trackId, false);
    modal.hidden = false;
    document.body.style.overflow = "hidden";
    $("#modal-close")?.focus();
  }
  function closeModal() {
    modal.hidden = true;
    document.body.style.overflow = "";
    audio.pause();
    const video = $("#modal-video");
    video.pause();
    video.currentTime = 0;
    video.removeAttribute("src");
    video.load();
    currentPin = null;
  }
  function setTrack(id, autoplay) {
    const track = trackById(id);
    currentTrackId = track.id;
    audio.pause();
    audio.src = track.src;
    audio.load();
    $("#track-title").textContent = track.title;
    $("#track-subtitle").textContent = track.artist;
    renderTrackList();
    updateAudioUi();
    if (autoplay) audio.play().catch(() => notify("Tap play once to start the soundtrack."));
  }
  function renderTrackList() {
    $("#track-list").innerHTML = DEMO.tracks.map(track => `<button type="button" class="track-option ${track.id === currentTrackId ? "is-current" : ""}" data-track="${escapeHtml(track.id)}"><span class="track-option-icon">${track.id === currentTrackId ? "♪" : "▶"}</span><span class="track-option-copy"><strong>${escapeHtml(track.title)}</strong><small>${escapeHtml(track.artist)}</small></span><em>Original</em></button>`).join("");
  }
  function updateAudioUi() {
    $("#play-track").textContent = audio.paused ? "▶" : "Ⅱ";
    $("#play-track").setAttribute("aria-label", audio.paused ? "Play soundtrack" : "Pause soundtrack");
    $("#track-time").textContent = `${formatTime(audio.currentTime)} / ${formatTime(audio.duration)}`;
    $("#progress-fill").style.width = audio.duration ? `${Math.min(100, audio.currentTime / audio.duration * 100)}%` : "0%";
  }
  async function sharePin() {
    if (!currentPin) return;
    const shareData = { title: currentPin.title, text: currentPin.description };
    try {
      if (navigator.share) await navigator.share(shareData);
      else if (navigator.clipboard) { await navigator.clipboard.writeText(`${currentPin.title} — ${currentPin.description}`); notify("Memory text copied."); }
      else notify("This is a private local demo memory.");
    } catch (error) { if (error.name !== "AbortError") notify("This is a private local demo memory."); }
  }
  function removeCurrentPin() {
    if (!currentPin || !window.confirm("Remove this memory from your view on this device?")) return;
    const id = currentPin.id;
    DEMO.pins = DEMO.pins.filter(pin => pin.id !== id);
    try {
      const hiddenPins = new Set(loadList("myseum-hidden", []));
      hiddenPins.add(id);
      localStorage.setItem("myseum-hidden", JSON.stringify([...hiddenPins]));
    } catch {}
    saved.delete(id);
    saveSaved();
    DEMO.boards.forEach(board => { board.pinIds = board.pinIds.filter(pinId => pinId !== id); });
    closeModal();
    renderPage();
    notify("Removed from your view on this device.");
  }

  document.addEventListener("click", event => {
    const pageButton = event.target.closest("[data-page]");
    if (pageButton) { event.preventDefault(); navigate(pageButton.dataset.page); return; }
    const saveButton = event.target.closest("[data-save-pin]");
    if (saveButton) { event.preventDefault(); event.stopPropagation(); toggleSaved(saveButton.dataset.savePin); return; }
    const openButton = event.target.closest("[data-open-pin]");
    if (openButton) { openPin(openButton.dataset.openPin); return; }
    const categoryButton = event.target.closest("[data-category]");
    if (categoryButton) { activeCategory = categoryButton.dataset.category; renderPage(); return; }
    const boardButton = event.target.closest("[data-open-board]");
    if (boardButton) {
      activeBoard = DEMO.boards.find(board => board.id === boardButton.dataset.openBoard);
      if (activeBoard) { activePage = "board"; searchInput.value = ""; renderPage(); window.scrollTo({ top: 0, behavior: "smooth" }); }
      return;
    }
    if (event.target.closest("[data-back-boards]")) { navigate("boards"); return; }
    const trackButton = event.target.closest("[data-track]");
    if (trackButton) { setTrack(trackButton.dataset.track, true); return; }
    if (event.target.closest("[data-close-modal]")) closeModal();
  });
  pageContent.addEventListener("keydown", event => {
    const save = event.target.closest("[data-save-pin]");
    if (save && (event.key === "Enter" || event.key === " ")) { event.preventDefault(); toggleSaved(save.dataset.savePin); }
  });
  searchInput.addEventListener("input", renderPage);
  $("#modal-save").addEventListener("click", () => currentPin && toggleSaved(currentPin.id));
  $("#modal-share").addEventListener("click", sharePin);
  $("#modal-delete").addEventListener("click", removeCurrentPin);
  $("#play-track").addEventListener("click", () => {
    if (audio.paused) audio.play().catch(() => notify("Tap play once to start the soundtrack."));
    else audio.pause();
  });
  $("#next-track").addEventListener("click", () => {
    const index = DEMO.tracks.findIndex(track => track.id === currentTrackId);
    setTrack(DEMO.tracks[(index + 1) % DEMO.tracks.length].id, true);
  });
  $("#progress-track").addEventListener("click", event => {
    if (audio.duration) audio.currentTime = (event.offsetX / event.currentTarget.clientWidth) * audio.duration;
  });
  ["timeupdate", "durationchange", "play", "pause", "loadedmetadata"].forEach(name => audio.addEventListener(name, updateAudioUi));
  modal.addEventListener("click", event => { if (event.target === modal) closeModal(); });
  document.addEventListener("keydown", event => { if (event.key === "Escape" && !modal.hidden) closeModal(); });
  document.addEventListener("error", event => {
    const image = event.target;
    if (!(image instanceof HTMLImageElement) || !image.dataset.fallback || image.dataset.fallbackUsed === "yes") return;
    image.dataset.fallbackUsed = "yes";
    image.src = image.dataset.fallback;
  }, true);

  renderTrackList();
  renderPage();
})();
