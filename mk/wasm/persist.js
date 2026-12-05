// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// --pre-js: /persist is an IndexedDB-backed mount (Emscripten IDBFS) that
// holds xanatoo's config, state and user-data directories (platform.cpp).
// It is loaded before main() runs and written back every few seconds and
// when the page is hidden (IDBFS copies only files whose mtime changed).
// Not autoPersist: that writes back even when loading failed, and a write
// back mirrors the mount, so it would delete the stored files. Without
// IndexedDB (some private windows) nothing survives a reload.
(function () {
  var kDir = '/persist';
  var kEveryMs = 5000;
  function setup() {
    try { FS.mkdir(kDir); } catch (e) {}
    try {
      FS.mount(IDBFS, {}, kDir);
    } catch (e) {
      console.warn('xanatoo: no IndexedDB storage:', e);
      return;
    }
    var mount = FS.lookupPath(kDir).node.mount;
    var loaded = false;
    function persist() { if (loaded) IDBFS.queuePersist(mount); }
    addRunDependency('xanatoo-persist');
    FS.syncfs(true, function (err) {
      if (err) console.warn('xanatoo: IndexedDB storage unavailable:', err);
      else loaded = true;
      removeRunDependency('xanatoo-persist');
    });
    setInterval(persist, kEveryMs);
    addEventListener('pagehide', persist);
    document.addEventListener('visibilitychange', function () {
      if (document.visibilityState === 'hidden') persist();
    });
    // Ask the browser not to evict the store under storage pressure.
    if (navigator.storage && navigator.storage.persist)
      navigator.storage.persist().catch(function () {});
  }
  if (!Module.preRun) Module.preRun = [];
  else if (typeof Module.preRun === 'function') Module.preRun = [Module.preRun];
  Module.preRun.push(setup);
})();
