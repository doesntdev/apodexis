try {
  const theme = localStorage.getItem('apx-theme');
  if (theme === 'dark' || theme === 'light') document.documentElement.dataset.theme = theme;
} catch { /* Continue with the default palette in storage-restricted tabs. */ }
