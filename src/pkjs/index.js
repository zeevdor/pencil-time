var Clay = require('@rebble/clay');
var config = require('./config');
var weather = require('./weather');

// Runs inside the settings page, so it can't use anything from outside. Shows only the settings that
// do something on this watch with the chosen face. The hidden ones keep their values.
function hideUnusedSettings() {
  var clayPage = this;
  clayPage.on(clayPage.EVENTS.AFTER_BUILD, function() {
    var watch = clayPage.meta.activeWatchInfo;
    var isRound2 = !!watch && watch.platform !== 'emery';
    var face = clayPage.getItemByMessageKey('ANALOG');

    function showIf(isUsed, messageKeys) {
      messageKeys.forEach(function(messageKey) {
        var item = clayPage.getItemByMessageKey(messageKey);
        if (isUsed) {
          item.show();
        } else {
          item.hide();
        }
      });
    }

    function update() {
      var isAnalog = face.get() === '1';
      showIf(!isAnalog, ['TIME_FORMAT', 'ICON_POSITION', 'WRITING']);
      showIf(!isAnalog || !isRound2, ['SHOW_BATTERY']);
      showIf(!isRound2, ['SHOW_HEART_RATE', 'AGE']);    // The Round 2 has no sensor
    }

    face.on('change', update);
    update();
  });
}

// Shows the settings page and sends the choices to the watch
var clay = new Clay(config, hideUnusedSettings);

function isWeatherShown() {
  try {
    var settings = JSON.parse(localStorage.getItem('clay-settings'));
    return !!settings.SHOW_WEATHER;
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
