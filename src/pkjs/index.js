// Pay, phone side: keeps the codes (set up in the settings page) and sends them to the watch.
var payload = require('./payload');
var configPage = require('./config-page');

var STORE = 'pay-codes';
var MAX = 8;

function loadCodes() {
  try {
    var c = JSON.parse(localStorage.getItem(STORE) || '[]');
    return Array.isArray(c) ? c : [];
  } catch (e) {
    return [];
  }
}

function clean(codes) {
  return (Array.isArray(codes) ? codes : []).map(function (c) {
    return {
      type: payload.TYPES[c && c.type] ? c.type : 'url',
      label: String((c && c.label) || '').trim().slice(0, 31),
      value: String((c && c.value) || '').trim().slice(0, 240)
    };
  }).filter(function (c) { return c.value; }).slice(0, MAX);
}

// The count first, then one message per code, each waiting for the watch to take the one before.
function sendCodes(codes) {
  var messages = [{ COUNT: codes.length }].concat(codes.map(function (c, i) {
    return { INDEX: i, LABEL: payload.labelFor(c).slice(0, 31), PAYLOAD: payload.buildPayload(c).slice(0, 250) };
  }));
  var tries = 0;
  (function next(i) {
    if (i >= messages.length) return console.log('Pay: sent ' + codes.length + ' code(s) to the watch');
    Pebble.sendAppMessage(messages[i], function () { tries = 0; next(i + 1); }, function (e) {
      if (++tries > 3) return console.log('Pay: the watch did not take code ' + i + ': ' + JSON.stringify(e));
      setTimeout(function () { next(i); }, 600 * tries);
    });
  })(0);
}

Pebble.addEventListener('ready', function () {
  console.log('Pay: phone side ready');
});

// A fresh install asks for the codes the phone already has.
Pebble.addEventListener('appmessage', function (e) {
  if (e.payload && e.payload.NEED_CODES) {
    var codes = loadCodes();
    if (codes.length) sendCodes(codes);
  }
});

Pebble.addEventListener('showConfiguration', function () {
  // The emulator hands its own return address to the page (?return_to=…); the Pebble app uses pebblejs://close#.
  Pebble.openURL(configPage.pageUrl(loadCodes(), 'pebblejs://close#'));
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e || !e.response) return;                 // closed without saving
  var codes;
  try {
    var r = e.response;
    codes = JSON.parse(/^[\[{]/.test(r) ? r : decodeURIComponent(r));
  } catch (err) {
    return console.log('Pay: settings answer was not readable');
  }
  codes = clean(codes);
  localStorage.setItem(STORE, JSON.stringify(codes));
  sendCodes(codes);
});
