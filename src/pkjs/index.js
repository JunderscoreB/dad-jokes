var Clay = require('@rebble/clay');
var clayConfig = require('./config.json');
var customClay = require('./custom-clay.js');
var BUILT_IN_JOKES = require('./jokes.js');
var HOLIDAY_JOKES = require('./holiday_jokes.js');

var HOLIDAY_ORDER = [
  'christmas',
  'thanksgiving',
  'halloween',
  'easter',
  'st_patricks',
  'valentines',
  'new_years',
  'star_wars_day',
  'pi_day',
  'fathers_day'
];

var knownJokeIndexCache = null;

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

function sanitizeJokeForCustomList(str) {
  if (!str) return "";
  var cleaned = normalizeString(str)
    .replace(/\\n/g, ' ')
    .replace(/\r?\n/g, ' ')
    .replace(/\|/g, '/')
    .trim();
  return truncateByBytes(cleaned, 480);
}

function normalizeForFavKey(str) {
  return sanitizeJokeForCustomList(str).toLowerCase();
}

function getKnownJokeIndex() {
  if (knownJokeIndexCache) return knownJokeIndexCache;

  var map = {};
  var bitIdx = 0;

  for (var i = 0; i < BUILT_IN_JOKES.length; i++) {
    var bKey = normalizeForFavKey(BUILT_IN_JOKES[i]);
    if (bKey) {
      if (!map[bKey]) map[bKey] = [];
      map[bKey].push(bitIdx);
    }
    bitIdx++;
  }

  for (var h = 0; h < HOLIDAY_ORDER.length; h++) {
    var pool = HOLIDAY_JOKES[HOLIDAY_ORDER[h]] || [];
    for (var j = 0; j < pool.length; j++) {
      var hKey = normalizeForFavKey(pool[j]);
      if (hKey) {
        if (!map[hKey]) map[hKey] = [];
        map[hKey].push(bitIdx);
      }
      bitIdx++;
    }
  }

  knownJokeIndexCache = {
    totalBits: bitIdx,
    map: map
  };
  return knownJokeIndexCache;
}

function isKnownBuiltInOrHolidayJoke(jokeStr) {
  var key = normalizeForFavKey(jokeStr);
  if (!key) return false;
  return Boolean(getKnownJokeIndex().map[key]);
}

function buildFavouriteMask(customJokes) {
  var index = getKnownJokeIndex();
  var byteLen = Math.ceil(index.totalBits / 8);
  var bytes = new Array(byteLen);
  for (var b = 0; b < byteLen; b++) {
    bytes[b] = 0;
  }

  if (!customJokes || customJokes.length === 0) {
    return bytes;
  }

  for (var i = 0; i < customJokes.length; i++) {
    var key = normalizeForFavKey(customJokes[i]);
    var bits = index.map[key];
    if (bits) {
      for (var k = 0; k < bits.length; k++) {
        var idx = bits[k];
        bytes[idx >> 3] |= (1 << (idx & 7));
      }
    }
  }

  return bytes;
}

function sendFavouriteMask(customJokes) {
  var mask = buildFavouriteMask(customJokes);
  Pebble.sendAppMessage({ 'FavouriteMask': mask }, function() {}, function(err) {
    console.log('Failed to send FavouriteMask, retrying once: ' + JSON.stringify(err));
    setTimeout(function() {
      Pebble.sendAppMessage({ 'FavouriteMask': mask });
    }, 500);
  });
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

function packPauseDaysMask(val) {
  if (Array.isArray(val)) {
    var mask = 0;
    for (var i = 0; i < 7 && i < val.length; i++) {
      if (val[i]) mask |= (1 << i);
    }
    return mask;
  }
  if (val !== undefined && val !== null && val !== "") {
    return getInt(val, 62) & 0x7F;
  }
  return 62; // Mon..Fri default
}

function subtractHourRange(ranges, subStart, subEnd) {
  if (subEnd <= subStart) return ranges;
  var out = [];
  for (var i = 0; i < ranges.length; i++) {
    var s = ranges[i][0];
    var e = ranges[i][1];
    if (subEnd <= s || subStart >= e) {
      out.push([s, e]);
    } else {
      if (subStart > s) out.push([s, subStart]);
      if (subEnd < e) out.push([subEnd, e]);
    }
  }
  return out;
}

function getActiveRangesForDay(dayDate, dict) {
  var ws = Math.max(0, Math.min(23, getInt(dict.WindowStartHour, 9)));
  var we = Math.max(0, Math.min(23, getInt(dict.WindowEndHour, 17))) + 1;
  var ranges = (ws < we) ? [[ws, we]] : [[0, we], [ws, 24]];

  var pauseEnabledRaw = dict.PauseEnabled !== undefined ? dict.PauseEnabled : localStorage.getItem('PauseEnabled');
  var pauseEnabled = parseBool(pauseEnabledRaw, false);
  if (pauseEnabled) {
    var mask = packPauseDaysMask(dict.PauseDays !== undefined ? dict.PauseDays : dict.PauseDaysMask);
    var wday = dayDate.getDay(); // 0=Sun..6=Sat
    if ((mask & (1 << wday)) !== 0) {
      var ps = Math.max(0, Math.min(23, getInt(dict.PauseStartHour, 9)));
      var pe = Math.max(0, Math.min(23, getInt(dict.PauseEndHour, 16)));
      if (ps < pe) {
        ranges = subtractHourRange(ranges, ps, pe);
      } else if (ps > pe) {
        if (pe > 0) ranges = subtractHourRange(ranges, 0, pe);
        ranges = subtractHourRange(ranges, ps, 24);
      }
    }
  }
  return ranges;
}

// Logic matches schedule_compute_next_wakeup() in schedule.c
function getNextOccurrence(schedMode, dict, fromDate) {
  var target = new Date(fromDate.getTime());

  if (schedMode === 2) {
    target.setHours(12, 0, 0, 0);
    if (target <= fromDate) target.setDate(target.getDate() + 1);
    return target;
  }

  if (schedMode === 0) {
    var slots = [
      { h: getInt(dict.SpecificHour, 12), m: getInt(dict.SpecificMinute, 0) },
      { h: getInt(dict.SpecificHour2, -1), m: getInt(dict.SpecificMinute2, 0) },
      { h: getInt(dict.SpecificHour3, -1), m: getInt(dict.SpecificMinute3, 0) }
    ];
    var best = null;
    for (var i = 0; i < slots.length; i++) {
      if (slots[i].h < 0 || slots[i].h > 23) continue;
      var cand = new Date(fromDate.getTime());
      cand.setHours(slots[i].h, Math.max(0, Math.min(59, slots[i].m)), 0, 0);
      if (cand <= fromDate) {
        cand.setDate(cand.getDate() + 1);
        cand.setHours(slots[i].h, Math.max(0, Math.min(59, slots[i].m)), 0, 0);
      }
      if (!best || cand < best) best = cand;
    }
    return best || target;
  }

  // Random Window (mode === 1), respecting Pause During Work / School
  for (var dayOffset = 0; dayOffset <= 7; dayOffset++) {
    var dayDate = new Date(fromDate.getFullYear(), fromDate.getMonth(), fromDate.getDate() + dayOffset, 12, 0, 0, 0);
    var ranges = getActiveRangesForDay(dayDate, dict);
    var segs = [];
    var totalMs = 0;

    for (var r = 0; r < ranges.length; r++) {
      var segStart = new Date(dayDate.getFullYear(), dayDate.getMonth(), dayDate.getDate(), ranges[r][0], 0, 0, 0);
      var segEnd = (ranges[r][1] >= 24)
        ? new Date(dayDate.getFullYear(), dayDate.getMonth(), dayDate.getDate() + 1, 0, 0, 0, 0)
        : new Date(dayDate.getFullYear(), dayDate.getMonth(), dayDate.getDate(), ranges[r][1], 0, 0, 0);
      if (segEnd <= fromDate) continue;
      if (segStart < fromDate) segStart = new Date(fromDate.getTime());
      var dur = segEnd.getTime() - segStart.getTime();
      if (dur > 0) {
        segs.push({ start: segStart.getTime(), dur: dur });
        totalMs += dur;
      }
    }

    if (totalMs > 0) {
      var pick = Math.floor(Math.random() * totalMs);
      for (var s = 0; s < segs.length; s++) {
        if (pick < segs[s].dur) {
          return new Date(segs[s].start + pick);
        }
        pick -= segs[s].dur;
      }
    }
  }

  // Fallback if all 7 days are fully paused
  target.setHours(12, 0, 0, 0);
  if (target <= fromDate) target.setDate(target.getDate() + 1);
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

function isLeapYear(year) {
  return (year % 4 === 0 && year % 100 !== 0) || (year % 400 === 0);
}

function dayOfYear(year, month, day) {
  var daysBeforeMonth = [0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334];
  var doy = daysBeforeMonth[month - 1] + day;
  if (month > 2 && isLeapYear(year)) doy += 1;
  return doy;
}

// Mirrors holiday_compute_easter() in src/c/holidays.c
function computeEaster(year) {
  var a = year % 19;
  var b = Math.floor(year / 100);
  var c = year % 100;
  var d = Math.floor(b / 4);
  var e = b % 4;
  var f = Math.floor((b + 8) / 25);
  var g = Math.floor((b - f + 1) / 3);
  var h = (19 * a + b - d - g + 15) % 30;
  var i = Math.floor(c / 4);
  var k = c % 4;
  var l = (32 + 2 * e + 2 * i - h - k) % 7;
  var m = Math.floor((a + 11 * h + 22 * l) / 451);
  var month = Math.floor((h + l - 7 * m + 114) / 31);
  var day = ((h + l - 7 * m + 114) % 31) + 1;
  return { month: month, day: day };
}

// Mirrors holiday_compute_fathers_day() in src/c/holidays.c
function computeFathersDay(year) {
  var june1Dow = new Date(year, 5, 1).getDay();
  var firstSunday = 1 + ((7 - june1Dow) % 7);
  return firstSunday + 14;
}

// Mirrors holiday_get_active_for_date() in src/c/holidays.c
function getActiveHolidayForDate(date) {
  var year = date.getFullYear();
  var month = date.getMonth() + 1;
  var day = date.getDate();

  if (month === 3 && day === 14) return 'pi_day';
  if (month === 5 && day === 4) return 'star_wars_day';

  if (month === 3 && day >= 11 && day <= 17) return 'st_patricks';
  if (month === 2 && day >= 8 && day <= 14) return 'valentines';

  if (month === 3 || month === 4) {
    var easter = computeEaster(year);
    var diff = dayOfYear(year, easter.month, easter.day) - dayOfYear(year, month, day);
    if (diff >= 0 && diff <= 6) return 'easter';
  }

  if (month === 6) {
    var fathersDay = computeFathersDay(year);
    if (day >= fathersDay - 6 && day <= fathersDay) return 'fathers_day';
  }

  if ((month === 12 && day >= 26) || (month === 1 && day <= 3)) return 'new_years';

  if (month === 10) return 'halloween';
  if (month === 11) return 'thanksgiving';
  if (month === 12 && day <= 25) return 'christmas';

  return null;
}

function loadHolidayTimelineDecks() {
  try {
    var parsed = JSON.parse(localStorage.getItem('holiday-timeline-decks') || "{}");
    return (parsed && typeof parsed === 'object') ? parsed : {};
  } catch (e) {
    return {};
  }
}

function drawNextHolidayTimelineJoke(holidayKey, pool, decks) {
  if (!pool || pool.length === 0) return "";

  var entry = decks[holidayKey];
  if (!entry || typeof entry !== 'object') {
    entry = { seen: [], lastIdx: -1 };
  }

  var seenMap = {};
  var validSeen = [];
  if (Array.isArray(entry.seen)) {
    for (var i = 0; i < entry.seen.length; i++) {
      var idx = entry.seen[i];
      if (typeof idx === 'number' && idx >= 0 && idx < pool.length && !seenMap[idx]) {
        seenMap[idx] = true;
        validSeen.push(idx);
      }
    }
  }

  var unseen = [];
  for (var j = 0; j < pool.length; j++) {
    if (!seenMap[j]) {
      unseen.push(j);
    }
  }

  if (unseen.length === 0) {
    validSeen = [];
    for (var k = 0; k < pool.length; k++) {
      if (pool.length > 1 && k === entry.lastIdx) continue;
      unseen.push(k);
    }
  }

  var chosen = unseen[Math.floor(Math.random() * unseen.length)];
  validSeen.push(chosen);
  decks[holidayKey] = { seen: validSeen, lastIdx: chosen };
  return pool[chosen];
}

function syncTimelinePins(dict, rosterStats) {
  Pebble.getTimelineToken(function(token) {
    var isTimelineEnabled = parseBool(dict.EnableTimeline !== undefined ? dict.EnableTimeline : localStorage.getItem('EnableTimeline'), true);
    var isHolidayMode = parseBool(dict.HolidayMode !== undefined ? dict.HolidayMode : localStorage.getItem('HolidayMode'), true);

    var state = {};
    try {
      state = JSON.parse(localStorage.getItem('timeline-state') || "{}");
    } catch(e) {}

    var pauseEnabledFp = parseBool(dict.PauseEnabled !== undefined ? dict.PauseEnabled : localStorage.getItem('PauseEnabled'), false) ? 1 : 0;
    var pauseDaysFp = packPauseDaysMask(dict.PauseDays !== undefined ? dict.PauseDays : dict.PauseDaysMask);

    var currentFp = [
      getInt(dict.ScheduleMode, 0),
                          getInt(dict.SpecificHour, 12),
                          getInt(dict.SpecificMinute, 0),
                          getInt(dict.SpecificHour2, -1),
                          getInt(dict.SpecificMinute2, 0),
                          getInt(dict.SpecificHour3, -1),
                          getInt(dict.SpecificMinute3, 0),
                          getInt(dict.WindowStartHour, 9),
                          getInt(dict.WindowEndHour, 17),
                          pauseEnabledFp,
                          getInt(dict.PauseStartHour, 9),
                          getInt(dict.PauseEndHour, 16),
                          pauseDaysFp,
                          rosterStats.mode,
                          rosterStats.count,
                          isHolidayMode ? 1 : 0,
                          'v4'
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
    var holidayDecks = loadHolidayTimelineDecks();
    var holidayDecksDirty = false;

    for (var dayOffset = 0; dayOffset < 3; dayOffset++) {
      var targetDate = getNextOccurrence(schedMode, dict, cursorDate);
      var dateStr = targetDate.getFullYear() + "-" + (targetDate.getMonth() + 1) + "-" + targetDate.getDate();
      var pinId = getDeterministicPinId(targetDate);

      if (state[dateStr] && state[dateStr].fp === currentFp) {
        newState[dateStr] = state[dateStr];
        activePinIds[pinId] = true;
      } else {
        var activeHoliday = (isHolidayMode && rosterStats.mode !== 2) ? getActiveHolidayForDate(targetDate) : null;
        var holidayPool = (activeHoliday && HOLIDAY_JOKES[activeHoliday]) ? HOLIDAY_JOKES[activeHoliday] : [];
        var rawJoke = "";

        if (holidayPool.length > 0) {
          var useHoliday = (rosterStats.mode === 0) || (rosterStats.customJokes.length === 0) || (Math.random() < 0.5);
          if (useHoliday) {
            rawJoke = drawNextHolidayTimelineJoke(activeHoliday, holidayPool, holidayDecks);
            holidayDecksDirty = true;
          } else {
            rawJoke = rosterStats.customJokes[Math.floor(Math.random() * rosterStats.customJokes.length)];
          }
        } else {
          var useBuiltIn = false;
          if (rosterStats.mode === 0) useBuiltIn = true;
          else if (rosterStats.mode === 2) useBuiltIn = (rosterStats.customJokes.length === 0);
          else useBuiltIn = (rosterStats.customJokes.length === 0) || (Math.random() < 0.5);

          rawJoke = useBuiltIn
            ? BUILT_IN_JOKES[Math.floor(Math.random() * BUILT_IN_JOKES.length)]
            : rosterStats.customJokes[Math.floor(Math.random() * rosterStats.customJokes.length)];
        }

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
    if (holidayDecksDirty) {
      localStorage.setItem('holiday-timeline-decks', JSON.stringify(holidayDecks));
    }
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

var isConfigOpen = false;
var pauseTimeoutRetryTimer = null;

function sendPauseTimeoutWithRetry(retriesLeft) {
  if (!isConfigOpen) return;
  try {
    Pebble.sendAppMessage({ 'PauseTimeout': 1 }, function() {
      console.log(new Date().toISOString() + " - Timeout pause sent.");
    }, function(err) {
      console.log(new Date().toISOString() + " - Failed to send timeout pause: " + JSON.stringify(err));
      if (isConfigOpen && retriesLeft > 0) {
        pauseTimeoutRetryTimer = setTimeout(function() {
          pauseTimeoutRetryTimer = null;
          sendPauseTimeoutWithRetry(retriesLeft - 1);
        }, 500);
      }
    });
  } catch (err) {
    console.log(new Date().toISOString() + " - Exception sending timeout pause message: " + err);
  }
}

function buildSettingsPayload(dict, roster, includeDefaults) {
  var payload = {
    'CustomJokeMode': roster.mode,
    'TotalJokeCount': roster.count,
    'PauseTimeout': isConfigOpen ? 1 : 0
  };

  if (includeDefaults || dict.ScheduleMode !== undefined) payload.ScheduleMode = getInt(dict.ScheduleMode, 0);
  if (includeDefaults || dict.SpecificHour !== undefined) payload.SpecificHour = getInt(dict.SpecificHour, 12);
  if (includeDefaults || dict.SpecificMinute !== undefined) payload.SpecificMinute = getInt(dict.SpecificMinute, 0);
  if (includeDefaults || dict.SpecificHour2 !== undefined) payload.SpecificHour2 = getInt(dict.SpecificHour2, -1);
  if (includeDefaults || dict.SpecificMinute2 !== undefined) payload.SpecificMinute2 = getInt(dict.SpecificMinute2, 0);
  if (includeDefaults || dict.SpecificHour3 !== undefined) payload.SpecificHour3 = getInt(dict.SpecificHour3, -1);
  if (includeDefaults || dict.SpecificMinute3 !== undefined) payload.SpecificMinute3 = getInt(dict.SpecificMinute3, 0);
  if (includeDefaults || dict.WindowStartHour !== undefined) payload.WindowStartHour = getInt(dict.WindowStartHour, 9);
  if (includeDefaults || dict.WindowEndHour !== undefined) payload.WindowEndHour = getInt(dict.WindowEndHour, 17);
  if (includeDefaults || dict.JokesPerHour !== undefined) payload.JokesPerHour = getInt(dict.JokesPerHour, 1);
  if (includeDefaults || dict.PauseEnabled !== undefined || localStorage.getItem('PauseEnabled') !== null) {
    var pauseEnabledRaw = dict.PauseEnabled !== undefined ? dict.PauseEnabled : localStorage.getItem('PauseEnabled');
    payload.PauseEnabled = parseBool(pauseEnabledRaw, false) ? 1 : 0;
  }
  if (includeDefaults || dict.PauseStartHour !== undefined) payload.PauseStartHour = getInt(dict.PauseStartHour, 9);
  if (includeDefaults || dict.PauseEndHour !== undefined) payload.PauseEndHour = getInt(dict.PauseEndHour, 16);
  if (includeDefaults || dict.PauseDays !== undefined || dict.PauseDaysMask !== undefined) {
    payload.PauseDaysMask = packPauseDaysMask(dict.PauseDays !== undefined ? dict.PauseDays : dict.PauseDaysMask);
  }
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
  if (includeDefaults || dict.HolidayMode !== undefined || localStorage.getItem('HolidayMode') !== null) {
    var holidayModeRaw = dict.HolidayMode !== undefined ? dict.HolidayMode : localStorage.getItem('HolidayMode');
    payload.HolidayMode = parseBool(holidayModeRaw, true) ? 1 : 0;
  }
  if (includeDefaults || dict.HolidayJokeLimit !== undefined) {
    payload.HolidayJokeLimit = getInt(dict.HolidayJokeLimit, 0);
  }
  if (includeDefaults || dict.SwipeToZoom !== undefined || localStorage.getItem('SwipeToZoom') !== null) {
    var swipeZoomRaw = dict.SwipeToZoom !== undefined ? dict.SwipeToZoom : localStorage.getItem('SwipeToZoom');
    payload.SwipeToZoom = parseBool(swipeZoomRaw, false) ? 1 : 0;
  }

  return payload;
}

Pebble.addEventListener('ready', function(e) {
  var roster = getRosterStats();
  var dict = loadSavedClaySettings();

  Pebble.sendAppMessage(buildSettingsPayload(dict, roster, false), function() {
    sendFavouriteMask(roster.customJokes);
  }, function() {
    sendFavouriteMask(roster.customJokes);
  });

  setTimeout(function() {
    syncTimelinePins(dict, roster);
  }, 3000);
});

Pebble.addEventListener('showConfiguration', function(e) {
  var start = Date.now();
  var url;

  isConfigOpen = true;
  if (pauseTimeoutRetryTimer) {
    clearTimeout(pauseTimeoutRetryTimer);
    pauseTimeoutRetryTimer = null;
  }

  try {
    url = clay.generateUrl();
  } catch(err) {
    isConfigOpen = false;
    console.log(new Date().toISOString() + " - Exception generating URL: " + err);
    return;
  }

  var elapsed = Date.now() - start;
  console.log(new Date().toISOString() + " - Opening settings. URL length: " + url.length + ". Built in " + elapsed + "ms.");
  sendPauseTimeoutWithRetry(3);
  Pebble.openURL(url);
});

Pebble.addEventListener('webviewclosed', function(e) {
  isConfigOpen = false;
  if (pauseTimeoutRetryTimer) {
    clearTimeout(pauseTimeoutRetryTimer);
    pauseTimeoutRetryTimer = null;
  }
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
    var holidayModeRaw = dict.HolidayMode !== undefined ? dict.HolidayMode : (localStorage.getItem('HolidayMode') || "1");
    var swipeToZoomRaw = dict.SwipeToZoom !== undefined ? dict.SwipeToZoom : (localStorage.getItem('SwipeToZoom') || "0");
    var pauseEnabledRaw = dict.PauseEnabled !== undefined ? dict.PauseEnabled : (localStorage.getItem('PauseEnabled') || "0");

    var isTimelineEnabled = parseBool(enableTimelineRaw, true);
    var isVolumeOverridden = parseBool(overrideVolumeRaw, false);
    var isHolidayModeEnabled = parseBool(holidayModeRaw, true);
    var isSwipeToZoomEnabled = parseBool(swipeToZoomRaw, false);
    var isPauseEnabled = parseBool(pauseEnabledRaw, false);

    localStorage.setItem('CustomJokeMode', jokeMode.toString());
    localStorage.setItem('CustomJokesText', jokesText);
    localStorage.setItem('DarkMode', parseBool(darkMode, false).toString());
    localStorage.setItem('FlickToDismiss', parseBool(flickToDismiss, true).toString());
    localStorage.setItem('EnableTimeline', isTimelineEnabled ? "1" : "0");
    localStorage.setItem('OverrideVolume', isVolumeOverridden ? "1" : "0");
    localStorage.setItem('HolidayMode', isHolidayModeEnabled ? "1" : "0");
    localStorage.setItem('SwipeToZoom', isSwipeToZoomEnabled ? "1" : "0");
    localStorage.setItem('PauseEnabled', isPauseEnabled ? "1" : "0");
    localStorage.setItem('clay-settings', JSON.stringify(dict));

    var roster = getRosterStats();
    var safePayload = buildSettingsPayload(dict, roster, true);

    syncTimelinePins(dict, roster);
    Pebble.sendAppMessage(safePayload, function() {
      sendFavouriteMask(roster.customJokes);
    }, function() {
      sendFavouriteMask(roster.customJokes);
    });
  } catch (err) {
    console.log('Error parsing configuration response: ' + err);
  }
});

Pebble.addEventListener('appmessage', function(e) {
  if (typeof e.payload.FavouriteJoke !== 'undefined') {
    var newJoke = sanitizeJokeForCustomList(e.payload.FavouriteJoke);

    if (!newJoke) {
      Pebble.sendAppMessage({ 'FavouriteResult': 0 });
    } else {
      var newJokeKey = newJoke.toLowerCase();
      var roster = getRosterStats();
      var matchIdx = -1;

      for (var i = 0; i < roster.customJokes.length; i++) {
        if (normalizeForFavKey(roster.customJokes[i]) === newJokeKey) {
          matchIdx = i;
          break;
        }
      }

      if (matchIdx === -1) {
        roster.customJokes.push(newJoke);
        var addedText = roster.customJokes.join('|');
        localStorage.setItem('CustomJokesText', addedText);

        var claySettingsAdd = {};
        try { claySettingsAdd = JSON.parse(localStorage.getItem('clay-settings') || "{}"); } catch(err) {}
        claySettingsAdd.CustomJokesText = addedText;

        if (roster.mode === 0) {
          localStorage.setItem('CustomJokeMode', "1");
          claySettingsAdd.CustomJokeMode = "1";
        }

        localStorage.setItem('clay-settings', JSON.stringify(claySettingsAdd));
        var addedRoster = getRosterStats();

        Pebble.sendAppMessage({
          'FavouriteResult': 1,
          'CustomJokeMode': addedRoster.mode,
          'TotalJokeCount': addedRoster.count,
          'FavouriteMask': buildFavouriteMask(addedRoster.customJokes)
        });
      } else if (isKnownBuiltInOrHolidayJoke(newJoke)) {
        roster.customJokes.splice(matchIdx, 1);
        var removedText = roster.customJokes.join('|');
        localStorage.setItem('CustomJokesText', removedText);

        var claySettingsRem = {};
        try { claySettingsRem = JSON.parse(localStorage.getItem('clay-settings') || "{}"); } catch(err) {}
        claySettingsRem.CustomJokesText = removedText;
        localStorage.setItem('clay-settings', JSON.stringify(claySettingsRem));

        var removedRoster = getRosterStats();

        Pebble.sendAppMessage({
          'FavouriteResult': 2,
          'CustomJokeMode': removedRoster.mode,
          'TotalJokeCount': removedRoster.count,
          'FavouriteMask': buildFavouriteMask(removedRoster.customJokes)
        });
      } else {
        // Truly custom user-entered joke: protect from accidental watch-side deletion
        Pebble.sendAppMessage({
          'FavouriteResult': 3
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
