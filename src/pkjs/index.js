var Clay = require('@rebble/clay');
var clayConfig = require('./config.json');
var customClay = require('./custom-clay.js');
var BUILT_IN_JOKES = require('./jokes.js');

var clay = new Clay(clayConfig, customClay, { autoHandleEvents: false });

function getCustomJokesArray(rawString) {
  if (!rawString) return [];
  return rawString.split('|').map(function(j) { return j.trim(); }).filter(function(j) { return j.length > 0; });
}

function getInt(val, fallback) {
  if (val === undefined || val === null) return fallback;
  var parsed = parseInt(val, 10);
  return isNaN(parsed) ? fallback : parsed;
}

function parseBool(val, fallback) {
  if (val === undefined || val === null) return fallback;
  if (typeof val === 'boolean') return val;
  if (typeof val === 'number') return val !== 0;
  if (typeof val === 'string') {
    var lower = val.toLowerCase().trim();
    if (lower === 'true' || lower === '1') return true;
    if (lower === 'false' || lower === '0') return false;
  }
  return fallback;
}

function normalizeString(str) {
  if (!str) return "";
  var s = str.replace(/[\u2018\u2019]/g, "'")
  .replace(/[\u201C\u201D]/g, '"')
  .replace(/\u2026/g, '...')
  .replace(/\u2013/g, '-')
  .replace(/\u2014/g, '--')
  .replace(/\u00AD/g, '');

  if (s.normalize) {
    s = s.normalize("NFD").replace(/[\u0300-\u036f]/g, "");
  } else {
    var accents = {
      'é':'e', 'è':'e', 'ê':'e', 'ë':'e',
      'á':'a', 'à':'a', 'â':'a', 'ä':'a',
      'í':'i', 'ì':'i', 'î':'i', 'ï':'i',
      'ó':'o', 'ò':'o', 'ô':'o', 'ö':'o',
      'ú':'u', 'ù':'u', 'û':'u', 'ü':'u',
      'ñ':'n', 'ç':'c',
      'É':'E', 'È':'E', 'Ê':'E', 'Ë':'E',
      'Á':'A', 'À':'A', 'Â':'A', 'Ä':'A',
      'Í':'I', 'Ì':'I', 'Î':'I', 'Ï':'I',
      'Ó':'O', 'Ò':'O', 'Ô':'O', 'Ö':'O',
      'Ú':'U', 'Ù':'U', 'Û':'U', 'Ü':'U',
      'Ñ':'N', 'Ç':'C'
    };
    s = s.replace(/[éèêëáàâäíìîïóòôöúùûüñçÉÈÊËÁÀÂÄÍÌÎÏÓÒÔÖÚÙÛÜÑÇ]/g, function(match) {
      return accents[match] || match;
    });
  }

  return s.replace(/[^\x00-\x7F]/g, "");
}

function truncateByBytes(str, maxBytes) {
  if (!str) return "";
  if (unescape(encodeURIComponent(str)).length <= maxBytes) return str;

  var result = "";
  var currentBytes = 0;
  var lastSpaceIdx = -1;

  for (var i = 0; i < str.length; i++) {
    var charLen = unescape(encodeURIComponent(str.charAt(i))).length;
    if (currentBytes + charLen > maxBytes) break;
    result += str.charAt(i);
    currentBytes += charLen;
    if (str.charAt(i) === ' ' || str.charAt(i) === '\n') {
      lastSpaceIdx = result.length - 1;
    }
  }

  if (lastSpaceIdx > 0) {
    result = result.substring(0, lastSpaceIdx);
  }
  return result;
}

function getRosterStats() {
  var customText = localStorage.getItem('CustomJokesText') || "";
  var jokesArray = getCustomJokesArray(customText);
  var modeInt = getInt(localStorage.getItem('CustomJokeMode'), 0);

  var totalCount = 0;
  if (modeInt === 0) totalCount = BUILT_IN_JOKES.length;
  else if (modeInt === 1) totalCount = BUILT_IN_JOKES.length + jokesArray.length;
  else if (modeInt === 2) totalCount = jokesArray.length;

  return {
    mode: modeInt,
    count: totalCount,
    customJokes: jokesArray
  };
}

// Logic matches schedule_next_joke() in dad-jokes.c
function getNextOccurrence(schedMode, dict, fromDate) {
  var target = new Date(fromDate.getTime());

  if (schedMode === 0) {
    target.setHours(getInt(dict.SpecificHour, 12), getInt(dict.SpecificMinute, 0), 0, 0);
    if (target <= fromDate) target.setDate(target.getDate() + 1);
  } else {
    var winStart = getInt(dict.WindowStartHour, 9);
    var winEnd = getInt(dict.WindowEndHour, 17) + 1; // End hour + 1 to include full :59 duration
    if (winEnd <= winStart) winEnd += 24;

    var startB = new Date(target.getTime());
    startB.setHours(winStart, 0, 0, 0);
    var endB = new Date(target.getTime());
    endB.setHours(winEnd, 0, 0, 0);

    if (fromDate >= endB) {
      startB.setDate(startB.getDate() + 1);
      endB.setDate(endB.getDate() + 1);
    } else if (fromDate > startB) {
      startB = new Date(fromDate.getTime());
    }

    var offset = Math.floor(Math.random() * (endB.getTime() - startB.getTime()));
    target = new Date(startB.getTime() + offset);
  }
  return target;
}

function getDeterministicPinId(targetDate) {
  return "dad-joke-pin-" + targetDate.getFullYear() + "-" + (targetDate.getMonth() + 1) + "-" + targetDate.getDate();
}

function pushTimelinePin(pinId, jokeText, targetDate, token) {
  var pin = {
    "id": pinId,
    "time": targetDate.toISOString(),
    "layout": {
      "type": "genericPin",
      "title": "Joke of the Day",
      "subtitle": jokeText,
      "tinyIcon": "system://images/SMILE",
      "body": jokeText
    }
  };

  var request = new XMLHttpRequest();
  request.open('PUT', 'https://timeline-api.rebble.io/v1/user/pins/' + pin.id, true);
  request.setRequestHeader('Content-Type', 'application/json');
  request.setRequestHeader('X-User-Token', token);

  request.onload = function() {
    if (request.status >= 200 && request.status < 300) {
      console.log('Timeline pin scheduled for: ' + targetDate.toString());
    } else {
      console.log('Timeline push failed with status: ' + request.status);
    }
  };

  request.onerror = function() {
    console.log('Timeline push failed due to network error.');
  };

  request.send(JSON.stringify(pin));
}

function deletePin(pinId, token) {
  var request = new XMLHttpRequest();
  request.open('DELETE', 'https://timeline-api.rebble.io/v1/user/pins/' + pinId, true);
  request.setRequestHeader('X-User-Token', token);
  request.onload = function() { console.log('Deleted pin ' + pinId); };
  request.onerror = function() { console.log('Failed to delete pin ' + pinId); };
  request.send();
}

function syncTimelinePins(dict, rosterStats) {
  Pebble.getTimelineToken(function(token) {
    var isTimelineEnabled = parseBool(dict.EnableTimeline !== undefined ? dict.EnableTimeline : localStorage.getItem('EnableTimeline'), true);

    var state = {};
    try {
      state = JSON.parse(localStorage.getItem('timeline-state') || "{}");
    } catch(e) {}

    var currentFp = [
      getInt(dict.ScheduleMode, 0),
                          getInt(dict.SpecificHour, 12),
                          getInt(dict.SpecificMinute, 0),
                          getInt(dict.WindowStartHour, 9),
                          getInt(dict.WindowEndHour, 17),
                          rosterStats.mode,
                          rosterStats.count,
                          'v2'
    ].join('|');

    var now = new Date();
    var newState = {};

    if (!isTimelineEnabled) {
      Object.keys(state).forEach(function(dateStr) {
        deletePin(state[dateStr].id, token);
      });
      localStorage.removeItem('timeline-state');
      return;
    }

    var schedMode = getInt(dict.ScheduleMode, 0);
    var cursorDate = new Date(now.getTime());
    var activePinIds = {};

    for (var dayOffset = 0; dayOffset < 3; dayOffset++) {
      var targetDate = getNextOccurrence(schedMode, dict, cursorDate);
      var dateStr = targetDate.getFullYear() + "-" + (targetDate.getMonth() + 1) + "-" + targetDate.getDate();
      var pinId = getDeterministicPinId(targetDate);

      if (state[dateStr] && state[dateStr].fp === currentFp) {
        newState[dateStr] = state[dateStr];
        activePinIds[pinId] = true;
      } else {
        var useBuiltIn = false;
        if (rosterStats.mode === 0) useBuiltIn = true;
        else if (rosterStats.mode === 2) useBuiltIn = (rosterStats.customJokes.length === 0);
        else useBuiltIn = (rosterStats.customJokes.length === 0) || (Math.random() < 0.5);

        var rawJoke = useBuiltIn
        ? BUILT_IN_JOKES[Math.floor(Math.random() * BUILT_IN_JOKES.length)]
        : rosterStats.customJokes[Math.floor(Math.random() * rosterStats.customJokes.length)];

        var jokeText = truncateByBytes(normalizeString(rawJoke), 480);

        newState[dateStr] = { id: pinId, time: targetDate.toISOString(), joke: jokeText, fp: currentFp };
        pushTimelinePin(pinId, jokeText, targetDate, token);
        activePinIds[pinId] = true;
      }

      cursorDate = new Date(targetDate.getTime());
      cursorDate.setHours(23, 59, 59, 999);
    }

    Object.keys(state).forEach(function(dateStr) {
      var pinId = state[dateStr].id;
      var pinTime = new Date(state[dateStr].time);
      if (pinTime > now && !activePinIds[pinId]) {
        deletePin(pinId, token);
      }
    });

    localStorage.setItem('timeline-state', JSON.stringify(newState));
  }, function(error) {
    console.log('Failed to obtain timeline token: ' + error);
  });
}

function unwrapSettingsDict(rawDict) {
  var dict = {};
  if (!rawDict || typeof rawDict !== 'object') return dict;
  for (var key in rawDict) {
    if (rawDict[key] !== null && typeof rawDict[key] === 'object' && rawDict[key].value !== undefined) {
      dict[key] = rawDict[key].value;
    } else {
      dict[key] = rawDict[key];
    }
  }
  return dict;
}

function loadSavedClaySettings() {
  try {
    return unwrapSettingsDict(JSON.parse(localStorage.getItem('clay-settings') || "{}"));
  } catch (err) {
    return {};
  }
}

function buildSettingsPayload(dict, roster, includeDefaults) {
  var payload = {
    'CustomJokeMode': roster.mode,
    'TotalJokeCount': roster.count,
    'PauseTimeout': 0
  };

  if (includeDefaults || dict.ScheduleMode !== undefined) payload.ScheduleMode = getInt(dict.ScheduleMode, 0);
  if (includeDefaults || dict.SpecificHour !== undefined) payload.SpecificHour = getInt(dict.SpecificHour, 12);
  if (includeDefaults || dict.SpecificMinute !== undefined) payload.SpecificMinute = getInt(dict.SpecificMinute, 0);
  if (includeDefaults || dict.WindowStartHour !== undefined) payload.WindowStartHour = getInt(dict.WindowStartHour, 9);
  if (includeDefaults || dict.WindowEndHour !== undefined) payload.WindowEndHour = getInt(dict.WindowEndHour, 17);
  if (includeDefaults || dict.JokesPerHour !== undefined) payload.JokesPerHour = getInt(dict.JokesPerHour, 1);
  if (includeDefaults || dict.TimeoutSec !== undefined) payload.TimeoutSec = getInt(dict.TimeoutSec, 30);
  if (includeDefaults || dict.AlertStyle !== undefined) payload.AlertStyle = getInt(dict.AlertStyle, 0);
  if (includeDefaults || dict.SoundTune !== undefined) payload.SoundTune = getInt(dict.SoundTune, 1);
  if (includeDefaults || dict.AlertVolume !== undefined) payload.AlertVolume = getInt(dict.AlertVolume, 100);
  if (includeDefaults || dict.FontSize !== undefined) payload.FontSize = getInt(dict.FontSize, 2);

  if (includeDefaults || dict.OverrideVolume !== undefined || localStorage.getItem('OverrideVolume') !== null) {
    var overrideVolumeRaw = dict.OverrideVolume !== undefined ? dict.OverrideVolume : localStorage.getItem('OverrideVolume');
    payload.OverrideVolume = parseBool(overrideVolumeRaw, false) ? 1 : 0;
  }
  if (includeDefaults || dict.DarkMode !== undefined || localStorage.getItem('DarkMode') !== null) {
    var darkModeRaw = dict.DarkMode !== undefined ? dict.DarkMode : localStorage.getItem('DarkMode');
    payload.DarkMode = parseBool(darkModeRaw, false) ? 1 : 0;
  }
  if (includeDefaults || dict.FlickToDismiss !== undefined || localStorage.getItem('FlickToDismiss') !== null) {
    var flickRaw = dict.FlickToDismiss !== undefined ? dict.FlickToDismiss : localStorage.getItem('FlickToDismiss');
    payload.FlickToDismiss = parseBool(flickRaw, true) ? 1 : 0;
  }
  if (includeDefaults || dict.EnableTimeline !== undefined || localStorage.getItem('EnableTimeline') !== null) {
    var timelineRaw = dict.EnableTimeline !== undefined ? dict.EnableTimeline : localStorage.getItem('EnableTimeline');
    payload.EnableTimeline = parseBool(timelineRaw, true) ? 1 : 0;
  }

  return payload;
}

Pebble.addEventListener('ready', function(e) {
  var roster = getRosterStats();
  var dict = loadSavedClaySettings();

  Pebble.sendAppMessage(buildSettingsPayload(dict, roster, false));

  setTimeout(function() {
    syncTimelinePins(dict, roster);
  }, 3000);
});

Pebble.addEventListener('showConfiguration', function(e) {
  var start = Date.now();
  var url;

  try {
    url = clay.generateUrl();
  } catch(err) {
    console.log(new Date().toISOString() + " - Exception generating URL: " + err);
    return;
  }

  var elapsed = Date.now() - start;
  Pebble.openURL(url);

  try {
    Pebble.sendAppMessage({ 'PauseTimeout': 1 }, function() {
      console.log(new Date().toISOString() + " - Timeout pause sent. URL length: " + url.length + ". Built in " + elapsed + "ms.");
    }, function(err) {
      console.log(new Date().toISOString() + " - Failed to send timeout pause. URL length: " + url.length + ". Error: " + JSON.stringify(err));
    });
  } catch(err) {
    console.log(new Date().toISOString() + " - Exception sending timeout pause message: " + err);
  }
});

Pebble.addEventListener('webviewclosed', function(e) {
  if (e && !e.response) {
    Pebble.sendAppMessage({ 'PauseTimeout': 0 });
    return;
  }

  try {
    var decoded = decodeURIComponent(e.response);
    var dict = unwrapSettingsDict(JSON.parse(decoded));

    var jokeMode = dict.CustomJokeMode !== undefined ? dict.CustomJokeMode : (localStorage.getItem('CustomJokeMode') || "0");
    var jokesText = dict.CustomJokesText !== undefined ? dict.CustomJokesText : (localStorage.getItem('CustomJokesText') || "");
    var darkMode = dict.DarkMode !== undefined ? dict.DarkMode : (localStorage.getItem('DarkMode') || "0");
    var flickToDismiss = dict.FlickToDismiss !== undefined ? dict.FlickToDismiss : (localStorage.getItem('FlickToDismiss') || "1");
    var enableTimelineRaw = dict.EnableTimeline !== undefined ? dict.EnableTimeline : (localStorage.getItem('EnableTimeline') || "1");
    var overrideVolumeRaw = dict.OverrideVolume !== undefined ? dict.OverrideVolume : (localStorage.getItem('OverrideVolume') || "0");

    var isTimelineEnabled = parseBool(enableTimelineRaw, true);
    var isVolumeOverridden = parseBool(overrideVolumeRaw, false);

    localStorage.setItem('CustomJokeMode', jokeMode.toString());
    localStorage.setItem('CustomJokesText', jokesText);
    localStorage.setItem('DarkMode', parseBool(darkMode, false).toString());
    localStorage.setItem('FlickToDismiss', parseBool(flickToDismiss, true).toString());
    localStorage.setItem('EnableTimeline', isTimelineEnabled ? "1" : "0");
    localStorage.setItem('OverrideVolume', isVolumeOverridden ? "1" : "0");
    localStorage.setItem('clay-settings', JSON.stringify(dict));

    var roster = getRosterStats();
    var safePayload = buildSettingsPayload(dict, roster, true);

    syncTimelinePins(dict, roster);
    Pebble.sendAppMessage(safePayload);
  } catch (err) {
    console.log('Error parsing configuration response: ' + err);
  }
});

Pebble.addEventListener('appmessage', function(e) {
  if (typeof e.payload.FavouriteJoke !== 'undefined') {
    var newJoke = normalizeString(e.payload.FavouriteJoke.trim());

    if (newJoke) {
      newJoke = newJoke.replace(/\n/g, ' ').replace(/\|/g, '/').trim();
      newJoke = truncateByBytes(newJoke, 480);

      var roster = getRosterStats();
      var isDuplicate = false;

      for (var i = 0; i < roster.customJokes.length; i++) {
        if (roster.customJokes[i].toLowerCase() === newJoke.toLowerCase()) {
          isDuplicate = true;
          break;
        }
      }

      if (!isDuplicate) {
        roster.customJokes.push(newJoke);
        var updatedText = roster.customJokes.join('|');
        localStorage.setItem('CustomJokesText', updatedText);

        var claySettings = {};
        try { claySettings = JSON.parse(localStorage.getItem('clay-settings') || "{}"); } catch(err) {}
        claySettings.CustomJokesText = updatedText;

        if (roster.mode === 0) {
          localStorage.setItem('CustomJokeMode', "1");
          claySettings.CustomJokeMode = "1";
        }

        localStorage.setItem('clay-settings', JSON.stringify(claySettings));
        var freshRoster = getRosterStats();

        Pebble.sendAppMessage({
          'CustomJokeMode': freshRoster.mode,
          'TotalJokeCount': freshRoster.count
        });
      }
    }
  }

  if (typeof e.payload.RequestJokeIdx !== 'undefined') {
    var roster = getRosterStats();
    var idx = e.payload.RequestJokeIdx;
    var jokeToDeliver = "No joke found.";

    if (roster.mode === 0) {
      if (idx < BUILT_IN_JOKES.length) jokeToDeliver = BUILT_IN_JOKES[idx];
    } else if (roster.mode === 1) {
      if (idx < BUILT_IN_JOKES.length) {
        jokeToDeliver = BUILT_IN_JOKES[idx];
      } else if ((idx - BUILT_IN_JOKES.length) < roster.customJokes.length) {
        jokeToDeliver = roster.customJokes[idx - BUILT_IN_JOKES.length];
      }
    } else if (roster.mode === 2) {
      if (idx < roster.customJokes.length) jokeToDeliver = roster.customJokes[idx];
    }

    jokeToDeliver = truncateByBytes(normalizeString(jokeToDeliver), 480);

    Pebble.sendAppMessage({ 'DeliverJokeText': jokeToDeliver });
  }
});
