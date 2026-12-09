// chrome://welcome: five steps and a done screen, one at a time. The page only
// ASKS the browser to change things (chrome.send); the browser answers with the
// whole state ('state' listener), so what the page shows is always what is
// really set, including changes made in the dialogs it opens.
//
// No markup is built from strings: the page runs under Trusted Types, and the
// only text that comes from outside it (workspace and search engine names) is
// set with textContent.

import {startSky} from './aurora.js';

const LAST = 5;  // the done screen is LAST + 1
const $ = (selector, root = document) => root.querySelector(selector);
const $$ = (selector, root = document) => [...root.querySelectorAll(selector)];

let step = 1;
let scheme = 'system';
const dark = matchMedia('(prefers-color-scheme: dark)');

function send(name, args = []) {
  chrome.send(name, args);
}

// The browser's FireWebUIListener lands here.
window.cr = {
  webUIListenerCallback(name, data) {
    if (name === 'state') apply(data);
  },
};

// ---------------------------------------------------------------- theme

function paintTheme() {
  const isDark = scheme === 'dark' || (scheme === 'system' && dark.matches);
  document.documentElement.dataset.theme = isDark ? 'dark' : 'light';
}
dark.addEventListener('change', paintTheme);

// ---------------------------------------------------------------- steps

function show(next, {push = true} = {}) {
  next = Math.max(1, Math.min(LAST + 1, next));
  const backwards = next < step;
  step = next;
  for (const section of $$('.step')) {
    const on = Number(section.dataset.step) === step;
    section.hidden = !on;
    if (on) {
      section.classList.toggle('back', backwards);
      // restart the rise
      section.style.animation = 'none';
      void section.offsetWidth;
      section.style.animation = '';
    }
  }
  for (const li of $$('.progress li')) {
    const n = Number(li.dataset.for);
    li.classList.toggle('now', n === step);
    li.classList.toggle('done', n < step);
    if (n === step) li.setAttribute('aria-current', 'step');
    else li.removeAttribute('aria-current');
  }
  $('.progress').hidden = step > LAST;
  $('#skip').hidden = step > LAST;
  $('#nav').hidden = step === 1 || step > LAST;
  $('#next').firstChild.textContent = step === LAST ? 'Finish' : 'Continue';
  if (push) history.pushState({step}, '', `#${step}`);
  window.scrollTo({top: 0, behavior: 'instant'});
  // keyboard users land on the new step's heading
  const heading = $(`.step[data-step="${step}"] h1, .step[data-step="${step}"] h2`);
  if (heading) {
    heading.tabIndex = -1;
    heading.focus({preventScroll: true});
  }
}

window.addEventListener('popstate', (e) => {
  show((e.state && e.state.step) || 1, {push: false});
});

// ---------------------------------------------------------------- state in

function setChecked(group, value) {
  for (const choice of $$(`[data-group="${group}"] .choice`)) {
    choice.setAttribute('aria-checked', String(choice.dataset.value === value));
    choice.tabIndex = choice.dataset.value === value ? 0 : -1;
  }
}

function setSwitch(key, on) {
  const sw = $(`.switch[data-key="${key}"]`);
  if (sw) sw.setAttribute('aria-checked', String(!!on));
}

const ACCESS_TEXT = {
  builtin: "Ready. Zep is using this build's built-in access.",
  own: 'Ready. Zep is using your own key.',
  none: 'No key yet. Zep can browse with you, but it cannot do tasks until you add one.',
};

const DEFAULT_TEXT = {
  yes: 'Zephyrus is your default browser.',
  no: 'Zephyrus is not your default browser yet.',
  unknown: 'Windows did not say which browser is the default.',
  checking: 'Checking...',
};

function apply(s) {
  scheme = s.scheme;
  paintTheme();

  setChecked('look', s.look);
  setChecked('scheme', s.scheme);
  setSwitch('showZep', s.showZep);
  setSwitch('adblock', s.adblock);
  setSwitch('popups', s.popups);

  // Zep's brain: the two cards only when this build carries its own access.
  $('#access-choice').hidden = !s.bundled;
  setChecked('access', s.useProvided ? 'builtin' : 'own');
  $('#access-text').textContent = ACCESS_TEXT[s.access] || ACCESS_TEXT.none;
  $('#access-status').classList.toggle('ok', s.access !== 'none');
  $('#key-button').textContent =
      s.access === 'own' || s.bundled ? 'Add or change my key' : 'Add my key';

  // Workspaces
  const list = $('#spaces');
  list.replaceChildren(...(s.workspaces || []).map((space) => {
    const li = document.createElement('li');
    li.className = 'chip';
    const dot = document.createElement('i');
    if (/^#[0-9a-f]{6}$/i.test(space.color)) dot.style.background = space.color;
    li.append(dot, document.createTextNode(space.name));
    return li;
  }));
  $('#new-space').hidden = !s.hasWorkspaces;
  $('#no-spaces').hidden = s.hasWorkspaces;

  // Search, bookmarks, default browser
  $('#search-line').textContent =
      s.search ? `You search with ${s.search}.` : 'No search engine is set.';
  if (s.importStatus) $('#import-line').textContent = s.importStatus;
  $('#import').disabled = s.importBusy || s.importDone;
  $('#default-line').textContent = DEFAULT_TEXT[s.defaultBrowser] || DEFAULT_TEXT.unknown;
  $('#make-default').hidden = s.defaultBrowser === 'yes';
}

// ---------------------------------------------------------------- input

for (const group of $$('[data-group]')) {
  const name = group.dataset.group;
  const pick = (choice) => {
    setChecked(name, choice.dataset.value);
    if (name === 'access') {
      send('welcomeSet', ['useProvided', choice.dataset.value === 'builtin']);
    } else {
      if (name === 'scheme') {
        scheme = choice.dataset.value;
        paintTheme();
      }
      send('welcomeSet', [name, choice.dataset.value]);
    }
  };
  for (const choice of $$('.choice', group)) {
    choice.addEventListener('click', () => pick(choice));
  }
  // arrow keys move within a radio group, as they do everywhere else
  group.addEventListener('keydown', (e) => {
    const keys = {ArrowRight: 1, ArrowDown: 1, ArrowLeft: -1, ArrowUp: -1};
    if (!(e.key in keys)) return;
    e.preventDefault();
    const choices = $$('.choice', group);
    const at = choices.indexOf(document.activeElement);
    const next = choices[(at + keys[e.key] + choices.length) % choices.length];
    next.focus();
    pick(next);
  });
}

for (const sw of $$('.switch')) {
  sw.addEventListener('click', () => {
    const on = sw.getAttribute('aria-checked') !== 'true';
    sw.setAttribute('aria-checked', String(on));
    send('welcomeSet', [sw.dataset.key, on]);
  });
}

for (const button of $$('[data-open]')) {
  button.addEventListener('click', () => send('welcomeOpen', [button.dataset.open]));
}
$('#new-space').addEventListener('click', () => send('welcomeOpen', ['workspace']));
$('#import').addEventListener('click', () => send('welcomeImport'));
$('#make-default').addEventListener('click', () => send('welcomeMakeDefault'));

for (const b of $$('[data-next]')) b.addEventListener('click', () => show(step + 1));
for (const b of $$('[data-skip]')) b.addEventListener('click', () => send('welcomeFinish', ['skip']));
$('#skip').addEventListener('click', () => send('welcomeFinish', ['skip']));
$('#next').addEventListener('click', () => show(step + 1));
$('#back').addEventListener('click', () => show(step - 1));
$('#finish').addEventListener('click', () => send('welcomeFinish', ['finish']));

// A dialog the page opened has closed, or Settings changed elsewhere.
window.addEventListener('focus', () => send('welcomeRefresh'));

// ---------------------------------------------------------------- start

paintTheme();
const fromHash = Number(location.hash.slice(1));
step = fromHash >= 1 && fromHash <= LAST + 1 ? fromHash : 1;
history.replaceState({step}, '', `#${step}`);
show(step, {push: false});
send('welcomeReady');
startSky($('#sky'));
