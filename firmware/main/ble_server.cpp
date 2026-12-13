#include "esp_system.h"
#include "esp_timer.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "train.h"
#include <algorithm>
#include <cstring>

static const ble_uuid128_t ids[] = {
    BLE_UUID128_INIT(0x4b, 0x91, 0x31, 0xc3, 0xc9, 0xc5, 0xcc, 0x8f, 0x9e, 0x45,
                     0xb5, 0x1f, 0x01, 0xc2, 0xaf, 0x4f),
    BLE_UUID128_INIT(0xa8, 0x26, 0x1b, 0x36, 0x07, 0xea, 0xf5, 0xb7, 0x88, 0x46,
                     0xe1, 0x36, 0x3e, 0x48, 0xb5, 0xbe),
    BLE_UUID128_INIT(0x7e, 0xe8, 0x7b, 0x5d, 0x2e, 0x7a, 0x3d, 0xbf, 0x3a, 0x41,
                     0xf7, 0xd8, 0xe3, 0xd5, 0x95, 0x1c),
    BLE_UUID128_INIT(0xf2, 0xa5, 0x84, 0x6b, 0x21, 0xe2, 0x94, 0x85, 0x22, 0x4a,
                     0x0f, 0x14, 0x4e, 0x62, 0xde, 0xd8),
    BLE_UUID128_INIT(0x1e, 0xba, 0xab, 0x52, 0xcf, 0x71, 0x77, 0xa7, 0x19, 0x4f,
                     0xaa, 0x51, 0xda, 0x5f, 0x98, 0xa8),
    // Settings characteristic: e9b2a104-6c3f-4d8a-9b12-3f7e5c8a1d40
    BLE_UUID128_INIT(0x40, 0x1d, 0x8a, 0x5c, 0x7e, 0x3f, 0x12, 0x9b, 0x8a, 0x4d,
                     0x3f, 0x6c, 0x04, 0xa1, 0xb2, 0xe9),
    BLE_UUID128_INIT(0x40, 0x1d, 0x8a, 0x5c, 0x7e, 0x3f, 0x12, 0x9b, 0x8a, 0x4d,
                     0x3f, 0x6c, 0x06, 0xa1, 0xb2, 0xe9),
    BLE_UUID128_INIT(0x40, 0x1d, 0x8a, 0x5c, 0x7e, 0x3f, 0x12, 0x9b, 0x8a, 0x4d,
                     0x3f, 0x6c, 0x07, 0xa1, 0xb2, 0xe9),
    BLE_UUID128_INIT(0x40, 0x1d, 0x8a, 0x5c, 0x7e, 0x3f, 0x12, 0x9b, 0x8a, 0x4d,
                     0x3f, 0x6c, 0x08, 0xa1, 0xb2, 0xe9),
    BLE_UUID128_INIT(0x40, 0x1d, 0x8a, 0x5c, 0x7e, 0x3f, 0x12, 0x9b, 0x8a, 0x4d,
                     0x3f, 0x6c, 0x09, 0xa1, 0xb2, 0xe9),
    BLE_UUID128_INIT(0x40, 0x1d, 0x8a, 0x5c, 0x7e, 0x3f, 0x12, 0x9b, 0x8a, 0x4d,
                     0x3f, 0x6c, 0x0a, 0xa1, 0xb2, 0xe9),
};
static uint16_t handle;
static std::atomic<int> subscriber{-1};
static uint8_t address;

static int accessValue(uint16_t, uint16_t, ble_gatt_access_ctxt *ctx,
                       void *arg) {
  auto id = intptr_t(arg);
  std::lock_guard guard(state.lock);
  if (ctx->op == BLE_GATT_ACCESS_OP_READ_CHR) {
    auto send = [&](const void *p, int size) {
      return os_mbuf_append(ctx->om, p, size) ? BLE_ATT_ERR_INSUFFICIENT_RES
                                              : 0;
    };
    if (id == 6) {
      uint16_t info[10] = {uint16_t(1 | (phase << 8)),
                           phaseSeconds,
                           tripSeconds,
                           uint16_t(elapsedSamples.load() / 16000),
                           uint16_t(esp_get_free_heap_size() / 1024),
                           uint16_t(esp_reset_reason()),
                           uint16_t(std::min(65535u, underruns.load())),
                           uint16_t(std::min(65535u, clipped.load()))};
      uint32_t uptime = esp_timer_get_time() / 1000000;
      memcpy(info + 8, &uptime, 4);
      return send(info, sizeof(info));
    }
    if (id == 7)
      return send(&playlist, sizeof(playlist));
    if (id == 8)
      return send(durations, sizeof(durations));
    if (id == 9)
      return send(&journey, sizeof(journey));
    if (id == 10) {
      constexpr char version[] = "Railway 2.0";
      return send(version, sizeof(version) - 1);
    }
    if (id == 2)
      return os_mbuf_append(ctx->om, &state.profile, 4)
                 ? BLE_ATT_ERR_INSUFFICIENT_RES
                 : 0;
    if (id == 4)
      return os_mbuf_append(ctx->om, &state.data, sizeof(state.data))
                 ? BLE_ATT_ERR_INSUFFICIENT_RES
                 : 0;
    if (id == 5)
      return os_mbuf_append(ctx->om, &state.settings, 4)
                 ? BLE_ATT_ERR_INSUFFICIENT_RES
                 : 0;
    return BLE_ATT_ERR_READ_NOT_PERMITTED;
  }
  const int lengths[] = {0, 2, 4, 3, 0, 4, 0, 10, 0, 4};
  uint8_t b[10]{};
  if (id > 9 || !lengths[id] || OS_MBUF_PKTLEN(ctx->om) != lengths[id] ||
      os_mbuf_copydata(ctx->om, 0, lengths[id], b))
    return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
  if (id == 1) {
    const int spd = int8_t(b[0]);
    if (b[1] == 4 && !spd) {
      state.settings.flags &= ~feat::autopilot;
      state.target = 0;
      state.lastControl = esp_timer_get_time();
      return 0;
    }
    const bool keep =
        (state.settings.flags & (feat::keepRunning | feat::autopilot)) != 0;
    if ((b[1] & 2) || ((state.settings.flags & feat::autopilot) && spd != 0)) {
      state.settings.flags &= ~feat::autopilot;
    }
    if (!state.command(spd, b[1], state.data.flags & 4, esp_timer_get_time(),
                       keep))
      return BLE_ATT_ERR_UNLIKELY;
  } else if (id == 2) {
    if (!b[0] || !b[1] || b[0] > 100 || b[1] > 100 || b[2] > 2 || b[3] < 20 ||
        b[3] > 100)
      return BLE_ATT_ERR_UNLIKELY;
    state.profile = {b[0], b[1], b[2], b[3]};
  } else if (id == 3) {
    const bool canPlay = state.connected && !(state.data.flags & 4);
    if (b[0] > 5 || b[2] > 100 ||
        ((b[0] == 1 || b[0] == 2) && (b[1] < 1 || b[1] > 11 || !canPlay)) ||
        (b[0] == 5 && !canPlay))
      return BLE_ATT_ERR_UNLIKELY;
    Sound s{b[0], b[1], b[2]};
    if (!xQueueSend(sounds, &s, 0))
      return BLE_ATT_ERR_INSUFFICIENT_RES;
  } else if (id == 5) {
    // New clients preserve the live journey bit except on explicit start.
    if (b[0] & 128)
      b[0] = (b[0] & 15) | (state.settings.flags & feat::autopilot);
    if (state.data.flags & 4)
      b[0] &= ~feat::autopilot;
    state.settings = {uint8_t(b[0] & 0x1F),
                      uint8_t(b[1] ? std::clamp<int>(b[1], 20, 80) : 45), b[2],
                      b[3]};
    jukeboxOn = (state.settings.flags & feat::jukebox) != 0;
    if ((state.settings.flags & feat::autopilot) && !(state.data.flags & 4)) {
      state.armed = true;
      state.lastControl = esp_timer_get_time();
    }
  } else if (id == 7) {
    Playlist next;
    memcpy(&next, b, sizeof(next));
    if (!next.valid(durations) || (state.data.flags & 4))
      return BLE_ATT_ERR_UNLIKELY;
    Sound start{6, next.ids[0], 255};
    if (!xQueueSend(sounds, &start, 0))
      return BLE_ATT_ERR_INSUFFICIENT_RES;
    playlist = next;
    state.settings.flags |= feat::jukebox;
    jukeboxOn = true;
  } else if (id == 9) {
    Journey next{b[0], b[1], b[2], b[3]};
    if (!next.valid())
      return BLE_ATT_ERR_UNLIKELY;
    journey = next;
  }
  return 0;
}

void notify() {
  int conn = subscriber.load();
  if (conn < 0)
    return;
  Telemetry t;
  {
    std::lock_guard guard(state.lock);
    t = state.data;
  }
  auto packet = ble_hs_mbuf_from_flat(&t, sizeof(t));
  if (packet)
    ble_gatts_notify_custom(conn, handle, packet);
}

static void advertise();
static int gap(ble_gap_event *e, void *) {
  if (e->type == BLE_GAP_EVENT_CONNECT && !e->connect.status) {
    advertising = false;
    std::lock_guard guard(state.lock);
    state.connected = true;
  } else if (e->type == BLE_GAP_EVENT_SUBSCRIBE &&
             e->subscribe.attr_handle == handle) {
    subscriber = e->subscribe.cur_notify ? int(e->subscribe.conn_handle) : -1;
  } else if (e->type == BLE_GAP_EVENT_CONNECT ||
             e->type == BLE_GAP_EVENT_DISCONNECT ||
             e->type == BLE_GAP_EVENT_ADV_COMPLETE) {
    subscriber = -1;
    {
      std::lock_guard guard(state.lock);
      state.connected = false;
      if (!(state.settings.flags & (feat::keepRunning | feat::autopilot)))
        state.stop(false);
    }
    advertise();
  }
  return 0;
}
static void advertise() {
  ble_hs_adv_fields f{}, scan{};
  f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
  f.uuids128 = const_cast<ble_uuid128_t *>(ids);
  f.num_uuids128 = 1;
  f.uuids128_is_complete = 1;
  scan.name = (uint8_t *)ble_svc_gap_device_name();
  scan.name_len = strlen((char *)scan.name);
  scan.name_is_complete = 1;
  ble_gap_adv_params p{};
  p.conn_mode = BLE_GAP_CONN_MODE_UND;
  p.disc_mode = BLE_GAP_DISC_MODE_GEN;
  if (ble_hs_id_infer_auto(0, &address) || ble_gap_adv_set_fields(&f) ||
      ble_gap_adv_rsp_set_fields(&scan) ||
      ble_gap_adv_start(address, nullptr, BLE_HS_FOREVER, &p, gap, nullptr))
    abort();
  advertising = true;
}
void startBle() {
  ESP_ERROR_CHECK(nimble_port_init());
  ble_svc_gap_init();
  ble_svc_gatt_init();
  ble_svc_gap_device_name_set("XmasTrain");
  static ble_gatt_chr_def chars[11]{};
  static ble_gatt_svc_def services[2]{};
  int flags[] = {BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
                 BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE,
                 BLE_GATT_CHR_F_WRITE,
                 BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
                 BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE,
                 BLE_GATT_CHR_F_READ,
                 BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE,
                 BLE_GATT_CHR_F_READ,
                 BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE,
                 BLE_GATT_CHR_F_READ};
  for (int i = 0; i < 10; i++) {
    chars[i].uuid = &ids[i + 1].u;
    chars[i].access_cb = accessValue;
    chars[i].arg = (void *)intptr_t(i + 1);
    chars[i].flags = flags[i];
  }
  chars[3].val_handle = &handle;
  services[0].type = BLE_GATT_SVC_TYPE_PRIMARY;
  services[0].uuid = &ids[0].u;
  services[0].characteristics = chars;
  if (ble_gatts_count_cfg(services) || ble_gatts_add_svcs(services))
    abort();
  ble_hs_cfg.sync_cb = advertise;
  nimble_port_freertos_init([](void *) {
    nimble_port_run();
    nimble_port_freertos_deinit();
  });
}
