#include "audio_diagnostics.h"
/* SPDX-License-Identifier: MIT */
#include "usb_device.h"
#include "usb_layout.h"
#include "usb_identity.h"
#include "tusb.h"
#include "device/dcd.h"
#include <stdatomic.h>
#include <string.h>

static radiomic_usb_state_t state;
static atomic_uint link_epoch;
static unsigned observed_epoch;
static char serial[29];
static uint8_t diagnostic[64]={7}, vendor_snapshot[64], volume_snapshot[4];
static uint8_t recovery_snapshot[16];
static uint16_t volume_set_count;
#ifndef RADIOMIC_EXPERIMENTAL_AUDIO
#define RADIOMIC_EXPERIMENTAL_AUDIO 0
#endif
static uint8_t physical_buttons, last_buttons, media_buttons;
static bool ptt_down, ptt_armed;
static uint8_t sent_buttons;
static void enqueue_buttons(uint8_t mask);
static uint8_t reports[64], queue_read, queue_write;
static tusb_desc_device_t device = {
  .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE,
  .bcdUSB = 0x0200, .bDeviceClass = 0xef, .bDeviceSubClass = 2, .bDeviceProtocol = 1,
  .bMaxPacketSize0 = 64, .idVendor = RADIOMIC_USB_VID, .idProduct = RADIOMIC_USB_PID,
  .bcdDevice = RADIOMIC_BCD_DEVICE, .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 0,
  .bNumConfigurations = 1
};

void radiomic_usb_init_serial(const uint32_t uid[3]) {
  const char hex[] = "0123456789ABCDEF";
  for (unsigned w = 0; w < 3; ++w)
    for (unsigned i = 0; i < 8; ++i) serial[8*w+i] = hex[(uid[w] >> (28-4*i)) & 15];
  serial[24]='-';serial[25]='D';serial[26]='3';serial[27]='2';serial[28]=0;
  device.iSerialNumber = 3;
}

const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&device; }

const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
  return index == 0 ? radiomic_configuration : NULL;
}

const uint8_t *tud_hid_descriptor_report_cb(uint8_t instance) {
  return instance == 0 ? radiomic_hid_report : NULL;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t language) {
  static uint16_t out[40];
  if (index == 0) { out[0] = 0x0304; out[1] = 0x0409; return out; }
  if (language != 0x0409) return NULL;
  const char *text;
  if (index == 1) text = RADIOMIC_USB_MANUFACTURER;
  else if (index == 2) text = RADIOMIC_USB_PRODUCT;
  else if (index == 3 && device.iSerialNumber) text = serial;
  else return NULL;
  size_t n = strlen(text);
  if (n > 39) n = 39;
  out[0] = (uint16_t)(0x0300 | (2 + 2*n));
  for (size_t i = 0; i < n; ++i) out[i+1] = (uint8_t)text[i];
  return out;
}

const radiomic_usb_state_t *radiomic_usb_state(void) { return &state; }

static void reset_streams(void) {
  memset(&state.controls, 0, sizeof(state.controls));
  state.controls.playback_volume_db256 = 0;
  volume_set_count=0; sent_buttons=0;
  ++state.generation;
  queue_read = queue_write = 0;
  last_buttons = physical_buttons = media_buttons = 0;
  ptt_down = ptt_armed = false;

  radiomic_usb_feedback(48u << 14);
}

void tud_mount_cb(void) {
  observed_epoch = atomic_load(&link_epoch);
  reset_streams(); state.configured = true; state.suspended = false;
}

void tud_event_hook_cb(uint8_t rhport, uint32_t event, bool in_isr) {
  (void)rhport; (void)in_isr;

  if (event == DCD_EVENT_BUS_RESET || event == DCD_EVENT_UNPLUGGED)
    atomic_fetch_add(&link_epoch, 1);
}

void tud_umount_cb(void) {
  state.configured = false; state.suspended = false; reset_streams();
}

void tud_suspend_cb(bool remote_wakeup_en) {
  (void)remote_wakeup_en;
  state.suspended = true;
  ++state.generation;  
  queue_read = queue_write = 0; last_buttons = physical_buttons = media_buttons = 0;
  ptt_down = ptt_armed = false;
}

void tud_resume_cb(void) {
  state.suspended = false;
  ++state.generation;  
   
  queue_read = queue_write = 0;
  reports[queue_write++] = 0;
  if (physical_buttons) reports[queue_write++] = physical_buttons;
  last_buttons = physical_buttons;
}

void radiomic_usb_buttons(bool up, bool down, bool central) {
  radiomic_usb_button_report((uint8_t)((up ? 1 : 0) | (down ? 2 : 0) | (central ? 4 : 0)));
}

bool radiomic_usb_button_ready(void) {
  return state.configured && !state.suspended && queue_read == queue_write && tud_hid_ready();
}

void radiomic_usb_ptt(bool raw_pressed, bool qualified) {
  if (!state.configured || state.suspended) {
    ptt_down = ptt_armed = false;
    return;
  }
  if (!raw_pressed) ptt_armed = true;
  bool down = ptt_armed && raw_pressed && qualified;
  if (down == ptt_down) return;
  ptt_down = down;
  enqueue_buttons((uint8_t)(media_buttons | (ptt_down ? 0x40 : 0)));
}

void radiomic_usb_button_report(uint8_t mask) {
  media_buttons = mask & 0x3f;
  enqueue_buttons((uint8_t)(media_buttons | (ptt_down ? 0x40 : 0)));
}

static void enqueue_buttons(uint8_t mask) {
  physical_buttons = mask & 0x7f;
  if (!state.configured || state.suspended || physical_buttons == last_buttons) return;
  last_buttons = physical_buttons;
  uint8_t next = (uint8_t)((queue_write + 1) % sizeof(reports));
  if (next == queue_read) {

    ++state.hid_overflows;
    queue_read = queue_write = 0;
    reports[queue_write++] = 0;
    reports[queue_write++] = physical_buttons;
  } else {
    reports[queue_write] = physical_buttons;
    queue_write = next;
  }
}

void radiomic_usb_task(void) {
  unsigned epoch = atomic_load(&link_epoch);
  if (epoch != observed_epoch) {
    observed_epoch = epoch;
    state.configured = false; state.suspended = false; reset_streams();
  }
  if (state.configured && !state.suspended && queue_read != queue_write && tud_hid_ready()) {
    uint8_t next=reports[queue_read];
    bool media_changed=((next^sent_buttons)&0x3f)!=0;
    bool ptt_changed=((next^sent_buttons)&0x40)!=0;
    uint8_t id=media_changed || !ptt_changed ? 1 : 2;
    uint8_t value=id==1 ? (next&0x3f) : ((next>>6)&1);
    if(tud_hid_report(id,&value,1)) {
      sent_buttons=id==1 ? ((sent_buttons&0x40)|(next&0x3f)) : ((sent_buttons&0x3f)|(next&0x40));
      if(sent_buttons==next)queue_read=(uint8_t)((queue_read+1)%sizeof(reports));
    }
  }
}

uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                              hid_report_type_t type, uint8_t *buffer, uint16_t length) {
  if(instance)return 0;
  if(type==HID_REPORT_TYPE_FEATURE && report_id==1) {
    if(length<sizeof(diagnostic))return 0;
    memcpy(buffer,diagnostic,sizeof(diagnostic));return sizeof(diagnostic);
  }
  if(type!=HID_REPORT_TYPE_INPUT || length<1)return 0;
  if(report_id==1)buffer[0]=physical_buttons&0x3f;
  else if(report_id==2)buffer[0]=(physical_buttons>>6)&1;
  else return 0;
  return 1;
}

bool tud_vendor_control_xfer_cb(uint8_t rhport,uint8_t stage,const tusb_control_request_t *r) {
  if(r->bmRequestType!=0xc0 || r->bRequest!=0x52 || r->wIndex!=0 ||
     !((r->wValue==0 && r->wLength==64) || (r->wValue==1 && r->wLength==4) ||
       (r->wValue==2 && r->wLength==16)))return false;
  if(stage!=CONTROL_STAGE_SETUP)return true;
  if(r->wValue==2) {
    memset(recovery_snapshot,0,sizeof(recovery_snapshot));
    recovery_snapshot[0]=1;recovery_snapshot[1]=audio_diagnostics.recovery_phase;
    recovery_snapshot[2]=audio_diagnostics.last_fault;
    recovery_snapshot[3]=audio_diagnostics.last_route;
    recovery_snapshot[4]=audio_diagnostics.last_bus;
    for(unsigned i=0;i<4;++i) {
      recovery_snapshot[8+i]=(uint8_t)(audio_diagnostics.recovery_attempts>>(8*i));
      recovery_snapshot[12+i]=(uint8_t)(audio_diagnostics.recovery_successes>>(8*i));
    }
    return tud_control_xfer(rhport,r,recovery_snapshot,sizeof(recovery_snapshot));
  }
  if(r->wValue==0) {
    memcpy(vendor_snapshot,diagnostic,64);
    return tud_control_xfer(rhport,r,vendor_snapshot,64);
  }
  uint16_t volume=(uint16_t)state.controls.playback_volume_db256;
  volume_snapshot[0]=(uint8_t)volume;volume_snapshot[1]=(uint8_t)(volume>>8);
  volume_snapshot[2]=(uint8_t)volume_set_count;volume_snapshot[3]=(uint8_t)(volume_set_count>>8);
  return tud_control_xfer(rhport,r,volume_snapshot,4);
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                          hid_report_type_t type, const uint8_t *buffer, uint16_t length) {

  (void)instance; (void)report_id; (void)type; (void)buffer; (void)length;
}

void radiomic_usb_diagnostics(uint8_t stage,const audio_state_t *hw) {
  diagnostic[0]=7;diagnostic[1]=stage;
  diagnostic[2]=(uint8_t)((state.configured?1:0)|(state.suspended?2:0)|
    (hw->codec_ready?4:0)|(hw->jack_inserted?8:0)|(hw->ptt_raw?16:0)|
    (hw->ptt_qualified?32:0)|(hw->fault?64:0)|(hw->output_muted?128:0));
  diagnostic[3]=hw->fault_code;
  diagnostic[4]=(uint8_t)(state.hid_overflows>255?255:state.hid_overflows);
  diagnostic[5]=(uint8_t)(hw->codec_id>>8);diagnostic[6]=(uint8_t)hw->codec_id;
  diagnostic[7]=(RADIOMIC_PRIVATE_TEST?1:0)|(RADIOMIC_AUDIO_ENABLED?2:0)|
                (RADIOMIC_RELEASE_CANDIDATE?4:0);
  ++audio_diagnostics.sequence;
  audio_diagnostics_pack(diagnostic+8,56);
}

bool tud_audio_set_itf_cb(uint8_t rhport, const tusb_control_request_t *r) {
  (void)rhport;
  bool ok = usb_audio_set_alternate(&state.controls, r->wIndex, r->wValue);
  if (ok) {
    ++state.generation;
    if(r->wIndex==USB_ITF_PLAYBACK)radiomic_usb_feedback(48u << 14);
  }
  return ok;
}

bool tud_audio_set_req_entity_cb(uint8_t rhport, const tusb_control_request_t *r, uint8_t *data) {
  (void)rhport;
  bool ok=usb_audio_set_entity(&state.controls,r->bRequest,r->wValue,r->wIndex,data,r->wLength);
  if(ok && r->wIndex==0x0200 && r->wValue==0x0200 && volume_set_count<UINT16_MAX)++volume_set_count;
  return ok;
}

bool tud_audio_get_req_entity_cb(uint8_t rhport, const tusb_control_request_t *r) {
  uint8_t data[2]; uint16_t n = r->wLength;
  return usb_audio_get_entity(&state.controls, r->bRequest, r->wValue, r->wIndex, data, &n) &&
         tud_audio_buffer_and_schedule_control_xfer(rhport, r, data, n);
}

bool tud_audio_set_req_ep_cb(uint8_t rhport, const tusb_control_request_t *r, uint8_t *data) {
  (void)rhport;
  return usb_audio_set_frequency(r->bRequest, r->wValue, r->wIndex, data, r->wLength);
}

bool tud_audio_get_req_ep_cb(uint8_t rhport, const tusb_control_request_t *r) {
  uint8_t data[3]; uint16_t n = r->wLength;
  return usb_audio_get_frequency(r->bRequest, r->wValue, r->wIndex, data, &n) &&
         tud_audio_buffer_and_schedule_control_xfer(rhport, r, data, n);
}

void tud_audio_feedback_params_cb(uint8_t function, uint8_t alternate, audio_feedback_params_t *p) {
  (void)function; (void)alternate;
  p->method = AUDIO_FEEDBACK_METHOD_DISABLED;  
  p->sample_freq = 48000;
}

bool radiomic_usb_feedback(uint32_t fs_10_14) {
  if (fs_10_14 < (47u << 14) || fs_10_14 > (49u << 14)) return false;
   
  return tud_audio_fb_set(fs_10_14 << 2);
}
