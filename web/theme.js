// Sets the colour theme before the page is drawn, so a dark page never flashes white.
try {
  const t = localStorage.getItem('rental-theme') || 'system';
  document.documentElement.dataset.theme = t === 'system' ? (matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light') : t;
} catch { /* app.js sets it a moment later */ }
