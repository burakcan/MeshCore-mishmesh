#pragma once

#include <helpers/ui/DisplayDriver.h>
#include <mishmesh/core/SettingsCommand.h>
#include <mishmesh/core/UiPrefs.h>
#ifdef MISHMESH_TOUCH_UI
  #include <mishmesh/core/WallpaperArt.h>
  #include <mishmesh/core/WallpaperUpload.h>
  #include <mishmesh/touch/AppCatalog.h>
  #include <mishmesh/touch/TouchShell.h>
#else
  #include "MonoShell.h"
#endif

// Makes a setting changed from outside show on the running UI.
#ifdef MISHMESH_TOUCH_UI

class ShellSettings : public mishmesh::SettingsScreen {
  mishmesh::touch::TouchShell* _shell = nullptr;
  mishmesh::touch::Nav* _nav = nullptr;
  DisplayDriver* _display = nullptr;
  mishmesh::SdCard* _card = nullptr;
  mishmesh::WallpaperUpload _upload;

public:
  void begin(mishmesh::touch::TouchShell* shell, DisplayDriver* display, mishmesh::SdCard* card) {
    _shell = shell;
    // The shell keeps Nav private from its other callers; only a C cast gets there.
    _nav = (mishmesh::touch::Nav*)shell;
    _display = display;
    _card = card;
  }
  bool touch() const override { return true; }
#ifdef MISHMESH_TOUCH_ROTATION
  bool turns() const override { return true; }
  void applyRotation(int r) override { _shell->setRotation(r); }
#endif
  void applyTheme() override { _nav->applyTheme(); }
  void applyBacklight(int v) override { if (_display->isOn()) _display->setBrightness((uint8_t)v); }
  void applyWallpaper(uint8_t i) override { _nav->setWallpaper(mishmesh::wallpaperFromIndex(i)); }
  // Home reads its dock when it is built, so one already up is built again.
  // First-boot setup sits on top of home, which keeps this from ending it.
  void applyShortcuts() override { if (_shell->atHome()) _nav->setupDone(); }
  const char* touchAppName(int i) const override {
    return mishmesh::touch::apps::label((mishmesh::touch::apps::App)i);
  }
  mishmesh::WallpaperUpload* picture() override {
    if (_card == nullptr) return nullptr;
    if (!_begun) { _upload.begin(_card); _begun = true; }
    return &_upload;
  }
  void pictureDone() override {
    mishmesh::touch::wallpaper().customChanged();
    _nav->setWallpaper(mishmesh::WallpaperChoice::Custom);
  }
  bool hasPicture() override {
    return mishmesh::hasCustomWallpaper(_card, (int)lv_display_get_horizontal_resolution(nullptr),
                                        (int)lv_display_get_vertical_resolution(nullptr));
  }
  void changed() override { _shell->requestRender(); }

private:
  bool _begun = false;   // begin() clears leftovers off the card, so only once it is needed
};

#else

class ShellSettings : public mishmesh::SettingsScreen {
  MonoShell* _shell = nullptr;
  DisplayDriver* _display = nullptr;

public:
  void begin(MonoShell* shell, DisplayDriver* display) {
    _shell = shell;
    _display = display;
  }
  bool scales() const override { return _display->supportsUiScale(); }
  bool turns() const override { return _display->supportsOrientation(); }
  void applyScale(int m) override { _shell->host()->applyUiScale(m); }
  void applyRotation(int r) override { _shell->host()->applyDisplayRotation(r); }
  void applyInputRotation(int r) override { _shell->host()->setInputRotation(r); }
  void changed() override { _shell->requestRender(); }
};

#endif
