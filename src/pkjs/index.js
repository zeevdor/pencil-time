var Clay = require('@rebble/clay');
var config = require('./config');
var weather = require('./weather');

// Runs inside the settings page: only the Pebble Time 2 shows the heart rate,
// so other watches don't get the switch
function hideHeartRateSwitch() {
  var clayPage = this;
  clayPage.on(clayPage.EVENTS.AFTER_BUILD, function() {
    var watch = clayPage.meta.activeWatchInfo;
    if (watch && watch.platform !== 'emery') {
      clayPage.getItemByMessageKey('SHOW_HEART_RATE').hide();
    }
  });
}

// Shows the settings page and sends the choices to the watch
var clay = new Clay(config, hideHeartRateSwitch);

function isWeatherShown() {
  try {
    return !!JSON.parse(localStorage.getItem('clay-settings')).SHOW_WEATHER;
  } catch (e) {
    return false;   // Nothing is saved yet
  }
}

function update() {
  weather.setEnabled(isWeatherShown());
}

Pebble.addEventListener('ready', update);
// Clay's own listener was added first, so the new choices are already saved
Pebble.addEventListener('webviewclosed', update);
