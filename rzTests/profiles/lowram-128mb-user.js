// RetroZilla 128MB Low-RAM Profile (Pentium II / Win95-XP)
// Copy into your RetroZilla profile directory as user.js.

// Disable bfcache (session history decoded DOM/layout retention) to prevent RAM bloat
user_pref("browser.sessionhistory.max_total_viewers", 0);

// Cap in-memory image/page cache to 4MB (4096 KB) and disk cache to 16MB
user_pref("browser.cache.memory.enable", true);
user_pref("browser.cache.memory.capacity", 4096);
user_pref("browser.cache.disk.capacity", 16384);

// Trim Win32 working set on minimize and on tab/window close + throttled idle
user_pref("config.trim_on_minimize", true);
user_pref("memory.trim_on_idle", true);

// Batch initial reflow/paint slightly to reduce GDI thrashing on 66MHz bus / 8MB VRAM
user_pref("nglayout.initialpaint.delay", 150);
user_pref("content.notify.interval", 250000);
user_pref("content.notify.ontimer", true);

// Keep gated hardware/MMX and Win32 scratch-DIB optimizations enabled
user_pref("gfx.mmx.enabled", true);
user_pref("gfx.win32.scratch_dib.enabled", true);

// Reduce unnecessary background network/UI overhead
user_pref("network.prefetch-next", false);
user_pref("browser.chrome.favicons", false);
user_pref("browser.chrome.site_icons", false);
