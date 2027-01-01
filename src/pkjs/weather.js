// Reads the temperature and the condition from the Pebble app's weather plugin and sends them to the watch.
// The plugin reports the current weather when we subscribe, and then only changes. So we
// subscribe again every hour, and the watch hears from us even if nothing changed. It hides
// weather that is 3 hours old.
// The order must match Weather in src/c/face.h
var WEATHER = ['unknown', 'sun', 'moon', 'partly_cloudy', 'cloudy', 'light_rain', 'heavy_rain',
  'light_snow', 'heavy_snow', 'rain_and_snow'];

var MINUTE = 60 * 1000;
var REFRESH_EVERY = 60 * MINUTE;
var REPEAT_AFTER = 50 * MINUTE;     // Shorter, so that each refresh sends again

var subscription = null;
var timer = null;
var latest = null;      // The message for the watch
var sent = null;        // The last one that arrived there
var sentAt = 0;
var isSending = false;

function isSame(a, b) {
  return !!a && !!b && a.TEMPERATURE === b.TEMPERATURE &&
    a.TEMPERATURE_IS_FAHRENHEIT === b.TEMPERATURE_IS_FAHRENHEIT && a.WEATHER === b.WEATHER;
}

function send(triesLeft) {
  if (!latest || isSending || (isSame(latest, sent) && Date.now() - sentAt < REPEAT_AFTER)) {
    return;
  }
  var message = latest;
  isSending = true;
  Pebble.sendAppMessage(message, function() {
    isSending = false;
    sent = message;
    sentAt = Date.now();
    if (!isSame(latest, message)) {
      send(2);      // It changed meanwhile
    }
  }, function() {
    isSending = false;
    if (triesLeft > 0) {
      setTimeout(function() { send(triesLeft - 1); }, MINUTE / 2);
    }
  });
}

function isNight(properties) {
  var sunrise = properties.sunrise && properties.sunrise.timestamp;
  var sunset = properties.sunset && properties.sunset.timestamp;
  var now = Date.now() / 1000;
  return !!sunrise && !!sunset && (now < sunrise.value || now > sunset.value);
}

// Its place in WEATHER, 0 for anything we don't know
function weatherNumber(properties) {
  var code = properties.condition_code && (properties.condition_code.longText || properties.condition_code.shortText);
  code = code && code.text;
  if (isNight(properties)) {
    // No sun at night
    code = code === 'sun' ? 'moon' : code === 'partly_cloudy' ? 'cloudy' : code;
  }
  return Math.max(WEATHER.indexOf(code), 0);
}

function received(update) {
  var here = update.instances && update.instances[0];     // The user's first weather location
  var reading = here && here.properties.temperature && here.properties.temperature.numericValue;
  var isOld = update.validUntilMs && update.validUntilMs < Date.now();
  if (!reading || typeof reading.value !== 'number' || isOld) {
    return;
  }
  latest = {
    TEMPERATURE: Math.round(reading.value),
    TEMPERATURE_IS_FAHRENHEIT: /F/.test(reading.unit) ? 1 : 0,
    WEATHER: weatherNumber(here.properties)
  };
  send(2);
}

function subscribe() {
  if (subscription) {
    subscription.unsubscribe();
  }
  subscription = Pebble.subscribeToSource({
    category: 'weather',
    item: 'location',
    properties: ['temperature', 'condition_code', 'sunrise', 'sunset'],
    onData: received,
    onError: function(error) {
      console.log('No weather: ' + error.code + ' ' + error.message);
    }
  });
}

module.exports.setEnabled = function(isEnabled) {
  if (isEnabled === !!subscription) {
    return;
  }
  if (!isEnabled) {
    clearInterval(timer);
    subscription.unsubscribe();
    subscription = latest = sent = null;
  } else if (Pebble.subscribeToSource) {
    subscribe();
    timer = setInterval(subscribe, REFRESH_EVERY);
  } else {
    console.log('This version of the Pebble app has no weather for watchfaces');
  }
};
