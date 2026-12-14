// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// chrome://my-details. Values are read from and written to the browser, which
// encrypts them; nothing here is stored by the page itself.

const GROUPS = {
  full_name: 'name', first_name: 'name', middle_name: 'name', last_name: 'name',
  gender: 'personal', date_of_birth: 'personal', father_name: 'personal',
  mother_name: 'personal',
  email: 'address', mobile: 'address', address_line1: 'address',
  address_line2: 'address', city: 'address', district: 'address',
  state: 'address', pin_code: 'address', country: 'address',
  aadhaar: 'ids', pan: 'ids', passport_number: 'ids',
};
const WIDE = new Set(['full_name', 'address_line1', 'address_line2']);
const TYPES = {
  date_of_birth: 'date', email: 'email', mobile: 'tel', pin_code: 'text',
};
const HINTS = {
  mobile: '10-digit mobile number', pin_code: '6 digits', aadhaar: '12 digits',
  pan: 'ABCDE1234F', country: 'India',
};

const $ = (s) => document.querySelector(s);
let fields = [];

function status(text, kind) {
  const el = $('#status');
  el.textContent = text;
  el.className = kind || '';
}

function render(list) {
  fields = list;
  for (const group of document.querySelectorAll('[data-group]')) {
    group.replaceChildren();
  }
  for (const f of list) {
    const wrap = document.createElement('div');
    wrap.className = 'field' + (WIDE.has(f.key) ? ' wide' : '');
    const label = document.createElement('label');
    label.htmlFor = 'f-' + f.key;
    label.textContent = f.label;
    if (f.hidden) {
      const lock = document.createElement('span');
      lock.className = 'lock';
      lock.title = 'Never sent to the AI';
      label.append(lock);
    }
    let input;
    if (f.key === 'gender') {
      input = document.createElement('select');
      for (const v of ['', 'Male', 'Female', 'Other']) {
        const o = document.createElement('option');
        o.value = v;
        o.textContent = v || 'Choose';
        input.append(o);
      }
    } else {
      input = document.createElement('input');
      input.type = TYPES[f.key] || 'text';
      if (HINTS[f.key]) {
        input.placeholder = HINTS[f.key];
      }
      input.spellcheck = false;
    }
    input.id = 'f-' + f.key;
    input.name = f.key;
    input.value = f.value || '';
    wrap.append(label, input);
    document.querySelector(`[data-group="${GROUPS[f.key] || 'personal'}"]`)
        .append(wrap);
  }
}

function collect() {
  const out = {};
  for (const f of fields) {
    out[f.key] = document.getElementById('f-' + f.key).value.trim();
  }
  return out;
}

window.cr = window.cr || {};
window.cr.webUIListenerCallback = (event, payload) => {
  if (event === 'details') {
    if (!payload.ok) {
      status('Your details could not be unlocked on this computer.', 'bad');
    }
    render(payload.fields);
  } else if (event === 'saved') {
    status(payload.ok ? 'Saved. Zep will use these for forms.'
                      : 'Could not save: the system keystore is unavailable.',
           payload.ok ? 'ok' : 'bad');
  }
};

$('#form').addEventListener('submit', (e) => {
  e.preventDefault();
  status('Saving...');
  chrome.send('detailsSave', [collect()]);
});
$('#clear').addEventListener('click', () => {
  for (const f of fields) {
    document.getElementById('f-' + f.key).value = '';
  }
  status('Cleared. Press Save to remove them from this computer.');
});
chrome.send('detailsLoad');
