const root = document.documentElement;
document.getElementById('theme').onclick = () => {
  root.dataset.theme = root.dataset.theme === 'dark' ? 'light' : 'dark';
  try { localStorage.setItem('apx-theme', root.dataset.theme); } catch {}
};
for (const button of document.querySelectorAll('[data-copy]')) {
  const status = document.createElement('span');
  status.setAttribute('role','status');
  button.append(status);
  let timer;
  button.onclick = async () => {
    const target = document.getElementById(button.dataset.copy);
    try {
      await navigator.clipboard.writeText(target.value ?? target.textContent);
      status.textContent = 'Copied';
    } catch {
      if (target.select) target.select();
      else window.getSelection().selectAllChildren(target);
      status.textContent = 'Selected • copy manually';
    }
    clearTimeout(timer);
    timer = setTimeout(() => status.textContent = '', 2000);
  };
}
