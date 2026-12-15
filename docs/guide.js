(() => {
  const input = document.getElementById('query');
  const menu = document.getElementById('chapters');
  const toggle = document.getElementById('toggle');
  const panel = document.getElementById('matches');
  const list = panel.lastElementChild;
  const status = panel.firstElementChild;
  let index;
  const close = () => { panel.hidden = true; };
  function menuState(open) {
    menu.classList.toggle('open', open);
    toggle.setAttribute('aria-expanded', open);
  }
  toggle.onclick = () => { close(); menuState(!menu.classList.contains('open')); };
  document.documentElement.classList.add('enhanced');
  const active = menu.querySelector('[aria-current]');
  if (active.offsetTop > menu.clientHeight) menu.scrollTop = active.offsetTop - menu.clientHeight/2;
  async function search() {
    const query = input.value.toLowerCase().trim();
    if (!query) return close();
    panel.hidden = false;
    list.replaceChildren();
    status.textContent = 'Searching…';
    panel.scrollTop = 0;
    try {
      index ??= fetch('/spec/search.json?v=3').then(res => {
        if (!res.ok) throw new Error('Missing index');
        return res.json();
      });
      const rows = await index;
      if (panel.hidden || query !== input.value.toLowerCase().trim()) return;
      const scored = [];
      const words = query.split(/\s+/);
      for (const [name, href, group, text] of rows) {
        const title = name.toLowerCase();
        const haystack = `${title} ${group} ${text}`.toLowerCase();
        if (!words.every(word => haystack.includes(word))) continue;
        const score = title === query || text.includes(`Short name: ${query}.`) ? 0 : title.startsWith(query) ? 1 : title.includes(query) ? 2 : 3;
        scored.push({ name, href, group, score });
      }
      scored.sort((a,b) => a.score - b.score || a.name.localeCompare(b.name));
      status.textContent = scored.length ? `${scored.length} result${scored.length === 1 ? '' : 's'}` : 'No matches. Try “array” or “JSON”.';
      const items = document.createDocumentFragment();
      for (const {name,href,group} of scored) {
        const a = document.createElement('a');
        const small = document.createElement('small');
        a.href = href;
        a.textContent = name;
        small.textContent = group;
        a.append(small);
        items.append(a);
      }
      list.replaceChildren(items);
    } catch {
      index = null;
      status.textContent = 'Search unavailable. Browse the chapters or try again.';
    }
  }
  input.oninput = input.onfocus = search;
  input.onclick = () => { if (panel.hidden) search(); };
  list.onclick = close;
  document.addEventListener('click', event => { if (!event.target.closest('.find')) close(); });
  document.addEventListener('focusin', event => { if (!event.target.closest('.find')) close(); });
  document.addEventListener('keydown', event => {
    if (event.key === '/' && event.target !== input && !event.ctrlKey && !event.altKey && !event.metaKey) {
      event.preventDefault(); input.focus(); input.select();
    }
    if (event.key === 'Escape') {
      if (!panel.hidden) { event.preventDefault(); input.focus(); close(); }
      else if (menu.classList.contains('open')) { menuState(false); toggle.focus(); }
    }
    if (panel.hidden) return;
    if (event.target === input && event.key === 'Enter') { event.preventDefault(); list.firstElementChild?.click(); }
    if (event.key === 'ArrowDown' || event.key === 'ArrowUp') {
      event.preventDefault();
      if (event.target === input) list.firstElementChild?.focus();
      else if (event.key === 'ArrowDown') event.target.nextElementSibling?.focus();
      else (event.target.previousElementSibling || input).focus();
    }
  });
})();
