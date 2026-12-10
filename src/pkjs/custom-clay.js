module.exports = function(minified) {
  var clayConfig = this;

  function getSpeakerSupport() {
    var platform = clayConfig.meta.activeWatchInfo ? clayConfig.meta.activeWatchInfo.platform : 'unknown';
    if (!platform || platform === 'unknown') return 'unknown';
    return (platform === 'emery') ? 'speaker' : 'no_speaker';
  }

  function getTouchSupport() {
    var platform = clayConfig.meta.activeWatchInfo ? clayConfig.meta.activeWatchInfo.platform : 'unknown';
    if (!platform || platform === 'unknown') return 'unknown';
    return (platform === 'emery' || platform === 'gabbro') ? 'touch' : 'no_touch';
  }

  function toggleTouchSettings() {
    var swipeZoomItem = clayConfig.getItemByMessageKey('SwipeToZoom');
    if (!swipeZoomItem) return;
    if (getTouchSupport() === 'no_touch') {
      swipeZoomItem.hide();
    } else {
      swipeZoomItem.show();
    }
  }

  function toggleScheduleSettings() {
    var modeItem = clayConfig.getItemByMessageKey('ScheduleMode');
    var mode = modeItem ? modeItem.get() : "0";
    var specHour = clayConfig.getItemByMessageKey('SpecificHour');
    var specMinute = clayConfig.getItemByMessageKey('SpecificMinute');
    var specHour2 = clayConfig.getItemByMessageKey('SpecificHour2');
    var specMinute2 = clayConfig.getItemByMessageKey('SpecificMinute2');
    var specHour3 = clayConfig.getItemByMessageKey('SpecificHour3');
    var specMinute3 = clayConfig.getItemByMessageKey('SpecificMinute3');
    var winStart = clayConfig.getItemByMessageKey('WindowStartHour');
    var winEnd = clayConfig.getItemByMessageKey('WindowEndHour');
    var jokesPerHour = clayConfig.getItemByMessageKey('JokesPerHour');
    var pauseEnabled = clayConfig.getItemByMessageKey('PauseEnabled');
    var pauseStart = clayConfig.getItemByMessageKey('PauseStartHour');
    var pauseEnd = clayConfig.getItemByMessageKey('PauseEndHour');
    var pauseDays = clayConfig.getItemByMessageKey('PauseDays');

    if (mode === "0") {
      var hasTime2 = specHour2 && String(specHour2.get()) !== "-1";
      var hasTime3 = specHour3 && String(specHour3.get()) !== "-1";

      if (specHour) specHour.show();
      if (specMinute) specMinute.show();
      if (specHour2) specHour2.show();
      if (specMinute2) {
        if (hasTime2) specMinute2.show();
        else specMinute2.hide();
      }
      if (specHour3) {
        if (hasTime2 || hasTime3) specHour3.show();
        else specHour3.hide();
      }
      if (specMinute3) {
        if (hasTime3) specMinute3.show();
        else specMinute3.hide();
      }

      if (winStart) winStart.hide();
      if (winEnd) winEnd.hide();
      if (jokesPerHour) jokesPerHour.hide();
      if (pauseEnabled) pauseEnabled.hide();
      if (pauseStart) pauseStart.hide();
      if (pauseEnd) pauseEnd.hide();
      if (pauseDays) pauseDays.hide();
    } else if (mode === "1") {
      var isPauseOn = pauseEnabled && (pauseEnabled.get() === true || pauseEnabled.get() === "1" || pauseEnabled.get() === 1);

      if (specHour) specHour.hide();
      if (specMinute) specMinute.hide();
      if (specHour2) specHour2.hide();
      if (specMinute2) specMinute2.hide();
      if (specHour3) specHour3.hide();
      if (specMinute3) specMinute3.hide();

      if (winStart) winStart.show();
      if (winEnd) winEnd.show();
      if (jokesPerHour) jokesPerHour.show();
      if (pauseEnabled) pauseEnabled.show();
      if (pauseStart) {
        if (isPauseOn) pauseStart.show();
        else pauseStart.hide();
      }
      if (pauseEnd) {
        if (isPauseOn) pauseEnd.show();
        else pauseEnd.hide();
      }
      if (pauseDays) {
        if (isPauseOn) pauseDays.show();
        else pauseDays.hide();
      }
    } else {
      if (specHour) specHour.hide();
      if (specMinute) specMinute.hide();
      if (specHour2) specHour2.hide();
      if (specMinute2) specMinute2.hide();
      if (specHour3) specHour3.hide();
      if (specMinute3) specMinute3.hide();
      if (winStart) winStart.hide();
      if (winEnd) winEnd.hide();
      if (jokesPerHour) jokesPerHour.hide();
      if (pauseEnabled) pauseEnabled.hide();
      if (pauseStart) pauseStart.hide();
      if (pauseEnd) pauseEnd.hide();
      if (pauseDays) pauseDays.hide();
    }
  }

  function setupAlertOptions() {
    var support = getSpeakerSupport();

    // Only aggressively mutate the alert style dropdown if we positively know the watch lacks a speaker.
    if (support !== 'no_speaker') return;

    var alertStyleItem = clayConfig.getItemByMessageKey('AlertStyle');
    if (!alertStyleItem) return;

    var selectEl = alertStyleItem.$element && alertStyleItem.$element[0]
    ? alertStyleItem.$element[0].querySelector('select')
    : document.querySelector('select[name="AlertStyle"]');

    if (selectEl) {
      var soundOnlyOpt = selectEl.querySelector('option[value="1"]');
      var vibeSoundOpt = selectEl.querySelector('option[value="2"]');
      var vibeOnlyOpt = selectEl.querySelector('option[value="0"]');

      if (soundOnlyOpt && soundOnlyOpt.parentNode) soundOnlyOpt.parentNode.removeChild(soundOnlyOpt);
      if (vibeSoundOpt && vibeSoundOpt.parentNode) vibeSoundOpt.parentNode.removeChild(vibeSoundOpt);
      if (vibeOnlyOpt) vibeOnlyOpt.textContent = 'Vibration';

      var currentVal = alertStyleItem.get();
      if (currentVal === "1" || currentVal === "2") {
        alertStyleItem.set("0");
      }
    }
  }

  function toggleAudioSettings() {
    var support = getSpeakerSupport();
    var alertStyleItem = clayConfig.getItemByMessageKey('AlertStyle');
    var soundTune = clayConfig.getItemByMessageKey('SoundTune');
    var overrideVolume = clayConfig.getItemByMessageKey('OverrideVolume');
    var alertVolume = clayConfig.getItemByMessageKey('AlertVolume');

    if (support === 'no_speaker') {
      if (soundTune) soundTune.hide();
      if (overrideVolume) overrideVolume.hide();
      if (alertVolume) alertVolume.hide();
      return;
    }

    if (alertStyleItem) {
      var alertStyle = alertStyleItem.get();

      if (alertStyle === "1" || alertStyle === "2") {
        if (soundTune) soundTune.show();
        if (overrideVolume) overrideVolume.show();

        var isOverrideEnabled = overrideVolume && (overrideVolume.get() === true || overrideVolume.get() === "1" || overrideVolume.get() === 1);

        if (isOverrideEnabled) {
          if (alertVolume) alertVolume.show();
        } else {
          if (alertVolume) alertVolume.hide();
        }

      } else {
        if (soundTune) soundTune.hide();
        if (overrideVolume) overrideVolume.hide();
        if (alertVolume) alertVolume.hide();
      }
    }
  }

  var HOLIDAY_TUNE_MAP = {
    christmas: ['9', '10', '11'],
    halloween: ['12', '13'],
    thanksgiving: ['14'],
    new_years: ['15'],
    star_wars_day: ['16']
  };
  var cachedSoundOptions = null;
  var cachedHolidayLimitOptions = null;

  function getActiveSongHoliday() {
    var now = new Date();
    var month = now.getMonth() + 1;
    var day = now.getDate();

    if (month === 5 && day === 4) return 'star_wars_day';
    if ((month === 12 && day >= 26) || (month === 1 && day <= 3)) return 'new_years';
    if (month === 10) return 'halloween';
    if (month === 11) return 'thanksgiving';
    if (month === 12 && day <= 25) return 'christmas';
    return null;
  }

  function updateHolidayTuneOptions() {
    var soundTuneItem = clayConfig.getItemByMessageKey('SoundTune');
    if (!soundTuneItem) return;

    var selectEl = soundTuneItem.$element && soundTuneItem.$element[0]
      ? soundTuneItem.$element[0].querySelector('select')
      : document.querySelector('select[name="SoundTune"]');
    if (!selectEl) return;

    if (!cachedSoundOptions) {
      cachedSoundOptions = [];
      var opts = selectEl.querySelectorAll('option');
      for (var i = 0; i < opts.length; i++) {
        cachedSoundOptions.push(opts[i].cloneNode(true));
      }
    }

    var customModeItem = clayConfig.getItemByMessageKey('CustomJokeMode');
    var holidayItem = clayConfig.getItemByMessageKey('HolidayMode');
    var isCustomOnly = customModeItem && customModeItem.get() === "2";
    var isHolidayEnabled = !holidayItem || (holidayItem.get() === true || holidayItem.get() === "1" || holidayItem.get() === 1);

    var activeHoliday = (!isCustomOnly && isHolidayEnabled) ? getActiveSongHoliday() : null;
    var allowedHolidayVals = activeHoliday ? (HOLIDAY_TUNE_MAP[activeHoliday] || []) : [];

    var currentVal = String(soundTuneItem.get());
    var currentStillAllowed = false;

    while (selectEl.firstChild) {
      selectEl.removeChild(selectEl.firstChild);
    }

    for (var j = 0; j < cachedSoundOptions.length; j++) {
      var opt = cachedSoundOptions[j];
      var valNum = parseInt(opt.value, 10);
      var isStandard = valNum <= 8;
      var isAllowedHoliday = allowedHolidayVals.indexOf(opt.value) !== -1;

      if (isStandard || isAllowedHoliday) {
        selectEl.appendChild(opt.cloneNode(true));
        if (opt.value === currentVal) {
          currentStillAllowed = true;
        }
      }
    }

    if (currentStillAllowed) {
      selectEl.value = currentVal;
    } else {
      soundTuneItem.set("8");
    }
  }

  function updateHolidayLimitOptions() {
    var limitItem = clayConfig.getItemByMessageKey('HolidayJokeLimit');
    if (!limitItem) return;

    var selectEl = limitItem.$element && limitItem.$element[0]
      ? limitItem.$element[0].querySelector('select')
      : document.querySelector('select[name="HolidayJokeLimit"]');
    if (!selectEl) return;

    if (!cachedHolidayLimitOptions) {
      cachedHolidayLimitOptions = [];
      var opts = selectEl.querySelectorAll('option');
      for (var i = 0; i < opts.length; i++) {
        cachedHolidayLimitOptions.push(opts[i].cloneNode(true));
      }
    }

    var modeItem = clayConfig.getItemByMessageKey('ScheduleMode');
    var jphItem = clayConfig.getItemByMessageKey('JokesPerHour');
    var winStartItem = clayConfig.getItemByMessageKey('WindowStartHour');
    var winEndItem = clayConfig.getItemByMessageKey('WindowEndHour');
    var specHour2Item = clayConfig.getItemByMessageKey('SpecificHour2');
    var specHour3Item = clayConfig.getItemByMessageKey('SpecificHour3');

    var mode = modeItem ? modeItem.get() : "0";
    var maxPerDay = 1;
    var maxPerHour = 0;

    if (mode === "0") {
      maxPerDay = 1;
      if (specHour2Item && String(specHour2Item.get()) !== "-1") maxPerDay++;
      if (specHour3Item && String(specHour3Item.get()) !== "-1") maxPerDay++;
      maxPerHour = 0;
    } else if (mode === "1") {
      var jph = parseInt(jphItem ? jphItem.get() : "1", 10);
      if (isNaN(jph) || jph === 0) jph = 1;

      if (jph < 0) {
        maxPerDay = -jph;
        maxPerHour = 0;
      } else {
        maxPerHour = jph;
        var winStart = parseInt(winStartItem ? winStartItem.get() : "9", 10);
        var winEnd = parseInt(winEndItem ? winEndItem.get() : "17", 10);
        if (isNaN(winStart)) winStart = 9;
        if (isNaN(winEnd)) winEnd = 17;
        var windowHours = (winEnd >= winStart) ? (winEnd - winStart + 1) : (24 - winStart + winEnd + 1);
        if (windowHours < 1) windowHours = 1;
        maxPerDay = jph * windowHours;
      }
    } else {
      maxPerDay = 3;
      maxPerHour = 3;
    }

    var currentVal = String(limitItem.get());
    var currentStillAllowed = false;

    while (selectEl.firstChild) {
      selectEl.removeChild(selectEl.firstChild);
    }

    for (var j = 0; j < cachedHolidayLimitOptions.length; j++) {
      var opt = cachedHolidayLimitOptions[j];
      var valNum = parseInt(opt.value, 10);
      var allowed = false;

      if (valNum === 0) {
        allowed = true;
      } else if (valNum < 0) {
        allowed = (-valNum) <= maxPerDay;
      } else if (valNum > 0) {
        allowed = valNum <= maxPerHour;
      }

      if (allowed) {
        selectEl.appendChild(opt.cloneNode(true));
        if (opt.value === currentVal) {
          currentStillAllowed = true;
        }
      }
    }

    if (currentStillAllowed) {
      selectEl.value = currentVal;
    } else {
      var curNum = parseInt(currentVal, 10);
      var fallback = "0";
      if (!isNaN(curNum) && curNum < 0 && maxPerDay >= 1) {
        var clampedDay = Math.min(-curNum, Math.min(maxPerDay, 3));
        fallback = String(-clampedDay);
      } else if (!isNaN(curNum) && curNum > 0 && maxPerHour >= 1) {
        var clampedHr = Math.min(curNum, Math.min(maxPerHour, 3));
        fallback = String(clampedHr);
      }
      limitItem.set(fallback);
      selectEl.value = fallback;
    }
  }

  function toggleHolidaySetting() {
    var customModeItem = clayConfig.getItemByMessageKey('CustomJokeMode');
    var holidayItem = clayConfig.getItemByMessageKey('HolidayMode');
    var holidayLimitItem = clayConfig.getItemByMessageKey('HolidayJokeLimit');
    if (!customModeItem || !holidayItem) return;

    var isCustomOnly = customModeItem.get() === "2";
    var isHolidayEnabled = holidayItem.get() === true || holidayItem.get() === "1" || holidayItem.get() === 1;

    if (isCustomOnly) {
      holidayItem.hide();
      if (holidayLimitItem) holidayLimitItem.hide();
    } else {
      holidayItem.show();
      if (holidayLimitItem) {
        if (isHolidayEnabled) holidayLimitItem.show();
        else holidayLimitItem.hide();
      }
    }
    updateHolidayTuneOptions();
  }

  function injectTextArea() {
    var customJokesInput = clayConfig.getItemByMessageKey('CustomJokesText');
    if (!customJokesInput || !customJokesInput.$element) return;

    var inputEl = customJokesInput.$element[0].querySelector('input');
    if (inputEl && inputEl.tagName.toLowerCase() === 'input') {
      var textarea = document.createElement('textarea');
      textarea.rows = 8;
      textarea.className = inputEl.className;
      textarea.style.width = '100%';
      textarea.style.minHeight = '150px';
      textarea.style.resize = 'vertical';
      textarea.style.fontFamily = 'monospace';

      textarea.value = (customJokesInput.get() || "").split('|').join('\n');

      textarea.addEventListener('keydown', function(e) {
        if (e.keyCode === 13 || e.key === 'Enter') {
          e.stopPropagation();
        }
      }, true);

      textarea.addEventListener('input', function() {
        var safeString = textarea.value.split('\n').join('|');
        customJokesInput.set(safeString);
      });

      customJokesInput.on('change', function() {
        var expected = textarea.value.split('\n').join('|');
        if (customJokesInput.get() !== expected) {
          textarea.value = (customJokesInput.get() || "").split('|').join('\n');
        }
      });

      inputEl.style.display = 'none';
      inputEl.parentNode.insertBefore(textarea, inputEl);
      customJokesInput._injectedTextArea = textarea;
    }
  }

  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function() {
    function deferredScheduleUpdate() {
      setTimeout(function() {
        toggleScheduleSettings();
        updateHolidayLimitOptions();
      }, 0);
    }
    var modeDropdown = clayConfig.getItemByMessageKey('ScheduleMode');
    if (modeDropdown) {
      modeDropdown.on('change', deferredScheduleUpdate);
    }
    var specHour2Dropdown = clayConfig.getItemByMessageKey('SpecificHour2');
    if (specHour2Dropdown) {
      specHour2Dropdown.on('change', deferredScheduleUpdate);
    }
    var specHour3Dropdown = clayConfig.getItemByMessageKey('SpecificHour3');
    if (specHour3Dropdown) {
      specHour3Dropdown.on('change', deferredScheduleUpdate);
    }
    var pauseEnabledToggle = clayConfig.getItemByMessageKey('PauseEnabled');
    if (pauseEnabledToggle) {
      pauseEnabledToggle.on('change', function() {
        setTimeout(toggleScheduleSettings, 0);
      });
    }
    var jphDropdown = clayConfig.getItemByMessageKey('JokesPerHour');
    if (jphDropdown) {
      jphDropdown.on('change', updateHolidayLimitOptions);
    }
    var winStartDropdown = clayConfig.getItemByMessageKey('WindowStartHour');
    if (winStartDropdown) {
      winStartDropdown.on('change', updateHolidayLimitOptions);
    }
    var winEndDropdown = clayConfig.getItemByMessageKey('WindowEndHour');
    if (winEndDropdown) {
      winEndDropdown.on('change', updateHolidayLimitOptions);
    }
    toggleScheduleSettings();
    updateHolidayLimitOptions();

    var alertStyleDropdown = clayConfig.getItemByMessageKey('AlertStyle');
    if (alertStyleDropdown) {
      alertStyleDropdown.on('change', toggleAudioSettings);
    }

    var overrideVolumeToggle = clayConfig.getItemByMessageKey('OverrideVolume');
    if (overrideVolumeToggle) {
      overrideVolumeToggle.on('change', toggleAudioSettings);
    }

    setupAlertOptions();
    toggleAudioSettings();
    toggleTouchSettings();

    var customModeDropdown = clayConfig.getItemByMessageKey('CustomJokeMode');
    if (customModeDropdown) {
      customModeDropdown.on('change', toggleHolidaySetting);
    }
    var holidayToggle = clayConfig.getItemByMessageKey('HolidayMode');
    if (holidayToggle) {
      holidayToggle.on('change', toggleHolidaySetting);
    }
    toggleHolidaySetting();

    injectTextArea();

    var clearBtn = clayConfig.getItemByMessageKey('ClearCustomJokesBtn');
    if (clearBtn) {
      clearBtn.on('click', function() {
        var customJokesInput = clayConfig.getItemByMessageKey('CustomJokesText');
        if (customJokesInput) {
          customJokesInput.set("");
          if (customJokesInput._injectedTextArea) {
            customJokesInput._injectedTextArea.value = "";
          }
        }
      });
    }
  });
};
