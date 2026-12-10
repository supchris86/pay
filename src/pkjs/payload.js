// What each saved code puts in its QR code. Used on the phone (to send to the watch) and by the settings page (its
// image export and import), so both always agree. Plain ES5 with no outside references: the settings page gets a
// copy of these functions' source.

var TYPES = {
  lightning: { name: 'Lightning', placeholder: 'you@domain.com or LNURL1...' },
  venmo: { name: 'Venmo', placeholder: 'Venmo username' },
  cashapp: { name: 'Cash App', placeholder: '$cashtag' },
  url: { name: 'Other URL', placeholder: 'https://...' }
};

/** The text inside the QR code for one saved code ({ type, label, value }), or '' if there's nothing to show. */
function buildPayload(code) {
  var v = String((code && code.value) || '').replace(/^\s+|\s+$/g, '');
  if (!v) return '';
  switch (code.type) {
    case 'lightning':
      v = v.replace(/^lightning:/i, '');
      // LNURLs and invoices are case-insensitive: upper case lets the QR code use its compact alphanumeric mode.
      if (/^(lnurl|lnbc|lntb|lntbs|lnbcrt)[0-9a-z]+$/i.test(v)) return 'LIGHTNING:' + v.toUpperCase();
      return 'lightning:' + v;
    case 'venmo':
      if (/^https?:\/\//i.test(v)) return v;
      return 'https://venmo.com/u/' + encodeURIComponent(v.replace(/^@/, ''));
    case 'cashapp':
      if (/^https?:\/\//i.test(v)) return v;
      return 'https://cash.app/$' + encodeURIComponent(v.replace(/^\$/, ''));
    default:
      return v;
  }
}

/** The other way: a saved code ({ type, label, value }) from the text read out of a QR code image. */
function codeFromPayload(text) {
  var t = String(text || '').replace(/^\s+|\s+$/g, '');
  var m;
  if (/^lightning:/i.test(t)) return { type: 'lightning', label: '', value: t.replace(/^lightning:/i, '') };
  if (/^(lnurl|lnbc|lntb)[0-9a-z]+$/i.test(t)) return { type: 'lightning', label: '', value: t };
  if (/^[^\s@\/:]+@[^\s@\/:]+\.[a-z]{2,}$/i.test(t)) return { type: 'lightning', label: '', value: t };
  m = /^https?:\/\/(?:www\.|account\.)?venmo\.com\/(?:u\/)?([A-Za-z0-9_-]+)\/?(?:[?#].*)?$/i.exec(t);
  if (m && m[1].toLowerCase() !== 'code') return { type: 'venmo', label: '', value: decodeURIComponent(m[1]) };
  m = /^https?:\/\/(?:www\.)?cash\.app\/\$([A-Za-z0-9_-]+)\/?(?:[?#].*)?$/i.exec(t);
  if (m) return { type: 'cashapp', label: '', value: '$' + m[1] };
  return { type: 'url', label: '', value: t };
}

/** The label shown on the watch: the one typed in, or the type's name. */
function labelFor(code) {
  var l = String((code && code.label) || '').replace(/^\s+|\s+$/g, '');
  return l || (TYPES[code && code.type] || TYPES.url).name;
}

if (typeof module !== 'undefined') {
  module.exports = { TYPES: TYPES, buildPayload: buildPayload, codeFromPayload: codeFromPayload, labelFor: labelFor };
}
