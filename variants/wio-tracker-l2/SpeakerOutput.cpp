#ifdef MISHMESH_TOUCH_UI

#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s.h>
#include <esp_heap_caps.h>
#include <math.h>
#include "AudioBoard.h"   // pschatzmann/arduino-audio-driver
#include "WioTrackerL2Board.h"
#include <mishmesh/sound/ToneOutput.h>

extern WioTrackerL2Board board;

namespace mishmesh { namespace sound {

// The L2's ES8311 codec and speaker, played by a small synthesizer instead of
// a buzzer's square wave. A task on the other core renders and streams the
// samples; everything on the I2C bus (codec volume, amp power) stays on the
// main loop, which owns that bus.

static const int I2S_MCLK = 10, I2S_BCK = 11, I2S_WS = 12, I2S_DOUT = 16;
static const int RATE = 22050;
static const int FRAMES = 256;
static const uint32_t AMP_OFF_MS = 300;   // idle this long before the amp powers down
static const int VOICES = 2;              // a ringing note carries under the next one
static const int SINE_BITS = 10;
static const float FULL_SCALE = 9000.0f;  // headroom for two voices; the codec does the rest

static const uint8_t CODEC_ADDR = 0x18, CODEC_DAC_VOLUME = 0x32;
static const int UNITY_GAIN = 0xBF;       // 0 dB; half a dB per step

static int16_t s_sine[1 << SINE_BITS];

struct Event {
  uint16_t freq;   // 0: note off
  uint8_t voice;
  uint8_t gain;    // 0..100
};

// One note: an FM pair (carrier and modulator), whose brightness (modulation
// index) and loudness each fade at their own rate.
struct Note {
  uint32_t phaseC = 0, phaseM = 0, incC = 0, incM = 0;
  float amp = 0, ampMul = 1, index = 0, indexMul = 1, gain = 0;
  int attack = 0;
  bool sustain = false;   // chip and plain notes hold until note off
  bool active = false;
};

static inline float sine(uint32_t phase) { return s_sine[phase >> (32 - SINE_BITS)] / 32767.0f; }

// The driver's own scale passes 0 dB halfway up and clips from there. Here 100
// is +5 dB, as far as two voices at FULL_SCALE go without clipping.
static uint8_t volumeRegister(int pct) {
  if (pct <= 0) return 0;
  int reg = UNITY_GAIN + (int)lroundf(2.0f * (5.0f + 40.0f * log10f(pct / 100.0f)));
  return reg < 0 ? 0 : (uint8_t)reg;
}

static float perSample(float seconds) { return expf(-1.0f / (seconds * RATE)); }

class SpeakerOutput : public IToneOutput {
public:
  void begin() override;
  void tone(uint16_t freqHz, VolumeLevel vol) override;
  void silence() override { send(0, 0); }
  void setVoice(Voice v) override { _voice = v; }
  bool hasFineVolume() const override { return true; }
  void setFineVolume(uint8_t pct) override { _wantVolume = pct > 100 ? 100 : pct; }
  void poll(uint32_t nowMs) override;

private:
  QueueHandle_t _events = nullptr;
  Voice _voice = Voice::Bell;
  bool _ready = false;
  bool _ampOn = false;
  int _volume = -1, _wantVolume = 60;
  volatile bool _sounding = false;
  volatile uint32_t _lastSoundMs = 0;
  Note _notes[VOICES];
  int _next = 0;

  void send(uint16_t freq, uint8_t gain);
  void start(const Event& e);
  void render(int16_t* out);
  static void task(void* self);
};

void SpeakerOutput::begin() {
  // i2s_driver_install crashes in IDF's cleanup if its DMA allocation fails.
  if (heap_caps_get_free_size(MALLOC_CAP_DMA) < 16000) return;
  for (int i = 0; i < (1 << SINE_BITS); i++)
    s_sine[i] = (int16_t)(32767.0f * sinf(2.0f * (float)M_PI * i / (1 << SINE_BITS)));

  static DriverPins pins;
  pins.addI2C(PinFunction::CODEC, Wire);
  pins.addI2S(PinFunction::CODEC, I2S_MCLK, I2S_BCK, I2S_WS, I2S_DOUT, -1);
  static AudioBoard codec(AudioDriverES8311, pins);
  CodecConfig cfg;
  cfg.input_device = ADC_INPUT_NONE;
  cfg.output_device = DAC_OUTPUT_ALL;
  cfg.i2s.bits = BIT_LENGTH_16BITS;
  cfg.i2s.rate = RATE_22K;
  if (!codec.begin(cfg)) return;

  i2s_config_t i2s = {};
  i2s.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  i2s.sample_rate = RATE;
  i2s.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  i2s.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  i2s.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  i2s.dma_buf_count = 2;
  i2s.dma_buf_len = FRAMES;
  i2s.tx_desc_auto_clear = true;
  if (i2s_driver_install(I2S_NUM_0, &i2s, 0, NULL) != ESP_OK) return;
  i2s_pin_config_t pin = {};
  pin.mck_io_num = I2S_MCLK;
  pin.bck_io_num = I2S_BCK;
  pin.ws_io_num = I2S_WS;
  pin.data_out_num = I2S_DOUT;
  pin.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_set_pin(I2S_NUM_0, &pin) != ESP_OK) return;
  // Clocks off until something plays: they are noise next to the GNSS.
  i2s_stop(I2S_NUM_0);

  _events = xQueueCreate(16, sizeof(Event));
  if (_events == nullptr) return;
  if (xTaskCreatePinnedToCore(task, "speaker", 3072, this, 5, nullptr, 0) != pdPASS) return;
  _ready = true;
}

void SpeakerOutput::tone(uint16_t freqHz, VolumeLevel vol) {
  if (vol == VolumeLevel::Mute || freqHz == 0) {
    silence();
    return;
  }
  static const uint8_t GAIN[] = {0, 40, 70, 100};
  send(freqHz, GAIN[(int)vol]);
}

void SpeakerOutput::send(uint16_t freq, uint8_t gain) {
  if (!_ready) return;
  if (freq != 0) {
    if (!_ampOn) {
      board.setSpeakerAmp(true);
      _ampOn = true;
    }
    // Until the task reports in, a note counts as sound for the amp timer.
    _lastSoundMs = millis();
  }
  Event e = {freq, (uint8_t)_voice, gain};
  xQueueSend(_events, &e, 0);
}

void SpeakerOutput::poll(uint32_t nowMs) {
  if (!_ready) return;
  if (_wantVolume != _volume) {
    _volume = _wantVolume;
    Wire.beginTransmission(CODEC_ADDR);
    Wire.write(CODEC_DAC_VOLUME);
    Wire.write(volumeRegister(_volume));
    Wire.endTransmission();
  }
  if (_ampOn && !_sounding && nowMs - _lastSoundMs > AMP_OFF_MS) {
    board.setSpeakerAmp(false);
    _ampOn = false;
  }
}

// The voices: a soft bell for messages and alarms, a short pluck for taps, a
// held square-ish tone for games, a plain sine otherwise.
void SpeakerOutput::start(const Event& e) {
  if (e.freq == 0) {
    // Held notes let go quickly; bells and plucks ring out on their own.
    for (Note& n : _notes)
      if (n.active && n.sustain) n.ampMul = perSample(0.015f);
    return;
  }
  Note& n = _notes[_next];
  _next = (_next + 1) % VOICES;
  n = Note();
  n.active = true;
  n.gain = e.gain / 100.0f;
  n.incC = (uint32_t)((double)e.freq / RATE * 4294967296.0);
  n.attack = RATE * 3 / 1000;
  n.amp = 1.0f;
  switch ((Voice)e.voice) {
    case Voice::Bell:
      n.incM = n.incC * 2;
      n.index = 2.0f;
      n.indexMul = perSample(0.15f);
      n.ampMul = perSample(0.7f);
      break;
    case Voice::Pluck:
      n.incM = n.incC;
      n.index = 1.2f;
      n.indexMul = perSample(0.03f);
      n.ampMul = perSample(0.08f);
      break;
    case Voice::Chip:
      n.incM = n.incC * 3;
      n.index = 0.8f;
      n.sustain = true;
      break;
    default:
      n.sustain = true;
      break;
  }
}

void SpeakerOutput::render(int16_t* out) {
  for (int f = 0; f < FRAMES; f++) {
    float mix = 0;
    for (Note& n : _notes) {
      if (!n.active) continue;
      float mod = n.index * sine(n.phaseM);
      // Phase modulation: the modulator bends the carrier's phase.
      float v = sine(n.phaseC + (uint32_t)(int32_t)(mod * 683565275.0f));
      float env = n.amp;
      if (n.attack > 0) env *= 1.0f - (float)n.attack-- / (RATE * 3 / 1000);
      mix += v * env * n.gain;
      n.phaseC += n.incC;
      n.phaseM += n.incM;
      n.amp *= n.ampMul;
      n.index *= n.indexMul;
      if (n.amp < 0.0005f) n.active = false;
    }
    float s = mix * FULL_SCALE;
    int16_t v = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
    out[f * 2] = v;
    out[f * 2 + 1] = v;
  }
}

// Sleeps on the event queue while nothing sounds; renders a buffer at a time
// while anything does, then stops the I2S clocks again.
void SpeakerOutput::task(void* p) {
  SpeakerOutput* self = (SpeakerOutput*)p;
  static int16_t buf[FRAMES * 2];
  bool running = false;
  for (;;) {
    Event e;
    bool any = false;
    for (Note& n : self->_notes) any = any || n.active;
    if (xQueueReceive(self->_events, &e, any ? 0 : portMAX_DELAY) == pdTRUE) {
      self->start(e);
      continue;
    }
    if (!any) continue;
    if (!running) {
      i2s_start(I2S_NUM_0);
      running = true;
      self->_sounding = true;
    }
    self->render(buf);
    size_t written = 0;
    i2s_write(I2S_NUM_0, buf, sizeof(buf), &written, portMAX_DELAY);
    bool still = false;
    for (Note& n : self->_notes) still = still || n.active;
    if (!still) {
      i2s_zero_dma_buffer(I2S_NUM_0);
      i2s_stop(I2S_NUM_0);
      running = false;
      self->_lastSoundMs = millis();
      self->_sounding = false;
    }
  }
}

static SpeakerOutput s_out;
IToneOutput* defaultToneOutput() { return &s_out; }

}}  // namespace mishmesh::sound

#endif
