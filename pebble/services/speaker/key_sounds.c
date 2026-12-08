/* SPDX-License-Identifier: Apache-2.0 */
#include "pebble/services/speaker/key_sounds.h"

#include "kernel/low_power.h"
#include "pebble/services/firmware_update.h"
#include "pebble/services/notifications/do_not_disturb.h"
#include "pebble/services/speaker/speaker_service.h"
#include "process_management/pebble_process_md.h"
#include "process_management/process_manager.h"
#include "resource/resource_ids.auto.h"
#include "syscall/syscall.h"

#include <pbl/kernel/mutex.h>
#include <pbl/kernel/syscall.h>
#include <pbl/kernel/work.h>
#include <pbl/settings/settings.h>

typedef struct {
  const int16_t *samples;
  uint32_t count;
} KeySoundSample;
#include "key_sounds_data.inc"

typedef enum {
  KeySoundReq_None,
  KeySoundReq_Key,
  KeySoundReq_Preview,
  KeySoundReq_Stop,
} KeySoundReqKind;

typedef struct {
  KeySoundReqKind kind;
  union {
    KeySound sound;
    struct {
      uint8_t volume;
      bool absolute;
    } preview;
  };
} KeySoundReq;

static PBL_MUTEX_DEFINE(s_lock);
static KeySoundSettings s_settings = {.level = 3, .chime_level = 5};
static KeySoundReq s_pending;
static bool s_queued;

static bool prv_valid(KeySoundSettings v) {
  return v.enabled <= 1 && v.status_enabled <= 1 && v.level >= 1 && v.level <= 5 &&
         v.chime_level >= 1 && v.chime_level <= 5;
}

static bool prv_allowed(KeySoundSettings s, KeySound sound) {
  return s.enabled && (sound < KeySoundBatteryLow || s.status_enabled);
}

static bool prv_settings_io(bool write, KeySoundSettings *v) {
  struct pbl_settings_file file;
  if (pbl_settings_open(&file, "/keysounds", 128) != 0) {
    return false;
  }
  const int rc = write ? pbl_settings_set(&file, "settings", 8, v, sizeof(*v))
                       : pbl_settings_get(&file, "settings", 8, v, sizeof(*v));
  pbl_settings_close(&file);
  return rc == 0;
}

uint8_t key_sounds_volume(uint8_t level) {
  static const uint8_t levels[] = {10, 20, 35, 60, 100};
  return levels[(level >= 1 && level <= 5) ? level - 1 : 2];
}

void key_sounds_init(void) {
  KeySoundSettings saved;
  if (prv_settings_io(false, &saved) && prv_valid(saved)) {
    s_settings = saved;
  }
}

KeySoundSettings key_sounds_get_settings(void) {
  pbl_mutex_lock(&s_lock, PBL_FOREVER);
  const KeySoundSettings v = s_settings;
  pbl_mutex_unlock(&s_lock);
  return v;
}

bool key_sounds_set_settings(KeySoundSettings v) {
  if (!prv_valid(v)) {
    return false;
  }
  pbl_mutex_lock(&s_lock, PBL_FOREVER);
  const bool saved = prv_settings_io(true, &v);
  if (saved) {
    s_settings = v;
  }
  pbl_mutex_unlock(&s_lock);
  if (saved && !v.enabled) {
    speaker_service_stop_ui();
  }
  return saved;
}

static void prv_play(void *unused) {
  pbl_mutex_lock(&s_lock, PBL_FOREVER);
  const KeySoundReq req = s_pending;
  const KeySoundSettings settings = s_settings;
  s_pending = (KeySoundReq){.kind = KeySoundReq_None};
  s_queued = false;
  pbl_mutex_unlock(&s_lock);

  if (do_not_disturb_is_active() || low_power_is_active() || firmware_update_is_in_progress()) {
    return;
  }
  switch (req.kind) {
    case KeySoundReq_None:
      return;
    case KeySoundReq_Stop:
      speaker_service_stop_ui();
      return;
    case KeySoundReq_Key:
      if (prv_allowed(settings, req.sound)) {
        speaker_service_play_ui_pcm(s_samples[req.sound].samples, s_samples[req.sound].count,
                                    key_sounds_volume(settings.level), false);
      }
      return;
    case KeySoundReq_Preview:
      speaker_service_play_ui_pcm(s_samples[KeySoundVolume].samples,
                                  s_samples[KeySoundVolume].count, req.preview.volume,
                                  req.preview.absolute);
      return;
  }
}

static void prv_queue(KeySoundReq req) {
  pbl_mutex_lock(&s_lock, PBL_FOREVER);
  s_pending = req;
  if (!s_queued && pbl_sys_work_num_free() > 4) {
    s_queued = true;
    if (!pbl_sys_work_call(prv_play, NULL)) {
      s_queued = false;
    }
  }
  pbl_mutex_unlock(&s_lock);
}

PBL_SYSCALL(void, key_sounds_play, (VAL, KeySound, sound)) {
  if ((unsigned)sound >= KeySoundCount) {
    return;
  }
  const PebbleTask task = pebble_task_get_current();
  if ((task == PebbleTask_App || task == PebbleTask_Worker) &&
      process_metadata_get_app_sdk_type(sys_process_manager_get_current_process_md()) !=
          ProcessAppSDKType_System) {
    return;
  }
  if (prv_allowed(key_sounds_get_settings(), sound)) {
    prv_queue((KeySoundReq){.kind = KeySoundReq_Key, .sound = sound});
  }
}

void key_sounds_preview(uint8_t level) {
  if (level >= 1 && level <= 5) {
    prv_queue((KeySoundReq){
      .kind = KeySoundReq_Preview,
      .preview = {.volume = key_sounds_volume(level), .absolute = false}
    });
  }
}

static void prv_preview_chime(void *context) {
  speaker_service_preview_chime_resource(RESOURCE_ID_HOURLY_CHIME,
                                         key_sounds_volume((uint8_t)(uintptr_t)context));
}

void key_sounds_preview_chime(uint8_t level) {
  if (level >= 1 && level <= 5) {
    pbl_sys_work_call(prv_preview_chime, (void *)(uintptr_t)level);
  }
}

void key_sounds_preview_volume(uint8_t volume) {
  if (volume == 0) {
    prv_queue((KeySoundReq){.kind = KeySoundReq_Stop});
  } else if (volume <= 100) {
    prv_queue((
        KeySoundReq){.kind = KeySoundReq_Preview, .preview = {.volume = volume, .absolute = true}});
  }
}
