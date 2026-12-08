/* SPDX-License-Identifier: Apache-2.0 */

#include "pebble/services/hourly_chime.h"

#include "kernel/low_power.h"
#include "pebble/services/firmware_update.h"
#include "pebble/services/notifications/alerts_preferences.h"
#include "pebble/services/notifications/do_not_disturb.h"
#include "pebble/services/notifications/work_mode.h"
#include "pebble/services/speaker/speaker_service.h"
#include "pebble/services/time.h"
#include "resource/resource_ids.auto.h"

#include <pbl/kernel/mutex.h>
#include <pbl/kernel/time.h>
#include <pbl/kernel/timezone.h>
#include <pbl/kernel/work.h>
#include <pbl/settings/settings.h>

static PBL_MUTEX_DEFINE(s_lock);
static HourlyChimeSettings s_settings;
static time_t s_last_minute;

static bool prv_valid(const HourlyChimeSettings *s) {
  return s->start_minute < 1440 && s->end_minute < 1440 && s->enabled <= 1 &&
         (s->interval_minutes == 30 || s->interval_minutes == 60);
}

static bool prv_settings_io(bool write, HourlyChimeSettings *v) {
  struct pbl_settings_file file;
  if (pbl_settings_open(&file, "/hourlychime", 128) != 0) {
    return false;
  }
  const int rc = write ? pbl_settings_set(&file, "settings", 8, v, sizeof(*v))
                       : pbl_settings_get(&file, "settings", 8, v, sizeof(*v));
  pbl_settings_close(&file);
  return rc == 0;
}

void hourly_chime_init(void) {
  s_settings = (HourlyChimeSettings){
    .start_minute = 600,
    .end_minute = 0,
    .interval_minutes = 60,
    .enabled = 0
  };
  s_last_minute = -1;
  HourlyChimeSettings saved;
  if (prv_settings_io(false, &saved) && prv_valid(&saved)) {
    s_settings = saved;
  }
}

HourlyChimeSettings hourly_chime_get_settings(void) {
  pbl_mutex_lock(&s_lock, PBL_FOREVER);
  const HourlyChimeSettings settings = s_settings;
  pbl_mutex_unlock(&s_lock);
  return settings;
}

bool hourly_chime_set_settings(const HourlyChimeSettings *settings) {
  if (!prv_valid(settings)) {
    return false;
  }
  HourlyChimeSettings copy = *settings;
  pbl_mutex_lock(&s_lock, PBL_FOREVER);
  const bool saved = prv_settings_io(true, &copy);
  if (saved) {
    s_settings = copy;
  }
  pbl_mutex_unlock(&s_lock);
  return saved;
}

static bool prv_due(time_t now) {
  const HourlyChimeSettings s = hourly_chime_get_settings();
  if (!s.enabled) {
    return false;
  }
  struct pbl_tm local;
  pbl_localtime_r(&now, &local);
  const int m = local.tm_hour * 60 + local.tm_min;
  if (local.tm_sec >= 5 || m % s.interval_minutes != 0) {
    return false;
  }
  return (s.start_minute < s.end_minute) ? (m >= s.start_minute && m < s.end_minute)
                                         : (m >= s.start_minute || m < s.end_minute);
}

static bool prv_blocked(void) {
  return do_not_disturb_is_active() || low_power_is_active() || firmware_update_is_in_progress() ||
         speaker_service_is_muted() || alerts_preferences_get_speaker_volume() == 0 ||
         work_mode_get_alert_style(AlertOther) != WorkModeAlertStyle_Vibrate;
}

static void prv_play(void *context) {
  const time_t scheduled = (time_t)(uintptr_t)context;
  const time_t now = pbl_realtime();
  if (now < scheduled || now - scheduled >= 5 || !prv_due(now) || prv_blocked()) {
    return;
  }
#ifdef CONFIG_KEY_SOUNDS
  speaker_service_stop_ui();
#endif
  if (speaker_service_get_state() == SpeakerStateIdle) {
    speaker_service_play_chime_resource(RESOURCE_ID_HOURLY_CHIME);
  }
}

void hourly_chime_tick(time_t now) {
  if (!prv_due(now)) {
    return;
  }
  const time_t minute = now / 60;
  pbl_mutex_lock(&s_lock, PBL_FOREVER);
  const bool duplicate = s_last_minute == minute;
  s_last_minute = minute;
  pbl_mutex_unlock(&s_lock);
  if (!duplicate) {
    pbl_sys_work_try_call(prv_play, (void *)(uintptr_t)now);
  }
}
