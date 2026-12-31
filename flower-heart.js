/*
 * Playback controller for assets/flower-heart.webp.
 * The 10-second animation is rendered from the project-local working copy of
 * the user's original flower_heart.py. It is not a generic replacement.
 */
(() => {
  "use strict";
  const ANIMATION = "assets/flower-heart.webp";
  const POSTER = "assets/flower-heart-poster.webp";
  const DURATION_MS = 10080;
  const FLOWER_COUNT = 5736;

  function create(image, callbacks = {}) {
    let running = false;
    let completed = false;
    let startedAt = 0;
    let frame = 0;
    let decodeToken = 0;

    function stop() {
      running = false;
      if (frame) cancelAnimationFrame(frame);
      image.src = POSTER;
    }
    function finish() {
      if (completed) return;
      completed = true;
      running = false;
      if (frame) cancelAnimationFrame(frame);
      image.src = POSTER;
      callbacks.onProgress?.(1, FLOWER_COUNT);
      callbacks.onComplete?.(FLOWER_COUNT);
    }
    function tick(now) {
      if (!running) return;
      const progress = Math.min(1, (now - startedAt) / DURATION_MS);
      callbacks.onProgress?.(progress, FLOWER_COUNT);
      if (progress >= 1) {
        finish();
        return;
      }
      frame = requestAnimationFrame(tick);
    }
    function start() {
      if (running) return;
      running = true;
      completed = false;
      const token = ++decodeToken;
      image.src = ANIMATION;
      const beginClock = () => {
        if (!running || token !== decodeToken) return;
        startedAt = performance.now();
        callbacks.onProgress?.(0, FLOWER_COUNT);
        frame = requestAnimationFrame(tick);
      };
      if (typeof image.decode === "function") image.decode().then(beginClock).catch(beginClock);
      else beginClock();
    }
    return { start, stop, finish };
  }

  window.FlowerHeart = { FLOWER_COUNT, create };
})();