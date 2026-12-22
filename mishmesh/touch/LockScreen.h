#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <mishmesh/sound/SoundEngine.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Slide to unlock. Covers whatever screen was up when the panel went off, on
// the bottom of the top layer so alerts and banners still show over it. The
// knob has to be dragged nearly to the end of its track; let go short and it
// springs back.
class LockScreen {
public:
  struct Host {
    virtual ~Host() {}
    // The knob reached the end; the cover is already fading out.
    virtual void unlocked() = 0;
    // Back on the lock: put the panel to sleep, as a lock button would.
    virtual void lockBack() = 0;
  };

  void show(Host* host, sound::SoundEngine* snd);
  bool shown() const { return _root != nullptr; }
  // What Back is sent to while locked.
  lv_obj_t* root() const { return _root; }

private:
  Host* _host = nullptr;
  sound::SoundEngine* _snd = nullptr;
  lv_obj_t* _root = nullptr;
  lv_obj_t* _track = nullptr;
  lv_obj_t* _knob = nullptr;
  lv_obj_t* _hint = nullptr;    // the dim "slide to unlock" and its shine
  lv_obj_t* _dim = nullptr;
  lv_obj_t* _shine = nullptr;   // a narrow window sweeping across the hint
  lv_obj_t* _shineText = nullptr;
  int32_t _travel = 0;          // knob x at the far end
  int32_t _pressX = 0;
  int32_t _pressKnobX = 0;

  void buildBar();
  void buildTrack();
  void layoutTrack();
  void fitTrack();
  void setKnob(int32_t x);
  void springBack();
  void unlock();

  static void knobEvent(lv_event_t* e);
  static void backEvent(lv_event_t* e);
  static void rootDeleted(lv_event_t* e);
  static void trackResized(lv_event_t* e);
  static void rootResized(lv_event_t* e);
  static void knobAnim(void* self, int32_t x);
  static void shineAnim(void* self, int32_t x);
};

}  // namespace touch
}  // namespace mishmesh

#endif
